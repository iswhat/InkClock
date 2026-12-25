# InkClock

**一台以「电子墨水屏 + 联网」为核心的桌面信息终端**：在 4.2 寸三色墨水屏（或 TFT 屏）上显示时间、日期、农历/干支、天气、股市、每日一句、消息、通知等小组件；通过 WiFi 连接你自己的服务器（PHP 或 Cloudflare Worker 二选一）完成配网、远程配置、消息推送与 OTA 固件更新。

仓库同时包含产品化的完整链路：**固件 → 硬件配置器 → 两套可选后端 → 仿真与测试脚本 → 工具与文档**。

---

## 仓库结构

| 目录 | 内容 |
| --- | --- |
| `code/` | 设备固件（PlatformIO 工程，C++ / Arduino 框架，支持 ESP32 与 ESP8266） |
| `webserver_php/` | PHP 后端（SQLite + 原生 PHP，自带 Web 管理后台前端） |
| `webserver_worker/` | Cloudflare Worker 后端（TypeScript + D1，独立实现的同契约替代方案） |
| `hardware/` | 硬件配置器（浏览器打开 `hardware/hardware_selector.html`，选配件 → 生成硬件组合配置与价格） |
| `scripts/` | 仿真、构建、回归测试脚本（虚拟显示渲染、Worker 端到端测试等） |
| `tools/` | 随仓库附带的小工具（PHP 运行时、cppcheck 等） |
| `docs/` | 文档（需求、任务清单、静态审计、仿真说明、审阅报告等） |
| `temp/` | 临时脚本与日志（不入库，可随时清空） |

---

## 系统组成

### 1. 固件（`code/`）

- 框架：PlatformIO + Arduino，目标平台 **ESP32**（主）/ **ESP8266**（兼容，部分功能降级）。
- 显示：
  - 墨水屏：`GxEPD2` + 4.2 寸三色面板 `GxEPD2_420c`；
  - TFT：`TFT_eSPI` + `ILI9341`；
  - 两者共用同一个 `IDisplayDriver` 抽象与 `display_manager`（按屏幕尺寸/介质条件编译二选一）。
- 主要模块（`code/src/`）：
  - `coresystem/`：配置管理（WiFi 口令 AES-256 加密落盘）、事件总线、存储、插件调度、内存管理、日志、安全工具（随机密钥/加盐摘要）等；
  - `application/`：网络、API 客户端、Web 配置服务（含静态页面与 REST API）、固件检查、显示管理（widgets / layout / alarm 拆分）；
  - `drivers/`：显示、触摸、温湿度、光照、RTC、电源等驱动；
  - `plugins/`：业务插件（时间日期、天气、股票、消息等）。
- 固件更新：TF 卡 / OTA 均走 **SHA-256 校验 + ECDSA 验签**；可信公钥由编译期宏 `INKCLOCK_FIRMWARE_PUBLIC_KEY` 内置（见 `code/src/coresystem/config.h`），未配置则 **拒绝任何更新（fail-closed）**。
- 模块开关：按硬件组合裁剪功能（`INKCLOCK_ENABLE_MODULE_REGISTRY`、`build_src_filter` 等），没有的模块不进固件。

### 2. PHP 后端（`webserver_php/`）

- 原生 PHP + SQLite，Web 根目录为 `webserver_php/public/`（`public/index.php` 为前端控制器，`public/router.php` 可用于 PHP 内置服务器）。
- 前端管理后台是一组静态页面（`public/*.html`）：登录/注册、设备、设备屏幕、消息、通知、分组、标签、固件、插件、用户、系统设置、系统日志（`logs.html`）等；所有管理页共用 `js/security.js`（HTML 转义 + 把 URL 查询串里的 `api_key` 自动迁移到 `Authorization: Bearer` 头）与 `css/mobile-adaptation.css`（移动端侧栏开关由 `js/menu.js` 绑定）。
- 后端路由/控制器职责拆分：`ApiGatewayController` 主类只保留入口与共享状态，缓存/请求校验/路由转发/JWT/负载与熔断/会话/可观测性/插件配置 8 类职责分别在 `src/Controller/ApiGateway/*Trait.php`。
- 鉴权：JWT（HS256，恒定时间校验、强制 `exp`）+ 设备 API Key；白名单放行公开接口后统一强制校验。
- 本地自动化测试（无需启动服务器/数据库）：

  ```bat
  tools\php\php.exe webserver_php\tests\run_unit_tests.php
  ```

  覆盖路由表→控制器方法存在性、网关拆分与 JWT/权限单测、前端静态引用完整性、安全/移动端回归约束。
- 启动方式（本地开发）：

  ```bat
  tools\php\php.exe -S 127.0.0.1:8080 -t webserver_php\public webserver_php\public\router.php
  ```

- 配置在 `webserver_php/.env`（参考 `.env.example`），首次启动自动建库（SQLite 位于 `webserver_php/db/`）。

### 3. Worker 后端（`webserver_worker/`）

- Cloudflare Workers + D1，TypeScript 实现，路由/鉴权/响应格式与 `docs/API_CONTRACT.md` 对齐，作为**多运行时方案**并行提供，不依赖 PHP。
- 主要文件：`src/index.ts`（入口/中间件链）、`src/router.ts`、`src/middleware.ts`、`src/controllers/*`、`schema.sql`、`wrangler.toml`。
- 常用命令（在 `webserver_worker/` 下）：

  ```bat
  npx tsc --noEmit                            :: 类型检查
  npx tsc                                     :: 生成 dist/
  npx wrangler d1 execute inkclock --local --file=./schema.sql
  npx wrangler dev --local                      :: 本地运行
  npx wrangler deploy                           :: 部署到 Cloudflare
  ```

- 端到端回归：仓库根目录执行 `python scripts\test_worker_e2e.py`（会自行拉起 `wrangler dev --local` 并跑完整鉴权/业务用例）。

### 4. 硬件配置器（`hardware/`）

浏览器直接打开 `hardware/hardware_selector.html`，勾选主板/屏幕/传感器等组件后，可得到对应硬件组合的配置清单与参考价格，用于确定固件应启用哪些模块与引脚配置（配置文件落在设备 SPIFFS 的 `/config/hardware.json`，首启读取）。

### 5. 仿真与验证（`scripts/` + `docs/`）

- 虚拟显示：固件侧虚拟显示驱动把 2bpp 帧缓冲经串口导出，主机侧脚本渲染成 PNG 并叠加系统字体文字，用于无实物验证界面。
- Wokwi / QEMU 仿真环境与操作说明见 `docs/SIMULATION.md`、`docs/WOKWI_VSCODE_SETUP.md`、`docs/SIMULATOR_STRATEGY.md`。
  - 无实物时的启动/稳定性回归：`python scripts/perf_sim.py`（QEMU + `esp32-qemu` 环境）；实测基线见 `docs/SIMULATION_PERF.md`。
- 固件验证是三级判定：**L1 编译通过 / L2 启动断言通过 / L3 行为（帧缓冲/串口）符合预期**。

---

## 快速开始

### 编译固件

```bat
cd code
python -m platformio run -e esp32-wroom-32
python -m platformio run -e nodemcuv2
```

仿真用环境：`esp32-virt`（虚拟显示）、`esp32-tft`（TFT 仿真）、`esp32-wokwi`（Wokwi 兼容镜像）。

### 烧录与配网

1. 用 PlatformIO 烧录对应环境固件；
2. 首次上电进入配网模式（AP 热点 / 串口），在网页里填写 WiFi 与后端地址；
3. 设备启动后访问板载 Web 配置页（`http://<设备IP>/`）可查看状态、配置组件与触发固件检查。

### 部署后端（二选一）

- PHP：把 `webserver_php/public/` 设为站点根目录，写好 `.env`，用 PHP 8 + SQLite 运行；
- Worker：改好 `webserver_worker/wrangler.toml` 与 `.dev.vars`（JWT_SECRET / API_KEY 等），导入 `schema.sql` 后 `npx wrangler deploy`。

两套后端的接口契约一致，设备侧只需在后端地址中填写对应域名即可切换。

---

## 文档索引

| 文档 | 说明 |
| --- | --- |
| `docs/P0-P3_TASKS.md` | 产品化任务清单与依赖关系（P0 基线 → P1 质量 → P2 功能 → P3 发布） |
| `docs/REQUIREMENTS_ALIGNMENT_REPORT.md` | 需求与实现对齐报告（含已处理/未落地条目） |
| `doc/产品需求文档.md` | 产品需求文档 |
| `docs/API_CONTRACT.md` | 两套后端与设备/前端的接口契约（权威） |
| `docs/STATIC_AUDIT_REPORT.md` / `docs/CODE_REVIEW_2026-12.md` | 代码静态审计与审阅记录 |
| `docs/BACKEND_OPTIONS.md` | PHP 与 Worker 两套后端的选择与差异 |
| `docs/reviews/` | Worker / 固件 / PHP 的分模块代码审阅报告 |
| `docs/SIMULATION.md` 等 | 仿真与验证说明 |
| `readme.md` / `README_EN.md` | 中英文项目说明 |

---

## 开发约定

- 源码文件统一 UTF-8；改动后必须通过对应检查：固件三环境编译（`esp32-wroom-32` / `esp32-virt` / `nodemcuv2`）、Worker `npx tsc --noEmit` + `scripts/test_worker_e2e.py`、PHP `php -l` + `tests/run_unit_tests.php`。
- 不把 `credential / token / API key / password / 连接串` 等 secret 写入仓库任何文件；本地密钥放 `.dev.vars`、`.env`（均不入库）。
- 文档描述必须与代码实测一致，旧结论与实际不符时直接改写。
- 每次修复后同步更新本说明文档。

## HTTPS/TLS 证书校验

- **默认开启**：`api.tls_verify` 默认 `true`。ESP32 未配置 `api.tls_ca_cert` 时使用内置常用公共根证书（ISRG X1/X2、GTS R1/R3/R4、DigiCert Global Root G2、GlobalSign Root CA - R3、Amazon Root CA 1、USERTrust RSA、Sectigo Public Server Authentication Root R46）。
- **自定义 CA**：连接私有 CA 或特定服务时，把 `api.tls_ca_cert` 设为 PEM 根证书（可拼接多张）。
- **ESP8266**：支持 PEM 根证书校验（BearSSL `X509List` + `setTrustAnchors`）；DRAM 紧张，默认内置精简根证书（ISRG Root X1 + GTS Root R1，占 Flash ~3.8KB），可配 `api.tls_ca_cert` 覆盖；可用 `-DINKCLOCK_ESP8266_BUILTIN_CA=0` 关闭内置证书（回到仅配置时校验）。
- **时间同步**：证书有效期校验依赖系统时间，固件 NTP 同步成功后会写入系统时钟（`settimeofday`）。
- **显式关闭**（仅调试）：`api.tls_verify=false`，日志会提示当前跳过校验。
- **固件更新验签**：ESP32 用 mbedtls、ESP8266 用 BearSSL 做 ECDSA P-256 验签（DER / 64 字节 raw 签名均支持）；验签失败或无法验签一律拒绝安装（fail-closed）。

## 已知限制

- 插件动态加载在 ESP32 上不可行，Web 端插件新增/删除接口返回 `/plugins?error=unsupported`（在线数据源配置另行提供）；
- 内置根证书是常用公共 CA 的子集（ESP32 10 张；ESP8266 精简 2 张），不在列表中的 CA 需自行配置 `api.tls_ca_cert`；ESP8266 关闭内置证书且未配置 `api.tls_ca_cert` 时按不校验运行（日志提示）；
- 当前硬件方案仅覆盖 4.2 寸三色墨水屏与 TFT 屏，其它屏型按硬件组合配置器扩展。
