"""
用 Espressif QEMU 在本地跑固件（esp32 机器类型）。

相比 Wokwi：
  + 完全本地，无限额度
  + 真指令级执行 + FreeRTOS 真调度
  + 支持 GDB 断点调试
  - 没有 SPI 屏 / I2C / ADC 器件模型

持久化策略（重要）：
  SPIFFS 分区在 QEMU 里首次挂载要全盘扫描并格式化，耗时约 2 分钟。
  为了不让每次重新编译都重来一遍，spiffs 分区单独存成
  qemu_spiffs.bin 持久文件；主镜像里该区域留 0xFF 不用，
  启动时用第二个 -drive 覆盖挂载。

  这样 qemu_flash.bin 随编译重建，而 qemu_spiffs.bin 一直保留，
  第二次启动即可秒级进入业务逻辑。

用法:
    python scripts/run_qemu.py                          # 默认 esp32-tft
    python scripts/run_qemu.py esp32-wokwi 30           # 环境 + 运行秒数
    python scripts/run_qemu.py esp32-tft 30 -g          # 开 GDB 端口
    python scripts/run_qemu.py esp32-tft 30 --fresh     # 丢弃 spiffs，重新格式化
"""

import io
import os
import socket
import struct
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CODE = os.path.join(ROOT, 'code')
QEMU = os.path.join(ROOT, 'tools', 'qemu', 'bin', 'qemu-system-xtensa.exe')

FLASH_SIZE = 4 * 1024 * 1024


def free_port():
    s = socket.socket()
    s.bind(('127.0.0.1', 0))
    p = s.getsockname()[1]
    s.close()
    return p


def read_partitions(part_bin):
    parts = []
    for i in range(0, len(part_bin), 32):
        e = part_bin[i:i + 32]
        if len(e) < 32 or struct.unpack('<H', e[0:2])[0] != 0x50AA:
            continue
        parts.append({
            'label': e[12:28].rstrip(b'\x00').decode('ascii', 'replace'),
            'offset': struct.unpack('<I', e[4:8])[0],
            'size': struct.unpack('<I', e[8:12])[0],
        })
    return parts


def build_flash_image(env, fresh=False):
    bdir = os.path.join(CODE, '.pio', 'build', env)

    def rd(name):
        p = os.path.join(bdir, name)
        if not os.path.exists(p):
            raise SystemExit('缺少 %s，请先编译 %s' % (p, env))
        return io.open(p, 'rb').read()

    boot = rd('bootloader.bin')
    part = rd('partitions.bin')
    app = rd('firmware.bin')

    # 主镜像每次重建——app 会变，没必要保留旧内容
    img = bytearray(b'\xff' * FLASH_SIZE)
    img[0x1000:0x1000 + len(boot)] = boot
    img[0x8000:0x8000 + len(part)] = part
    img[0x10000:0x10000 + len(app)] = app

    # spiffs 分区在主镜像里留空，实际数据放在独立持久文件
    spiffs_size = 0
    spiffs_off = 0
    for p in read_partitions(part):
        if p['label'] == 'spiffs':
            spiffs_off, spiffs_size = p['offset'], p['size']

    flash = os.path.join(bdir, 'qemu_flash.bin')
    io.open(flash, 'wb').write(bytes(img))

    # 独立的 spiffs 持久文件
    spiffs_file = os.path.join(bdir, 'qemu_spiffs.bin')
    if fresh or not os.path.exists(spiffs_file) or os.path.getsize(spiffs_file) != spiffs_size:
        io.open(spiffs_file, 'wb').write(b'\xff' * spiffs_size)
        state = 'reset'
    else:
        data = io.open(spiffs_file, 'rb').read()
        used = sum(1 for b in data if b != 0xFF)
        state = 'kept (%d B written)' % used

    print('flash: app=%d B @0x10000' % len(app))
    print('spiffs: 0x%06x len=%d -> %s' % (spiffs_off, spiffs_size, state))
    return flash, spiffs_file, spiffs_off, spiffs_size


def run(env='esp32-tft', seconds=25, gdb=False, fresh=False):
    flash, spiffs, spiffs_off, spiffs_size = build_flash_image(env, fresh)

    # QEMU 的 esp32 machine 只有一个 flash 控制器，
    # 无法把同一片 flash 的不同区间拆成两个 drive。
    # 因此采用「启动前拼接 / 退出后回写」的方式：
    #   1. 把 spiffs 持久文件贴回主镜像
    #   2. 跑 QEMU（写回主镜像）
    #   3. 把 spiffs 区域从主镜像抽回持久文件
    # 这样编译重建镜像不会影响 spiffs 内容。
    img = bytearray(io.open(flash, 'rb').read())
    sp = io.open(spiffs, 'rb').read()
    img[spiffs_off:spiffs_off + spiffs_size] = sp
    io.open(flash, 'wb').write(bytes(img))

    cmd = [QEMU, '-nographic', '-machine', 'esp32', '-m', '4M',
           '-drive', 'file=%s,if=mtd,format=raw' % flash]
    if gdb:
        port = free_port()
        cmd += ['-gdb', 'tcp:127.0.0.1:%d' % port]
        print('gdb port:', port)

    t0 = time.time()
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT)
    chunks = []
    # 原始字节流单独保存。
    # 解码成文本时 errors='replace' 会把非法 UTF-8 字节换成 U+FFFD，
    # 虚拟显示导出的帧数据是纯二进制，一旦过这条路径就彻底损坏。
    # 所以文本日志给人看，raw 给渲染器解析。
    raw_path = os.path.join(ROOT, 'temp', 'qemu_%s.raw' % env)
    raw = io.open(raw_path, 'wb')
    try:
        while p.poll() is None:
            if time.time() - t0 > seconds:
                break
            line = p.stdout.readline()
            if not line:
                time.sleep(0.03)
                continue
            raw.write(line)
            raw.flush()
            t = line.decode('utf-8', 'replace')
            chunks.append(t)
            sys.stdout.write(t)
            sys.stdout.flush()
    finally:
        p.terminate()
        try:
            p.wait(timeout=5)
        except Exception:
            p.kill()
        raw.close()

    # 回写 spiffs 区到持久文件
    img = io.open(flash, 'rb').read()
    io.open(spiffs, 'wb').write(img[spiffs_off:spiffs_off + spiffs_size])
    used = sum(1 for b in img[spiffs_off:spiffs_off + spiffs_size] if b != 0xFF)
    print('\nspiffs 回写: %d B 已格式化' % used)

    log = os.path.join(ROOT, 'temp', 'qemu_%s.log' % env)
    io.open(log, 'w', encoding='utf-8').write(''.join(chunks))
    print('---- log: %s (%d lines) ----' % (log, len(chunks)))


if __name__ == '__main__':
    env = sys.argv[1] if len(sys.argv) > 1 else 'esp32-tft'
    secs = int(sys.argv[2]) if len(sys.argv) > 2 else 25
    run(env, secs, gdb='-g' in sys.argv, fresh='--fresh' in sys.argv)
