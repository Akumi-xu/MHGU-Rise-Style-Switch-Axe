"""Bake PlayerHunterWireObj's single visual tether, GPU motes and detach.

Only sa_wire_visual casts backed by HunterWireCreate use this material set.
Keep the original provider mapping separate from the three Gambit orbits.
"""
from pathlib import Path
import struct
import sys
import numpy as np
from PIL import Image
from re_efx.assets import DUMP,read_dump,load,material,rgba
from sunbreak_fx import crop

PROVIDER='vfx/provider/epv_pl/epv_pl-cm/epvs-prg_0004_pl-cm_64_0000.pfb.17'
SCENES={13:9006,20:9007,21:9008,22:9009,23:9010}

def wire_sources():
    sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'hbg_mobile_repair/rise_audio_source_20261115'))
    from inspect_rise_fsm import parse_rsz
    raw=read_dump(DUMP,[PROVIDER])[PROVIDER]
    objects,_=parse_rsz(raw,raw.index(b'RSZ\0'))
    refs={o['fields']['ID']:o['fields'] for o in objects if 'ID' in o.get('fields',{})}
    paths=[]
    for id_,code in SCENES.items():
        obj=refs[id_]
        path=f'vfx/editor/efd_cm/efd_0004_cm_00_{code}.efx'
        if (obj['v0']!=[path] or any(obj['Offset']) or any(obj['Rotation']) or obj['Scale'][:3]!=[1,1,1]):
            raise ValueError(('PlayerHunterWireObj',id_))
        paths.append(path+'.2818730')
    return dict(zip(SCENES,load(paths),strict=True))

def wire_layers(src):
    groups={id_:dict(scene.layers()) for id_,scene in src.items()}
    layers=[groups[20]['wire1'],groups[21]['wire1'],groups[21]['wire3']]
    gpu=[groups[13]['gpu0'],groups[22]['gpu']]
    release=[groups[23]['bag1'],groups[23]['kona']]
    return layers,gpu,release

def wire_fade(run,layers,gpu,release):
    with (run/'sa_wire_fade.h').open('w',encoding='ascii') as h:
        for layer in layers+gpu+release:
            d=layer['FadeByDepth']
            row=tuple(d[k] for k in ('NearStart','NearEnd','FarStart','FarEnd'))
            if not 0<=row[0]<=row[1]<=row[2]<=row[3]<=1000:raise ValueError(row)
            print('{%.9g,%.9g,%.9g,%.9g},'%row,file=h)

def prepare_wire(run,tiles,image,blobs):
    src=wire_sources()
    layers,gpu,release=wire_layers(src)
    wire_fade(run,layers,gpu,release)
    frames=layers[0]['TypeMeshClip']['clipData']['frames']
    delay=layers[2]['Spawn']['EmitterDelayFrame']
    if (delay!=layers[1]['Life']['KeepFrame'] or delay!=[8,8]
        or [t['frameTime'] for t in frames]!=[0,10] or [t['value'] for t in frames]!=[1.5,.5]):
        raise ValueError('Tether clip and handoff')
    tex={p.lower()+'.28' for layer in layers for p in layer['TypeMesh']['texPaths']}
    if tex-set(blobs):blobs.update(read_dump(DUMP,sorted(tex-set(blobs))))
    with (run/'sa_pull.h').open('w',encoding='ascii') as h:
        print('enum { SA_TRAVEL=%d, SA_TAUT=%d };'%(frames[-1]['frameTime'],delay[0]),file=h)
        print('static const float sa_travel[]={%.6f,%.6f};'%tuple(t['value'] for t in frames),file=h)
        print('static const SaxTether sa_lines[]={',file=h)
        for i,layer in enumerate(layers):
            row=layer['TypeMesh']
            m=src[20 if i==0 else 21].mesh(layer)
            pts=np.asarray(m.positions).reshape(-1,3)
            colors=np.asarray(m.colors).reshape(-1,4)
            if (len(pts)!=(20 if i==2 else 1035) or row['ScaleX']!=row['ScaleZ']
                or row['ScaleMultiplier']!=[1,0] or row['ScaleY']!=[1,0]):
                raise ValueError(('Tether geometry',i))
            # The two perpendicular strips have the same longitudinal
            # profile. Fold them into one camera-facing tube in the scene.
            profile=[]
            for v in np.linspace(0,1,5):
                c=colors[pts[:,1]==v]
                if not len(c) or np.any(c!=c[0]):raise ValueError(('Tether colors',i,v))
                profile.append(float(c[0,0])*float(c[0,3])/65025)
            width=float(np.ptp(pts[:,0]))*row['ScaleX'][0]*100
            p={v['mdfPropertyIndex']:struct.unpack('<4f',bytes(v['rawValue'])) for v in row['properties']}
            spin=layer.get('RotateAnim',{}).get('RotationAddY',[0])[0]
            print('{%uu,%.6f,%.6f,{%s}},'%(row['Color'],width,spin,','.join('%.6f'%v for v in profile)),file=h)
            base,*gradient=[image(k.lower()+'.28') for k in row['texPaths']]
            if (p[4][3] or not .005<=p[4][2]<=.03 or p[20][2]!=.5 or p[21][2]!=.5
                or bool(gradient)!=(i<2)):raise ValueError('Tether material')
            # 10_2000 ALBA uses a narrow horizontal window over its centre.
            # Smooth the subpixel footprint before reducing to GU resolution.
            alpha=np.asarray(base.getchannel('A'),float)/255
            line=(alpha[base.height//2-1]+alpha[base.height//2])*.5
            u=(np.linspace(-.5,.5,32)*p[4][2]+p[20][2])*base.width-.5
            mask=np.tile(np.interp(u,np.arange(base.width),line),(32,1))
            if gradient:
                mask*=np.asarray(gradient[0].getchannel('R').resize((32,32),Image.Resampling.BILINEAR),float)/255
            tiles[PROVIDER,160,i]=rgba(mask)
        print('};',file=h)
        print('static const SaxScatter sa_scatter[]={',file=h)
        for i,a in enumerate(gpu+release):
            uv=a['UVSequence']
            seq=src[(13,22,23,23)[i]].sequences[uv['UVSPath'].lower()+'.7']
            if uv['SequenceNo']!=[0,1] or uv['PatternNo']!=[0,1]:raise ValueError('Particle sequence')
            pattern=seq.sequences[0].patterns[0]
            tex=seq.textures[pattern.texture_index].path.lower()+'.28'
            if tex not in blobs:blobs[tex]=src[13].blobs[tex]
            cell=material(crop(image(tex),pattern),a)
            cell.thumbnail((96,96),Image.Resampling.LANCZOS)
            tiles[PROVIDER,160,i+3]=cell
            info=a.get('TypeGpuBillboard') or a['TypeBillboard3D']
            life,birth=a['Life'],a['Spawn']
            radius=a.get('EmitterShape3D',{}).get('RangeX',[0,0])
            if i<2 and info['instanceCount']!=(128,64)[i]:raise ValueError('Wire particle capacity')
            print('{%uu,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.6f,%.6f,%.6f},'%(
                info['Color'],info.get('instanceCount',1),*birth['SpawnNum'],birth['LoopNum'][0],
                life['AppearFrame'][0],*life['KeepFrame'],*life['VanishFrame'],
                *radius,info['ColorRate']/100),file=h)
        print('};',file=h)
        pull=gpu[0]['Attractor']
        release_v=gpu[1]['Velocity3D']
        print('static const float sa_bugs[]={%s};'%','.join('%.7f'%v for v in [
            pull['AttractPosition'][1],*pull['ForceScale'],*release_v['Speed'],*release_v['SpeedCoef'],
            release[1]['ScaleAnim']['SizeScalarAdd'][0],release[1]['ScaleAnim']['SizeScalarCoef'][0]]),file=h)
