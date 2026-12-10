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
 * 检查 plugins 表结构
 */

// 数据库文件路径
$dbPath = dirname(__DIR__, 2) . '/db/inkclock.db';

// 直接使用 SQLite3 连接
try {
    // 创建 SQLite3 连接
    $db = new SQLite3($dbPath);
    
    // 检查 plugins 表是否存在
    $result = $db->query('PRAGMA table_info(plugins)');
    
    echo "Plugins 表结构：\n";
    echo "=====================================\n";
    
    $columns = [];
    while ($row = $result->fetchArray(SQLITE3_ASSOC)) {
        $columns[] = $row['name'];
        echo "列名: {$row['name']}, 类型: {$row['type']}, 非空: {$row['notnull']}, 默认值: {$row['dflt_value']}\n";
    }
    
    echo "=====================================\n";
    echo "所有列: " . implode(', ', $columns) . "\n";
    
    // 检查是否缺少必要的列
    $requiredColumns = ['id', 'name', 'description', 'url', 'type', 'status', 'author', 'version', 'refresh_interval', 'settings_url', 'created_by', 'created_at', 'approved_by', 'approved_at', 'approval_status'];
    $missingColumns = [];
    
    foreach ($requiredColumns as $column) {
        if (!in_array($column, $columns)) {
            $missingColumns[] = $column;
        }
    }
    
    if (!empty($missingColumns)) {
        echo "\n缺少的列: " . implode(', ', $missingColumns) . "\n";
    } else {
        echo "\n所有必要的列都存在！\n";
    }
    
    // 测试查询插件列表
    echo "\n测试查询插件列表：\n";
    $stmt = $db->prepare('SELECT * FROM plugins LIMIT 5');
    $result = $stmt->execute();
    
    $plugins = [];
    while ($row = $result->fetchArray(SQLITE3_ASSOC)) {
        $plugins[] = $row;
    }
    
    echo "找到 " . count($plugins) . " 个插件\n";
    if (!empty($plugins)) {
        echo "第一个插件: " . json_encode($plugins[0], JSON_UNESCAPED_UNICODE) . "\n";
    }
    
    // 关闭连接
    $db->close();
    echo "\n检查完成！\n";
    
} catch (Exception $e) {
    echo "错误: " . $e->getMessage() . "\n";
}
?>