# InkClock Worker 后端（方案 A）

Cloudflare Workers + D1 上的完整独立后端，覆盖 PHP 后台全部 **118 条路由**，
接口契约与原 `webserver_php/` 完全一致，前端与固件无需改造。

> **在项目中的定位**：本目录是 InkClock 中间服务端的**运行时 B**。
> 项目支持多套中间服务端运行时（PHP / Worker，未来可扩展 Node、Bun 等），
> 共用同一份路由契约，按服务器环境选择部署。
> 运行时选型与对比见 [../docs/BACKEND_OPTIONS.md](../docs/BACKEND_OPTIONS.md)，
> 路由契约见 [../docs/API_CONTRACT.md](../docs/API_CONTRACT.md)。

## 现状

| 项目 | 状态 |
|------|------|
| 路由覆盖 | 118 / 118（逐条与 PHP `config/routes.php` 比对，零缺失零多余） |
| 数据表 | 17 / 17（严格对齐 `Database.php` 的建表语句） |
| 端到端测试 | 37 项全部通过 |
| 打包体积 | 130.27 KiB（gzip 24.64 KiB） |
| TypeScript | `tsc --noEmit` 零错误 |

## 目录结构

```
webserver_worker/
├── schema.sql              # 17 张表 + 索引，39 条 DDL
├── wrangler.toml           # Worker 配置、D1 绑定、路由
├── src/
│   ├── index.ts            # 入口：路由汇总与请求分发
│   ├── types.ts            # 类型定义
│   ├── router.ts           # 路由匹配（具体优先于通配）
│   ├── middleware.ts       # 鉴权（none / device / user / admin）
│   ├── auth.ts             # 密码哈希（PBKDF2）+ JWT HS256
│   ├── db.ts               # D1 数据访问封装
│   ├── response.ts         # 统一响应信封与分页
│   └── controllers/
│       ├── user.ts         # 25 条
│       ├── system.ts       # 20 条（System/Config/Monitoring/Health/Status/Gateway）
│       ├── plugin.ts       # 14 条
│       ├── notification.ts # 11 条
│       ├── tag.ts          # 11 条
│       ├── group.ts        # 10 条
│       ├── firmware.ts     #  8 条
│       ├── message.ts      #  7 条
│       ├── pushTask.ts     #  7 条
│       └── device.ts       #  5 条
└── scripts/
    ├── run-tests.mjs       # 一体化端到端测试
    ├── count-routes.mjs    # 路由计数
    └── diff-routes.mjs     # 与 PHP 路由逐条比对
```

## 与 PHP 版本的关键差异

| 项目 | PHP 版 | Worker 版 |
|------|--------|-----------|
| 密码哈希 | `password_hash()` = bcrypt | PBKDF2-HMAC-SHA256（Workers 无原生 bcrypt） |
| 会话 | PHP Session | JWT（HS256，24 小时） |
| 数据库 | SQLite 文件 | Cloudflare D1 |
| 文件上传 | 落地 `uploads/` | 仅存元数据，固件由设备按 URL 拉取 |
| 数据库备份 | 拷贝 .db 文件 | 返回逻辑快照 + `wrangler d1 export` 指引 |
| 系统重启 | 真实操作 | Worker 无进程概念，仅记录日志 |

**迁移注意**：PHP 生成的 bcrypt 哈希无法在 Worker 内校验（`verifyPassword` 对 `$2y$` 前缀返回 `false`）。
从 PHP 迁移账号时，需让用户走一次「重置密码」流程，或预先批量重设。

## 本地开发

```bash
# 1. 安装依赖
npm install --registry=https://registry.npmmirror.com

# 2. 建库
npx wrangler d1 execute inkclock --local --file=./schema.sql

# 3. 启动
npx wrangler dev --port 8790 --local --ip 127.0.0.1
```

启动后访问 `http://127.0.0.1:8790/health` 应返回 `{"success":true,...}`。

### 运行测试

```bash
node scripts/run-tests.mjs
```

脚本会自动启动服务、等待就绪、跑完 37 项检查，然后关闭服务。

> **Windows 提示**：`wrangler dev` 依赖 stdin，如果进程被父 shell 回收会立即退出。
> `run-tests.mjs` 通过 `spawn` 保持 stdin 管道打开，可稳定运行。

## 部署

```bash
# 1. 创建远程 D1（仓库的 wrangler.toml 已填 InkClock 的 inkclock 库 ID；自建时替换）
npx wrangler d1 create inkclock
# 把返回的 database_id 填入 wrangler.toml

# 2. 初始化远程表结构
npx wrangler d1 execute inkclock --remote --file=./schema.sql

# 3. 注入密钥（不要写进 wrangler.toml）
npx wrangler secret put JWT_SECRET   # 建议 32 位以上随机串
npx wrangler secret put API_KEY      # 固件 X-API-Key
# 本地开发值写在 webserver_worker/.dev.vars（已 gitignore），wrangler dev 自动读取

# 4. 部署
npx wrangler deploy
```

### 域名前置条件

`wrangler.toml` 用 Worker 自定义域名把 `ic.eoeoo.com` 直接挂到 `inkclock-api`
（`[[routes]]` `pattern = "ic.eoeoo.com"` + `custom_domain = true`），部署时 Cloudflare
自动创建 DNS 记录与证书，无需手工建记录。

注意 `eoeoo.com` zone 有一条 `http_request_dynamic_redirect` 规则集「Wildcard redirect to Juling」
（规则 id `ee2501ea44fd435398f04d94c2a6c1f5`），会把除白名单外**所有子域** 301 到 `https://jl.uoouo.com/`，
且该规则在 Worker 之前执行。该规则表达式已追加 `http.host ne "ic.eoeoo.com"`，所以 `ic.eoeoo.com`
可以直接命中本 Worker；换域名时要把新主机名也加进例外，否则会收到 301 而不是 Worker 响应。

验证：`curl https://ic.eoeoo.com/api/health` →
`{"success":true,"data":{"status":"healthy","database":"ok",...}}`。

## 定时任务

`index.ts` 中的 `scheduled` 处理器负责：

- 清理 30 天前的系统日志
- 清理 90 天前已读消息
- 将超过 `DEVICE_ONLINE_THRESHOLD_SEC` 未上报的设备置为离线

需在 `wrangler.toml` 添加：

```toml
[triggers]
crons = ["*/10 * * * *"]
```

## 已知限制

1. **bcrypt 不兼容**：见上文迁移注意。
2. **文件上传**：插件与固件二进制不落 D1，仅存元信息。
3. **网关通配**：`/api/gateway/*` 的 4 条路由返回 404 `NOT_IMPLEMENTED`，与 PHP 版 36 个方法的差异已在 PHP 审阅报告中标注。
4. **限流**：未实现，如需请使用 Cloudflare Rate Limiting 规则。
