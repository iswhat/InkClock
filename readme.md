# InkClock 墨水屏时钟万年历

[English](README_EN.md) · [文档](docs/) · [API 契约](docs/API_CONTRACT.md)

一个可以长期摆在桌上的墨水屏时钟：固件开源、后台自托管、硬件可自由组合。
主控 ESP32 / ESP8266，显示支持 4.2" 三色墨水屏、ILI9341 TFT，以及用于免硬件验证的
内存虚拟显示；服务端提供 PHP 与 Cloudflare Workers 两套同契约实现。

> **当前状态**：三平台固件编译通过（esp32-wroom-32 95.1% / esp32-virt 94.3% /
> nodemcuv2 89.6%），PHP 后台 120 条路由，Worker 后台本地验证通过。
> 已知限制见[已知限制](#已知限制)。

---

## 项目做什么

- **显示**：时间 / 日期 / 农历（干支、生肖、宜忌）/ 天气 / 传感器 / 日历 / 待办，
  按屏幕尺寸布局；墨水屏整屏刷新，TFT 与虚拟显示用于仿真验证。
- **感知**：温湿度、气压、空气质量、光照、人体感应等传感器自动探测，未接硬件则跳过。
- **配置**：设备热点配网（`192.168.4.1` 本地面板）+ 后台 Web 管理端（设备分组、固件推送、消息、插件）。
- **固件更新**：ESP-IDF OTA + ECDSA 验签（ESP8266 fail-closed）+ 看门狗 + SPIFFS 配置备份。
- **无实物也能开发**：虚拟显示驱动把帧缓冲经串口导出，主机侧渲染 PNG，可核对真实布局。

## 由哪几部分组成

| 部分 | 目录 | 技术栈 | 规模（实测） |
|---|---|---|---|
| 固件 | `code/` | C++ / PlatformIO / Arduino | 200 文件 · 5.3 万行 |
| 服务端 A | `webserver_php/` | PHP 8.3 + SQLite | 71 PHP 文件 · 1.8 万行 · 120 路由 · 17 控制器 |
| 服务端 B | `webserver_worker/` | TypeScript + Cloudflare Workers + D1 | 17 TS 文件 · 3,287 行 · 18 张表 |
| Web 前端 | `webserver_php/public/` | 原生 HTML/JS/CSS | 34 页 + 2 个 JS（含 13 个静态屏幕预览页） |
| 硬件配置器 | `hardware/hardware_selector.html` + `tools/generate_firmware.py` | HTML / Python | 浏览器选型页 + 命令行向导 |
| 仿真与验证 | `scripts/` | Python / cmd | 编译、QEMU 仿真、出图、后端冒烟、Worker E2E |
| 文档 | `doc/`（用户/硬件，中英）、`docs/`（工程） | Markdown | 18 + 11 篇 |

```
        ┌──────────────┐         ┌───────────────────┐
        │   固件        │◄───────►│   服务端           │
        │  ESP32/8266  │  HTTP   │  PHP 或 Worker     │
        │  墨水屏/TFT   │  +JSON  │  同一份 API 契约    │
        └──────┬───────┘         └─────────┬─────────┘
               │                           │
          I2C / SPI                   REST / JSON
               │                           │
        ┌──────┴───────┐         ┌─────────┴─────────┐
        │  传感器/按键   │         │   Web 管理后台      │
        └──────────────┘         └───────────────────┘
```

**为什么服务端有两套**：同一份 120 条路由契约，PHP 版可跑在任何支持 PHP 8.3 的主机，
Worker 版跑在 Cloudflare 免费额度内。前端与固件只需切换 API 基地址。
详见 [docs/BACKEND_OPTIONS.md](docs/BACKEND_OPTIONS.md)。

---

## 怎么使用

### 1. 选硬件 → 生成对应固件

- 浏览器打开 `hardware/hardware_selector.html`（DIY 选配件页），按需勾选主控、显示、
  传感器，得到硬件组合；
- 或命令行运行 `python tools/generate_firmware.py`，按向导选择元件与要启用的功能，
  生成最简配置与固件。

设备没有的模块，固件不编入对应驱动与功能。

### 2. 编译与烧录固件

```bash
cd code
python -m platformio run -e esp32-wroom-32              # 编译
python -m platformio run -e esp32-wroom-32 -t upload    # 烧录
```

| 环境 | 芯片 | 用途 |
|---|---|---|
| `esp32-wroom-32` | ESP32-WROOM-32 | 主力目标 |
| `esp32-c3-devkitc-02` | ESP32-C3 | 紧凑方案 |
| `nodemcuv2` | ESP8266 | 低成本 |
| `esp32-wokwi` | ESP32 | Wokwi 仿真（含 `-DINKCLOCK_BOOT_LOG`） |
| `esp32-tft` | ESP32 | TFT_eSPI + ILI9341 |
| `esp32-virt` | ESP32 | 虚拟显示（QEMU 免硬件出图） |

- 编译前在 `code/src/coresystem/config.h` 里把 `WEB_SERVER_URL` 设成你的服务端地址。
- 显示驱动由 `DISPLAY_TYPE` 二选一：`EINK_42_INCH_HEMA`（GxEPD2 / GDEW042Z15）或
  `DISPLAY_TFT_ILI9341`（TFT_eSPI）；`esp32-virt` 走内存虚拟显示。
- 烧录时使用项目自带分区表 `code/partitions_inkclock.csv`（1.375 MB SPIFFS），
  否则 `SPIFFS.begin()` 会返回 `ESP_ERR_NOT_FOUND`。

### 3. 免硬件看界面（虚拟显示）

```bash
cd code && python -m platformio run -e esp32-virt && cd ..
python scripts/run_qemu.py esp32-virt 200   # QEMU 运行，帧缓冲经串口导出
python scripts/render_vdisp.py              # 渲染成 temp/frames/frame_*.png
```

文字由主机侧系统字体叠加渲染，中文可读、坐标准确，可直接核对布局。
Wokwi 可视化仿真见 `scripts/sim_live.cmd` 与 [docs/SIMULATION.md](docs/SIMULATION.md)（需个人 token）。

### 4. 部署服务端

**A. PHP + SQLite**（任何支持 PHP 8.3 的主机）

```bash
cd webserver_php
php -S 0.0.0.0:8000 -t public
```

鉴权由 `ApiAuthMiddleware` 统一挂在 `public/index.php`，白名单放行公开接口；
运维脚本位于 `webserver_php/tools/maintenance/`，强制仅命令行运行，Web 访问 403。

**B. Cloudflare Workers + D1**（零运维）

```bash
cd webserver_worker
npm install
npm run typecheck
npm run dev          # 本地
npm run deploy       # 部署（wrangler.toml 已填 InkClock 的 inkclock 库 ID，部署到自己的 Cloudflare 账号时请换成自己的 D1 database_id）
```

### 5. 设备首次上电

1. 设备开启热点 `InkClock-XXXX`；
2. 手机连热点，浏览器访问 `192.168.4.1`（设备本地面板，在未连服务端时也可用）；
3. 配置 WiFi；设备连上服务端后，在管理后台注册设备，即可远程改配置、推固件。

---

## 验证

```cmd
scripts\verify.cmd              :: 六阶段全跑
scripts\verify.cmd compile      :: 只跑编译
scripts\verify.cmd backend      :: 只跑服务端
```

六个阶段：逻辑自测 → 交叉编译 → PHP 语法 → 服务端冒烟 → 前端内联 JS 语法 → 仿真启动断言。

Worker 另有两层验证（需 Node）：

```cmd
cd webserver_worker && npm run typecheck
python scripts\test_worker_e2e.py
```

本地工具（QEMU 等）不入库，首次检出后补齐：

```cmd
python scripts\setup_toolchain.py          :: 下载 QEMU（约 72 MB）
python scripts\setup_toolchain.py --check  :: 只检查
```

---

## 文档

**用户与硬件**（`doc/`，中英双语）：[项目说明](doc/项目说明文档.md) · [产品需求](doc/产品需求文档.md) ·
[DIY 制作](doc/DIY制作指南.md) · [硬件选型](doc/硬件物料选型指南.md) · [电路设计](doc/电路设计指南.md) ·
[开发硬件](doc/开发硬件说明.md) · [驱动说明](doc/驱动程序说明.md) · [二次开发](doc/系统二次开发说明.md) ·
[仿真环境](doc/模拟器和测试环境设置指南.md)

**工程**（`docs/`）：[API 契约](docs/API_CONTRACT.md) · [后端选型](docs/BACKEND_OPTIONS.md) ·
[任务清单](docs/P0-P3_TASKS.md) · [优化检查](docs/OPTIMIZATION_CHECKLIST.md) ·
[需求对齐](docs/REQUIREMENTS_ALIGNMENT_REPORT.md) · [静态审计](docs/STATIC_AUDIT_REPORT.md) ·
[仿真方案](docs/SIMULATOR_STRATEGY.md)

---

## 已知限制

如实列出（2026-12-23 实测）：

| 限制 | 说明 |
|---|---|
| 模块层（ModuleWrapper）未启用 | `INKCLOCK_ENABLE_MODULE_REGISTRY` 无定义，核心管理器走 DI 容器 + 全局实例装配。打开开关后链接可通过，但固件 1,835,436 B 超出 app 分区 1,769,472 B（103.7%），暂放不下 |
| Flash 余量很小 | 实测 esp32-wroom-32 95.1%（1,683,200 B）、esp32-virt 94.3%（1,667,752 B）、nodemcuv2 89.6%（935,971 B）；两套显示驱动只能二选一 |
| Worker 已部署、`ic.eoeoo.com` 仍被 301 劫持 | 已部署 `inkclock-api`（版本 `fa420f9f-312a-4047-880d-9aa84b144d9f`，132.86 KiB / gzip 25.32 KiB），绑定 D1 `inkclock`（ID `5ca055b9-e6e4-45f3-b31f-0bcd3fcc0e35`，18 张表）；`JWT_SECRET` / `API_KEY` 已用 `wrangler secret put` 写入生产随机值，`wrangler.toml` 不再含密钥（本地开发用已 gitignore 的 `webserver_worker/.dev.vars`）；`ic.eoeoo.com` 已改为 Worker 自定义域名（`custom_domain = true`，Cloudflare 自动建 DNS/证书），但 `eoeoo.com` 站内一条 edge 级重定向规则会先对所有子域返回 301 → `jl.uoouo.com`：实测 `inkclock-api` 调用数为 0、`originResponseStatus = 0`、任意随机子域同样 301（仅 `stu/hb.eoeoo.com` 两个旧自定义域名 Worker 返回 200）；wrangler OAuth token 无 ruleset 权限（`/rulesets`、`/pagerules` 均 403），需在控制台删除/停用该规则后才能看到 Worker 响应；另已开启 `inkclock-api.iswhat.workers.dev`，本机网络无法访问 workers.dev，端到端 HTTP 尚未验证 |
| 13 个 `device-screen-*.html` 是静态设计预览页 | 12 个尺寸页 + `device-screen-ui.html` 切换页，数据写死、不调后端接口，按设计作为布局参考 |
| 无实物硬件验证 | 只做了编译级验证与 QEMU 虚拟显示出图；真实墨水屏刷新、续航、启动耗时不包含在这套验证里 |
| Wokwi 仿真需个人 token | 可选路径，免费额度受限；不依赖它也能用虚拟显示完成界面验证 |

---

## 许可证

[MIT](LICENSE)
