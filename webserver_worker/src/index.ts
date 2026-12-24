/**
 * InkClock Worker 主入口
 *
 * 方案 A：完整独立后端。118 条路由全部在 Worker + D1 上实现，
 * 与 PHP 后台的接口契约保持一致，前端零改动。
 */

import { Router } from './router';
import { authenticate } from './middleware';
import { ok, fail, preflight, configureCors } from './response';
import type { Env, RequestContext, Route } from './types';

import { userRoutes } from './controllers/user';
import { deviceRoutes } from './controllers/device';
import { messageRoutes } from './controllers/message';
import { firmwareRoutes } from './controllers/firmware';
import { groupRoutes } from './controllers/group';
import { tagRoutes } from './controllers/tag';
import { notificationRoutes } from './controllers/notification';
import { pluginRoutes } from './controllers/plugin';
import { pushTaskRoutes } from './controllers/pushTask';
import { systemRoutes } from './controllers/system';

/** 全部路由汇总 */
const ALL_ROUTES: Route[] = [
  ...userRoutes,
  ...deviceRoutes,
  ...messageRoutes,
  ...firmwareRoutes,
  ...groupRoutes,
  ...tagRoutes,
  ...notificationRoutes,
  ...pluginRoutes,
  ...pushTaskRoutes,
  ...systemRoutes,
];

const router = new Router().addAll(ALL_ROUTES);

export default {
  async fetch(request: Request, env: Env, _ctx: ExecutionContext): Promise<Response> {
    const url = new URL(request.url);
    const origin = env.CORS_ORIGIN || '*';
    // 让所有 handler 的 ok()/fail() 默认响应头也使用配置的来源
    configureCors(origin);

    // CORS 预检
    if (request.method === 'OPTIONS') {
      return preflight(origin);
    }

    // 根路径：服务信息
    if (url.pathname === '/' || url.pathname === '') {
      return ok({
        service: 'InkClock API',
        version: '1.0.0',
        runtime: 'Cloudflare Workers + D1',
        routes: ALL_ROUTES.length,
        env: env.API_ENV ?? 'unknown',
      });
    }

    let matched: ReturnType<Router['match']>;
    try {
      matched = router.match(request.method, url.pathname);
    } catch {
      // 畸形百分号编码等无法解析的路径
      return fail('请求路径无效', 400, 'BAD_REQUEST', origin);
    }
    if (!matched) {
      // 不回显原始请求路径，避免反射输入
      return fail('接口不存在', 404, 'NOT_FOUND', origin);
    }

    // 构造上下文
    const ctx: RequestContext = {
      req: request,
      env,
      url,
      params: matched.params,
      query: url.searchParams,
    };

    // 解析请求体
    if (['POST', 'PUT', 'PATCH'].includes(request.method)) {
      try {
        const text = await request.text();
        if (text) {
          const ct = request.headers.get('Content-Type') ?? '';
          ctx.body = ct.includes('application/json')
            ? JSON.parse(text)
            : Object.fromEntries(new URLSearchParams(text));
        } else {
          ctx.body = {};
        }
      } catch {
        return fail('请求体格式错误，需为合法 JSON', 400, 'BAD_REQUEST', origin);
      }
    }

    // 鉴权
    const authResult = await authenticate(ctx, matched.route.auth ?? 'none');
    if (!authResult.ok) {
      return fail(authResult.error ?? '未授权', authResult.status ?? 401, 'UNAUTHORIZED', origin);
    }
    ctx.user = authResult.user;

    // 执行处理器
    try {
      const res = await matched.route.handler(ctx);
      // 统一补 CORS 头（Response 已由 response.ts 带上，这里兜底）
      return res;
    } catch (err) {
      // 细节写日志，不外泄给客户端。
      // 原先直接把 err.message 拼进响应，等于把 SQL 语句、表名、配置项
      // 名称（甚至 JWT_SECRET 缺失这类部署信息）直接告诉调用方。
      const detail = err instanceof Error ? (err.stack ?? err.message) : String(err);
      console.error(`[${request.method} ${url.pathname}]`, detail);
      return fail('服务器内部错误', 500, 'INTERNAL_ERROR', origin);
    }
  },

  /** 定时任务：清理过期数据（配合 wrangler.toml 的 crons） */
  async scheduled(_event: ScheduledController, env: Env, _ctx: ExecutionContext): Promise<void> {
    const { createDb } = await import('./db');
    const d = createDb(env.DB);

    await d.execute(`DELETE FROM system_logs WHERE created_at < datetime('now', '-30 days')`);
    await d.execute(
      `DELETE FROM messages WHERE is_read = 1 AND created_at < datetime('now', '-90 days')`,
    );
    // 设备离线判定：超过阈值未上报则置为离线
    const threshold = Number(env.DEVICE_ONLINE_THRESHOLD_SEC ?? '300');
    await d.execute(
      `UPDATE devices SET status = 0
        WHERE status = 1 AND last_seen IS NOT NULL
          AND datetime(last_seen) < datetime('now', '-' || ? || ' seconds')`,
      [threshold],
    );
  },
} satisfies ExportedHandler<Env>;

/** 导出路由表供测试与文档使用 */
export { ALL_ROUTES, router };
