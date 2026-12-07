<?php
/**
 * API 认证中间件 - 基于白名单的强制鉴权
 *
 * 设计原则：
 *  - 默认强制鉴权（fail-closed），只有显式列入白名单的公开接口才放行
 *  - 白名单仅包含登录、注册、找回密码等必须匿名可访问的端点
 *  - 静态资源在进入中间件链之前已被拦截，不经过此中间件
 */

namespace InkClock\Middleware;

use InkClock\Service\AuthService;
use InkClock\Utils\Logger;
use InkClock\Utils\Response;

class ApiAuthMiddleware implements MiddlewareInterface {
    private $authService;
    private $logger;
    private $response;

    /**
     * 无需认证即可访问的端点（method + path 前缀）
     */
    private static $publicEndpoints = [
        'POST /api/user/login',
        'POST /api/user/register',
        'POST /api/user/forgot-password',
        'POST /api/user/reset-password',
        'GET /api/system/health',
        'GET /api/system/version',
    ];

    public function __construct(AuthService $authService, Logger $logger, Response $response) {
        $this->authService = $authService;
        $this->logger = $logger;
        $this->response = $response;
    }

    /**
     * 判断当前请求是否属于公开端点
     */
    private function isPublicRequest($request) {
        $signature = $request['method'] . ' ' . $request['path'];
        foreach (self::$publicEndpoints as $endpoint) {
            if ($signature === $endpoint) {
                return true;
            }
        }
        return false;
    }

    /**
     * 从请求中提取 API Key
     */
    private function extractApiKey($request) {
        $headers = isset($request['headers']) ? $request['headers'] : [];

        // 兼容不同的头名称大小写
        foreach ($headers as $name => $value) {
            if (strcasecmp($name, 'X-API-Key') === 0) {
                return $value;
            }
            if (strcasecmp($name, 'Authorization') === 0) {
                // 支持 "Bearer <token>" 形式
                if (stripos($value, 'Bearer ') === 0) {
                    return trim(substr($value, 7));
                }
                return trim($value);
            }
        }

        if (isset($request['query']['api_key']) && $request['query']['api_key'] !== '') {
            return $request['query']['api_key'];
        }

        return '';
    }

    public function handle($request, $next) {
        // 公开端点直接放行
        if ($this->isPublicRequest($request)) {
            return $next($request);
        }

        $apiKey = $this->extractApiKey($request);
        $ipAddress = isset($request['ip']) ? $request['ip'] : '';

        if ($apiKey === '') {
            $this->logger->warning('缺少 API 密钥', [
                'path' => $request['path'],
                'method' => $request['method'],
                'ip' => $ipAddress
            ]);
            $this->response->unauthorized('缺少 API 密钥');
            return ['status_code' => 401];
        }

        $result = $this->authService->validateApiKey($apiKey, $ipAddress);

        if (!$result['success']) {
            $this->logger->warning('API 密钥无效', [
                'path' => $request['path'],
                'ip' => $ipAddress
            ]);
            $this->response->unauthorized('API 密钥无效');
            return ['status_code' => 401];
        }

        // 将当前用户注入请求上下文，供控制器使用
        $request['current_user'] = $result['user'];
        return $next($request);
    }
}
