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

// 测试创建第一个管理员用户
require_once dirname(__DIR__, 2) . '/src/Config/Config.php';
require_once dirname(__DIR__, 2) . '/src/Utils/Logger.php';
require_once dirname(__DIR__, 2) . '/src/Utils/Database.php';
require_once dirname(__DIR__, 2) . '/src/Model/User.php';

use InkClock\Config\Config;
use InkClock\Utils\Logger;
use InkClock\Utils\Database;
use InkClock\Model\User;

echo "测试创建第一个管理员用户\n";

try {
    // 初始化配置
    Config::load();
    
    // 初始化日志
    $logger = Logger::getInstance();
    
    // 初始化数据库
    $db = Database::getInstance();
    echo "数据库实例已创建\n";
    
    // 检查是否已有用户
    $userModel = new User($db);
    $hasUsers = $userModel->hasUsers();
    echo "是否已有用户: " . ($hasUsers ? "是" : "否") . "\n";
    
    // 创建管理员用户
    //
    // 账号密码从命令行传入，不再硬编码。原实现固定写死 admin/admin123，
    // 任何看过这份代码的人都知道部署后第一件事该试什么密码。
    if ($argc < 3) {
        fwrite(STDERR, "用法: php test_create_admin.php <用户名> <密码> [邮箱]\n");
        exit(1);
    }
    if (strlen($argv[2]) < 8) {
        fwrite(STDERR, "密码至少 8 位\n");
        exit(1);
    }
    $adminInfo = [
        'username' => $argv[1],
        'email'    => $argv[3] ?? ($argv[1] . '@example.com'),
        'password' => $argv[2],
    ];
    
    echo "准备创建管理员用户: " . json_encode($adminInfo) . "\n";
    
    $result = $userModel->createFirstAdmin($adminInfo);
    echo "创建结果: " . json_encode($result) . "\n";
    
    if ($result['success']) {
        echo "成功: 管理员用户已创建\n";
    } else {
        echo "失败: " . $result['error'] . "\n";
    }
    
exit(0);
} catch (Exception $e) {
    echo "错误: " . $e->getMessage() . "\n";
    echo "堆栈跟踪: " . $e->getTraceAsString() . "\n";
    exit(1);
}
?>