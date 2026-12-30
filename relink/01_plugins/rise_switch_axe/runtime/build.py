from pathlib import Path
import csv,os,sys,runpy,shutil,subprocess
here=Path(__file__).resolve().parent
root=here.parents[2]
run=Path(sys.argv[1]).resolve()
src=Path(sys.argv[2]).resolve()
assert run.parent==root/'02_build/latest/runs' and (run/'.mhgu-task').is_file()
ndk=root/'.tools/android-ndk-r27c'
cc=shutil.which('arm-none-eabi-gcc') or next((root/'.tools/arm-embedded-gcc').glob('*/bin/arm-none-eabi-gcc.exe'))
elf=run/'logic.elf'
flags='-mcpu=cortex-a15 -marm -mfloat-abi=softfp -mfpu=vfpv3-d16 -O2 -fPIC -ffreestanding -fno-builtin -fno-common -fvisibility=hidden -fdata-sections -ffunction-sections -nostdlib -shared -Wl,-Bsymbolic,--gc-sections,--build-id=none'.split()
common=root/'01_plugins/rise_common'
# Only the recovery pose ID and clock change. Retain the common command,
# launch/ground exclusions, bug consumption and original fallback.
private=run/'sa_include'
private.mkdir(exist_ok=True)
from common_visuals import build_visuals
build_visuals(run,private,common)
if os.environ.get('SA_EFX_TRACE')=='1':flags.append('-DSA_EFX_TRACE')
if os.environ.get('SA_RANGE_TRACE')=='1':flags.append('-DSA_RANGE_TRACE')
# These clips retain the GU controller. They never visit AV_BEGIN / AV_MOTION.
# Pair each action with the actual LMT clip; do not match the idle aliases.
native={2:(1,1282),3:(2,1283),9:(3,1289),32:(161,1520),29:(162,1521)}
with (here.parent/'原作数据/特效区间.csv').open(encoding='utf-8-sig') as src_keys:
    draw_keys=[(*native[mid],mid,int(start),int(key[3:])) for bank,m,key,start,end in list(csv.reader(src_keys))[1:]
               if bank=='plw_slashaxe_100' and (mid:=int(m)) in native
               and key in ('50-0','50-1') and end=='-1']
if len(draw_keys)!=7:raise ValueError('Check the native draw/sheath keys')
with (private/'sa_draw_fx.h').open('w',encoding='ascii') as out:
    for row in sorted(draw_keys):print('{%d,%d,%d,%d,%d},'%row,file=out)
travel=(run/'travel.inc').read_text()
gate='if (frame < motion->first_frame || frame >= motion->end_frame) return false;'
check='if (!motion) return false;'
start=travel.index('static bool try_wirefall(')
end=travel.index(gate,start)
part=travel[start:end+len(gate)]
if part.count(check)!=1:raise ValueError('Check common wirefall gate')
part=part.replace(check, 'extern bool sa_hit_window(Word);\n        if (!motion && !sa_hit_window(actor)) return false;')
part=part.replace(gate,'if (motion && (frame < motion->first_frame || frame >= motion->end_frame)) return false;')
(private/'travel.inc').write_text(travel[:start]+part+travel[end+len(gate):])
subprocess.run([cc,*flags,'-I',private,'-DSA_SCENE','-include',here/'names.h','-I',run,'-I',common,'-I',common.parent/'rise_charge_blade',
    '-I',common.parent/'rise_shared_wire',here/'entry.c',here.parent/'adapter.c','-o',elf],check=True)
from elftools.elf.elffile import ELFFile
with elf.open('rb') as f:
 e=ELFFile(f)
 segments=[s for s in e.iter_segments() if s['p_type']=='PT_LOAD']
 image=bytearray(max(s['p_vaddr']+s['p_memsz'] for s in segments))
 for s in segments:
    a=s['p_vaddr']
    image[a:a+s['p_filesz']]=s.data()
 syms=e.get_section_by_name('.dynsym')
 symbols={s.name:s['st_value'] for s in syms.iter_symbols()}
 rel=[]
 imports=[]
 for sec in e.iter_sections():
    if sec['sh_type']!='SHT_REL':continue
    for r in sec.iter_relocations():
        typ,off=r['r_info_type'],r['r_offset']
        assert off+4<=len(image) and off%4==0
        if typ==23:rel.append(off)
        else:
            assert typ==22
            name=syms.get_symbol(r['r_info_sym']).name
            assert name.isidentifier() and not name.startswith('forge_')
            imports.append((name,off))
 services=(here/'runtime.c').read_text()+(here/'hud.inc').read_text()
 missing={n for n,_ in imports if 'case svc_'+n+':' not in services}
 if missing:raise RuntimeError(f'Unimplemented guest imports: {missing}')
 print('ARM image:' ,len(image),'bytes,',len(rel),'relocations,',len(imports),'local services')
 with (run/'logic.h').open('w') as h:
    for name in ['init','render','sa_editor','update']:
        print('#define ENTRY_'+name,symbols[name],file=h)
    print('static unsigned char image[%d] = '%len(image),file=h)
    raw=image.rstrip(b'\0')
    for i in range(0,len(raw),128): print('"'+''.join('\\x%02x'%x for x in raw[i:i+128])+'"',file=h)
    print(';\nstatic const uint32_t reloc[]={'+','.join(map(str,rel))+'};',file=h)
    print('enum { '+','.join('svc_'+n for n,_ in imports)+', svc_count };',file=h)
    print('static const uint32_t imports[]={'+','.join(str(i) for _,i in imports)+'};',file=h)
common=['-DCB_RUNTIME_ONLY','-shared','-O2','-Wall','-Werror','-I',src/'runtime','-I',run,here/'runtime.c']
if os.environ.get('SA_EFX_TRACE')=='1':common.append('-DSA_EFX_TRACE')
def plugin(compiler,flags,library):
    out=run/'runtime_mods/rise-sa'
    out.mkdir(parents=True,exist_ok=True)
    subprocess.run([compiler,*common,*flags,'-o',out/library],check=True)
    print(out/library)

if not ndk.exists():raise FileNotFoundError(ndk)
from prepare_efx import prepare,files
asset_dir=run/'runtime_mods/rise-sa/efx'
if not asset_dir.exists():
    prepare(run)
elif (asset_dir.resolve()!=asset_dir or any(not (asset_dir/name).is_file() for name in files())
      or not (run/'sa_sphere.h').is_file() or not (run/'sa_vent.h').is_file() or not (run/'sa_return.h').is_file()
      or not (run/'sa_wire_fade.h').is_file()
      or not (run/'sa_rim.h').is_file() or not (run/'sa_pull.h').is_file() or (asset_dir/'providers.bin').read_bytes()[:4]!=b'SAP4'):
    raise ValueError('Incomplete EFX inputs. Use a fresh isolated run.')
plugin(shutil.which('clang') or 'clang',[], 'switchaxe.dll')
clang=ndk/'toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe'
plugin(clang,['--target=aarch64-linux-android29','-fPIC','-fvisibility=hidden',
        '-Wl,-z,defs,-z,relro,-z,now,-z,max-page-size=16384,-soname,librise_sa.so',
        '-ldl','-lm'], 'librise_sa.so')
shutil.copyfile(here/'mod.ini',run/'runtime_mods/rise-sa/mod.ini')

