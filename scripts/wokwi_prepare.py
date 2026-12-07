"""
准备 Wokwi 仿真所需的 flash 镜像布局。

背景与踩坑记录
==============
1. Wokwi CLI 的 `firmware` 字段只接受单文件；若要分段烧录（bootloader /
   分区表 / 应用），必须把文件名精确写成 `flasher_args.json`，其内容形如
   ESP-IDF 的 flasher_args.json（CLI 源码里按 basename 判断）。

2. ESP32 只有应用镜像（firmware.bin）时，Wokwi 会套用自带的默认分区表，
   该表没有 spiffs 分区 —— 而本固件大量依赖 SPIFFS，于是启动即报
   `E (nn) SPIFFS: spiffs partition could not be found`。

3. Wokwi CLI 0.29.1 的一个怪癖：bootloader 放在 0x0 时，仿真器会把镜像
   挪到 0x1000 再从那里启动，导致它去 0x10000 读应用时回绕到自己的
   0x1000 处，表现为无限 `invalid header: 0x76207165`。

   解决办法是**同一份 bootloader.bin 同时放 0x0 和 0x1000**：
     - 真机只读 0x0，布局完全标准，不受影响；
     - Wokwi 从 0x1000 的副本启动，能正常工作；
     - 两份内容相同，所以 0x1000 处的副本覆盖自身并不破坏任何东西。

   这是本项目「一份配置同时兼容真机与仿真」的关键约定。

产物
====
在 code/ 下生成 flasher_args.json，供 wokwi.toml 引用。
同时把 boot_app0.bin 复制进构建目录，并复制构建产物到 code/ 下，
因为 CLI 会以 flasher_args.json 所在目录为基准解析相对路径。

用法：
    python scripts/wokwi_prepare.py [env]
"""

import json
import os
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CODE = os.path.join(ROOT, 'code')
PIO = os.path.expanduser(r'~\.platformio\packages')
ARDUINO = os.path.join(PIO, 'framework-arduinoespressif32',
                       'tools', 'partitions', 'boot_app0.bin')

# 偏移 -> 构建产物名
# 0x0 与 0x1000 都放 bootloader 是刻意为之，见文件头第 3 条说明
LAYOUT = [
    ('0x0', 'bootloader.bin'),
    ('0x1000', 'bootloader.bin'),
    ('0x8000', 'partitions.bin'),
    ('0xe000', 'boot_app0.bin'),
    ('0x10000', 'firmware.bin'),
]


def main():
    env = sys.argv[1] if len(sys.argv) > 1 else 'esp32-wroom-32'
    build = os.path.join(CODE, '.pio', 'build', env)

    if not os.path.isdir(build):
        print(f'ERROR: build dir not found: {build}')
        print(f'Run first:  cd code && python -m platformio run -e {env}')
        return 1

    # boot_app0.bin 不由 PlatformIO 复制进构建目录，需手工补
    src_app0 = os.path.join(build, 'boot_app0.bin')
    if not os.path.exists(src_app0):
        if not os.path.exists(ARDUINO):
            print(f'ERROR: boot_app0.bin not found at {ARDUINO}')
            return 1
        shutil.copyfile(ARDUINO, src_app0)
        print('  copied boot_app0.bin into build dir')

    # CLI 以 flasher_args.json 所在目录为基准，所以把产物复制到 code/
    missing = []
    for _, name in LAYOUT:
        src = os.path.join(build, name)
        if not os.path.exists(src):
            missing.append(name)
            continue
        dst = os.path.join(CODE, name)
        if os.path.abspath(src) != os.path.abspath(dst):
            shutil.copyfile(src, dst)

    if missing:
        print('ERROR: missing artifacts: ' + ', '.join(sorted(set(missing))))
        return 1

    files = {offset: name for offset, name in LAYOUT}
    args = {
        'extra_esptool_args': {
            'after': 'hard_reset',
            'before': 'default_reset',
            'chip': 'esp32',
            'stub': True,
        },
        'flash_files': files,
        'flash_settings': {
            'compress': True,
            'encrypt': False,
            'flash_mode': 'dio',
            'flash_size': '4MB',
            'flash_freq': '40m',
        },
    }

    out = os.path.join(CODE, 'flasher_args.json')
    with open(out, 'w', encoding='utf-8') as f:
        json.dump(args, f, indent=2)
        f.write('\n')

    print('  wrote code/flasher_args.json')
    for offset, name in LAYOUT:
        size = os.path.getsize(os.path.join(CODE, name))
        print(f'    {offset:>8}  {name:<16} {size:>8} bytes')
    return 0


if __name__ == '__main__':
    sys.exit(main())
