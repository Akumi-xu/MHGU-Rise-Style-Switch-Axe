"""Build the file list for one universal overlay from a Runtime workspace."""
from configparser import ConfigParser
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
root=here.parents[2]
sys.path.insert(0,str(root/'01_plugins/rise_common'))
from package import FILES
from prepare_efx import files as effect_files

def inputs(run):
    run=run.resolve(strict=True)
    if (run.parent!=root/'02_build/latest/runs' or not (run/'.mhgu-task').is_file()
            or (run/'sa_target.txt').read_text('ascii')!='runtime'):
        raise ValueError(run)
    mod=Path('runtime_mods/rise-sa')
    cfg=ConfigParser(interpolation=None)
    ini=run/mod/'mod.ini'
    cfg.read_string(ini.read_text('ascii'))
    m=cfg['mod']
    expected={'id':'rise-sa','version':'2.7.0','game':'1.4.0','kind':'native',
              'native_abi_min':'17','native_abi_max':'17','native':'switchaxe.dll',
              'native_windows_x86_64':'switchaxe.dll','native_android_aarch64':'librise_sa.so'}
    if any(m[k]!=v for k,v in expected.items()) or ini.read_text('ascii')!=(here/'mod.ini').read_text('ascii'):
        raise ValueError('Unexpected Switch Axe build or platform selection')
    plan={mod/name:run/mod/name for name in ('mod.ini',m['native_windows_x86_64'],m['native_android_aarch64'])}
    for name in effect_files():
        plan[mod/'efx'/name]=run/mod/'efx'/name
    base=Path('RiseSwitchAxe/romfs/nativeNX')
    for path in FILES:
        if path.endswith('.arc'):
            plan[Path('mods')/base/path]=run/base/path
    plan[Path('崛起斩斧-说明.txt')]=here/'通用包说明.txt'
    for name,src in plan.items():
        if (name.is_absolute() or '..' in name.parts or src.resolve(strict=True)!=src
                or not src.is_file() or not src.stat().st_size):
            raise ValueError(src)
    return plan

if __name__=='__main__':
    print(*inputs(Path(sys.argv[1])),sep='\n')
