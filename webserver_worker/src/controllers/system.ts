/**
 * 系统类控制器合集
 *   SystemController      — 7 条
 *   ConfigController      — 3 条
 *   MonitoringController  — 3 条
 *   HealthController      — 2 条
 *   StatusController      — 1 条
 *   ApiGatewayController  — 4 条（通配）
 */

import { createDb } from '../db';
import { ok, fail } from '../response';
import type { RequestContext, Route } from '../types';

function db(ctx: RequestContext) {
  return createDb(ctx.env.DB);
}

function str(v: unknown, fallback = ''): string {
  return v === undefined || v === null ? fallback : String(v).trim();
}

// ---------------------------------------------------------------------------
// Health / Status
// ---------------------------------------------------------------------------

async function health(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  let dbOk = true;
  try {
    await d.scalar<number>(`SELECT 1`);
  } catch {
    dbOk = false;
  }

  return ok(
    {
      status: dbOk ? 'healthy' : 'degraded',
      service: 'inkclock-worker',
      env: ctx.env.API_ENV ?? 'unknown',
      database: dbOk ? 'ok' : 'error',
      timestamp: Math.floor(Date.now() / 1000),
      uptime_note: 'Cloudflare Worker 无进程概念，此处为请求时刻',
    },
    dbOk ? 'ok' : 'degraded',
    dbOk ? 200 : 503,
  );
}

async function status(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const devices = (await d.scalar<number>(`SELECT COUNT(*) FROM devices`)) ?? 0;
  const messages = (await d.scalar<number>(`SELECT COUNT(*) FROM messages`)) ?? 0;
  const users = (await d.scalar<number>(`SELECT COUNT(*) FROM users`)) ?? 0;
  const online = (await d.scalar<number>(`SELECT COUNT(*) FROM devices WHERE status = 1`)) ?? 0;

  return ok({ devices, online, messages, users, version: '1.0.0' });
}

// ---------------------------------------------------------------------------
// System
// ---------------------------------------------------------------------------

async function getSystemSettings(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const rows = await d.query<{ key_name: string; value: string }>(
    `SELECT key_name, value FROM user_settings WHERE user_id = 0`,
  );
  const settings: Record<string, string> = {};
  for (const r of rows) settings[r.key_name] = r.value;
  return ok(settings);
}

async function updateSystemSettings(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const entries = Object.entries(b).filter(([k]) => !['id', 'user_id'].includes(k));
  if (entries.length === 0) return fail('没有要更新的设置项', 400, 'VALIDATION');

  for (const [k, v] of entries) {
    await d.execute(
      `INSERT INTO user_settings (user_id, key_name, value) VALUES (0, ?, ?)
       ON CONFLICT(user_id, key_name) DO UPDATE SET value = excluded.value, updated_at = datetime('now')`,
      [k, String(v ?? '')],
    );
  }
  return ok(null, '系统设置已保存');
}

async function resetSystemSettings(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  await d.execute(`DELETE FROM user_settings WHERE user_id = 0`);
  return ok(null, '系统设置已重置');
}

async function getSystemInfo(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const tables = ['users', 'devices', 'messages', 'firmware_versions', 'plugins', 'system_logs'];
  const counts: Record<string, number> = {};
  for (const t of tables) {
    try {
      counts[t] = (await d.scalar<number>(`SELECT COUNT(*) FROM ${t}`)) ?? 0;
    } catch {
      counts[t] = -1;
    }
  }
  return ok({
    runtime: 'Cloudflare Workers',
    database: 'Cloudflare D1 (SQLite)',
    env: ctx.env.API_ENV ?? 'unknown',
    counts,
  });
}

async function backupDatabase(ctx: RequestContext): Promise<Response> {
  // Workers 无法直接导出 D1 文件；返回可执行的备份指引与数据快照
  const d = db(ctx);
  const users = await d.query(`SELECT id, username, email, is_admin, status, created_at FROM users`);
  const devices = await d.query(`SELECT * FROM devices`);

  return ok(
    {
      note: '完整备份请使用 wrangler d1 export。此处返回用户与设备的逻辑快照。',
      exported_at: new Date().toISOString(),
      data: { users, devices },
    },
    '备份快照已生成',
  );
}

async function restartSystem(ctx: RequestContext): Promise<Response> {
  // Worker 无重启概念，仅记录操作
  const d = db(ctx);
  await d.log('warn', '收到系统重启请求（Worker 环境无实际操作）', null, ctx.user?.id);
  return ok(null, '请求已记录。Cloudflare Worker 为无状态运行，无需重启。');
}

async function clearCache(ctx: RequestContext): Promise<Response> {
  // 清理过期日志与已完成任务
  const d = db(ctx);
  const { changes: logChanges } = await d.execute(
    `DELETE FROM system_logs WHERE created_at < datetime('now', '-30 days')`,
  );
  const { changes: taskChanges } = await d.execute(
    `DELETE FROM firmware_push_tasks WHERE status = 'completed' AND updated_at < datetime('now', '-30 days')`,
  );
  return ok({ logs_cleared: logChanges, tasks_cleared: taskChanges }, '缓存已清理');
}

// ---------------------------------------------------------------------------
// Config（键值配置，独立于 user_settings）
// ---------------------------------------------------------------------------

async function getAllConfig(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const rows = await d.query<{ key_name: string; value: string }>(
    `SELECT key_name, value FROM user_settings WHERE user_id = 0`,
  );
  const config: Record<string, string> = {};
  for (const r of rows) config[r.key_name] = r.value;
  return ok(config);
}

async function updateConfig(ctx: RequestContext): Promise<Response> {
  return updateSystemSettings(ctx);
}

async function getConfig(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const key = ctx.params.key;
  const row = await d.queryOne<{ value: string }>(
    `SELECT value FROM user_settings WHERE user_id = 0 AND key_name = ?`,
    [key],
  );
  if (!row) return fail('配置项不存在', 404, 'NOT_FOUND');
  return ok({ key, value: row.value });
}

// ---------------------------------------------------------------------------
// Monitoring
// ---------------------------------------------------------------------------

async function getSystemStatus(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const devices = (await d.scalar<number>(`SELECT COUNT(*) FROM devices`)) ?? 0;
  const online = (await d.scalar<number>(`SELECT COUNT(*) FROM devices WHERE status = 1`)) ?? 0;
  const messages = (await d.scalar<number>(`SELECT COUNT(*) FROM messages`)) ?? 0;
  const pendingMsgs = (await d.scalar<number>(
    `SELECT COUNT(*) FROM messages WHERE status IN ('pending','scheduled')`,
  )) ?? 0;

  return ok({
    devices_total: devices,
    devices_online: online,
    messages_total: messages,
    messages_pending: pendingMsgs,
  });
}

async function getApiMetrics(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const today = (await d.scalar<number>(
    `SELECT COUNT(*) FROM system_logs WHERE date(created_at) = date('now')`,
  )) ?? 0;
  const errors = (await d.scalar<number>(
    `SELECT COUNT(*) FROM system_logs WHERE level = 'error' AND date(created_at) = date('now')`,
  )) ?? 0;

  return ok({ requests_today: today, errors_today: errors });
}

async function getLogAnalysis(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const limit = Math.min(Number(ctx.query.get('limit') ?? 100), 500);
  const level = str(ctx.query.get('level'));

  const where = level ? 'WHERE level = ?' : '';
  const params = level ? [level] : [];

  const rows = await d.query(
    `SELECT id, level, message, created_at FROM system_logs ${where}
      ORDER BY id DESC LIMIT ?`,
    [...params, limit],
  );

  const counts = await d.query<{ level: string; n: number }>(
    `SELECT level, COUNT(*) AS n FROM system_logs GROUP BY level`,
  );

  return ok({ logs: rows, summary: counts });
}

// ---------------------------------------------------------------------------
// API Gateway（通配兜底）
// ---------------------------------------------------------------------------

async function gateway(ctx: RequestContext): Promise<Response> {
  const path = ctx.params.wildcard ?? '';
  return fail(
    `未实现的网关接口：${ctx.req.method} /api/gateway/${path}`,
    404,
    'NOT_IMPLEMENTED',
  );
}

// ---------------------------------------------------------------------------
// 路由表
// ---------------------------------------------------------------------------

export const systemRoutes: Route[] = [
  // Health / Status（公开）
  { method: 'GET', pattern: '/health', handler: health, auth: 'none' },
  { method: 'GET', pattern: '/api/health', handler: health, auth: 'none' },
  { method: 'GET', pattern: '/api/status', handler: status, auth: 'none' },

  // System
  { method: 'GET', pattern: '/api/system/settings', handler: getSystemSettings, auth: 'admin' },
  { method: 'PUT', pattern: '/api/system/settings', handler: updateSystemSettings, auth: 'admin' },
  { method: 'POST', pattern: '/api/system/settings/reset', handler: resetSystemSettings, auth: 'admin' },
  { method: 'GET', pattern: '/api/system/info', handler: getSystemInfo, auth: 'admin' },
  { method: 'GET', pattern: '/api/system/database/backup', handler: backupDatabase, auth: 'admin' },
  { method: 'POST', pattern: '/api/system/restart', handler: restartSystem, auth: 'admin' },
  { method: 'POST', pattern: '/api/system/cache/clear', handler: clearCache, auth: 'admin' },

  // Config
  { method: 'GET', pattern: '/api/config', handler: getAllConfig, auth: 'admin' },
  { method: 'PUT', pattern: '/api/config', handler: updateConfig, auth: 'admin' },
  { method: 'GET', pattern: '/api/config/:key', handler: getConfig, auth: 'admin' },

  // Monitoring
  { method: 'GET', pattern: '/api/monitoring/status', handler: getSystemStatus, auth: 'admin' },
  { method: 'GET', pattern: '/api/monitoring/metrics', handler: getApiMetrics, auth: 'admin' },
  { method: 'GET', pattern: '/api/monitoring/logs', handler: getLogAnalysis, auth: 'admin' },

  // Gateway（必须最后注册，避免吞并具体路由）
  { method: 'GET', pattern: '/api/gateway/*', handler: gateway, auth: 'user' },
  { method: 'POST', pattern: '/api/gateway/*', handler: gateway, auth: 'user' },
  { method: 'PUT', pattern: '/api/gateway/*', handler: gateway, auth: 'user' },
  { method: 'DELETE', pattern: '/api/gateway/*', handler: gateway, auth: 'user' },
];
