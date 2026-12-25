<?php
// 由 ApiGatewayController 拆分出的网关职责：PluginConfigTrait

namespace InkClock\Controller\ApiGateway;

trait PluginConfigTrait {
    // 初始化插件系统 | Initialize plugin system
    private function initPluginSystem() {
        try {
            $config = $this->container->get('config');
            $plugins = [];
            if (method_exists($config, 'get')) {
                $plugins = $config->get('plugins') ?? [];
            } else {
                $plugins = $config['plugins'] ?? [];
            }
            
            foreach ($plugins as $pluginName => $pluginConfig) {
                if ($pluginConfig['enabled']) {
                    $this->loadPlugin($pluginName, $pluginConfig);
                }
            }
        } catch (\Exception $e) {
            $this->logger->warning('Failed to initialize plugin system', [
                'error' => $e->getMessage()
            ]);
        }
    }

    // 加载插件 | Load plugin
    // @param string $pluginName 插件名称 | Plugin name
    // @param array $pluginConfig 插件配置 | Plugin configuration
    private function loadPlugin($pluginName, $pluginConfig) {
        try {
            // 构建插件类名 | Build plugin class name
            $pluginClass = 'InkClock\\Plugin\\' . ucfirst($pluginName) . 'Plugin';
            
            if (class_exists($pluginClass)) {
                $plugin = new $pluginClass($pluginConfig, $this->container);
                $this->plugins[$pluginName] = $plugin;
                
                $this->logger->info('Plugin loaded successfully', [
                    'plugin' => $pluginName
                ]);
            } else {
                $this->logger->warning('Plugin class not found', [
                    'plugin' => $pluginName,
                    'class' => $pluginClass
                ]);
            }
        } catch (\Exception $e) {
            $this->logger->error('Failed to load plugin', [
                'plugin' => $pluginName,
                'error' => $e->getMessage()
            ]);
        }
    }

    // 执行插件钩子 | Execute plugin hook
    // @param string $hookName 钩子名称 | Hook name
    // @param array $data 钩子数据 | Hook data
    // @return array 修改后的数据 | Modified data
    private function executePluginHook($hookName, $data = []) {
        foreach ($this->plugins as $pluginName => $plugin) {
            if (method_exists($plugin, $hookName)) {
                try {
                    $data = $plugin->$hookName($data);
                } catch (\Exception $e) {
                    $this->logger->error('Plugin hook execution failed', [
                        'plugin' => $pluginName,
                        'hook' => $hookName,
                        'error' => $e->getMessage()
                    ]);
                }
            }
        }
        
        return $data;
    }

    // 初始化配置管理 | Initialize configuration management
    private function initConfig() {
        try {
            // 从容器获取基础配置 | Get base config from container
            $baseConfig = $this->container->get('config');
            
            // 确保baseConfig是数组 | Ensure baseConfig is an array
            $baseConfigArray = [];
            if (method_exists($baseConfig, 'toArray')) {
                $baseConfigArray = $baseConfig->toArray();
            } elseif (is_object($baseConfig)) {
                $baseConfigArray = (array) $baseConfig;
            } else {
                $baseConfigArray = $baseConfig ?? [];
            }
            
            // 合并默认配置 | Merge with default config
            $this->config = array_merge(
                $this->getDefaultConfig(),
                $baseConfigArray
            );
            
            // 加载动态配置 | Load dynamic config
            $this->loadDynamicConfig();
        } catch (\Exception $e) {
            $this->logger->warning('Failed to initialize config, using defaults', [
                'error' => $e->getMessage()
            ]);
            $this->config = $this->getDefaultConfig();
        }
    }

    // 获取默认配置 | Get default configuration
    // @return array 默认配置 | Default configuration
    private function getDefaultConfig() {
        return [
            'cors' => [
                'enabled' => true,
                'allow_origins' => ['*'],
                'allow_methods' => ['GET', 'POST', 'PUT', 'DELETE', 'PATCH', 'OPTIONS'],
                'allow_headers' => ['Content-Type', 'Authorization', 'X-API-Key', 'X-Requested-With', 'X-Trace-ID', 'X-Span-ID'],
                'max_age' => 3600
            ],
            'jwt' => [
                'secret' => $this->resolveJwtSecret(),
                'expiration' => 3600,
                'algorithm' => 'HS256'
            ],
            'rate_limiting' => [
                'enabled' => true,
                'window' => 60,
                'limit' => 100
            ],
            'load_balancing' => [
                'algorithm' => 'round_robin',
                'health_check_interval' => 30,
                'services' => []
            ],
            'circuit_breaker' => [
                'enabled' => true,
                'failure_threshold' => 5,
                'recovery_timeout' => 30,
                'half_open_max_requests' => 3
            ],
            'session' => [
                'enabled' => true,
                'expiration' => 3600,
                'cleanup_interval' => 3600
            ],
            'tracing' => [
                'enabled' => true,
                'sampling_rate' => 0.1
            ],
            'performance_monitoring' => [
                'enabled' => true,
                'batch_size' => 100
            ],
            'alerting' => [
                'enabled' => true,
                'thresholds' => []
            ],
            'plugins' => []
        ];
    }

    // 加载动态配置 | Load dynamic configuration
    private function loadDynamicConfig() {
        // 在实际实现中，这里应该从外部存储加载动态配置 | In real implementation, dynamic config should be loaded from external storage
        // 例如：配置中心、数据库、Redis等 | For example: config center, database, Redis, etc.
    }

    // 获取配置项 | Get configuration item
    // @param string $key 配置键 | Config key
    // @param mixed $default 默认值 | Default value
    // @return mixed 配置值 | Config value
    private function getConfig($key, $default = null) {
        $keys = explode('.', $key);
        $value = $this->config;
        
        foreach ($keys as $k) {
            if (!isset($value[$k])) {
                return $default;
            }
            $value = $value[$k];
        }
        
        return $value;
    }

    // 更新配置项 | Update configuration item
    // @param string $key 配置键 | Config key
    // @param mixed $value 配置值 | Config value
    // @return bool 是否更新成功 | Whether update was successful
    private function updateConfig($key, $value) {
        $keys = explode('.', $key);
        $config = &$this->config;
        
        for ($i = 0; $i < count($keys) - 1; $i++) {
            $k = $keys[$i];
            if (!isset($config[$k])) {
                $config[$k] = [];
            }
            $config = &$config[$k];
        }
        
        $lastKey = end($keys);
        $config[$lastKey] = $value;
        
        return true;
    }
}
