<?php
// 由 ApiGatewayController 拆分出的网关职责：RoutingTrait

namespace InkClock\Controller\ApiGateway;

trait RoutingTrait {
    // 解析API路径 | Parse API path
    // @param string $path 原始请求路径 | Original request path
    // @return string 解析后的API路径 | Parsed API path
    private function parseApiPath($path) {
        // 移除/api/gateway前缀 | Remove /api/gateway prefix
        $apiPath = preg_replace('#^/api/gateway#', '', $path);
        
        // 提取API版本 | Extract API version from path
        if (preg_match('#^/v([0-9]+)#', $apiPath, $matches)) {
            $this->apiVersion = 'v' . $matches[1];
            // 移除版本前缀 | Remove version prefix from path
            $apiPath = preg_replace('#^/v[0-9]+#', '', $apiPath);
        } else {
            // 使用默认版本 | Use default version
            $this->apiVersion = 'v1';
        }
        
        // 移除查询字符串 | Remove query string
        $apiPath = preg_replace('#\?.*$#', '', $apiPath);
        
        if (empty($apiPath)) {
            $apiPath = '/';
        } elseif (substr($apiPath, 0, 1) !== '/') {
            // 确保路径以/开头 | Ensure path starts with /
            $apiPath = '/' . $apiPath;
        }
        
        return $apiPath;
    }

    // 转发API请求 | Forward API request
    // @param string $apiPath API路径 | API path
    // @param string $method 请求方法 | Request method
    // @param array $headers 请求头 | Request headers
    // @param string $body 请求体 | Request body
    // @return array 响应数据 | Response data
    private function forwardRequest($apiPath, $method, $headers, $body) {
        try {
            // 本地控制器调用模式 | Local controller call mode
            // 获取转发目标 | Get forward target
            $target = $this->getForwardTarget($apiPath, $method);
            
            if (!$target) {
                // API路径未找到 | API path not found
                return [
                    'status' => 404,
                    'headers' => ['Content-Type' => 'application/json'],
                    'body' => json_encode(['success' => false, 'message' => 'API path not found'])
                ];
            }
            
            // 转换请求体 | Convert request body
            $convertedBody = $this->convertRequestBody($body, $target);
            
            // 调用控制器方法 | Call controller method
            return $this->callControllerMethod($target, $convertedBody);
        } catch (\Exception $e) {
            // 请求转发失败 | Request forwarding failed
            $this->logger->error('API Gateway Forward Error', [
                'error' => $e->getMessage(),
                'api_path' => $apiPath,
                'method' => $method
            ]);
            
            return [
                'status' => 502,
                'headers' => ['Content-Type' => 'application/json'],
                'body' => json_encode(['success' => false, 'message' => 'Request forwarding failed: ' . $e->getMessage()])
            ];
        }
    }

    // 调用远程服务 | Call remote service
    // @param array $service 服务配置 | Service configuration
    // @param string $apiPath API路径 | API path
    // @param string $method 请求方法 | Request method
    // @param array $headers 请求头 | Request headers
    // @param string $body 请求体 | Request body
    // @return array 响应数据 | Response data
    private function callRemoteService($service, $apiPath, $method, $headers, $body) {
        $url = $service['url'] ?? '';
        if (empty($url)) {
            throw new \Exception('Invalid service URL');
        }
        
        $serviceName = $service['name'] ?? $url;
        
        // 检查断路器状态 | Check circuit breaker state
        if (!$this->isServiceAllowed($serviceName)) {
            throw new \Exception('Circuit breaker is open, service temporarily unavailable');
        }
        
        $fullUrl = $url . $apiPath;
        if (!empty($_SERVER['QUERY_STRING'])) {
            $fullUrl .= '?' . $_SERVER['QUERY_STRING'];
        }
        
        try {
            $ch = curl_init($fullUrl);
            curl_setopt($ch, CURLOPT_RETURNTRANSFER, true);
            curl_setopt($ch, CURLOPT_CUSTOMREQUEST, $method);
            curl_setopt($ch, CURLOPT_TIMEOUT, 10);
            
            // 设置请求头 | Set request headers
            $curlHeaders = [];
            foreach ($headers as $name => $value) {
                $curlHeaders[] = $name . ': ' . $value;
            }
            curl_setopt($ch, CURLOPT_HTTPHEADER, $curlHeaders);
            
            // 设置请求体 | Set request body
            if (!empty($body)) {
                curl_setopt($ch, CURLOPT_POSTFIELDS, $body);
            }
            
            // 执行请求 | Execute request
            $responseBody = curl_exec($ch);
            $statusCode = curl_getinfo($ch, CURLINFO_HTTP_CODE);
            $responseHeaders = curl_getinfo($ch, CURLINFO_HEADER_OUT);
            curl_close($ch);
            
            // 解析响应头 | Parse response headers
            $parsedHeaders = [];
            foreach (explode("\r\n", $responseHeaders) as $headerLine) {
                if (strpos($headerLine, ':') !== false) {
                    list($name, $value) = explode(':', $headerLine, 2);
                    $parsedHeaders[trim($name)] = trim($value);
                }
            }
            
            $response = [
                'status' => $statusCode,
                'headers' => $parsedHeaders,
                'body' => $responseBody
            ];
            
            // 检查响应是否成功 | Check if response is successful
            $isSuccess = $statusCode >= 200 && $statusCode < 500;
            
            // 更新断路器状态 | Update circuit breaker state
            $this->updateCircuitBreakerState($serviceName, $isSuccess);
            
            return $response;
        } catch (\Exception $e) {
            // 更新断路器状态 | Update circuit breaker state on failure
            $this->updateCircuitBreakerState($serviceName, false);
            
            $this->logger->error('Remote service call failed', [
                'error' => $e->getMessage(),
                'service' => $serviceName,
                'api_path' => $apiPath,
                'method' => $method
            ]);
            throw $e;
        }
    }

    // 获取转发目标 | Get forward target
    // @param string $apiPath API路径 | API path
    // @param string $method 请求方法 | Request method
    // @return array|null 转发目标信息或未找到时为null | Forward target info or null if not found
    private function getForwardTarget($apiPath, $method) {
        // 静态变量存储路径映射 | Static variable to store path mappings
        static $pathMap = null;
        
        if ($pathMap === null) {
            // 初始化路径映射 | Initialize path mappings
            $pathMap = [
                // 版本无关的路径 | Version-independent paths
                '/health' => [
                    'controller' => 'HealthController',
                    'method' => 'check',
                    'params' => [],
                    'methods' => ['GET']
                ],
                '/' => [
                    'controller' => 'ApiGatewayController',
                    'method' => 'getGatewayInfo',
                    'params' => [],
                    'methods' => ['GET']
                ],
                // 设备相关路径 | Device related paths
                '/device/list' => [
                    'controller' => 'DeviceController',
                    'method' => 'getDevices',
                    'params' => [],
                    'methods' => ['GET']
                ],
                '/device' => [
                    'controller' => 'DeviceController',
                    'method' => 'getDevices',
                    'params' => [],
                    'methods' => ['GET']
                ],
                // 固件相关路径 | Firmware related paths
                '/firmware/list' => [
                    'controller' => 'FirmwareController',
                    'method' => 'getAllVersions',
                    'params' => [],
                    'methods' => ['GET']
                ],
                '/firmware' => [
                    'controller' => 'FirmwareController',
                    'method' => 'getAllVersions',
                    'params' => [],
                    'methods' => ['GET']
                ],
                // 用户相关路径 | User related paths
                '/user/info' => [
                    'controller' => 'UserController',
                    'method' => 'getInfo',
                    'params' => [],
                    'methods' => ['GET']
                ],
                '/user/devices' => [
                    'controller' => 'UserController',
                    'method' => 'getDevices',
                    'params' => [],
                    'methods' => ['GET']
                ],
                // 通知相关路径 | Notification related paths
                '/notification' => [
                    'controller' => 'NotificationController',
                    'method' => 'getNotifications',
                    'params' => [],
                    'methods' => ['GET']
                ],
                // 消息相关路径 | Message related paths
                '/message/recent' => [
                    'controller' => 'MessageController',
                    'method' => 'getMessages',
                    'params' => [],
                    'methods' => ['GET']
                ],
                '/message/list' => [
                    'controller' => 'MessageController',
                    'method' => 'getMessages',
                    'params' => [],
                    'methods' => ['GET']
                ],
                // 系统状态路径 | System status paths
                '/system/status' => [
                    'controller' => 'SystemController',
                    'method' => 'getSystemInfo',
                    'params' => [],
                    'methods' => ['GET']
                ]
            ];
        }
        
        // 构建版本特定的控制器类名前缀 | Build version-specific controller class name prefix
        $versionedControllers = [
            'v1' => '',  // v1 使用默认控制器 | v1 uses default controllers
            'v2' => 'V2\\',  // v2 使用 V2 命名空间下的控制器 | v2 uses controllers in V2 namespace
            'v3' => 'V3\\'   // v3 使用 V3 命名空间下的控制器 | v3 uses controllers in V3 namespace
        ];
        
        $controllerPrefix = $versionedControllers[$this->apiVersion] ?? '';
        
        foreach ($pathMap as $path => $target) {
            // 跳过包含参数的路径（暂时不支持） | Skip paths with parameters (not supported yet)
            if (strpos($path, '{') !== false) {
                continue;
            }
            
            if ($apiPath === $path) {
                if (empty($target['methods']) || in_array($method, $target['methods'])) {
                    // 添加版本前缀到控制器类名 | Add version prefix to controller class name
                    $versionedTarget = $target;
                    $versionedTarget['controller'] = $controllerPrefix . $target['controller'];
                    return $versionedTarget;
                } else {
                    // 方法不允许 | Method not allowed
                    $this->logger->warning('API Gateway Method Not Allowed', [
                        'api_path' => $apiPath,
                        'api_version' => $this->apiVersion,
                        'method' => $method,
                        'allowed_methods' => $target['methods']
                    ]);
                    return [
                        'controller' => 'ApiGatewayController',
                        'method' => 'methodNotAllowed',
                        'params' => ['allowedMethods' => $target['methods']]
                    ];
                }
            }
        }
        
        // 路径未找到 | Path not found
        $this->logger->warning('API Gateway Path Not Found', [
            'path' => $apiPath,
            'api_version' => $this->apiVersion,
            'method' => $method,
            'client_ip' => $_SERVER['REMOTE_ADDR'] ?? ''
        ]);
        
        return null;
    }

    // 获取网关信息 | Get gateway info
    // @param array $params 参数 | Parameters
    // @return array 响应数据 | Response data
    public function getGatewayInfo($params) {
        return [
            'success' => true,
            'message' => 'InkClock API Gateway',
            'version' => '1.0.0',
            'timestamp' => time()
        ];
    }

    // 方法不允许响应 | Method not allowed response
    // @param array $params 参数 | Parameters
    // @return array 响应数据 | Response data
    public function methodNotAllowed($params) {
        $allowedMethods = $params['allowedMethods'] ?? [];
        return [
            'status' => 405,
            'headers' => [
                'Content-Type' => 'application/json',
                'Allow' => implode(', ', $allowedMethods)
            ],
            'body' => json_encode([
                'success' => false,
                'message' => 'Method not allowed',
                'allowed_methods' => $allowedMethods
            ])
        ];
    }

    // 转换请求体 | Convert request body
    // @param string $body 原始请求体 | Original request body
    // @param array $target 转发目标 | Forward target
    // @return array 转换后的请求数据 | Converted request data
    private function convertRequestBody($body, $target) {
        $data = [];
        
        // 检查是否为文件上传请求 | Check if it's a file upload request
        $contentType = $_SERVER['CONTENT_TYPE'] ?? '';
        if (strpos($contentType, 'multipart/form-data') !== false) {
            // 处理文件上传 | Handle file uploads
            $data = $_POST ?? [];
            
            // 添加文件信息 | Add file information
            if (!empty($_FILES)) {
                $data['files'] = $_FILES;
            }
        } elseif (!empty($body)) {
            // 尝试JSON解析 | Try JSON parsing
            $data = json_decode($body, true);
            if (json_last_error() !== JSON_ERROR_NONE) {
                // JSON解析失败，尝试解析为表单数据 | JSON parsing failed, try parsing as form data
                parse_str($body, $data);
            }
        }
        
        // 处理路径参数 | Handle path parameters
        if (isset($target['params'])) {
            foreach ($target['params'] as $key => $value) {
                if (strpos($value, '{') === 0 && strpos($value, '}') === strlen($value) - 1) {
                    // 提取参数名 | Extract parameter name
                    $paramName = substr($value, 1, -1);
                    if (isset($data[$paramName])) {
                        // 替换参数值 | Replace parameter value
                        $target['params'][$key] = $data[$paramName];
                    }
                }
            }
        }
        
        // 合并参数 | Merge parameters
        return array_merge($target['params'] ?? [], $data);
    }

    // 调用控制器方法 | Call controller method
    // @param array $target 转发目标 | Forward target
    // @param array $data 请求数据 | Request data
    // @return array 响应数据 | Response data
    private function callControllerMethod($target, $data) {
        try {
            $startTime = microtime(true);
            
            // 构建控制器类名 | Build controller class name
            $controllerClass = 'InkClock\\Controller\\' . $target['controller'];
            
            if (!class_exists($controllerClass)) {
                throw new \Exception('Controller class not found: ' . $controllerClass);
            }
            
            $controller = null;
            try {
                // 尝试带容器参数实例化 | Try instantiation with container parameter
                $controller = new $controllerClass($this->container);
            } catch (\ArgumentCountError $e) {
                try {
                    // 尝试无参数实例化 | Try instantiation without parameters
                    $controller = new $controllerClass();
                } catch (\Exception $e2) {
                    // 控制器实例化错误 | Controller instantiation error
                    $this->logger->error('Controller instantiation error', [
                        'error' => $e2->getMessage(),
                        'controller' => $controllerClass
                    ]);
                    throw new \Exception('Failed to instantiate controller: ' . $controllerClass);
                }
            }
            
            $method = $target['method'];
            if (!method_exists($controller, $method)) {
                throw new \Exception('Method not found: ' . $method);
            }
            
            $result = null;
            
            // 使用反射获取方法参数 | Use reflection to get method parameters
            $reflection = new \ReflectionMethod($controllerClass, $method);
            $params = $reflection->getParameters();
            
            if (empty($params)) {
                // 无参数方法 | Method with no parameters
                $result = $controller->$method();
            } else if (count($params) === 1) {
                // 单参数方法 | Method with single parameter
                $result = $controller->$method($data);
            } else {
                // 多参数方法 | Method with multiple parameters
                $args = [];
                foreach ($params as $param) {
                    $paramName = $param->getName();
                    if (isset($data[$paramName])) {
                        $args[] = $data[$paramName];
                    } else if (isset($target['params'][$paramName])) {
                        $args[] = $target['params'][$paramName];
                    } else if ($param->isOptional()) {
                        $args[] = $param->getDefaultValue();
                    } else {
                        $args[] = null;
                    }
                }
                $result = call_user_func_array([$controller, $method], $args);
            }
            
            if (!is_array($result)) {
                // 确保结果是数组 | Ensure result is array
                $result = [
                    'success' => true,
                    'data' => $result
                ];
            }
            
            // 添加元数据 | Add metadata
            $result['meta'] = [
                'timestamp' => time(),
                'processing_time' => round(microtime(true) - $startTime, 4),
                'controller' => $target['controller'],
                'method' => $target['method']
            ];
            
            return [
                'status' => 200,
                'headers' => ['Content-Type' => 'application/json'],
                'body' => json_encode($result)
            ];
        } catch (\Exception $e) {
            // API网关错误 | API gateway error
            $this->logger->error('API Gateway Error', [
                'error' => $e->getMessage(),
                'trace' => $e->getTraceAsString(),
                'controller' => $target['controller'],
                'method' => $target['method']
            ]);
            
            return [
                'status' => 500,
                'headers' => ['Content-Type' => 'application/json'],
                'body' => json_encode(['success' => false, 'message' => 'API gateway error: ' . $e->getMessage()])
            ];
        }
    }

    // 动态添加路由 | Dynamically add route
    // @param string $path 路由路径 | Route path
    // @param array $target 路由目标 | Route target
    // @return bool 是否添加成功 | Whether addition was successful
    public function addRoute($path, $target) {
        try {
            // 静态变量存储路径映射 | Static variable to store path mappings
            static $pathMap = null;
            
            if ($pathMap === null) {
                // 重新初始化路径映射 | Re-initialize path mappings
                $this->getForwardTarget('/', 'GET'); // 触发初始化 | Trigger initialization
            }
            
            $pathMap[$path] = $target;
            
            $this->logger->info('Route added dynamically', [
                'path' => $path,
                'target' => $target
            ]);
            
            return true;
        } catch (\Exception $e) {
            $this->logger->error('Failed to add route dynamically', [
                'path' => $path,
                'error' => $e->getMessage()
            ]);
            return false;
        }
    }

    // 动态移除路由 | Dynamically remove route
    // @param string $path 路由路径 | Route path
    // @return bool 是否移除成功 | Whether removal was successful
    public function removeRoute($path) {
        try {
            // 静态变量存储路径映射 | Static variable to store path mappings
            static $pathMap = null;
            
            if ($pathMap === null) {
                // 重新初始化路径映射 | Re-initialize path mappings
                $this->getForwardTarget('/', 'GET'); // 触发初始化 | Trigger initialization
            }
            
            if (isset($pathMap[$path])) {
                unset($pathMap[$path]);
                
                $this->logger->info('Route removed dynamically', [
                    'path' => $path
                ]);
                
                return true;
            }
            
            return false;
        } catch (\Exception $e) {
            $this->logger->error('Failed to remove route dynamically', [
                'path' => $path,
                'error' => $e->getMessage()
            ]);
            return false;
        }
    }
}
