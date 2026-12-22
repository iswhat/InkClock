# InkClock 全项目静态审阅报告

> 审阅日期：2026-12-04
> 方法：源码静态分析 + 数据库 schema 实测比对 + git 追踪核查
> 原则：只记录**经工具实测验证**的问题，已排除全部误报

---

## 审阅范围

| 层 | 文件数 | 规模 |
|---|---|---|
| 固件 C++（`code/src`） | 177 | ~5 万行 |
| 后台 PHP（`webserver_php/src`） | 57 | ~1.5 万行 |
| 前端页面（`webserver_php/public`） | 34 | ~1.9 万行 |
| 路由 | 118 条 | 0 缺失方法 |
| 数据库 | 18 张表 | 实测 2 个 `.db` 文件 |

---

## 一、严重问题（P0，阻断产品化）

### S-01 明文密码提交进公开仓库 ⚠️⚠️⚠️

**证据**
```
webserver_php/.env:25  WEB_SERVER_DEFAULT_PASSWORD=ChangeMe123!  # TODO: 首次启动后必须修改
git ls-files → webserver_php/.env  ✅ 已被追踪
```

**影响**
- 仓库是公开的（`github.com/iswhat/InkClock`），任何人可读
- 固件侧上轮已改成「设备唯一随机密码 + SHA-256 摘要」，后台 `WEB_SERVER_DEFAULT_PASSWORD` 却仍是明文固定值
- 属**泄露等级**问题，需同时处理「代码清理」+「git 历史清理」

**修复**
1. 立即从工作区删除该值，改为空并强制首次启动随机生成
2. `git rm --cached webserver_php/.env`
3. `.gitignore` 加 `webserver_php/.env`
4. 用 `git filter-repo` 或 BFG 清理历史中的该字符串

---

### S-02 API_SECRET 为空导致鉴权降级 ⚠️

**证据**
```
webserver_php/.env:31  API_SECRET=
```

**影响**
- `ApiGatewayController::validateRequest()` 中 `$validApiKey = config['api_key'] ?? ''`
- 若配置为空，代码走 `if (empty($validApiKey)) { return false; }` —— 表面上安全
- 但 `.env` 未提供时依赖默认值，存在降级为「空密钥 = 通过」的风险路径
- 固件 `web_client.cpp` 依赖 `X-API-Key`，密钥不一致将导致全部请求 401

**修复**：首次启动自动生成 32 字节随机密钥，落盘 `.env`，并打印到控制台供固件配置使用

---

### S-03 生产数据库被 git 追踪 ⚠️⚠️

**证据**
```
git ls-files → webserver_php/db/inkclock.db      (262144 bytes, 18 表, 2 用户, 1 设备)
             → webserver_php/data/inkclock.db    (24576 bytes, 孤儿库, 1 用户)
             → webserver_php/storage/rate_limits/*.json  (13 个运行时缓存)
```

**影响**
- 数据库内含真实用户、设备 MAC/IP、API Key 字段
- 每次代码提交都会携带数据库快照，历史无法回溯清理
- `rate_limits/` 是运行时状态，提交后造成无意义的 diff 噪音

**修复**：`git rm --cached` 上述全部，`.gitignore` 补 `webserver_php/db/`、`webserver_php/data/`、`webserver_php/storage/`

---

### S-04 数据库 schema 落后于代码，旧库升级直接报错 ⚠️⚠️

**实测证据**（`webserver_php/db/inkclock.db` vs 代码 DDL 比对）

| 表 | 代码需要 | 库中实际 | 后果 |
|---|---|---|---|
| `user_settings` | 存在 | **不存在** | 用户设置接口 500 |
| `users.must_change_password` | 存在 | **缺失** | 强制改密功能报错 |
| `messages.scheduled_time` | 存在 | **缺失** | 定时消息功能报错 |
| `messages.status` | 存在 | **缺失** | 消息状态查询报错 |

**根因**
`Database::createTables()` 只对 `users`（2 列）和 `plugins`（9 列）调了 `addColumnIfNotExists()`，
**遗漏** `messages` 的 2 列与 `users.must_change_password`。
`CREATE TABLE IF NOT EXISTS` 对已存在的表无效，不会补列。

**修复**
在 `createTables()` 内补齐：
```php
$this->addColumnIfNotExists("users", "must_change_password", "INTEGER DEFAULT 0");
$this->addColumnIfNotExists("messages", "scheduled_time", "DATETIME");
$this->addColumnIfNotExists("messages", "status", "TEXT DEFAULT 'pending'");
```
并为 `user_settings` 确认 `CREATE TABLE IF NOT EXISTS` 能被触发（当前它在 `createTables` 中有定义，但因库文件来自旧版本，需验证首次访问时是否真正执行）。

---

## 二、高危问题（P1）

### H-01 PluginManager 同名类双实现 ⚠️

**证据**
```
code/src/extensions/plugin_manager.h    class PluginManager  (3321 bytes, 125 行)
code/src/coresystem/plugin_manager.h    class PluginManager  (3992 bytes, 158 行)  + IPlugin
```

**引用分布**
| 文件 | 包含版本 |
|---|---|
| `main.cpp:100` | `extensions/` |
| `web_server.cpp:3` | `extensions/` |
| `scene_manager.cpp:14` | `coresystem/` |
| `dependency_injection.cpp:15` | `coresystem/` |
| `plugin_manager.cpp:1` | `coresystem/` |

**致命细节**
两者都用 **`#ifndef PLUGIN_MANAGER_H`** 作 include guard。
一旦某个 TU 先引入 `extensions/` 版，再引入 `coresystem/` 版，后者会被**静默跳过**，
导致 `IPlugin`、`PluginClass` 等类型缺失 → 编译失败。

当前侥幸未触发（`base_plugin.h` 只被未被引用的 `plugins/example_plugin.h` 引用）。

**修复**：删除 `extensions/plugin_manager.h`，把 `main.cpp` / `web_server.cpp` 改用 `coresystem/` 版；
或反向合并。同时两个 include guard 必须改名区分。

---

### H-02 lib_deps 在 3 个 env 中重复定义 ⚠️

**证据**
```
platformio.ini:33   lib_deps = (esp32-c3-devkitc-02)
platformio.ini:78   lib_deps = (esp32-wroom-32)
platformio.ini:117  lib_deps = (nodemcuv2)
```
每个 env 各列 25 个库，合计 **75 行重复配置**。

**影响**
- 升级/新增依赖需改 3 处，极易漏改导致平台间行为不一致
- 已发现重复项：`me-no-dev/AsyncTCP`、`adafruit/Adafruit GFX Library`、`bodmer/TFT_eSPI` 等在同一 env 内出现 2 次

**修复**：提取到 `[env]` 公共段，各 env 用 `extends` 或仅覆盖差异项

---

### H-03 平台版本未锁定 ⚠️

**证据**
```
platformio.ini  platform = espressif32          (无版本号)
platformio.ini  platform = espressif8266       (无版本号)
```

**影响**：不同时间构建拉到不同平台版本，导致「昨天能编，今天不能编」。已实际发生过一次（ESP-IDF v6 移除 `VSPI_HOST`）。

**修复**：`platform = espressif32@~6.9.0`、`espressif8266@~4.2.1`

---

### H-04 网关 validateRequest 存在逻辑后门（当前未造成实质越权）

**证据**
```php
// ApiGatewayController::validateRequest()
if (strpos($apiPath, '/auth') === 0 || strpos($apiPath, '/admin') === 0 || strpos($apiPath, '/system') === 0) {
    ... 认证校验 ...
}
// 公开路径不需要认证 | Public paths don't require authentication
return true;
```

**分析（修正早期判断）**
- 只有 `/auth`、`/admin`、`/system` 三前缀受保护，其余路径**无条件放行**
- `getForwardTarget()` 是**显式白名单**（11 条，全 GET），无法任意调用控制器方法
- 且所有目标方法（`getInfo`/`getDevices`/`getSystemInfo`）内部都有 `checkApiPermission(true)` **二次校验**

**结论**：**当前不构成实际越权**，属「纵深防御中失效的一层」。

**但仍需修**：一旦后续放宽白名单或新增无二次校验的方法，就会立刻变成真实漏洞。
建议改为**默认拒绝**（`return false`）+ 显式公开路径白名单。

---

### H-05 网关 JWT 密钥硬编码 ⚠️

**证据**
```php
// ApiGatewayController::getDefaultConfig()
'jwt' => [
    'secret' => 'default_jwt_secret_key',   // 硬编码
    'expiration' => 3600,
]
```

**影响**：JWT 可被任意伪造（密钥在公开仓库里）。当前因 gateway 未被实际使用而风险有限，
但属于「埋雷」，一旦启用 JWT 认证即致命。

**修复**：从环境变量读取，缺失时随机生成并持久化

---

## 三、中危问题（P2）

### M-01 墨水屏消息显示会导致全屏闪烁

**证据** `code/src/application/display_manager.cpp:720,749`
```cpp
// 保存当前显示内容
// TODO: 实现显示内容保存和恢复
...
// 恢复之前的显示内容
// TODO: 实现显示内容恢复
updateDisplay();   // ← 整屏重绘
```

**影响**：消息显示结束调用 `updateDisplay()` 全屏重绘，墨水屏全刷约 2 秒，用户会看到明显闪屏。
**功能未损坏**，属体验缺陷。墨水屏产品中这属高频感知问题。

**修复**：改用局部刷新区域，或缓存帧缓冲做差异更新

---

### M-02 display_manager.cpp / web_server.cpp 仍然过大 —— ✅ 已拆分（2026-12-22）

| 文件 | 原行数 | 现行数 | 现状 |
|---|---|---|---|
| `display_manager.cpp` | 5,027 → 2,672 | **1,004** | 构造/析构/init/showSplash/updateDisplay/updateDisplayPartial/drawMessage/drawImage/drawGIF/setDisplayDriver |
| ├ `display_manager_widgets.cpp` | — | **890** | drawHeader/drawFooter/clearScreen/时钟/电池/状态栏/天气/传感器/消息条目/页面占位/字号计算/时区/刷新区域 |
| ├ `display_manager_layout.cpp` | — | **687** | 左右面板绘制/布局/屏幕尺寸/方向/applyLayout/页面切换 |
| └ `display_manager_alarm.cpp` | — | **273** | showAlarm/hideAlarm/updateAlarmDisplay/消息动画/传感器异常报警 |
| `web_server.cpp` | 3,070 → 1,907 | **603** | 构造/析构/init/loop/页面 handlers/插件管理 handlers |
| ├ `web_server_auth.cpp` | — | **443** | hashPassword/初始凭据/登录/登出/权限/用户管理/忘记密码/邮箱校验 |
| └ `web_server_api.cpp` | — | **1,103** | 传感器/设备状态/消息/WiFi/股票/字体/TF 卡/插件/固件 OTA/字体上传/恢复出厂/远程控制/数据同步/刷新显示 |

拆分方式：按主题移动函数定义，函数实现逐字节不变；`build_src_filter` 为 `+<*>`
默认全收，新文件自动参与编译。`web_server` 三份文件各自保留 include 头部与
`getModule<T>` 模板，`getCoreSystem()` 改为 `static` 避免重复符号。

验证：esp32-wroom-32 / esp32-virt / nodemcuv2 三环境编译 SUCCESS
（提交 `d092749` 拆分 display、`1904a00` 拆分 web_server）。

---

### M-03 50 个功能宏中 35 个是「假开关」⚠️⚠️

> **状态：已处理（2026-12）**
>
> 复核后确认原结论基本成立，但数字需修正：`#define` 定义 50 个，
> 其中 16 个有真实消费者、**34 个零消费者**（原报告写 35 个，把
> `ENABLE_EVENT_BUS` 也算进去了 —— 它其实从未被 `#define`，属于另一类问题）。
>
> 处置方式（不删宏，改语义标注）：
> - `config.h` 的开关区块重写为两组：「有位开关（生效中）」与
>   「预留位开关（未接线）」，每个都标了消费者文件或明确写"无消费者"。
> - 两个**虚标为 1 的开关**归零：`ENABLE_TEXT_MESSAGE` 与
>   `ENABLE_TF_CARD_MANAGEMENT`。它们值为 1 却没有任何 `#if` 读，
>   等于对外宣称"已支持"。改后 Flash 字节数完全不变（1672752 B），
>   从产物侧验证了它们确实零消费者。
> - 预留位保留而不删，理由：项目的产品方向是「配置工具选硬件组合 →
>   输出对应固件」，硬件能力最终应由 `/config/hardware.json` 驱动，
>   这批宏是那套配置系统的占位。删掉会让硬件枚举失去参照，
>   也丢掉"这个型号规划过"的信息。
> - 新增 `scripts/check_flags.py`：统计定义/消费者，并在出现
>   「值为 1 但无消费者」时以退出码 1 报警，防止同类问题再次悄悄出现。
>
> 附带发现并修复：`ENABLE_EVENT_BUS` 被 `#ifdef` 引用却从未定义，
> 保护的是 `performance_monitor.cpp` 里两段调用 `eventBus->publish("performance_data", map)`
> 的代码。而 `EventBus::publish` 的真实签名是
> `publish(EventType, std::shared_ptr<EventData>)` —— 那段代码即使打开宏
> 也编译不过，是 EventBus 早期字符串 API 的遗留。已删除，保留调试输出，
> 并在原位置注明重建方式。


**实测方法**：提取 `config.h` 中全部 `#define ENABLE_*`，再扫描所有源文件的
`#if / #ifdef / #ifndef / #elif` 条件，比对实际生效情况。

**结果：50 个宏中只有 16 个真正参与条件编译，35 个（70%）纯装饰。**

真实生效的 16 个：
```
ENABLE_ALARM_DISPLAY  ENABLE_AUDIO      ENABLE_BLUETOOTH   ENABLE_CAMERA
ENABLE_EVENT_BUS      ENABLE_FIRMWARE   ENABLE_FONT        ENABLE_IPV6
ENABLE_MESSAGE        ENABLE_PLUGIN     ENABLE_SCENE       ENABLE_STOCK
ENABLE_TF_CARD        ENABLE_TOUCH      ENABLE_WEBCLIENT   ENABLE_WIFI
```

纯装饰的 35 个：
```
ENABLE_AM2302         ENABLE_BME280        ENABLE_BME680        ENABLE_BMP388
ENABLE_CAMERA_ESP32_CAM                    ENABLE_CAMERA_GC0308
ENABLE_CAMERA_OV2640  ENABLE_CAMERA_OV5640 ENABLE_DHT22         ENABLE_FIRE_ALARM
ENABLE_GAS_ALARM      ENABLE_HC_SR501      ENABLE_HC_SR505      ENABLE_HDC1080
ENABLE_IR_FLAME       ENABLE_LD2410        ENABLE_LIGHT_SAVING  ENABLE_LPS25HB
ENABLE_MOTION_SAVING  ENABLE_MQ135         ENABLE_MQ2           ENABLE_MQ5
ENABLE_MQ7            ENABLE_RCWL_0516     ENABLE_SGP30         ENABLE_SHT20
ENABLE_SHT30          ENABLE_SHT40         ENABLE_TEMPERATURE_HUMIDITY_DISPLAY
ENABLE_TEXT_MESSAGE   ENABLE_TF_CARD_MANAGEMENT                ENABLE_UV_FLAME
ENABLE_VIDEO_MESSAGE  ENABLE_VOICE_MESSAGE ENABLE_YG1006
```

**危害**
1. **配置幻觉**：把 `ENABLE_DHT22` 改为 1 不会有任何行为变化，但使用者会以为启用了
2. **P1-08 的「验证 15 个宏」部分失效**：那些宏只是值从 0 改成 1，代码从未引用
3. **Flash 白占**：`platformio.ini` 为每个传感器引入库依赖，编译进去但从不使用
4. **误导维护**：新人以为改宏就能裁剪功能，实际做不到

**修复方向（三选一，需决策）**
- A. **删干净**：移除 35 个零使用宏 + 对应 `platformio.ini` 库依赖（推荐，最省 Flash）
- B. **补实现**：为传感器类宏补 `#if` 包裹（工作量大，Flash 已 76%）
- C. **加警告**：在 `config.h` 顶部注明「传感器宏暂未实现」

建议选 A，并把「支持的硬件能力」写入文档，而不是靠宏开关暗示。

---

### M-04 .env.example 与 .env 内容不一致 —— ✅ 已核实（2026-12-22）

逐键比对（`temp/_env_diff.py`）结果：

- `.env` 独有：`WEB_SERVER_DEFAULT_PASSWORD` —— **运行时注入**，由 PhpEnvLoader
  在首次启动时生成随机密码写入，本就不应出现在 `.env.example`（已在 `.env.example`
  注释区说明该变量由运行时自动生成）
- `.env.example` 独有：`JWT_EXPIRATION` —— `.env` 里使用默认值（未显式配置），不是缺项
- 其余 16 个键完全一致

`.env` 已在 `.gitignore` 中且**不再被 git 跟踪**（`git ls-files` 无 `.env`），仅
`.env.example` 与 `.env.production` 入库。原「需核实」现已核实：无需改动。

---

### M-05 固件自身跑 55 条路由的 Web 服务器 —— 双管理入口架构风险 ⚠️（已核实并部分修复）

**实测证据**（`code/src/application/web_server.cpp`）

固件内置了一个完整的 HTTP 管理面板，注册 **55 条路由**：

| 类别 | 路由样例 |
|---|---|
| 页面 | `/` `/settings` `/users` `/plugins` `/messages` `/stocks` `/tfcard` `/wifi_config` `/fonts` |
| 用户管理 | `/add_user` `/update_user` `/delete_user` `/login` `/logout` `/forgot-password` |
| 插件 | `/add_plugin` `/update_plugin` `/delete_plugin` `/enable_plugin` `/disable_plugin` |
| 固件 | `/api/firmware/update` `/api/firmware/rollback` `/api/firmware/status` |
| TF卡 | `/api/tfcard/files` `/api/tfcard/delete` `/api/tfcard/status` |
| 其他 | `/api/control` `/api/refresh` `/api/sync` `/api/push` `/factory_reset` |

**原审计结论有误，已按实测更正**

原文称「危险操作直接可达，设备端认证实现远弱于后台」。逐函数核实后**不成立**：

| handler | 认证 | 权限 | 实际行为 |
|---|---|---|---|
| `handleFirmwareUpdate` | `isAuthenticated()` | — | 有保护 |
| `handleAddUser` / `handleUpdateUser` / `handleDeleteUser` | `isAuthenticated()` | `PERMISSION_ADMIN` | 有保护 |
| `handleDeletePlugin` / `handleAddPlugin` / `handleUpdatePlugin` | `isAuthenticated()` | — | 有保护 |
| `handleFactoryReset` | 无 | 无 | **空壳**（只 302 回 `/settings`） |
| `handleRemoteControl`（`/api/control`） | 无 | 无 | **空壳**（3 行，硬编码 `success:true`） |
| `handleDataSync`（`/api/sync`） | 无 | 无 | **空壳**（硬编码 `Data synced`） |
| `handleTFCardStatusApi` | 无 | 无 | 写死 `total=1024/free=800` |
| `handleTFCardFilesApi` | 无 | 无 | 两个假文件，注释自写「模拟文件数据」 |
| `handleTFCardDeleteApi` | 无 | 无 | 不管传什么文件名都返回「删除成功」 |
| `handleSensorData` | 无 | 无 | `valid=false` 且字段未初始化，却返回 `status:"success"` |
| `handlePluginListApi` | 无 | 无 | 假插件「天气插件 / 股票插件」 |
| `handleUserListApi` | `isAuthenticated()` | `PERMISSION_ADMIN` | 写死单条 admin |
| `handlePluginEnableApi` / `DisableApi` / `DeleteApi` | 无 | 无 | 返回 success 但未调用 PluginManager |
| `handleRefreshDisplay` | 无 | 无 | 返回 success 但未调用显示子系统 |

**真实问题是「空壳接口假报成功」，而非「越权」**：无认证的那批接口恰恰都没实现真正
的危险操作，所以没造成实际损害；但前端拿到 `success: true` 会误以为生效，
排查时读者会责备流程正常，实际什么都没发生。这比直接报错更难定位。

**已修复（本次提交）**

- `handleRemoteControl` / `handleDataSync` → 加认证，返回 501 `not_implemented`
  （远程控制/同步由后台下发，这里不做重复实现）
- `handleTFCardStatusApi` → 加认证，返回真实 `getStorageMediumInfo(STORAGE_TFCARD)`
- `handleTFCardFilesApi` → 加认证，真实遍历 SPIFFS
- `handleTFCardDeleteApi` → 加认证 + 参数校验（必须 `/` 开头）+ 真实 `SPIFFS.remove()`
- `handleSensorData` → 加认证，真实 `sensorManager->getSensorData()`，无数据时 `status:"no_data"`
- `handlePluginListApi` → 加认证，真实 `PluginManager::getAllPlugins()`
- `handleUserListApi` → 读真实 `web_server.auth.username`/`passwordHash`
- `handlePluginEnableApi` / `DisableApi` / `DeleteApi` → 加认证，真实调用
  `enablePlugin()` / `disablePlugin()` / `unregisterPlugin()`
- `handleRefreshDisplay` → 加认证，真实调用 `dm->updateDisplay()`

**产品决策（已定）：两个入口的职责边界**

- **设备本地面板 = 离线应急维护入口**
- **管理后台 = 主管理入口**

已写入 `readme.md` / `README_EN.md` 的「管理入口的职责边界」章节。

依据：
- 设备首次上电必须能配 WiFi（出厂链路第 4 步），此时服务端不可达 ——
  本地面板是这条链路的唯一承载者，不能删除
- 后台有 34 个页面、118 条路由；设备面板只支持单账号且凭据为随机生成，
  两者能力不在一个量级
- 固件 Flash 已用 94.5%，没空间再在设备端维护一套 userId/role 体系

因此本地面板的能力**有意收窄**为：WiFi 配网、网络状态、设备信息、重启、恢复出厂。
两者的数据不互通是**预期行为**（本地面板凭据不在 `users` 表里），不需要打通。

**已修复（本轮）**

- `handleFactoryReset` → 真实实现：`isAuthenticated()` + `PERMISSION_ADMIN` +
  `confirm=1` 防误触 + `resetConfig(CONFIG_LEVEL_PERSISTENT)` +
  清空 `web_server.auth.*` + `platformReset()`
  （原实现只有 `server.send(302)` 回设置页，连认证都不查）
- `handleUploadFont` → 补认证（原先局域网内任何人都能给设备塞字体文件；
  该接口会调用 `FontManager::uploadFont()` 真实落盘）
- `handleAddPlugin` → 上传分支原先是空壳（`bool success = true;` 硬编码，
  算出 pluginPath 后从未写文件），改为明确拒绝并指回编译期 `REGISTER_PLUGIN`。
  顺带查明 `PluginManager::loadPluginFromFile()` 最后一行是
  `return false; // 暂时返回false` —— 整条动态加载链路本就是断的，
  而技术上从 SPIFFS 动态加载本机代码在 ESP32 上不可行

**已核实：两个「问题」不成立**

1. **路由重复注册 = 误报**。原报告称 `/api/control`、`/api/sync`、`/api/refresh`、
   `/delete_plugin`、`/enable_plugin`、`/disable_plugin` 各注册 3 次 ——
   那是把 `#if defined(ESP32)` 与 `#elif defined(ESP8266)` 两个**互斥分支**
   合并统计的结果。按平台展开后：ESP32 有效注册 59 条**无重复**，
   ESP8266 有效注册 56 条**无重复**。任一平台上每条路径只注册一次，没有遮蔽。
2. **「危险操作直接可达」不成立**。见上表，`handleFirmwareUpdate`、
   `handleAddUser`、`handleUpdateUser`、`handleDeleteUser` 都有 `isAuthenticated()`，
   用户类还有 `PERMISSION_ADMIN`。真正的无认证接口全都是空壳，已逐一修复。

**恢复出厂的完整流程（已完成）**

在 `resetConfig(CONFIG_LEVEL_PERSISTENT)` + 清空 `web_server.auth.*` 之外，
补上了清空 SPIFFS 用户数据：

| 删除 | 保留 |
|---|---|
| `/messages.json` 消息 | `/device_id.txt` 设备身份 |
| `/stocks.json` 自选股票 | `/config.json`（由 resetConfig 处理） |
| `/scenes.json` 场景配置 | `/firmware.bin` 固件本体 |
| `/wifi_config.txt` WiFi 凭据 | `/plugins/` 编译期插件元数据 |
| `/error_log.txt` 错误日志 | |

关键判断：**`/device_id.txt` 不能删**。它由服务端注册时下发，
删掉等于让设备「换一个身份」—— 后台那条设备记录会变成孤儿，
重新注册还会产生重复设备。恢复出厂不该改变设备身份。

删除失败不阻断重启（配置已回默认，属可接受状态），仅在串口日志中记录数量。


---

### M-06 20+ 处 blocking delay —— 已逐点核查：均不在主循环热路径

> **状态：已核查完成（2026-12-22）**
>
> 逐点查看调用上下文后结论：**没有一处位于 `loop()` 主循环或事件回调的热路径上**，
> 全部为「一次性初始化 / 重试退避 / 必要等待」三类，`delay()` 在 ESP32 上内部
> 调用 `vTaskDelay`（让出 CPU，WiFi 协议栈照常运行），在 ESP8266 上调用 `yield()`，
> 不会造成 WiFi 断连或按钮无响应。不改代码。

**21 个调用点实测清点（`temp/_scan_delay.py`）**

| 位置 | 上下文 | 判定 |
|---|---|---|
| `main.cpp:1493` / `1506` | 长按关机确认等待循环（`while millis()<500/3000 { delay(10) }`） | 非热路径：一次性用户交互，且之后立刻 `platformDeepSleep` |
| `main.cpp:1824` | `setup()` 里 `Serial.begin` 后 `delay(500)` | 非热路径：仅启动执行一次 |
| `api_manager.cpp:223` / `234` / `273` / `281` | HTTP 请求失败重试循环 `delay(retryDelay)` | 非缺陷：重试退避本就需要等待，且 `delay(retryDelay)` 会喂狗、让出 CPU |
| `wifi_manager.cpp:164` | `WiFi.status()!=WL_CONNECTED` 等待循环内 `delay(10)`（每 500ms 用 10ms 轮询一次） | 非缺陷：已主动把 500ms 阻塞缩成 10ms 轮询 |
| `time_manager.cpp:251` | NTP 同步等待循环 `delay(10)` | 非缺陷：NTP 必须等网络响应 |
| `error_handling.cpp:508` | 错误恢复 → 1s 等待后 `platformReset()` | 非缺陷：恢复路径一次性执行 |
| `platform_abstraction.cpp:445` / `447` | `platformDelay()` 函数体本身 | 非缺陷：这是抽象层 API 实现 |
| `audio_manager.cpp:327` | 报警音播放等待循环（循环内先调 `audioDriver->loop()`） | 非缺陷：播放期间必须驱动音频 loop，`delay(100)` 是帧间隔 |
| `storage_manager.cpp:33` | ESP8266 `StorageLockGuard` 自旋锁 `while(lockFlag) delay(1)` | 非热路径：锁只在 storage 读写瞬间持有；ESP8266 `delay()` 内部 `yield()` 不会锁死 |
| `base_mq_sensor_driver.h:135` | `init()` 预热期 10×5ms 采样（共 50ms） | 非热路径：仅 `init()` 时一次 |
| `base_mq_sensor_driver.h:206` | `calibrate()` 内 50×100ms 平均采样（5 秒） | **死代码**：`calibrate()` 全工程无调用点 |
| `base_mq_sensor_driver.h:260` | `matchHardware()` 内 10×100ms × 6 引脚（最长 6 秒） | 非热路径：硬件检测仅 `init()` 时调用一次 |
| `i2c_probe_guard.h:43` | 首次 `Wire.begin()` 后 `delay(6)` | 非热路径：静态标志保证只执行一次 |
| `display_manager_image.cpp:181` | GIF 帧延迟循环 `delay(1)` | 非缺陷：按 GIF 帧延迟显示，`millis()` 轮询 |
| `image_decoder.cpp:232` | 同上 | 非缺陷：同上 |

**结论**：无一处需要改动。原「20 处阻塞 WiFi」为静态扫描计数初判，逐点核对后不成立；
已在本文档 `四、问题总览` 中把该项标为已核查。

---

## 四、已排查且**未发现**问题的项（避免重复排查）

| 类别 | 结果 |
|---|---|
| SQL 注入 | ✅ 全部使用参数化查询，0 处拼接 |
| 密码明文存储 | ✅ 使用 `password_hash` 字段 + hash 函数 |
| 弱哈希（md5/sha1） | ✅ 0 处 |
| XSS（服务端 echo） | ✅ 4 处均为 JSON/日志输出，非 HTML 渲染 |
| 固件 strcpy/strcat/sprintf 溢出 | ✅ 4 处 sprintf 缓冲区均足够（65/17/11/32） |
| 固件 new[] / delete[] 配对 | ✅ 无泄漏 |
| 固件 strncpy 未终止 | ✅ 0 处 |
| 固件空 catch 块 | ✅ 0 处 |
| 路由遮蔽（通配吞具体路径） | ✅ 118 条路由 0 遮蔽 |
| 前端表单无处理器 | ✅ 8 个「疑似」页面经逐一核实均有 `click`/`submit` 绑定 |
| 网关任意方法调用 | ✅ 显式白名单，仅 11 条 GET |
| 固件↔后台接口契约 | ✅ `/api/device`、`/api/message`、`/api/message/{id}/unread` 均匹配 |
| 未使用头文件 | ✅ 0 个（所有 .h 均被 include） |

---

## 五、问题总览（按严重度排序）

| ID | 问题 | 严重度 | 影响面 | 修复成本 |
|---|---|---|---|---|
| S-01 | `.env` 明文密码进公开仓库 | 🔴 严重 | 安全 | 低（+ git 历史清理中等） |
| S-02 | `API_SECRET` 空值 | 🔴 严重 | 认证 | 低 |
| S-03 | 数据库/缓存被 git 追踪 | 🔴 严重 | 数据泄露 | 低 |
| S-04 | schema 落后，旧库升级报错 | 🔴 严重 | 功能不可用 | 低 |
| H-01 | PluginManager 同名双实现 | 🟠 高 | 编译隐患 | 中 |
| H-02 | lib_deps 三处重复 | 🟠 高 | 可维护性 | 低 |
| H-03 | 平台版本未锁定 | 🟠 高 | 构建可重现 | 低 |
| H-04 | 网关默认放行 | 🟠 高 | 潜在越权 | 低 |
| H-05 | JWT 密钥硬编码 | 🟠 高 | 认证伪造 | 低 |
| M-01 | 墨水屏消息全屏闪烁 | 🟡 中 | 体验 | 中 |
| M-02 | 两大文件过大 | 🟡 中 | 可维护性 | ✅ 已拆分（display 4 文件 / web 3 文件） |
| M-03 | 35 个假开关宏 | 🟡 中 | 配置误导 + Flash | 中 |
| M-04 | `.env` 与 `.env.example` 不一致 | 🟡 中 | 部署 | ✅ 已核实：仅运行时注入项差异，无需改 |
| M-05 | 设备面板与后台双入口 | 🟡 中 | 架构 | 高（需决策）→ 已部分修复 |
| M-06 | 20 处 blocking delay | 🟡 中 | 稳定性 | 已核查：均不在热路径，不改 |

```
P0（立即，安全）
  S-01 .env 明文密码 + git 历史清理
  S-02 API_SECRET 空值
  S-03 数据库/缓存从 git 移除
  S-04 schema 补列

P1（本周）
  H-01 PluginManager 双实现合并
  H-02 lib_deps 去重上提
  H-03 平台版本锁定
  H-04 网关改默认拒绝
  H-05 JWT 密钥环境变量化

P2（迭代）
  M-01 墨水屏局部刷新
  M-02 大文件拆分  ✅ 已完成（display 4 文件 / web_server 3 文件）
  M-03 传感器宏清理（35 个假开关）
  M-04 配置项对齐  ✅ 已核实（仅运行时注入项差异）
  M-05 设备面板与后台职责边界（需产品决策）
  M-06 blocking delay 热路径核查  ✅ 已核查（均非热路径）
```

---

## 附：审阅脚本

| 脚本 | 用途 |
|---|---|
| `temp/audit_php.py` | PHP 安全审计（SQLi/XSS/密码/鉴权） |
| `temp/audit_firmware.py` | 固件不安全函数扫描 |
| `temp/audit_mem.py` | 内存泄漏与边界检查 |
| `temp/audit_stubs.py` | 空实现与 TODO 标记 |
| `temp/check_shadow.py` | 路由遮蔽检测 |
| `temp/check_schema.py` | 代码 DDL vs 数据库实际 schema 比对 |
| `temp/verify_bindings.py` | 前端事件绑定验证 |
| `temp/check_db.py` | 数据库内容只读盘点 |

所有脚本可重复运行，作为回归测试基线。
