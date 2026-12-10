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

$db = new SQLite3(dirname(__DIR__, 2) . '/db/inkclock.db');

$columns = [
    "ALTER TABLE users ADD COLUMN two_factor_enabled INTEGER DEFAULT 0",
    "ALTER TABLE users ADD COLUMN two_factor_secret TEXT",
    "ALTER TABLE users ADD COLUMN api_key_ip_whitelist TEXT",
    "ALTER TABLE users ADD COLUMN last_login TEXT"
];

foreach ($columns as $sql) {
    try {
        $db->exec($sql);
        echo "Added column successfully\n";
    } catch (Exception $e) {
        if (strpos($e->getMessage(), 'duplicate column name') !== false) {
            echo "Column already exists\n";
        } else {
            echo "Error: " . $e->getMessage() . "\n";
        }
    }
}

echo "Done!\n";
?>
