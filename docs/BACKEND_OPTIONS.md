# 中间服务端部署方案（Backend Deployment Options）

InkClock 的后端（管理后台 + 设备接入 API）不绑定单一运行时。
同一套 **118 条 HTTP 路由契约**已实现两种运行时，可按服务器环境选择部署。

> 核心约束：**接口契约完全一致**——前端页面与固件设备无需任何改动，只需切换 API 地址。

---

## 1. 两种运行时对比

| 维度 | PHP 版（`webserver_php/`） | Worker 版（`webserver_worker/`） |
|------|------------------------|------------------------|
| 运行时 | PHP 8.3 + SQLite3 | Cloudflare Workers + D1 |
| 路由数 | 118 | 118（逐条比对一致） |
| 数据表 | 17 | 17（同构 schema） |
| 硬件要求 | 需自有服务器 / VPS / 共享主机 | 无需服务器，全球边缘 |
| 运维成本 | 需维护 PHP 与数据库进程 | 平台托管，零运维 |
| 冷启动 | 无 | 约 5–15 ms |
| 成本模型 | 按服务器规格付费 | 免费额度内为 0，超出按请求计费 |
| 数据位置 | 自有 SQLite 文件，完全可控 | Cloudflare D1（SQLite 兼容） |
| 文件存储 | 本地 `uploads/` 目录 | 仅存元数据，文件由设备按 URL 拉取 |
| 密码哈希 | bcrypt（`password_hash`） | PBKDF2-HMAC-SHA256 |
| 会话机制 | PHP Session | JWT（HS256） |
| 离线可用 | 是（完全自托管） | 否（依赖 Cloudflare） |

---

## 2. 选择指引

### 选 PHP 版，当：

- **数据必须留在自己手里** —— 政企内网、合规审计、数据主权要求
- **需要完全离线或私有网络** —— 内网穿透、本地局域网部署
- **已有 PHP 主机或 VPS** —— 边际成本为零
- **需要上传固件 / 插件二进制** —— PHP 版可直接落地文件
- **需要长连接或 WebSocket** —— Worker 不适合长驻连接

### 选 Worker 版，当：

- **想零运维** —— 不碰服务器、不管进程、不管备份脚本
- **设备分散在全球** —— 边缘节点就近响应，延迟低
- **访问量波动大** —— 按请求弹性，空闲不花钱
- **只想做固件联调 / 演示** —— 几分钟即可上线
- **预算敏感** —— 免费额度足够小规模设备群长期使用

### 两者共存（推荐做法）

- 主数据与文件存储放 **PHP 版**
- Worker 版做**边缘缓存 / 只读查询 / 区域加速层**
- 两者共用同一份路由契约文档（`docs/API_CONTRACT.md`），由契约驱动同步

---

## 3. 切换方式

固件与前端都通过 API 基地址访问后端，切换只是改一个地址：

**固件**（`code/src/coresystem/config.h`）
```c
#define MANAGEMENT_API_BASE "https://your-server.example.com"
```

**前端**（各页面 fetch 基地址）
```js
const API_BASE = 'https://your-server.example.com';
```

无需改动任何业务代码——两种运行时返回的 JSON 结构、字段名、分页参数、错误码完全一致：

```json
{
  "success": true,
  "message": "success",
  "data": { "...": "..." },
  "timestamp": 1735689600
}
```

---

## 4. 契约一致性保障

为防止两套实现随时间漂移，仓库内置三个校验脚本：

| 脚本 | 作用 |
|------|------|
| `webserver_worker/scripts/diff-routes.mjs` | 逐条比对 PHP `routes.php` 与 Worker 路由表，输出差异 |
| `webserver_worker/scripts/count-routes.mjs` | 统计 Worker 侧路由数量 |
| `temp/precise_scan.py` | 扫描前端 fetch 调用与后台路由的匹配情况 |

建议把 `diff-routes.mjs` 接入 CI：路由数不等或存在差异时直接失败。

---

## 5. 已知差异（不可避免，需在文档中对齐）

| 项目 | PHP 版 | Worker 版 | 影响 |
|------|--------|-----------|------|
| bcrypt 哈希 | 可校验 | 不可校验（返回 false） | 跨运行时迁移账号需重置密码 |
| 文件上传 | 落地磁盘 | 仅存元数据 | Worker 版需外部对象存储配合 |
| 数据库备份 | 拷贝 `.db` | `wrangler d1 export` | 运维流程不同 |
| 系统重启 | 真实操作 | 仅记录日志 | Worker 无进程概念 |
| 定时任务 | cron + 脚本 | Workers Cron Triggers | 配置方式不同 |

这些差异都已写入各自的 README，不会影响正常请求路径。

---

## 6. 未来可扩展的运行时

路由契约与业务逻辑已经解耦（`types.ts` 中的 `Route` / `Handler` 抽象与运行时无关），
新增运行时的成本主要是数据访问层适配：

| 候选运行时 | 适配工作量 | 适用场景 |
|------------|-----------|----------|
| Node.js（Express/Fastify） | 低 —— 替换 `db.ts` 的 D1 适配为 better-sqlite3 | 自有 VPS，需要长连接 |
| Bun / Deno | 低 —— 同上 | 轻量自托管，启动快 |
| Python（FastAPI） | 中 —— 需重写控制器 | 团队以 Python 为主 |
| AWS Lambda + DynamoDB | 中 —— 数据访问层需重构 | 已有 AWS 生态 |

新增运行时应遵守两条规则：
1. 路由路径、方法、请求体字段、响应信封不得改变
2. 必须在 `docs/` 下补充该运行时的环境要求与已知差异

---

## 7. 目录约定

```
InkClock/
├── webserver_php/           # 运行时 A：PHP 8.3 + SQLite
├── webserver_worker/              # 运行时 B：Cloudflare Workers + D1
└── docs/
    ├── BACKEND_OPTIONS.md   # 本文档
    └── API_CONTRACT.md      # 路由契约（两种运行时共同遵循）
```
