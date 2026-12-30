"""Retarget the local Switch WPG stream into free entries in each GU w08 bank.

The hunter already owns the hand transform. WPG.null translation and rotation
are therefore deliberately excluded. Do not derive weapon state from damage.
"""
from pathlib import Path
from dataclasses import replace
import csv, json, math, struct, zlib
from .ground_data import MOTIONS, DATA

ROOT = DATA.parents[2]
SOURCE = ROOT/'02_build/制作资料/曙光斩斧原作_20261218'
GROUPS = (2,3,4,5,6,7,9,10,20)
COMMON = (1,17)
# GU resolves a matching equipment slot for every native bank-5 hunter
# motion, even when Rise Style is disabled. Keep those numbers empty.
SLOTS = (*range(37,51),84,*range(53,61),85,*range(62,80),86,*range(81,84),87,88,89,93)
AIR_RIG = (138,140,141,142)
RESERVED = {0,8,10,27,28}


def protect_native(bm,tracks):
    from build_saw_weapon import arc_pack
    path=bm.GU_ROMFS/'nativeNX/arc/player/quest/w08.arc'
    hero,=[e for e in arc_pack.parse(path)[1] if e['name']==r'player\mot\w08\w08']
    original=bm.gu_lmt.anims(zlib.decompress(hero['blob']))
    occupied={i for i,p in enumerate(original) if p}|RESERVED
    used={slot for _,slot,_ in tracks}
    if len(used)!=len(tracks) or used&occupied:raise ValueError(('native hunter collision',used&occupied))
    for group in GROUPS:
        path=bm.GU_ROMFS/'nativeNX/arc/weapon/w08'/f'g{group:02}.arc'
        for entry in arc_pack.parse(path)[1]:
            bank=bm.gu_lmt.anims(zlib.decompress(entry['blob']))
            if any(i>=len(bank) or bank[i] for i in used):
                raise ValueError(('equipment collision',entry['name']))
    return used


def table(name, header, rows):
    with (DATA/name).open('w', encoding='utf-8-sig', newline='') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(header.split())
        w.writerows(rows)


def source_frames(bank, mid):
    info=bank.motions[mid]
    if info['fps']!=60 or int(info['frames'])!=info['frames']:
        raise ValueError(info)
    curves=bank.curves(mid,{b['name'] for b in bank.bones},allow_scale=True)
    for frame in range(int(info['frames'])+1):
        def pos(b):
            return tuple(100*x for x in curves[b,0].sample(frame))
        def rot(b):
            x,y,z,w=curves[b,1].sample(frame)
            return (w,x,y,z)
        scale=curves['_j003',2].sample(frame)
        yield {(0,2):curves['null',2].sample(frame),(1,1):pos('_j002'),
               (2,1):pos('_j003'),(2,0):rot('_j003'),(2,2):(scale[0],1.,scale[2]),
               (3,1):pos('_j004'),(3,0):rot('_j004')}


def mix(a,b,t):
    return tuple(x+(y-x)*t for x,y in zip(a,b))


def bounded(x):
    return min(1.,max(0.,x))


def rail_phase(raw):
    # Some WPGs keep a scale of 1 for the entire change (122/180/188).
    # The rail position still traverses its full 133 units.
    return bounded(1-raw[2,1][2]/133.)


def retarget(bm, group, stock):
    from build_saw_weapon import lmt
    # Native rest transforms are different even on superficially similar axes.
    # In particular, never apply a 180-degree flip to the stationary g10 blade.
    def pose(slot):
        return {(t.header.bone_id,t.header.usage):tuple(lmt.compile_pose_curve(t).sample(0))
                for t in lmt.read_gu(stock,slot).tracks if t.header.bone_id>=0}
    axe,sword,fold,draw=map(pose,(1,20,0,2))
    keys=set(axe)|set(sword)
    if (1,1) in draw:keys.add((1,1))
    extra=[k for k in sorted(keys) if k[0]==4]
    def sample(raw,mid):
        v={k:raw.get(k,axe.get(k)) for k in keys}
        slide=rail_phase(raw)
        # On draw, the handle is already fully extended at F5 while the blade
        # is still folded. Translation, rotation and handle travel are distinct.
        blade_z=raw[3,1][2]
        w,_,y,_=raw[3,0]
        angle=2*math.atan2(abs(y),abs(w))/math.pi
        turn=0. if mid==319 else bounded(angle)
        fold_t=bounded((133.-blade_z)/53.) if mid==319 else 0.
        fold_angle=bounded(18*angle) if mid==319 else 0.
        shift=0. if mid==319 else bounded((133.-blade_z)/20.)
        for k in ((2,1),(2,2),(3,1)):
            ra,rs,rf={
                (2,1):((0,0,133),(8,0,0),(8,0,0)),
                (2,2):((1,1,1),(.9,1,.9),(.9,1,.9)),
                (3,1):((0,0,133),(0,0,113),(5,0,80))
            }[k]
            if group==10 and k==(3,1):
                v[k]=mix(axe[k],fold[k],fold_t)
                continue
            # Preserve the measured overshoot, recoil and asymmetric local X.
            def delta(a,b):
                return tuple(x-y if abs(x-y)>.001 else 0. for x,y in zip(a,b))
            if k==(3,1):
                bias=mix(delta(axe[k],ra),delta(sword[k],rs),shift)
                bias=mix(bias,delta(fold[k],rf),fold_t)
            else:
                bias=mix(delta(axe[k],ra),delta(sword[k],rs),slide)
            v[k]=tuple(x+y for x,y in zip(raw[k],bias))
        if group==4:
            v[3,0]=bm.qslerp(bm.qslerp(axe[3,0],sword[3,0],turn),fold[3,0],fold_angle)
        for k in extra:
            blend=bm.qslerp if k[1]==0 else mix
            v[k]=blend(blend(axe[k],sword[k],turn),fold[k],fold_angle if k[1]==0 else fold_t)
        return v
    return sorted(keys),sample


def motion_bank(bm,group,stock,tracks):
    from build_saw_weapon import lmt
    keys,sample=retarget(bm,group,stock)
    template=lmt.read_gu(stock,1)
    clips=[]
    for mid,slot,frames in tracks:
        action=replace(template,header=replace(template.header,id=slot,frame_count=len(frames),loop_frame=-1))
        values=[sample(f,mid) for f in frames]
        clips.append((slot,action,{k:[v[k] for v in values] for k in keys}))
    addon=lmt.write_bank(clips)
    info=lmt.verify_readback(addon,clips)
    merged=lmt.append_preview_bank(stock,addon)
    return merged,keys,info


def mech_data(bm):
    common,unique=[bm.MotionList((SOURCE/f'wpg_slashaxe_main_00_{suffix}.motlist.528').read_bytes())
                   for suffix in ('common_000','unique_001')]
    # The body may alias a different PLW clip, e.g. normal Axe 178 and Sword
    # to Axe 124. Only use the WPG assigned to the actual motion selector.
    ids=COMMON+tuple(sorted((set(MOTIONS)&set(unique.motions))-set(AIR_RIG)))+AIR_RIG
    if len(ids)>len(SLOTS):raise ValueError('No free mechanical slots')
    return [(mid,slot,list(source_frames(common if mid in COMMON else unique,mid)))
            for mid,slot in zip(ids,SLOTS)]


def mesh_mounts():
    from build_counter_bursts import read_efx,document_data
    path=SOURCE/'mechanics/s_axe001.mesh.2109148288'
    if not path.exists():
        from build_scroll_hud import RISE_PAK,read_dump
        key='weapon/slashaxe/s_axe001/'+path.name
        path.parent.mkdir(exist_ok=True,parents=True)
        path.write_bytes(read_dump(RISE_PAK.parent,[key])[key])
    b=path.read_bytes()
    def ptr(off):return struct.unpack_from('<Q',b,off)[0]
    s=ptr(48)
    h,m=struct.unpack_from('<QQ',b,s+16)
    names,table=ptr(104),ptr(120)
    joints={}
    for i in range(struct.unpack_from('<I',b,s)[0]):
        j=struct.unpack_from('<H',b,names+2*i)[0]
        p=ptr(table+8*j)
        name=b[p:b.index(0,p)].decode()
        parent=struct.unpack_from('<h',b,h+16*i+2)[0]
        xyz=tuple(100*x for x in struct.unpack_from('<3f',b,m+64*i+48))
        joints[name]=(parent,xyz)
    def point(name):
        parent,xyz=joints[name]
        if parent!=3:raise ValueError((name,parent))
        return xyz
    folder=SOURCE/'feedback'
    raw=json.loads((folder/'providers.json').read_text('utf8'))['epvs-mot']
    providers={e['ID']:e for group in raw for e in group if 'ID'in e}
    def effect(i,bone):
        entry=providers[i]
        if entry['JointName']!=bone:raise ValueError(entry)
        return tuple(100*entry['Offset'][c] for c in 'xyz')
    def efx(key,label,bone):
        path=folder/f'efd_0004_s-axe_{key}.efx.2818730'
        doc=document_data(read_efx(path.read_bytes(),str(path)))
        attrs=next(v['attributes'] for v in doc['entries'] if v['name']==label)
        if not any(a.get('parent_bone')==bone for a in attrs):raise ValueError((label,bone))
        return tuple(100*x for x in next(a['fields']['LocalPosition'] for a in attrs if a['type']=='Transform3D'))
    if effect(2,'_j202_efc')!=effect(3,'_j202_efc') or effect(100,'_j004')!=effect(1,'_j004'):
        raise ValueError('Axe mount mismatch')
    for key in ('40_0001','40_0002','40_0004','10_0083'):
        if efx(key,'10_1110','_j201_efc')!=(0,0,0):raise ValueError('Jet offset')
    burst=efx('40_0003','Emitter2',None)
    if burst!=efx('10_0084','Emitter2',None):raise ValueError('Vent offset')
    return [('HINGE','epvs 0','_j003',2,effect(0,'_j003')),
            ('BLADE','epvs 1/100','_j004',3,effect(1,'_j004')),
            ('LOCK','epvs 2/3','_j202_efc',0,point('_j202_efc')),
            ('NOZZLE','40_0001','_j201_efc',0,point('_j201_efc')),
            ('VENT','40_0003/10_0084','Root',0,burst),
            ('ELECTRIC','40_0000 剣_電気1','_j004',3,efx('40_0000','剣_電気1','_j004')),
            ('AXE_ARC','40_0000 斧_電気1','_j004',3,efx('40_0000','斧_電気1','_j004')),
            ('SURGE','40_0010 放電','_j004',3,efx('40_0010','放電','_j004')),
            ('TIP','mesh axe','_j210_efc',0,point('_j210_efc')),
            ('SWORD_TIP','mesh sword','_j211_efc',0,point('_j211_efc'))]


def build(bm,src,run):
    from build_saw_weapon import arc_pack
    tracks=mech_data(bm)
    protect_native(bm,tracks)
    mounts=mesh_mounts()
    out=[]
    records=[]
    counts=set()
    for group in GROUPS:
        rel=Path('nativeNX/arc/weapon/w08')/f'g{group:02}.arc'
        version,entries=arc_pack.parse(bm.GU_ROMFS/rel)
        e=entries[0]
        if e['name']!=f'weapon\\w08\\mot\\wg08_{group:02}':raise ValueError(e['name'])
        stock=zlib.decompress(e['blob'])
        result,keys,info=motion_bank(bm,group,stock,tracks)
        e.update(blob=zlib.compress(result,9),dsize=len(result))
        target=src/rel
        target.parent.mkdir(exist_ok=True,parents=True)
        arc_pack.write(target,version,entries)
        counts.add(len(keys))
        out.append(rel)
        records.append([group,len(tracks),len(keys),' '.join(f'{a}.{b}' for a,b in keys),
                        info['component_samples'],info['max_rotation_error_degrees'],
                        info['max_translation_error_units']])
    table('机械骨架.csv','GU组 新增段 每段分量 骨号.通道 读回采样数 最大旋转误差度 最大位置或缩放误差',records)
    headers(run,tracks,mounts,counts)
    print('WPG:',len(tracks),'motions x',len(out),'banks,',sum(row[4] for row in records),'component samples')
    return out


def headers(run,tracks,mounts,counts):
    with (run/'sa_mechanics.h').open('w',encoding='utf8') as f:
        f.write('struct SaRigClip { unsigned short slot,frames,offset; };\n')
        f.write('static const struct SaRigClip sa_rig[363]={\n')
        slide=[]
        for mid,slot,frames in tracks:
            f.write(f' [{mid}]={{{slot},{len(frames)},{len(slide)}}},\n')
            # Interpolate the two mesh tip anchors by the actual rail track.
            slide.extend(round(rail_phase(v)*255) for v in frames)
        f.write('};\nstatic const unsigned char sa_rail[]={\n'+','.join(map(str,slide))+'\n')
        f.write('};\n')
        f.write(f'enum {{SA_RIG_MIN={min(counts)},SA_RIG_MAX={max(counts)}}};\n')
    with (run/'sa_mounts.h').open('w',encoding='utf8') as f:
        f.write('enum { WORLD, BODY, '+','.join(t[0] for t in mounts)+' };\n')
        f.write('static const struct SaMount {unsigned bone; float xyz[3];} sa_mounts[]={\n')
        for label,_,_,bone,xyz in mounts:
            f.write(f' [{label}]={{{bone},{{'+','.join(f'{v:.6f}f' for v in xyz)+'}},\n')
        f.write('};\n')
    table('机械挂点.csv','标识 来源 原作骨骼 GU骨骼 X Y Z',
          [[k,i,j,b,*(round(x,5) for x in v)] for k,i,j,b,v in mounts])
    def changed(frames,key):
        indices=[i for i,(x,y) in enumerate(zip(frames,frames[1:]),1)
                 if max(abs(a-b) for a,b in zip(x[key],y[key]))>0.0001]
        return f'{min(indices)-1}..{max(indices)}' if indices else '固定'
    table('机械轨道.csv','WPG库 MOT GU槽 起帧 末帧 FPS 柄位移 滑轨位移 滑轨转动 滑轨缩放 刃位移 刃转动',
          [['Common' if mid in COMMON else 'Unique',mid,slot,0,len(frames)-1,60,
            *(changed(frames,k) for k in ((1,1),(2,1),(2,0),(2,2),(3,1),(3,0)))]
           for mid,slot,frames in tracks])


def check_merge(rel,source,restored):
    from build_saw_weapon import arc_pack
    def primary(path):
        return zlib.decompress(arc_pack.parse(path/rel)[1][0]['blob'])
    if primary(source)!=primary(restored):
        raise ValueError(('Restored weapon motion differs',rel))

