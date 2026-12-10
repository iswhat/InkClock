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

// 用法: php tools/maintenance/reset_password.php <用户名> <新密码>
//
// 原实现把密码硬编码成 admin123 —— 一个公开仓库里的常数，
// 就算脚本只能 CLI 调用，也没理由留一个大家都知道的口令。
if ($argc < 3) {
    fwrite(STDERR, "用法: php reset_password.php <用户名> <新密码>\n");
    exit(1);
}

$username = $argv[1];
$password = $argv[2];

if (strlen($password) < 8) {
    fwrite(STDERR, "密码至少 8 位\n");
    exit(1);
}

$dbPath = dirname(__DIR__, 2) . '/db/inkclock.db';
if (!file_exists($dbPath)) {
    fwrite(STDERR, "找不到数据库: {$dbPath}\n");
    exit(1);
}

$db = new SQLite3($dbPath);
$passwordHash = password_hash($password, PASSWORD_DEFAULT);
$stmt = $db->prepare('UPDATE users SET password_hash = :hash WHERE username = :name');
$stmt->bindValue(':hash', $passwordHash, SQLITE3_TEXT);
$stmt->bindValue(':name', $username, SQLITE3_TEXT);
$result = $stmt->execute();

if ($result) {
    echo "已重置 {$username} 的密码\n";
} else {
    fwrite(STDERR, "重置失败\n");
    exit(1);
}
?>
