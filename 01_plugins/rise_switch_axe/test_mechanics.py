"""Compare actual Windows Recomp weapon matrices with the retargeted WPG.

Build with rise_common/build.py --part plugin --probe, then pass the run
directory and the trial.py labels. Does not start a game or read a live save.
"""
from pathlib import Path
import argparse,csv,math,re,sys,zlib
from collections import defaultdict

HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE.parent/'rise_charge_blade'),str(HERE.parent)]
import build_motions as bm
from build_saw_weapon import arc_pack
from rise_switch_axe import mechanics as rig


def projected(v):
    """Local +Z in XZ of a WPG hinge, quaternion WXYZ."""
    w,x,y,z=v
    return 2.*(x*z+w*y),1.-2.*(x*x+y*y)


def angle(x,z,u,v):
    return abs(math.degrees(math.atan2(x*v-u*z,x*u+z*v)))


def lerp_joints(sample,frames,mid,f):
    i=int(f)
    a=sample(frames[i],mid)
    b=sample(frames[min(i+1,len(frames)-1)],mid)
    return {k:(bm.qslerp if k[1]==0 else rig.mix)(v,b[k],f-i) for k,v in a.items()}


def compare(group,logs,tracks):
    rel=Path(f'nativeNX/arc/weapon/w08/g{group:02}.arc')
    stock=zlib.decompress(arc_pack.parse(bm.GU_ROMFS/rel)[1][0]['blob'])
    _,sample=rig.retarget(bm,group,stock)
    aux=None
    prior=None
    for line in logs:
        if '[rig-aux] ' in line:
            aux=list(map(int,line.split('[rig-aux] ')[1].split()))
            continue
        if '[rig] ' not in line:continue
        node,mid,body,slot,at,count,form,*pose=map(int,line.split('[rig] ')[1].split())
        selector=mid if mid in tracks and node!=3986 else (17 if form and node!=3986 else 1)
        target,frames=tracks[selector]
        if (slot&255)!=target or slot>>8>1:
            raise ValueError(('slot',mid,node,slot,target))
        if abs(at-min(body,100*(len(frames)-1)))>1:
            raise ValueError(('clock',mid,node,body,at))
        # The model callback selects this frame's LMT, then GU fills the
        # palette. The next callback sees the preceding evaluation, including
        # fractional time and hit-stop. Never assume a constant delta of one.
        prev=prior
        prior=(node,mid,body,slot,at,selector)
        if not prev or prev[3]!=slot or prev[1]!=mid or prev[2]>body:
            aux=None
            continue
        ft=prev[4]*.01
        v=lerp_joints(sample,frames,selector,ft)
        def error(bone,values):
            tx,tz,rx,rz=[x*.001 for x in values]
            x,_,z=v[bone,1]
            vx,vz=projected(v.get((bone,0),(1.,0.,0.,0.)))
            scale=v.get((bone,2),(1.,1.,1.))[2]
            return math.hypot(tx-x,tz-z),angle(rx,rz,vx,vz),abs(math.hypot(rx,rz)-scale)
        e1=error(2,pose[:4])
        e2=error(3,pose[4:])
        aux_angle=aux_scale=0.
        if aux:
            model,am,clock,*extra=aux
            if mid!=am or clock!=body:raise ValueError(('aux clock',model,mid,am))
            xx,xz,yy,zx,zz=[x*.0001 for x in extra]
            vx,vz=projected(v.get((4,0),(1.,0.,0.,0.)))
            kx,ky,kz=v.get((4,2),(1.,1.,1.))
            aux_angle=angle(zx,zz,vx,vz)
            aux_scale=max(abs(math.hypot(xx,xz)-kx),abs(yy-ky),abs(math.hypot(zx,zz)-kz))
        yield (prev[0],mid,selector,target,prev[2]*.01,round(ft,2),count,
               *[round(x,5) for x in (*e1,*e2)],int(aux is not None),
               round(aux_angle,5),round(aux_scale,5))
        aux=None


def analyze(run,names):
    tracks={mid:(slot,frames) for mid,slot,frames in rig.mech_data(bm)}
    summary=[]
    bad=[]
    for name in names:
        lab=run/name
        logs=(lab/'game.log').read_text('utf8',errors='ignore').splitlines()
        if not logs or '[exit] code 0' not in logs[-1]:raise ValueError(('exit',name))
        group,=[int(m[1]) for ln in logs if (m:=re.search(r'\[rig-bank\] layer=[01] name=.*wg08_(0[1-9]|[12]\d) ',ln))]
        if name[0] in 'gv' and name[1:].isnumeric() and int(name[1:])!=group:
            raise ValueError(('appearance',group,name))
        bucket=defaultdict(list)
        with (lab/'palette.csv').open('w',encoding='utf-8-sig',newline='') as f:
            w=csv.writer(f)
            w.writerow('节点 猎人MOT WPG GU槽 身体帧 武器帧 骨数 滑轨位置误差 滑轨角误差 滑轨缩放误差 刃位置误差 刃角误差 刃缩放误差 副件采样 副件角误差 副件缩放误差'.split())
            for row in compare(group,logs,tracks):
                w.writerow(row)
                bucket[row[1]].append(row)
        if not bucket:raise ValueError(('No palette samples',name))
        for mid,items in bucket.items():
            peak=lambda *cols:max(i[k] for i in items for k in cols)
            record=[name,group,mid,items[0][2],items[0][3],len(items),sum(i[13] for i in items),
                    round(max(abs(i[5]-min(i[4],len(tracks[i[2]][1])-1)) for i in items),3),
                    peak(7,10),peak(8,11,14),peak(9,12,15)]
            summary.append(record)
            if record[7]>.011 or record[8]>.25 or record[9]>.5 or record[10]>.01:
                bad.append(record)
        print(name,group,len(bucket),'MOT',sum(map(len,bucket.values())),'poses',
              sum(i[13] for v in bucket.values() for i in v),'auxiliary')
    with (run/'compare.csv').open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f)
        w.writerow('场景 GU组 猎人MOT WPG GU槽 骨架样本 副件样本 时钟偏差帧 XZ位置误差上限 角误差上限度 缩放误差上限'.split())
        w.writerows(summary)
    if bad:raise ValueError(('Out of tolerance',bad[:10]))


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('run',type=Path)
    p.add_argument('names',nargs='+')
    cmd=p.parse_args()
    analyze(cmd.run,cmd.names)

