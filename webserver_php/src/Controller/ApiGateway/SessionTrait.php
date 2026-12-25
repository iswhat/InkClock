<?php
// 由 ApiGatewayController 拆分出的网关职责：SessionTrait

namespace InkClock\Controller\ApiGateway;

trait SessionTrait {
    // 初始化会话配置 | Initialize session configuration
    private function initSessionConfig() {
        try {
            $config = $this->container->get('config');
            $sessionConfig = [];
            if (method_exists($config, 'get')) {
                $sessionConfig = $config->get('session') ?? [];
            } else {
                $sessionConfig = $config['session'] ?? [];
            }
            $this->sessionConfig = array_merge(
                $this->sessionConfig,
                $sessionConfig
            );
        } catch (\Exception $e) {
            $this->logger->warning('Failed to load session config, using defaults', [
                'error' => $e->getMessage()
            ]);
        }
    }

    // 创建会话 | Create session
    // @param array $userData 用户数据 | User data
    // @return array 会话数据 | Session data
    public function createSession($userData) {
        // 初始化会话配置 | Initialize session config if not already done
        if (empty($this->sessionConfig['expiration'])) {
            $this->initSessionConfig();
        }
        
        // 生成会话 ID | Generate session ID
        $sessionId = bin2hex(random_bytes(16));
        
        // 生成 JWT 令牌 | Generate JWT token
        $payload = [
            'sub' => $userData['id'] ?? '',
            'user' => $userData,
            'exp' => time() + $this->sessionConfig['expiration'],
            'iat' => time(),
            'jti' => $sessionId
        ];
        
        $token = $this->generateJwtToken($payload);
        
        // 保存会话 | Save session
        $this->activeSessions[$sessionId] = [
            'session_id' => $sessionId,
            'user_data' => $userData,
            'token' => $token,
            'created_at' => time(),
            'last_activity' => time(),
            'expires_at' => time() + $this->sessionConfig['expiration']
        ];
        
        $this->logger->info('Session created', [
            'session_id' => $sessionId,
            'user_id' => $userData['id'] ?? 'unknown'
        ]);
        
        return [
            'session_id' => $sessionId,
            'token' => $token,
            'user_data' => $userData,
            'expires_at' => $this->activeSessions[$sessionId]['expires_at']
        ];
    }

    // 生成 JWT 令牌 | Generate JWT token
    // @param array $payload JWT载荷 | JWT payload
    // @return string JWT令牌 | JWT token
    private function generateJwtToken($payload) {
        // 初始化 JWT 配置 | Initialize JWT config if not already done
        if (empty($this->jwtSecret)) {
            $this->initJwtConfig();
        }
        
        // 生成头部 | Generate header
        $header = json_encode(['alg' => 'HS256', 'typ' => 'JWT']);
        $headerEncoded = str_replace(['+', '/', '='], ['-', '_', ''], base64_encode($header));
        
        // 生成载荷 | Generate payload
        $payloadEncoded = str_replace(['+', '/', '='], ['-', '_', ''], base64_encode(json_encode($payload)));
        
        // 生成签名 | Generate signature
        $signature = hash_hmac('sha256', $headerEncoded . '.' . $payloadEncoded, $this->jwtSecret, true);
        $signatureEncoded = str_replace(['+', '/', '='], ['-', '_', ''], base64_encode($signature));
        
        // 生成令牌 | Generate token
        return $headerEncoded . '.' . $payloadEncoded . '.' . $signatureEncoded;
    }

    // 获取会话 | Get session
    // @param string $sessionId 会话 ID | Session ID
    // @return array|null 会话数据或未找到时为null | Session data or null if not found
    public function getSession($sessionId) {
        if (!isset($this->activeSessions[$sessionId])) {
            return null;
        }
        
        $session = $this->activeSessions[$sessionId];
        
        // 检查会话是否过期 | Check if session is expired
        if (time() > $session['expires_at']) {
            $this->deleteSession($sessionId);
            return null;
        }
        
        // 更新最后活动时间 | Update last activity time
        $session['last_activity'] = time();
        $this->activeSessions[$sessionId] = $session;
        
        return $session;
    }

    // 更新会话 | Update session
    // @param string $sessionId 会话 ID | Session ID
    // @param array $userData 用户数据 | User data
    // @return bool 是否更新成功 | Whether update was successful
    public function updateSession($sessionId, $userData) {
        $session = $this->getSession($sessionId);
        if (!$session) {
            return false;
        }
        
        // 更新会话数据 | Update session data
        $this->activeSessions[$sessionId]['user_data'] = array_merge(
            $session['user_data'],
            $userData
        );
        $this->activeSessions[$sessionId]['last_activity'] = time();
        
        $this->logger->info('Session updated', [
            'session_id' => $sessionId,
            'user_id' => $userData['id'] ?? $session['user_data']['id'] ?? 'unknown'
        ]);
        
        return true;
    }

    // 删除会话 | Delete session
    // @param string $sessionId 会话 ID | Session ID
    // @return bool 是否删除成功 | Whether deletion was successful
    public function deleteSession($sessionId) {
        if (isset($this->activeSessions[$sessionId])) {
            $userId = $this->activeSessions[$sessionId]['user_data']['id'] ?? 'unknown';
            unset($this->activeSessions[$sessionId]);
            
            $this->logger->info('Session deleted', [
                'session_id' => $sessionId,
                'user_id' => $userId
            ]);
            
            return true;
        }
        return false;
    }

    // 刷新会话 | Refresh session
    // @param string $sessionId 会话 ID | Session ID
    // @return array|null 刷新后的会话数据或刷新失败时为null | Refreshed session data or null if refresh failed
    public function refreshSession($sessionId) {
        $session = $this->getSession($sessionId);
        if (!$session) {
            return null;
        }
        
        // 生成新的 JWT 令牌 | Generate new JWT token
        $payload = [
            'sub' => $session['user_data']['id'] ?? '',
            'user' => $session['user_data'],
            'exp' => time() + $this->sessionConfig['expiration'],
            'iat' => time(),
            'jti' => $sessionId
        ];
        
        $newToken = $this->generateJwtToken($payload);
        
        // 更新会话 | Update session
        $this->activeSessions[$sessionId]['token'] = $newToken;
        $this->activeSessions[$sessionId]['last_activity'] = time();
        $this->activeSessions[$sessionId]['expires_at'] = time() + $this->sessionConfig['expiration'];
        
        $this->logger->info('Session refreshed', [
            'session_id' => $sessionId,
            'user_id' => $session['user_data']['id'] ?? 'unknown'
        ]);
        
        return [
            'session_id' => $sessionId,
            'token' => $newToken,
            'user_data' => $session['user_data'],
            'expires_at' => $this->activeSessions[$sessionId]['expires_at']
        ];
    }

    // 清除过期会话 | Cleanup expired sessions
    public function cleanupExpiredSessions() {
        $now = time();
        $cleanedCount = 0;
        
        foreach ($this->activeSessions as $sessionId => $session) {
            if ($now > $session['expires_at']) {
                $this->deleteSession($sessionId);
                $cleanedCount++;
            }
        }
        
        if ($cleanedCount > 0) {
            $this->logger->info('Cleaned up expired sessions', [
                'count' => $cleanedCount
            ]);
        }
    }
}
