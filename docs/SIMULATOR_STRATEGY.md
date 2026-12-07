# InkClock 仿真器策略

## 结论速览

| 项目 | 状态 |
|---|---|
| 仿真器 | Wokwi CLI 0.29.1（`tools/wokwi/wokwi-cli.exe`） |
| 目标平台 | `esp32-wroom-32`（ESP32-D0WDQ6-V3，Xtensa 双核） |
| 镜像配置 | 已打通，探针固件与主固件均可完整启动 |
| 视觉界面 | CLI 无界面（headless）；需要图形界面见下节 |

## 快速上手

```bat
cd code
python -m platformio run -e esp32-wroom-32
cd ..
python scripts\wokwi_prepare.py esp32-wroom-32
set WOKWI_CLI_TOKEN=<你的 token>
cd code
..\tools\wokwi\wokwi-cli.exe . --timeout 60000 --serial-log-file ..\temp\serial.log
```

`scripts\verify.cmd sim` 已封装上述流程。

## 关键约定：bootloader 双放

Wokwi CLI 0.29.1 对 ESP32 有一个非标准行为：

- bootloader 只放 **0x0** → 仿真器会把镜像挪到 0x1000 再启动，随后它去
  0x10000 读应用时回绕到自己的 0x1000 处，表现为无限
  `invalid header: 0x76207165`（该值即镜像 0x1000 处的字符串 `"eq value\n"`）
- bootloader 只放 **0x1000** → bootloader 正常启动，但真机布局不成立

**解决办法：同一份 `bootloader.bin` 同时放 0x0 和 0x1000。**

- 真机只读 0x0，布局完全标准，不受任何影响
- Wokwi 从 0x1000 的副本启动，工作正常
- 两份内容相同，所以 0x1000 处的副本覆盖自身不会破坏任何东西

一份 `flasher_args.json` 同时兼容真机与仿真。

## 镜像格式要求

CLI 的 `firmware` 字段接受两种形态：

1. **单文件**（`.bin` / `.elf`）—— 会被当成 application-only 镜像，
   Wokwi 套用自带默认分区表。**该表没有 spiffs 分区**，而本固件大量依赖
   SPIFFS，必然触发 `SPIFFS: spiffs partition could not be found`。
2. **`flasher_args.json`** —— 分段烧录。**文件名必须精确为
   `flasher_args.json`**（CLI 源码按 basename 判断），结构同 ESP-IDF 的
   `flasher_args.json`。这是本项目采用的方案。

字段说明：

```json
{
  "flash_files": { "0x0": "...", "0x1000": "...", "0x8000": "...",
                   "0xe000": "...", "0x10000": "..." },
  "flash_settings": { "flash_size": "4MB", "flash_mode": "dio" }
}
```

`flash_files` 必填；`flash_settings.flash_size` 建议显式写 `4MB`，
与分区表容量匹配。

`boot_app0.bin` 不由 PlatformIO 复制进构建目录，`wokwi_prepare.py` 会从
`framework-arduinoespressif32/tools/partitions/` 补齐。

## 关于 `SPIFFS: mount failed, -10025`

**这是正常现象，不是故障。** 首次启动时 flash 的 spiffs 分区尚未格式化，
`SPIFFS.begin(true)` 会先报 `-10025`（ESP_ERR_NOT_FOUND）再自动格式化，
随后返回成功。日志会呈现：

```
E (539) SPIFFS: mount failed, -10025
SPIFFS initialized successfully
```

只有在 `-10025` 之后**没有** `initialized successfully` 时才是真问题。

## 视觉界面

Wokwi CLI 是 headless 的，只输出串口文本。要看图形界面（墨水屏画面）：

1. **VS Code + Wokwi 扩展**（推荐）——打开 `code/` 目录，
   `F1` → `Wokwi: Start Simulator`。插件与 CLI 共用 `wokwi.toml` /
   `diagram.json`，配置无需改动。
2. **wokwi.com 网页** —— 需要手工上传固件片段，不适合高频迭代。

## 仿真中发现并修复的真实缺陷

### 1. `moduleRegistry` 在正常启动路径下从未初始化（P0）

原代码只在 `CoreSystem::init()` **失败**的安全模式分支里创建
`moduleRegistry`。正常启动时它保持为空，导致 `loop()` 中所有
`getModule<T>()` 全部返回 `nullptr` —— **设备能跑，但没有任何功能模块生效**。

修复：在 `setup()` 中、任何 `getModule<T>()` 调用之前创建。

### 2. `getModule` 报错刷屏（P0）

`moduleRegistry` 为空时每帧多次打印 `Error: moduleRegistry is null!`，
单次仿真产出 **9628 行**日志，占满串口、掩盖真实问题。

修复：改为只报首次，后续静默。修复后同一场景日志降至 **55 行**。

### 3. 串口初始化时机过晚（P1）

`Serial.begin(115200)` 原本只在 `initSystem()` 里调用，而 `initSystem()`
仅在核心系统初始化**失败**时才执行。正常路径下，`CoreSystem` 构造与
`init()` 期间的所有 `Serial.println` 全部落空，串口完全静默，导致
"固件无输出"的误判。

修复：在 `setup()` 开头立即 `Serial.begin(115200)`。

## 已知未解问题

- **启动耗时显示 11868 ms** —— `Boot time` 以 `millis()` 计算，把串口逐行
  输出的时间也统计在内（115200 波特率下数十行日志即需数秒）。属于测量
  口径问题，非真实启动性能，后续可改为在日志静默期之外单独计时。
- **中文日志在 Windows 终端显示为乱码** —— 固件以 UTF-8 输出，cmd 默认
  GBK。属于终端显示问题，不影响固件行为。需要时可 `chcp 65001`。
- **`Found 0 devices`** —— 仿真环境未接任何 I2C/SPI 外设，属预期结果。
  要验证传感器/屏幕逻辑需在 `diagram.json` 中补外设元件。
