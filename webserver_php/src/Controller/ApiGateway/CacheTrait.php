<?php
// 由 ApiGatewayController 拆分出的网关职责：CacheTrait

namespace InkClock\Controller\ApiGateway;

trait CacheTrait {
    // 生成请求缓存键 | Generate request cache key
    // @param string $apiPath API路径 | API path
    // @param string $method 请求方法 | Request method
    // @param string $body 请求体 | Request body
    // @return string 缓存键 | Cache key
    private function generateCacheKey($apiPath, $method, $body) {
        if ($method === 'GET') {
            $queryString = $_SERVER['QUERY_STRING'] ?? '';
            return md5($method . ':' . $apiPath . '?' . $queryString);
        }
        return md5($method . ':' . $apiPath . ':' . $body);
    }

    // 获取缓存响应 | Get cached response
    // @param string $cacheKey 缓存键 | Cache key
    // @return array|null 缓存响应或未找到时为null | Cached response or null if not found
    private function getCachedResponse($cacheKey) {
        if (isset($this->requestCache[$cacheKey])) {
            $cachedItem = $this->requestCache[$cacheKey];
            if (time() - $cachedItem['timestamp'] < $this->cacheExpiry) {
                return $cachedItem['response'];
            } else {
                // 缓存已过期，移除 | Cache expired, remove
                unset($this->requestCache[$cacheKey]);
            }
        }
        return null;
    }

    // 缓存响应 | Cache response
    // @param string $cacheKey 缓存键 | Cache key
    // @param array $response 响应数据 | Response data
    private function cacheResponse($cacheKey, $response) {
        $this->requestCache[$cacheKey] = [
            'timestamp' => time(),
            'response' => $response
        ];
        
        // 限制缓存大小 | Limit cache size
        if (count($this->requestCache) > 100) {
            // 移除最旧的缓存项 | Remove oldest cache item
            reset($this->requestCache);
            unset($this->requestCache[key($this->requestCache)]);
        }
    }

    // 检查速率限制 | Check rate limit
    // @param string $apiPath API路径 | API path
    // @return bool 请求是否被允许 | Whether request is allowed
    private function checkRateLimit($apiPath) {
        // 静态变量存储速率限制 | Static variable to store rate limits
        static $rateLimits = [];
        
        $clientIp = $_SERVER['REMOTE_ADDR'] ?? '';
        $key = $clientIp . ':' . $apiPath;
        $now = time();
        $window = 60; // 时间窗口（秒） | Time window in seconds
        $limit = 100; // 窗口内最大请求数 | Maximum requests per window
        
        if (!isset($rateLimits[$key])) {
            $rateLimits[$key] = [];
        }
        
        // 清理旧请求 | Clean up old requests
        $rateLimits[$key] = array_filter($rateLimits[$key], function($timestamp) use ($now, $window) {
            return $now - $timestamp < $window;
        });
        
        if (count($rateLimits[$key]) >= $limit) {
            // 超出速率限制 | Rate limit exceeded
            $this->logger->warning('API Gateway Rate Limit Exceeded', [
                'api_path' => $apiPath,
                'client_ip' => $clientIp,
                'current_requests' => count($rateLimits[$key]),
                'limit' => $limit
            ]);
            return false;
        }
        
        // 添加当前请求时间戳 | Add current request timestamp
        $rateLimits[$key][] = $now;
        return true;
    }

    // 更新指标 | Update metrics
    // @param string $apiPath API路径 | API path
    // @param string $method 请求方法 | Request method
    // @param int $statusCode 状态码 | Status code
    // @param float $processingTime 处理时间 | Processing time
    private function updateMetrics($apiPath, $method, $statusCode, $processingTime) {
        $this->logger->debug('API Gateway Metrics', [
            'api_path' => $apiPath,
            'method' => $method,
            'status_code' => $statusCode,
            'processing_time' => round($processingTime, 4)
        ]);
    }
}
