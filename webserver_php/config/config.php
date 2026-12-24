<?php
/**
 * WebServer配置文件
 */

// 加载环境变量
if (!function_exists('loadEnvironmentVariables')) {
    function loadEnvironmentVariables() {
        $envFile = __DIR__ . '/../.env';
        if (file_exists($envFile)) {
            $lines = file($envFile, FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES);
            foreach ($lines as $line) {
                // 跳过注释
                if (strpos($line, '#') === 0) {
                    continue;
                }
                list($name, $value) = explode('=', $line, 2);
                $name = trim($name);
                $value = trim($value, "'\"");
                putenv("$name=$value");
                $_ENV[$name] = $value;
            }
        }
    }
}

// 加载环境变量
loadEnvironmentVariables();

// 获取环境变量，带默认值
if (!function_exists('env')) {
    function env($name, $default = null) {
        return getenv($name) !== false ? getenv($name) : $default;
    }
}

// 数据库配置
$config = array(
    'db' => array(
        'host' => env('DB_HOST', 'localhost'),
        'port' => (int)env('DB_PORT', 3306),
        'user' => env('DB_USER', 'root'),
        'password' => env('DB_PASSWORD', ''),
        'database' => env('DB_NAME', 'inkclock'),
        'charset' => env('DB_CHARSET', 'utf8mb4')
    ),
    'database' => array(
        'path' => env('SQLITE_PATH', __DIR__ . '/../db/inkclock.db')
    ),
    'api' => array(
        'secret_key' => env('API_SECRET_KEY', 'your_secret_key_here'),
        'version' => env('API_VERSION', 'v1'),
        'max_requests_per_minute' => (int)env('API_MAX_REQUESTS', 100)
    ),
    'device' => array(
        'max_messages_per_device' => (int)env('DEVICE_MAX_MESSAGES', 20),
        'message_expire_days' => (int)env('DEVICE_MESSAGE_EXPIRE', 30)
    ),
    'log' => array(
        'level' => env('LOG_LEVEL', 'info'),
        'file_path' => env('LOG_FILE', __DIR__ . '/../logs/app.log'),
        'format' => env('LOG_FORMAT', 'text'), // text, json
        'rotation' => env('LOG_ROTATION', true),
        'rotation_strategy' => env('LOG_ROTATION_STRATEGY', 'size'), // size, daily, hourly
        'max_file_size' => (int)env('LOG_MAX_FILE_SIZE', 10485760), // 10MB
        'max_backup_files' => (int)env('LOG_MAX_BACKUP_FILES', 7),
        'console_output' => env('LOG_CONSOLE_OUTPUT', false),
        'date_format' => env('LOG_DATE_FORMAT', 'Y-m-d H:i:s.u')
    ),
    'cache' => array(
        'dir' => env('CACHE_DIR', __DIR__ . '/../cache'),
        'expire' => (int)env('CACHE_EXPIRE', 3600)
    ),
    'middleware' => array(
        'rate_limit' => array(
            'enabled' => env('RATE_LIMIT_ENABLED', true),
            'default_limit' => (int)env('RATE_LIMIT_DEFAULT', 60),
            'default_window' => (int)env('RATE_LIMIT_WINDOW', 60)
        )
    ),
    // JWT 配置
    //
    // 补这一段的原因：ApiGatewayController::initJwtConfig() 里有
    //     $this->jwtExpiration = $config->get('jwt_expiration') ?? 3600;
    // 但配置数组里从来没有 jwt_expiration 这个键，所以 get() 恒返回 null，
    // 永远走 3600 兜底 —— .env 里的 JWT_EXPIRATION 是一行死配置。
    // （jwt_secret 同理，一直被 resolveJwtSecret() 兜住，绕过了配置系统。）
    //
    // 注意 Config::overrideConfigRecursive() 只会覆盖"已存在的键"，
    // 所以必须先在这里声明，环境变量才有地方落地。
    'jwt' => array(
        'secret'     => env('JWT_SECRET', ''),
        'expiration' => (int)env('JWT_EXPIRATION', 3600),
    )
);

// 生成设备唯一标识
if (!function_exists('generateDeviceId')) {
    function generateDeviceId() {
        return bin2hex(random_bytes(16));
    }
}

// 生成消息唯一标识
if (!function_exists('generateMessageId')) {
    function generateMessageId() {
        return bin2hex(random_bytes(16));
    }
}

// 返回配置数组
return $config;
?>