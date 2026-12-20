"""Package full and trimmed Switch Axe resources with the same Forge plugin."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import argparse

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
VERSION='v1.0.19-Recomp'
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
    for out in outputs.values():
        if out.exists():raise FileExistsError(out)
    if (run/'sa_target.txt').read_text(encoding='ascii')!='play':
        raise ValueError('Rebuild without --probe before packaging')
    for kind,out in outputs.items():
        write_variant(run,kind,out)

def write_variant(run,kind,out):
    inputs={'说明.txt':HERE.parent/'rise_switch_axe/说明.txt'}
    for filename in FILES:
        path='romfs/nativeNX/'+filename
        # Private Forge banks and the plugin are common to both editions.
        shared=filename.startswith(('plugins/','arc/forge/'))
        folder=run/('RiseSwitchAxe' if shared or kind=='ARC-Trimmed' else 'original-edits')
        item=folder/path
        if not item.resolve().is_relative_to(folder) or not item.is_file():
            raise ValueError(item)
        inputs[path]=item
    OUTPUT.mkdir(parents=True,exist_ok=True)
    staged=run/out.name
    with ZipFile(staged,'x',compression=ZIP_DEFLATED,compresslevel=9) as archive:
        for name,src in inputs.items():archive.write(src,name)
    staged.rename(out)
    print('Created',out)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('run',type=Path)
    package(p.parse_args().run)
