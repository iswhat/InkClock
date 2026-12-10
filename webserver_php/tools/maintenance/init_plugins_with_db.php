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
 * 插件初始化脚本（使用项目的Database类）
 * 直接操作数据库，将插件数据插入到数据库中
 */

// 加载项目的自动加载器（如果有）
require_once dirname(__DIR__, 2) . '/src/Utils/Database.php';

use InkClock\Utils\Database;

try {
    echo "初始化插件数据...\n";
    
    // 获取数据库实例
    $db = Database::getInstance();
    
    echo "连接数据库成功\n";
    
    // 准备插入语句
    $sql = "INSERT OR IGNORE INTO plugins (name, description, url, type, status, author, version, refresh_interval, settings_url, created_by, approval_status) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
    
    // 插件数据
    $plugins = [
        [
            'name' => '每日古诗',
            'description' => '每天获取一首经典古诗',
            'url' => '/plugin/daily_poem/index.php',
            'type' => 'system',
            'status' => 'enabled',
            'author' => 'system',
            'version' => '1.0.0',
            'refresh_interval' => '60分钟',
            'settings_url' => '/plugin/daily_poem/index.php',
            'created_by' => null,
            'approval_status' => 'approved'
        ],
        [
            'name' => '每日英语单词',
            'description' => '每天学习一个英语单词',
            'url' => '/plugin/daily_word/index.php',
            'type' => 'system',
            'status' => 'enabled',
            'author' => 'system',
            'version' => '1.0.0',
            'refresh_interval' => '24小时',
            'settings_url' => '/plugin/daily_word/index.php',
            'created_by' => null,
            'approval_status' => 'approved'
        ],
        [
            'name' => '新闻头条',
            'description' => '获取最新新闻头条',
            'url' => '/plugin/news_headlines/index.php',
            'type' => 'system',
            'status' => 'enabled',
            'author' => 'system',
            'version' => '1.0.0',
            'refresh_interval' => '30分钟',
            'settings_url' => '/plugin/news_headlines/index.php',
            'created_by' => null,
            'approval_status' => 'approved'
        ]
    ];
    
    // 插入插件数据
    $insertedCount = 0;
    foreach ($plugins as $plugin) {
        $params = [
            $plugin['name'],
            $plugin['description'],
            $plugin['url'],
            $plugin['type'],
            $plugin['status'],
            $plugin['author'],
            $plugin['version'],
            $plugin['refresh_interval'],
            $plugin['settings_url'],
            $plugin['created_by'],
            $plugin['approval_status']
        ];
        
        if ($db->execute($sql, $params)) {
            $insertedCount++;
            echo "插入插件成功: {$plugin['name']}\n";
        } else {
            echo "插入插件失败: {$plugin['name']}\n";
        }
    }
    
    // 查看插入结果
    echo "\n插入结果: 成功插入 $insertedCount 个插件\n";
    
    // 查询所有插件
    echo "\n所有插件:\n";
    $result = $db->query('SELECT id, name, status, approval_status FROM plugins');
    foreach ($result as $row) {
        echo "ID: {$row['id']}, 名称: {$row['name']}, 状态: {$row['status']}, 审批状态: {$row['approval_status']}\n";
    }
    
    echo "\n插件初始化完成\n";
    
} catch (Exception $e) {
    echo "错误: " . $e->getMessage() . "\n";
    exit(1);
}
