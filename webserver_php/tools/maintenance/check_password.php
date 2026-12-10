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

// 用法: php check_password.php <用户名> [待校验的密码]
//
// 只输出"用户是否存在"和"密码是否正确"，不打印 password_hash。
// 原实现把哈希原样 echo 出来，等于把离线爆破的原料递出去；
// 而校验是否通过根本不需要暴露哈希。

if ($argc < 2) {
    fwrite(STDERR, "用法: php check_password.php <用户名> [待校验的密码]\n");
    exit(1);
}

$username = $argv[1];
$candidate = $argv[2] ?? null;

$dbPath = dirname(__DIR__, 2) . '/db/inkclock.db';
if (!file_exists($dbPath)) {
    fwrite(STDERR, "找不到数据库: {$dbPath}\n");
    exit(1);
}

$db = new SQLite3($dbPath);
$stmt = $db->prepare('SELECT username, password_hash FROM users WHERE username = :name');
$stmt->bindValue(':name', $username, SQLITE3_TEXT);
$result = $stmt->execute();
$row = $result->fetchArray(SQLITE3_ASSOC);

if (!$row) {
    echo "用户 {$username} 不存在\n";
    exit(1);
}

echo "用户存在: {$row['username']}\n";
echo "密码哈希已设置: " . (empty($row['password_hash']) ? '否' : '是') . "\n";

if ($candidate !== null) {
    echo "密码校验: " . (password_verify($candidate, $row['password_hash']) ? '通过' : '不通过') . "\n";
}
?>
