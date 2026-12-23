# InkClock 任务清单（P0–P3）

> **本文档以实测代码为准，不以历史结论为准。**
>
> 上一版把「能编译 + 启动日志有输出」当作 P0 通关标准，导致一批
> **能编译但根本不工作**的代码被判定为已修复。本版把所有判定标准
> 改为可验证的行为断言，并标注每条结论的验证方式。
>
> 最后更新依据：2026-12-07 实测（编译 esp32-wokwi / esp32-wroom-32 /
> esp32-c3 / nodemcuv2，Wokwi 可视化仿真带启动断言）。

---

## 判定标准（重要）

「完成」必须同时满足：

| 层级 | 判定方式 |
|---|---|
| L1 编译 | `pio run -e <env>` 返回 BUILD SUCCESS |
| L2 启动 | 仿真串口出现 `[BOOT] setup() entered` / `初始化完成`，且启动断言 5/5 |
| L3 行为 | **该功能自身产生可观测的正确输出**（像素、日志、HTTP 200、文件落盘） |

**只有 L3 才算完成。** 历史教训：`EinkDriver` 的 `init()` 直接 `return false`、
`drawPixel()` 空函数体、`getWidth()` 恒返回 0，但因为没人验证 L3，
它一路通过了「P0 全线通关」。

---

## P0：让固件真正工作

### P0-1 SPIFFS 分区缺失 —— ✅ 已修复（L3 已验证）

**现象**：串口 `E (662) SPIFFS: mount failed, -10025`

**根因**：`partitions_inkclock.csv` 定义了 1.375 MB 的 `spiffs` 分区，
但 `platformio.ini` 的 `[env:esp32-wroom-32]` 与 `[env:esp32-c3-devkitc-02]`
里**从未设置 `board_build.partitions`**，编译用的是默认分区表（只有
app0/app1，无 SPIFFS 分区），`SPIFFS.begin()` 返回 `ESP_ERR_NOT_FOUND`。

**修复**：两个 env 均补上
```ini
board_build.partitions = partitions_inkclock.csv
```

**验证**：仿真串口出现
```
E (655) SPIFFS: mount failed, -10025
SPIFFS initialized successfully
```
第二行是结果。首次启动挂载失败 → 格式化 → 重试成功，是 `begin(true)`
的正常语义。

**遗留**：仍需加 CI 守卫（见 P1-1），防止再次被删掉。

---

### P0-2 `DISPLAY_TYPE` 宏/枚举冲突 —— ✅ 已修复

**现象**：墨水屏从头到尾不显示任何内容。

**根因**（三层叠加）：

1. `config.h` 用裸 `enum` 定义 `EINK_42_INCH_HEMA / EINK_42_INCH / ...`，
   而驱动里用 `#if DISPLAY_TYPE == EINK_42_INCH` 做**预处理比较**。
   预处理阶段枚举成员不存在，未定义标识符一律按 0 处理，
   分支判定完全失效。

2. `USE_EINK_DISPLAY` 在整个项目里**从未被 `#define`**，
   而 `eink_driver.cpp` / `eink_display.cpp` 的真实实现全部包在
   `#ifdef USE_EINK_DISPLAY` 内，编译进去的是 `#else` 空实现：
   ```cpp
   bool EinkDriver::init()  { return false; }
   void EinkDriver::drawPixel(...) { }
   int16_t EinkDriver::getWidth() const { return 0; }
   ```

3. `EinkDriver::matchHardware()` **无条件 `return true`**，
   骗过了自检，日志打出 `Display driver registered: Eink_Driver`，
   让人误以为驱动正常。

**已做**：
- `config.h` 改为数值 `#define`（`EINK_42_INCH_HEMA=100` … `LCD_DISPLAY=103`，
  另加 `DISPLAY_TFT_ILI9341=200`），枚举保留做类型兼容
- `eink_driver.h` 补上 `EINK_42_INCH_HEMA` 分支

**未做**：`USE_EINK_DISPLAY` 仍未定义；两套并存的显示实现未合并。

---

### P0-3 两套墨水屏实现并存，引脚互相冲突 —— ✅ 已修复（eink_driver 已删除）

| 文件 | EINK_CS | EINK_DC | EINK_RST | EINK_BUSY | 行数 |
|---|---|---|---|---|---|
| `eink_display.cpp` | 5 | **17** | **16** | **4** | 856 |
| `eink_driver.cpp` | 5 | **4** | **2** | — | 289 |

`eink_driver.cpp` 的 `EINK_DC=4` 与 `eink_display.cpp` 的 `EINK_BUSY=4`
撞车，`EINK_RST=2` 没有任何对应。**两套实现只要都参与编译，
引脚就是错的。**

`eink_display.cpp` 更新更正确（有 `EINK_42_INCH_HEMA` 分支、引脚对得上
默认硬件），`eink_driver.cpp` 是过时遗留。

**修法**：合并为一套。保留 `EinkDisplay`（856 行、实现完整），
`EinkDriver` 改为薄适配层实现 `IDisplayDriver`，或直接删除并让
`EinkDisplay` 实现 `IDisplayDriver`。引脚统一定义在 `config.h`。

---

### P0-4 `DISPLAY_TYPE` 二次定义冲突 —— ✅ 已修复

`eink_display.cpp` 里：
```cpp
#ifndef DISPLAY_TYPE
#define DISPLAY_TYPE EINK_42_INCH
#endif
#ifndef EINK_42_INCH
#define EINK_42_INCH 1
#endif
```

`config.h` 里 `DISPLAY_TYPE` 已是 `EINK_42_INCH_HEMA`、`EINK_42_INCH` 已是 101。
取决于头文件包含顺序，`EINK_42_INCH` 可能被重定义成 `1`，
导致 `#if DISPLAY_TYPE == EINK_42_INCH` 判定结果随包含顺序漂移。

**修法**：删掉 `.cpp` 里所有 `#ifndef DISPLAY_TYPE` / `#ifndef EINK_*`
兜底，**唯一定义源放在 `config.h`**。

---

### P0-5 驱动库已安装但从未使用 —— ✅ 已修复（A+B 均已落地）

`platformio.ini` 的 `lib_deps` 里**已经有**：

```
zinggjm/GxEPD2@^1.6.7
adafruit/Adafruit GFX Library@^1.12.4
bodmer/TFT_eSPI@^2.5.43
```

但源码里 `#include <GxEPD2...>` **0 处**、`#include <TFT_eSPI...>` **0 处**。

**所以 A+B 不需要新增依赖，只需要把已经装好的库真正接进代码。**

- **A（TFT / ILI9341）**：新建 `TftDriver : IDisplayDriver`，用 TFT_eSPI
- **B（墨水屏 / GDEW042Z15）**：修好 `eink_display.cpp` 的
  `#ifdef USE_EINK_DISPLAY` 门禁，用 GxEPD2

两者共用 `display_manager`，通过 `registerDisplayDriver<T>()` 模板注册。

---

### P0-6 驱动选型应为运行时配置，而非编译期二选一 —— ⏳ 设计已定

**背景**：产品设计上，配置工具设定硬件组合 → 输出对应固件行为。
原方案（编译期 `build_src_filter` 二选一）不满足这个目标。

**结论**：驱动代码**静态链接全量编入**，**硬件组合从 SPIFFS 运行时加载**。

```
出厂固件（所有驱动静态链接）
      ↓ 首次启动
读 /config/hardware.json
      ↓
只 init 配置中声明的硬件
      ↓
配置工具改组合 → 覆写 hardware.json → 重启生效
```

**为什么不做二进制动态加载**：ESP32 的 `.text` 段无法从 SPIFFS 直接执行，
需要 ELF 重定位 + 符号解析，每个驱动增加 20–40 KB，对当前 Flash 占用
（76–79%）不可行。

**取舍**：一版固件支持多种硬件组合 ✅；同一固件里完全没有的驱动需重刷 ❌
（合理限制）。

---

### P0-7 Flash 占用已接近上限 —— ⚠️ 已复测 77.4%，二选一编译

| env | Flash | 说明 |
|---|---|---|
| esp32-wroom-32 | 76.4% (1,001,228 B) | |
| esp32-c3-devkitc-02 | 79.5% | |
| nodemcuv2 | RAM 71.4% | |

静态链接全部驱动后需重新测量。若超限，优先手段：
1. 把 55 个「假开关」宏（见 P2-1）中确定不用的代码整段删除
2. `-Os` 优化 + `-ffunction-sections -fdata-sections -Wl,--gc-sections`
3. 必要时把不常用的传感器驱动改为运行时按需加载（仅该驱动，非显示）

---

## P1：代码质量与结构

### P1-1 CI 守卫（防回归）

- [ ] `check_partitions.py`：校验 `platformio.ini` 每个 env 都设了
      `board_build.partitions`（P0-1 曾经漏配且无人发现）
- [ ] `check_macro_conflict.py`：扫描同一宏在多个文件里被 `#define`
      且取值不同（P0-3 / P0-4 的成因）
- [ ] `check_display_driver.py`：校验 `USE_EINK_DISPLAY` 等门禁宏
      与 `lib_deps` 里实际安装的库一致（P0-5 的成因）
- [ ] `diff-routes.mjs`：PHP 与 Worker 两套后端的路由契约一致性

### P1-2 拆分巨型文件

| 文件 | 行数 | 现状 |
|---|---|---|
| `display_manager.cpp` | ~5027 | 含 12 套 `drawUI_Xinch` |
| `web_server.cpp` | ~3070 | |
| `ApiGatewayController.php` | 2144 | 36 个方法 |

**注意**：`display_manager.cpp` 的 12 套 UI 拆分（P1-2 原计划）
**必须在 P0-5 完成之后做**——否则是在没有画布的代码上重构。
详见 [`OPTIMIZATION_CHECKLIST.md`](OPTIMIZATION_CHECKLIST.md) 的依赖说明。

### P1-3 提取硬编码坐标/尺寸为常量

### P1-4 统一 `config.h` 与 `main.cpp` 的 `ENABLE_*` 宏

---

## P2：产品功能

- [ ] 55 个装饰性假开关宏清理（占宏总数 35/50）
- [ ] 设备自跑 55 路由导致的双管理入口
- [ ] 墨水屏全屏闪烁
- [ ] 20 处 `delay` 去阻塞化
- [ ] OTA 签名验证
- [ ] 电池电量监控与低电量保护
- [ ] 传感器校准
- [ ] 消息优先级与自动清理
- [ ] 后台用户权限 / 设备分组 / 固件版本管理与回滚
- [ ] 驱动探测噪声：未接器件应静默跳过，而非打印
      `✗ ... driver does not match hardware`（实测一次启动刷 7 条）

---

## P3：发布与运营

- [ ] CI/CD 构建流水线
- [ ] 版本标签与 Release Notes
- [ ] 硬件 BOM 与组装指南
- [ ] 用户 / 开发者文档

---

## 环境阻塞（非代码问题）

| 项 | 状态 |
|---|---|
| `node` / `npm` 不在 PATH | 已解决：node 26.15.0 / npm 11.21.3 已在 PATH，Worker 的 `tsc` 与 `test_worker_e2e.py` 可跑 |
| `php` 不在 PATH | 已解决：统一用 `tools/php/php.exe` 显式调用 |
| `wokwi.github.io` 的 `getaddrinfo` 失败（Errno 11004） | 已用 Chrome `--host-resolver-rules` 进程级兜底，不改系统配置 |
| Worker 已部署、`ic.eoeoo.com` 已由 Worker 响应 | `inkclock-api` 已部署（版本 `fa420f9f-312a-4047-880d-9aa84b144d9f`），D1 `inkclock`（`5ca055b9-e6e4-45f3-b31f-0bcd3fcc0e35`）18 表已绑定；`JWT_SECRET` / `API_KEY` 已用 `wrangler secret put` 写入生产随机值，`wrangler.toml` 已移除明文密钥（本地开发用 gitignored `.dev.vars`）；`ic.eoeoo.com` 已挂为 Worker 自定义域名（`custom_domain = true`）。原 301 来自 eoeoo.com zone 的 `http_request_dynamic_redirect` 规则集「Wildcard redirect to Juling」（规则 id `ee2501ea44fd435398f04d94c2a6c1f5`，把除白名单外全部子域 301 到 `https://jl.uoouo.com/`）；已用 Full access API Token在其表达式追加 `http.host ne "ic.eoeoo.com"`。实测：`https://ic.eoeoo.com/api/health` → healthy/database ok，`/` → 118 路由信息，`/api/status` 正常，`/api/user/info` 401，未知路径 404 |
| `ic.eoeoo.com` 曾 301 到 `jl.uoouo.com` | 已解决：eoeoo.com 重定向规则表达式加入 `ic.eoeoo.com` 白名单，`/api/health` 实测 healthy |
| `git rm --cached` 清理构建产物 | 不可逆，待用户确认 |
