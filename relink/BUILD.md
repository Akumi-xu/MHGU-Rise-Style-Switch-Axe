# 崛起风格斩斧 / Rise-Style Switch Axe · v2.7-Relink

`rise-sa` · MHGU 1.4.0 · Relink Native ABI 17 · Windows x64 / Android ARM64

[mod.ini](01_plugins/rise_switch_axe/runtime/mod.ini) · [构建入口 / Build entry](01_plugins/rise_switch_axe/runtime/build_all.py)

## 中文

清单版本为 `2.7.0`。`runtime/build_all.py` 先由 `rise_common/build.py` 制作动作和音频，再经 `runtime/build.py` 编译 `entry.c`、`adapter.c` 和 `runtime.c`。共享脚本仅保留此入口调用的 Relink 构建分支。`runtime/stage.py` 按清单列出当前资源和双端库 `switchaxe.dll`、`librise_sa.so`。如需使用 `runtime/package_universal.py`，SDK 还须包含 `sdk/runtime-mod/rmod_check.py`。

可审阅本版武器逻辑、共享依赖和生成脚本。单独克隆无法重建。请在工作区提供 `01_plugins/rise_switch_axe/原作数据/` 的动作与事件表、`02_build/制作资料/崛起风格斩斧/rise_base_wire.arc` 及 `02_build/制作资料/曙光斩斧原作_20261218/` 的动作、状态图、`feedback/providers.json` 和音画输入。需要 `06_tools/re_efx/assets.py` 指向的原作数据和 SAP4 配套资源。

`sheath_turn.inc` 在原声明位置引入私有 `01_plugins/rise_switch_axe/sa_sheath_paths.inc`。该文件由本地工程提供，需声明 `static const float pivot_path[45]` 和 `sprint_path[55]` 两组位移曲线。音画处理还依赖工作区的 `effect_resource_graph`、另行授权的 `texwrite`、原作 Wwise 音库、wwiser 和音频编解码工具。差分使用 arcBarber 1.3。素材索引须使用当前工作区路径。

### 构建环境

在独立的完整工程副本中使用本页命令。相对路径以本目录为根，沿用 `01_plugins/` 和 `06_tools/` 的布局。工作区助手 `00_env/work.ps1` 创建 `02_build/latest/runs/` 下带 `.mhgu-task` 标记的新目录。工作区助手、游戏和 SDK 均需另备。不要在游戏安装目录中运行构建脚本。

- Windows x64 上使用 Python 3.11+、pyelftools、NumPy、SciPy、Pillow、zstandard、`arm-none-eabi-gcc` 和 UCRT64 Clang。编译器须在 `PATH` 中。Android ARM64 使用 `.tools/android-ndk-r27c/`。
- 将 `RELINK_SDK` 指向具有 `runtime/mod_native.h` 和 `runtime/mod_api.h` 的 Relink Native ABI 17 SDK 根目录。两端共用同一套 ARM 逻辑。
- 素材转换需要自备合法的 MHGU 与《曙光》Switch 资源、REasy 及配套类型库、ASTC 解码器和本地格式工具。`gu_lmt`、`mtgu_tex`、`build_effect_assets` 和 mhw-anim-tools 的 Python 模块由工作区提供。公开代码去掉了开发机的绝对路径。

### 完整工作区命令 / Full workspace commands

```powershell
$sdk = (Resolve-Path -LiteralPath $env:RELINK_SDK).Path
$r = .\00_env\work.ps1 -New risesa
python -B 01_plugins/rise_switch_axe/runtime/build_all.py $r --runtime $sdk
```

## English

The manifest version is `2.7.0`. `runtime/build_all.py` uses `rise_common/build.py` to prepare motion and audio inputs, then `runtime/build.py` compiles `entry.c`, `adapter.c` and `runtime.c`. The shared scripts retain the Relink path used by this entry point. `runtime/stage.py` lists the resources and both libraries, `switchaxe.dll` and `librise_sa.so`. `runtime/package_universal.py` also requires `sdk/runtime-mod/rmod_check.py` in the SDK.

The weapon logic, shared dependencies and generators are available for review. A clean checkout alone cannot reproduce the build. Supply the motion and event tables under `01_plugins/rise_switch_axe/原作数据/`, `02_build/制作资料/崛起风格斩斧/rise_base_wire.arc` and the motion, state graph, `feedback/providers.json` and media inputs under `02_build/制作资料/曙光斩斧原作_20261218/`. The source data referenced by `06_tools/re_efx/assets.py` and matching SAP4 resources are required.

`sheath_turn.inc` includes the local `01_plugins/rise_switch_axe/sa_sheath_paths.inc` at the original declaration site. Supply the two `static const float` travel curves `pivot_path[45]` and `sprint_path[55]`. Media processing also requires the workspace's `effect_resource_graph`, a separately licensed `texwrite`, source Wwise banks, wwiser and audio codecs. Use arcBarber 1.3 for overlay diffs. Asset reports must already use current workspace paths.

### Build environment

Run the commands above in an isolated copy of the full development workspace. Paths are relative to this directory and preserve the original `01_plugins/` and `06_tools/` layout. The external workspace helper `00_env/work.ps1` creates a fresh directory marked with `.mhgu-task` under `02_build/latest/runs/`. Supply the helper, games and SDK separately. Keep builds outside the game installation.

- On Windows x64, use Python 3.11+, pyelftools, NumPy, SciPy, Pillow, zstandard, Arm GNU `arm-none-eabi-gcc` and UCRT64 Clang. Put both compilers on `PATH`. Android ARM64 uses `.tools/android-ndk-r27c/`.
- Set `RELINK_SDK` to a Relink Native ABI 17 SDK root containing `runtime/mod_native.h` and `runtime/mod_api.h`. Both targets use the same ARM logic.
- Asset conversion requires your own authorized MHGU and Sunbreak Switch resources, REasy with matching type definitions, an ASTC decoder and local format tools. Supply `gu_lmt`, `mtgu_tex`, `build_effect_assets` and the mhw-anim-tools Python modules in the workspace. Machine-specific absolute paths have been removed.
