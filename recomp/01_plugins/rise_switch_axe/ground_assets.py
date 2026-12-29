"""Add new ground clips to the same w08 LMT after the common set."""
from .ground_data import MOTIONS, SLOTS, IDLES, IDLE_SLOTS, emit
from math import tau

# Slash Axe parent selectors 331/332, 580/585, 381/390 and 1135.
# The recovery cut belongs to the selector, not its axe/sword leaf.
HIT_CUT={400:35,403:35,405:35,408:35,450:56,451:50,452:70,453:70,455:70,
         550:56,551:50,552:70,553:70,555:70}
BARE_CUT={850:56,851:50,852:70,853:70,855:70}

TURN=(6,7,15,18,19,20,21,186,187,189,190,344,346,616,617,626,627)

def check_recovery_graph():
    from .ground_data import load
    rows=load('全状态关系')
    cuts={int(r['前节点']):int(float(r['退出帧'])) for r in rows
          if r['条件类']=='Fsm2ConditionMotionEnd' and r['目标节点']=='363'}
    children={(int(r['前节点']),r['后招']):r['入口候选'] for r in rows if r['关系']=='child'}
    for node,axe,sword in ((331,400,405),(332,403,408),(580,450,550),(585,451,551),
                           (381,452,552),(390,453,553),(1135,455,555)):
        for name,mid in (('axe',axe),('sword',sword)):
            if children[node,name]!=f'100:{mid}' or cuts[node]!=HIT_CUT[mid]:
                raise ValueError(('recovery branch',node,name,mid))
    for node,mid in ((577,850),(582,851),(380,852),(389,853),(1134,855)):
        if cuts[node]!=BARE_CUT[mid] or not any(
            r['前节点']==str(node) and r['播放']==f'1:{mid-400}' for r in rows):
            raise ValueError(('sheathed recovery',node,mid))

def ease_windups(bm, clips):
    # These windups end unconditionally at the attack. GU can skip their
    # terminal sample. Lead the joints into the next F0 without moving the
    # attack, its collision, or the root. Do not mix across a hand change.
    for mid, target, span in ((137,127,4),(138,127,4),(141,135,5),(142,135,5)):
        end={t['bone']:t['values'][0] for t in clips[target]['tracks'] if t['usage']==0}
        for t in clips[mid]['tracks']:
            if t['usage']!=0:continue
            keys=t['values']
            start=len(keys)-span-1
            for i in range(1,span+1):
                keys[start+i]=bm.qslerp(keys[start],end[t['bone']],i/span)
    # The left hand stays on the handle through the first morph. The
    # source wrist turns 152 degrees from F3 to F4. Preserve both ends
    # and complete the turn well before the first hit (F23).
    wrist,=[t['values'] for t in clips[179]['tracks'] if t['usage']==0 and t['bone']==8]
    for f in (3,4,5):
        wrist[f]=bm.qslerp(wrist[2],wrist[6],(f-2)/4)
    # During long Zero Sum recoil the right wrist lies nearly opposite
    # the Wyvern dive. GU chooses the shorter quaternion arc each tick.
    # Crossing that boundary in the middle of its blend flips the blade.
    # Keep F0 and F9 intact, steering between keys on one side throughout.
    right,=[t['values'] for t in clips[168]['tracks'] if t['usage']==0 and t['bone']==12]
    right[1]=bm.qslerp(right[1],right[2],.3)
    for f in range(2,9):
        right[f]=bm.qslerp(right[1],right[9],(f-1)/8)

def append_ground(bm,old,bank,header):
    check_recovery_graph()
    pak=bm.Pak(bm.RISE_PAK)
    try:
        src=bm.MotionList(pak.data(104792))
        damage=bm.MotionList(pak.data(74386))
    finally:pak.f.close()
    clips=[];moves=[];turns={}
    for mid,slot in zip(MOTIONS+IDLES,SLOTS+IDLE_SLOTS,strict=True):
        if bm.gu_lmt.anims(bank)[slot]:raise ValueError(('occupied',slot))
        clip=bm.convert(src,mid,fps=60)
        # Some Sunbreak selectors reference one shared hunter track.
        named={166:157,163:160,165:164,178:124,189:186,190:187,345:301}.get(mid,mid)
        if not clip['name'].startswith('plw_SlashAxe_100_%03d'%named):raise ValueError((mid,clip['name']))
        clip.update(native_index=2,loop_in_engine=mid in (1,4,17,23))
        if clip['loop_in_engine'] and not clip['loop']:raise ValueError(('gait',mid))
        if mid in TURN:
            angles=bm.root_turn_angles(src,mid)
            bm.split_root_rotation(clip,angles)
            turns[mid]=[a*65536./tau for a in angles]
        root=next(t for t in clip['tracks'] if t['usage']==4)
        root['values']=bm.relative_root(root['values'],keep_y=False)
        clips.append(clip)
        moves.append((mid,slot,clip['frames']))
    if len(clips)!=len(MOTIONS+IDLES):raise ValueError('slot overflow')
    ease_windups(bm,dict(zip(MOTIONS+IDLES,clips,strict=True)))
    for slot,(mid,cut) in enumerate({**HIT_CUT,**BARE_CUT}.items(),366):
        bare=mid in BARE_CUT
        key=mid-400 if bare else mid
        clip=bm.convert(damage if bare else src,key,fps=60)
        prefix='plc_damage_001_' if bare else 'plw_slashaxe_100_'
        if (bm.gu_lmt.anims(bank)[slot] or clip['frames']<=cut or
            not clip['name'].lower().startswith(prefix+str(key))):
            raise ValueError((mid,slot,clip['name'],clip['frames']))
        clip.update(native_index=2,loop_in_engine=False,frames=cut+1)
        for t in clip['tracks']:
            t['values']=t['values'][:cut+1]
            if t['usage']==4:
                # GU damage physics owns every displacement.
                t['values']=[(0.,0.,0.,1.)]*(cut+1)
        clips.append(clip)
        moves.append((mid,slot,cut+1))
    raw=bm.encode_motion_batch(old,clips)
    result=bm.gu_lmt.splice(bank,raw,[(i,s) for i,(_,s,_) in enumerate(moves)])
    emit(header,moves)
    # Reuse the CB interpolator, with a private list keyed by source MOT.
    with (header.parent/'sa_turn.h').open('w',encoding='ascii') as out:
        out.write('static const struct EscapeTurn escape_turns[]={\n')
        offset=0
        for mid,keys in turns.items():
            out.write('{%d,%d,%d},\n'%(mid,offset,len(keys)-1))
            offset+=len(keys)
        out.write('};\nstatic const float escape_angles[]={\n')
        for keys in turns.values():
            out.write(','.join(f'{value:.7f}f' for value in keys)+',\n')
        out.write('};\n')
    print('Switch Axe ground clips',len(moves))
    return result

def append_shapes(data):
    """Native 0..4, phial 5, discharges 6..7, axe/sword 8..9, retreat/right hand 10..11."""
    import csv,struct,zlib
    from .ground_data import DATA
    with (DATA/'解放碰撞.csv').open(encoding='utf-8-sig') as src:
        thrust,stick,fin,phial=csv.DictReader(src)
    pos,=[12+80*i for i in range(struct.unpack_from('<H',data,6)[0])
          if data[12+80*i:76+80*i].rstrip(b'\0').replace(b'\\',b'/')==b'player/hit/pl_we08_hitsize']
    n,flags,p=struct.unpack_from('<III',data,pos+68)
    b=zlib.decompress(data[p:p+n])
    if b[:4]!=b'HTS\0' or struct.unpack_from('<I',b,8)[0]!=5 or len(b)!=344:
        raise ValueError('GU Switch Axe shape count')
    if struct.unpack_from('<f',b,296+12)[0]!=float(fin['半径']):raise ValueError(fin)
    with (DATA/'武器判定.csv').open(encoding='utf-8-sig') as src:
        air={int(row['GU形状']):row for row in csv.DictReader(src)}
    entries=(phial,thrust,stick,air[8],air[9],air[10],air[11])
    shift=8*len(entries)
    out=bytearray(b[:56]+bytes(shift)+b[56:])
    struct.pack_into('<I',out,8,5+len(entries))
    for i in range(5):
        at=20+8*i
        struct.pack_into('<I',out,at,shift+struct.unpack_from('<I',b,at)[0])
    for i,h in enumerate(entries):
        struct.pack_into('<II',out,56+8*i,1,len(out))
        if not i:
            row=bytearray(b[296:344])
            struct.pack_into('<f',row,12,float(h['半径']))
        else:
            bone={'L_Weapon_00':8,'R_Weapon_00':12}[h['挂点']]
            row=struct.pack('<4H10f',bone,bone,1,0,0,float(h['半径']),
                *(float(h[k+'1']) for k in 'xyz'),0,*(float(h[k+'2']) for k in 'xyz'),0)
        out.extend(row)
    compressed=zlib.compress(out,9)
    data.extend(bytes(-len(data)%16))
    struct.pack_into('<III',data,pos+68,len(compressed),(flags&0xc0000000)|len(out),len(data))
    data.extend(compressed)
