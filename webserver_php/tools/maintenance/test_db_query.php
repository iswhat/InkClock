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

require_once dirname(__DIR__, 2) . '/src/Config/Config.php';
require_once dirname(__DIR__, 2) . '/src/Utils/Logger.php';
require_once dirname(__DIR__, 2) . '/src/Utils/Database.php';

use InkClock\Utils\Database;
use InkClock\Config\Config;

Config::load();
$db = Database::getInstance();

// 用法: php test_db_query.php <用户名> [待校验的密码]
//
// 只查诊断需要的字段。原实现 SELECT 了 password_hash 和 api_key 并把整行
// 打印出来，而 api_key 是可以直接用于 API 认证的，不该出现在任何输出里。
if ($argc < 2) {
    fwrite(STDERR, "用法: php test_db_query.php <用户名> [待校验的密码]\n");
    exit(1);
}

$identity = $argv[1];
$candidate = $argv[2] ?? null;

$sql = "SELECT id, username, email, status, is_admin FROM users"
     . " WHERE username = :u OR email = :e";
$params = ['u' => $identity, 'e' => $identity];

$result = $db->query($sql, $params);
echo "Result count: " . count($result) . PHP_EOL;
if (!empty($result)) {
    echo "First row: " . json_encode($result[0], JSON_PRETTY_PRINT) . PHP_EOL;

    if ($candidate !== null) {
        $hashRow = $db->query(
            "SELECT password_hash FROM users WHERE id = :id",
            ['id' => $result[0]['id']]
        );
        echo "Password verify: "
           . (password_verify($candidate, $hashRow[0]['password_hash']) ? 'PASS' : 'FAIL')
           . PHP_EOL;
    }
}
?>
