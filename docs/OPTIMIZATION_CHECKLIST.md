# InkClock 优化修改清单

> **这份清单按「依赖顺序」排列，不是按「看起来重要程度」排列。**
>
> 上一版把 `display_manager.cpp` 的 12 套 UI 拆分放在很前面，
> 但实测发现底层 `IDisplayDriver` 的唯一实现是**空壳**
> （`init()` 返回 `false`、`drawPixel()` 空函数体、`getWidth()` 恒返回 0）。
> 在空壳之上重构 12 套 UI，等于给没有地基的房子装修。
>
> 每条都标注：**前置依赖 / 影响文件 / 验证方式**。

---

## 依赖关系图

```
P0-1 SPIFFS 分区 ✅
   │
   ├──> P0-6 硬件组合从 SPIFFS 加载 ──┐
   │                                  │
P0-2 DISPLAY_TYPE 宏冲突 ⚠️            │
   │                                  │
   ├──> P0-3 合并两套墨水屏实现        │
   │        │                         │
   │        └──> P0-5 接入 GxEPD2 (B)  │
   │                                  │
   └──> P0-4 删除 .cpp 里的重复定义    │
            │                         │
            └──> P0-5 接入 TFT_eSPI (A)
                     │
                     ▼
              【显示通路可用】
                     │
                     ├──> P1-2 拆分 12 套 drawUI_Xinch
                     ├──> P2 墨水屏闪烁 / 驱动探测噪声
                     └──> P2 传感器校准
```

**关键路径**：`P0-2 → P0-3 → P0-4 → P0-5`。在这条路径打通前，
所有显示相关的优化都做不了，做了也验证不了。

---

## 第一阶段：显示通路（阻塞一切）

### ✅ P0-1 分区表

**已修复**。`platformio.ini` 两个 env 补上 `board_build.partitions`。

- 影响文件：`code/platformio.ini`
- 验证：串口 `SPIFFS initialized successfully`

---

### ✅ P0-2~P0-4 显示驱动统一（已实测编译通过）

这三条是同一个问题的三个面，**必须一起做**。

**现状事实**（实测）：

| 文件 | 行数 | 引脚 CS/DC/RST/BUSY | 条件编译状态 |
|---|---|---|---|
| `eink_display.cpp` | 856 | 5 / **17** / **16** / **4** ✅ | `#ifdef USE_EINK_DISPLAY` 关闭 |
| `eink_driver.cpp` | 289 | 5 / **4** / **2** / — ❌ | `#ifdef USE_EINK_DISPLAY` 关闭 |

`USE_EINK_DISPLAY` 全项目**从未定义**，两套实现都编译成空壳。
`eink_driver.cpp` 的 `EINK_DC=4` 还与 `eink_display.cpp` 的
`EINK_BUSY=4` 撞车。

**执行步骤**：

1. **`config.h` 统一定义引脚**（唯一来源）
   ```cpp
   // 墨水屏（GDEW042Z15，4.2" 三色 400x300，UC8176）
   #define EINK_CS    5
   #define EINK_DC    17
   #define EINK_RST   16
   #define EINK_BUSY  4

   // TFT（ILI9341，仿真通路 / 备选硬件）
   #define TFT_CS     15
   #define TFT_DC     27
   #define TFT_RST    -1
   ```

2. **删除所有 `.cpp` 里的 `#ifndef EINK_*` 和 `#ifndef DISPLAY_TYPE` 兜底**
   - `eink_display.cpp` 第 12–50 行
   - `eink_driver.cpp` 第 5–25 行
   
   这些兜底会让 `EINK_42_INCH` 被重定义成 `1`，覆盖 `config.h` 的 `101`，
   行为随头文件包含顺序漂移。

3. **两套实现合并为一套**
   
   保留 `eink_display.cpp`（856 行，实现完整、引脚正确、有
   `EINK_42_INCH_HEMA` 分支）。`EinkDriver` 改为：
   - 方案 a：删除，让 `EinkDisplay` 直接实现 `IDisplayDriver`
   - 方案 b：保留为薄适配层，内部持有 `EinkDisplay`
   
   推荐 **方案 a**，少一层间接。

4. **打开条件编译门禁**
   
   在 `config.h` 里按 `DISPLAY_TYPE` 真正定义：
   ```cpp
   #if DISPLAY_TYPE == EINK_42_INCH || DISPLAY_TYPE == EINK_42_INCH_HEMA \
       || DISPLAY_TYPE == EINK_75_INCH
     #define USE_EINK_DISPLAY 1
   #elif DISPLAY_TYPE == DISPLAY_TFT_ILI9341
     #define USE_TFT_DISPLAY 1
   #endif
   ```

5. **修掉 `matchHardware()` 无条件返回 true**
   
   必须真正探测：读 BUSY 引脚电平 / 尝试读芯片 ID，
   探测失败返回 `false`。否则自检永远假阳性。

- 影响文件：`config.h`、`eink_display.cpp`、`eink_driver.cpp/.h`、
  `driver_registry.h`、`main.cpp`
- 验证：L3 —— 墨水屏在仿真中出画面（需先有 B 通路）

---

### ✅ P0-5-A TFT 通路（ILI9341，仿真可见）

**为什么先做 A**：Wokwi 有 `wokwi-ili9341` 部件，能立刻看到画面，
用来验证 `display_manager` 的全部绘制逻辑。墨水屏在 Wokwi 里没有
对应部件，只能靠串口日志盲验。

**依赖已就位**：`bodmer/TFT_eSPI@^2.5.43` 已在 `lib_deps`，
源码里 `#include` 为 0 处，只需接入。

**执行步骤**：

1. 新建 `src/drivers/peripherals/tft_driver.h/.cpp`
   ```cpp
   class TftDriver : public IDisplayDriver {
     bool init() override;
     void clear() override;
     void drawPixel(int16_t x, int16_t y, uint16_t color) override;
     void update() override;
     int16_t getWidth() const override;
     int16_t getHeight() const override;
     uint16_t colorFromRgb(uint8_t r, uint8_t g, uint8_t b) override;
     // ... 其余接口
   private:
     TFT_eSPI tft;
     bool initialized = false;
   };
   ```

2. `main.cpp` 按 `DISPLAY_TYPE` 选择注册：
   ```cpp
   #if defined(USE_TFT_DISPLAY)
     registerDisplayDriver<TftDriver>();
   #elif defined(USE_EINK_DISPLAY)
     registerDisplayDriver<EinkDisplay>();
   #endif
   ```

3. `diagram.json` 接 ILI9341（接线已实测可被 Wokwi 识别，
   见 `code/diagram.json` 的 TFT 版本）

- 验证：**L3** —— 仿真截图里 TFT 屏出现内容

---

### ✅ P0-5-B 墨水屏通路（GDEW042Z15，GxEPD2）

**依赖已就位**：`zinggjm/GxEPD2@^1.6.7` + `adafruit/Adafruit GFX@^1.12.4`
已在 `lib_deps`。

**执行步骤**：

1. 在 `eink_display.cpp` 顶部补上真正的 GxEPD2 包含
   （当前 `#include <GxEPD2_BW.h>` 之类的语句**不存在**）
2. 按 `DISPLAY_TYPE` 实例化对应面板类：
   ```cpp
   GxEPD2_BW<GxEPD2_420_GDEW042Z15, GxEPD2_420_GDEW042Z15::HEIGHT> display(
       GxEPD2_420_GDEW042Z15(EINK_CS, EINK_DC, EINK_RST, EINK_BUSY));
   ```
3. 打开 `USE_EINK_DISPLAY` 门禁（见 P0-2 步骤 4）
4. 三色屏需用 `GxEPD2_3C` 而非 `GxEPD2_BW`

- 验证：L2 + L3 —— 串口打印 `EinkDisplay initialized: 400x300`，
  且 `getWidth() == 400`（当前是 0）

---

### ⏳ P0-6 硬件组合从 SPIFFS 加载

**这是产品设计的核心**：配置工具设定硬件组合 → 输出对应行为，
而不是重刷固件。

**设计**：

```
/config/hardware.json
{
  "version": 1,
  "display": { "type": "eink", "model": "GDEW042Z15",
               "pins": { "cs": 5, "dc": 17, "rst": 16, "busy": 4 } },
  "sensors": [
    { "type": "sht30", "bus": "i2c", "addr": "0x44" },
    { "type": "bh1750", "bus": "i2c", "addr": "0x23" }
  ],
  "actuators": [ { "type": "led", "pin": 5 } ]
}
```

**启动流程**：

```
setup()
  ↓
挂载 SPIFFS（P0-1 已修）
  ↓
读 /config/hardware.json
  ├─ 存在 → 按配置初始化
  └─ 不存在 → 用 config.h 的编译期默认值，并写出一份初始配置
  ↓
跳过所有未在配置中声明的硬件（解决 P2 驱动探测噪声）
```

**为什么不做二进制动态加载**：

| 方案 | 可行性 |
|---|---|
| 驱动代码从 SPIFFS 加载执行 | ❌ ESP32 `.text` 无法直接从 flash 映射执行，需 ELF 重定位，每驱动 +20~40 KB |
| 驱动全量静态链接 + 运行时选型 | ✅ 换硬件只改配置，不重刷；Flash 占用不变 |

**取舍**：一版固件支持多种硬件组合 ✅；固件里完全没有的驱动需重刷 ❌

- 影响文件：新建 `src/coresystem/hardware_config.h/.cpp`，
  改 `main.cpp` 的初始化流程、`driver_registry.h` 的发现逻辑
- 验证：L3 —— 改 `hardware.json` 重启后，串口只初始化配置中的器件

---

### ✅ P0-7 Flash 占用复测（77.4% / 1,014,164 B）

显示驱动接上后必须重新测量。

| env | 当前 | 接上显示驱动后 |
|---|---|---|
| esp32-wroom-32 | 76.4% (1,001,228 B) | 待测 |
| esp32-c3-devkitc-02 | 79.5% | 待测 |
| nodemcuv2 | RAM 71.4% | 待测 |

**超限时的处置顺序**：
1. 删除 P2-1 的假开关宏对应代码（35/50 个宏是纯装饰）
2. 加 `-Os -ffunction-sections -fdata-sections -Wl,--gc-sections`
3. 把不常用的传感器驱动改为 SPIFFS 按需加载（只该驱动，不含显示）

---

## 第二阶段：结构优化（P0 之后）

### P1-1 CI 守卫（防回归）

四条检查，对应本轮踩过的四个坑：

| 脚本 | 防的是什么 |
|---|---|
| `check_partitions.py` | `board_build.partitions` 漏配 → SPIFFS -10025 |
| `check_macro_conflict.py` | 同一宏多处 `#define` 取值不同 → 引脚错乱、分支漂移 |
| `check_display_driver.py` | `lib_deps` 装了库但源码 0 处 `#include` |
| `diff-routes.mjs` | PHP 与 Worker 两套后端路由契约漂移 |

### P1-2 拆分 `display_manager.cpp`（~5027 行）

**必须先完成 P0-5。**

12 套 `drawUI_Xinch` 按尺寸拆分：

```
src/ui/ui_1_02inch.cpp
src/ui/ui_1_54inch.cpp
src/ui/ui_2_13inch.cpp
...
src/ui/ui_7_5inch.cpp
src/ui/ui_base.h        // 共用绘制原语（文本/图标/进度条）
```

提取共用原语是重点：12 套 UI 里大量重复的文本居中、图标绘制、
进度条逻辑应该先抽到 `ui_base`，再按尺寸覆写。

### P1-3 拆分 `web_server.cpp`（~3070 行）

按路由前缀拆：`/api/device`、`/api/system`、`/api/sensor`、静态文件。

### P1-4 拆 `ApiGatewayController.php`（2144 行 / 36 方法）

按资源拆分控制器。**注意：PHP 后台代码整体不改（既定约束），
此项仅在确认可动时执行。**

### P1-5 提取硬编码坐标/尺寸为常量

### P1-6 统一 `config.h` 与 `main.cpp` 的 `ENABLE_*` 宏

---

## 第三阶段：产品功能（P2）

| 项 | 现状 | 修法 |
|---|---|---|
| 假开关宏 | 35/50 个宏是纯装饰性 | 要么实现，要么删除（影响 Flash） |
| 双管理入口 | 设备自跑 55 路由 | 明确单一管理入口 |
| 墨水屏全屏闪烁 | 每次刷新整屏 | GxEPD2 局部刷新 + 脏区标记 |
| 20 处 `delay` | 阻塞主循环 | 改状态机 / `vTaskDelay` |
| 驱动探测噪声 | 未接器件刷 `✗ does not match hardware`，实测一次启动 7 条 | 靠 P0-6 的配置驱动选型解决 |
| OTA 签名验证 | 无 | Ed25519 签名 + 公钥编译进固件 |
| 电池监控 | 无 | ADC + 低电量保护 |
| 传感器校准 | 无 | 每设备标定系数存 SPIFFS |
| 消息优先级/清理 | 无 | 环形缓冲 + 优先级队列 |
| 后台权限/分组/固件回滚 | 部分 | |

---

## 第四阶段：发布（P3）

- CI/CD（含上述四条守卫）
- 版本标签 + Release Notes
- 硬件 BOM + 组装指南
- 用户 / 开发者文档

---

## 本轮已确认的环境事实

| 项 | 状态 |
|---|---|
| `node` / `npm` | **不在 PATH** → `webserver_worker` 的 `tsc` 跑不了 |
| `php` | **不在 PATH** → 无法做 PHP 语法检查 |
| `wokwi.github.io` | `getaddrinfo` 失败（11004），但直连 IP + TLS 正常 → 已用 Chrome 进程级 `--host-resolver-rules` 兜底 |
| `platformio` | 可用（`python -m platformio`，6.2.0） |
| Wokwi 可视化仿真 | 可用（`scripts/sim_live.cmd`，启动断言 5/5） |
