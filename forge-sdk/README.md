# 崛起斩斧 / Rise-Style Switch Axe · Forge SDK

[安装包 / Download](https://github.com/Akumi-xu/MHGU-Rise-Style-Switch-Axe/releases/download/v2.4-Recomp/RiseSA_ForgeSDK.zip) · [发布页 / Release](https://github.com/Akumi-xu/MHGU-Rise-Style-Switch-Axe/releases/tag/v2.4-Recomp) · [风格 ID 21000 / Style ID](styles.json) · [Forge](forge/src/lib.rs)

[entry.c](sa/native/sa_include/entry.c) · [adapter.c](01_plugins/rise_switch_axe/adapter.c) · [ground.inc](01_plugins/rise_switch_axe/ground.inc)

## 构建

在此目录运行下面的命令。使用 Python 3.10 以上、Arm GNU Toolchain（arm-none-eabi-gcc、arm-none-eabi-objcopy）、带 rust-src 的 Rust nightly 及 cargo-forge 1.5.0。确保这些命令都在 PATH 中。首次构建需获取 Cargo 依赖，已有缓存时可在命令末尾加 `--offline`。

~~~powershell
python -B -X utf8 build.py
~~~

产物位于 `out/mods/6-gumod-rise-sa/romfs/nativeNX/plugins`。工具会从 [编译参数](sa/compile.json)、`sa/native`、`01_plugins` 和 `forge` 编译插件。请编辑这些源码，`out` 会在下一次构建时更新。共享代码只编入本武器。

要同时生成可安装的目录，先将本页 Forge SDK 附件的 `mods` 放到 `forge-sdk/assets/mods`。脚本只复用其中的资源和字体，NRO 始终从源码编译。另一种方法是将编译结果替换到已解压的同版 Forge SDK 安装包中。重制资源需要另备素材与原始制作工具。游戏内需要一个兼容的 [SDK 运行时](https://github.com/super-wzk/mhgu-mods/tree/0f76432b9c780df37a0de1ccea74eff04a1abcae/plugins/mhgu-sdk-runtime)。

## Build

Run the command above from this directory. Put Python 3.10+, Arm bare-metal GCC and objcopy, Rust nightly with rust-src, and cargo-forge 1.5.0 on PATH. The first build needs Cargo dependencies. Add `--offline` if they are cached.

Edit `sa/native`, `01_plugins`, `forge` and the [compile steps](sa/compile.json). The generated plugin goes to `out/mods/6-gumod-rise-sa/romfs/nativeNX/plugins`. Changes under `out` are temporary. Shared code builds into this weapon only.

To stage a full installation folder, place the Forge SDK attachment's `mods` under `forge-sdk/assets/mods` before building. The script reuses its assets and fonts and compiles the NRO from source. Alternatively, replace the NRO in the extracted Forge SDK package with your build. Recreating the asset overlays requires separate materials and tools. Install one compatible [SDK runtime](https://github.com/super-wzk/mhgu-mods/tree/0f76432b9c780df37a0de1ccea74eff04a1abcae/plugins/mhgu-sdk-runtime) in game.

## 第三方声明 / Third-party notices

[SDK 绑定及链接模板 / SDK bindings and linker template](https://github.com/super-wzk/mhgu-mods/tree/0f76432b9c780df37a0de1ccea74eff04a1abcae) · [SDK MIT](notices/mhgu-sdk-MIT.txt) · [Forge MIT](notices/forge-rs-MIT.txt)

以上许可分别适用于各自的第三方材料。原创部分未另设项目许可证。字体声明随安装包内的可选字体提供。

The notices apply to the respective third-party materials. No project license is specified for the original work. The optional font ships with its own OFL notice.
