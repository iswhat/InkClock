#!/usr/bin/env python3
"""检查 src/ 下的功能开关是否真的有人消费。

背景：config.h 里曾同时存在 50 个 ENABLE_* 开关，其中 35 个全工程零引用。
这类"声明了但没接线"的开关很危险 —— 看到 ENABLE_TEXT_MESSAGE=1 会以为
文字消息功能已启用，实际上没有任何代码读它。

本脚本把"定义"和"消费"分开统计：
  - 定义：任何 .h 里的 `#define ENABLE_XXX`
  - 消费：.c/.cpp/.h/.hpp 中除 #define 行以外出现该名字

只查 config.h 的开关；新增开关后在 CI 或提交前跑一次即可。

用法：
    python scripts/check_flags.py            # 只报告无消费者的
    python scripts/check_flags.py --verbose  # 连消费点一起列出
退出码：发现"值为 1 但无消费者"时返回 1，其余情况返回 0。
"""

import argparse
import glob
import io
import os
import re
import sys

SRC = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                   'code', 'src')
CODE_EXTS = ('.c', '.cpp', '.h', '.hpp')


def iter_sources(root):
    for ext in CODE_EXTS:
        for f in glob.glob(os.path.join(root, '**', '*' + ext), recursive=True):
            if '.pio' in f or '\\tools\\' in f:
                continue
            yield f


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--verbose', action='store_true', help='列出每个开关的消费点')
    args = ap.parse_args()

    if not os.path.isdir(SRC):
        print('找不到源码目录: %s' % SRC)
        return 2

    defined = {}          # name -> [(file, value)]
    consumed = {}         # name -> set(files)

    for f in iter_sources(SRC):
        try:
            text = io.open(f, encoding='utf-8', errors='ignore').read()
        except OSError:
            continue
        rel = os.path.relpath(f, SRC)

        for m in re.finditer(r'^[ \t]*#[ \t]*define[ \t]+(ENABLE_[A-Z0-9_]+)[ \t]*(\S*)',
                             text, re.M):
            defined.setdefault(m.group(1), []).append((rel, m.group(2)))

        for m in re.finditer(r'\b(ENABLE_[A-Z0-9_]+)\b', text):
            line_start = text.rfind('\n', 0, m.start()) + 1
            line_end = text.find('\n', m.start())
            line = text[line_start:line_end if line_end != -1 else len(text)]
            if re.match(r'\s*#\s*define', line):
                continue
            consumed.setdefault(m.group(1), set()).add(rel)

    total = len(defined)
    dead = sorted(n for n in defined if n not in consumed)
    live_on = sorted(n for n in dead if defined[n][0][1] == '1')

    print('开关定义总数: %d' % total)
    print('有消费者:     %d' % (total - len(dead)))
    print('无消费者:     %d' % len(dead))

    if live_on:
        print('\n\u2605 严重：以下开关值为 1 却无人消费，会导致"看起来已启用"的误解：')
        for n in live_on:
            print('    %-40s %s' % (n, defined[n][0][0]))
    else:
        print('\n没有"值为 1 却无人消费"的开关。')

    if dead:
        print('\n以下开关无消费者（预留位，改值不影响固件）:')
        for n in dead:
            loc, val = defined[n][0]
            print('    %-40s = %-3s %s' % (n, val, loc))

    if args.verbose:
        print('\n=== 消费点明细 ===')
        for n in sorted(defined):
            locs = sorted(consumed.get(n, []))
            print('%-40s %s' % (n, ', '.join(locs) if locs else '(无)'))

    return 1 if live_on else 0


if __name__ == '__main__':
    sys.exit(main())
