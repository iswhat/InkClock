# 仿真验证

InkClock 有两条仿真通路，能力互补，都需要用。

| | QEMU（主力） | Wokwi（补充） |
|---|---|---|
| 运行位置 | 本地 | 云端 |
| 额度 | 无限 | Free 计划有月度 CI 分钟数上限 |
| 执行方式 | 真指令级 + FreeRTOS 真调度 | 真指令级 + 外设模型 |
| 串口输出 | ✅ | ✅ |
| SPI 屏 / ILI9341 画面 | ❌ | ✅ |
| I2C / 单总线器件 | ❌ 无模型 | ✅ 部分 |
| GDB 断点调试 | ✅ | ❌ |
| 崩溃栈回溯 | ✅ 需手动 decode | 自动 |
| 适合验证 | 启动流程、状态机、内存、死锁、看门狗 | 显示绘制、外设交互 |

结论：**逻辑与稳定性用 QEMU，画面与器件用 Wokwi。**
QEMU 是主力，因为它不受额度限制；Wokwi 只在需要看屏时用。

---

## QEMU

### 安装

`tools/qemu/` 下是 espressif/qemu 的 Windows 预编译包
（`esp-develop-9.2.2`，xtensa-softmmu）。

重新获取：

    curl -sL -o qemu.tar.xz \
      https://github.com/espressif/qemu/releases/download/esp-develop-9.2.2-20261109/qemu-xtensa-softmmu-esp_develop_9.2.2_20261109-x86_64-w64-mingw32.tar.xz
    tar -xf qemu.tar.xz

**必须装在项目目录下，不要装到系统盘。** `tools/` 已在 .gitignore 中。

### 运行

    python scripts/run_qemu.py                    # 默认 esp32-tft
    python scripts/run_qemu.py esp32-wokwi 30     # 环境 + 秒数
    python scripts/run_qemu.py esp32-tft 30 -g    # 同时开 GDB 端口
    python scripts/run_qemu.py esp32-tft 30 --fresh   # 丢弃 SPIFFS 重新格式化

日志写到 `temp/qemu_<env>.log`。

### SPIFFS 持久化

QEMU 里 SPIFFS 首次挂载要全盘扫描并格式化，约 2 分钟。
脚本把 spiffs 分区单独存成 `qemu_spiffs.bin`：

- 启动前：把持久文件贴回主镜像的 spiffs 区
- 退出后：把 spiffs 区抽回持久文件

所以重新编译不会丢失格式化结果，第二次启动秒级进入业务逻辑。
只有 `--fresh` 才会丢弃。

### 崩溃栈解码

QEMU 输出的是裸地址：

    Backtrace: 0x40144b0f:0x3ffb1f90 0x40130dab:0x3ffb1fc0 ...

用 `temp/decode_bt.py` 解析：

    python temp/decode_bt.py temp/qemu_esp32-tft.log esp32-tft

### 已知的模型缺失

QEMU 的 esp32 机器没有以下外设模型，相关代码会走异常路径：

- **ADC**：`analogRead()` 会卡住直到看门狗超时。
  这也是本仓发现 `updatePowerState` 阻塞缺陷的契机。
- **I2C**：`Wire` 事务全部超时，扫描要比真机慢很多。
- **SPI 屏**：无 ILI9341 模型，看不到画面。
- **单总线**：无 DHT 模型，但固件侧已加闸门，会直接跳过。

因此 QEMU 里的 `Boot time` 远大于真机，**不要用它衡量性能**，
只用来判断「是否走得通、是否死机」。

---

## Wokwi

### 额度

`wokwi-cli` 是云端仿真，本地可执行文件只是瘦客户端。
Free 计划每月有 CI 分钟数上限，用尽后报：

    API Error: You have used up your Free plan monthly CI minute quota.

此时**本地也跑不了**——不是网络问题，是额度问题。
额度按自然月刷新。

因此把 Wokwi 留给「必须看画面」的场景，日常用 QEMU。

### 运行

    python scripts/wokwi_prepare.py esp32-tft   # 拷贝固件到 code/
    python scripts/sim_live.cmd                 # 可视化仿真（CDP + parent shim）
    python scripts/run_sim.cmd                  # 串口模式
    python scripts/run_sim.cmd shot             # 截图模式

`WOKWI_CLI_TOKEN` 从 User 环境变量读取，不写入任何文件。

### 注意

`wokwi.toml` 的 `elf` 路径绑定到具体 env。切环境时要同步改，
否则会跑旧固件——症状是「改了代码但日志没变」。

`wokwi_prepare.py` 会把 `.pio/build/<env>/` 下的 bin 拷到 `code/` 根目录，
`flasher_args.json` 用的是相对路径，所以这一步不能省。

---

## 三级判定标准

| 级别 | 内容 | 手段 |
|---|---|---|
| L1 编译 | 所有 env 编译通过，无警告级缺陷 | `pio run -e <env>` |
| L2 启动 | 启动流程走完，无 panic、无超时、状态正确 | QEMU |
| L3 行为 | 具体功能按预期工作 | QEMU + Wokwi + 菜单/串口指令 |

日常改动至少过 L1 + L2。涉及显示的改动需要 Wokwi 补 L3。

---

## 踩过的坑

- **`-include` 路径含空格**：项目路径 `E:\QwenPaw Documents` 有空格，
  `-I` 会被 PlatformIO 拆散，必须用 `-include "..."`
- **`flasher_args.json` 相对路径**：不改 `wokwi_prepare.py` 就换固件，
  跑的是旧 bin
- **`wokwi.toml` elf 绑定**：切 env 忘了同步，症状是日志不变
- **QEMU 无 ADC 模型**：会以 `Interrupt wdt timeout` 的形式暴露，
  不要误以为是固件 bug——但也正是它暴露了真实的设计缺陷
