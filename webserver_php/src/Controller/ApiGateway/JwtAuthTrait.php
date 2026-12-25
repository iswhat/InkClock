<?php
// 由 ApiGatewayController 拆分出的网关职责：JwtAuthTrait

namespace InkClock\Controller\ApiGateway;

trait JwtAuthTrait {
    // 初始化 JWT 配置 | Initialize JWT configuration
    /**
 * 解析 JWT 密钥 | Resolve JWT secret
 *
 * 优先级：环境变量 JWT_SECRET > 配置文件 jwt_secret > 本地生成的持久化随机密钥
 * 禁止使用固定默认值，避免令牌被伪造。
 */
private function resolveJwtSecret(): string {
    $envSecret = getenv('JWT_SECRET') ?: ($_ENV['JWT_SECRET'] ?? '');
    if (is_string($envSecret) && strlen($envSecret) >= 32) {
        return $envSecret;
    }

    // 回落：在 storage 下生成并持久化一次性随机密钥
    $secretFile = __DIR__ . '/../../storage/jwt_secret.key';
    if (is_file($secretFile)) {
        $existing = trim((string) file_get_contents($secretFile));
        if (strlen($existing) >= 32) {
            return $existing;
        }
    }

    try {
        $generated = bin2hex(random_bytes(32));
        $dir = dirname($secretFile);
        if (!is_dir($dir)) {
            @mkdir($dir, 0750, true);
        }
        if (@file_put_contents($secretFile, $generated, LOCK_EX) !== false) {
            @chmod($secretFile, 0600);
        }
        return $generated;
    } catch (\Throwable $e) {
        throw new \RuntimeException(
            'JWT_SECRET 未配置且无法生成随机密钥，请在 .env 中设置 JWT_SECRET（至少 32 位）'
        );
    }
}

    private function initJwtConfig() {
        try {
            $config = $this->container->get('config');

            // 配置结构是 ['jwt' => ['secret' => ..., 'expiration' => ...]]，
            // 见 config/config.php。原代码读的是顶层 'jwt_secret' / 'jwt_expiration'，
            // 而这两个键从未被定义，get() 恒返回 null —— 于是 JWT 过期时间永远是
            // 3600 兜底，.env 的 JWT_EXPIRATION 完全不起作用。
            $jwt = null;
            if (method_exists($config, 'get')) {
                $jwt = $config->get('jwt');
            } elseif (is_array($config)) {
                $jwt = $config['jwt'] ?? null;
            }

            if (is_array($jwt)) {
                $secret = $jwt['secret'] ?? '';
                $this->jwtSecret = ($secret !== '') ? $secret : $this->resolveJwtSecret();
                $this->jwtExpiration = (int)($jwt['expiration'] ?? 3600);
            } else {
                // 配置结构异常时保留原有兜底路径，不让 JWT 直接不可用
                $this->jwtSecret = $this->resolveJwtSecret();
                $this->jwtExpiration = 3600;
            }
        } catch (\Exception $e) {
            $this->logger->warning('Failed to load JWT config, using defaults', [
                'error' => $e->getMessage()
            ]);
        }
    }

    // 从请求中获取 JWT 令牌 | Get JWT token from request
    // @param array $headers 请求头 | Request headers
    // @return string|null JWT令牌或未找到时为null | JWT token or null if not found
    private function getJwtToken($headers) {
        $authorizationHeader = $headers['Authorization'] ?? $headers['authorization'] ?? '';
        if (preg_match('/^Bearer\s+(.*)$/', $authorizationHeader, $matches)) {
            return $matches[1];
        }
        return null;
    }

    // 验证 JWT 令牌 | Validate JWT token
    // @param string $token JWT令牌 | JWT token
    // @return array|null 解码后的JWT数据或验证失败时为null | Decoded JWT data or null if validation fails
    private function validateJwtToken($token) {
        try {
            // 初始化 JWT 配置 | Initialize JWT config if not already done
            if (empty($this->jwtSecret)) {
                $this->initJwtConfig();
            }
            
            // 解析 JWT 令牌 | Parse JWT token
            $parts = explode('.', $token);
            if (count($parts) !== 3) {
                return null;
            }
            
            // base64url 解码（补足 padding）| base64url decode with padding
            $b64url = function ($seg) {
                $seg = strtr((string)$seg, '-_', '+/');
                $pad = strlen($seg) % 4;
                if ($pad) {
                    $seg .= str_repeat('=', 4 - $pad);
                }
                $raw = base64_decode($seg, true);
                return $raw === false ? null : json_decode($raw, true);
            };
            $header = $b64url($parts[0]);
            $payload = $b64url($parts[1]);
            if (!is_array($header) || !is_array($payload)) {
                return null;
            }
            
            // 仅接受 HS256，拒绝 alg=none 等降级 | only HS256 accepted
            if (strtoupper((string)($header['alg'] ?? '')) !== 'HS256') {
                return null;
            }
            
            // 检查签名（恒定时间比较）| Verify signature in constant time
            $signature = hash_hmac('sha256', $parts[0] . '.' . $parts[1], $this->jwtSecret, true);
            $encodedSignature = str_replace(['+', '/', '='], ['-', '_', ''], base64_encode($signature));
            
            if (!hash_equals($encodedSignature, (string)$parts[2])) {
                return null;
            }
            
            // 必须携带过期时间，缺失即视为无效 | exp is mandatory
            if (!isset($payload['exp']) || time() > (int)$payload['exp']) {
                return null;
            }
            
            return $payload;
        } catch (\Exception $e) {
            $this->logger->warning('JWT validation failed', [
                'error' => $e->getMessage()
            ]);
            return null;
        }
    }

    // 检查用户是否具有指定角色 | Check if user has specified role
    // @param array $payload JWT载荷 | JWT payload
    // @param string $role 角色名称 | Role name
    // @return bool 是否具有该角色 | Whether user has the role
    private function hasRole($payload, $role) {
        $roles = $payload['roles'] ?? [];
        if (is_string($roles)) {
            $roles = explode(',', $roles);
        }
        return in_array($role, $roles);
    }

    // 检查用户是否具有指定权限 | Check if user has specified permission
    // @param array $payload JWT载荷 | JWT payload
    // @param string $permission 权限名称 | Permission name
    // @return bool 是否具有该权限 | Whether user has the permission
    private function hasPermission($payload, $permission) {
        $permissions = $payload['permissions'] ?? [];
        if (is_string($permissions)) {
            $permissions = explode(',', $permissions);
        }
        return in_array($permission, $permissions);
    }

    // 检查用户是否具有访问路径的权限 | Check if user has access to path
    // @param string $apiPath API路径 | API path
    // @param array $payload JWT载荷 | JWT payload
    // @return bool 是否具有访问权限 | Whether user has access
    private function checkPathAccess($apiPath, $payload) {
        // 定义路径访问规则 | Define path access rules
        $accessRules = [
            '/admin' => ['role' => 'admin'],
            '/system' => ['role' => 'admin'],
            '/auth' => ['permission' => 'auth:access']
        ];
        
        // 检查路径匹配 | Check path matches
        foreach ($accessRules as $pathPattern => $rule) {
            if (strpos($apiPath, $pathPattern) === 0) {
                if (isset($rule['role']) && !$this->hasRole($payload, $rule['role'])) {
                    return false;
                }
                if (isset($rule['permission']) && !$this->hasPermission($payload, $rule['permission'])) {
                    return false;
                }
            }
        }
        
        return true;
    }
}
