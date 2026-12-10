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
 * 重置插件表结构
 */

// 数据库文件路径
$dbPath = dirname(__DIR__, 2) . '/db/inkclock.db';

try {
    // 创建 SQLite3 连接
    $db = new SQLite3($dbPath);
    
    // 删除旧的插件表
    $db->exec('DROP TABLE IF EXISTS plugins');
    $db->exec('DROP TABLE IF EXISTS device_plugins');
    
    echo "已删除旧的插件表结构，现在会重新创建正确的表结构。\n";
    
    // 关闭连接
    $db->close();
    
} catch (Exception $e) {
    echo "错误: " . $e->getMessage() . "\n";
}
?>