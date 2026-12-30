"""Compare each installed motion slot to the effective Switch motion banks and GU cue routes."""
import argparse
import csv
from collections import Counter, defaultdict
from pathlib import Path
import re

from build_motions import FIELD_DIRECTIONAL_STARTS, MEDICINE_POSE_SLOT, PROJECT, RISE_PAK, Pak, motion_sources
from build_weapon_audio import (BLADE, CASING, CHARGE_END, CHARGE_START, FIELD_SOUND, GP_VENT_SOUND, GROUND, SHIELD, SPARK, STEAM, VOICE, WEAPON,
                                LIGHT_TERRAIN, SCROLL_FOOTSTEP, SWORD_READY_RANGE, TERRAIN_SOUND, VENT_BEATS, WALL_SOUND,
                                MHR_MOTION_FORMAT_CODEC, feedback_timeline, nodes,
                                SCROLL_EVADE_MOTIONS, sound_range, timeline, SWAP_BEATS)
from feedback_sounds import (FIELD_SILENT_TRIGGER, GROUND_GUARD, GROUND_IMPACT_TRIGGER, GROUND_LANDING, GROUND_ROLL, GROUND_STOP,
                             SLIDE_MATERIAL_EVENT, STEAM_B_REQUEST,
                             SWORD_READY_EVENT, SWORD_READY_TRIGGER, WIND_SOUND_KEYS, field_sound_range)
from shield_sound import shield_sound_keys


EMPTY_BAKED_SOUND_NAME = 2180083513  # RE Engine Murmur3 hash of an empty name
STANDARD_FOOTSTEP_EVENT = "sound/asset/pl/pl_attribute/eventlist/pl_attribute.wel.11→3239034807"
ARMOR_RUSTLE_KEYS = {
    8289575, 1117040779, 1138634710, 2275900312, 2469721165, 2760471091, 2820236244, 3083231475,
}
WIRE_LOOKUP_MISSES = {
    (4, 5): (36., 4043526431, False),
    (4, 15): (46., 4043526431, True),
    (4, 16): (41., 4043526431, False),
    (4, 80): (29., 3708655638, False),
    (0, 77): (29., 3708655638, True),
}
BAKED_SOUND_TRIGGER = "snow.wwise.SoundBakeTriggerTracks"


def effective_banks():
    # Resolve the logical resources across base and all overlays, using the pair
    # of path hashes (table indices apply to one physical PAK only).
    donor = Pak(RISE_PAK)
    try:
        wanted = {donor.entries[i]["hashes"][1:3]: bank for bank, i in ((0, 33641), (4, 9001), (100, 87161))}
    finally:
        donor.f.close()
    result = {}
    for path in sorted(RISE_PAK.parent.glob("re_chunk_000.pak*"), reverse=True):
        pak = Pak(path)
        try:
            for entry in pak.entries:
                bank = wanted.pop(entry["hashes"][1:3], None)
                if bank is None:
                    continue
                if entry["flags"] == 0:
                    pak.f.seek(entry["off"])
                    data = pak.f.read(entry["csize"])
                else:
                    data = pak.data(entry["idx"])
                if len(data) != entry["usize"]:
                    raise ValueError(f"Incomplete motion bank {bank}")
                name = f"{path.name}#{entry['idx']}"
                doc = MHR_MOTION_FORMAT_CODEC.parse(data, label=name)
                result[bank] = name, {s.motion_id: s.payload.value for s in doc.slots if s.payload}
        finally:
            pak.f.close()
        if not wanted:
            return result
    raise ValueError(f"Missing Rise motion bank(s) {wanted}")


def indexed_armor():
    with (PROJECT / "招式霸体原轨.tsv").open(encoding="utf-8-sig", newline="") as stream:
        return {int(row["GU_slot"]): row for row in csv.DictReader(stream, delimiter="\t")}


def source_tracks(motion):
    sounds, effects, rotation = [], [], []
    for seq in motion.sequences:
        for node in nodes(seq.clip.root):
            name = node.name.rsplit(".", 1)[-1]
            if "wwise" in node.name.lower():
                output = sounds
            elif "effect.script" in node.name:
                output = effects
            elif name == "ChargeAxeChainsawRunTrack":
                output = rotation
            else:
                continue
            props = []
            for prop in node.properties:
                if not prop.keys:
                    continue
                # Preserve each key, including loop stop IDs, movement/footstep
                # culling categories, conditional landing tracks and VFX bounds.
                keys = ",".join(f"{k.frame:g}={k.value}" for k in prop.keys)
                props.append(f"{prop.name}({keys})")
            if props:
                output.append(name + " " + " ".join(props))
    return tuple(" | ".join(items) or "—" for items in (sounds, effects, rotation))


def compare_sound(entries, shield, direct, bindings, slot=None):
    counts = Counter()
    for entry in entries:
        for seq in entry.sequences:
            for node in nodes(seq.clip.root):
                if "wwise" not in node.name.lower():
                    continue
                for prop in node.properties:
                    if prop.name in ("_TriggerId", "_StopTriggerId", "_ActionType", "_Enable") and prop.keys:
                        for key in prop.keys:
                            if key.value == 0xffffffff:
                                continue
                            if prop.name in ("_TriggerId", "_StopTriggerId") and key.value in WIND_SOUND_KEYS:
                                counts["风声按范围省略"] += 1
                                continue
                            if (node.name == BAKED_SOUND_TRIGGER and prop.name == "_TriggerId"
                                    and key.value == EMPTY_BAKED_SOUND_NAME):
                                counts["原轨空名称"] += 1
                                continue
                            if (node.name == "snow.wwise.SoundTriggerTracks" and prop.name == "_TriggerId"
                                    and key.value == FIELD_SILENT_TRIGGER):
                                counts["原事件 Wwise Silence"] += 1
                                continue
                            trigger = str(key.value)
                            route = direct.get((key.frame, trigger))
                            if (not route and node.name == "snow.wwise.SoundLoopTriggerTracks" and
                                    prop.name == "_TriggerId" and key.value == GROUND_IMPACT_TRIGGER and
                                    key.frame == 134. and (109., trigger) in direct):
                                route = "砸地单次声区间终点"
                            if (not route and node.name == "snow.wwise.SoundLoopTriggerTracks" and
                                    prop.name == "_TriggerId" and key.value == SWORD_READY_TRIGGER and
                                    key.frame == SWORD_READY_RANGE[1] and (SWORD_READY_RANGE[0], trigger) in direct):
                                route = "蓄力单次声区间终点"
                            if not route:
                                wel = bindings.get(trigger, "")
                                if prop.name == "_TriggerId" and wel == STANDARD_FOOTSTEP_EVENT:
                                    # A donor key is not evidence of a native event on the
                                    # imported carrier. Gait stops have their own material cues.
                                    gait = (slot in (238, 276) or (slot is not None and
                                            (347 <= slot <= 350 or 352 <= slot <= 357 or
                                             362 <= slot <= 366 or 372 <= slot <= 395)))
                                    if gait and key.value in (141874946, 1955087591):
                                        route = "盾斧按实际步态落脚调用 GU 地表声，起步转循环后由循环接管"
                                    else:
                                        route = "共通脚步原轨，需按动作实测"
                                elif prop.name == "_TriggerId" and key.value in (1284387802, 1610449024):
                                    route = "共通地表附加声按范围省略"
                                elif "pl_attribute.wel" in wel:
                                    route = "地表/材质条件待逐键比对"
                                elif "pl_equip.wel" in wel:
                                    route = ("防具摩擦声按范围省略" if key.value in ARMOR_RUSTLE_KEYS
                                             else "装备条件待逐键比对")
                                elif "voice" in wel or "Voice" in node.name:
                                    route = "语音条件或节拍有差异"
                                elif "Loop" in node.name:
                                    route = "其他循环待直配"
                                elif "→" not in wel:
                                    route = "WEL未解"
                                else:
                                    route = "有源事件，未逐键直配"
                            counts[route] += 1
    for frame, trigger, _, end in shield:
        counts["独立装备循环" if end is not None else direct.get((frame, str(trigger)), "无逐键映射")] += 1
    return " / ".join(f"{k} {n}" for k, n in counts.items()) or "原轨无声音键"


def compare_visual(entries, routed, local_source_feedback):
    counts = Counter()
    for entry in entries:
        for seq in entry.sequences:
            for node in nodes(seq.clip.root):
                if "effect.script" not in node.name:
                    continue
                for prop in node.properties:
                    if prop.name not in ("EffectId", "ElementId") or not prop.keys:
                        continue
                    key = prop.keys[0]
                    if key.value == "50-502":
                        result = "原纹理持续盾火花主层"
                    elif key.value == "50-510":
                        result = "原纹理锯刃丝带" if local_source_feedback else "GU盾缘区间"
                    elif key.value == "50-503" and local_source_feedback:
                        result = "原纹理持续剑火花主层"
                    elif key.value == "50-70" and local_source_feedback and (key.frame, str(key.value)) in routed:
                        result = "原纹理反击充能主环及双闪"
                    elif re.fullmatch(r"50-[123][0-5]", str(key.value)):
                        result = "原电光纹理、分组时序与挂点" if local_source_feedback else "瓶型/红盾条件下GU元素光近似"
                    elif local_source_feedback and key.value == "50-100" and (key.frame, str(key.value)) in routed:
                        result = "原版五股蒸汽网格侧投影，跟随盾关节"
                    elif key.value == "50-0" and (key.frame, str(key.value)) in routed:
                        result = "原纹理整体排壳火花，省略细层"
                    elif (local_source_feedback and key.value in ("50-500", "50-501") and
                          (key.frame, str(key.value)) in routed):
                        result = "本机原纹理单发火花主闪"
                    elif (local_source_feedback and node.name.endswith("EPVExpertAutoIsLandingRangeTrack") and
                          key.value in (0, 10, 30)):
                        result = "落地条件轨的地表细粒子按范围省略"
                    elif local_source_feedback and key.value in ("0-0", "0-11", "0-20", "0-50"):
                        result = "脚下尘水碎屑按范围省略"
                    elif (key.frame, str(key.value)) in routed:
                        result = "GU动作轨替代"
                    else:
                        result = "无逐轨直配，见条件特效"
                    counts[result] += 1
    return " / ".join(f"{k} {n}" for k, n in counts.items()) or "原动作无独立视觉轨"


def main(output, local_source_feedback=False):
    banks = effective_banks()
    armor = indexed_armor()
    with (PROJECT / "招式声音触发与WEL.tsv").open(encoding="utf-8-sig", newline="") as stream:
        bindings = {row["TriggerId"]: row["WEL→Wwise事件（保留全部命中）"]
                    for row in csv.DictReader(stream, delimiter="\t")}
    gu = defaultdict(lambda: [[], []])
    direct_sound, routed_fx, shield = defaultdict(dict), defaultdict(set), defaultdict(list)
    for slot, frame, trigger, event, end in shield_sound_keys():
        shield[slot].append((frame, trigger, event, end))
    mounts = {BLADE: "刃", SHIELD: "盾", CHARGE_START: "蓄力起", CHARGE_END: "蓄力止", GROUND: "地面"}
    for slot, frame, kind, value, motion, key, event, bank in sorted(
            feedback_timeline(timeline(local_source_feedback=local_source_feedback))):
        if local_source_feedback and kind == GROUND:
            continue
        if local_source_feedback and key in ("shared_swap_sweep", "shared_swap_accent"):
            continue
        if kind == WALL_SOUND:
            gu[slot][0].append(f"F{frame:g} 原作墙面接触声（按 GU 墙面碰撞材质选原 WEM）")
            direct_sound[slot][frame, key] = "壁跑翻缘按原作墙面分派表选原声"
            continue
        if kind in (LIGHT_TERRAIN, TERRAIN_SOUND) and value == GROUND_LANDING:
            gu[slot][0].append(f"F{frame:g} 原作落地声（按 GU 地表编号选原 WEM）")
            direct_sound[slot][frame, key] = "落地按原作地表分派表选原声"
            continue
        if kind == LIGHT_TERRAIN and value == GROUND_ROLL:
            gu[slot][0].append(f"F{frame:g} 原作翻滚撞地声（按 GU 地表编号选原 WEM）")
            direct_sound[slot][frame, key] = "翻滚按原作地表分派表选原声"
            continue
        if kind in (LIGHT_TERRAIN, TERRAIN_SOUND) and value == GROUND_GUARD:
            gu[slot][0].append(f"F{frame:g} 原作格挡后退地表声（按 GU 地表编号选原 WEM）")
            direct_sound[slot][frame, key] = "格挡后退按原作地表分派表选原声"
            continue
        if kind == LIGHT_TERRAIN and value == GROUND_STOP:
            gu[slot][0].append(f"F{frame:g} 原作收步声（已核对的地表选择原 WEM）")
            direct_sound[slot][frame, key] = "收步已核对地表按原作选声"
            continue
        if kind == TERRAIN_SOUND:
            gu[slot][0].append(f"F{frame:g} 原作滑步撞地声（按 GU 地表编号选原 WEM）")
            direct_sound[slot][frame, key] = "按原作地表分派表选原声"
            continue
        if kind == SCROLL_FOOTSTEP:
            gu[slot][0].append(f"F{frame:g} 手动疾替原作脚步声（按 GU 地表编号选原 WEM）")
            direct_sound[slot][frame, key] = "手动疾替按原作地表分派表选原声"
            continue
        if kind == FIELD_SOUND:
            first, count = field_sound_range(int(event), slot)
            numbers = f"{first}–{first + count - 1}" if count > 1 else str(first)
            material = int(event) == SLIDE_MATERIAL_EVENT
            name = "滑步材质" if material else "动作"
            gu[slot][0].append(f"F{frame:g} 翔虫库原作{name}声请求{numbers}")
            direct_sound[slot][frame, key] = "滑步材质原声同帧" if material else "共通动作原声同帧"
            continue
        if kind == WEAPON:
            if slot == 291 and frame == 14 and key == "3116064345":
                direct_sound[slot][frame, key] = "超出原动作末帧"
                gu[slot][0].append("F14 原轨键，动作 F11 已换段")
                continue
            first, count = sound_range(slot, int(event) if event != "-" else None)
            target = f"原声请求{first}–{first + count - 1}" if count > 1 else f"原声请求{first}"
            text = target if count else f"GU请求{value}"
            direct_sound[slot][frame, key] = "原声同帧" if count else "GU同帧替代"
            if local_source_feedback and event == str(SWORD_READY_EVENT):
                text = "炎火铁盾斧Ⅰ WEM 452256566／独立音库请求7"
                if bank == 100 and motion == 104 and key == str(SWORD_READY_TRIGGER):
                    text += "（F25 或中段进入时播放，离开准备段送停止请求16）"
                    direct_sound[slot][SWORD_READY_RANGE[1], key] = "蓄力区间结束与换段停声"
            elif key.isdigit() and (slot, frame, int(key)) in VENT_BEATS and not local_source_feedback:
                text = f"曙光同武器蒸汽B请求{STEAM_B_REQUEST}（旧库回退GU{GP_VENT_SOUND}）"
                direct_sound[slot][frame, key] = "曙光同武器喷气替代"
            elif bank == 100 and motion == 104 and key == str(SWORD_READY_TRIGGER):
                text = "GU原版蓄力请求81/82/83/84（按蓄力阶段）"
                direct_sound[slot][frame, key] = "GU原生蓄力序列"
        elif kind == VOICE:
            text = f"GU语音{value}"
            direct_sound[slot][frame, key] = "GU同帧语音"
        elif kind == CASING:
            if not local_source_feedback:
                continue
            text = "本机原作盾面排壳火花 UID16018"
            routed_fx[slot].add((frame, key))
        elif kind == SPARK:
            mount = "盾" if value else "刃"
            text = f"{mount} 原作单发火花 UID16019" if local_source_feedback else f"{mount} UID650"
            routed_fx[slot].add((frame, key))
        elif local_source_feedback and key == "50-503" and kind in (CHARGE_START, CHARGE_END):
            layer = "GU 剑蓄力 UID500" if slot in (193,199,286) else "剑蓄力原纹理主层 UID16002"
            text = layer + (" 起" if kind == CHARGE_START else " 止")
            routed_fx[slot].add((frame, key))
        else:
            if kind == STEAM:
                text = "盾面五股蒸汽与主闪（原网格侧投影）" if local_source_feedback else "盾面蒸汽"
            else:
                text = f"{mounts[kind]} UID{value}"
            routed_fx[slot].add((frame, key))
            if local_source_feedback and slot == 246 and key == "50-70":
                frame += 10
                text = "完全充能反击实挡后原纹理主环 UID16011、盾面双闪 UID16025–16026"
        gu[slot][int(kind not in (WEAPON, VOICE))].append(f"F{frame:g} {text}")

    if local_source_feedback:
        for _, _, slot, _, _ in SWAP_BEATS:
            gu[slot][0].extend(("F0 独立疾替库请求0（合气受理）", "疾替起手后F39 独立疾替库请求1（回收）"))
            gu[slot][1].extend(("F0 合气受付 UID16015 及八条随身丝带", "疾替起手后F40/48/50 回收光 UID16012–16014"))
        for slot in (25, 31):
            gu[slot][0].append("合气命中 F0 独立疾替库请求2及3–5择一、F1 请求6，接触时保留GU成功语音")
            gu[slot][1].append("合气命中 F0 UID16016–16017，手动后撤沿用 GU 光迹")
        gu[84][0].append("地面榴弹实测在砸点及各瓶爆点播放 WEM 104656470")
        gu[84][1].append("独立瓶爆 250:230–235 的主层，水为带贴图折射")
        for slot in (86, 101, 114):
            gu[slot][0].append("榴弹／水瓶按实际弹体播放共用附着蓄电声及各自的原版爆炸声")
        gu[86][1].append("命中有瓶时附着弹体显示 250:200/201 蓄电主层，之后逐次提交 250:210–215，榴弹三爆实测")
        gu[67][1].append("A 引爆提交 250:600–605 主层，榴弹及水瓶实测")

    rows = []
    for bank, mot, slot in sorted(motion_sources(100, 0, 4), key=lambda row: row[2]):
        ids = [mot]
        use = "原动作"
        if slot in FIELD_DIRECTIONAL_STARTS:
            left, right, weight, _end = FIELD_DIRECTIONAL_STARTS[slot]
            ids = [right] if weight == 1 else list(dict.fromkeys((left, right)))
            use = f"方向起步插值，右叶权重 {weight:g}"
        elif slot == MEDICINE_POSE_SLOT:
            use = "饮用姿势的底层动作，叠加 GU 道具事件"
        entries = [banks[bank][1][i] for i in ids]
        if local_source_feedback:
            if (bank, mot) in WIRE_LOOKUP_MISSES:
                frame, trigger, observed = WIRE_LOOKUP_MISSES[bank, mot]
                if observed:
                    direct_sound[slot][frame, str(trigger)] = "原版实测查表无记录"
                    gu[slot][0].append(f"F{frame:g} 原版查无声音条目，保留静默")
                else:
                    direct_sound[slot][frame, str(trigger)] = "同键在本机原版容器缺项，本分支待实测"
        scroll_evade = bank == 100 and mot in SCROLL_EVADE_MOTIONS
        wire_landing_slide = bank == 4 and mot in (4, 10, 12, 13, 14, 66, 67)
        sword_slide = bank == 100 and mot in (112, 113, 114, 115)
        if local_source_feedback and scroll_evade:
            gu[slot][1].append("手动疾替先驱保留 GU 光迹")
        if local_source_feedback and (scroll_evade or wire_landing_slide or sword_slide):
            kind = "SoundLoopTriggerMaterialCheckTracks" if scroll_evade else "SoundLoopTriggerTracks"
            label = ("疾替滑步原声起止轨" if scroll_evade else
                     "剑滑步原声及其结束键" if sword_slide else "疾翔落地滑步原声起止轨")
            stop_id = 0xffffffff if sword_slide else 1522168851
            for seq in entries[0].sequences:
                for node in nodes(seq.clip.root):
                    if node.name != "snow.wwise." + kind:
                        continue
                    tracks = {prop.name: prop.keys for prop in node.properties}
                    starts = [key.frame for key in tracks["_TriggerId"] if key.value == 4201580711]
                    if not starts:
                        continue
                    stops = [key.frame for key in tracks["_StopTriggerId"] if key.value == stop_id]
                    if len(starts) != 2 or starts != stops:
                        raise ValueError(f"Unexpected material slide keys for MOT{mot}")
                    for frame in starts:
                        direct_sound[slot][frame, "4201580711"] = label
                        if not sword_slide:
                            direct_sound[slot][frame, str(stop_id)] = label
                    gu[slot][0].append(f"F{min(starts):g} 疾替库请求8（陆地）/9–11（水面），F{max(stops):g} 启动淡出")
        values = [source_tracks(entry) for entry in entries]
        def combine(column):
            if len(ids) == 1:
                return values[0][column]
            return " // ".join(f"MOT{i} {v[column]}" for i, v in zip(ids, values))
        state = armor[slot]
        equipment = []
        for frame, trigger, event, end in shield[slot]:
            span = f"F{frame:g}" if end is None else f"F{frame:g}–{end:g}"
            equipment.append(f"{span} {trigger}→{event}")
            if end is not None:
                first, _ = sound_range(slot, event)
                gu[slot][0].append(f"{span} 盾循环请求{first}/{first+1}")
        fx_raw = combine(1)
        if "50-502" in fx_raw:
            gu[slot][1].append("50-502 区间 GU 盾火花 0x3E82")
        if "50-510" in fx_raw:
            gu[slot][1].append("50-510 区间 GU 双弧 0x3E81、光点 0x3E70" +
                               ("，双弧取原作 30_0000 纹理" if local_source_feedback else ""))
        if re.search(r"=50-[123][0-5](?!\d)", fx_raw):
            if local_source_feedback:
                families = ("40_0001 小放电", "40_0001 剑强化", "50_0001 放电")
                for family, label in enumerate(families, 1):
                    if re.search(rf"=50-{family}[0-5](?!\d)", fx_raw):
                        gu[slot][1].append(f"50:{family}0–{family}5，{label}电光主层，按瓶型和动作条件显示")
            else:
                gu[slot][1].append("按源过滤页及当前瓶型择一显示 0x3E83–0x3E88")
        if any(v[2] != "—" for v in values):
            gu[slot][1].append("电锯强化时按原作开关加长盾缘弧")
        if (int(state["Rise_bank"]), int(state["Rise_MOT"])) != (bank, mot):
            raise ValueError(f"Armor source differs for slot {slot}")
        rows.append((slot, bank, "+".join(map(str, ids)), "/".join(f"{e.end_frame:g}" for e in entries),
                     use, state["FSM_paths"], state["FSM_nodes"], compare_sound(entries, shield[slot], direct_sound[slot], bindings, slot),
                     combine(0), " | ".join(equipment) or "—", " | ".join(gu[slot][0]) or "—",
                     compare_visual(entries, routed_fx[slot], local_source_feedback), fx_raw, " | ".join(gu[slot][1]) or "—", combine(2),
                     state["Source_armor"], state["GU_armor"], state["Source_guard"], banks[bank][0]))
    slots = {row[0] for row in rows}
    if len(slots) != len(rows) or not slots <= set(armor):
        raise ValueError("Slot inventory differs from the armor audit")
    if historical_slots := sorted(set(armor) - slots):
        print(f"Armor reference slots outside the current motion donors: {historical_slots}")
    with output.open("w", encoding="utf-8-sig", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(("GU槽","原作Bank","原作MOT","源动作结束帧","动作用途","原作动作路径","FSM节点","声音逐键核对",
                         "原作人体声音轨（帧=值）","原作装备盾声音轨","GU逐帧音效与语音","视觉逐轨核对",
                         "原作视觉轨（帧=值）","GU动作特效（其他特效见状态与资源表）",
                         "原作盾转开关","原作霸体","GU霸体","格挡轨","源PAK"))
        writer.writerows(rows)
    print(f"{len(rows)} unique ported slots; bank sources " + ", ".join(f"{bank}: {info[0]}" for bank, info in banks.items()))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=PROJECT / "逐招音效特效与霸体核对.tsv")
    parser.add_argument("--local-source-feedback", action="store_true", help="report the optional local bank routing")
    args = parser.parse_args()
    main(args.out, args.local_source_feedback)
