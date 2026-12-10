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

require_once dirname(__DIR__, 2) . '/src/Config/Config.php';
require_once dirname(__DIR__, 2) . '/src/Utils/Logger.php';
require_once dirname(__DIR__, 2) . '/src/Utils/Database.php';

use InkClock\Utils\Database;
use InkClock\Config\Config;

Config::load();
$db = Database::getInstance();

$models = glob(dirname(__DIR__, 2) . '/src/Model/*.php');
foreach ($models as $modelFile) {
    require_once $modelFile;
    $className = basename($modelFile, '.php');
    if (class_exists($className)) {
        $reflection = new ReflectionClass($className);
        $methods = $reflection->getMethods(Reflection::IS_PUBLIC);
        foreach ($methods as $method) {
            if (strpos((string)$method->getName(), 'prepare') !== false) {
                echo "Fixing $className::" . $method->getName() . "()\n";
                $reflectionMethod = $reflection->getMethod($method->getName());
                $methodBody = $reflectionMethod->getBody();
                $methodCode = file_get_contents($modelFile);
                if (strpos($methodCode, '$this->db->prepare') !== false || 
                    strpos($methodCode, '$this->db->query') !== false &&
                    strpos($methodCode, '$this->db->execute') !== false &&
                    strpos($methodCode, '$this->db->lastInsertId') !== false &&
                    strpos($methodCode, '$this->db->changes') !== false &&
                    strpos($methodCode, '$this->db->lastErrorMsg') !== false &&
                    strpos($methodCode, '$this->db->close') !== false &&
                    strpos($methodCode, 'SQLITE3_') !== false &&
                    strpos($methodCode, 'fetchArray') !== false &&
                    strpos($methodCode, 'bindValue') !== false) {
                    echo "  Needs fix in $className::" . $method->getName() . "()\n";
                }
            }
        }
    }
}

echo "Done checking models.\n";
?>
