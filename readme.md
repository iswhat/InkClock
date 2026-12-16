# InkClock 墨水屏时钟万年历

[English](README_EN.md) · [文档](docs/) · [API 契约](docs/API_CONTRACT.md)

一个可以长期摆在桌上的墨水屏时钟。固件开源、后台自托管、硬件可自由组合，
从传感器到界面布局都能按需裁剪。

> **当前状态**：固件三平台编译通过，服务端 PHP / Cloudflare Worker 两套运行时均已实现。
> 模块层仍在重构中，存在已知限制，详见[已知限制](#已知限制)。

---

## 系统架构

InkClock 由四端组成，彼此通过 HTTP + JSON 通信：

```
        ┌──────────────┐         ┌───────────────────┐
        │   固件        │◄───────►│   服务端           │
        │  ESP32/C3    │  HTTP   │  PHP 或 Worker     │
        │  墨水屏/TFT   │  +JSON  │  同一份 API 契约    │
        └──────┬───────┘         └─────────┬─────────┘
               │                           │
          I2C / SPI                   REST / JSON
               │                           │
        ┌──────┴───────┐         ┌─────────┴─────────┐
        │  传感器/按键   │         │   Web 前端         │
        │  光照/人体/温湿度│        │   34 页管理界面     │
        └──────────────┘         └───────────────────┘
```

| 端 | 目录 | 技术栈 | 规模 | 状态 |
|---|---|---|---|---|
| **固件** | `code/` | C++ / PlatformIO / Arduino | 181 文件 · 5.1 万行 | 三平台编译通过（实测） |
| **服务端 A** | `webserver_php/` | PHP 8.3 + SQLite | 94 文件 · 2.1 万行 | 运行中，118 路由 |
| **服务端 B** | `webserver_worker/` | TypeScript + Cloudflare Workers + D1 | 27 文件 · 4.5 千行 | 实现完成，仅本地验证 |
| **前端** | `webserver_php/public/` | 原生 HTML/JS/CSS | 34 页 + 21 JS | 部分页面待接接口 |

**服务端为什么有两套**：同一份 118 条路由契约，可以用 PHP 跑在任何支持 PHP 的虚拟主机上，
也可以用 Worker 跑在 Cloudflare 免费额度内。前端和固件只需切换 API 基地址。
详见 [docs/BACKEND_OPTIONS.md](docs/BACKEND_OPTIONS.md)。

---

## 一、固件

面向 ESP32 / ESP8266 的墨水屏时钟固件。核心是「一个接口、多个实现」的驱动架构：
显示、传感器、按键都通过注册表按硬件配置动态装配。

### 硬件支持

**主控**（已在 `platformio.ini` 中配置并验证编译）

| 环境 | 芯片 | 用途 |
|---|---|---|
| `esp32-wroom-32` | ESP32-WROOM-32 | 主力目标 |
| `esp32-c3-devkitc-02` | ESP32-C3 | 紧凑方案 |
| `nodemcuv2` | ESP8266 | 低成本，RAM 紧张 |

**显示**：两套驱动实现同一个 `IDisplayDriver` 接口，由 `config.h` 的 `DISPLAY_TYPE` 二选一。

| 驱动 | 库 | 面板 | 场景 |
|---|---|---|---|
| `EinkDisplay` | GxEPD2 1.6.7 | GDEW042Z15 4.2" 三色 400×300 / GDEW075Z08 7.5" | 真机主路径 |
| `TftDisplay` | TFT_eSPI 2.5.43 | ILI9341 240×320 | 仿真、快速验证布局 |
| `VirtualDisplay` | 无（内存位图） | 400×300 · 2bpp | 免硬件渲染界面 |

为什么必须二选一：Flash 占用已在 78–81%（三平台实测），`GxEPD2` + `TFT_eSPI` 同时编入会超出 app 分区。

```c
// code/src/coresystem/config.h
#define DISPLAY_TYPE EINK_42_INCH_HEMA      // 墨水屏（默认）
#define DISPLAY_TYPE DISPLAY_TFT_ILI9341    // TFT
```

**传感器**（28 种，自动探测，未接硬件则跳过）

| 类别 | 型号 |
|---|---|
| 温湿度 | DHT11/22、AM2302、SHT20/21/30/40、HTU21D、HDC1080、SI7021 |
| 气压 | BMP180/280/388、BME280、BME680、LPS25HB |
| 空气质量 | SGP30、MQ-2/5/7/135、TGS2600 |
| 光照 | BH1750、GY30、TSL2561、SI1145 |
| 人体感应 | HC-SR501、HC-SR505、RE200B、LD2410 |
| 火焰 | IR 火焰传感器 |

### 编译与烧录

```bash
cd code
python -m platformio run -e esp32-wroom-32        # 编译
python -m platformio run -e esp32-wroom-32 -t upload   # 烧录
```

> Windows 下用 `python -m platformio` 而非 `platformio`，可规避应用控制策略对
> 可执行文件的拦截。

**分区表必须用项目自带的那份**（`code/partitions_inkclock.csv`，1.375MB SPIFFS）。
用默认分区表会导致 `SPIFFS.begin()` 返回 `ESP_ERR_NOT_FOUND (-10025)`，配置无法持久化。

### 免硬件看界面

没有实物硬件也能看到固件真实渲染的界面。虚拟显示驱动把绘图结果留在内存位图里，
`update()` 时通过串口导出，主机侧渲染成 PNG：

```bash
cd code
python -m platformio run -e esp32-virt    # 编译虚拟显示版本
cd ..
python scripts/run_qemu.py esp32-virt 200 # QEMU 运行，原始字节流存 temp/
python scripts/render_vdisp.py            # 渲染成 temp/frames/frame_*.png
```

这条路不依赖任何仿真器的屏幕模型，零额度、纯本地、可无限次跑。
文字由主机侧用系统字体渲染，所以中文可读、坐标准确——可以直接用来核对布局。

**Wokwi 仿真**（可选，有可视化界面，需个人 token 且受限免费额度）：
`scripts/sim_live.cmd` 启动可视化，`scripts/run_sim.cmd` 跑串口模式。
详见 [docs/SIMULATION.md](docs/SIMULATION.md)。

---

## 二、服务端

两套运行时实现**同一份 118 条路由契约**。契约文件 [docs/API_CONTRACT.md](docs/API_CONTRACT.md)
是唯一权威，改任何一端都要先改它。

### A. PHP + SQLite（`webserver_php/`）

适合任何支持 PHP 8.3 的虚拟主机或自建服务器，零额外服务依赖。

```bash
cd webserver_php
php -S 0.0.0.0:8000 -t public
```

- 94 个 PHP 文件，0 语法错
- 鉴权由 `ApiAuthMiddleware` 统一处理，挂载于 `public/index.php`，白名单放行公开接口
- 数据库 SQLite，无需额外进程

### B. Cloudflare Workers + D1（`webserver_worker/`）

适合想零运维的用户，跑在 Cloudflare 免费额度内。

```bash
cd webserver_worker
npm install
npm run typecheck        # tsc 零错误
npm run dev              # 本地开发
npm run db:init:local    # 本地初始化 17 张表
npm run deploy           # 部署
```

- 17 张表，与 PHP 版同构
- 118 条路由完整实现，gzip 后 24.64 KB
- 已知：远程 D1 尚未接入

---

## 三、Web 前端

34 个页面，原生 HTML/JS/CSS，无构建步骤，直接由服务端托管。

| 分组 | 页面 | 说明 |
|---|---|---|
| 核心 | `dashboard` `devices` `groups` `tags` | 总览、设备列表、分组、标签 |
| 设备配置 | `device-screen-*` × 14 | 各尺寸墨水屏的显示布局配置（1.02"–7.5"） |
| 运维 | `firmware` `messages` `notifications` `plugins` `system` | 固件推送、消息、通知、插件、系统 |
| 账号 | `login` `register` `forgot-password` `profile` `users` | 登录注册、个人资料、用户管理 |
| 其他 | `index` `config` `settings` `api-docs` `offline` 等 | 首页、配置、API 文档、离线页 |

`device-screen-*` 这 14 个页面用于按屏幕尺寸定制布局，目前多为静态稿，
接口对接尚在进行中。

### 管理入口的职责边界

本项目有两个 Web 管理入口，**分工有明确边界**，不是重复建设：

| | 管理后台（`webserver_*/public`） | 设备本地面板（固件内置） |
|---|---|---|
| 定位 | **主管理入口** | **离线应急维护入口** |
| 地址 | 服务端域名 | 设备热点 `192.168.4.1` 或局域网 IP |
| 认证 | `users` 表 + JWT，多账号多角色 | 单账号（`web_server.auth.*`），出厂随机密码 |
| 数据 | 全局：设备、分组、标签、消息、固件 | 仅本机：WiFi、配置、本机状态 |
| 前提 | 需要服务端可达 | **不需要任何外部服务** |

**为什么本地面板不能去掉**：设备首次上电时必须能配 WiFi（见[快速开始](#快速开始)第 4 步），
此时服务端还不可达。本地面板是这条出厂链路的唯一承载者。

**所以本地面板的能力是有意收窄的**：只保留「没连上服务端时恢复可用性」必需的能力 ——
WiFi 配网、网络状态、设备信息、重启、恢复出厂。其余管理能力（多用户、设备分组、
固件推送、消息模板等）只在管理后台提供。

**两者数据不互通是预期行为**：本地面板的账号是单账号应急凭据，不在 `users` 表里；
后台创建的用户在设备上也不存在。这不需要「打通」。

---

## 快速开始

**只想看界面**：按上面[免硬件看界面](#免硬件看界面)三步走，不需要任何硬件。

**想跑起来一个完整系统**：

1. 启动服务端（PHP 或 Worker 任选其一）
2. 编译固件并烧录到开发板
3. 首次上电，设备开启热点 `InkClock-XXXX`
4. 手机连该热点，浏览器访问 `192.168.4.1` 配置 WiFi
5. 在管理后台注册设备，之后可远程改配置、推固件

**配置要点**：烧录前先在 `code/src/coresystem/config.h` 里把 `WEB_SERVER_URL`
设成你的服务端地址（另有 `WEATHER_API_URL` 适合配天气服务）。

---

## 验证

一条命令跑全套检查：

```bash
scripts\verify.cmd              # 六阶段全跑
scripts\verify.cmd compile      # 只跑编译
scripts\verify.cmd backend      # 只跑服务端
```

| 阶段 | 内容 | 现状 |
|---|---|---|
| 1 逻辑自测 | Python 参考实现 + 源码一致性 | ✅ |
| 2 编译 | 交叉编译器真实翻译单元 | ✅ |
| 3 PHP 语法 | 全量 `php -l`（71 文件） | ✅ 0 错 |
| 4 服务端冒烟 | 真实启动 + 接口探测 | ✅ |
| 5 前端 | 内联 JS 语法 | ✅ |
| 6 仿真 | Wokwi 启动断言 | ⚠️ 需 token |

### 工具链

本地二进制**不入库**（曾经入库过，导致 clone 一个 5 万行源码的项目要下 238 MB）。
首次检出后按需补齐：

```cmd
python scripts\setup_toolchain.py          # QEMU 仿真器（约 72 MB）
python scripts\setup_toolchain.py --check  # 只检查，不下载
```

| 工具 | 位置 | 获取方式 |
|---|---|---|
| QEMU | `tools/qemu/` | `scripts\setup_toolchain.py` |
| PHP | `tools/php/` | 自行下载 PHP 8.3 NTS，解压到该目录 |
| Node | `D:\Program Files\nodejs` | `winget install OpenJS.NodeJS.LTS --location "D:\Program Files\nodejs"` |
| Wokwi CLI | `tools/wokwi/` | `npm i -g @wokwi/cli`，需个人 token |

仿真本身不依赖下载 —— 若 `tools/qemu/` 已存在，脚本直接跳过。

### Worker 的验证（需要 Node）

`webserver_worker/` 是 Cloudflare Workers 实现，有两层验证，都已可直接运行：

```cmd
cd webserver_worker
npm run typecheck                    :: tsc --noEmit，类型检查

cd ..
python scripts\test_worker_e2e.py     :: 启动本地 wrangler，跑安全回归测试
```

`test_worker_e2e.py` 会自动找 Node（默认 `D:\Program Files\nodejs`，
可用 `--node <目录>` 指定），启动 `wrangler dev --local`，跑完 12 项断言后关闭进程。
覆盖：重置密码令牌不可猜测、设备 API Key 不能越权、无凭证被拒、
普通用户 JWT 不能访问 admin 接口、以及注册/登录正常路径未被破坏。

首次运行前需要初始化本地 D1：

```cmd
cd webserver_worker
npx wrangler d1 execute inkclock --local --file=./schema.sql
```

> 注意：这两项检查目前是手工执行，尚未接入 CI。改动 Worker 后请至少跑一遍
> `npm run typecheck` —— 它抓到过静态阅读漏掉的真实编译错误
> （`user.ts` 里 import 与本地同名函数冲突，TS2440）。

### 运维脚本

后台的一次性/运维脚本不在 `webserver_php/` 根目录（那里只有 `index.php`），
而在 `webserver_php/tools/maintenance/`，且强制只能命令行运行：

```cmd
php webserver_php/tools/maintenance/reset_password.php <用户名> <新密码>
php webserver_php/tools/maintenance/check_password.php <用户名> [待校验密码]
```

网页访问这些脚本会直接 403。`webserver_php/.htaccess` 与
`webserver_php/nginx-security.conf` 另外从 Web 层封死了 `tools/`、
数据库文件与隐藏文件 —— 两道防线，防止有人图省事把脚本放回根目录。

---

## 项目结构

```
InkClock/
├── code/                    # 固件
│   ├── src/
│   │   ├── application/     # 业务逻辑：显示、时间、天气、消息、电源…
│   │   ├── coresystem/      # 核心：注册表、依赖注入、配置、存储
│   │   ├── drivers/         # 驱动：显示、传感器、音频
│   │   ├── extensions/      # 扩展插件
│   │   └── main.cpp
│   └── platformio.ini
├── webserver_php/           # 服务端 · PHP 8.3 + SQLite
│   ├── public/              # 入口 + 前端静态文件
│   └── src/                 # Controller / Model / Service
├── webserver_worker/        # 服务端 · Cloudflare Workers + D1
│   ├── schema.sql           # 17 张表
│   └── src/                 # 118 条路由
├── scripts/                 # 编译、仿真、验证脚本
├── tools/                   # 开发工具（本地二进制不入库）
│   ├── generate_firmware.py # 配置驱动的固件裁剪
│   ├── php_lint.py          # 语法检查
│   └── qemu/                # setup_toolchain.py 生成
├── doc/                     # 用户与硬件文档（中英）
└── docs/                    # 工程文档
```

**命名约定**：服务端统一 `webserver_<运行时>/`。新增语言实现时沿用此前缀，
契约校验脚本会自动识别，其他部分无需改动。

---

## 文档

**用户与硬件**（`doc/`，中英双语）

[项目说明](doc/项目说明文档.md) · [产品需求](doc/产品需求文档.md) · [DIY 制作](doc/DIY制作指南.md) ·
[硬件选型](doc/硬件物料选型指南.md) · [电路设计](doc/电路设计指南.md) · [开发硬件](doc/开发硬件说明.md) ·
[驱动说明](doc/驱动程序说明.md) · [二次开发](doc/系统二次开发说明.md) · [仿真环境](doc/模拟器和测试环境设置指南.md)

**工程与运维**（`docs/`）

[API 契约](docs/API_CONTRACT.md) · [后端选型](docs/BACKEND_OPTIONS.md) · [任务清单](docs/P0-P3_TASKS.md) ·
[优化检查](docs/OPTIMIZATION_CHECKLIST.md) · [仿真方案](docs/SIMULATOR_STRATEGY.md) ·
[静态审阅](docs/STATIC_AUDIT_REPORT.md)

---

## 已知限制

如实列出，不粉饰：

| 限制 | 影响 | 说明 |
|---|---|---|
| **功能模块未生效** | 设备能启动、能出画面，但显示/按键/场景等模块层未接入 | 模块注册表全工程零调用；打开会暴露一批未实现的符号（`PowerManager::updatePowerState`、两套同名 `PluginManager`、若干未定义的全局实例）。修复中 |
| `display_manager.cpp` 165 KB | 130+ 个绘制函数按屏幕尺寸重复 | 待解耦 |
| 14 个前端页面静态 | `device-screen-*` 布局配置页无接口 | 待对接 |
| 远程 D1 未接 | Worker 版仅本地可用 | 待部署 |
| Flash 占用 78–81% | 显示驱动只能二选一；C3 已达 81.1% | 空间换功能，权衡中 |

---

## 贡献

提交 Issue、Pull Request、完善文档、反馈硬件兼容性都欢迎。

**代码风格**：类名大驼峰，方法/变量小驼峰，常量全大写；
类与方法用 Doxygen 注释；单方法不超过 100 行。

**改代码前请先跑** `scripts\verify.cmd`，确认基线是绿的。

---

## 许可证

[MIT](LICENSE)。
