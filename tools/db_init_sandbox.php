<?php
// 沙箱验证：在空白临时库上重放 Database::createTables()，确认所有建表语句与 user_settings 可创建
$base = 'E:/QwenPaw Documents/InkClock';
$sandbox = $base . '/tools/sandbox_db';
if (!is_dir($sandbox)) { mkdir($sandbox, 0777, true); }
$dbFile = $sandbox . '/init_test.db';
if (file_exists($dbFile)) { unlink($dbFile); }

require_once $base . '/webserver/src/Utils/Logger.php';
require_once $base . '/webserver/src/Utils/Database.php';

$db = \InkClock\Utils\Database::getInstance([
    'path' => $dbFile,
    'cache_enabled' => false,
]);

$conn = $db->getConnection();
echo "实例化 + 建表完成\n";

// 枚举所有表
$res = $conn->query("SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' ORDER BY name");
$tables = [];
while ($row = $res->fetchArray(SQLITE3_ASSOC)) { $tables[] = $row['name']; }
echo "\n建表结果 (" . count($tables) . " 张):\n";
foreach ($tables as $t) {
    $c = $conn->querySingle("SELECT COUNT(*) FROM pragma_table_info('$t')");
    $i = $conn->querySingle("SELECT COUNT(*) FROM pragma_index_list('$t')");
    printf("  %-28s cols=%-3d idx=%d\n", $t, $c, $i);
}

echo "\nuser_settings 存在: " . (in_array('user_settings', $tables, true) ? 'YES' : 'NO') . "\n";
$cols = [];
$r = $conn->query("PRAGMA table_info(user_settings)");
while ($row = $r->fetchArray(SQLITE3_ASSOC)) { $cols[] = $row['name']; }
echo "  user_settings 列: " . implode(', ', $cols) . "\n";

// 幂等性：再次调用不应报错
try {
    $db2 = new \InkClock\Utils\Database(['path' => $dbFile, 'cache_enabled' => false]);
    echo "\n幂等性(重复初始化): OK\n";
} catch (\Throwable $e) {
    echo "\n幂等性(重复初始化): FAIL " . $e->getMessage() . "\n";
}

// 读写冒烟：写入一个 user_settings 记录
$conn->exec("INSERT INTO user_settings (user_id, setting_key, setting_value, updated_at) VALUES (999, 'theme', 'dark', datetime('now'))");
$v = $conn->querySingle("SELECT setting_value FROM user_settings WHERE user_id=999 AND setting_key='theme'");
echo "user_settings 写入/读取: " . ($v === 'dark' ? 'OK' : 'FAIL(' . var_export($v, true) . ')') . "\n";

// 索引清单
echo "\n索引:\n";
$r = $conn->query("SELECT name, tbl_name FROM sqlite_master WHERE type='index' AND name NOT LIKE 'sqlite_%' ORDER BY tbl_name, name");
while ($row = $r->fetchArray(SQLITE3_ASSOC)) {
    printf("  %-40s on %s\n", $row['name'], $row['tbl_name']);
}

$conn->exec("INSERT INTO user_devices (user_id, device_id, created_at) VALUES (999, 'X', datetime('now'))");
echo "\nintegrity: " . $conn->querySingle("PRAGMA integrity_check") . "\n";
