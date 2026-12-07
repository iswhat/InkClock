"""
生成 Wokwi 所需的 ESP32 完整 flash 镜像。

Wokwi 加载普通 firmware.bin 时会套用自带默认分区表（无 SPIFFS 分区），
固件启动即报 "spiffs partition could not be found"。
因此需要生成包含 bootloader + 分区表 + 应用的完整 4MB 镜像。

关键点：ESP32 从 0x0 读取的 bootloader.bin 本身就是一个合法的
ESP 镜像（以 0xE9 magic 开头），可以直接放在 0x0 位置。
分区表在 0x8000，应用在 0x10000，其余填 0xFF。

用法：
    python scripts/build_wokwi_image.py [env]
"""

import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CODE = os.path.join(ROOT, 'code')

FLASH_SIZE = 4 * 1024 * 1024  # 4MB


def main():
    env = sys.argv[1] if len(sys.argv) > 1 else 'esp32-wroom-32'
    build = os.path.join(CODE, '.pio', 'build', env)

    layout = [
        (0x0, os.path.join(build, 'bootloader.bin'), 0xE9),
        (0x8000, os.path.join(build, 'partitions.bin'), 0xAA),
        (0x10000, os.path.join(build, 'firmware.bin'), 0xE9),
    ]

    missing = [p for _, p, _ in layout if not os.path.exists(p)]
    if missing:
        print('ERROR: missing build artifacts:')
        for m in missing:
            print('  ' + m)
        print(f'\nRun first:  cd code && python -m platformio run -e {env}')
        return 1

    image = bytearray(b'\xff' * FLASH_SIZE)

    print('flash layout:')
    for offset, path, expect_magic in layout:
        with open(path, 'rb') as f:
            data = f.read()

        magic = data[0]
        status = 'OK' if magic == expect_magic else f'UNEXPECTED 0x{magic:02X}'
        if magic != expect_magic:
            print(f'ERROR: {os.path.basename(path)} magic 0x{magic:02X} '
                  f'expected 0x{expect_magic:02X}')
            return 1

        end = offset + len(data)
        if end > FLASH_SIZE:
            print(f'ERROR: {path} exceeds 4MB flash (ends at 0x{end:X})')
            return 1

        image[offset:end] = data
        print(f'  0x{offset:05X}  {os.path.basename(path):16} '
              f'{len(data):>8} bytes  [{status}]')

    out = os.path.join(build, 'full_flash.bin')
    with open(out, 'wb') as f:
        f.write(image)

    print(f'\nOK  {out}')
    print(f'    {os.path.getsize(out)} bytes (4.00 MB)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
