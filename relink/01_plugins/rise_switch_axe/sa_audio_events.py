"""Sunbreak Switch Axe program sounds. Keep each WEL row, including shared triggers."""
from collections import defaultdict
from pathlib import Path
import struct


def bindings(paths):
    out = defaultdict(list)
    for path in paths:
        b = path.read_bytes()
        if len(b) < 516 or (len(b) - 516) % 62:
            raise ValueError(f"Unexpected WEL layout in {path.name}")
        for row, offset in enumerate(range(516, len(b), 62)):
            trigger, event = struct.unpack_from("<II", b, offset)
            if trigger != 0xffffffff:
                out[trigger].append((path.name, row, event))
    return out


# The logger reports the outgoing pose. Each motion EPV is evaluated on the
# next simulation update. The phial marker instead follows a real contact.
JET_KEYS = ((117, 2, 50), (117, 61, 51), (119, 0, 50),
            (145, 0, 50), (145, 90, 51), (151, 93, 52),
            (168, 45, 54), (185, 50, 5000))
# Original trigger, event, activation and selected voice. Several WEL rows
# legitimately share one trigger. Keep the two actions of 3221981207 together.
CALLS = (
    (3269438806, 2817556911, 'PAGE_PRESS', '疾替受理'),
    (3581233215, 3221981207, 'TWO', '金刚连斧启动或反击释放'),
    (3980404286, 1132506516, 'PULL', '疾翔牵引，含空中水平疾翔 80 F1 与瞄准疾翔 83 F2'),
    (3869429809, 3225460223, 'HANG', '悬停 62 F6 持续至脱离'),
    (3607295004, 1820840108, 'CATCH', '悬停 62 F9 挂住'),
    (2008494067, 1360205634, 'CHIRP', '悬停 62 F17/140/261'),
    (3705515101, 3989849300, 'UNHOOK', '离开悬停，停止虫鸣后播放尾音'),
    (2017868554, 1992402952, 'AIKI_THREAD', '回虫就绪，三选一'),
    (529084628, 3835871042, 'BRACE', '反击架势起音'),
    (529084628, 3095018955, 'COIL', '反击架势电流'),
    (2922695552, 817228823, 'SURGE', '进入剑形态'),
    (2922695552, 3095018955, 'COIL', '剑形态电流'),
    (538118380, 817228823, 'SURGE', '高出力剑形态'),
    (538118380, 3095018955, 'COIL', '高出力剑形态电流'),
    (94451490, 817228823, 'SURGE', '高出力回斧'),
    (94451490, 3095018955, 'COIL', '高出力斧形态电流'),
    (3428717529, 3628310333, 'JET', '飞翔龙剑 168 F45'),
    (42753727, 3628310333, 'PIN', '飞翔龙剑挂标'),
    (2714477035, 3628310333, 'JET', '压缩解放 151 F93'),
    (2194594404, 3628310333, 'JET', '反击成功 185 F50'),
    (326595082, 99774188, 'RECHARGE', '斩击充能 164/165 F90'),
    (4110303582, 3264761182, 'COUNTER', '反击释放 184 F23'),
    (2479328861, 133008622, 'SUCCESS', '反击成功 185 F2'),
    (2988208162, 1482539075, 'COUNTER_BLAST', '反击瓶爆'),
    (2572850732, 1482539075, 'FINISH', '压缩终爆'),
    (2290264301, 1316585879, 'FOLLOW', '高出力瓶追击'),
)


def append_voices(d, run, db, init, media, layout, pitch, ids, extra, catalog, cues):
    import feedback_source as fs
    from build_weapon_audio import RISE_PAK, read_dump
    folder = run / 'sa_program_media'
    folder.mkdir(exist_ok=True)
    sources = ['sound/asset/ui/ui_common_khk/eventlist/ui_common_khk.wel.11',
               'sound/wwise/ui_com_khk.bnk.2.nsw', 'sound/wwise/ui_com_khk_media.bnk.2.nsw']
    sources.append('player/mot/plc_wire_004.motlist.528')
    needed = [s for s in sources if not (folder / Path(s).name).is_file()]
    if needed:
        for path, blob in read_dump(RISE_PAK.parent, needed).items():
            (folder / Path(path).name).write_bytes(blob)
    refs = bindings([*d.glob('*.wel.11'), folder / 'ui_common_khk.wel.11'])
    # A range ends on 62 F404 and a second one starts on 63 F0.
    # They own the same sustained sound, including the same stop pair.
    motion = folder / 'plc_wire_004.motlist.528'
    wire = fs.codec.parse(motion.read_bytes(), label=motion.name)
    keys = set()
    for slot in wire.slots:
        if slot.motion_id not in (62, 63, 80, 83) or not slot.payload:
            continue
        for seq in slot.payload.value.sequences:
            for node in fs.nodes(seq.clip.root):
                for prop in node.properties:
                    if prop.name not in ('_TriggerId', '_StopTriggerId'):
                        continue
                    for key in prop.keys:
                        if any(f == 'pl_wire_action.wel.11' for f, _, _ in refs.get(key.value, ())):
                            keys.add((slot.motion_id, int(key.frame), prop.name == '_StopTriggerId', key.value))
    expected = {(m, f, stop, 3705515101 if stop else 3869429809)
                for m, f in ((62, 6), (62, 404), (63, 0), (63, 261)) for stop in (False, True)}
    expected.update((62, f, False, 3607295004 if f == 9 else 2008494067) for f in (9, 17, 140, 261))
    expected.update(((80, 1, False, 3980404286), (83, 2, False, 3980404286)))
    if keys != expected:
        raise ValueError(('Check Bank 4 travel events', keys ^ expected))
    ui = fs.graph(folder, folder, 'ui_com_khk')
    ui_media = fs.bank_media((folder / 'ui_com_khk_media.bnk.2.nsw').read_bytes())
    # Request 22 uses the weapon branch of the same switch, WEL row 14.
    if [e for _, _, e in refs[1411771841]] != [3764632180, 2864767711]:
        raise ValueError('Blade switch changed')
    for mid, frame, key in JET_KEYS:
        if not any(t[:4] == (mid, frame, 1, key) for t in cues):
            raise ValueError(('Missing EPV key', mid, frame, key))
    if len(layout) != 45:
        raise ValueError('Keep previous private voice numbers stable')

    def add(name, event, expected, cents=None):
        graph = ui if event == 2817556911 else db
        bank = ui_media if graph is ui else media
        leaves = fs.leaves(graph, event)
        wems = tuple(fs.fields(graph[node], 'sourceID')[0] for node in leaves)
        if wems != expected:
            raise ValueError((name, event, wems))
        first = len(layout)
        ids[name] = first
        ids.setdefault(event, first)
        extra[name] = name
        for node, wem in zip(leaves, wems):
            mix = fs.hierarchy(graph, init, node)
            gain = min(0., mix['actor_db'] + mix['bus_db']) - 2
            n = len(layout)
            alias = 4000000000 + n
            if alias in media:
                raise ValueError('Duplicate voice key')
            media[alias] = bank[wem]
            layout[n] = [(alias, gain)]
            pitch[alias] = mix['pitch_cents'] if cents is None else cents
            catalog.append([n, event, event, wem, gain, pitch[alias]])

    add('TWO', 3221981207, (558746145, 4065284))
    add('PAGE_PRESS', 2817556911, (647096625,))
    add('COIL', 3095018955, (710751726,))
    # One request per sound owner. Neither the pin nor the pressure jet
    # can cut off a contact, finisher or each other. Source range ±50 cents.
    add('JET', 3628310333, (451240158,), 21)
    add('PIN', 3628310333, (451240158,), -34)
    add('JET_ALT', 3628310333, (451240158,), -17)
    add('HANG', 3225460223, (386865066,))
    add('CATCH', 1820840108, (937169497,))
    add('CHIRP', 1360205634, (600994906,))
    add('UNHOOK', 3989849300, (37128694,))
    if [e for _, _, e in refs[3705515101]] != [1710587905, 3989849300]:
        raise ValueError('Hang release must stop its own loop and play the tail')
    for start, end in ((3095018955, 1598305981), (3225460223, 1710587905)):
        loop_node, = fs.leaves(db, start)
        parent, = fs.fields(db[loop_node], 'DirectParentID')
        stop, = fs.fields(db[end], 'ulActionID')
        if db[stop].get('name') != 'CAkActionStop' or fs.fields(db[stop], 'idExt') != [parent]:
            raise ValueError(('Wrong loop stop owner', start, end))
    mapping = []
    for trigger, event, name, condition in CALLS:
        source, = [(file, row) for file, row, e in refs[trigger] if e == event]
        first = ids[extra[name]]
        count = 3 if name == 'AIKI_THREAD' else 2 if name in ('TWO', 'COUNTER_BLAST', 'FINISH') else 1
        for index in range(first, first + count):
            if catalog[index][1] != event:
                raise ValueError((condition, index))
            mapping.append([trigger, *source, event, index, catalog[index][3], condition])
    fs.table(fs.DATA/'程序音效.csv', '触发号 WEL 行 事件 请求 WEM 条件', mapping)
