# 本地构建 / Local build · v1.2.0-Recomp

源码按 MHGU MOD 工作区布局保留。将这些目录放入独立的开发工作区，准备自己的 MHGU 1.4.0 RomFS、曙光转储和本地生成的动作及音频输入。仅克隆仓库无法重建安装包。构建资源只在开发时使用，安装斩斧无需其他武器 MOD。

The sources follow the MHGU mod workspace layout. Overlay the directories in a separate development workspace with your own MHGU 1.4.0 RomFS, Sunbreak dumps and locally generated motion and audio inputs. A checkout alone cannot produce the installers. The donor mods are build inputs only.

## 环境与输入 / Environment and inputs

- Windows PowerShell 7, Python 3.13, NumPy, SciPy, Pillow, Arm GNU Toolchain (arm-none-eabi-gcc / ARM_CC), arcBarber 1.3 (.tools/arcBarber-1.3/arctool.py), REasy, wwiser, vgmstream.
- GU: 04_assets/MHGU_romfs/romfs
- Sunbreak: 02_build/制作资料/曙光斩斧原作_20261218/ (including feedback/)
- 02_build/成品MOD/崛起风格太刀/v1.36.0-Recomp/MHRS-Style-Long-Sword-v1.36.0-Recomp-ARC-Trimmed.zip
- 02_build/成品MOD/盾斧崛起风格/Rise-Style-Charge-Blade_v1.5.6-Recomp-Full.zip

在已配置工具链和资源路径的工作区根目录执行。使用新的暂存目录，已有成品不会被覆盖。

Run at the workspace root after configuring local tool and asset paths. Use a fresh staging directory. Existing release archives will not be overwritten.

```powershell
$run = .\00_env\work.ps1 -New saRelease
python -B 01_plugins/rise_common/build.py $run
if ($LASTEXITCODE) { throw 'Build failed' }
python -B 01_plugins/rise_common/package.py $run
```

输出 / Output: 02_build/成品MOD/崛起风格斩斧/v1.2.0-Recomp/
