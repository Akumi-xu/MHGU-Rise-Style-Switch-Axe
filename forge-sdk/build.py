"""Build the Forge NRO from source. Needs Python 3.10+, ARM GCC, Rust nightly and cargo-forge."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent
MODS = ROOT / "assets" / "mods"
OUT = ROOT / "out"
KEY = "sa"


def load(path):
    return json.loads(path.read_text(encoding="utf8"))


def destination(path):
    if not path.is_relative_to(OUT) or path.resolve() != path:
        raise ValueError(f"Expected a local output under {OUT}: {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    return path


def copy(src, dst):
    if not src.is_file() or src.resolve() != src:
        raise FileNotFoundError(src)
    shutil.copyfile(src, destination(dst))


def assets(name):
    root = MODS / name
    target = OUT / "mods" / name
    if not root.is_dir():
        return
    for file in root.rglob("*"):
        if file.is_file() and (file.suffix.lower() in (".arc", ".tex", ".ttf") or file.name == "OFL.txt"):
            copy(file, target / file.relative_to(root))


def compile_one(key, identity, offline):
    print(f"Building {key} / {identity['crate']} / style {identity['style']}", flush=True)
    folder = ROOT / key
    work = OUT / key
    destination(work / "core.o")
    for step in load(folder / "compile.json"):
        tool, *args = step
        if tool not in ("gcc", "objcopy"):
            raise ValueError(tool)
        binary = "arm-none-eabi-" + tool
        if not shutil.which(binary):
            raise FileNotFoundError(f"Add {binary} to PATH")
        subprocess.run([binary, *args], cwd=ROOT, check=True)
    for rel in (".cargo/config.toml", "link/switch32.ld", "armv7a-none-eabi.json",
                "rust-toolchain.toml", "build.rs", "src/lib.rs"):
        copy(ROOT / "forge" / rel, work / rel)
    copy(folder / "rust/Cargo.toml", work / "Cargo.toml")
    lock = folder / "rust/Cargo.lock"
    if lock.is_file():
        copy(lock, work / "Cargo.lock")
    name = identity["crate"]
    text = f'''const ID:u32={identity["style"]};
const KIND:u8={identity["weapon"]};
const ARTS:u8={identity["arts"]};
const NAME:&core::ffi::CStr=c"{identity["name"]}";
const HELP:&core::ffi::CStr=c"{identity["details"]}";
const LABEL:&str="{name}/{identity["version"]}";
'''
    destination(work / "src/identity.rs").write_text(text, encoding="utf8", newline="\n")
    env = os.environ.copy()
    for var in ("CARGO_TARGET_DIR", "RUSTUP_TOOLCHAIN"):
        env.pop(var, None)
    if offline:
        env["CARGO_NET_OFFLINE"] = "true"
    subprocess.run(["cargo", "forge", "build", "--release"], cwd=work, env=env, check=True)
    plugin = name.replace("-", "_") + ".nro"
    stage = OUT / "mods" / ("6-" + name)
    assets(stage.name)
    copy(work / plugin, stage / "romfs/nativeNX/plugins" / plugin)
    print(f"Built {plugin} -> {stage}", flush=True)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--offline", action="store_true", help="Use only cached Cargo dependencies.")
    args = cli.parse_args()
    styles = load(ROOT / "styles.json")
    if list(styles) != [KEY] or not 10 <= styles[KEY]["style"] <= 65535:
        raise ValueError("Invalid style entry")
    marker = OUT / ".forge-source"
    if OUT.exists():
        if OUT.resolve() != OUT or not marker.is_file() or marker.read_text("ascii") != "forge-sdk-coop":
            raise FileExistsError(f"Use a separate directory for the existing files in {OUT}")
    else:
        OUT.mkdir()
        marker.write_text("forge-sdk-coop", encoding="ascii")
    compile_one(KEY, styles[KEY], args.offline)
    assets("6-gumod-forge-font")
    print("Output", OUT / "mods")


if __name__ == "__main__":
    main()
