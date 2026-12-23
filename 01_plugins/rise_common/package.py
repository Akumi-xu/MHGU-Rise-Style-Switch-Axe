"""Package full and trimmed Switch Axe resources with the same Forge plugin."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import argparse
import sys

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
VERSION='v1.2.0-Recomp'
OUTPUT=ROOT/'02_build/成品MOD/崛起风格斩斧'/VERSION
LANGUAGES=('chS','chT','eng','fre','ger','ita','spa')
FILES=('plugins/rise_switch_axe.nro','arc/forge/rise_base_wire.arc','arc/forge/rise_sa_audio.arc','arc/player/quest/w08.arc',
       *(f'arc/weapon/w08/g{g:02}.arc' for g in (2,3,4,5,6,7,9,10,20)),
       *(f'{lang}/arc/village/common_{lang}.arc' for lang in LANGUAGES))

def package(run):
    run=run.resolve()
    if run.parent!=ROOT/'02_build/latest/runs' or not (run/'.mhgu-task').is_file():
        raise ValueError(run)
    outputs={kind:OUTPUT/f'Rise-Style-Switch-Axe-{VERSION}-{kind}.zip'
             for kind in ('ARC-Trimmed','Full')}
    if (run/'sa_target.txt').read_text(encoding='ascii')!='play':
        raise ValueError('Rebuild without --probe before packaging')
    sys.path.insert(0,str(ROOT/'06_tools'))
    from modpack import staged_zips
    # Check both sets before compressing either. Resolve shared entries once.
    shared={}
    plans=[variant_inputs(run,kind,shared) for kind in outputs]
    with staged_zips(outputs.values()) as streams:
        for inputs,stream in zip(plans,streams):
            with ZipFile(stream,'w',compression=ZIP_DEFLATED,compresslevel=9) as archive:
                for name,src in inputs.items():archive.write(src,name)
    for out in outputs.values():
        print('Created',out)

def variant_inputs(run,kind,shared):
    inputs={'说明.txt':HERE.parent/'rise_switch_axe/说明.txt'}
    for filename in FILES:
        path='romfs/nativeNX/'+filename
        # Private Forge banks and the plugin are common to both editions.
        if path in shared:
            inputs[path]=shared[path]
            continue
        common=filename.startswith(('plugins/','arc/forge/'))
        folder=run/('RiseSwitchAxe' if common or kind=='ARC-Trimmed' else 'original-edits')
        item=folder/path
        if not item.resolve().is_relative_to(folder) or not item.is_file():
            raise ValueError(item)
        inputs[path]=item
        if common:shared[path]=item
    return inputs

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('run',type=Path)
    package(p.parse_args().run)
