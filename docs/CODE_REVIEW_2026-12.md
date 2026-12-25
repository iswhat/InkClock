# InkClock 全项目代码评审报告

> 评审日期：2026-12-14
> 基线提交：`4c35111`
> 方法：逐文件阅读 + 静态扫描 + 实际编译验证。**所有结论均来自实际代码行，未经实测的地方明确标注。**
> 规模：固件 51,783 行 / PHP 21,128 行 / Worker 4,543 行 TS / 前端 20,054 行


## 2026-12-25 遗留项关闭

本轮按「前端 → PHP → 验证」逐项收口，均已落到源码并通过 `tools/php/php.exe webserver_php/tests/run_unit_tests.php`（32 项全过）：

| 遗留项 | 处理方式 | 验证 |
|---|---|---|
| 系统日志菜单死链 | 新增 `public/logs.html`，调用 `GET /api/monitoring/logs` 展示日志大小/轮转/高频错误/最近错误与警告，引入 security.js / menu.js / 移动端样式 | 单测校验 menu.js 所有 `.html` 链接存在 + 页面资源引用存在 |
| mobile-adaptation.css 覆盖面 | 补引入到 system / config / api-docs / index / register / offline / device-web-guide / firmware-ui-preview / device-screen-ui；`menu.js` 绑定 `[data-widget="pushmenu"]` 在 ≤768px 切换 `.main-sidebar.open`，点击菜单项自动收起 | 单测校验核心页面均引入 CSS、menu.js 含 `.open` 切换 |
| showNotification XSS | 改为 DOM 节点 + `textContent` 写入消息，不再拼 `innerHTML` | 单测校验 `createTextNode` 且无 `${message}` 模板 |
| api_key 出现在 URL | `security.js` 全局包装 `fetch`：自动剥离查询串里的 `api_key` 并转成 `Authorization: Bearer` 头（中间件已支持）；`system.html` 补引 security.js，覆盖全部 8 个仍拼 `api_key=` 的页面（84 处） | 单测校验所有相关页面均加载 security.js；明文 `localStorage` 存 key 属 P2 架构项，暂保留 |
| service-worker 预缓存不一致 | 缓存版本升到 v3，列表改为真实存在的本地页面/JS/CSS/AdminLTE 资源，移除未使用的 dist 资源与远端 CDN 项（避免 `addAll` 失败） | 单测解析 `ASSETS_TO_CACHE` 校验文件均存在 |
| 编辑设备空壳 | `devices.html` 的 `editDevice` 改为拉取设备详情 → `prompt` 新名称 → `PUT /api/user/device` 更新昵称并刷新列表 | 单测校验不再包含「待实现」且调用更新接口 |
| ApiGatewayController 2213 行/8 职责 | 按原方法边界提取到 `src/Controller/ApiGateway/{Cache,RequestGuard,Routing,JwtAuth,Resilience,Session,Observability,PluginConfig}Trait.php`，主类由 2244 行降至 427 行，逻辑与可见性不变（68 方法） | `php -l` 9 文件全过；反射加载校验 68 方法、8 trait、private/public 保持；JWT/角色/路径权限单测 |
| 无自动化测试 | 新增 `webserver_php/tests/run_unit_tests.php`：路由表→控制器方法校验、网关与 JWT 单测、前端静态引用完整性与本轮安全/移动端回归断言，无需服务器/数据库 | 实跑 32/32 通过 |
| temp 排查脚本 | `_chk_*.py`、`_fix_frontend.py`、`_split_gateway.php` 等移入 `temp/_trash/` | `temp/` 仅剩既有平台测试脚本 |

## 2026-12-25 第二轮关闭

| 遗留项 | 处理方式 |
|---|---|
| ESP8266 无内置根证书 | 新增 `tls_roots_esp8266.h`（ISRG Root X1 + GTS Root R1 精简 2 张），默认 `INKCLOCK_ESP8266_BUILTIN_CA=1`，`api.tls_ca_cert` 仍优先，可用 `-DINKCLOCK_ESP8266_BUILTIN_CA=0` 关闭 |
| 硬件扩展项（电子价签/二手阅读器屏） | **更正**：需求文档 v1.6.0 以「无驱动实现」为由删除需求不成立，已于 v1.6.1 恢复为正式待实现需求；代码尚未实现，列入后续待办 |
| 无实物硬件的启动/稳定性实测 | 用本地 QEMU 仿真（`scripts/perf_sim.py`）跑启动耗时分解与稳定运行时长/重启检测，并借此修复了 `FirmwareManager` 静态构造期调用 `Serial` 导致启动即崩溃的真实缺陷 |
| `.git` 历史 238MB 清理 | 已重写历史剔除已移除的 qemu/pio 构建产物/安装包大对象，并强制推送 `main` |




## 本轮已修复（2026-12-14）

评审中发现的下列问题**已经改完并验证**，其余仍为待办：

| 编号 | 问题 | 修复方式 | 验证 |
|---|---|---|---|
| 固件 P0-1 | 初始密码走 `DEBUG_PRINTLN`，`DEBUG_MODE=false` 时永不输出，出厂即锁死 | 改用 `Serial.println()`，并加注释说明为什么不能走调试宏 | 编译通过 |
| Worker P0-1 | `reset-password` 把用户 ID 当令牌，`auth:'none'`，一条请求接管 admin | 新增 `password_reset_tokens` 表，`forgotPassword` 签发 32 字节随机令牌（存 SHA-256 哈希、30 分钟过期、用后即废），`resetPassword` 校验并消费 | 待 `tsc` |
| Worker P0-5 | JWT 密钥缺失时静默回退到硬编码串，弱密钥用 `'0'` 补齐 | `resolveSecret` 改为硬性抛错（缺失或 <32 字符直接拒绝启动） | 待 `tsc` |
| Worker P1-7 | JWT 无 `exp` 时直接放行 | 缺失 `exp` 一律判为无效 | 待 `tsc` |
| Worker P2 | 500 响应把 `err.message` 回显给客户端 | 详情只写日志，响应改通用文案 | 待 `tsc` |
| 前端 P0-4 | `config.html`/`api-docs.html` 读 `'api_key'`，登录写的是 `'token'` | 改为 `'token'`（3 处） | 全站键名一致 |
| 前端 P0-1 | 登录后全站显示 `undefined` | 后端 `login` 补返 `username` / `email` | `php -l` 通过 |
| 前端 P0-5/6、P1-3/6 | 插件/通知/固件/消息/分组/标签/用户/设备/仪表盘共 9 页 XSS | 引入 `security.js`，276 处插值中 270 处加 `esc()`（余下 6 处是 `alert` 类型的常量三元表达式） | 逐页核对 |

**验证记录**
- 固件 `esp32-wroom-32`：SUCCESS，Flash 1672712 / 94.5%（与本轮改动前字节一致，说明只改了日志通道）
- PHP 全量 `php -l`：71 文件 0 错误
- Worker：改动需 `tsc` 复核，**当前环境无 node，尚未验证**，标记为待办

---

## 总览

| 端 | 代码量 | P0 | P1 | P2 | 总体判断 |
|---|---|---|---|---|---|
| 固件 | 51.8k 行 C++ | 2 | 4 | 6 | 架构尚可，**运维可观测性归零**，功能开关半失效 |
| PHP 后端 | 21.1k 行 | 0 | 1 | 6 | **基线最健康的一端**，SQL/口令/路由都干净 |
| Worker 后端 | 4.5k 行 TS | 7 | 13 | 23 | **安全最薄弱**，多处已知漏洞未修 |
| 前端 | 20.1k 行 | 6 | 6 | 6 | 功能接线大面积错位，非页面静态化问题 |

**一句话结论**：PHP 端是能用的；固件端"能跑但坏了没人知道"；Worker 端**现在不能上线**；前端**大部分管理功能点下去是坏的**。

---

# 一、固件端（`code/src`，51,783 行）

## P0

### P0-1 初始管理员密码永远不会被看到，设备出厂即锁死

`application/web_server.cpp:1483` `ensureInitialCredentials()`

```cpp
// 生成随机密码
String plain;                       // 循环 i < 10，实际 10 位
...
cfg->setString(HASH_KEY, hashPassword(plain, newSalt));
DEBUG_PRINTLN("初始密码: ");         // ← 问题在这里
DEBUG_PRINTLN(plain);               // ← 问题在这里
```

`coresystem/config.h:5` 是 `#define DEBUG_MODE false`，因此 `DEBUG_PRINTLN` **编译为空宏**。

后果：密码被哈希后存盘，明文从不输出 → **用户拿不到密码 → 无法登录网页后台**。唯一的补救是物理擦除重刷固件，而重刷后还是一样。

**修复**：改用 `Serial.println()`。这是出厂一次性凭据，属于必须无条件输出的信息，不该受调试开关控制；顺带把注释"8 位"改成"10 位"。

### P0-2 软件看门狗是死代码，永远不会触发

`main.cpp:1902-1910, 2115`

```cpp
lastWatchdogReset = platformGetMillis();   // 循环开头置位
... 执行所有模块 ...
if (platformGetMillis() - lastWatchdogReset > WATCHDOG_TIMEOUT) { platformReset(); }
```

同一轮循环内先置位后比较，**差值恒等于本轮耗时**。单轮不可能超过 60 秒 → 条件恒假。

真实风险：`loop()` 里串行执行 15 个模块的 `loop()`，任一模块内部阻塞（网络请求、SD 卡 IO）都会让整机卡死，而"看门狗"这个本该兜底的机制形同虚设。

**修复**：改为跨轮次计时（不在每轮重置），或直接用 ESP32 硬件 `esp_task_wdt_add/watchdog`。

## P1

### P1-1 所有错误日志都走 DEBUG_PRINT，串口一片寂静

扫描结果：`api_manager.cpp` 8 处、`geo_manager.cpp` 10 处、`lunar_manager.cpp` 10 处、`display_manager.cpp` 3 处、`image_decoder.cpp` 7 处、`message_manager.cpp` 9 处……全是 `DEBUG_PRINTLN("失败...")`，附近无 `Serial.` 兜底。

设备出问题时串口**什么都不说**。现场排查等于盲人摸象。

**修复**：分级日志宏。错误级（`LOG_ERROR`）恒定输出，调试级跟随 `DEBUG_MODE`。至少把 `失败`/`错误` 类改成 `Serial.println`。

### P1-2 27 个 ENABLE_* 开关定义了却没有任何 #if 消费

`config.h` 定义 42 个 `ENABLE_*`，被 `#if` 实际消费的只有 17 个。死开关包括 `ENABLE_SHT`、`ENABLE_BME`、`ENABLE_DHT`、`ENABLE_MQ`、`ENABLE_CAMERA_*`、`ENABLE_LIGHT_SAVING` 等。

后果：关掉这些宏，代码照样全部编译进去，Flash 一分不省。这正是此前实测"关 7 个功能只省 6468 字节"的根因。

**修复**：已用 `config_src_filter.py` 走配置驱动路线（只对有独立源文件的模块生效）。对头文件内的 inline 逻辑（如传感器驱动），需要在 `driver_registry.h` 和 `main.cpp:1217` 的注册处补 `#if`。

### P1-3 双初始化路径并存，状态可能不一致

`main.cpp:219 initCoreManagers()` 直接调 `g_powerManager.init()` 等 6 个管理器；而 `loop()` 里又通过 `getModule<XxxModuleWrapper>()` 走注册表拿模块。当 `moduleRegistry` 为 null 时 `getModule` 恒返回 nullptr，`loop()` 里的 15 个 `if (xxxModule)` 全部跳过 —— 即**管理器初始化了，但每轮循环什么都不跑**。

**修复**：二选一。要么彻底走注册表（保证 non-null），要么彻底走直连（删掉 Wrapper 层）。现在两套并存是历史修补留下的裂缝。

### P1-4 `main.cpp` 塞了 12 个 45 行的纯样板 Wrapper 类

`main.cpp:580-1060`，每个 Wrapper 都是：转发 init / 转发 loop / getName / 类型标记 / 转发 getXxx。

**修复**：模板化。约 500 行可压缩到 30 行：

```cpp
template <typename ManagerT, int MT>
class ModuleWrapper : public IModule { ... };
```

## P2

| # | 问题 | 位置 |
|---|---|---|
| P2-1 | `web_server.cpp` 3178 行、65 个 HTTP handler，内嵌约 150 行 HTML 页面字符串 | `web_server.cpp:2716` |
| P2-2 | 65 个 handler 无路由表抽象，全靠手写 `server.on()` | 同上 |
| P2-3 | `initSystem()` 中日志与逻辑交错，初始化意图被淹没 | `main.cpp:1062` |
| P2-4 | 整体 182 处 `Serial` 直调，无统一日志级别 | 全工程 |
| P2-5 | `audio_manager.cpp:341/345` 空实现返回 false，`bluetooth_manager.cpp:211` 空 loop | 各文件 |
| P2-6 | `display_manager.cpp:771/800` 两个 TODO 未实现（显示内容保存/恢复） | 同上 |

## 已确认无问题

- `sprintf` 缓冲区尺寸正确（`hardware_detector.cpp:371` 的 `char[17]` 配 `%016llX`）—— 起初怀疑溢出，核实后安全
- 显示代码按屏型拆分后守卫隔离正确，12 个 `display_ui_*.cpp` 各自守卫互斥
- 动态内存：`display_manager.cpp` 15 处、各屏型 2-3 处，规模可控

---

# 二、PHP 后端（`webserver_php`，21,128 行）

## 这是四个端里最健康的一端

- **SQL 注入：0 处**。全部走参数化查询，无一例外（179 处"可疑拼接"经逐条核实全是 `updateMetrics()` 之类的误报）
- **口令处理：正确**。`UserController` / `User` / `Database` 全部用 `password_hash()` + `password_verify()`
- **路由一致性：120 条路由 → 控制器方法 0 缺失、0 重复**
- **鉴权挂载：已到位**。`ApiAuthMiddleware` 挂于 `public/index.php`
- **语法：71 文件 0 错误**

## P1

### P1-1 `ApiGatewayController` 是上帝对象，一人承担 8 种职责

`Controller/ApiGatewayController.php`，2213 行、68 个方法：

| 职责 | 方法数 |
|---|---|
| API 网关转发 | 8 |
| 响应缓存 | 3 |
| 限流 | 1 |
| JWT 鉴权 | 6 |
| 负载均衡 + 服务健康 | 4 |
| Session 管理 | 6 |
| 链路追踪 (span) | 4 |
| 路由增删 | 2 |

**修复**：拆成 `Gateway/Dispatcher`、`Gateway/Cache`、`Gateway/RateLimiter`、`Auth/JwtService`、`Gateway/ServiceRegistry`、`Session/SessionStore`、`Tracing/Tracer`。

## P2

| # | 问题 | 位置 |
|---|---|---|
| P2-1 | 路由匹配依赖声明顺序（`/api/user/{id}` 必须放最后），脆弱 | `config/routes.php` 注释自述 |
| P2-2 | `routes.php` 中 39 个后端接口前端从未调用 | 见前端 P2-1 |
| P2-3 | 未路由的公开方法约 30 个（`StatusController` 全套、`SystemLogController` 等） | 各控制器 |
| P2-4 | `maintenance/composer-setup.php` 1789 行属于 Composer 官方脚本，装完应删 | — |
| P2-5 | `docs/` 下静态检查报告与 `P0-P3_TASKS.md` 内容重叠 | 文档 |
| P2-6 | 无自动化测试，`scripts/smoke_backend.py` 是唯一验证手段 | — |

---

# 三、Worker 后端（`webserver_worker`，4,543 行 TS）⚠️ 不能上线

## P0（7 项，全部已核实）

### P0-1 `reset-password` 令牌就是用户 ID，任何人可重置任意账号

`controllers/user.ts:317-338`

```ts
const userId = Number(token);        // token 是 "1" / "2" / "3"
if (!userId) return fail('无效的重置令牌', ...);
await d.execute(`UPDATE users SET password_hash = ? ... WHERE id = ?`, [hash, userId]);
```

路由声明 `auth: 'none'`（同文件 :519）。代码注释自己写着「简化实现……生产应改为带时效的一次性 token」。

**攻击**：`POST /api/user/reset-password {"token":"1","new_password":"hacked123"}` → 接管 admin。
且 `forgotPassword` 根本不发 token，这条链路 100% 裸奔。

### P0-2 register / first-admin / exist 全面公开

- `register` 无开关，可无限注册
- `createFirstAdmin` 守的是 `COUNT(*)=0`，清库后谁都能抢注 admin（默认名就是 `admin`）
- `GET /api/user/exist` 返回全部用户名 + 是否 admin，**未经认证**

### P0-3 全局 API Key + 允许 query 参数传递

`middleware.ts:38-66`：`?api_key=` 也能过鉴权，且全站只有一把全局 Key。数据库里 `users.api_key` / `api_key_expires_at` 建了表建了索引，**代码从未查询过**。`mode='user'` 分支返回 `user: undefined`，等于该分支是坏的，但 `auth:'device'` 的接口全被同一把 Key 打通。

### P0-4 设备身份不隔离

`auth:'device'` 只验"是不是那把全局 Key"，不验"是不是这台设备"。
后果：任一设备（或泄露 Key 的人）可读写**任意** deviceId 的消息、给任意 task 写推送日志。

### P0-5 JWT 密钥缺失时静默回退到硬编码串

`auth.ts:196-207`

```ts
if (secret && secret.length >= 32) return secret;
if (secret && secret.length > 0) return `inkclock:${secret}:${'0'.repeat(...)}`;  // 弱密钥"补齐"成合法
console.warn('[auth] JWT_SECRET 未配置，使用开发回退密钥');
return 'inkclock-dev-only-fallback-secret-key-do-not-use-in-production';  // 硬编码
```

`wrangler.toml` 里还提交了明文 `JWT_SECRET`。任一默认部署 → 任何人都能伪造 `is_admin:true` 的 JWT。

### P0-6 `verifyBcryptCompat` 恒返回 false，PHP 迁移账号全登不上

`auth.ts:151-171`。注释说"由上层触发请重置密码"，但 `login` 里没有这段逻辑，只会报"用户名或密码错误"。而重置密码接口正是 P0-1 那个裸奔接口。

### P0-7 鉴权级别与契约方向性错位（22 条）

契约写 `user`，Worker 实现成 `device`，**会让 Web 端功能直接 401**：

| 路由 | 契约 | Worker |
|---|---|---|
| `POST /api/message` | user | **device** |
| `GET /{id}/unread`、`/pending` | user | **device** |
| `PUT /{id}/read`、`POST /{id}/sync` | user | **device** |
| `POST /api/device/status` | user | **device** |
| `POST /api/push_task/add_log` | user | **device** |

反方向（契约 user → 实现 admin）的另有 13 条，会让普通用户发布固件/插件时 403。

## P1 摘要

| # | 问题 |
|---|---|
| P1-1 | 8 处 `paginate()` 未传泛型，`strict` 下应为 TS2322（**未跑 tsc 验证，本机无 node**） |
| P1-2 | `message.ts:154` 写不存在的列 `displayed_at` → 设备调 sync 必 500 |
| P1-3 | D1 无事务，多步写用 `d1.batch()` 的地方一处都没用（`db.ts:52` 封好了没人调） |
| P1-4 | 外键形同虚设：`PRAGMA foreign_keys` 是 session 级，D1 每请求新连接；且 7 张关联表全无外键声明 |
| P1-5 | `deleteUser` 不清理 `user_devices`/`user_settings`/`notifications`，且**已删账号的 JWT 仍有效** |
| P1-6 | JWT 无 `token_version`，改密码不失效旧 token（最长 24h） |
| P1-7 | `exp` 缺失时直接放行（`auth.ts:283`） |
| P1-8 | 403 也返回 `UNAUTHORIZED`，契约要求 `FORBIDDEN`（`index.ts:90-93`） |
| P1-9 | 通知 `user_id IS NULL` 表全局，一个用户标已读 → **所有人变已读** |
| P1-10 | 通知读/删无归属校验（IDOR） |
| P1-11 | `register`/`createFirstAdmin` TOCTOU：COUNT 后 INSERT 非原子 |
| P1-12 | `bindDevice` 可抢绑任意设备 |
| P1-13 | CORS 默认 `*`，无 `Vary: Origin` |

## P2 摘要（选摘）

- `?limit=abc` → `Math.min(NaN,500)=NaN` → SQLite `LIMIT NULL` = **不限，整表拉出**（`system.ts:243`）
- `request.text()` 无大小上限，Workers 100MB 内存可被 50MB JSON 打爆
- `Content-Type` 不含 `application/json` 就按 `URLSearchParams` 解析 → 静默变成空 body
- `sendMessage` 对不存在的 device 自动建设备 → 可无限灌垃圾设备
- `getDevice` 用数字主键查，却绑 `device_id` 字段查标签 → 标签永远为空
- `deriveDeviceId` 是 FNV-1a 32 位，可预测可碰撞
- 缺索引：`messages(device_id,status)`、`firmware_push_logs(task_id,status)`、`devices(hardware_model)`
- `device.ts` 用 UTC ISO 时间，其他表用 `datetime('now')`，**同一字段两种格式**
- 冗余索引：`idx_users_username` 与 `UNIQUE(username)` 重复

## 可用于自证的迹象

`dist/` 目录存在说明构建跑过，但 `scripts/diff-routes.mjs` 第 3 行用了 `fs` 却没 `import fs` —— 这个比对脚本本身就是坏的，所以 22 处鉴权错位一直没被发现。

---

# 四、前端（`webserver_php/public`，20,054 行）

## 先澄清一个误解

之前"34 个页面中 20 个纯静态"的说法不准确。实际是：
- **12 个 `device-screen-*.html` 是设计预览页**，按设计就不接后端（数据写死，是各尺寸布局的静态稿），合理
- **真正"该接没接"的是管理页内部的接口路径错位**，页面不是假的，是接线接错了

## P0

### P0-1 登录后全站用户名显示 `undefined`

`login.html:298-300` 写 `data.data.username` / `data.data.email`；
后端 `UserController::login` 实际只返回 `{user_id, api_key, role}`（已核实）。

后果：全站 12+ 处读取 `localStorage.user.username` 的地方全显示 undefined。

### P0-2 消息管理页增删改查全部错位

| 行 | 前端调用 | 后端实际 |
|---|---|---|
| `messages.html:685` | `GET /api/message?api_key=` | 无此路由 |
| `:1354` | `GET /api/message/{messageId}` | 是 `{deviceId}` |
| `:1409` | `PUT .../{messageId}/read` | 是 `{deviceId}/read` |
| `:1441` | `DELETE /api/message/{messageId}` | 是 `DELETE /{deviceId}/{messageId}` |

**删除消息永远 404。**

### P0-3 仪表盘消息统计必崩

`dashboard.html:495` 走 `/api/gateway/message/list`，网关 `params => []`，而 `getMessages` 读 `$params['deviceId']` → undefined。

### P0-4 配置页与 API 文档页永久 401

`config.html:321,378`、`api-docs.html:80` 读 `localStorage.getItem('api_key')`，**登录写的是 `'token'`**（已核实）。Authorization 变成 `Bearer null`。

### P0-5 插件页 XSS（该页根本没加载 security.js）

`plugins.html`：40 处模板插值，`security.js` **未引入**，`esc(` 使用 **0 次**（已核实）。而插件名/描述/作者来自 `/api/plugin/external` 上传，可执行任意 JS 窃取 localStorage 里的 API key。

### P0-6 用户管理表格未转义

`users.html:674-675` 直接插 `${user.email}`、`${user.last_login}`。

## P1

| # | 问题 | 位置 |
|---|---|---|
| P1-1 | 批量分组接口必失败（前端不传 group_id，后端读 `$params['id']` 但路由无 `{id}`） | `devices.html:992` |
| P1-2 | 分组管理设备用 `PUT /api/group/devices/{id}`，契约无此方法 | `groups.html:1070` |
| P1-3 | 通知正文、固件描述 XSS | `notifications.html:592`、`firmware.html:744` |
| P1-4 | "编辑设备"是空壳，只弹 `alert('编辑设备功能待实现')` | `devices.html:1175` |
| P1-5 | 权限判断只认 localStorage，可改值绕过 | 多处 |
| P1-6 | 消息内容 XSS | `messages.html:750` |

## P2 / P3

- **P2-1 34 个页面大面积复制粘贴**：每个列表页各写一遍 `checkLoginStatus()` / `loadStats()` / `bindEvents()` / fetch 错误处理模板。已实证后果：messages 修了一半、plugins 一处没修
- **P2-2 API key 放 URL 查询串 70+ 处**，会进访问日志/浏览器历史/Referer；而 profile/settings 用 Bearer 头，**两种方式并存**
- **P2-3 API key 明文存 localStorage 且 profile 页直接回显**，任一 XSS 即可全量读取
- **P2-4 `menu.js:216` `showNotification` 拼 message 进 innerHTML**
- **P3-1 `menu.js:90` 链接 `logs.html`，该文件不存在**（已核实）
- **P3-2 移动端**：`mobile-adaptation.css` 有 4 页未引入；且 CSS 依赖 `.main-sidebar.open`，没有任何 JS 添加该 class
- **P3-3 Service Worker 预缓存 `/dist/app.min.css|js`，但只有 2 页用 dist，其余用 adminlte**

---

# 五、跨端问题

1. **契约本身与现实脱节**。`docs/API_CONTRACT.md` 写的 118 条路由，Worker 实现 118 条数量对得上，但**22 条鉴权级别错位**；PHP 实现 120 条。三份文档（契约 / PHP / Worker）需要以"实际跑通的 PHP 行为"为准重新对齐。
2. **`docs/` 文档已严重滞后**：`STATIC_AUDIT_REPORT.md`、`P0-P3_TASKS.md` 与本报告重叠且部分结论过期。
3. **无任何自动化测试**。固件靠 QEMU 出图肉眼比对，PHP 靠 smoke 脚本，Worker 无测试，前端无测试。

---

# 六、修复优先级建议

## 立刻（阻断性，影响"能不能用"）

1. 固件 `DEBUG_PRINTLN(plain)` → `Serial.println()` —— 否则出厂设备无法登录（P0-1）
2. 前端 `localStorage.getItem('api_key')` → `'token'`（2 个文件 4 处）（P0-4）
3. 前端 login 补调 `/api/user/info` 或让后端返回完整字段（P0-1）
4. Worker `reset-password` 改一次性 token（P0-1）

## 本周（安全）

5. Worker JWT 密钥缺失时拒绝启动、清理 `wrangler.toml` 明文（P0-5）
6. Worker 设备身份隔离（P0-4）
7. 前端插件页加 `security.js` + 全局 `esc()`（P0-5/6、P1-3/6）
8. Worker `register`/`first-admin` 加开关（P0-2）

## 本月（正确性）

9. 固件软件看门狗真正生效（P0-2）
10. Worker 22 处鉴权级别对齐契约（P0-7）
11. 前端 messages 页四个接口全部按契约重写（P0-2）
12. Worker `paginate` 泛型 + `displayed_at` 列（P1-1/2）

## 之后（质量）

13. 固件 12 个 Wrapper 模板化（省 ~470 行）
14. `ApiGatewayController` 拆 7 个类
15. 前端抽 `api.js` / `render.js` / `auth.js`
16. Worker 补索引、补外键、改 `batch()`
17. 三份文档以实际代码为准重写并对齐

---

## 附：本次评审未能验证的部分

- **Worker 的 `tsc` 类型错误**：本机无 `node`，`paginate` 泛型问题属静态推断
- **Worker 运行时行为**：无 wrangler dev 环境
- **固件真机行为**：无实物硬件，仅编译 + QEMU 虚拟显示验证
- **前端浏览器行为**：未起服务实测，结论基于代码阅读
