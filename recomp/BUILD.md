# 崛起斩斧 · Rise Switch Axe v2.4-Recomp

## 构建范围

本目录按开发工作区的相对路径整理。模块为 `rise-sa`，清单版本 2.4.0，目标为 MHGU 1.4.0 和 Relink native ABI 17。包括斩斧动作与派生、共享逻辑、音画转换脚本、Runtime 双端编译与打包入口。公开副本的 `rise_common/build.py` 和 `rise_common/package.py` 仅保留 Recomp 所用流程与 ARC 清单。

**无法仅靠本目录重建成品。** 请在独立的完整开发工作区使用下方命令。请勿覆盖正在使用的源码或成品。安装游戏 MOD 请直接使用对应 Release 的通用包。

- Windows x64，Python 3.11+，pyelftools、Pillow、NumPy、zstandard，ARM GNU Toolchain 的 arm-none-eabi-gcc、Windows clang、`.tools/android-ndk-r27c` 以及 `.tools/arcBarber-1.3/arctool.py`。SDK 根目录须含 `runtime/` 和 `sdk/runtime-mod/rmod_check.py`。
- 自行准备有权使用的 GU 与崛起／曙光资源，按项目路径放在 `04_assets/MHGU_romfs/romfs` 与 `04_assets/MHRS_dump/0100559011740000/romfs`。还需下表中的本地输入。原始资源、派生素材、生成头文件、工具二进制和第三方开发环境未附带。
- 共享工具只收录部分源文件。需要补齐工作区工具及其传递依赖，包括动作转换的 animation_port、gu_lmt，音频处理的太刀工具链、wwiser 和编码器，REasy 的 file_handlers、ASTC 解码器与其他格式支持。未提供完整依赖锁定环境。

## Build scope

Paths are relative to the development workspace. The `rise-sa` manifest targets MHGU 1.4.0 and Relink native ABI 17 with module version 2.4.0. The snapshot includes weapon logic, shared code, audiovisual converters, native builds and packaging. The public copies of `rise_common/build.py` and `rise_common/package.py` retain the Recomp workflow and ARC list only.

**This snapshot cannot reproduce the release on its own.** Use the commands below in a separate, fully provisioned development workspace. Keep existing source and release outputs intact. For installation use the universal package from the matching Release.

- Use Windows x64, Python 3.11+, pyelftools, Pillow, NumPy, zstandard, arm-none-eabi-gcc, Windows clang, `.tools/android-ndk-r27c` and `.tools/arcBarber-1.3/arctool.py`. The SDK root must contain `runtime/` and `sdk/runtime-mod/rmod_check.py`.
- Supply authorized GU and Rise/Sunbreak resources at `04_assets/MHGU_romfs/romfs` and `04_assets/MHRS_dump/0100559011740000/romfs`, plus the local inputs below. Game files, derived assets, generated headers, tool binaries and third-party environments are omitted.
- Only selected shared tools are included. Supply the remaining workspace tools and transitive dependencies, including animation_port and gu_lmt, Long Sword audio helpers, wwiser and audio encoders, REasy file_handlers, an ASTC decoder and format support. A complete locked environment is unavailable here.

| 本地输入 / Local input | 用途 / Purpose |
| --- | --- |
| `01_plugins/rise_switch_axe/原作数据/` | 动作、指令和特效区间等表 / motion, command and effect timing tables |
| `02_build/制作资料/曙光斩斧原作_20261218/` | FSM、动作、机构模型及 feedback/providers.json 等 / FSM, motion, mechanical meshes and feedback metadata |
| `02_build/制作资料/崛起风格斩斧/rise_base_wire.arc` | common_visuals.py 裁剪共用翔虫特效的输入 / retained source bank for common wire effects |

## 命令 / Commands

从完整工作区根目录运行。设置 RELINK_SDK 为 SDK 根目录，使用工作区工具创建带标记的全新目录。仅在验证通过且输出位置可用时执行最后一行。

Run from the complete workspace root. Set RELINK_SDK to the SDK root and create a fresh marked directory with the workspace helper. Run the last command only after validation and with a free output path.

```powershell
. .\00_env\enter.ps1 -Quiet
$r = .\00_env\work.ps1 -New switchaxe
$rt = "01_plugins/rise_switch_axe/runtime"
$env:SA_EFX_TRACE = "0"
python -B "$rt/build_all.py" $r --runtime $env:RELINK_SDK
python -B "$rt/stage.py" $r
python -B "$rt/package_universal.py" $r $env:RELINK_SDK
```

目标文件为 / Output is `02_build/成品MOD/崛起风格斩斧/崛起斩斧_v2.4-Recomp.zip` (Windows x64 + Android ARM64).
