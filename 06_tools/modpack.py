#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""MOD 打包公共件。

约定（2026-10-31 起）：**一个 MOD 包只放插件本体**。
加载器 `exefs/` + `romfs/nativeNX/forge/` 单独打成 forge 前置包
（`02_build/成品MOD/forge前置/forge前置.zip`，由 `patches/pack_forge.py` 生成），
所有插件包共用它，不再每个包重复一遍 1.7 MB 的 subsdk9。
"""

from contextlib import contextmanager, ExitStack
from pathlib import Path
import stat
import tempfile
import hashlib
import os
import zipfile

TITLE_ID = '0100770008DD8000'
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIN = os.path.join(ROOT, '02_build', '成品MOD')
LOADER = os.path.join(ROOT, '03_loader', 'hardware')

FORGE_CAT = 'forge前置'
FORGE_FOLDER = 'MHGU_FORGE_LOADER'
FORGE_ZIP = os.path.join(FIN, FORGE_CAT, 'forge前置.zip')


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def install_block(mod_name):
    """所有 MOD 说明共用的安装段落（前置 + 本体）。"""
    return """本包只含插件本体，不含加载器。
加载器（forge 前置）是单独一个包，先装一次：
    forge前置.zip（和本包一起下载的那个包）
（已经装过别的 forge MOD 或 forge 前置的话，跳过这一步。）

【模拟器 Eden】
    1) 前置：把 "MHGU_FORGE_LOADER" 文件夹放进
           %APPDATA%\\eden\\load\\0100770008DD8000\\
    2) 本插件：把 "{mod}" 文件夹也放进同一个 load 目录
           %APPDATA%\\eden\\load\\0100770008DD8000\\
       Eden 会合并两个 MOD：前置提供 exefs，本包提供 plugins。
    3) 启动 Eden -> 右键游戏 -> 属性 -> MOD，确认两个都已勾选。

【NS 实机（大气层）】
    所有内容合并进同一个 title id 目录：
        SD:\\atmosphere\\contents\\0100770008DD8000\\
    1) 前置：把前置包里的 exefs\\ 和 romfs\\ 复制进去
    2) 本插件：把本包里的 romfs\\ 也复制进去（和前置的 romfs 合并）
    最终应该能看到：
        ...\\exefs\\subsdk9
        ...\\romfs\\nativeNX\\forge\\config.ini
        ...\\romfs\\nativeNX\\plugins\\<插件>.nro
    重启机器后，SD 卡根目录会生成 forge-loader.log。

卸载：删掉对应的 plugins\\<插件>.nro 就行；前置留着给别的插件用。
""".replace('{mod}', mod_name)


def _file_state(path):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return None
    if not stat.S_ISREG(info.st_mode) or getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
        raise ValueError(f'Unexpected output type: {path}')
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns


@contextmanager
def staged_zips(paths, *, replace_existing=False):
    """Finish all archives before exposing new names. Only a single file can replace an old one."""
    paths = [Path(p).absolute() for p in paths]
    if not paths or len(set(paths)) != len(paths) or (replace_existing and len(paths) != 1):
        raise ValueError('Expected distinct ZIP destinations')
    before = {p: _file_state(p) for p in paths}
    for path, state in before.items():
        if state is not None and not replace_existing:
            raise FileExistsError(path)
    temps = {}
    published = {}
    try:
        with ExitStack() as stack:
            streams = []
            for path in paths:
                path.parent.mkdir(parents=True, exist_ok=True)
                stream = stack.enter_context(tempfile.NamedTemporaryFile(
                    dir=path.parent, prefix='.mhgu-', suffix='.part', delete=False))
                tmp = Path(stream.name)
                temps[path] = (tmp, _file_state(tmp)[:2])
                streams.append(stream)
            yield streams

        for path, (tmp, identity) in temps.items():
            state = _file_state(tmp)
            if not state or state[:2] != identity or not state[2]:
                raise RuntimeError(f'Missing, empty or changed staged archive: {tmp}')
            if _file_state(path) != before[path]:
                raise FileExistsError(f'Destination changed during packaging: {path}')
            if replace_existing:
                os.replace(tmp, path)
            else:
                if os.name == 'nt':
                    os.rename(tmp, path)  # Windows rename never replaces an existing file.
                else:
                    os.link(tmp, path)    # Exclusive publication on POSIX.
                published[path] = state
    except BaseException:
        for path, state in published.items():
            if _file_state(path) != state:
                raise RuntimeError(f'Cannot roll back changed output: {path}')
            path.unlink()
        raise
    finally:
        for tmp, identity in temps.values():
            state = _file_state(tmp)
            if state and state[:2] == identity:
                tmp.unlink()


def write_mod_zip(out_zip, folder, entries, readme, readme_name='安装说明.txt'):
    """打一个 MOD 包。

    out_zip : 目标 zip
    folder  : 解压后最外层的 MOD 文件夹名（Eden 的 MOD 名）
    entries : [(源文件路径或 bytes, 包内相对路径)]，相对路径用 / 分隔
    readme  : 说明文本（UTF-8，自动换行成 CRLF）
    """
    with staged_zips([out_zip], replace_existing=True) as streams, \
            zipfile.ZipFile(streams[0], 'w', zipfile.ZIP_DEFLATED) as z:
        for src, rel in entries:
            arc = folder + '/' + rel.replace('\\', '/')
            if isinstance(src, (bytes, bytearray)):
                z.writestr(arc, bytes(src))
            else:
                z.write(src, arc)
        if readme:
            z.writestr(folder + '/' + readme_name,
                       readme.replace('\n', '\r\n').encode('utf-8'))
    return out_zip


def report(out_zip, extra=None, *, with_hash=False):
    print('zip    :', os.path.relpath(out_zip, ROOT))
    print('size   : %.1f KB' % (os.path.getsize(out_zip) / 1024.0))
    if with_hash:
        print('sha256 : %s' % sha256(out_zip)[:16].upper())
    if extra:
        print(extra)
