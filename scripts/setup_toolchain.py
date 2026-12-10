"""
一键恢复本地仿真工具链（QEMU）。

背景
----
仓库曾把 QEMU 二进制（137MB）和一堆安装包缓存直接提交进 git，
导致 clone 一个 50KB 源码的项目要下 238MB。
这些文件已从版本库移除并写进 .gitignore。

但这个项目的主力验证路径就是 `scripts/run_qemu.py` —— 本地跑固件、
导出帧缓冲、在主机侧渲染 PNG，替代额度已经用完的 Wokwi 云仿真。
所以删掉之后必须能可靠重建，不能变成"删了就跑不了仿真"。

本脚本做三件事：
  1. 检查 tools/qemu/bin/qemu-system-xtensa.exe 是否已存在，存在就直接返回；
  2. 若 tools/qemu-xtensa.tar.xz 存在，解压到 tools/qemu/；
  3. 否则从 Espressif 的官方地址下载对应版本再解压。

用法:
    python scripts/setup_toolchain.py           # 缺什么补什么
    python scripts/setup_toolchain.py --check   # 只检查，不下载
    python scripts/setup_toolchain.py --force   # 强制重新下载解压
"""

import argparse
import io
import os
import shutil
import subprocess
import sys
import tarfile
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(ROOT, 'tools')
QEMU_DIR = os.path.join(TOOLS, 'qemu')
QEMU_EXE = os.path.join(QEMU_DIR, 'bin', 'qemu-system-xtensa.exe')
ARCHIVE = os.path.join(TOOLS, 'qemu-xtensa.tar.xz')

# Espressif 的 QEMU 发布地址。版本固定，避免上游更新导致行为漂移 ——
# run_qemu.py 里对分区表布局、SPIFFS 持久化文件的假设都是针对这一版验证过的。
QEMU_VERSION = 'esp-develop-9.0.0-20240606'
QEMU_URL = (
    'https://github.com/espressif/qemu/releases/download/'
    'esp-develop-9.0.0-20240606/qemu-xtensa-softmmu-'
    'esp-develop-9.0.0-20240606-x86_64-w64-mingw32.tar.xz'
)


def log(msg):
    print(msg, flush=True)


def have_qemu():
    return os.path.isfile(QEMU_EXE)


def extract(src, dst):
    log('解压 %s -> %s' % (os.path.basename(src), dst))
    os.makedirs(dst, exist_ok=True)
    with tarfile.open(src, 'r:xz') as tf:
        # 压缩包里顶层是 qemu-xtensa-softmmu-<ver>/，去掉这一层
        members = tf.getmembers()
        tops = {m.name.split('/')[0] for m in members}
        strip = len(tops) == 1
        for m in members:
            if strip:
                parts = m.name.split('/', 1)
                if len(parts) == 1:
                    continue
                m.name = parts[1]
            if not m.name:
                continue
            tf.extract(m, dst)
    log('解压完成')


def download(url, dst):
    log('下载 %s' % url)
    log('  -> %s' % dst)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    tmp = dst + '.part'
    with urllib.request.urlopen(url, timeout=60) as resp:
        total = int(resp.headers.get('Content-Length') or 0)
        done = 0
        with open(tmp, 'wb') as f:
            while True:
                chunk = resp.read(1 << 20)
                if not chunk:
                    break
                f.write(chunk)
                done += len(chunk)
                if total:
                    pct = done * 100 // total
                    sys.stdout.write('\r  %5.1f MB / %.1f MB  %3d%%'
                                     % (done / 1e6, total / 1e6, pct))
                    sys.stdout.flush()
    sys.stdout.write('\n')
    os.replace(tmp, dst)
    log('下载完成')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--check', action='store_true', help='只检查')
    ap.add_argument('--force', action='store_true', help='强制重建')
    args = ap.parse_args()

    if have_qemu() and not args.force:
        size = os.path.getsize(QEMU_EXE) / 1e6
        log('QEMU 已就绪: %s (%.1f MB)' % (QEMU_EXE, size))
        return 0

    if args.check:
        log('QEMU 缺失: %s' % QEMU_EXE)
        log('运行 python scripts/setup_toolchain.py 安装')
        return 1

    if args.force and os.path.isdir(QEMU_DIR):
        log('移除旧的 tools/qemu/')
        shutil.rmtree(QEMU_DIR, ignore_errors=True)

    if os.path.isfile(ARCHIVE):
        log('找到本地压缩包: %s' % ARCHIVE)
        src = ARCHIVE
    else:
        src = ARCHIVE
        try:
            download(QEMU_URL, src)
        except Exception as e:
            log('下载失败: %s' % e)
            log('可从 Espressif qemu release 页面手动下载，放到 %s' % ARCHIVE)
            return 2

    try:
        extract(src, QEMU_DIR)
    except Exception as e:
        log('解压失败: %s' % e)
        return 2

    if have_qemu():
        log('完成: %s' % QEMU_EXE)
        return 0

    # 有些打包结构会多一层目录，兜底找一下
    for dirpath, _, filenames in os.walk(QEMU_DIR):
        for fn in filenames:
            if fn == 'qemu-system-xtensa.exe':
                log('注意：可执行文件在 %s，与 run_qemu.py 的预期路径不一致'
                    % os.path.join(dirpath, fn))
                return 1

    log('解压后仍未找到 qemu-system-xtensa.exe')
    return 2


if __name__ == '__main__':
    sys.exit(main())
