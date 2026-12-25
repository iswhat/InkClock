<?php
// 由 ApiGatewayController 拆分出的网关职责：ResilienceTrait

namespace InkClock\Controller\ApiGateway;

trait ResilienceTrait {
    // 初始化负载均衡配置 | Initialize load balancing configuration
    private function initLoadBalancingConfig() {
        try {
            $config = $this->container->get('config');
            $loadBalancingConfig = [];
            if (method_exists($config, 'get')) {
                $loadBalancingConfig = $config->get('load_balancing') ?? [];
            } else {
                $loadBalancingConfig = $config['load_balancing'] ?? [];
            }
            $this->loadBalancingConfig = array_merge(
                $this->loadBalancingConfig,
                $loadBalancingConfig
            );
        } catch (\Exception $e) {
            $this->logger->warning('Failed to load load balancing config, using defaults', [
                'error' => $e->getMessage()
            ]);
        }
    }

    // 检查服务健康状态 | Check service health status
    // @param array $service 服务配置 | Service configuration
    // @return bool 服务是否健康 | Whether service is healthy
    private function checkServiceHealth($service) {
        $url = $service['url'] ?? '';
        if (empty($url)) {
            return false;
        }
        
        try {
            $ch = curl_init($url . '/health');
            curl_setopt($ch, CURLOPT_RETURNTRANSFER, true);
            curl_setopt($ch, CURLOPT_TIMEOUT, 5);
            $response = curl_exec($ch);
            $statusCode = curl_getinfo($ch, CURLINFO_HTTP_CODE);
            curl_close($ch);
            
            return $statusCode >= 200 && $statusCode < 300;
        } catch (\Exception $e) {
            $this->logger->warning('Service health check failed', [
                'service' => $service['name'] ?? $url,
                'error' => $e->getMessage()
            ]);
            return false;
        }
    }

    // 更新所有服务健康状态 | Update all service health status
    private function updateServiceHealth() {
        $services = $this->loadBalancingConfig['services'] ?? [];
        $currentTime = time();
        
        foreach ($services as $index => $service) {
            $lastCheck = $this->serviceHealth[$index]['last_check'] ?? 0;
            $interval = $this->loadBalancingConfig['health_check_interval'] ?? 30;
            
            if ($currentTime - $lastCheck >= $interval) {
                $isHealthy = $this->checkServiceHealth($service);
                $this->serviceHealth[$index] = [
                    'healthy' => $isHealthy,
                    'last_check' => $currentTime
                ];
                
                if (!$isHealthy) {
                    $this->logger->warning('Service is unhealthy', [
                        'service' => $service['name'] ?? $service['url'] ?? 'unknown'
                    ]);
                }
            }
        }
    }

    // 使用轮询算法选择服务 | Select service using round robin algorithm
    // @param array $healthyServices 健康服务列表 | List of healthy services
    // @return array|null 选中的服务或未找到时为null | Selected service or null if not found
    private function selectServiceRoundRobin($healthyServices) {
        if (empty($healthyServices)) {
            return null;
        }
        
        $index = $this->roundRobinCounter % count($healthyServices);
        $this->roundRobinCounter++;
        
        return $healthyServices[$index];
    }

    // 使用随机算法选择服务 | Select service using random algorithm
    // @param array $healthyServices 健康服务列表 | List of healthy services
    // @return array|null 选中的服务或未找到时为null | Selected service or null if not found
    private function selectServiceRandom($healthyServices) {
        if (empty($healthyServices)) {
            return null;
        }
        
        $index = array_rand($healthyServices);
        return $healthyServices[$index];
    }

    // 初始化熔断机制配置 | Initialize circuit breaker configuration
    private function initCircuitBreakerConfig() {
        try {
            $config = $this->container->get('config');
            $circuitBreakerConfig = [];
            if (method_exists($config, 'get')) {
                $circuitBreakerConfig = $config->get('circuit_breaker') ?? [];
            } else {
                $circuitBreakerConfig = $config['circuit_breaker'] ?? [];
            }
            $this->circuitBreakerConfig = array_merge(
                $this->circuitBreakerConfig,
                $circuitBreakerConfig
            );
        } catch (\Exception $e) {
            $this->logger->warning('Failed to load circuit breaker config, using defaults', [
                'error' => $e->getMessage()
            ]);
        }
    }

    // 获取服务的断路器状态 | Get circuit breaker state for service
    // @param string $serviceName 服务名称 | Service name
    // @return array 断路器状态 | Circuit breaker state
    private function getCircuitBreakerState($serviceName) {
        // 初始化配置 | Initialize config if not already done
        if (empty($this->circuitBreakerConfig['failure_threshold'])) {
            $this->initCircuitBreakerConfig();
        }
        
        if (!isset($this->circuitBreakerStates[$serviceName])) {
            // 初始化断路器状态 | Initialize circuit breaker state
            $this->circuitBreakerStates[$serviceName] = [
                'state' => self::CIRCUIT_STATE_CLOSED,
                'failure_count' => 0,
                'last_failure_time' => 0,
                'half_open_requests' => 0
            ];
        }
        
        $state = $this->circuitBreakerStates[$serviceName];
        
        // 检查是否应该从打开状态转换到半开状态 | Check if should transition from open to half-open
        if ($state['state'] === self::CIRCUIT_STATE_OPEN) {
            $elapsedTime = time() - $state['last_failure_time'];
            if ($elapsedTime >= $this->circuitBreakerConfig['recovery_timeout']) {
                $state['state'] = self::CIRCUIT_STATE_HALF_OPEN;
                $state['half_open_requests'] = 0;
                $this->circuitBreakerStates[$serviceName] = $state;
                $this->logger->info('Circuit breaker transitioned to half-open state', [
                    'service' => $serviceName
                ]);
            }
        }
        
        return $state;
    }

    // 更新断路器状态 | Update circuit breaker state
    // @param string $serviceName 服务名称 | Service name
    // @param bool $success 请求是否成功 | Whether request was successful
    private function updateCircuitBreakerState($serviceName, $success) {
        $state = $this->getCircuitBreakerState($serviceName);
        
        if ($success) {
            switch ($state['state']) {
                case self::CIRCUIT_STATE_CLOSED:
                    // 重置失败计数 | Reset failure count
                    $state['failure_count'] = 0;
                    break;
                    
                case self::CIRCUIT_STATE_HALF_OPEN:
                    // 请求成功，关闭断路器 | Request successful, close circuit breaker
                    $state['state'] = self::CIRCUIT_STATE_CLOSED;
                    $state['failure_count'] = 0;
                    $state['half_open_requests'] = 0;
                    $this->logger->info('Circuit breaker transitioned to closed state', [
                        'service' => $serviceName
                    ]);
                    break;
            }
        } else {
            switch ($state['state']) {
                case self::CIRCUIT_STATE_CLOSED:
                    // 增加失败计数 | Increase failure count
                    $state['failure_count']++;
                    $state['last_failure_time'] = time();
                    
                    // 检查是否超过失败阈值 | Check if failure threshold exceeded
                    if ($state['failure_count'] >= $this->circuitBreakerConfig['failure_threshold']) {
                        $state['state'] = self::CIRCUIT_STATE_OPEN;
                        $this->logger->warning('Circuit breaker transitioned to open state', [
                            'service' => $serviceName,
                            'failure_count' => $state['failure_count']
                        ]);
                    }
                    break;
                    
                case self::CIRCUIT_STATE_HALF_OPEN:
                    // 半开状态下请求失败，重新打开断路器 | Request failed in half-open state, reopen circuit breaker
                    $state['state'] = self::CIRCUIT_STATE_OPEN;
                    $state['last_failure_time'] = time();
                    $this->logger->warning('Circuit breaker transitioned back to open state', [
                        'service' => $serviceName
                    ]);
                    break;
            }
        }
        
        $this->circuitBreakerStates[$serviceName] = $state;
    }

    // 检查服务是否允许访问 | Check if service is allowed to be accessed
    // @param string $serviceName 服务名称 | Service name
    // @return bool 是否允许访问 | Whether service is allowed to be accessed
    private function isServiceAllowed($serviceName) {
        $state = $this->getCircuitBreakerState($serviceName);
        
        switch ($state['state']) {
            case self::CIRCUIT_STATE_CLOSED:
                return true;
                
            case self::CIRCUIT_STATE_HALF_OPEN:
                // 检查半开状态下的请求数 | Check request count in half-open state
                if ($state['half_open_requests'] < $this->circuitBreakerConfig['half_open_max_requests']) {
                    $state['half_open_requests']++;
                    $this->circuitBreakerStates[$serviceName] = $state;
                    return true;
                }
                return false;
                
            case self::CIRCUIT_STATE_OPEN:
                $this->logger->warning('Circuit breaker is open, request rejected', [
                    'service' => $serviceName
                ]);
                return false;
        }
        
        return true;
    }
}
