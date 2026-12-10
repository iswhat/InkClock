<?php
/**
 * 运维脚本 —— 只能通过命令行运行
 *
 * 这些脚本原本直接放在 webserver_php/ 根目录下，且没有任何访问控制。
 * 在 Apache/Nginx 下，根目录的 .php 是可以通过 URL 直接访问的，于是：
 *   reset_password.php    —— 一次 GET 请求就能直接改写管理员密码
 *   check_password.php    —— 直接回显 password_hash，并当场试跑密码校验
 *   test_create_admin.php —— 打印新建管理员账号
 * 任何一个被扫到，后台就等于没有密码。
 *
 * 现在统一放到 tools/maintenance/ 并强制只能 CLI 调用：
 * 网页访问到这里会直接 403，部署者在服务器上照样能 php tools/maintenance/xxx.php 使用。
 */

if (PHP_SAPI !== 'cli') {
    http_response_code(403);
    exit("此脚本仅供命令行使用。\n");
}

/**
 * 日志脱敏工具
 * 用于清理日志文件中的敏感信息
 */

$logFile = __DIR__ . '/logs/app.log';
$backupFile = __DIR__ . '/logs/app.log.backup';

if (!file_exists($logFile)) {
    echo "日志文件不存在\n";
    exit(1);
}

// 备份原日志
copy($logFile, $backupFile);
echo "已创建备份：$backupFile\n";

// 读取日志内容
$logContent = file_get_contents($logFile);

// 定义敏感信息模式
$sensitivePatterns = [
    // 密码
    '/"password":"[^"]*"/i' => '"password":"***REDACTED***"',
    '/password=\w+/i' => 'password=***REDACTED***',
    
    // API 密钥
    '/"api_key":"[^"]*"/i' => '"api_key":"***REDACTED***"',
    '/api_key=[^&\s]+/i' => 'api_key=***REDACTED***',
    
    // 密钥
    '/"secret":"[^"]*"/i' => '"secret":"***REDACTED***"',
    '/secret_key=[^&\s]+/i' => 'secret_key=***REDACTED***',
    
    // 邮箱（可选，根据实际情况决定是否脱敏）
    // '/"email":"[^"]*"/i' => '"email":"***REDACTED***"',
];

// 执行脱敏
foreach ($sensitivePatterns as $pattern => $replacement) {
    $logContent = preg_replace($pattern, $replacement, $logContent);
}

// 写回日志文件
file_put_contents($logFile, $logContent);

echo "日志脱敏完成！\n";
echo "已移除的敏感信息类型：\n";
echo "  - 密码 (password)\n";
echo "  - API 密钥 (api_key)\n";
echo "  - 密钥 (secret/secret_key)\n";
echo "\n注意：请检查代码中的日志记录逻辑，避免再次记录敏感信息。\n";
