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

// 测试PDO连接到SQLite
$dbPath = dirname(__DIR__, 2) . '/db/inkclock.db';
echo "测试PDO连接到: $dbPath\n";

try {
    // 检查PDO扩展是否启用
    if (!class_exists('PDO')) {
        echo "错误: PDO扩展未启用\n";
        exit(1);
    }
    
    // 检查PDO是否支持SQLite
    $drivers = PDO::getAvailableDrivers();
    echo "可用的PDO驱动: " . implode(', ', $drivers) . "\n";
    
    if (!in_array('sqlite', $drivers)) {
        echo "错误: PDO不支持SQLite\n";
        exit(1);
    }
    
    // 创建数据库连接
    $dsn = "sqlite:$dbPath";
    $db = new PDO($dsn);
    echo "成功: PDO数据库连接已创建\n";
    
    // 测试基本查询
    $stmt = $db->query("SELECT 1 as test");
    if ($stmt) {
        $row = $stmt->fetch(PDO::FETCH_ASSOC);
        echo "成功: 基本查询执行结果: " . $row['test'] . "\n";
    }
    
    // 关闭连接
    $db = null;
    echo "成功: PDO数据库连接已关闭\n";
    
exit(0);
} catch (PDOException $e) {
    echo "错误: " . $e->getMessage() . "\n";
    exit(1);
} catch (Exception $e) {
    echo "错误: " . $e->getMessage() . "\n";
    exit(1);
}
?>