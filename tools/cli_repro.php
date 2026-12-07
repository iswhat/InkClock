<?php
// CLI 复现 /api/user/login 与 /api/device 的 500，打印真实异常
$base = 'E:/QwenPaw Documents/InkClock/webserver';

// 模拟 HTTP 环境
$_SERVER['REQUEST_METHOD'] = 'POST';
$_SERVER['REQUEST_URI'] = '/api/user/login';
$_SERVER['REMOTE_ADDR'] = '127.0.0.1';
$_SERVER['HTTP_HOST'] = '127.0.0.1:8899';
$_SERVER['SERVER_PORT'] = '8899';

require_once $base . '/src/Utils/EnvLoader.php';
\InkClock\Utils\EnvLoader::load($base . '/.env');

spl_autoload_register(function ($cn) use ($base) {
    $p = 'InkClock\\';
    if (strpos($cn, $p) === 0) {
        $f = $base . '/src/' . str_replace('\\', '/', substr($cn, strlen($p))) . '.php';
        if (file_exists($f)) { require_once $f; return; }
    }
});

error_reporting(E_ALL);

function tryCall($label, callable $fn) {
    echo "\n=== $label ===\n";
    try {
        $r = $fn();
        echo "OK: " . substr(var_export($r, true), 0, 800) . "\n";
    } catch (\Throwable $e) {
        echo "THROWN: " . get_class($e) . ": " . $e->getMessage() . "\n";
        echo $e->getFile() . ":" . $e->getLine() . "\n";
        echo $e->getTraceAsString() . "\n";
    }
}

$container = \InkClock\Utils\DIContainer::getInstance();
try {
    \InkClock\Config\Services::register($container);
    echo "Services registered.\n";
} catch (\Throwable $e) {
    echo "SERVICES FAIL: " . get_class($e) . ": " . $e->getMessage() . "\n" . $e->getTraceAsString() . "\n";
}

echo "\n-- container keys --\n";
$r = new ReflectionClass($container);
foreach ($r->getProperties() as $prop) {
    $prop->setAccessible(true);
    try {
        $v = $prop->getValue($container);
        if (is_array($v)) { echo $prop->getName() . ": " . implode(', ', array_keys($v)) . "\n"; }
    } catch (\Throwable $e) { echo $prop->getName() . ": <err>\n"; }
}

tryCall('BaseController construct', function () use ($container) {
    $c = new \InkClock\Controller\UserController($container);
    return 'constructed';
});

tryCall('AuthService->login(bad)', function () use ($container) {
    $s = $container->get('authService');
    return get_class($s) . ' -> ' . var_export($s->login('nobody_env', 'wrong-pass'), true);
});

tryCall('UserController->login', function () use ($container) {
    $c = new \InkClock\Controller\UserController($container);
    return $c->login([]);
});
