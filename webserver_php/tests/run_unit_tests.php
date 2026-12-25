<?php
/**
 * InkClock Webserver 本地自动化测试（无需启动服务器/数据库）
 *
 * 覆盖：
 *  1. 路由表 → 控制器方法存在且 public
 *  2. ApiGatewayController 拆分后的加载、方法数量、trait 组装
 *  3. 网关 JWT 校验 / 角色权限 / 路径访问控制（反射调用私有方法）
 *  4. 前端静态引用完整性（菜单/页面资源/service-worker 预缓存）
 *  5. 本轮安全修复约束：api_key 查询串迁移脚本、日志页存在、移动端菜单开关
 *
 * 运行：tools/php/php.exe webserver_php/tests/run_unit_tests.php
 */

error_reporting(E_ALL);
ini_set('display_errors', '1');

$root = realpath(__DIR__ . '/..');
$public = $root . '/public';

spl_autoload_register(function ($class) use ($root) {
    $prefix = 'InkClock\\';
    if (strpos($class, $prefix) !== 0) return;
    $rel = str_replace('\\', '/', substr($class, strlen($prefix))) . '.php';
    $file = $root . '/src/' . $rel;
    if (is_file($file)) require $file;
});

$total = 0;
$failed = 0;
$failures = [];

function check($name, $cond, $detail = '') {
    global $total, $failed, $failures;
    $total++;
    if ($cond) {
        echo "  PASS  $name\n";
    } else {
        $failed++;
        $failures[] = $name . ($detail !== '' ? " — $detail" : '');
        echo "  FAIL  $name" . ($detail !== '' ? " — $detail" : '') . "\n";
    }
}

echo "== 1. 路由表校验 ==\n";
$routes = require $root . '/config/routes.php';
$routeCount = 0;
$badRoutes = [];
foreach ($routes as $sig => $handler) {
    $routeCount++;
    if (!is_string($handler) || strpos($handler, '@') === false) {
        $badRoutes[] = "$sig => invalid handler";
        continue;
    }
    list($controller, $method) = explode('@', $handler, 2);
    $class = 'InkClock\\Controller\\' . $controller;
    if (!class_exists($class)) {
        $badRoutes[] = "$sig => missing class $class";
        continue;
    }
    if (!method_exists($class, $method)) {
        $badRoutes[] = "$sig => missing method $controller@$method";
        continue;
    }
    $ref = new ReflectionMethod($class, $method);
    if (!$ref->isPublic() || $ref->isStatic()) {
        $badRoutes[] = "$sig => $controller@$method is not public instance method";
    }
}
check("路由全部指向真实 public 控制器方法（共 $routeCount 条）", empty($badRoutes), implode('; ', array_slice($badRoutes, 0, 5)));

echo "\n== 2. ApiGatewayController 拆分校验 ==\n";
$gwClass = 'InkClock\\Controller\\ApiGatewayController';
check('网关控制器可加载', class_exists($gwClass));
$gwRef = new ReflectionClass($gwClass);
$gwMethods = [];
foreach ($gwRef->getMethods() as $m) {
    if ($m->getDeclaringClass()->getName() === $gwClass) $gwMethods[] = $m->getName();
}
check('网关方法数保持 68', count($gwMethods) === 68, '实际 ' . count($gwMethods));
check('拆分后使用 8 个职责 trait', count($gwRef->getTraitNames()) === 8, '实际 ' . count($gwRef->getTraitNames()));
check('gateway 为 public', $gwRef->getMethod('gateway')->isPublic());
check('parseApiPath 保持 private', $gwRef->getMethod('parseApiPath')->isPrivate());
check('validateJwtToken 保持 private', $gwRef->getMethod('validateJwtToken')->isPrivate());
$gwFileLines = count(file($root . '/src/Controller/ApiGatewayController.php'));
check('控制器主文件已瘦身（< 600 行）', $gwFileLines < 600, "实际 $gwFileLines 行");

echo "\n== 3. 网关 JWT / 权限单元测试 ==\n";
$secret = str_repeat('k', 48);
$gw = (new ReflectionClass($gwClass))->newInstanceWithoutConstructor();
$prop = $gwRef->getProperty('jwtSecret');
$prop->setAccessible(true);
$prop->setValue($gw, $secret);

function b64url($data) { return rtrim(strtr(base64_encode($data), '+/', '-_'), '='); }
function makeJwt($header, $payload, $secret) {
    $h = b64url(json_encode($header));
    $p = b64url(json_encode($payload));
    $sig = b64url(hash_hmac('sha256', $h . '.' . $p, $secret, true));
    return "$h.$p.$sig";
}
$validate = $gwRef->getMethod('validateJwtToken');
$validate->setAccessible(true);
$now = time();
$validToken = makeJwt(['alg' => 'HS256', 'typ' => 'JWT'], ['sub' => 7, 'exp' => $now + 600, 'roles' => ['admin']], $secret);
$payload = $validate->invoke($gw, $validToken);
check('合法 HS256 令牌验证通过', is_array($payload) && (int)$payload['sub'] === 7);
check('签名被篡改的令牌被拒', $validate->invoke($gw, $validToken . 'x') === null);
$noneToken = b64url(json_encode(['alg' => 'none'])) . '.' . b64url(json_encode(['sub' => 1, 'exp' => $now + 600])) . '.';
check('alg=none 降级令牌被拒', $validate->invoke($gw, $noneToken) === null);
$expiredToken = makeJwt(['alg' => 'HS256'], ['sub' => 1, 'exp' => $now - 10], $secret);
check('过期令牌被拒', $validate->invoke($gw, $expiredToken) === null);
$noExpToken = makeJwt(['alg' => 'HS256'], ['sub' => 1], $secret);
check('缺少 exp 的令牌被拒', $validate->invoke($gw, $noExpToken) === null);

$hasRole = $gwRef->getMethod('hasRole'); $hasRole->setAccessible(true);
$hasPerm = $gwRef->getMethod('hasPermission'); $hasPerm->setAccessible(true);
$checkAccess = $gwRef->getMethod('checkPathAccess'); $checkAccess->setAccessible(true);
check('角色数组匹配', $hasRole->invoke($gw, ['roles' => ['admin', 'user']], 'admin') === true);
check('角色逗号字符串匹配', $hasRole->invoke($gw, ['roles' => 'user,admin'], 'admin') === true);
check('无角色不匹配', $hasRole->invoke($gw, ['roles' => ['user']], 'admin') === false);
check('权限匹配', $hasPerm->invoke($gw, ['permissions' => ['auth:access']], 'auth:access') === true);
check('/admin 需要 admin 角色', $checkAccess->invoke($gw, '/admin/users', ['roles' => ['user']]) === false);
check('/admin 放行 admin 角色', $checkAccess->invoke($gw, '/admin/users', ['roles' => ['admin']]) === true);
check('/auth 需要 auth:access 权限', $checkAccess->invoke($gw, '/auth/refresh', ['permissions' => []]) === false);
check('普通路径默认允许', $checkAccess->invoke($gw, '/device/list', []) === true);

echo "\n== 4. 前端静态引用完整性 ==\n";
$menu = file_get_contents($public . '/js/menu.js');
preg_match_all('/href="([^"#]+\.html)"/', $menu, $m);
$missingMenuLinks = [];
foreach (array_unique($m[1]) as $href) {
    if (!is_file($public . '/' . $href)) $missingMenuLinks[] = $href;
}
check('menu.js 菜单链接对应的页面全部存在', empty($missingMenuLinks), implode(', ', $missingMenuLinks));
check('系统日志页 logs.html 存在且引入 menu.js/security.js/mobile-adaptation.css',
    is_file($public . '/logs.html')
    && strpos(file_get_contents($public . '/logs.html'), 'js/menu.js') !== false
    && strpos(file_get_contents($public . '/logs.html'), 'js/security.js') !== false
    && strpos(file_get_contents($public . '/logs.html'), 'css/mobile-adaptation.css') !== false);

$htmlFiles = glob($public . '/*.html');
$missingAssets = [];
foreach ($htmlFiles as $file) {
    $html = file_get_contents($file);
    preg_match_all('/(?:src|href)="([^"]+)"/', $html, $am);
    foreach ($am[1] as $url) {
        if ($url === '' || $url[0] === '#' || preg_match('#^(https?:)?//#i', $url)) continue;
        if (preg_match('#^(mailto:|javascript:|data:|tel:)#i', $url)) continue;
        // skip template placeholders in inline JS strings
        if (strpos($url, '${') !== false || strpos($url, '{{') !== false) continue;
        $path = parse_url($url, PHP_URL_PATH);
        if (!$path) continue;
        if (!preg_match('#\.(html|css|js|png|jpg|jpeg|gif|svg|ico|json|webmanifest|woff2?|ttf)$#i', $path)) continue;
        $target = $public . '/' . ltrim($path, '/');
        if (!is_file($target)) $missingAssets[] = basename($file) . ' -> ' . $url;
    }
}
check('HTML 中引用的本地静态资源均存在', empty($missingAssets), implode('; ', array_slice(array_unique($missingAssets), 0, 6)));

$sw = file_get_contents($public . '/service-worker.js');
if (preg_match('/const ASSETS_TO_CACHE = \[(.*?)\];/s', $sw, $sm)) {
    preg_match_all("/'([^']+)'/", $sm[1], $assets);
    $missingSw = [];
    foreach ($assets[1] as $a) {
        if ($a === '/') continue;
        if (preg_match('#^https?://#', $a)) { $missingSw[] = "远端资源不应预缓存: $a"; continue; }
        if (!is_file($public . '/' . ltrim($a, '/'))) $missingSw[] = $a;
    }
    check('service-worker 预缓存列表与本地文件一致', empty($missingSw), implode(', ', array_slice($missingSw, 0, 6)));
} else {
    check('service-worker 预缓存列表可解析', false);
}

echo "\n== 5. 本轮安全/移动端修复约束 ==\n";
$sec = file_get_contents($public . '/js/security.js');
check('security.js 包含 api_key → Authorization 头迁移', strpos($sec, 'installApiKeyHeaderMigration') !== false && strpos($sec, "headers.set('Authorization'") !== false);
$apiPages = [];
foreach ($htmlFiles as $file) {
    $html = file_get_contents($file);
    if (strpos($html, 'api_key=') !== false) {
        $apiPages[] = basename($file);
        if (strpos($html, 'js/security.js') === false) $missingAssets[] = basename($file) . ' 使用 api_key 但未引入 security.js';
    }
}
check('所有在 URL 拼 api_key 的页面都加载了 security.js（运行时转为 Bearer 头）',
    count($apiPages) > 0 && strpos(implode(',', $apiPages), 'system.html') !== false && count(array_filter($apiPages, function ($p) use ($public) {
        return strpos(file_get_contents($public . '/' . $p), 'js/security.js') === false;
    })) === 0,
    '页面: ' . implode(', ', $apiPages));

check('menu.js showNotification 不再把消息拼进 innerHTML', strpos($menu, 'document.createTextNode') !== false && strpos($menu, '${message}') === false);
check('menu.js 提供移动端 .main-sidebar.open 开关', strpos($menu, "classList.toggle('open')") !== false);
check('menu.js 菜单默认含设备管理/日志等真实页面', strpos($menu, 'dashboard.html') !== false && strpos($menu, 'logs.html') !== false);
$corePages = ['system.html', 'config.html', 'api-docs.html', 'index.html', 'register.html', 'offline.html'];
$missingMobile = [];
foreach ($corePages as $p) {
    if (strpos(file_get_contents($public . '/' . $p), 'css/mobile-adaptation.css') === false) $missingMobile[] = $p;
}
check('核心页面均引入 mobile-adaptation.css', empty($missingMobile), implode(', ', $missingMobile));
$devices = file_get_contents($public . '/devices.html');
check('设备编辑不再为空壳 alert', strpos($devices, '编辑设备功能待实现') === false && strpos($devices, "'/api/user/device'") !== false);

echo "\n========================================\n";
echo "总计: $total 项，通过: " . ($total - $failed) . "，失败: $failed\n";
if ($failed > 0) {
    echo "失败列表:\n - " . implode("\n - ", $failures) . "\n";
    exit(1);
}
exit(0);
