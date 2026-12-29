"""New marked task -> Switch Axe Recomp overlay, without the retired GU bank."""
from pathlib import Path
import argparse
import subprocess
import sys

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
COMMON=ROOT/'01_plugins/rise_common'


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('run',type=Path)
    parser.add_argument('--runtime',type=Path,required=True)
    args=parser.parse_args()
    run=args.run.resolve(strict=True)
    if (run.parent!=ROOT/'02_build/latest/runs' or not (run/'.mhgu-task').is_file() or
            any((run/n).exists() for n in ('RiseSwitchAxe','original-edits','sa_target.txt','runtime_mods'))):
        raise ValueError('A fresh marked work directory is required')
    src=args.runtime.resolve(strict=True)
    if not (src/'runtime').is_dir():raise ValueError(src)
    sys.path[:0]=[str(COMMON),str(ROOT/'01_plugins')]
    from rise_common.build import assets
    # Shared assets() ends before silk_assets.build(). Runtime/build.py
    # writes only the common dependency closure, after compiling the inputs.
    assets(run)
    finish_overlay(run,src)


def finish_overlay(run,src):
    # The retired weapon PEL step used to create this directory as a
    # side effect. A clean build still needs it for the audio archive.
    if (run.parent!=ROOT/'02_build/latest/runs' or not (run/'.mhgu-task').is_file()
            or not (run/'RiseSwitchAxe/romfs/nativeNX/arc').is_dir()):
        raise ValueError(run)
    (run/'RiseSwitchAxe/romfs/nativeNX/arc/forge').mkdir(exist_ok=True)
    for part in ('audio','plugin'):
        subprocess.run([sys.executable,'-B',COMMON/'build.py',run,'--runtime',src,
                        '--part',part],check=True)


if __name__=='__main__':main()
