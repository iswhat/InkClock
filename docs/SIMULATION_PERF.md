# 仿真性能与稳定性基线（QEMU）

> 生成日期：2026-12-25。无实物硬件时的可重复回归基线；**不替代真机实测**。

## 脚本

```bash
python scripts/perf_sim.py                    # esp32-qemu，默认 420s 启动上限 + 60s soak
python scripts/perf_sim.py esp32-virt --seconds 240 --soak 120
python scripts/perf_sim.py --parse-log temp/qemu_esp32-qemu.log
```

`perf_sim.py` 流式读取 QEMU 串口，记录 `[BOOT] setup() entered` →
`coreSystem->init()` → `===== 初始化完成 =====` 的墙钟耗时，并在初始化完成后
继续 soak，检测 `Guru Meditation` / `rst:0x*` / `WDT` / `Backtrace` 等崩溃复位痕迹。

## 已跑结果（2026-12-25，esp32-qemu 环境）

| 项目 | 结果 |
|---|---|
| 编译 | `esp32-qemu` SUCCESS，RAM 23.1% / Flash 95.5%（1689080 B） |
| 启动链路 | `setup()` → `coreSystem->init()` 返回 1 → `FirmwareManager` 初始化 → 核心管理器 → `显示管理器初始化完成` → `===== 初始化完成 =====` |
| 固件内部 Boot time | 21480 ms（第二次启动，SPIFFS 已持久化；QEMU 指令级执行，**不等同真机**） |
| `perf_sim.py` 实跑（`--seconds 420 --soak 20`） | setup 4.7s → `coreSystem->init()` 返回 26.6s（阶段耗时 21.7s）→ `===== 初始化完成 =====` 261.9s（主要消耗在无墨水屏模型导致的 9 次 `Busy Timeout!` 等待）；soak 实际 60.0s（串口无新输出时 readline 阻塞，实际时长不小于请求值），崩溃/复位痕迹 0，结论 **PASS** |
| 串口异常 | 0 次 Guru Meditation / WDT / 复位；9 次 `Busy Timeout!` 来自 QEMU 没有墨水屏 BUSY 引脚模型，属于仿真环境限制 |
| 修复的真实缺陷 | 首次在 QEMU 启动即崩溃：`FirmwareManager` 全局对象构造期调用 `getCurrentPartition()` → `logUpdateStatus()` → `Serial.println()`，此时 Arduino Serial 尚未初始化，`LoadProhibited`。已移除构造函数路径上的日志调用，修复后正常启动 |

## 环境适配

- QEMU `esp32` 机器没有 ADC 外设模型，`analogRead()` 会在 `adc_oneshot_ll_get_event()` 永久忙等并触发 `Interrupt wdt timeout on CPU1`；`esp32-qemu` 环境定义 `-DINKCLOCK_NO_ADC=1`（`platformAnalogRead()` 返回 0），真机环境不受影响。
- QEMU 无墨水屏 SPI/BUSY 模型，GxEPD2 刷新会打印 `Busy Timeout!` 并等待超时，因此 `esp32-qemu` 启动较慢；验证绘制逻辑可改用 `esp32-virt`（虚拟帧缓冲）。

## 仍需真机实测的项目

- 真机冷启动耗时（QEMU 墙钟不能换算为 ESP32 实际耗时）；
- 电池续航（需实测各模式电流与刷新占空比）；
- 长时间运行稳定性（本基线仅覆盖仿真 soak）。
