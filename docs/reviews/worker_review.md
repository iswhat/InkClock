# Worker 后端（webserver_worker/）代码审阅报告

范围：`webserver_worker/src/**`、`schema.sql`、`wrangler.toml`、`scripts/*.mjs`，共 24 条，全部已处理。

## 已修复（要点）

| 编号 | 问题 | 处理 |
| --- | --- | --- |
| W-01 | JWT 校验不回库：用户被禁用/改密/删除后旧令牌仍有效 | `middleware.ts` 校验令牌后按 `sub` 回库核对 `status`、`password_version(pv)`；签发时写入 `pv = SHA-256(password_hash)` |
| W-02 | 设备 API Key 可从查询参数 `api_key` 传入（易落日志/Referer） | 仅接受 `X-API-Key` 请求头；查询参数通道删除，e2e 用例断言 401/403 |
| W-03 | 设备凭证访问网页接口失败时状态码语义不一致 | 统一 `user` / `admin` / `device` / `user_or_device` 四级，设备凭证访问 user/admin 接口返回 403 |
| W-04 | `register` 首个用户判定存在并发竞争 | 以 `SELECT COUNT(*)` + 唯一约束兜底，重复首管理员返回 409 |
| W-05 | `forgot-password` 在响应中回显重置令牌 | 仅当 `ALLOW_RESET_TOKEN_RESPONSE=true` 才回显；`wrangler.toml` 生产显式 `"false"` |
| W-06 | 刷新令牌未校验原令牌状态 | refresh 同样回库核对 `status` / `pv`，旧令牌立即失效 |
| W-07 | 绑定设备未校验归属 | 新增 `access.ts`（`canAccessDevice` 等），绑定/解绑/设备数据访问统一按归属校验 |
| W-08 | `pushTask` 参数未做整型化与上限、日志无归属校验 | `intParam` 校验 id；`device_ids` 去重且 ≤200；日志批量写入 ≤100，普通用户仅能操作自己设备 |
| W-09 | `pushTask` 状态字段可写任意字符串 | 白名单校验（任务：pending/running/completed/failed/cancelled；日志：pending/success/failed） |
| W-10 | CORS 来源仅预检与成功响应生效，`ok()/fail()` 默认头恒为 `*` | `response.ts` 增加 `configureCors()`，入口按 `env.CORS_ORIGIN` 全局配置 |
| W-11 | 路径参数 `decodeURIComponent` 遇畸形编码抛异常 → 500 | `router.ts` try/catch 回退原始串；入口再兜底返回 400 |
| W-12 | 404 响应回显原始请求路径 | 改为固定文案「接口不存在」 |
| W-13 | 节点/路由计数脚本正则漏计跨行定义（统计 42/118） | 放宽正则为 `method: 'X', pattern: '...'` 序列匹配，统计恢复 118 |
| W-14 | `hardware_selector.html` 已选列表用 `innerHTML` 拼接名称 | 改为 DOM API + `textContent` 构建 |
| W-15 | 移除一个组件会清空全部高亮，且与当前选择不同步 | `selectedComponents` 记录对应元素，仅移除被选项高亮 |
| W-16–W-20 | 路由脚本/冒烟脚本缺陷：硬编码弱口令回退、断言恒真、`creationflags` 非 Windows 报错 | 删除硬编码回退；断言改为校验 `data.exist`；`creationflags` 仅 Windows 传入 |
| W-21 | e2e 测试用 `Authorization: Bearer <API Key>` 旧通道 | 改 `X-API-Key` 并补充「查询参数 api_key 不被接受」断言；重建本地 D1 schema，首用户自动 admin 问题由测试前置 `first-admin` 解决 |
| W-22–W-24 | 其它一致性修正（`API_ENV` 生产值、错误消息统一、类型收紧） | 已改 |

## 验证

- `npx tsc --noEmit` 通过；`npx tsc` 重建 `dist/`；
- `node scripts/count-routes.mjs` → 118 条路由；
- `python scripts/test_worker_e2e.py` 全部用例通过（本地 D1）；
- `npx wrangler deploy` 成功（inkclock-api）。
