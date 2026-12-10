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

// 测试列出所有用户
require_once dirname(__DIR__, 2) . '/src/Config/Config.php';
require_once dirname(__DIR__, 2) . '/src/Utils/Logger.php';
require_once dirname(__DIR__, 2) . '/src/Utils/Database.php';

use InkClock\Config\Config;
use InkClock\Utils\Logger;
use InkClock\Utils\Database;

echo "测试列出所有用户\n";

try {
    // 初始化配置
    Config::load();
    
    // 初始化日志
    $logger = Logger::getInstance();
    
    // 初始化数据库
    $db = Database::getInstance();
    echo "数据库实例已创建\n";
    
    // 查询所有用户
    $result = $db->query("SELECT * FROM users");
    echo "查询结果: " . json_encode($result) . "\n";
    echo "用户数量: " . count($result) . "\n";
    
    // 输出每个用户的信息
    foreach ($result as $user) {
        echo "用户ID: " . $user['id'] . "\n";
        echo "用户名: " . $user['username'] . "\n";
        echo "邮箱: " . $user['email'] . "\n";
        echo "密码哈希: " . $user['password_hash'] . "\n";
        echo "API密钥: " . $user['api_key'] . "\n";
        echo "是否管理员: " . ($user['is_admin'] ? "是" : "否") . "\n";
        echo "--------------------\n";
    }
    
exit(0);
} catch (Exception $e) {
    echo "错误: " . $e->getMessage() . "\n";
    echo "堆栈跟踪: " . $e->getTraceAsString() . "\n";
    exit(1);
}
?>