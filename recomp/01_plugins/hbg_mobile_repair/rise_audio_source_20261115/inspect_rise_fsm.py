"""Inspect only the already extracted Rise FSM and effect-provider resources.

Build-specific layout from reviewed research/re_engine_lib/{Bhvt,Motfsm2}File.cs;
RSZ schemas from research/rszmhrise.json, validated against every type CRC.
"""
from pathlib import Path
import json
import struct

ROOT = Path(__file__).resolve().parent
META = json.loads((ROOT / "research/rszmhrise.json").read_text())
FSM = ROOT / "extracted/natives/stm/player/fsm/longsword/longsword.motfsm2.43"


def parse_rsz(d, base, *, schemas=META):
    magic, ver, oc, ic, uc, _, io, data_offset, uo = struct.unpack_from("<4s5I3Q", d, base)
    assert magic == b"RSZ" + bytes(1) and ver == 16
    assert 0 < ic < 50000 and uc < ic
    types = [struct.unpack_from("<II", d, base + io + i * 8) for i in range(ic)]
    user = {struct.unpack_from("<I", d, base + uo + i * 16)[0] for i in range(uc)}
    pos = base + data_offset
    fmts = {"Bool": "?", "U32": "I", "S32": "i", "F32": "f",
            "U16": "H", "S16": "h", "U64": "Q", "Object": "I",
            "UserData": "I", "Vec3": "4f", "Vec4": "4f", "Float2": "2f",
            "Quaternion": "4f", "Guid": "16B", "GameObjectRef": "16B",
            "U8": "B", "S8": "b", "Color": "4B"}

    def align(n):
        nonlocal pos
        pos = (pos + n - 1) // n * n

    def get(f):
        nonlocal pos
        typ = f["type"]
        align(f["align"])
        if typ in ("Resource", "String"):
            n = struct.unpack_from("<I", d, pos)[0]
            pos += 4
            assert n < 20000, (hex(pos), f, n)
            value = d[pos:pos + n * 2].decode("utf-16le").rstrip(chr(0))
            pos += n * 2
            return value
        if typ == "Data":
            value = d[pos:pos + f["size"]].hex()
            pos += f["size"]
            return value
        fmt = fmts[typ]
        assert struct.calcsize("<" + fmt) == f["size"], f
        value = struct.unpack_from("<" + fmt, d, pos)
        pos += struct.calcsize("<" + fmt)
        return value[0] if len(value) == 1 else list(value)

    out = []
    for i, (typ, crc) in enumerate(types):
        schema = schemas[format(typ, "x")]
        assert int(schema["crc"], 16) == crc, (i, schema["name"])
        if i in user:
            out.append(dict(index=i, type=schema["name"], userdata=True))
            continue
        vals = {}
        start = pos
        for f in schema["fields"]:
            if f["array"]:
                align(4)
                n = struct.unpack_from("<I", d, pos)[0]
                pos += 4
                assert n < 10000, (i, schema["name"], f["name"], n, hex(pos))
                vals[f["name"]] = [get(f) for _ in range(n)]
            else:
                vals[f["name"]] = get(f)
        assert pos <= len(d)
        out.append(dict(index=i, type=schema["name"], offset=hex(start), fields=vals))
    return out, pos


def parse_nodes(d, *, include_state_events=False, include_tags=False):
    base = 64
    assert d[4:8] == b"mfs2" and d[base:base + 4] == b"BHVT"
    pos = base + struct.unpack_from("<Q", d, base + 8)[0]
    strings = base + struct.unpack_from("<Q", d, base + 104)[0] + 4

    def read(fmt):
        nonlocal pos
        s = struct.Struct("<" + fmt)
        values = s.unpack_from(d, pos)
        pos += s.size
        return values[0] if len(values) == 1 else values

    def array(n):
        assert 0 <= n < 10000, (hex(pos), n)
        return [read("I") for _ in range(n)]

    def two(k):
        n = read("i")
        assert 0 <= n < 500, (hex(pos), n)
        return [array(n) for _ in range(k)]

    count = read("I")
    out = []
    for _ in range(count):
        start = pos
        ident, name_index, parent = read("Q"), read("i"), read("Q")
        children = two(3)
        selector = read("i")
        array(read("i"))
        read("I")
        actions = two(2)
        read("i")
        attr = read("H")
        tags = []
        if attr & 0x20:
            read("H")
            read("II")
            tags = array(read("i"))
            read("??")
        else:
            read("H")
        n = read("I")
        state_events = [array(read("I")) for _ in range(n)]
        states = [array(n) for _ in range(5)]
        n = read("I")
        for _ in range(n):
            array(read("I"))
        transitions = [array(n) for _ in range(3)]
        allstates = two(5) if not attr & 4 else []
        read("i")
        p = strings + name_index * 2
        e = p
        while d[e:e + 2] != bytes(2):
            e += 2
            assert e < len(d)
        name = d[p:e].decode("utf-16le")
        out.append(dict(id=ident, name=name, parent=parent, at=hex(start), children=children,
                        selector=selector, actions=actions, states=states,
                        transitions=transitions, allstates=allstates))
        if include_tags:
            out[-1]["tags"] = tags
        if include_state_events:
            out[-1]["state_events"] = state_events
    return out, pos


if __name__ == "__main__":
    data = FSM.read_bytes()
    nodes, end = parse_nodes(data)
    base = 64 + struct.unpack_from("<Q", data, 64 + 16)[0]
    actions, end = parse_rsz(data, base)
    next_section = 64 + struct.unpack_from("<Q", data, 64 + 24)[0]
    assert 0 <= next_section - end < 16 and not any(data[end:next_section])
    for name, report in (("fsm_nodes.json", nodes), ("fsm_actions.json", actions)):
        (ROOT / name).write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf8")
        print(name, len(report))
    prefabs = ROOT / "extracted/natives/stm/vfx/provider/epv_pl/epv_l-swd"
    for path in prefabs.glob("*.pfb.17"):
        data = path.read_bytes()
        records, end = parse_rsz(data, data.index(b"RSZ" + bytes(1)))
        assert end == len(data), (path.name, hex(end), hex(len(data)))
        out = ROOT / (path.name + ".json")
        out.write_text(json.dumps(records, ensure_ascii=False, indent=2), encoding="utf8")
        print(out.name, len(records))
