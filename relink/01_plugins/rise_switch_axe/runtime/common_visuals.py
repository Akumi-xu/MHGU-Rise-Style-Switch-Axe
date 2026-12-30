"""Prepare only common travel and scroll resources for the SA Runtime.

The retained source contains 23 private legacy records. They are never part
of the runtime namespace or of the dependency roots for this overlay.
"""
from pathlib import Path
import struct,sys
ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT/'01_plugins'))
from rise_shared_wire.bank import EFX,PEL,entries,dependency_closure,pel_groups,pack

def once(text,old,new):
    if text.count(old)!=1:raise ValueError(('Unexpected Switch Axe input',old[:80]))
    return text.replace(old,new)

def between(text,start,end,replacement=''):
    if text.count(start)!=1:raise ValueError(('Changed Switch Axe block',start))
    a=text.index(start)
    b=text.index(end,a+len(start))
    return text[:a]+replacement+text[b:]

def common_bank(run):
    # Preserve exactly the name used on a v2.0 install, replacing the old
    # archive as a unit. Only these known, private build targets may exist.
    source=ROOT/'02_build/制作资料/崛起风格斩斧/rise_base_wire.arc'
    bank=entries(source.read_bytes())
    pel=('effect/pel/pl/rise_base_wire',PEL)
    data=bank[pel][1]
    a,b,rows=pel_groups(data)
    if a or b or len(rows)!=149:raise ValueError('Check retained common bank')
    keep={0x4200,0x4201,0x4204,0x4205,0x592c}
    for first,n in ((0x6600,30),(0x6640,3),(0x6680,6),(0x66c0,38),(0x6b00,22),(0x6b20,22)):
        keep.update(range(first,first+n))
    records,header=[],[]
    for r in rows:
        path=r['raw'][1:r['payload']-2].decode('ascii')
        uid=r['uid']
        if uid not in keep:
            if not path.startswith(('effect/rise_sa/','effect/sanative/')):raise ValueError(path)
            continue
        keep.remove(uid)
        if not path.startswith('effect/rise_base/') or (path,EFX) not in bank:raise ValueError(path)
        name=path.split('/')[-1].upper()
        count=2 if uid in (0x4204,0x4205) else 0
        records.append(r['raw'])
        header.append(f'RISE_WIRE({name}, "{path}", 0x{uid:04x}, {count})')
    if keep or len(records)!=126:raise ValueError('Incomplete common resources')
    data=data[:16]+struct.pack('<I',len(records))+b''.join(records)
    bank[pel]=(0x40000000|len(data),data)
    used,_,missing=dependency_closure(bank,[pel],pel_groups)
    if missing or any(k[0].startswith(('effect/rise_sa/','effect/sanative/')) for k in used):
        raise ValueError('Unresolved dependency or private GU effect retained')
    arc=run/'RiseSwitchAxe/romfs/nativeNX/arc/forge/rise_base_wire.arc'
    arc.parent.mkdir(parents=True,exist_ok=True)
    files={arc:pack({k:v for k,v in bank.items() if k in used}),
           run/'rise_shared_wire.h':('\n'.join(header)+'\n').encode('ascii')}
    for target,value in files.items():
        if target.resolve()!=target or not target.is_relative_to(run):raise ValueError(target)
        tmp=target.with_suffix('.sa-stage')
        with tmp.open('xb') as out:out.write(value)
        tmp.replace(target)
    print(f'Common-only wire bank: {len(used)} members, {len(records)} groups; removed {len(rows)-len(records)} private emitters')

def build_visuals(run,private,common):
    if (run.parent!=ROOT/'02_build/latest/runs' or not (run/'.mhgu-task').is_file()
        or private.resolve()!=run/'sa_include'):raise ValueError(run)
    common_bank(run)
    # The shared dispatcher also services older builds. Specialise a private
    # include graph instead of registering their old drawing hooks or wiring
    # empty constants to active entries. Refuse upstream source drift.
    runtime=once((common/'runtime.c').read_text('utf8'),'#include "dispatch.inc"','#include "sa_dispatch.inc"')
    dispatch=once((common/'dispatch.inc').read_text('utf8'),'#include "silk.inc"','#include "sa_silk.inc"')
    dispatch=between(dispatch,'        if(cb_renderer(0xa7b580,','\n    }\n    if(!installed)return;',
                     '        install_sa_visual_gate();')
    silk=(common/'silk.inc').read_text('utf8')
    silk=once(silk,'    if(!native_strip||!native_model)return;\n','')
    silk=once(silk,'    if(!phase||!load_shared_wire())return;',
              '    if(!phase||(!weapon&&(!native_strip||!native_model||!load_shared_wire())))return;')
    silk=once(silk,'silk.manager=shared_manager;',
              'silk.manager=weapon?FIELD(Word,base,0x18509e8):shared_manager;')
    silk=once(silk,'        silk.strip=create_silk(a,silk.start,',
              '        if(weapon){silk.strip=(struct SilkObject){0};silk.bug=(struct SilkObject){0};}\n'
              '        else{\n        silk.strip=create_silk(a,silk.start,')
    silk=once(silk,'hang?SW_WIREBUG_HANG:SW_WIREBUG);','hang?SW_WIREBUG_HANG:SW_WIREBUG);\n        }')
    silk=between(silk,'static bool draw_sa_strip(', 'static void draw_strip(')
    silk=between(silk,'    if(res&&res==shared_effect[SW_SA_ORBIT]', '    if(res&&(res==shared_effect[SW_SILK_LINE]')
    silk=between(silk,'static bool sa_place_light(', 'static void draw_bug(')
    silk=between(silk,'    if(res&&(res==shared_effect[SW_SA_CHARGE]', 'if(res&&res==shared_effect[SW_AIKI])','    ')
    silk=between(silk,'    static unsigned seen;', '    native_model(g,r,p,out);')
    for name,payload in [('sa_runtime.inc',runtime),('sa_dispatch.inc',dispatch),('sa_silk.inc',silk)]:
        if 'SW_SA_' in payload or 'sa_draw_glow' in payload:raise ValueError(name)
        (private/name).write_text(payload,encoding='utf8')
