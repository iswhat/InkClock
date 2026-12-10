# 静态检查基线

本文件替代原先散落在 `docs/` 下的三份一次性检查快照
（`_lint_raw.json` / `_smoke_raw.json` / `_db_struct.json`）。

原始快照的问题：它们是某一次运行的临时输出，会随时间失效；
`_db_struct.json` 里还写入了本机绝对路径。真正有价值的是**结论**，
所以这里只保留结论，需要复现时重跑检查脚本即可。

## PHP 语法检查

工具：`scripts/syntax_check.cmd`（内部调用 `tools/php_lint.py`）

覆盖 `webserver_php/` 全部 `.php` 文件，排除 `vendor/` 与 `public/adminlte/`。
基线结论：0 个语法错误。

重新生成：

```
scripts\syntax_check.cmd
```

## 接口冒烟测试

工具：`scripts/smoke_backend.py`

启动内置 PHP 服务器后逐个请求关键路由，记录状态码。基线结论：

- 未认证请求一律 401（说明 `ApiAuthMiddleware` 覆盖到位）
- 不存在的路由 404
- 白名单公开接口 200
- 无 5xx

重新生成：

```
python scripts\smoke_backend.py
```

## 数据库结构

用 `sqlite3` 直读 `webserver_php/db/inkclock.db` 的 `sqlite_master` 与
`PRAGMA table_info`，比对 `webserver_php/src/Model/` 下的模型定义。

当前结论见 `docs/API_CONTRACT.md` 的数据表章节 —— 那里维护的是**活的**结构说明，
比这份快照更值得参考。

```
python tools\db_check.py
```
