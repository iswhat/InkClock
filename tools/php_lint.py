"""
PHP 语法检查。

逐文件调用 php -l，收集失败项。结果写到 temp/（已被 .gitignore 覆盖），
不要再往 docs/ 里塞带时间戳的快照 —— 那些文件会过期，还会把本机路径带进仓库。

用法:
    python tools/php_lint.py
    python tools/php_lint.py --dir webserver_php/src
"""

import argparse
import json
import os
import pathlib
import subprocess
import sys

# 目录推断，不写死绝对路径 —— 这个脚本以前把 E:\QwenPaw Documents\... 刻在源码里，
# 换台机器、换个 clone 位置就直接跑不起来。
ROOT = pathlib.Path(__file__).resolve().parent.parent
WEB = ROOT / 'webserver_php'
OUT = ROOT / 'temp' / '_lint_raw.json'

# php 可执行文件：优先用 tools/php/（setup_toolchain 装的），其次 PATH 里的
CANDIDATES = [
    ROOT / 'tools' / 'php' / 'php.exe',
    ROOT / 'tools' / 'php' / 'php',
]

SKIP_DIRS = {'vendor', 'adminlte', '.git', 'node_modules', 'tools'}


def find_php():
    for c in CANDIDATES:
        if c.is_file():
            return str(c)
    from shutil import which
    w = which('php')
    if w:
        return w
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', default=None, help='只检查某个子目录')
    args = ap.parse_args()

    php = find_php()
    if not php:
        print('找不到 php 可执行文件。')
        print('  期望位置: tools/php/php.exe')
        print('  或把 php 加入 PATH')
        return 2

    scan_root = pathlib.Path(args.dir) if args.dir else WEB
    if not scan_root.is_absolute():
        scan_root = ROOT / scan_root
    if not scan_root.is_dir():
        print('目录不存在: %s' % scan_root)
        return 2

    files = sorted(
        p for p in scan_root.rglob('*.php')
        if p.is_file() and not (set(p.relative_to(scan_root).parts) & SKIP_DIRS)
    )

    print('扫描 %d 个 php 文件（php: %s）\n' % (len(files), php))

    ok, fails = [], []
    for f in files:
        r = subprocess.run(
            [php, '-n', '-d', 'display_errors=1', '-d', 'error_reporting=E_ALL',
             '-l', str(f)],
            capture_output=True, text=True, encoding='utf-8', errors='replace')
        out = (r.stdout or '') + (r.stderr or '')
        rel = str(f.relative_to(ROOT))
        if r.returncode == 0 and 'No syntax errors detected' in out:
            ok.append(rel)
        else:
            fails.append({'file': rel, 'rc': r.returncode, 'output': out.strip()})

    print('通过 %d   失败 %d\n' % (len(ok), len(fails)))
    for x in fails:
        print('=' * 70)
        print('失败:', x['file'], '(exit', x['rc'], ')')
        print(x['output'])

    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(
        json.dumps({'total': len(files), 'pass': ok, 'fail': fails},
                   indent=2, ensure_ascii=False),
        encoding='utf-8')
    print('\n明细已写入 %s' % OUT.relative_to(ROOT))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
