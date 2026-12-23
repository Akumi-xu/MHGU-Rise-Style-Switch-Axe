"""Private native GU sprite emitters and PEL descriptors for Switch Axe."""
from zipfile import ZipFile
import struct
import sys
from rise_shared_wire.bank import entries,pel_groups,ROOT,EFX,PEL
from rebuild_gu_vfx import NATIVE_ARC,DONOR_ARCS,load_mask,sprite,sprite_offset,TEX,EAN
from rebuild_gu_flashes import gradient_texture
from replace_gu_move_fx import rebind_atlas

# Only the new actions need private layers. Stock sword electricity,
# morph sparks, exhaust and detonations stay in the original w08 PEL.
# (source, PEL scale, retained model slots, optional colour accents)
MODELS={
    'crescent': ('G0125',.73,(1,3),{}),             # Sword Dance, finishers only
    'impact':   ('G0294',.78,(0,2,3),{}),           # Tempest Axe
    'echo':     ('G1583',.125,(11,13,14,15,18),{}), # hot phial core, no smoke
    'clasp':    ('G1584',.43,(0,1),{}),             # short mechanical sparks
    'flux':     ('G0199',.69,(0,4,6),{}),           # Energy Charge
    'spool':    ('G0199',.45,(0,6),{0:(59,194,170,132),6:(106,235,215,137)}),
    # Weapon-bound GU sword and discharge arcs. Use one warm layer of
    # each, with the stock UV animation. The hook supplies the live centre.
    'charge':   ('G1581',.69,(0,),{0:(206,105,30,188)}),
    'surge':    ('G1582',.63,(0,),{0:(224,128,49,208)}),
    'parry':    ('G0236',.92,(1,2),{1:(148,219,255,213),2:(86,189,226,150)}),
    # Short GU hit flash and the fast fading discharge arc. Keep these
    # separate from the normal, weapon-parented w08 electricity.
    'bite':     ('G1584',.44,(0,1),{}),
    'pressure': ('G1582',.52,(1,),{1:(225,105,41,205)}),
}
def native_models(members,requests,metadata):
    sys.path.insert(0,str(ROOT/'06_tools/gu_effects'))
    from native_fx import Library,bind,arc_record,EFL
    from layers import slices
    prefix='effect/sanative/'
    lib=Library()
    try:
        parts=slices(lib,'effect/samedia',{prefix+key:(code,slots,tints)
                     for key,(code,_,slots,tints) in MODELS.items()})
    finally:lib.db.close()
    if parts.keys() & members.keys():raise ValueError('Switch Axe model collision')
    for i,(key,(code,scale,slots,tints)) in enumerate(MODELS.items()):
        path=prefix+key
        b=bytearray(parts[path,EFL][1])
        for j in range(len(slots)):
            emitter,unit,timer=struct.unpack_from('<III',b,48+16*j)
            delay,keep,fade,loop=struct.unpack_from('<4I',b,48+(timer>>8))
            if unit&255!=5 or loop or not 0<delay+keep+fade<=32:raise ValueError((code,j))
            # Mirror Shroud is centred on the hunter. The two private
            # arcs resolve the blade centre at draw time instead of using
            # the fixed Z+100 bias of the original weapon request.
            if key in ('parry','charge','surge','pressure'):
                joint=48+struct.unpack_from('<I',b,48+16*len(slots)+4*(emitter&255))[0]
                struct.pack_into('<3f',b,joint+32,0.,0.,0.)
        parts[path,EFL]=arc_record(b)
        uid=0x4700+i
        requests.append(bind(path,uid,scale))
        metadata.append(f'RISE_WIRE(SA_{key.upper()}, "{path}", 0x{uid:04x}, 0)')
    members.update(parts)

def append(members,requests,metadata):
    source=ROOT/'02_build/成品MOD/盾斧崛起风格/崛起风格盾斧_v1.5.0-Recomp-Full.zip'
    if not source.exists():
        source=source.with_name('Rise-Style-Charge-Blade_v1.5.6-Recomp-Full.zip')
    with ZipFile(source) as z:
        template=entries(z.read('romfs/nativeNX/arc/forge/rise_cb_wire.arc'))
    desc=next(x for x in pel_groups(template['effect/pel/pl/rise_cb_wire',PEL][1])[2] if x['uid']==0x3e7c)
    def donor(k):return entries((NATIVE_ARC/DONOR_ARCS[k]).read_bytes())
    common=donor('common')
    core=load_mask(common,'cm110_001_GSM')
    haze=load_mask(common,'cm100_001_GSM')
    rim=load_mask(common,'cm139_000')
    spark=load_mask(donor('zinogre'),'cm200_212',(0,.21,1.,.76))
    # Shared travel, swap and Redirection retain the other two weapons'
    # colours. Indicators use the GU Switch Axe's own soft light texture.
    import numpy as np
    from PIL import Image
    y,x=np.indices((spark.height,spark.width))
    edge=np.minimum(np.minimum(x,spark.width-1-x)/spark.width,np.minimum(y,spark.height-1-y)/spark.height)
    spark=Image.fromarray((np.asarray(spark)*np.clip(edge*6,0,1)).astype('uint8'))
    mint=(8,209,154)
    glint=sprite((haze,(174,174),(128,128),0,.52),(core,(48,48)),(spark,(233,27),(128,128),37),(spark,(164,19),(128,128),-53))
    halo=sprite((rim,(205,205),(128,128),0,.46),(haze,(178,178),(128,128),0,.5),(spark,(235,23),(128,128),-19),(core,(69,69)))
    cross=sprite((haze,(174,110),(128,128),0,.46),(spark,(251,34)),(core,(89,63)))
    axe=entries((NATIVE_ARC/'shell/pl/w08.arc').read_bytes())
    glow=load_mask(axe,'cm150_000',(.25,.25,.50,.50))
    lamp=sprite((glow,(158,158)),(core,(62,62)))
    shapes=[
        ('silk',glint,mint,.76,3,10,230),
        ('bookblue',halo,(43,122,255),.73,4,11,202),
        ('bookred',halo,(255,44,22),.73,4,11,202),
        ('aiki',cross,(75,186,255),1.52,4,11,249),
        ('return',halo,mint,.65,3,11,186),
        ('beacon',sprite((core,(149,149)),(haze,(168,168),(128,128),0,.38)),mint,.29,21,13,246),
        ('hot',lamp,(247,118,37),.63,64,6,193),
        ('amp',lamp,(255,180,75),.72,64,6,210),
        ('flare',lamp,(255,167,53),.94,5,12,236),
        ('guard',lamp,(253,155,74),.65,64,6,214),
        ('mark',lamp,(255,131,41),.58,64,6,222)]
    def put(name,kind,blob):members[name,kind]=(len(blob)|0x40000000,bytes(blob))
    for i,(tag,mask,color,size,keep,fade,alpha) in enumerate(shapes):
        path='effect/rise_sa/'+tag
        tex=path+'_a'
        uid=0x46a0+i
        b=bytearray(template['effect/rise_cb/swap_flash',EFX][1])
        at=sprite_offset(b,tag)
        rebind_atlas(b,at,tex)
        struct.pack_into('<f',b,at+40,size)
        b[at+72:at+80]=bytes((255,255,255,alpha))*2
        life=48+(struct.unpack_from('<I',b,56)[0]>>8)
        struct.pack_into('<4I',b,life,0,keep,fade,0)
        peak=(255,248,215) if tag in ('hot','amp','flare','guard','mark') else (225,255,255)
        put(tex,TEX,gradient_texture(mask,color,peak))
        members[tex,EAN]=template['effect/rise_cb/mask_pulse',EAN]
        # GU binds the atlas when the EFL loads. Neither PEL success nor a
        # non-null proof means that the generator can see a later TEX/EAN.
        put(path,EFX,b)
        payload=bytearray(desc['raw'][desc['payload']:])
        struct.pack_into('<H',payload,48,uid)
        requests.append(bytes([len(path)])+path.encode()+b'\x01\0'+payload)
        metadata.append(f'RISE_WIRE(SA_{tag.upper()}, "{path}", 0x{uid:x}, 0)')

    # One GU polyline for the Wirebug only. No generated blade bolts.
    from build_wire_line import line_atlas
    silk_atlas='effect/rise_sa/filament'
    tex,ean=line_atlas((0,224,255,255,255,247,203,0))
    put(silk_atlas,TEX,tex)
    put(silk_atlas,EAN,ean)
    tag,uid,colour,width,gain='orbit',0x46b1,(76,224,255),6.,1.92
    path='effect/rise_sa/'+tag
    b=bytearray(members['effect/rise_base/silk_line',EFX][1])
    if len(b)!=1168 or b[641]!=2:raise ValueError('GU strip')
    count=21
    b[641]=count
    for offset in (272+0x70,272+0x130):
        if bytes(b[offset:offset+64]).rstrip(bytes(1))!=b'effect/rise_ls/line_atlas':
            raise ValueError('Unexpected GU line atlas')
        b[offset:offset+64]=silk_atlas.encode().ljust(64,bytes(1))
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
