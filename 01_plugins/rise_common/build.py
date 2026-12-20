"""Link shared services and the Switch Axe into one Forge plugin."""
from pathlib import Path
import argparse, os, shutil, struct, subprocess as sp, sys, zlib

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
CB=HERE.parent/'rise_charge_blade'
SA=HERE.parent/'rise_switch_axe'
SUPPORT=HERE.parent/'native_mod_menu'
sys.path[:0]=[str(CB),str(SUPPORT),str(HERE.parent)]
from nro import convert
from rise_switch_axe.meter_source import build as make_meter
import build_motions as bm

def make_travel(weapon, dest):
    """Import shared movement and weapon clips while retaining GU entries."""
    key=f'w{weapon:02d}'
    arc=Path('nativeNX/arc/player/quest')/(key+'.arc')
    original=(bm.GU_ROMFS/arc).read_bytes()
    magic,version,count=struct.unpack_from('<4sHH',original)
    if (magic,version)!=(b'ARC\0',17):raise ValueError(arc)
    member=f'player/mot/{key}/{key}'.encode()
    pos,=[12+80*i for i in range(count) if original[12+80*i:76+80*i].rstrip(b'\0').replace(b'\\',b'/')==member]
    size,flags,offset=struct.unpack_from('<III',original,pos+68)
    old=zlib.decompress(original[offset:offset+size])
    if len(old)!=(flags&0x3fffffff):raise ValueError('LMT size')
    pak=bm.Pak(bm.RISE_PAK)
    try:
        field,wire=[bm.MotionList(pak.data(i)) for i in (33641,9001)]
    finally:pak.f.close()
    slots={s for _,s in bm.WIRE_MOTIONS+bm.WIRE_LAND_MOTIONS+bm.WIRE_FIELD_LAND_MOTIONS}-bm.WALL_ONLY_SLOTS
    # make_bank validates 0/8/10 as empty and compares each original clip.
    bank=bm.make_bank(old,None,field,wire,travel_slots=slots)
    from rise_switch_axe.ground_assets import append_ground
    bank=append_ground(bm,old,bank,dest.parents[1]/'sa_ground.h')
    packed=zlib.compress(bank,9)
    data=bytearray(original)
    struct.pack_into('<III',data,pos+68,len(packed),(flags&0xc0000000)|len(bank),len(data))
    data.extend(packed)
    from rise_switch_axe.ground_assets import append_shapes
    append_shapes(data)
    path=dest/arc
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_bytes(data)
    table=bm.gu_lmt.anims(bank)
    print(key,'travel',len(slots),'capacity',len(table),'details: slots.h')
    with (dest.parents[1]/'slots.h').open('w') as out:
        # Frame lengths are a compatibility check for the matching active LMT.
        out.write('static const RiseClip clips[]={\n')
        for slot in sorted(slots):
            frames=struct.unpack_from('<I',bank,table[slot]+8)[0]
            out.write(f'    {{{slot},{frames}}},\n')
        out.write('};\n')
    return arc

def member_table(path, selected=()):
    """Read the member table once, seeking only to the payloads under test."""
    with path.open('rb') as f:
        header=f.read(12)
        magic,_,count=struct.unpack_from('<4sHH',header)
        if magic!=b'ARC\0':
            raise ValueError(('Invalid ARC',path))
        rows=[]
        spans={}
        for _ in range(count):
            name,kind,size,flags,offset=struct.unpack('<64s4I',f.read(80))
            rows.append((name,kind,flags))
            key=name.rstrip(b'\0').replace(b'\\',b'/')
            if key in selected:
                if key in spans:raise ValueError(('Duplicate member',key,path))
                spans[key]=(offset,size)
        payloads={}
        for key in selected:
            if key not in spans:raise ValueError(('Missing member',key,path))
            offset,size=spans[key]
            f.seek(offset)
            payloads[key]=zlib.decompress(f.read(size))
        return rows,payloads

def compare_members(expected,restored,selected=()):
    rows,original=member_table(expected,selected)
    other,merged=member_table(restored,selected)
    if rows!=other:raise ValueError(('Restored ARC member table differs',restored))
    for key in selected:
        if original[key]!=merged[key]:raise ValueError(('Restored player member differs',key))
    return len(rows)

def assets(run):
    from build_scroll_hud import write_scroll_hud
    raw=run/'scroll.h'
    write_scroll_hud(raw,guide_back=False,item_wheel=False)
    make_meter(run)
    bm.write_wire_wait_data(run/'wire_wait_data.h')
    src=run/'original-edits/romfs'
    from rise_switch_axe import mechanics
    equipment=mechanics.build(bm,src,run)
    arc=make_travel(8,src)
    from build_book_menu import build as book_menu
    book_menu(src/'nativeNX')
    tool=ROOT/'.tools/arcBarber-1.3/arctool.py'
    for op,inp,out,flags in [('trim',src.parent,run/'RiseSwitchAxe',['--flat']),('merge',run/'RiseSwitchAxe',run/'restored',[])]:
        sp.run([sys.executable,'-B',tool,op,bm.GU_ROMFS,inp,'--out',out,*flags],check=True)
    from build_charge_hud import LANGUAGES
    counts=[]
    for lang in LANGUAGES:
        menu=Path('nativeNX')/lang/'arc/village'/f'common_{lang}.arc'
        counts.append(compare_members(src/menu,run/'restored/romfs'/menu))
    for item in equipment:
        counts.append(compare_members(src/item,run/'restored/romfs'/item))
        mechanics.check_merge(item,src,run/'restored/romfs')
    counts.append(check_player(src,run/'restored/romfs',arc))
    print(f'Restored {len(counts)} ARC tables ({sum(counts)} members), weapon motions and player motion/hit data OK')

def check_player(src,restored,arc):
    return compare_members(src/arc,restored/arc,(b'player/mot/w08/w08',b'player/hit/pl_we08_hitsize'))

def compile_plugin(run, target, source, name, exports, extra=()):
    cc=os.environ.get('ARM_CC') or shutil.which('arm-none-eabi-gcc')
    elf=run/(name+'.elf')
    ld=run/(name+'.map')
    ld.write_text('{ global: init; fini; forge_onLoad; forge_onInit; forge_onUpdate; '+exports+' local: *; };')
    sp.run([cc,'-std=c11','-mcpu=cortex-a57','-marm','-mfpu=neon','-mfloat-abi=softfp','-O2',
        '-fPIC','-ffreestanding','-fno-builtin','-fno-stack-protector','-fno-unwind-tables',
        '-fno-asynchronous-unwind-tables','-fvisibility=hidden','-nostdlib','-shared','-Wall','-Wextra',
        '-Werror','-I',run,'-I',HERE,'-I',CB,'-I',HERE.parent/'rise_shared_wire',
        source,SA/'adapter.c',SUPPORT/'src/nro_start.S','-Wl,-T,'+str(SUPPORT/'src/nro.ld'),'-Wl,--hash-style=both',
        '-Wl,--version-script='+str(ld),'-Wl,--build-id=none','-Wl,-z,noexecstack','-Wl,-init,init,-fini,fini',
        *extra,'-o',elf],check=True)
    dest=run/target/'romfs/nativeNX/plugins'/(name+'.nro')
    sys.path.insert(0,str(ROOT/'06_tools'))
    from check_relocations import write_checked_nro
    write_checked_nro(convert(elf.read_bytes()),dest)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('run',type=Path)
    p.add_argument('--probe',action='store_true',help='Enable local equipment/GUI diagnostics')
    p.add_argument('--part',choices=['assets','silk','audio','plugin','all'],default='all')
    args=p.parse_args()
    run=args.run.resolve()
    if run.parent!=ROOT/'02_build/latest/runs' or not (run/'.mhgu-task').is_file():raise ValueError(run)
    if args.part in ('assets','all'):assets(run)
    if args.part in ('silk','assets','all'):
        from silk_assets import build
        build(run)
    if args.part in ('audio','all'):
        sys.path.insert(0,str(SA))
        from feedback_source import build_feedback
        build_feedback(run)
    if args.part in ('plugin','all'):
        from import_common import generate
        generate(run)
        sys.path.insert(0,str(SA))
        from feedback_source import camera_tracks,pad_tracks
        pad_tracks(run)
        camera_tracks(run)
        from wire_data import generate as wire_tables
        wire_tables(run/"sa_wire.h")
        from aerial_data import generate as air_tables
        air_tables(run)
        from rise_switch_axe.grip import generate as grip_tables
        grip_tables(bm,run/'sa_grip.h')
        # Both translation units share one private registry and one lifecycle.
        # Recomp 0.22.2 rejects VTBL.8 emitted for packed ground command
        # fields. Keep scalar VFP arithmetic on the adapter only.
        # Never pack a failed or interrupted probe build under an earlier play marker.
        marker=run/'sa_target.txt'
        if marker.is_symlink():raise ValueError(marker)
        marker.write_text('building',encoding='ascii')
        compile_plugin(run,'RiseSwitchAxe',HERE/'runtime.c','rise_switch_axe',
                       'forge_onImGuiRender; forge_onImGuiFreeRender;',('-mfpu=vfpv3-d16',)+(('-DSA_PROBE',) if args.probe else ()))
        marker.write_text('probe' if args.probe else 'play',encoding='ascii')


