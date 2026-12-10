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
 * 创建监控相关的数据库表
 */

// 引入数据库连接
require_once dirname(__DIR__, 2) . '/src/Utils/Database.php';

try {
    // 获取数据库实例
    $dbInstance = InkClock\Utils\Database::getInstance();
    $db = $dbInstance->getConnection();
    
    if (!$db) {
        echo "数据库连接失败\n";
        exit(1);
    }
    
    echo "数据库连接成功\n";
    
    // 检查并创建API请求日志表
    echo "检查api_requests表...\n";
    $createApiRequestsTable = "
        CREATE TABLE IF NOT EXISTS api_requests (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            request_id TEXT NOT NULL,
            method TEXT NOT NULL,
            path TEXT NOT NULL,
            query TEXT,
            ip TEXT NOT NULL,
            user_agent TEXT,
            api_version TEXT,
            content_type TEXT,
            status_code INTEGER NOT NULL,
            response_time REAL NOT NULL,
            request_size INTEGER,
            response_size INTEGER,
            created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
        );
    ";
    $db->exec($createApiRequestsTable);
    echo "api_requests表检查/创建完成\n";
    
    // 检查并创建性能指标表
    echo "检查performance_metrics表...\n";
    $createPerformanceMetricsTable = "
        CREATE TABLE IF NOT EXISTS performance_metrics (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            metric_name TEXT NOT NULL,
            metric_value REAL NOT NULL,
            metric_labels TEXT,
            created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
        );
    ";
    $db->exec($createPerformanceMetricsTable);
    echo "performance_metrics表检查/创建完成\n";
    
    // 创建索引以提高查询性能
    echo "创建索引...\n";
    $db->exec("CREATE INDEX IF NOT EXISTS idx_api_requests_created_at ON api_requests(created_at)");
    $db->exec("CREATE INDEX IF NOT EXISTS idx_api_requests_path ON api_requests(path)");
    $db->exec("CREATE INDEX IF NOT EXISTS idx_api_requests_status_code ON api_requests(status_code)");
    $db->exec("CREATE INDEX IF NOT EXISTS idx_performance_metrics_created_at ON performance_metrics(created_at)");
    $db->exec("CREATE INDEX IF NOT EXISTS idx_performance_metrics_name ON performance_metrics(metric_name)");
    echo "索引创建完成\n";
    
    // 检查并创建系统状态表
    echo "检查system_status表...\n";
    $createSystemStatusTable = "
        CREATE TABLE IF NOT EXISTS system_status (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            cpu_usage REAL,
            memory_usage REAL,
            disk_usage REAL,
            network_in INTEGER,
            network_out INTEGER,
            uptime INTEGER,
            timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP
        );
    ";
    $db->exec($createSystemStatusTable);
    echo "system_status表检查/创建完成\n";
    
    echo "\n所有监控表创建完成！\n";
    
} catch (\Exception $e) {
    echo "错误：" . $e->getMessage() . "\n";
    exit(1);
}
