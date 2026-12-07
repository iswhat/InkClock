<?php
/**
 * 环境变量加载器
 * 从 .env 文件读取配置并加载到环境变量
 */

namespace InkClock\Utils;

class EnvLoader {
    /**
     * 加载 .env 文件
     * @param string $path .env 文件路径
     * @return bool 是否成功加载
     */
    public static function load($path = null) {
        if ($path === null) {
            $path = dirname(__DIR__, 2) . '/.env';
        }
        
        if (!file_exists($path)) {
            // .env 文件不存在，创建示例文件
            self::createSampleEnv($path);
            return false;
        }
        
        $lines = file($path, FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES);
        
        foreach ($lines as $line) {
            // 跳过注释行
            if (strpos(trim($line), '#') === 0) {
                continue;
            }
            
            // 解析 KEY=VALUE 格式
            if (strpos($line, '=') !== false) {
                list($key, $value) = explode('=', $line, 2);
                $key = trim($key);
                $value = trim($value);
                
                // 移除引号
                $value = self::removeQuotes($value);
                
                // 设置环境变量
                if (!empty($key)) {
                    putenv("$key=$value");
                    $_ENV[$key] = $value;
                }
            }
        }
        
        // 首次启动或密钥缺失时，自动生成并写回 .env
        self::bootstrapSecrets($path);
        
        return true;
    }
    
    /**
     * 确保关键密钥存在；缺失则生成随机值并持久化到 .env
     * 生成的值会打印到 STDOUT（仅首次），便于管理员记录
     * @param string $path .env 路径
     */
    public static function bootstrapSecrets($path) {
        $secrets = [];
        
        // 随机密码：剔除易混字符（0/O/1/l/I）
        $alphabet = '23456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz!@#$%^&*';
        $generated = [];
        
        $need = [
            'WEB_SERVER_DEFAULT_PASSWORD' => function () use ($alphabet) {
                $pwd = '';
                $max = strlen($alphabet) - 1;
                for ($i = 0; $i < 16; $i++) {
                    $pwd .= $alphabet[random_int(0, $max)];
                }
                return $pwd;
            },
            'API_KEY'   => function () { return bin2hex(random_bytes(32)); },
            'API_SECRET'=> function () { return bin2hex(random_bytes(32)); },
            // JWT 签名密钥：至少 32 字符，避免使用可预测的默认值
            'JWT_SECRET'=> function () { return bin2hex(random_bytes(32)); },
        ];
        
        foreach ($need as $key => $generator) {
            $current = '';
            if (isset($_ENV[$key])) {
                $current = trim((string)$_ENV[$key]);
            } elseif (getenv($key) !== false) {
                $current = trim((string)getenv($key));
            }
            if ($current === '') {
                $val = $generator();
                $_ENV[$key] = $val;
                putenv("$key=$val");
                $generated[$key] = $val;
            }
        }
        
        if (empty($generated)) {
            return;
        }
        
        // 写回 .env
        $content = file_exists($path) ? file_get_contents($path) : '';
        foreach ($generated as $key => $val) {
            if (preg_match('/^' . preg_quote($key, '/') . '\s*=.*$/m', $content)) {
                $content = preg_replace(
                    '/^' . preg_quote($key, '/') . '\s*=.*$/m',
                    $key . '=' . $val,
                    $content
                );
            } else {
                $content .= "\n{$key}={$val}\n";
            }
        }
        
        // 原子写入：先写临时文件再重命名，避免写一半崩溃
        $tmp = $path . '.tmp';
        if (@file_put_contents($tmp, $content) !== false) {
            @rename($tmp, $path);
        }
        
        // 保存一份人类可读的初始凭据（不覆盖已有）
        $credDir = dirname($path) . '/storage';
        if (!is_dir($credDir)) {
            @mkdir($credDir, 0755, true);
        }
        $credFile = $credDir . '/initial_credentials.txt';
        if (!file_exists($credFile) && isset($generated['WEB_SERVER_DEFAULT_PASSWORD'])) {
            $username = isset($_ENV['WEB_SERVER_DEFAULT_USERNAME']) ? $_ENV['WEB_SERVER_DEFAULT_USERNAME'] : 'admin';
            $text  = "InkClock 初始凭据（首次启动自动生成）\n";
            $text .= "生成时间: " . date('Y-m-d H:i:s') . "\n";
            $text .= str_repeat('-', 50) . "\n";
            $text .= "管理员账号: {$username}\n";
            $text .= "管理员密码: {$generated['WEB_SERVER_DEFAULT_PASSWORD']}\n";
            $text .= "API_KEY   : {$generated['API_KEY']}\n";
            $text .= "API_SECRET: {$generated['API_SECRET']}\n";
            $text .= str_repeat('-', 50) . "\n";
            $text .= "请妥善保管，并在首次登录后修改密码。此文件不应提交到版本库。\n";
            @file_put_contents($credFile, $text);
        }
        
        // 提示到控制台
        if (PHP_SAPI === 'cli') {
            fwrite(STDOUT, "\n[InkClock] 已自动生成缺失的密钥并写入 .env\n");
            foreach ($generated as $k => $v) {
                fwrite(STDOUT, "  {$k}={$v}\n");
            }
            fwrite(STDOUT, "  初始凭据已保存到 storage/initial_credentials.txt\n\n");
        }
    }
    
    /**
     * 从环境变量获取值
     * @param string $key 键名
     * @param mixed $default 默认值
     * @return mixed 返回环境变量值或默认值
     */
    public static function get($key, $default = null) {
        $value = getenv($key);
        return $value === false ? $default : $value;
    }
    
    /**
     * 获取布尔值
     * @param string $key 键名
     * @param bool $default 默认值
     * @return bool 返回布尔值
     */
    public static function getBool($key, $default = false) {
        $value = self::get($key, $default ? 'true' : 'false');
        return in_array(strtolower($value), ['true', '1', 'yes', 'on']);
    }
    
    /**
     * 获取整数值
     * @param string $key 键名
     * @param int $default 默认值
     * @return int 返回整数值
     */
    public static function getInt($key, $default = 0) {
        return (int) self::get($key, $default);
    }
    
    /**
     * 获取浮点数值
     * @param string $key 键名
     * @param float $default 默认值
     * @return float 返回浮点数值
     */
    public static function getFloat($key, $default = 0.0) {
        return (float) self::get($key, $default);
    }
    
    /**
     * 移除字符串周围的引号
     * @param string $value 要处理的字符串
     * @return string 移除引号后的字符串
     */
    private static function removeQuotes($value) {
        if ((strpos($value, '"') === 0 && strrpos($value, '"') === strlen($value) - 1) ||
            (strpos($value, "'") === 0 && strrpos($value, "'") === strlen($value) - 1)) {
            return substr($value, 1, -1);
        }
        return $value;
    }
    
    /**
     * 创建示例 .env 文件
     * @param string $path 文件路径
     */
    private static function createSampleEnv($path) {
        $sampleContent = <<<EOT
# ========================================
# InkClock 环境变量配置文件
# ========================================
# 说明：复制此文件并重命名为 .env，然后根据实际需求修改配置值
# 注意：.env 文件包含敏感信息，请勿提交到版本控制系统！

# ========================================
# 数据库配置
# ========================================
DB_PATH=./db/inkclock.db
DB_CACHE_ENABLED=true
DB_CACHE_DEFAULT_EXPIRE=300

# ========================================
# Web 服务器配置
# ========================================
WEB_SERVER_HOST=0.0.0.0
WEB_SERVER_PORT=8080
WEB_SERVER_DEBUG=false

# ========================================
# 安全配置
# ========================================
# 首次启动时系统会自动生成随机密码并打印到控制台，
# 同时写入 .env 并记录到 storage/initial_credentials.txt。
# 此处留空表示"由系统生成"，不要手工填写固定值。
WEB_SERVER_DEFAULT_USERNAME=admin
WEB_SERVER_DEFAULT_PASSWORD=

# ========================================
# API 配置
# ========================================
# 留空则首次启动自动生成 64 位十六进制密钥
API_KEY=
API_SECRET=

# ========================================
# 日志配置
# ========================================
LOG_LEVEL=info
LOG_FORMAT=text
LOG_MAX_SIZE=10485760

# ========================================
# 其他配置
# ========================================
APP_ENV=production
APP_DEBUG=false
APP_URL=http://localhost:8080
EOT;
        
        file_put_contents($path, $sampleContent);
    }
}
