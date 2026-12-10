<?php
/**
 * 运维脚本 —— 只能通过命令行运行
 *
 * 本脚本从 webserver_php/ 根目录迁入，原位置无任何访问控制。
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

// 用法: php debug_login.php <用户名或邮箱>
//
// 诊断登录流程：用户是否存在、状态字段是什么类型、密码哈希是否已设置。
// 不输出 password_hash、api_key 这类可以直接用于登录的敏感值 ——
// 原实现把它们整条 json_encode 打印出来，等于把账号交给任何能读到日志的人。
//
// 注意：本脚本从根目录移到了 tools/maintenance/，所以 require 的相对路径
// 要往上退两级。

if ($argc < 2) {
    fwrite(STDERR, "用法: php debug_login.php <用户名或邮箱>\n");
    exit(1);
}

$identity = $argv[1];
$base = dirname(__DIR__, 2);

require_once $base . '/src/Config/Config.php';
require_once $base . '/src/Utils/Logger.php';
require_once $base . '/src/Utils/Database.php';

use InkClock\Utils\Database;
use InkClock\Config\Config;

Config::load();
$db = Database::getInstance();

$sql = "SELECT id, username, email, password_hash, status, is_admin"
     . " FROM users WHERE username = :identity OR email = :identity2";
$params = [
    'identity'  => $identity,
    'identity2' => $identity,
];

$result = $db->query($sql, $params);

if (empty($result)) {
    echo "未找到用户: {$identity}\n";
    exit(1);
}

$user = $result[0];

echo "用户: {$user['username']} <{$user['email']}>\n";
echo "ID: {$user['id']}\n";
echo "是管理员: " . ($user['is_admin'] ? '是' : '否') . "\n";
echo "密码哈希已设置: " . (empty($user['password_hash']) ? '否' : '是') . "\n";
echo "状态字段类型: " . gettype($user['status']) . "\n";
echo "状态值: " . var_export($user['status'], true) . "\n";
echo "状态 === 0: " . ($user['status'] === 0 ? 'true' : 'false') . "\n";
echo "状态 == 0: " . ($user['status'] == 0 ? 'true' : 'false') . "\n";
?>
