<?php
// 干净复验（列名已按 docs/_db_struct.json 校正）
$base = 'E:/QwenPaw Documents/InkClock';
$sandbox = $base . '/tools/sandbox_db';
if (!is_dir($sandbox)) { mkdir($sandbox, 0777, true); }
$dbFile = $sandbox . '/init_test.db';
if (file_exists($dbFile)) { unlink($dbFile); }

require_once $base . '/webserver/src/Utils/Logger.php';
require_once $base . '/webserver/src/Utils/Database.php';

$db = \InkClock\Utils\Database::getInstance(['path' => $dbFile, 'cache_enabled' => false]);
$conn = $db->getConnection();

$res = $conn->query("SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' ORDER BY name");
$tables = [];
while ($row = $res->fetchArray(SQLITE3_ASSOC)) { $tables[] = $row['name']; }
echo "建表数量: " . count($tables) . "\n";
echo "user_settings 存在: " . (in_array('user_settings', $tables, true) ? 'YES' : 'NO') . "\n";

$cols = [];
$r = $conn->query("PRAGMA table_info(user_settings)");
while ($row = $r->fetchArray(SQLITE3_ASSOC)) { $cols[] = $row['name']; }
echo "user_settings 列: " . implode(', ', $cols) . "\n";

$conn->exec("INSERT INTO users (id, username, email, password_hash, api_key, created_at)
             VALUES (999, 'sandbox_user', 's@x.local', 'x', 'sbx_key_999', datetime('now'))");
$conn->exec("INSERT INTO user_settings (user_id, setting_key, setting_value, updated_at)
             VALUES (999, 'theme', 'dark', datetime('now'))");
$v = $conn->querySingle("SELECT setting_value FROM user_settings WHERE user_id=999 AND setting_key='theme'");
echo "user_settings 写读: " . ($v === 'dark' ? 'OK' : 'FAIL') . "\n";

// 唯一约束检查（同一用户同一 key 重复插入应失败）
try {
    $conn->exec("INSERT INTO user_settings (user_id, setting_key, setting_value, updated_at)
                 VALUES (999, 'theme', 'light', datetime('now'))");
    echo "唯一约束: 未生效（重复插入成功）\n";
} catch (\Throwable $e) {
    echo "唯一约束: OK（拦截重复键）\n";
}

echo "journal_mode: " . $conn->querySingle("PRAGMA journal_mode") . "\n";
echo "integrity: " . $conn->querySingle("PRAGMA integrity_check") . "\n";

echo "\n-- user_settings 索引 --\n";
$r = $conn->query("SELECT name, sql FROM sqlite_master WHERE type='index' AND tbl_name='user_settings'");
while ($row = $r->fetchArray(SQLITE3_ASSOC)) {
    echo "  " . $row['name'] . " :: " . ($row['sql'] ?: '(隐式)') . "\n";
}

echo "\n-- 各表索引数 --\n";
foreach ($tables as $t) {
    printf("  %-24s %d\n", $t, $conn->querySingle("SELECT COUNT(*) FROM pragma_index_list('$t')"));
}

try {
    new \InkClock\Utils\Database(['path' => $dbFile, 'cache_enabled' => false]);
    echo "\n重复初始化幂等性: OK\n";
} catch (\Throwable $e) {
    echo "\n重复初始化幂等性: FAIL " . $e->getMessage() . "\n";
}
echo "沙箱库: $dbFile (" . filesize($dbFile) . " bytes)\n";
