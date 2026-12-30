"""Prepare Switch Axe EFX, EPV bindings, textured meshes and the scene atlas.
The runtime still samples the original EFX. No gameplay or host files are copied.
"""
from pathlib import Path
import math
import re
import struct
import sys

import numpy as np
from PIL import Image

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
sys.path.insert(0,str(ROOT/'06_tools'))
from re_efx.assets import (DUMP,read_dump,load,astc_decoder,unpack_effect_texture,surface_slots,
                           material,mesh_maps,atlas_layout,key,rgba,corona_cutout,
                           streak_cutout,STREAK_SEQUENCE,CORONA_SEQUENCE,MAX_FILE_BYTES)
from sunbreak_fx import UvsFile,crop,read_efx,document_data,Scene
from prepare_wire import prepare_wire

SAX='00_0000 00_0001 05_0000 10_0000 10_0050 10_0060 10_0080 10_0081 10_0082 10_0083 10_0084 20_0000 30_0000 30_0001 40_0000 40_0001 40_0002 40_0003 40_0004 40_0010 50_0000'.split()
COMMON=['05_0030','00_0520','00_9150','00_9110']
NAMES=SAX+['cm_'+x for x in COMMON]
def files():
    return [n+'.efx.2818730' for n in NAMES]+['textures.rxa','providers.bin']
EFFECTS=[f'vfx/editor/efd_pl/efd_s-axe/efd_0004_s-axe_{n}.efx.2818730' for n in SAX]+[
    f'vfx/editor/efd_cm/efd_0004_cm_{n}.efx.2818730' for n in COMMON]
MODEL='item/acc/acc031/mod/acc031'
TRACE='vfx/mtu/tex_0004_cm_04_0000.uvs'
FINE_DUST_SEQUENCE=0x20000000
CLASP_SEQUENCE=0x10000000

def edge_material(trace,unit,blobs,image):
    """Bake the two overdrive mask samples onto the existing ribbon.
    No scene colour or extra runtime shader is required for this pass."""
    path=unit['uvs1Path'].lower()
    if (unit['uvs0Path'].lower()!=TRACE or unit['uvs2Path'].lower()!=path or
            path!='vfx/mtu/tex_0004_cm_05_0002.uvs'):
        raise ValueError('Unrecognised 00_0000 texture units')
    uv=UvsFile()
    uv.read(read_dump(DUMP,[path+'.7'])[path+'.7'],7)
    pat,=uv.sequences[0].patterns
    key=uv.textures[pat.texture_index].path.lower()+'.28'
    if key not in blobs:blobs.update(read_dump(DUMP,[key]))
    mask=np.asarray(crop(image(key),pat).getchannel('A'),float)/255
    # The two dimensions inferred from TextureUnit are held constant in
    # this file. Offset and scrolling remain approximations in the atlas.
    y,x=np.indices((trace.height,trace.width))
    profile=np.asarray(trace.getchannel('A'),float)/255
    for slot in ('texUnit2','texUnit3'):
        a,b=[unit[slot][k] for k in ('unkn22','unkn24')]
        if not (0<a<=2 and 0<b<=2):raise ValueError(slot)
        u=(x*a*mask.shape[1]/trace.width).astype(int)%mask.shape[1]
        v=(y*b*mask.shape[0]/trace.height).astype(int)%mask.shape[0]
        profile*=.52+.48*mask[v,u]
    return rgba(profile)
def fit(img,limit):
    if max(img.size)<=limit:return img
    ratio=limit/max(img.size)
    return img.resize(tuple(max(1,round(x*ratio)) for x in img.size),Image.Resampling.LANCZOS)

def pack_mesh(scene,a):
    m=scene.mesh(a)
    xyz=np.asarray(m.positions).reshape(-1,3)
    uv=np.asarray(m.uv0).reshape(-1,2)
    color=np.asarray(m.colors,dtype='uint8').reshape(-1,4)
    faces=np.asarray(m.faces,dtype='<u2')
    name=a['TypeMesh']['MeshPath'].lower()
    if not (0<len(xyz)<=512 and 0<len(faces)<=2048 and len(faces)%3==0 and
            len(uv)==len(color)==len(xyz) and faces.max()<len(xyz) and
            np.isfinite(xyz).all() and np.isfinite(uv).all()):
        raise ValueError(name)
    if name==MODEL+'.mesh':
        # Preserve the albedo. The alpha channel of ALBD is dielectric, not opacity.
        if len(xyz)!=178 or len(faces)!=480:raise ValueError('Unexpected cartridge model')
        n=np.asarray(m.normals,dtype=np.float32).reshape(-1,3)
        color=np.rint(np.clip((n*.5+.5)*255,0,255)).astype(np.uint8)
        color=np.column_stack((color,np.full(len(xyz),255,np.uint8)))
    verts=b''.join(struct.pack('<5f4B',*p,*t,*c) for p,t,c in zip(xyz,uv,color,strict=True))
    return struct.pack('<96sII',key(name),len(xyz),len(faces))+verts+faces.tobytes()

def bindings(dest,scenes):
    import json
    source=ROOT/'02_build/制作资料/曙光斩斧原作_20261218/feedback/providers.json'
    providers=json.loads(source.read_text('utf8'))
    groups={n:[g['name'] for g in s.document['groups']] for n,s in zip(NAMES,scenes,strict=True)}
    expected={'40_0000':['斧','剣'],'30_0001':['ワイヤーリロード','リロード'],
              '40_0001':['加圧','噴射'],'cm_05_0030':['受付','発動'],
              'cm_00_0520':['MAX','MAXaddWeaponSub','unfinished']}
    for n,v in expected.items():
        if groups[n]!=v:raise ValueError((n,groups[n]))
    water,=(i for i,(name,_) in enumerate(scenes[11].layers()) if name=='属性_火_水面用')
    params={q['name']:q['utf8Hash'] for q in scenes[11].document['expression_parameters']}
    rows=[]
    for ty,k in enumerate(('epvs-mot','epvs-prg','epvs')):
        for item,groupset,params_text in providers[k]:
            fid=EFFECTS.index(item['v0'][0].lower()+'.2818730')
            name=NAMES[fid]
            idx=item['ID']
            variant=-1
            if groupset and groupset[0][0] in groups[name]:
                variant=groups[name].index(groupset[0][0])
            color=bytes(item['Color'][c] for c in 'rgba')
            exposed={m:bytes(map(int,v.split(', '))) for m,v in re.findall(r'(Color1?)=\(([\d, ]+)\)',params_text)}
            # EPV's optional group multiplier and expression inputs are
            # independent. A disabled Color still has bytes in the PFB.
            group_color=color if item['ColorEnable'] else b'\xff'*4
            a=exposed.get('Color',b'\xff'*4)
            b=exposed.get('Color1',a)
            scale=item['Scale']['x']
            if not 0<scale<=4 or len(a)!=4 or len(b)!=4:raise ValueError((k,idx))
            # Rotation is specified in degrees by EPV, in radians by Transform3D.
            # The weapon socket remap already includes _j003's 45 cm offset.
            rot=[math.radians(item['Rotation'][c]) for c in 'xyz']
            size=re.search(r'\bSize=([.\d]+)',params_text)
            if item['RotationOrder'] not in (0,2) or sum(bool(x) for x in rot)>1 or item['PlaySpeed']!=1:
                raise ValueError(('Unexpected EPV transform',k,idx))
            rows.append(struct.pack('<HBBif4s4s4s5f',idx,ty,fid,variant,scale,a,b,group_color,*rot,
                                    item['UnparentFrame'],float(size[1]) if size else 1.))
    if len(rows)!=145 or water!=3:raise ValueError('Check EPV provider records')
    with (dest/'providers.bin').open('xb') as f:
        f.write(struct.pack('<4s4I',b'SAP4',len(rows),params['Color'],params['Color1'],water))
        f.writelines(rows)

def return_mask(data):
    # 10_2010 uses Switch BC1. Same GOB layout as rise_dual_blades/effects.py.
    magic,version,w,h,depth,_,fmt,layout=struct.unpack_from('<4sI4HII',data)
    if (magic,version,w,h,depth,fmt,layout)!=(b'TEX\0',28,256,256,1,72,1):
        raise ValueError('Unexpected return ring mask')
    pos,size,padded=struct.unpack_from('<QII',data,40)
    if not 0<size<=padded<=1048576 or pos+size>len(data):
        raise ValueError('Incomplete return ring mask')
    y,x=np.indices((h//4,w//8))
    gx,gy=1<<data[33],1<<(data[32]&15)
    stride=4*gx
    region=(y//(8*gy))*((x.shape[1]+stride-1)//stride)+x//stride
    block=region*gx*gy+(x//4%gx)*gy+y//8%gy
    start=(block*32+((x&2)<<3)+((y&6)<<1)+((x&1)<<1)+(y&1))*16
    if start.max()+16>padded:raise ValueError('Return ring block outside mip')
    buf=np.frombuffer(data[pos:pos+size].ljust(padded,b'\0'),np.uint8)
    return Image.frombytes('RGBA',(w,h),buf[start[...,None]+np.arange(16)].tobytes(),'bcn',(1,'BC1'))

def recall_keys(run,scene,wrap):
    # Restored wirebug. The incoming ribbon contracts on three scaled
    # axes. Glow, sparks and the ring all share its F60 arrival.
    layers=list(scene.layers())
    path=layers[1][1]
    curve=path['Transform3DClip']['clipData']
    ribbon=path['TypeRibbonFollow']
    if (len(layers)!=9 or path['Transform3DClip']['clipBits']!=[448] or
            [k['frameTime'] for k in curve['frames']]!=[0,29,60]*3 or
            curve['clipDuration']!=60 or
            any(v['Spawn']['EmitterDelayFrame'][0]!=60 for _,v in layers[2:8]) or
            ribbon['ScalePlace1Ratio']!=.5 or ribbon['ColorPlace1Ratio']!=.5):
        raise ValueError('Return path or wrist flash changed')
    # Player group 100 / ID 4010. One ribbon and two distinct emitters.
    # Preserve local/world ownership, even with the same mesh and material.
    layers=list(wrap.layers())
    if len(layers)!=4 or layers[1][0]!='bag':raise ValueError('Changed 9110 emitter graph')
    bag=layers[1][1]
    for i,(_,v) in enumerate(layers[2:]):
        mesh=v['TypeMesh']
        if (not mesh['MeshPath'].endswith('_10_1303.mesh') or
                not mesh['MaterialPath'].endswith('_10_0010_01.mdf2') or
                v['ParentOptions']['ParticleUseLocal']!=1-i or
                v['EmitterShape3D']['ShapeType']!=1 or v['Spawn']['MaxParticles']!=5 or
                v['Spawn']['SpawnNum']!=[1,1] or v['Spawn']['EmitterDelayFrame']!=[8,8] or
                v['Spawn']['IntervalFrame']!=[8,8] or v['Spawn']['LoopNum']!=[0,0] or
                [v['Life'][k] for k in ('AppearFrame','KeepFrame','VanishFrame')]!=[[12,12],[10,10],[12,12]]):
            raise ValueError('Changed 9110 mesh or timing')
    shared=('HeadScale','ScalePlace1','ScalePlace1Ratio','HeadColor','ColorPlace1','ColorPlace1Ratio')
    if (any(bag['TypeRibbonFollow'][k]!=ribbon[k] for k in shared) or
            bag['UVSequence']!=path['UVSequence'] or
            bag['Spawn']['EmitterDelayFrame']!=[0,0]):
        raise ValueError('Check 9110 ribbon against 9150')
    life=[bag['Life'][k][0] for k in ('AppearFrame','KeepFrame','VanishFrame')]
    if life!=[8,1,16]:raise ValueError(('Unexpected bag timing',life))
    with (run/'sa_return.h').open('w') as h:
        print('enum { SA_BAG_RISE=%d, SA_BAG_HOLD=%d, SA_BAG_FADE=%d };'%tuple(life),file=h)
        for label,e in [('BAG',bag),('RECALL',path)]:
            r=e['TypeRibbonFollow']
            print('static const float SA_%s_SIZE=%.7ff;'%(label,100*r['SizeScalar'][1]*r['Width'][1]),file=h)
        print('static const ReVec sa_return_curve[]={',file=h)
        for i in range(3):
            print('{%f,%f,%f},'%tuple(curve['frames'][i+3*j]['value'] for j in range(3)),file=h)
        print('};',file=h)
        print('static const float sa_taper[]={%f,%f};'%(ribbon['HeadScale'],ribbon['ScalePlace1']),file=h)
        print('static const uint32_t sa_color[]={%uu,%uu};'%(ribbon['HeadColor'],ribbon['ColorPlace1']),file=h)


def vent_materials(run,scenes):
    """Compile the one-map emitters separately. VertexAnimMap is only present
    on the pressure layer, which takes the shared two-map surface path."""
    sheets={}
    for fid,scene in enumerate(scenes):
        for index,(_,a) in enumerate(scene.layers()):
            mesh=a.get('TypeMesh')
            if not mesh or not mesh['MeshPath'].endswith(('_10_1106.mesh','_01_2012.mesh')):continue
            sheets[fid,index]=mesh
    mdfs={mesh['MaterialPath'].lower()+'.23' for mesh in sheets.values()}
    if len(sheets)!=22 or len(mdfs)!=2:raise ValueError('Unexpected vent materials')
    for path,buf in read_dump(DUMP,sorted(mdfs)).items():
        surface_slots(buf)
        props,defaults=struct.unpack_from('<Q',buf,56)[0],struct.unpack_from('<Q',buf,80)[0]
        off,width=struct.unpack_from('<II',buf,props+2*24+16)
        if width!=4 or struct.unpack_from('<4f',buf,defaults+off)!=(1.,)*4:
            raise ValueError(('Unexpected ColorParam',path))
    with (run/'sa_vent.h').open('w',encoding='ascii') as h:
        for (fid,i),mesh in sheets.items():
            p={v['mdfPropertyIndex']:struct.unpack('<4f',bytes(v['rawValue'])) for v in mesh['properties']}
            if (2 in p or p[20][2:]!=(0.,1.) or p[21][2:]!=(0.,1.) or
                    any(p[k][2]!=p[k][3] for k in (11,12,14,16,17)) or
                    p[14][2]!=1 or not p[15][0] or p[16][2]!=0 or p[17][2]!=1):
                raise ValueError(('Unexpected vent UV or alpha mode',fid,i))
            if mesh['texCount']==2:
                if NAMES[fid]!='40_0001' or i!=4:raise ValueError('Pressure material moved')
                continue
            if mesh['texCount']!=1 or p.get(9,(0,))[0] or p[4][2]>2 or p[4][3]>1:
                raise ValueError(('Vent surface needs another atlas layout',fid,i))
            print('[%d][%d]={%.9g,%.9g,%.9g,%.9g,%.9g,%.9g},'%(
                fid,i,*p[4],p[11][2],p[12][2]),file=h)

def wide_spheres(run,scenes):
    # The three burst surfaces have the same 6 x 2 UV scale. The general
    # 5 x 3 atlas reader deliberately rejects these. Verify the MDF values
    # and generate just this variant, leaving all common bounds intact.
    wide=[]
    for scene in scenes:
        for _,layer in scene.layers():
            m=layer.get('TypeMesh',{})
            if not m.get('MeshPath','').lower().endswith('_01_2004.mesh'):continue
            p={v['mdfPropertyIndex']:v for v in m['properties']}
            if struct.unpack('<4f',bytes(p[4]['rawValue']))[2]<=4:continue
            if (not m['MaterialPath'].lower().endswith('_10_0010_00.mdf2') or m['cbSize']!=176 or
                    m['texCount']!=2 or (wide and m['texPaths']!=wide[0]['texPaths'])):
                raise ValueError('Unexpected SA burst material')
            wide.append(m)
    if len(wide)!=3 or not all(m['properties']==wide[0]['properties'] for m in wide):
        raise ValueError('Unexpected SA burst variants')
    p={v['mdfPropertyIndex']:v for v in wide[0]['properties']}
    path=wide[0]['MaterialPath'].lower()+'.23'
    mdf=read_dump(DUMP,[path])[path]
    surface_slots(mdf)
    props,defaults=struct.unpack_from('<Q',mdf,56)[0],struct.unpack_from('<Q',mdf,80)[0]
    off,width=struct.unpack_from('<II',mdf,props+6*24+16)
    if width!=1 or struct.unpack_from('<f',mdf,defaults+off)[0]!=0.:
        raise ValueError('Expected default displacement zero')
    def read(k,mode,n):
        v=p[k]
        if v['parameterType']!=mode or v['mdfParameterValueCount']!=n:raise ValueError(k)
        a=struct.unpack('<4f',bytes(v['rawValue']))
        if not all(math.isfinite(x) and abs(x)<=10000 for x in a):raise ValueError(k)
        return a
    def constant(k):
        a,b=read(k,2,1)[2:]
        if a!=b:raise ValueError(k)
        return a
    if (read(1,1,4)!=(0.,0.,1.,1.) or read(4,1,4)!=(0.,0.,6.,2.) or 6 in p or
        not read(9,1,1)[0] or not read(15,1,1)[0] or
        any(read(k,2,1)[2:]!=(0.,1.) for k in (7,8,20,21))):
        raise ValueError('Unexpected SA burst offset, displacement or alpha')
    with (run/'sa_sphere.h').open('w',encoding='ascii') as h:
        print('.scale_u=6,.scale_v=2,.dx=1,.dy=1,.vertex_alpha=true,',file=h)
        print('.power=%.9g,.emission=%.9g,.alpha=%.9g,.minimum=%.9g,.maximum=%.9g,'%
              tuple(constant(k) for k in (11,12,14,16,17)),file=h)

def compact_layout(tiles,budget):
    # Preserve 2 px padding and the original pattern resolution, including
    # the space between the new 7 x 3 electric map and the smaller sheets.
    ordered=sorted(tiles.items(),key=lambda kv:(-kv[1].height,-kv[1].width))
    if sum((a.width+4)*(a.height+4) for _,a in ordered)>budget:return None
    best=None
    for width in range(1024,2049,64):
        skyline=np.zeros(width,dtype=np.int32)
        pos=[]
        for tag,img in ordered:
            span=img.width+4
            if span>width:break
            heights=np.lib.stride_tricks.sliding_window_view(skyline,span).max(axis=1)
            x=int(heights.argmin());y=int(heights[x])
            if y+img.height+4>2048:break
            skyline[x:x+span]=y+img.height+4
            pos.append((tag,img,x+2,y+2))
        else:
            area=width*int(skyline.max())
            if area<=budget:
                best=width,int(skyline.max()),pos
                budget=area-1
    return best

def prepare(run):
    run=Path(run).resolve(strict=True)
    if run.parent!=ROOT/'02_build/latest/runs' or not (run/'.mhgu-task').is_file():raise ValueError(run)
    dest=run/'runtime_mods/rise-sa/efx'
    dest.mkdir(parents=True,exist_ok=False)
    scenes=load(EFFECTS)
    from prepare_rim import prepare_rim
    prepare_rim(run,scenes[NAMES.index("30_0001")])
    vent_materials(run,scenes)
    wide_spheres(run,scenes)
    bindings(dest,scenes)
    recall_keys(run,scenes[NAMES.index('cm_00_9150')],scenes[NAMES.index('cm_00_9110')])
    blobs=scenes[0].blobs
    maps={t.lower()+'.28' for s in scenes for _,a in s.layers('TypeMesh') for t in a['TypeMesh']['texPaths']}
    blobs.update(read_dump(DUMP,[MODEL+'.mdf2.23',MODEL+'_albd.tex.28',TRACE+'.7',*sorted(maps-set(blobs))]))
    if (MODEL+'_ALBD.tex').encode('utf-16-le') not in blobs[MODEL+'.mdf2.23']:
        raise ValueError('Wrong casing albedo')
    seq=UvsFile()
    seq.read(blobs[TRACE+'.7'],7)
    pattern=seq.sequences[0].patterns[0]
    trace_tex=seq.textures[pattern.texture_index].path.lower()+'.28'
    if trace_tex not in blobs:blobs.update(read_dump(DUMP,[trace_tex]))
    tiles={};meshes={};images={}
    with astc_decoder(run) as decoder:
        def image(name):
            if name not in images:images[name]=unpack_effect_texture(blobs[name],decoder)
            return images[name]
        trace=crop(image(trace_tex),pattern)
        unit=list(scenes[0].layers())[1][1]['TextureUnit']
        tiles[TRACE,0,0]=fit(edge_material(trace,unit,blobs,image),160)
        for name,s in zip(NAMES,scenes,strict=True):
            data=blobs[s.path]
            if not 48<=len(data)<=MAX_FILE_BYTES:raise ValueError(name)
            (dest/(name+'.efx.2818730')).write_bytes(data)
            for label,a in s.layers():
                mesh=a.get('TypeMesh')
                if mesh:
                    path=mesh['MeshPath'].lower()
                    if path not in meshes:
                        meshes[path]=pack_mesh(s,a)
                        if path==MODEL+'.mesh':
                            tex=image(MODEL+'_albd.tex.28').copy()
                            tex.putalpha(255)
                            tiles[path,0,0]=tex
                        elif path.endswith(('_10_1306.mesh','_10_1303.mesh')):
                            # Combine the two source masks in one atlas cell.
                            line,body=[x.lower()+'.28' for x in mesh['texPaths']]
                            gradient=return_mask(blobs[body]).getchannel('R')
                            glint=image(line).getchannel('A').resize(gradient.size)
                            if path.endswith('_10_1303.mesh'):
                                # Keep the original alpha mask for the moving UV and apply
                                # the second slot only as the geometry's gradient.
                                tiles[path,0,0]=fit(rgba(np.asarray(glint,float)/255),256)
                                tiles[path,0,1]=fit(rgba(np.asarray(gradient,float)/255),128)
                            else:
                                mask=np.asarray(gradient,float)*np.asarray(glint,float)/255
                                tiles[path,0,0]=fit(rgba(mask/255),128)
                        elif path.endswith('_01_2004.mesh'):
                            # One extra repeat in U and V allows per-instance
                            # scrolling without wrapping within a triangle.
                            base,deform,_=mesh_maps(a,decoder,DUMP,blobs)
                            if base.size!=(720,432):raise ValueError('Unexpected electric map')
                            cell=base.crop((0,0,144,144)).resize((96,96),Image.Resampling.LANCZOS)
                            tiles[path,0,0]=Image.fromarray(np.tile(np.asarray(cell),(3,7,1)))
                            tiles[path,0,1]=deform
                        else:
                            # The cylinder and the flare have distinct UV animations.
                            # One of the pressure layers overrides its base mask.
                            t=image(mesh['texPaths'][0].lower()+'.28')
                            mask=np.asarray(t.getchannel('A'),float)/255
                            if path.endswith('_10_1106.mesh'):
                                # Repeat on the sheet so the interpolated UV can cross
                                # a whole texture boundary inside one triangle.
                                cell=fit(rgba(mask**.86),96)
                                tiles[path,0,0]=Image.fromarray(np.tile(np.asarray(cell),(5,4,1)))
                            else:
                                cell=fit(rgba(mask**.86),96)
                                tiles[path,0,0]=Image.fromarray(np.tile(np.asarray(cell),(2,5,1)))
                    if path.endswith('_01_2012.mesh') and len(mesh['texPaths'])==2:
                        tex=image(mesh['texPaths'][1].lower()+'.28')
                        mask=np.asarray(tex.getchannel('R'),float)/255
                        tiles[path,0,1]=fit(rgba(mask),160)
                u=a.get('UVSequence')
                if not u or not u.get('UVSPath'):continue
                # Preserve the visible trail and element particles. No scene
                # colour sampling, heat haze, radial distortion or water lens.
                if 'Distortion' in a and 'TypePolygonTrail' not in a and not label.startswith('属性_水'):continue
                path=u['UVSPath'].lower()
                seq=s.sequences[path+'.7']
                sequence=u['SequenceNo'][0]
                first,count=u['PatternNo']
                for i in range(first,first+count):
                    tag=(path,sequence,i)
                    pat=seq.sequences[sequence].patterns[i]
                    img=crop(image(seq.textures[pat.texture_index].path.lower()+'.28'),pat)
                    if tag not in tiles:
                        if count>=16:
                            # Keep every animation cell; don't substitute one frame of smoke.
                            pic=fit(img,72)
                            alpha=np.asarray(pic.getchannel('A'),float)/255
                            if np.std(alpha)<.003:alpha=np.asarray(pic.getchannel('R'),float)/255
                            tiles[tag]=rgba(alpha**.88)
                        elif 'TypePolygonTrail' in a:
                            alpha=np.asarray(img.getchannel('A'),float)/255
                            if alpha.max()<.01:alpha=np.asarray(img.getchannel('R'),float)/255
                            tiles[tag]=fit(rgba(alpha),128)
                        else:tiles[tag]=fit(material(img,a),156)
                    # Hot sparks and drifting flecks share a texture but have
                    # different alpha cuts. Keep their separate material masks.
                    if name in ('30_0000','30_0001') and path.endswith('_01_0108.uvs'):
                        # The ALPG frame has nonzero alpha right up to its
                        # corners. Isolate the hot core from element smoke.
                        level=a['ShaderSettings']['LayerNegative']
                        ar=np.asarray(img.getchannel('A'),float)/255
                        core=rgba(np.clip((ar+level)/(1+level),0,1))
                        tiles[path,sequence|CLASP_SEQUENCE,i]=fit(streak_cutout(core),112)
                    if (path.endswith('_06_0051.uvs') and
                            a.get('Velocity3D',{}).get('VelocityType')==2):
                        fine=path,sequence|FINE_DUST_SEQUENCE,i
                        if fine not in tiles:tiles[fine]=fit(material(img,a),192)
                    if 'TypeLightning3D' in a:
                        tiles[path,sequence|CORONA_SEQUENCE,i]=corona_cutout(tiles[tag])
                    if a.get('TypeNodeBillboard',{}).get('Stretch'):
                        tiles[path,sequence|STREAK_SEQUENCE,i]=fit(streak_cutout(img),80)
        prepare_wire(run,tiles,image,blobs)
    # Scale only the largest animated sheets to fit the existing per-file
    # asset budget. Keep the mesh topology and the original pattern count.
    overhead=20+120*len(tiles)+sum(len(b) for b in meshes.values())
    if len(tiles)>384 or len(meshes)!=6:raise ValueError((len(tiles),len(meshes)))
    for limit in (72,68,64,60,56,52,48,44,40):
        packed={k:fit(v,limit) if '_02_' in k[0] else v for k,v in tiles.items()}
        try:
            w,h,placement=atlas_layout(packed)
            if overhead+w*h*4<=MAX_FILE_BYTES:break
        except ValueError:pass
        result=compact_layout(packed,(MAX_FILE_BYTES-overhead)//4)
        if result:
            w,h,placement=result
            break
    else:raise ValueError('Cannot fit EFX texture sequences')
    atlas=Image.new('RGBA',(w,h))
    with (dest/'textures.rxa').open('xb') as f:
        f.write(struct.pack('<4s4I',b'RXA1',w,h,len(tiles),len(meshes)))
        for (name,seq,index),img,x,y in placement:
            f.write(struct.pack('<96s6I',key(name),seq,index,x,y,img.width,img.height))
            atlas.paste(img,(x,y))
        f.writelines(meshes.values())
        f.write(atlas.tobytes())
    print(f'SA EFX: {len(scenes)} files, {len(meshes)} meshes, {len(tiles)} UV cells, {w} x {h}, animated cell cap {limit}')

if __name__=='__main__':prepare(sys.argv[1])
