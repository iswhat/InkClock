"""
把固件虚拟显示导出的帧渲染成 PNG（含真实文字）。

固件侧协议（见 code/src/drivers/peripherals/virtual_display.h）：

    VDISP_BEGIN <w> <h> <frame_id>\n
    VDISP_TEXT <x> <y> <size> <color> <len>\n<len 字节 UTF-8>   x N
    VDISP_TEXTS_END\n
    <w*h 字节，每字节一个调色板索引 0..3>
    VDISP_END\n

调色板：0=白 1=黑 2=红 3=灰

位图负责图形（线框、进度条、填充），文字由本脚本用系统字体绘制，
所以中文能正常显示。

用法:
    python scripts/render_vdisp.py
    python scripts/render_vdisp.py esp32-virt temp/frames
"""

import io
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MARK_BEGIN = b'VDISP_BEGIN'
MARK_TEXT = b'VDISP_TEXT '
MARK_TEXTS_END = b'VDISP_TEXTS_END'

PALETTE = [
    (255, 255, 255),   # 0 白
    (0, 0, 0),         # 1 黑
    (200, 30, 40),     # 2 红
    (150, 150, 150),   # 3 灰
]

# 中文优先用微软雅黑；找不到就退回任意可用字体
FONT_CANDIDATES = [
    r'C:\Windows\Fonts\msyh.ttc',
    r'C:\Windows\Fonts\msyhbd.ttc',
    r'C:\Windows\Fonts\simhei.ttf',
    r'C:\Windows\Fonts\simsun.ttc',
]


def load_font(px):
    for p in FONT_CANDIDATES:
        if os.path.exists(p):
            try:
                return ImageFont.truetype(p, px)
            except Exception:
                continue
    return ImageFont.load_default()


def color_index_to_rgb(c_idx):
    return PALETTE[c_idx & 0x03]


def rgb565_to_index(c):
    """与固件 mapColor 保持一致，用来决定文字颜色。"""
    r = (c >> 11) & 0x1F
    g = (c >> 5) & 0x3F
    b = c & 0x1F
    if r > 16 and g < 20 and b < 12:
        return 2
    lum = r * 2 + g + b
    if lum < 40:
        return 1
    if lum > 100:
        return 0
    return 3


def parse_frames(data):
    frames = []
    pos = 0
    n = len(data)
    while True:
        i = data.find(MARK_BEGIN, pos)
        if i < 0:
            break
        nl = data.find(b'\n', i)
        if nl < 0:
            break
        header = data[i:nl].decode('ascii', 'replace').split()
        if len(header) < 4:
            pos = nl + 1
            continue
        try:
            w, h, fid = int(header[1]), int(header[2]), int(header[3])
        except ValueError:
            pos = nl + 1
            continue

        p = nl + 1
        texts = []
        # 解析文本记录，直到 VDISP_TEXTS_END
        while True:
            if data.startswith(MARK_TEXTS_END, p):
                p += len(MARK_TEXTS_END)
                if p < n and data[p:p + 1] == b'\n':
                    p += 1
                break
            if not data.startswith(MARK_TEXT, p):
                # 没有文本段就当作直接进入位图
                break
            tnl = data.find(b'\n', p)
            if tnl < 0:
                break
            parts = data[p:tnl].decode('ascii', 'replace').split()
            p = tnl + 1
            if len(parts) < 6:
                break
            try:
                tx, ty, ts, tc, tlen = (int(parts[1]), int(parts[2]),
                                        int(parts[3]), int(parts[4]),
                                        int(parts[5]))
            except ValueError:
                break
            raw_text = data[p:p + tlen]
            p += tlen
            try:
                txt = raw_text.decode('utf-8', 'replace')
            except Exception:
                txt = ''
            texts.append((tx, ty, ts, tc, txt))

        size = w * h
        if p + size > n:
            break
        frames.append((w, h, fid, data[p:p + size], texts))
        pos = p + size
    return frames


def render(w, h, raw, texts):
    img = Image.new('RGB', (w, h))
    px = img.load()
    for y in range(h):
        row = y * w
        for x in range(w):
            px[x, y] = color_index_to_rgb(raw[row + x])

    draw = ImageDraw.Draw(img)
    for (tx, ty, ts, tc, txt) in texts:
        if not txt:
            continue
        # 固件里 1 个 size 单位 = 8 像素高
        fpx = max(6, ts * 8)
        font = load_font(fpx)
        draw.text((tx, ty), txt, font=font,
                  fill=color_index_to_rgb(rgb565_to_index(tc)))
    return img


def main():
    arg = sys.argv[1] if len(sys.argv) > 1 else 'esp32-virt'
    if arg.endswith('.raw'):
        raw_path = arg if os.path.isabs(arg) else os.path.join(ROOT, arg)
    else:
        raw_path = os.path.join(ROOT, 'temp', 'qemu_%s.raw' % arg)

    out_dir = (sys.argv[2] if len(sys.argv) > 2
               else os.path.join(ROOT, 'temp', 'frames'))

    if not os.path.exists(raw_path):
        raise SystemExit('找不到 %s\n先跑: python scripts/run_qemu.py esp32-virt 120'
                         % raw_path)

    data = io.open(raw_path, 'rb').read()
    print('raw: %s (%.1f KB)' % (raw_path, len(data) / 1024.0))

    frames = parse_frames(data)
    if not frames:
        print('未找到 VDISP 帧。排查顺序：')
        print('  1. 是否用 esp32-virt 环境编译（-DINKCLOCK_VDISP_DUMP）')
        print('  2. 启动是否走到绘制首屏')
        print('  3. 是否在绘制前就 panic（看 log 里的 Backtrace）')
        return

    os.makedirs(out_dir, exist_ok=True)
    print('找到 %d 帧' % len(frames))

    for (w, h, fid, raw, texts) in frames:
        img = render(w, h, raw, texts)
        out = os.path.join(out_dir, 'frame_%03d.png' % fid)
        img.save(out)
        dark = sum(1 for p in img.get_flattened_data()
                   if p != PALETTE[0])
        print('  #%-3d %dx%d -> %s  (非白像素 %d, 文本 %d 条)'
              % (fid, w, h, os.path.basename(out), dark, len(texts)))

    print('\n最新一帧: %s' % os.path.join(out_dir, 'frame_%03d.png' % frames[-1][2]))


if __name__ == '__main__':
    main()
