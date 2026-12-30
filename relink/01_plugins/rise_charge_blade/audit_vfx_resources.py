"""Resolve the effect providers referenced by all ported Charge Blade motion leaves."""
import argparse
import csv
from collections import defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace

from audit_move_feedback import effective_banks
from build_counter_bursts import document_data, read_efx
from build_motions import FIELD_DIRECTIONAL_STARTS, PROJECT, RISE_PAK, ROOT, motion_sources
from rise_hud_inputs import read_dump
from tools.cli.formats.rsz import query

PROVIDER = "vfx/provider/epv_pl/epv_{}/epvs-mot_0004_{}_00_0000.pfb.17"
REGISTRY = ROOT / ".tools/reasy-8c35b7c/source/resources/data/dumps/rszmhrise.json"


def motion_effects():
    banks = effective_banks()
    bindings = defaultdict(list)
    for bank, motion, slot in motion_sources(100, 0, 4):
        ids = [motion]
        if slot in FIELD_DIRECTIONAL_STARTS:
            left, right, weight, _ = FIELD_DIRECTIONAL_STARTS[slot]
            ids = [right] if weight == 1 else list(dict.fromkeys((left, right)))
        for donor in ids:
            for sequence in banks[bank][1][donor].sequences:
                for index, track in enumerate(sequence.clip.root.children):
                    if track.name != "via.effect.script.VFXRangeTrack":
                        continue
                    for prop in track.properties:
                        if prop.name != "EffectId" or not prop.keys:
                            continue
                        values = {k.value for k in prop.keys}
                        if len(values) != 1:
                            raise ValueError(f"Changed effect ID mid-range in bank {bank} MOT {donor}")
                        frames = "–".join(f"{key.frame:g}" for key in prop.keys)
                        meta = sequence.tracks[index]
                        mask = " ".join(f"p{i}=0x{getattr(meta, f'filter_page{i}'):X}" for i in range(6)
                                        if getattr(meta, f"filter_page{i}"))
                        bindings[prop.keys[0].value].append(f"{slot}({bank}/{donor} F{frames}"
                                                            + (f" {mask}" if mask else "") + ")")
    return bindings


def provider_records(path, data, directory):
    temp = directory / Path(path).name
    temp.write_bytes(data)
    result = query(SimpleNamespace(source=temp, registry=REGISTRY, limit=10000,
                                   klass=None, type_id=None, instance=None, field=None, strings=None))
    instances = {o["instance"]: {k: v["value"] for k, v in o["fields"].items()} for o in result["instances"]}
    for entry in instances.values():
        if "GroupNameParameters" not in entry or "v0" not in entry:
            continue
        groups = [instances[i] for i in entry["GroupNameParameters"] if instances[i]["Enable"]]
        parameters = []
        for i in entry["ExternParameters"]:
            parameter = instances[i]
            value = parameter["Color"]
            parameters.append("{}={} (resource {})".format(parameter["Name"],
                tuple(value[c] for c in "rgba") if parameter["Type"] == 1 else parameter["Value"],
                parameter["ResourceIndex"]))
        yield entry, [(g["GroupNameLv0"], g["GroupNameLv1"]) for g in groups], "; ".join(parameters)


def summarize(doc, groups):
    selected = []
    for group in doc["groups"]:
        name = group["name"].split("&&&")
        # Some providers pick the second level at run time (e.g. terrain).
        # Retain all compatible candidates and retain their real group names.
        if not groups or any(all(not want or i < len(name) and want == name[i]
                                 for i, want in enumerate(parts)) for parts in groups):
            selected.append(group)
    if doc["groups"] and not selected:
        names = " | ".join(g["name"] for g in doc["groups"])
        return ["未找到同名组；文件含 " + names, "", "", "", ""]
    indices = {i for g in selected for i in g["indices"]} if selected else range(1, len(doc["entries"]))
    types, bones, assets, life = set(), set(), set(), set()
    for i in sorted(indices):
        for a in doc["entries"][i]["attributes"]:
            kind, fields = a["type"], a["fields"]
            if kind.startswith("Type"):
                types.add(kind)
            if kind == "ParentOptions" and fields.get("BoneName"):
                bones.add(fields["BoneName"])
            for key in ("UVSPath", "MeshPath"):
                if fields.get(key):
                    assets.add(fields[key])
            if kind == "Life":
                life.add(" / ".join("–".join(str(x) for x in fields[name])
                                    for name in ("AppearFrame", "KeepFrame", "VanishFrame")))
    return [" | ".join(g["name"] for g in selected) or "无组", "; ".join(sorted(types)),
            "; ".join(sorted(bones)), "; ".join(sorted(life)), "; ".join(sorted(assets))]


def audit(output):
    keys = motion_effects()
    providers = {PROVIDER.format(stem, stem): bank for stem, bank in (("pl-cm", 0), ("c-axe", 50))}
    rows = defaultdict(list)
    with TemporaryDirectory() as directory:
        for path, data in read_dump(RISE_PAK.parent, providers).items():
            for entry, groups, parameters in provider_records(path, data, Path(directory)):
                key = f"{providers[path]}-{entry['ID']}"
                if key in keys:
                    rows[key].append((path, entry, groups, parameters))
    filenames = {f + ".2818730" for matches in rows.values() for _, entry, _, _ in matches for f in entry["v0"]}
    docs = {p: document_data(read_efx(raw, p)) for p, raw in read_dump(RISE_PAK.parent, filenames).items()}
    with output.open("w", encoding="utf-8-sig", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(("原作EffectId", "GU槽(源Bank/MOT及帧)", "源EPV", "源EFX", "EPV选择组", "附着子对象ID", "宿主关节",
                         "EPV外部参数", "播放倍率",
                         "延迟帧", "寿命帧", "结束类型", "EFX候选组", "发生器类型", "粒子关节",
                         "粒子出现/保持/消退帧（各层可选范围）", "UVS或模型"))
        for key in sorted(keys, key=lambda k: tuple(map(int, k.split("-")))):
            slots = " | ".join(dict.fromkeys(keys[key]))
            if key not in rows:
                writer.writerow((key, slots, "两份动作EPV中未找到该编号", *[""] * 14))
            for path, entry, groups, parameters in rows[key]:
                for filename in entry["v0"]:
                    asset = filename + ".2818730"
                    writer.writerow((key, slots, path, asset, "; ".join("/".join(filter(None, pair)) for pair in groups),
                                     entry["RelationChildId"], entry["JointName"], parameters, f"{entry['PlaySpeed']:g}",
                                     entry["DelayFrame"], entry["LifeFrame"], entry["EndType"],
                                     *summarize(docs[asset], groups)))
    print(f"{len(keys)} motion effect keys, {len(rows)} provider bindings, {len(docs)} EFX documents")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=PROJECT / "特效原作资源.tsv")
    audit(parser.parse_args().out)
