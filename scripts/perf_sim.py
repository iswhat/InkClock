# -*- coding: utf-8 -*-
"""
QEMU 仿真性能 / 稳定性冒烟测试。

无实物硬件时，用 Espressif QEMU 跑真实固件镜像，采集：
  1. 启动阶段（setup 进入 -> 核心系统初始化 -> 业务初始化完成）的主机墙钟耗时；
  2. 固件内部打印的 "Boot time: N ms"（QEMU 指令级执行，不等于真机耗时）；
  3. 进入主循环后的 soak 期间是否发生崩溃 / 复位（Guru Meditation / rst:0x / WDT）。

限制（脚本会如实标注，不伪造真机数据）：
  - QEMU 的 esp32 机器没有 ADC 外设，必须使用带 -DINKCLOCK_NO_ADC=1 的
    esp32-qemu（或 esp32-virt）环境，否则 analogRead() 会永久忙等触发中断 WDT；
  - QEMU 没有墨水屏 BUSY 引脚模型，GxEPD2 每次刷新会打印 Busy Timeout!
    并等待一个超时周期，因此 esp32-qemu 启动较慢（脚本默认给足 420s）；
  - 真机启动耗时、续航、长期稳定性仍需实物硬件验证，本脚本只提供回归基线。

用法：
  python scripts/perf_sim.py                       # 跑 esp32-qemu，默认 420s 启动上限 + 60s soak
  python scripts/perf_sim.py esp32-virt --seconds 240 --soak 120
  python scripts/perf_sim.py --parse-log temp/qemu_esp32-qemu.log   # 离线解析已有日志
"""

import argparse
import io
import os
import re
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'scripts'))
import run_qemu  # noqa: E402

MARK_SETUP = '[BOOT] setup() entered'
MARK_CORE_CALL = '[BOOT] calling coreSystem->init()'
MARK_CORE_RET = '[BOOT] coreSystem->init() returned'
MARK_INIT_DONE = '===== 初始化完成 ====='
CRASH_RE = re.compile(r'Guru Meditation|rst:0x[0-9a-f]+|ets Jul|Interrupt wdt|WATCHDOG\]|Backtrace:')
BOOT_TIME_RE = re.compile(r'Boot time:\s*(\d+)\s*ms')


def classify(line):
    if MARK_SETUP in line:
        return 'setup'
    if MARK_CORE_CALL in line:
        return 'core_call'
    if MARK_CORE_RET in line:
        return 'core_ret'
    if MARK_INIT_DONE in line:
        return 'init_done'
    if 'Initializing Core System' in line:
        return 'core_call'
    if 'Core System initialized successfully' in line:
        return 'core_ret'
    return None


def summarize(events, wall, soaked, crash_count, boot_ok, internal_boot_ms, env):
    print('\n===== perf_sim 结果 =====')
    print('环境: %s' % env)
    marks = {}
    for kind, t in events:
        marks.setdefault(kind, t)
    if 'setup' in marks:
        print('setup 进入: %.1fs' % marks['setup'])
    if 'core_call' in marks:
        base = marks.get('setup', marks['core_call'])
        print('coreSystem->init() 开始: %.1fs (+%.1fs)' % (marks['core_call'], marks['core_call'] - base))
    if 'core_ret' in marks:
        base = marks.get('core_call', marks.get('setup', 0))
        print('coreSystem->init() 返回: %.1fs (+%.1fs)' % (marks['core_ret'], marks['core_ret'] - base))
    if 'init_done' in marks:
        base = marks.get('setup', marks['init_done'])
        print('初始化完成: %.1fs (+%.1fs)' % (marks['init_done'], marks['init_done'] - base))
    if internal_boot_ms:
        print('固件内部 Boot time: %d ms（QEMU 指令级，不等同真机）' % internal_boot_ms)
    print('soak 时长: %.1fs' % soaked)
    print('崩溃/复位痕迹数: %d' % crash_count)
    ok = boot_ok and crash_count == 0
    print('结论: %s' % ('PASS（启动完成且 soak 期内无崩溃/复位）' if ok else 'FAIL（未完成启动或出现崩溃/复位）'))
    print('注: 无实物硬件时仅能证明仿真链路与固件启动/运行回归；真实启动耗时、续航、稳定性仍需真机实测。')
    return 0 if ok else 1


def parse_log(path):
    s = io.open(path, encoding='utf-8', errors='replace').read()
    events, crash = [], 0
    internal = 0
    boot_ok = False
    started = False
    for l in s.splitlines():
        k = classify(l)
        if k:
            events.append((k, 0.0))
            started = True
            if k == 'init_done':
                boot_ok = True
        m = BOOT_TIME_RE.search(l)
        if m:
            internal = int(m.group(1))
        if started and CRASH_RE.search(l):
            crash += 1
    return summarize(events, 0.0, 0.0, crash, boot_ok, internal, 'parse-log:' + os.path.basename(path))


def run_sim(env, seconds, soak, fresh):
    flash, spiffs, spiffs_off, spiffs_size = run_qemu.build_flash_image(env, fresh)
    img = bytearray(io.open(flash, 'rb').read())
    img[spiffs_off:spiffs_off + spiffs_size] = io.open(spiffs, 'rb').read()
    io.open(flash, 'wb').write(bytes(img))

    cmd = [run_qemu.QEMU, '-nographic', '-machine', 'esp32', '-m', '4M',
           '-drive', 'file=%s,if=mtd,format=raw' % flash]
    log_path = os.path.join(ROOT, 'temp', 'perf_sim_%s.log' % env)
    os.makedirs(os.path.dirname(log_path), exist_ok=True)
    log = io.open(log_path, 'w', encoding='utf-8', errors='replace')

    t0 = time.time()
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    events, crash = [], 0
    boot_ok = False
    internal = 0
    boot_at = None
    soaked = 0.0
    seen_boot_stage = set()
    try:
        while True:
            now = time.time() - t0
            if p.poll() is not None:
                break
            line_b = p.stdout.readline()
            if not line_b:
                time.sleep(0.02)
            else:
                line = line_b.decode('utf-8', 'replace')
                log.write(line)
                log.flush()
                sys.stdout.write(line)
                sys.stdout.flush()
                k = classify(line)
                if k:
                    events.append((k, now))
                    if k == 'init_done' and not boot_ok:
                        boot_ok = True
                        boot_at = now
                m = BOOT_TIME_RE.search(line)
                if m:
                    internal = int(m.group(1))
                if CRASH_RE.search(line):
                    # 排除 QEMU 上电时第一条正常的 rst:0x1 启动头：
                    # 只有 setup() 之后出现的崩溃/复位才计入异常。
                    if seen_boot_stage:
                        crash += 1
                if k == 'core_call':
                    seen_boot_stage.add('started')
                if boot_ok:
                    break
            if boot_ok:
                break
            if now > seconds:
                break
        if boot_ok and p.poll() is None:
            t_soak = time.time()
            while time.time() - t_soak < soak:
                if p.poll() is not None:
                    break
                line_b = p.stdout.readline()
                if not line_b:
                    time.sleep(0.02)
                else:
                    line = line_b.decode('utf-8', 'replace')
                    log.write(line)
                    log.flush()
                    sys.stdout.write(line)
                    sys.stdout.flush()
                    if CRASH_RE.search(line):
                        crash += 1
                if time.time() - t0 > seconds + soak + 30:
                    break
            soaked = time.time() - t_soak
    finally:
        if p.poll() is None:
            p.terminate()
            try:
                p.wait(timeout=5)
            except Exception:
                p.kill()
        log.close()
        img = io.open(flash, 'rb').read()
        io.open(spiffs, 'wb').write(img[spiffs_off:spiffs_off + spiffs_size])

    print('\n日志: %s' % log_path)
    return summarize(events, time.time() - t0, soaked, crash, boot_ok, internal, env)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('env', nargs='?', default='esp32-qemu')
    ap.add_argument('--seconds', type=int, default=420, help='等待启动完成的墙钟上限')
    ap.add_argument('--soak', type=int, default=60, help='初始化完成后的稳定运行秒数')
    ap.add_argument('--fresh', action='store_true', help='丢弃 SPIFFS 持久文件重新格式化')
    ap.add_argument('--parse-log', default='', help='离线解析已有 QEMU 日志')
    a = ap.parse_args()
    if a.parse_log:
        sys.exit(parse_log(a.parse_log))
    sys.exit(run_sim(a.env, a.seconds, a.soak, a.fresh))
