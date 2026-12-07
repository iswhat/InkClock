"""
运行 Wokwi 固件仿真并判定结果。

流程：
  1. 用 scripts/wokwi_prepare.py 准备 flasher_args.json 与构建产物
  2. 调 wokwi-cli 跑仿真，抓串口日志
  3. 按日志内容判定成败

判定规则（依据实际观察到的固件行为）：
  - 必须出现 "[BOOT] setup() entered" —— 证明应用入口被执行
  - 必须出现 "初始化完成" 或 "Core System initialized successfully"
  - 不得出现 "Guru Meditation" / "abort()" / "stack overflow" /
    "invalid header" / "assert failed"
  - "SPIFFS: mount failed, -10025" 属正常（首次格式化），不算失败

用法：
    python scripts/sim_wokwi.py [env] [timeout_ms]
"""

import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CODE = os.path.join(ROOT, 'code')
CLI = os.path.join(ROOT, 'tools', 'wokwi', 'wokwi-cli.exe')
LOG = os.path.join(ROOT, 'temp', 'wokwi_serial.log')

# 硬失败特征
FATAL = [
    ('Guru Meditation', 'panic / 异常复位'),
    ('abort() was called', 'abort 触发'),
    ('stack overflow', '栈溢出'),
    ('invalid header', '镜像加载错误'),
    ('assert failed', '断言失败'),
    ('rst:0x3', '软件复位'),
    ('rst:0x7', '任务看门狗复位'),
    ('rst:0x8', '中断看门狗复位'),
]

# 成功特征（任一命中即可）
SUCCESS = [
    '[BOOT] setup() entered',
    'Core System initialized successfully',
    '初始化完成',
]


def main():
    # 默认用仿真专用环境：它继承 esp32-wroom-32 并额外打开 -DINKCLOCK_BOOT_LOG，
    # 以便断言 [BOOT] 系列标志。正式固件环境不含该埋点。
    env = sys.argv[1] if len(sys.argv) > 1 else 'esp32-wokwi'
    timeout_ms = sys.argv[2] if len(sys.argv) > 2 else '45000'

    token = os.environ.get('WOKWI_CLI_TOKEN', '')
    if not token:
        print('  WOKWI_CLI_TOKEN 未设置，跳过仿真。')
        print('  获取： https://wokwi.com/dashboard/ci')
        print("  设置： set WOKWI_CLI_TOKEN=<token>")
        return 0

    if not os.path.exists(CLI):
        print(f'  ERROR: wokwi-cli not found at {CLI}')
        return 1

    # 1. 准备镜像布局
    prep = subprocess.run(
        [sys.executable, os.path.join(ROOT, 'scripts', 'wokwi_prepare.py'), env],
        capture_output=True, text=True, encoding='utf-8', errors='replace')
    if prep.returncode != 0:
        print('  镜像准备失败：')
        print(prep.stdout)
        print(prep.stderr)
        return 1
    print('  镜像布局就绪 (flasher_args.json)')

    # 2. 跑仿真
    os.makedirs(os.path.dirname(LOG), exist_ok=True)
    if os.path.exists(LOG):
        os.remove(LOG)

    # CLI 以 cwd(CODE) 为基准解析 --serial-log-file，必须传相对路径：
    # 项目路径含空格，绝对路径会被 CLI 的路径处理打断，导致日志为空。
    rel_log = os.path.join('..', 'temp', 'wokwi_serial.log')
    cmd = [CLI, '.', '--timeout', timeout_ms, '--serial-log-file', rel_log]
    print(f'  running: wokwi-cli {" ".join(cmd[1:])}')
    proc = subprocess.run(cmd, cwd=CODE, capture_output=True, text=True,
                          encoding='utf-8', errors='replace')

    # 3. 读日志判定
    if not os.path.exists(LOG):
        print('  ERROR: 未生成串口日志')
        print(proc.stdout[-2000:])
        return 1

    with open(LOG, 'r', encoding='utf-8', errors='replace') as f:
        log = f.read()

    lines = log.splitlines()
    print(f'  串口日志 {len(lines)} 行')

    fatal_hits = []
    for pat, desc in FATAL:
        if pat in log:
            fatal_hits.append(desc)

    if fatal_hits:
        print('  FAILED: ' + '、'.join(fatal_hits))
        for ln in lines:
            if any(p in ln for p in [x[0] for x in FATAL]):
                print('    > ' + ln.strip()[:160])
        return 1

    matched = [s for s in SUCCESS if s in log]
    if not matched:
        print('  FAILED: 未出现启动成功标志')
        print('  日志尾部：')
        for ln in lines[-15:]:
            print('    > ' + ln.strip()[:160])
        return 1

    print(f'  OK: 命中启动标志 {matched}')
    tail = [ln for ln in lines if ln.strip()][-5:]
    for ln in tail:
        print('    > ' + ln.strip()[:160])
    return 0


if __name__ == '__main__':
    sys.exit(main())
