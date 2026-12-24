/**
 * PluginController — 14 条路由
 *
 * 插件分两类：
 *   native  — 内置插件，随固件发布（数据库仅记录元信息）
 *   external — 外部插件，通过 URL 或上传安装
 */

import { createDb } from '../db';
import { ok, fail, parsePagination, paginated, intParam } from '../response';
import { canAccessDevice } from '../access';
import type { RequestContext, Route } from '../types';

function db(ctx: RequestContext) {
  return createDb(ctx.env.DB);
}

/** 非管理员输出时剔除插件 config 字段（可能含凭据/私有配置） */
function stripConfig<T extends Record<string, unknown>>(row: T, isAdmin: boolean): T {
  if (isAdmin) return row;
  const copy = { ...row };
  delete copy.config;
  delete copy.device_config;
  return copy;
}

function str(v: unknown, fallback = ''): string {
  return v === undefined || v === null ? fallback : String(v).trim();
}

/** 内置插件清单（与固件 extensions/ 一致） */
const BUILTIN_PLUGINS = [
  { name: 'clock', version: '1.0.0', description: '时钟显示', author: 'InkClock', type: 'native', entry: 'builtin://clock' },
  { name: 'weather', version: '1.0.0', description: '天气显示', author: 'InkClock', type: 'native', entry: 'builtin://weather' },
  { name: 'calendar', version: '1.0.0', description: '日历显示', author: 'InkClock', type: 'native', entry: 'builtin://calendar' },
  { name: 'stock', version: '1.0.0', description: '股票行情', author: 'InkClock', type: 'native', entry: 'builtin://stock' },
  { name: 'message', version: '1.0.0', description: '消息推送', author: 'InkClock', type: 'native', entry: 'builtin://message' },
];

async function getPlugins(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const { items, total } = await d.paginate(
    `SELECT * FROM plugins ORDER BY id ASC`,
    [],
    page,
    pageSize,
  );
  const isAdmin = !!ctx.user?.is_admin;
  return paginated(items.map((r) => stripConfig(r as Record<string, unknown>, isAdmin)), total, page, pageSize);
}

async function getPluginStats(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const total = (await d.scalar<number>(`SELECT COUNT(*) FROM plugins`)) ?? 0;
  const enabled = (await d.scalar<number>(`SELECT COUNT(*) FROM plugins WHERE status = 'enabled'`)) ?? 0;
  const pending = (await d.scalar<number>(`SELECT COUNT(*) FROM plugins WHERE status = 'pending'`)) ?? 0;
  return ok({ total, enabled, pending, disabled: total - enabled - pending });
}

async function getDevicePlugins(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const deviceId = ctx.params.deviceId;
  if (!(await canAccessDevice(d, ctx.user, deviceId))) {
    return fail('无权访问该设备的插件配置', 403, 'FORBIDDEN');
  }
  const rows = await d.query(
    `SELECT p.*, dp.enabled AS device_enabled, dp.config AS device_config
       FROM device_plugins dp JOIN plugins p ON p.id = dp.plugin_id
      WHERE dp.device_id = ? ORDER BY p.id ASC`,
    [deviceId],
  );
  const isAdmin = !!ctx.user?.is_admin;
  return ok(rows.map((r) => stripConfig(r as Record<string, unknown>, isAdmin)));
}

async function getPendingPlugins(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const rows = await d.query(`SELECT * FROM plugins WHERE status = 'pending' ORDER BY id DESC`);
  return ok(rows.map((r) => stripConfig(r as Record<string, unknown>, !!ctx.user?.is_admin)));
}

async function addExternalPlugin(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const name = str(b.name);
  const url = str(b.url) || str(b.entry);
  if (!name) return fail('缺少插件名称', 400, 'VALIDATION');
  if (!url) return fail('缺少插件地址', 400, 'VALIDATION');
  if (!/^https?:\/\//i.test(url)) return fail('插件地址必须是 http(s) URL', 400, 'VALIDATION');

  const exists = await d.queryOne(`SELECT id FROM plugins WHERE name = ?`, [name]);
  if (exists) return fail('插件已存在', 409, 'DUPLICATE');

  const { lastRowId } = await d.execute(
    `INSERT INTO plugins (name, version, description, author, type, entry, status, config)
     VALUES (?, ?, ?, ?, 'external', ?, 'pending', ?)`,
    [
      name,
      str(b.version) || '1.0.0',
      str(b.description) || null,
      str(b.author) || null,
      url,
      b.config ? JSON.stringify(b.config) : null,
    ],
  );
  return ok({ id: lastRowId }, '插件已登记，待审核', 201);
}

async function uploadPlugin(ctx: RequestContext): Promise<Response> {
  // Workers 不落地文件，改为接收 base64 并存储元数据；
  // 实际推送由设备直接从 URL 拉取。
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const name = str(b.name);
  if (!name) return fail('缺少插件名称', 400, 'VALIDATION');

  const d = db(ctx);
  const exists = await d.queryOne(`SELECT id FROM plugins WHERE name = ?`, [name]);
  if (exists) return fail('插件已存在', 409, 'DUPLICATE');

  const { lastRowId } = await d.execute(
    `INSERT INTO plugins (name, version, description, author, type, entry, status)
     VALUES (?, ?, ?, ?, 'uploaded', ?, 'pending')`,
    [
      name,
      str(b.version) || '1.0.0',
      str(b.description) || null,
      str(b.author) || null,
      str(b.filename) || name,
    ],
  );
  return ok({ id: lastRowId }, '插件已上传，待审核', 201);
}

async function initializePlugins(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  let created = 0;

  for (const p of BUILTIN_PLUGINS) {
    const exists = await d.queryOne(`SELECT id FROM plugins WHERE name = ?`, [p.name]);
    if (!exists) {
      await d.execute(
        `INSERT INTO plugins (name, version, description, author, type, entry, status, is_builtin)
         VALUES (?, ?, ?, ?, ?, ?, 'enabled', 1)`,
        [p.name, p.version, p.description, p.author, p.type, p.entry],
      );
      created++;
    }
  }
  return ok({ created, total: BUILTIN_PLUGINS.length }, `已初始化 ${created} 个内置插件`);
}

async function getPlugin(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('插件 ID 无效', 400, 'VALIDATION');
  const row = await d.queryOne(`SELECT * FROM plugins WHERE id = ?`, [id]);
  if (!row) return fail('插件不存在', 404, 'NOT_FOUND');
  return ok(stripConfig(row as Record<string, unknown>, !!ctx.user?.is_admin));
}

async function togglePlugin(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('插件 ID 无效', 400, 'VALIDATION');
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const current = await d.queryOne<{ status: string }>(`SELECT status FROM plugins WHERE id = ?`, [id]);
  if (!current) return fail('插件不存在', 404, 'NOT_FOUND');

  const next = b.status !== undefined
    ? str(b.status)
    : current.status === 'enabled' ? 'disabled' : 'enabled';
  if (next !== 'enabled' && next !== 'disabled') {
    return fail('status 只能为 enabled 或 disabled', 400, 'VALIDATION');
  }

  await d.execute(`UPDATE plugins SET status = ?, updated_at = datetime('now') WHERE id = ?`, [next, id]);
  return ok({ status: next }, '插件状态已更新');
}

async function approvePlugin(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('插件 ID 无效', 400, 'VALIDATION');
  const { changes } = await d.execute(
    `UPDATE plugins SET status = 'enabled', updated_at = datetime('now') WHERE id = ?`,
    [id],
  );
  if (changes === 0) return fail('插件不存在', 404, 'NOT_FOUND');
  return ok(null, '插件已审核通过');
}

async function enablePluginForDevice(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const { deviceId } = ctx.params;
  const pid = intParam(ctx.params.pluginId);
  if (pid === null) return fail('插件 ID 无效', 400, 'VALIDATION');
  const plugin = await d.queryOne(`SELECT id FROM plugins WHERE id = ?`, [pid]);
  if (!plugin) return fail('插件不存在', 404, 'NOT_FOUND');

  const exists = await d.queryOne(
    `SELECT id FROM device_plugins WHERE device_id = ? AND plugin_id = ?`,
    [deviceId, pid],
  );
  if (exists) {
    await d.execute(`UPDATE device_plugins SET enabled = 1 WHERE device_id = ? AND plugin_id = ?`, [
      deviceId,
      pid,
    ]);
  } else {
    await d.execute(`INSERT INTO device_plugins (device_id, plugin_id, enabled) VALUES (?, ?, 1)`, [
      deviceId,
      pid,
    ]);
  }
  return ok(null, '已为设备启用插件');
}

async function disablePluginForDevice(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const { deviceId } = ctx.params;
  const pid = intParam(ctx.params.pluginId);
  if (pid === null) return fail('插件 ID 无效', 400, 'VALIDATION');
  const { changes } = await d.execute(
    `UPDATE device_plugins SET enabled = 0 WHERE device_id = ? AND plugin_id = ?`,
    [deviceId, pid],
  );
  if (changes === 0) return fail('未找到设备插件配置', 404, 'NOT_FOUND');
  return ok(null, '已为设备禁用插件');
}

async function deletePlugin(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('插件 ID 无效', 400, 'VALIDATION');

  const p = await d.queryOne<{ is_builtin: number }>(`SELECT is_builtin FROM plugins WHERE id = ?`, [id]);
  if (!p) return fail('插件不存在', 404, 'NOT_FOUND');
  if (p.is_builtin) return fail('内置插件不能删除', 400, 'VALIDATION');

  await d.execute(`DELETE FROM device_plugins WHERE plugin_id = ?`, [id]);
  await d.execute(`DELETE FROM plugins WHERE id = ?`, [id]);
  return ok(null, '插件已删除');
}

export const pluginRoutes: Route[] = [
  { method: 'GET', pattern: '/api/plugin', handler: getPlugins, auth: 'user' },
  { method: 'GET', pattern: '/api/plugin/stats', handler: getPluginStats, auth: 'user' },
  { method: 'GET', pattern: '/api/plugin/pending', handler: getPendingPlugins, auth: 'admin' },
  { method: 'POST', pattern: '/api/plugin/external', handler: addExternalPlugin, auth: 'admin' },
  { method: 'POST', pattern: '/api/plugin/upload', handler: uploadPlugin, auth: 'admin' },
  { method: 'POST', pattern: '/api/plugin/initialize', handler: initializePlugins, auth: 'admin' },
  { method: 'POST', pattern: '/api/plugin/init', handler: initializePlugins, auth: 'admin' },
  { method: 'GET', pattern: '/api/plugin/device/:deviceId', handler: getDevicePlugins, auth: 'user' },
  {
    method: 'POST',
    pattern: '/api/plugin/device/:deviceId/enable/:pluginId',
    handler: enablePluginForDevice,
    auth: 'admin',
  },
  {
    method: 'POST',
    pattern: '/api/plugin/device/:deviceId/disable/:pluginId',
    handler: disablePluginForDevice,
    auth: 'admin',
  },
  { method: 'POST', pattern: '/api/plugin/approve/:id', handler: approvePlugin, auth: 'admin' },
  { method: 'PUT', pattern: '/api/plugin/:id/toggle', handler: togglePlugin, auth: 'admin' },
  { method: 'GET', pattern: '/api/plugin/:id', handler: getPlugin, auth: 'user' },
  { method: 'DELETE', pattern: '/api/plugin/:id', handler: deletePlugin, auth: 'admin' },
];
