# PHP 后台（webserver_php/）代码审阅报告

范围：`webserver_php/config`、`src/**`、`public`、`plugin/`、`tests/`。静态扫描（eval/exec/unserialize/弱哈希/SQL 拼接/动态包含/文件写入）+ 重点文件通读。

## 已修复

| 编号 | 问题 | 处理 |
| --- | --- | --- |
| P-01 | `ApiGatewayController::validateJwtToken()`：签名用 `!==` 比较（时序侧信道）；不检查 `alg`；未要求 `exp`（无过期时间令牌永不过期）；base64url 未补 padding | 改为 `hash_equals` 恒定时间比较；只接受 `HS256`；`exp` 必填并校验；base64url 自动补 padding；解码失败返回 null |
| P-02 | `plugin/manage.php` 是未认证页面，POST 可直接添加/删除 `plugin.json`（任意插件 URL） | 页面停用，返回 410 并提示改用管理后台插件页 / API |
| P-03 | `config.php` 的 `generateDeviceId()` / `generateMessageId()` 用 `md5(uniqid(rand(), true))`，可预测 | 改为 `bin2hex(random_bytes(16))`（`Message` 模型自身已用 `random_bytes`） |
| P-04 | `Cache.php` 对缓存文件内容 `unserialize($data)` 未禁用对象反序列化 | 3 处统一改为 `unserialize($data, ['allowed_classes' => false])` |

## 复核结论（无需改动）

- `ApiGatewayController::resolveJwtSecret()`：优先 `JWT_SECRET`（≥32 位），否则在 `storage/jwt_secret.key` 生成 32 字节随机密钥并 `0600` 落盘，无硬编码默认密钥；
- 令牌签发为 `HS256`，`header/payload/signature` 结构一致；
- `plugin/api.php` 仅定义函数无直接副作用，且无调用方，不构成暴露面；
- 各 Model 的 SQL 均为 `prepare` + 绑定参数，扫描到的 `query($sql, $params)` 调用点未发现用户输入拼接；
- `Command` 类调用仅为 `PDO::exec` 固定 PRAGMA/SQL（`exec-family` 扫描命中均为此类）；
- `tools/maintenance/composer-setup.php` 为第三方安装脚本，未改动。

## 验证

`tools/php/php.exe -l` 对修改的 4 个文件均通过语法检查。
