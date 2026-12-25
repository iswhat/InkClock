<?php
// 由 ApiGatewayController 拆分出的网关职责：RequestGuardTrait

namespace InkClock\Controller\ApiGateway;

trait RequestGuardTrait {
    // 过滤敏感头信息 | Filter sensitive headers
    // @param array $headers 请求头 | Request headers
    // @return array 过滤后的头信息 | Filtered headers
    private function filterSensitiveHeaders($headers) {
        // 敏感头列表 | Sensitive headers list
        $sensitiveHeaders = ['Authorization', 'X-API-Key', 'Cookie'];
        $filteredHeaders = [];
        
        foreach ($headers as $name => $value) {
            if (in_array($name, $sensitiveHeaders)) {
                // 替换敏感头值 | Replace sensitive header value
                $filteredHeaders[$name] = '***';
            } else {
                $filteredHeaders[$name] = $value;
            }
        }
        
        return $filteredHeaders;
    }

    // 过滤请求体中的敏感数据 | Filter sensitive data in request body
    // @param string $body 请求体 | Request body
    // @return string 过滤后的请求体 | Filtered body
    private function filterSensitiveData($body) {
        if (empty($body)) {
            return $body;
        }
        
        $data = json_decode($body, true);
        if (json_last_error() === JSON_ERROR_NONE) {
            // 敏感字段列表 | Sensitive fields list
            $sensitiveFields = ['password', 'token', 'api_key', 'auth'];
            foreach ($sensitiveFields as $field) {
                if (isset($data[$field])) {
                    // 替换敏感字段值 | Replace sensitive field value
                    $data[$field] = '***';
                }
            }
            return json_encode($data);
        }
        
        return $body;
    }

    // 验证请求安全性 | Validate request security
    // @param string $apiPath API路径 | API path
    // @param string $method 请求方法 | Request method
    // @param array $headers 请求头 | Request headers
    // @return bool 请求是否有效 | Whether request is valid
    private function validateRequest($apiPath, $method, $headers) {
        $clientIp = $_SERVER['REMOTE_ADDR'] ?? '';
        
        // 允许的HTTP方法列表 | Allowed HTTP methods list
        $allowedMethods = ['GET', 'POST', 'PUT', 'DELETE', 'PATCH', 'OPTIONS'];
        if (!in_array($method, $allowedMethods)) {
            // 无效HTTP方法 | Invalid HTTP method
            $this->logger->warning('API Gateway Invalid HTTP Method', [
                'api_path' => $apiPath,
                'method' => $method,
                'allowed_methods' => $allowedMethods
            ]);
            return false;
        }
        
        // 处理 OPTIONS 请求 | Handle OPTIONS requests
        if ($method === 'OPTIONS') {
            return true;
        }
        
        // 保护路径需要认证 | Protected paths require authentication
        if (strpos($apiPath, '/auth') === 0 || strpos($apiPath, '/admin') === 0 || strpos($apiPath, '/system') === 0) {
            // 尝试 JWT 认证 | Try JWT authentication
            $token = $this->getJwtToken($headers);
            if ($token) {
                $payload = $this->validateJwtToken($token);
                if ($payload) {
                    // 检查访问权限 | Check access permission
                    if (!$this->checkPathAccess($apiPath, $payload)) {
                        $this->logger->warning('JWT authorization failed', [
                            'api_path' => $apiPath,
                            'client_ip' => $clientIp,
                            'user_id' => $payload['sub'] ?? 'unknown'
                        ]);
                        return false;
                    }
                    
                    // JWT 认证和授权成功 | JWT authentication and authorization successful
                    $this->logger->debug('JWT authentication and authorization successful', [
                        'api_path' => $apiPath,
                        'client_ip' => $clientIp,
                        'user_id' => $payload['sub'] ?? 'unknown'
                    ]);
                    return true;
                }
            }
            
            // JWT 认证失败，尝试 API 密钥认证 | JWT authentication failed, try API key authentication
            $apiKey = $headers['X-API-Key'] ?? $headers['x-api-key'] ?? '';
            if (empty($apiKey)) {
                // 缺少认证信息 | Missing authentication
                $this->logger->warning('API Gateway Missing Authentication', [
                    'api_path' => $apiPath,
                    'client_ip' => $clientIp
                ]);
                return false;
            }
            
            try {
                $validApiKey = $this->container->get('config')['api_key'] ?? '';
                if (empty($validApiKey)) {
                    // 配置中缺少有效API密钥 | Missing valid API key in config
                    $this->logger->warning('API Gateway Missing Valid API Key in Config');
                    return false;
                }

                // 修复：使用hash_equals进行时序安全的比较，防止时序攻击
                if (!hash_equals($validApiKey, $apiKey)) {
                    // 无效API密钥 | Invalid API key
                    $this->logger->warning('API Gateway Invalid API Key', [
                        'api_path' => $apiPath,
                        'client_ip' => $clientIp
                    ]);
                    return false;
                }
                
                // API 密钥认证成功 | API key authentication successful
                return true;
            } catch (\Exception $e) {
                // API密钥验证错误 | API key validation error
                $this->logger->error('API Gateway API Key Validation Error', [
                    'error' => $e->getMessage()
                ]);
                return false;
            }
        }
        
        // 公开路径白名单：仅这些前缀允许匿名访问，其余一律要求认证
        // Public path allow-list: only these prefixes may be accessed anonymously.
        foreach ($this->gatewayPublicPaths as $publicPath) {
            if (strpos($apiPath, $publicPath) === 0) {
                return true;
            }
        }

        // 默认拒绝：非白名单路径必须通过认证 | Default deny
        $this->logger->warning('API Gateway Unauthorized Path (default deny)', [
            'api_path' => $apiPath,
            'method' => $method,
            'client_ip' => $clientIp
        ]);
        return false;
    }

    // 发送错误响应 | Send error response
    // @param int $statusCode 状态码 | Status code
    // @param string $message 错误信息 | Error message
    private function sendErrorResponse($statusCode, $message) {
        $response = [
            'status' => $statusCode,
            'headers' => ['Content-Type' => 'application/json'],
            'body' => json_encode(['success' => false, 'message' => $message])
        ];
        
        $this->sendResponse($response);
    }

    // 发送响应 | Send response
    // @param array $response 响应数据 | Response data
    protected function sendResponse($response) {
        // 设置HTTP状态码 | Set HTTP status code
        http_response_code($response['status']);
        
        // 添加 CORS 头 | Add CORS headers
        $corsHeaders = [
            'Access-Control-Allow-Origin' => '*',
            'Access-Control-Allow-Methods' => 'GET, POST, PUT, DELETE, PATCH, OPTIONS',
            'Access-Control-Allow-Headers' => 'Content-Type, Authorization, X-API-Key, X-Requested-With, X-Trace-ID, X-Span-ID',
            'Access-Control-Max-Age' => '3600'
        ];
        
        // 添加追踪头 | Add tracing headers
        $tracingHeaders = $this->getTracingHeaders();
        
        // 合并所有头 | Merge all headers
        $response['headers'] = array_merge($corsHeaders, $tracingHeaders, $response['headers']);
        
        // 处理 OPTIONS 请求 | Handle OPTIONS requests
        if ($_SERVER['REQUEST_METHOD'] ?? '' === 'OPTIONS') {
            $response['status'] = 204;
            $response['body'] = '';
        }
        
        // 设置响应头 | Set response headers
        foreach ($response['headers'] as $name => $value) {
            header($name . ': ' . $value);
        }
        
        // 输出响应体 | Output response body
        echo $response['body'];
        
        // 终止脚本执行 | Terminate script execution
        exit;
    }
}
