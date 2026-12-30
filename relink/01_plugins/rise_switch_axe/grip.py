"""Sample the main Slash Axe attachment in the authored wrist space."""
import math
from .ground_assets import HIT_CUT
from .ground_data import MOTIONS, IDLES


def sample(bm, data):
    from build_draw_mounts import MHR_MOTION_FORMAT_CODEC, weapon_hold_properties
    body=bm.MotionList(data)
    doc=MHR_MOTION_FORMAT_CODEC.parse(data,label='plw_SlashAxe_100.motlist.528')
    holds={s.motion_id:weapon_hold_properties(s.payload.value) for s in doc.slots if s.payload}
    hands=('L_Weapon_00','R_Weapon_00')
    for name in hands:
        bone,=(b for b in body.bones if b['name']==name)
        if body.bones[bone['parent']]['name']!=name[0]+'_Arm_03':
            raise ValueError(('unexpected socket parent',name))
    for mid in MOTIONS+IDLES+tuple(HIT_CUT):
        info=body.motions[mid]
        if info['fps']!=60 or int(info['frames'])!=info['frames']:
            raise ValueError(('unexpected MOT clock',mid))
        curves=body.curves(mid,set(hands))
        frames=[]
        for f in range(int(info['frames'])+1):
            states=tuple(next(int(k.value) for k in reversed(holds[mid][side].keys) if k.frame<=f)
                         for side in ('left','right'))
            if states==(1,1) and mid==319 and f<2:
                frames.append((0,None))  # native sheathed pose
                continue
            if states not in ((2,1),(1,2)):
                raise ValueError(('unexpected Slash Axe WeaponHold',mid,f,states))
            side=states.index(2)
            hand=hands[side]
            xyz=tuple(x*100 for x in curves[hand,0].sample(f))
            q=tuple(bm.qnorm(curves[hand,1].sample(f)))
            if not all(map(math.isfinite,xyz+q)) or abs(sum(v*v for v in q)-1)>1e-5:
                raise ValueError(('invalid grip',mid,f))
            frames.append(((8,12)[side],xyz+q))
        yield mid,frames


def generate(bm, output):
    pak=bm.Pak(bm.RISE_PAK)
    try:data=pak.data(104792)
    finally:pak.f.close()
    poses={}
    ids=[]
    clips=[]
    changes=0
    for mid,frames in sample(bm,data):
        clips.append(f'[{mid}]={{{len(ids)},{len(frames)}}},')
        changes+=sum(a[0]!=b[0] for a,b in zip(frames,frames[1:]))
        for joint,pose in frames:
            if not joint:
                ids.append(0)
                continue
            values=','.join(f'{v:.8f}f' for v in pose)
            ids.append(poses.setdefault((joint,values),len(poses)+1))
    if max(len(poses),len(ids))>65535:raise ValueError('grip index overflow')
    with output.open('w',encoding='ascii') as out:
        print('static const struct GripClip grip_clips[]={',*clips,'};',sep='\n',file=out)
        print('static const uint16_t grip_index[]={',file=out)
        for i in range(0,len(ids),32):print(*ids[i:i+32],sep=',',end=',\n',file=out)
        print('};\nstatic const struct GripPose grip_poses[]={{{0},0},',file=out)
        for joint,values in poses:print('{{'+values+'},'+str(joint)+'},',file=out)
        print('};',file=out)
    print('SA grip',len(clips),'clips',len(ids),'frames',len(poses),'poses',changes,'transfers')
