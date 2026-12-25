<?php
// 由 ApiGatewayController 拆分出的网关职责：ObservabilityTrait

namespace InkClock\Controller\ApiGateway;

trait ObservabilityTrait {
    // 初始化分布式追踪配置 | Initialize distributed tracing configuration
    private function initTracingConfig() {
        try {
            $config = $this->container->get('config');
            $tracingConfig = [];
            if (method_exists($config, 'get')) {
                $tracingConfig = $config->get('tracing') ?? [];
            } else {
                $tracingConfig = $config['tracing'] ?? [];
            }
            $this->tracingConfig = array_merge(
                $this->tracingConfig,
                $tracingConfig
            );
        } catch (\Exception $e) {
            $this->logger->warning('Failed to load tracing config, using defaults', [
                'error' => $e->getMessage()
            ]);
        }
    }

    // 生成唯一的追踪 ID | Generate unique trace ID
    // @return string 追踪 ID | Trace ID
    private function generateTraceId() {
        return bin2hex(random_bytes(16));
    }

    // 生成唯一的 span ID | Generate unique span ID
    // @return string Span ID
    private function generateSpanId() {
        return bin2hex(random_bytes(8));
    }

    // 初始化追踪上下文 | Initialize tracing context
    // @param array $headers 请求头 | Request headers
    private function initTracingContext($headers) {
        // 初始化配置 | Initialize config if not already done
        if (empty($this->tracingConfig['enabled'])) {
            $this->initTracingConfig();
        }
        
        if (!$this->tracingConfig['enabled']) {
            $this->tracingContext = [];
            return;
        }
        
        // 检查是否应该采样 | Check if should sample
        $shouldSample = (float) $this->tracingConfig['sampling_rate'] >= 1.0 || mt_rand(0, 1000000) / 1000000 < (float) $this->tracingConfig['sampling_rate'];
        
        if (!$shouldSample) {
            $this->tracingContext = [];
            return;
        }
        
        // 从请求头中获取追踪上下文 | Get tracing context from headers
        $traceId = $headers['X-Trace-ID'] ?? $headers['x-trace-id'] ?? '';
        $spanId = $headers['X-Span-ID'] ?? $headers['x-span-id'] ?? '';
        $parentSpanId = $headers['X-Parent-Span-ID'] ?? $headers['x-parent-span-id'] ?? '';
        $sampled = $headers['X-Sampled'] ?? $headers['x-sampled'] ?? '';
        
        // 如果没有追踪 ID，则生成新的 | Generate new trace ID if not found
        if (empty($traceId)) {
            $traceId = $this->generateTraceId();
            $spanId = $this->generateSpanId();
            $parentSpanId = '';
            $sampled = '1';
        } else if (empty($spanId)) {
            $spanId = $this->generateSpanId();
            $parentSpanId = $headers['X-Span-ID'] ?? $headers['x-span-id'] ?? '';
        }
        
        $this->tracingContext = [
            'trace_id' => $traceId,
            'span_id' => $spanId,
            'parent_span_id' => $parentSpanId,
            'sampled' => $sampled,
            'trace_flags' => '01' // 表示采样 | Indicates sampled
        ];
        
        $this->logger->debug('Initialized tracing context', $this->tracingContext);
    }

    // 获取追踪上下文 | Get tracing context
    // @return array 追踪上下文 | Tracing context
    public function getTracingContext() {
        return $this->tracingContext;
    }

    // 更新追踪上下文 | Update tracing context
    // @param array $context 新的上下文信息 | New context information
    public function updateTracingContext($context) {
        $this->tracingContext = array_merge($this->tracingContext, $context);
    }

    // 初始化性能监控配置 | Initialize performance monitoring configuration
    private function initPerformanceMonitoringConfig() {
        try {
            $config = $this->container->get('config') ?? [];
            $this->performanceMonitoringConfig = array_merge(
                $this->performanceMonitoringConfig,
                $config['performance_monitoring'] ?? []
            );
        } catch (\Exception $e) {
            $this->logger->warning('Failed to load performance monitoring config, using defaults', [
                'error' => $e->getMessage()
            ]);
        }
    }

    // 记录性能指标 | Record performance metrics
    // @param string $metricName 指标名称 | Metric name
    // @param float $value 指标值 | Metric value
    // @param array $tags 标签 | Tags
    private function recordPerformanceMetric($metricName, $value, $tags = []) {
        // 初始化配置 | Initialize config if not already done
        if (empty($this->performanceMonitoringConfig['enabled'])) {
            $this->initPerformanceMonitoringConfig();
        }
        
        if (!$this->performanceMonitoringConfig['enabled']) {
            return;
        }
        
        $metric = [
            'name' => $metricName,
            'value' => $value,
            'timestamp' => time(),
            'tags' => array_merge($tags, $this->tracingContext)
        ];
        
        // 保存指标到内存 | Save metric to memory
        $this->performanceMetrics[] = $metric;
        
        // 定期发送指标 | Send metrics periodically
        if (count($this->performanceMetrics) >= $this->performanceMonitoringConfig['batch_size']) {
            $this->sendPerformanceMetrics();
        }
    }

    // 发送性能指标 | Send performance metrics
    private function sendPerformanceMetrics() {
        if (empty($this->performanceMetrics)) {
            return;
        }
        
        try {
            // 在实际实现中，这里应该将指标发送到监控系统 | In real implementation, metrics should be sent to monitoring system
            $this->logger->debug('Performance metrics sent', [
                'count' => count($this->performanceMetrics)
            ]);
            
            // 清空指标列表 | Clear metrics list
            $this->performanceMetrics = [];
        } catch (\Exception $e) {
            $this->logger->error('Failed to send performance metrics', [
                'error' => $e->getMessage()
            ]);
        }
    }

    // 初始化告警配置 | Initialize alerting configuration
    private function initAlertingConfig() {
        try {
            $config = $this->container->get('config') ?? [];
            $this->alertingConfig = array_merge(
                $this->alertingConfig,
                $config['alerting'] ?? []
            );
        } catch (\Exception $e) {
            $this->logger->warning('Failed to load alerting config, using defaults', [
                'error' => $e->getMessage()
            ]);
        }
    }

    // 触发告警 | Trigger alert
    // @param string $alertName 告警名称 | Alert name
    // @param array $data 告警数据 | Alert data
    private function triggerAlert($alertName, $data = []) {
        // 初始化配置 | Initialize config if not already done
        if (empty($this->alertingConfig['enabled'])) {
            $this->initAlertingConfig();
        }
        
        if (!$this->alertingConfig['enabled']) {
            return;
        }
        
        $alert = [
            'name' => $alertName,
            'data' => array_merge($data, $this->tracingContext),
            'timestamp' => time(),
            'severity' => $data['severity'] ?? 'warning'
        ];
        
        $this->logger->warning('Alert triggered', $alert);
        
        // 在实际实现中，这里应该将告警发送到告警系统 | In real implementation, alerts should be sent to alerting system
    }

    // 获取追踪头 | Get tracing headers
    // @return array 追踪头 | Tracing headers
    private function getTracingHeaders() {
        $headers = [];
        
        if (!empty($this->tracingContext['trace_id'])) {
            $headers['X-Trace-ID'] = $this->tracingContext['trace_id'];
        }
        
        if (!empty($this->tracingContext['span_id'])) {
            $headers['X-Span-ID'] = $this->tracingContext['span_id'];
        }
        
        if (!empty($this->tracingContext['parent_span_id'])) {
            $headers['X-Parent-Span-ID'] = $this->tracingContext['parent_span_id'];
        }
        
        if (!empty($this->tracingContext['sampled'])) {
            $headers['X-Sampled'] = $this->tracingContext['sampled'];
        }
        
        return $headers;
    }

    // 开始新的 span | Start new span
    // @param string $name Span 名称 | Span name
    // @return array 新的 span 信息 | New span information
    public function startSpan($name) {
        if (empty($this->tracingContext)) {
            return [];
        }
        
        $newSpanId = $this->generateSpanId();
        
        $span = [
            'name' => $name,
            'trace_id' => $this->tracingContext['trace_id'],
            'span_id' => $newSpanId,
            'parent_span_id' => $this->tracingContext['span_id'],
            'start_time' => microtime(true),
            'attributes' => []
        ];
        
        $this->logger->debug('Started span', $span);
        
        return $span;
    }

    // 结束 span | End span
    // @param array $span Span 信息 | Span information
    public function endSpan($span) {
        if (empty($this->tracingContext) || empty($span)) {
            return;
        }
        
        $span['end_time'] = microtime(true);
        $span['duration'] = round($span['end_time'] - $span['start_time'], 4);
        
        $this->logger->debug('Ended span', $span);
    }
}
