"""Extract travel emitters, scroll veil and Redirection model 44 from the local ordinary LS art input.
Keep their texture/model dependencies, isolate the emitter and PEL names."""
from pathlib import Path
import struct
from zipfile import ZipFile
from rise_shared_wire.bank import ROOT, EFX, PEL, LS, CORE, entries, dependency_closure, pel_groups, pack

def build(run):
    donor=ROOT/'02_build/成品MOD/崛起风格太刀/v1.36.0-Recomp/MHRS-Style-Long-Sword-v1.36.0-Recomp-ARC-Trimmed.zip'
    data={}
    with ZipFile(donor) as archive:
        for kind in ('core','vfx_std','vfx_data'):
            data.update(entries(archive.read(f'romfs/nativeNX/arc/forge/rise_ls_{kind}.arc')))
    original=data['effect/pel/pl/rise_ls_wire',PEL][1]
    a,b,rows=pel_groups(original)
    if a or b or len(rows)!=6:raise ValueError('wire groups')
    members,requests,metadata={},[],[]
    for i in (0,1,4,5):
        row=rows[i]
        name=CORE[i]
        if row['uid']!=0x4200+i or row['raw'][1:row['payload']-2].decode()!=LS+name:
            raise ValueError(name)
        path='effect/rise_base/'+name
        members[path,EFX]=data[LS+name,EFX]
        payload=row['raw'][row['payload']:]
        requests.append(bytes([len(path)])+path.encode()+b'\x01\0'+payload)
        metadata.append(f'RISE_WIRE({name.upper()}, "{path}", 0x{row["uid"]:04x}, {2 if i>=4 else 0})')
    from rise_switch_axe.gu_lights import append
    append(members,requests,metadata)
    # Same populated EPV 100/4500 keys and model 44 as rise_shared_wire.
    # Only the generator name changes. Materials keep the ordinary LS keys.
    _,_,std=pel_groups(data['effect/pel/pl/rise_ls_vfx_std',PEL][1])
    rows={q['uid']:q for q in std}
    for start,count in ((0x592c,1),(0x6600,30),(0x6640,3),(0x6680,6),(0x66c0,38),
                        (0x6b00,22),(0x6b20,22)):
        for uid in range(start,start+count):
            row=rows[uid]
            name='aiki' if uid==0x592c else f'{"mist" if uid<0x6b00 else "prism"}{uid:04x}'
            source='effect/lsstd/'+('v44' if name=='aiki' else name)+'_p'
            if row['raw'][1:row['payload']-2].decode()!=source:raise ValueError(source)
            path='effect/rise_base/'+name
            members[path,EFX]=data[source,EFX]
            requests.append(bytes([len(path)])+path.encode()+b'\x01\0'+row['raw'][row['payload']:])
            metadata.append(f'RISE_WIRE({name.upper()}, "{path}", 0x{uid:04x}, 0)')
    pel=original[:16]+struct.pack('<I',len(requests))+b''.join(requests)
    root=('effect/pel/pl/rise_base_wire',PEL)
    members[root]=(0x40000000|len(pel),pel)
    data.update(members)
    used,_,missing=dependency_closure(data,[root],pel_groups)
    if missing or not members.keys()<=used:raise ValueError((missing,used))
    out=run/'RiseSwitchAxe/romfs/nativeNX/arc/forge'
    out.mkdir(parents=True,exist_ok=True)
    (run/'rise_shared_wire.h').write_text('\n'.join(metadata)+'\n','ascii')
    order={k:data[k] for k in data if k in used}
    rank={k:i for i,k in enumerate(order)}
    for path,kind in members:
        if path.startswith('effect/rise_sa/') and kind==EFX:
            from rebuild_gu_vfx import TEX,EAN
            texture={'effect/rise_sa/voltage':'effect/rise_sa/ion',
                     'effect/rise_sa/orbit':'effect/rise_sa/filament'}.get(path,path+'_a')
            if not rank[texture,TEX]<rank[texture,EAN]<rank[path,EFX]<rank[root]:
                raise ValueError('GU texture / animation / emitter / PEL load order')
    (out/'rise_base_wire.arc').write_bytes(pack(order))
    print('Rise Base wire',len(used),'members,',len(requests),'emitters')
