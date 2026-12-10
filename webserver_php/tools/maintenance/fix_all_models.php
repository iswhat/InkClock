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

$modelsDir = dirname(__DIR__, 2) . '/src/Model';
$models = glob($modelsDir . '*.php');

foreach ($models as $modelFile) {
    $content = file_get_contents($modelFile);
    
    // 替换 $this->db->prepare(" with $this->db->query(
    $content = preg_replace('/\$this->db->prepare\(/', '$this->db->query(', $content);
    
    // 替换 $this->db->prepare(" with $this->db->execute(
    $content = preg_replace('/\$this->db->prepare\(/', '$this->db->execute(', $content);
    
    // 替换 SQLITE3_TEXT with :value
    $content = preg_replace('/SQLITE3_TEXT/', ':value', $content);
    
    // 替换 SQLITE3_INTEGER with :value
    $content = preg_replace('/SQLITE3_INTEGER/', ':value', $content);
    
    // 替换 SQLITE3_ASSOC with :value
    $content = preg_replace('/SQLITE3_ASSOC/', ':value', $content);
    
    // 替换 SQLITE3_BLOB with :value
    $content = preg_replace('/SQLITE3_BLOB/', ':value', $content);
    
    // 替换 SQLITE3_NULL with :value
    $content = preg_replace('/SQLITE3_NULL/', ':value', $content);
    
    // 替换 ->bindValue( with :value
    $content = preg_replace('/->bindValue\(([^,]+),\s*(SQLITE3_\w+),\s*,\s*\$params[$1]', $content);
    
    // 替换 ->fetchArray(SQLITE3_ASSOC) with return
    $content = preg_replace('/->fetchArray\(SQLITE3_ASSOC\)/', 'return', $content);
    
    // 替换 ->execute() with ->query() or ->execute()
    $content = preg_replace('/->execute\(\)/', '->query(', $content);
    
    // 替换 ->lastInsertRowID() with ->lastInsertId()
    $content = preg_replace('/->lastInsertRowID\(\)/', '->lastInsertId()', $content);
    
    // 替换 ->lastErrorMsg() with getErrorMessage()
    $content = preg_replace('/->lastErrorMsg\(\)/', 'getErrorMessage()', $content);
    
    // 替换 ->close() with nothing
    $content = preg_replace('/->close\(\)/', '', $content);
    
    // 替换 while.*fetchArray.* with return
    $content = preg_replace('/while\s*\$result->fetchArray\(SQLITE3_ASSOC\)\s*\s*\$versions\[\]\s*=\s*\$row;\s*}/', 'return $versions;', $content);
    
    file_put_contents($modelFile, $content);
}

echo "All models fixed!\n";
?>
