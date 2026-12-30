"""Package a tested Runtime workspace without changing its inputs."""
from pathlib import Path
import subprocess,sys
from zipfile import ZipFile,ZIP_DEFLATED
from stage import inputs,root

sys.path.insert(0,str(root/'06_tools'))
from modpack import staged_zips

run,sdk=(Path(p).resolve(strict=True) for p in sys.argv[1:])
plan=inputs(run)
subprocess.run([sys.executable,'-B',sdk/'sdk/runtime-mod/rmod_check.py',run/'runtime_mods/rise-sa'],check=True)
out=root/'02_build/成品MOD/崛起风格斩斧/崛起斩斧_v2.7-Relink.zip'
with staged_zips([out]) as streams:
    with ZipFile(streams[0],'w',ZIP_DEFLATED,compresslevel=9) as archive:
        for name,src in plan.items():
            archive.write(src,name.as_posix())
print(out)
