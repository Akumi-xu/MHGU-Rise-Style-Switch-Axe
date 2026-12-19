"""Private native GU sprite emitters and PEL descriptors for Switch Axe."""
from zipfile import ZipFile
import struct
import sys
from rise_shared_wire.bank import entries,pel_groups,ROOT,EFX,PEL
from rebuild_gu_vfx import NATIVE_ARC,DONOR_ARCS,load_mask,sprite,sprite_offset,TEX,EAN
from rebuild_gu_flashes import gradient_texture
from replace_gu_move_fx import rebind_atlas

# GU model layers retain their animated UVs and scale curves. Each accent is
# a finite request, including the two-tone edge and staggered blast layers.
MODELS={
    # Reserve sweeping geometry for the compressed and counter finishers.
    'crescent': ('G0125',.81,{1:(255,203,111,164),3:(255,136,42,130)}),
    # Tempest Axe contact and an inverted palette for the phial detonation.
    'impact': ('G0294',.77,{0:(255,142,34,225),3:(255,91,12,202)}),
    'rupture': ('G0294',.95,{0:(61,171,255,191),2:(32,90,255,78),3:(58,214,255,183)}),
    # Energy Charge ring; the narrower, upright arc is reserved for success.
    'flux': ('G0199',.68,{0:(255,154,43,195),6:(255,204,113,132)}),
    'spool': ('G0199',.46,{0:(32,220,160,126),6:(67,246,186,148)}),
    'parry': ('G0236',.95,{1:(79,169,255,221),2:(128,228,255,190)}),
}
def native_models(members,requests,metadata):
    sys.path.insert(0,str(ROOT/'06_tools/gu_effects'))
    from native_fx import Library,bind,arc_record,EFL
    from layers import slices
    prefix='effect/sanative/'
    lib=Library()
    try:
        parts=slices(lib,'effect/samedia',{prefix+key:(code,sorted(tints),tints)
                     for key,(code,_,tints) in MODELS.items()})
    finally:lib.db.close()
    if parts.keys() & members.keys():raise ValueError('Switch Axe model collision')
    for i,(key,(code,scale,tints)) in enumerate(MODELS.items()):
        path=prefix+key
        b=bytearray(parts[path,EFL][1])
        for j in range(len(tints)):
            emitter,unit,timer=struct.unpack_from('<III',b,48+16*j)
            delay,keep,fade,loop=struct.unpack_from('<4I',b,48+(timer>>8))
            if unit&255!=5 or loop or not 0<delay+keep+fade<=32:raise ValueError((code,j))
            gain=1.34 if key in ('crescent','rupture') else 1.70
            struct.pack_into('<f',b,48+(unit>>8)+32,gain)
            joint=48+struct.unpack_from('<I',b,48+16*len(tints)+4*(emitter&255))[0]
            struct.pack_into('<3f',b,joint+32,0.,0.,0.)
        parts[path,EFL]=arc_record(b)
        uid=0x4700+i
        requests.append(bind(path,uid,scale))
        metadata.append(f'RISE_WIRE(SA_{key.upper()}, "{path}", 0x{uid:04x}, 0)')
    members.update(parts)

def append(members,requests,metadata):
    source=ROOT/'02_build/成品MOD/盾斧崛起风格/崛起风格盾斧_v1.5.0-Recomp-Full.zip'
    with ZipFile(source) as z:
        template=entries(z.read('romfs/nativeNX/arc/forge/rise_cb_wire.arc'))
    desc=next(x for x in pel_groups(template['effect/pel/pl/rise_cb_wire',PEL][1])[2] if x['uid']==0x3e7c)
    def donor(k):return entries((NATIVE_ARC/DONOR_ARCS[k]).read_bytes())
    common=donor('common')
    core=load_mask(common,'cm110_001_GSM')
    haze=load_mask(common,'cm100_001_GSM')
    rim=load_mask(common,'cm139_000')
    spark=load_mask(donor('zinogre'),'cm200_212',(0,.21,1.,.76))
    bolt=load_mask(donor('boltreaver'),'em081_04_000',(.01,.01,.66,.21))
    blast=load_mask(donor('brachydios'),'em063_00_000',(.015,.018,.47,.44))
    # Soften the four cut edges of cropped monster textures.
    import numpy as np
    from PIL import Image,ImageChops
    def feather(mask):
        y,x=np.indices((mask.height,mask.width))
        a=np.minimum(x,mask.width-1-x)/mask.width
        b=np.minimum(y,mask.height-1-y)/mask.height
        return Image.fromarray((np.asarray(mask)*np.clip(np.minimum(a,b)*6,0,1)).astype('uint8'))
    spark,bolt,blast=map(feather,(spark,bolt,blast))
    sun=(255,98,13);ice=(19,110,255);mint=(8,209,154)
    axe=entries((NATIVE_ARC/'shell/pl/w08.arc').read_bytes())
    jaw=feather(load_mask(entries((NATIVE_ARC/'enemy/em082_00.arc').read_bytes()),
                           'em082_00_001_GSM',(.58,.025,.995,.975)))
    edge=feather(load_mask(axe,'cm120_005',(0,0,1,.24)))
    broad=feather(load_mask(axe,'cm120_005',(0,.24,1,.48)))
    rays=feather(load_mask(axe,'cm202_060_GSM',(0,0,.50,.50)))
    center=feather(load_mask(axe,'cm150_000',(.25,.25,.50,.50)))
    wave=feather(load_mask(common,'cm200_200_GSM',(.01,.51,.50,.99)))
    # Two opposing clasps, broad and fine edges, then the same broken rim
    # rotated around the phial core. Preserve the silhouette of the GU masks.
    clasp=sprite((jaw,(80,191),(184,116),15),(jaw,(80,191),(72,140),195),
                  (edge,(239,39),(128,128),15),(core,(67,67)),(haze,(170,170),(128,128),0,.5))
    # GU Switch Axe rays, Astalos arcs and common light masks. The radial
    # core is brief, the open centre of the brace keeps the weapon readable.
    ignition=sprite((rays,(245,245),(128,128),30,.79),(blast,(151,151),(128,128),0,.55),
                    (center,(143,143)),(core,(84,84)),(bolt,(226,56),(128,128),43),
                    (bolt,(212,49),(128,128),-56))
    brace=sprite((haze,(157,157),(128,128),0,.53),(bolt,(200,51),(128,128),21),
                 (bolt,(162,27),(128,128),-49),(core,(57,57)))
    vapor=sprite((wave,(183,180),(128,128),40,.37),(haze,(195,159),(128,128),0,.38),
                 (broad,(232,64),(128,128),16,.7),(core,(64,51)))
    axe_edge=sprite((broad,(248,82),(128,128),-26),(core,(74,74)),(haze,(145,145),(128,128),0,.45))
    detonate=sprite((rays,(215,215),(128,128),20,.87),(center,(155,155),(128,128),0,.71),(core,(66,66)),
                     (edge,(236,53),(128,128),24),(bolt,(202,64),(128,128),-63))
    # Cut the centre out of GU's soft sphere like CB. Keep the irregular
    # wave as a dim inner lip so its white blocks never obscure the contact.
    axis=(np.arange(256)+.5)/128.-1.
    radius=np.hypot(axis[:,None],axis[None,:])
    band=np.clip((radius-.67)/.15,0,1)*np.clip((.98-radius)/.10,0,1)
    hollow=ImageChops.multiply(rim.resize((256,256)),Image.fromarray(np.uint8(band*255)))
    shell=sprite((wave,(197,197),(128,128),26,.27),(hollow,(242,242),(128,128),0,.92),
                 (jaw,(94,222),(186,128),0,.92),(jaw,(94,222),(70,128),180,.92))
    riposte=sprite((jaw,(91,206),(186,128),0),(jaw,(91,206),(70,128),180),
                    (edge,(246,53),(128,128),42),(edge,(238,42),(128,128),-48),(core,(74,74)))
    glint=sprite((haze,(174,174),(128,128),0,.52),(core,(48,48)),(spark,(233,27),(128,128),37),(spark,(164,19),(128,128),-53))
    arc=sprite((haze,(144,144)),(bolt,(195,58),(128,128),28),(core,(94,94)))
    halo=sprite((rim,(205,205),(128,128),0,.46),(haze,(178,178),(128,128),0,.5),(spark,(235,23),(128,128),-19),(core,(69,69)))
    shock=sprite((blast,(178,168),(128,128),23,.49),(haze,(196,196),(128,128),0,.65),(core,(68,68)),(spark,(250,28),(128,128),19),(bolt,(241,72),(128,128),-54))
    shapes=[
        ('shift',clasp,sun,.84,5,8,245),('slam',shock,sun,1.32,6,20,245),
        ('hot',axe_edge,sun,.44,64,6,185),('amp',arc,sun,.39,64,6,160),
        ('awake',shell,sun,1.04,5,17,219),('blast',detonate,ice,1.15,5,17,238),
        ('pulse',arc,sun,.66,3,8,230),('silk',glint,mint,.76,3,10,230),
        ('charge',glint,mint,.90,9,22,229),('guard',brace,sun,.68,64,6,209),
        ('retort',riposte,(41,99,255),1.12,4,16,228),('jet',arc,ice,.55,7,7,211),
        ('ignition',ignition,sun,1.56,3,14,251),('discharge',shell,sun,1.43,1,12,185),
        ('mark',clasp,ice,.51,64,6,209),('ring',shell,ice,1.66,2,14,208)]
    cross=sprite((haze,(174,110),(128,128),0,.46),(spark,(251,34)),(core,(89,63)))
    shapes.extend([('bookblue',halo,(43,122,255),.73,4,11,202),
                   ('bookred',halo,(255,44,22),.73,4,11,202),
                   ('aiki',cross,(75,186,255),1.52,4,11,249),
                   ('return',halo,mint,.65,3,11,186),
                   ('beacon',sprite((core,(149,149)),(haze,(168,168),(128,128),0,.38)),mint,.29,21,13,246),
                   ('vapor',vapor,(163,185,198),1.08,5,8,179),
                   # Private burst masks keep normal and short releases unchanged.
                   ('pressure',shock,sun,1.94,5,14,248),
                   ('overload',detonate,ice,2.07,7,20,255)])
    def put(name,kind,blob):members[name,kind]=(len(blob)|0x40000000,bytes(blob))
    for i,(tag,mask,color,size,keep,fade,alpha) in enumerate(shapes):
        path='effect/rise_sa/'+tag
        tex=path+'_a'
        uid=0x46a0+i+(2 if i>=16 else 0)  # b0/b1 reserved for electric and silk strips
        b=bytearray(template['effect/rise_cb/swap_flash',EFX][1])
        at=sprite_offset(b,tag)
        rebind_atlas(b,at,tex)
        struct.pack_into('<f',b,at+40,size)
        b[at+72:at+80]=bytes((255,255,255,alpha))*2
        life=48+(struct.unpack_from('<I',b,56)[0]>>8)
        struct.pack_into('<4I',b,life,3 if tag in ('ring','discharge') else 0,keep,fade,0)
        peak=(255,252,238) if color==sun else (225,255,255)
        if tag in ('ring','blast'):peak=(150,226,255)
        put(tex,TEX,gradient_texture(mask,color,peak))
        members[tex,EAN]=template['effect/rise_cb/mask_pulse',EAN]
        # GU binds the atlas when the EFL loads. Neither PEL success nor a
        # non-null proof means that the generator can see a later TEX/EAN.
        put(path,EFX,b)
        payload=bytearray(desc['raw'][desc['payload']:])
        struct.pack_into('<H',payload,48,uid)
        requests.append(bytes([len(path)])+path.encode()+b'\x01\0'+payload)
        metadata.append(f'RISE_WIRE(SA_{tag.upper()}, "{path}", 0x{uid:x}, 0)')

    # Reuse the GU silk polyline, now in weapon space or on the hunter.
    # Both ends fade along V. The brighter centre of the electric line
    # saturates towards ivory while the thinner edge stays amber.
    from build_wire_line import line_atlas
    blade_atlas='effect/rise_sa/filament'
    tex,ean=line_atlas((0,224,255,255,255,247,203,0))
    put(blade_atlas,TEX,tex)
    put(blade_atlas,EAN,ean)
    from mtgu_tex import swizzle_mip,_pack_tex
    # A fine white-hot core, a short amber penumbra and feathered ends.
    u=np.abs((np.arange(64)+.5)/32.-1.)
    fall=np.interp(np.linspace(0.,1.,64),[0,.08,.22,.74,.94,1],[0,.72,1,1,.75,0])
    voltage=np.empty((64,64,4),np.uint8)
    for channel,curve in enumerate([[255,255,245,160,0],[249,192,107,63,0],
                                    [195,69,12,2,0],[255,225,105,51,0]]):
        voltage[:,:,channel]=np.rint(fall[:,None]*np.interp(u,[0,.09,.21,.46,1],curve)[None,:])
    tiled=swizzle_mip(voltage,64,64,1,1,4)
    put('effect/rise_sa/ion',TEX,_pack_tex(64,64,1,7,[0],tiled,8,0,2,1,1))
    put('effect/rise_sa/ion',EAN,ean)
    for tag,uid,colour,width,gain in [('voltage',0x46b0,(255,243,219),17.,1.7),
                                      ('orbit',0x46b1,(76,224,255),6.,1.92)]:
        path='effect/rise_sa/'+tag
        b=bytearray(members['effect/rise_base/silk_line',EFX][1])
        if len(b)!=1168 or b[641]!=2:raise ValueError('GU strip')
        count=17 if tag=='voltage' else 21
        atlas='effect/rise_sa/ion' if tag=='voltage' else blade_atlas
        b[641]=count
        for offset in (272+0x70,272+0x130):
            if bytes(b[offset:offset+64]).rstrip(bytes(1))!=b'effect/rise_ls/line_atlas':
                raise ValueError('Unexpected GU line atlas')
            b[offset:offset+64]=atlas.encode().ljust(64,bytes(1))
        b[344:352]=b[648:656]=bytes((*colour,220))*2
        struct.pack_into('<f',b,304,gain)
        struct.pack_into('<f',b,656,width)
        struct.pack_into('<4I',b,848,0,248,0,0)
        put(path,EFX,b)
        row=requests[2]
        payload=bytearray(row[3+row[0]:])
        struct.pack_into('<H',payload,48,uid)
        requests.append(bytes([len(path)])+path.encode()+b'\x01\0'+payload)
        metadata.append(f'RISE_WIRE(SA_{tag.upper()}, "{path}", 0x{uid:x}, {count})')
    native_models(members,requests,metadata)
