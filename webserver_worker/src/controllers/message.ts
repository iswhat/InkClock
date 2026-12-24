/**
 * MessageController — 7 条路由
 * 消息下发、列表、未读、标记已读、删除、同步、待处理
 */

import { createDb } from '../db';
import { ok, fail, parsePagination, paginated, intParam } from '../response';
import { canAccessDevice } from '../access';
import type { RequestContext, Route } from '../types';

function db(ctx: RequestContext) {
  return createDb(ctx.env.DB);
}

function str(v: unknown, fallback = ''): string {
  return v === undefined || v === null ? fallback : String(v).trim();
}

/** 把固件的字符串类型映射为分类编号 */
function mapCategory(type: unknown, explicit: unknown): number {
  if (explicit !== undefined && explicit !== null && explicit !== '') {
    const n = Number(explicit);
    return Number.isFinite(n) ? n : 3;
  }
  const t = String(type ?? '').toLowerCase();
  const map: Record<string, number> = { system: 1, alarm: 2, alert: 2, info: 3 };
  return map[t] ?? 3;
}

async function sendMessage(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const deviceId = str(b.device_id);
  if (!deviceId) return fail('缺少 device_id', 400, 'VALIDATION');

  const title = str(b.title);
  const content = str(b.content);
  const sender = str(b.sender);
  const priorityRaw = b.priority !== undefined && b.priority !== null && b.priority !== '' ? intParam(String(b.priority)) : 2;
  if (priorityRaw === null) return fail('priority 必须为整数', 400, 'VALIDATION');
  const priority = priorityRaw;
  const category = mapCategory(b.type, b.category);
  const scheduledTime = str(b.scheduled_time);

  // 普通登录用户只能给自己绑定的设备发消息；设备侧（全局 API Key，ctx.user 为空）不受限
  if (ctx.user && !ctx.user.is_admin) {
    const allowed = await canAccessDevice(d, ctx.user, deviceId);
    if (!allowed) return fail('无权向该设备发送消息', 403, 'FORBIDDEN');
  }

  // 若指定设备不存在，自动登记，避免设备首次上报时失败
  const dev = await d.queryOne(`SELECT device_id FROM devices WHERE device_id = ?`, [deviceId]);
  if (!dev) {
    await d.execute(
      `INSERT INTO devices (device_id, name, status, last_seen) VALUES (?, ?, 1, ?)`,
      [deviceId, deviceId, new Date().toISOString()],
    );
  }

  const status = scheduledTime ? 'scheduled' : 'pending';
  const { lastRowId } = await d.execute(
    `INSERT INTO messages (device_id, title, content, sender, priority, category, status, scheduled_time)
     VALUES (?, ?, ?, ?, ?, ?, ?, ?)`,
    [deviceId, title, content, sender || null, priority, category, status, scheduledTime || null],
  );

  return ok({ message_id: lastRowId }, '消息已创建', 201);
}

async function getMessages(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const deviceId = ctx.params.deviceId;
  const { page, pageSize } = parsePagination(ctx.query);

  if (!(await canAccessDevice(d, ctx.user, deviceId))) {
    return fail('无权访问该设备的消息', 403, 'FORBIDDEN');
  }

  const { items, total } = await d.paginate(
    `SELECT * FROM messages WHERE device_id = ? ORDER BY priority ASC, created_at DESC`,
    [deviceId],
    page,
    pageSize,
  );
  return paginated(items, total, page, pageSize);
}

async function getUnreadMessages(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const deviceId = ctx.params.deviceId;

  const rows = await d.query(
    `SELECT id, title, content, sender, priority, category, created_at
       FROM messages
      WHERE device_id = ? AND is_read = 0
      ORDER BY priority ASC, created_at DESC
      LIMIT 50`,
    [deviceId],
  );
  return ok(rows);
}

async function getPendingMessages(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const deviceId = ctx.params.deviceId;

  const rows = await d.query(
    `SELECT id, title, content, priority, category, scheduled_time, created_at
       FROM messages
      WHERE device_id = ? AND status IN ('pending', 'scheduled')
      ORDER BY priority ASC, created_at DESC
      LIMIT 50`,
    [deviceId],
  );
  return ok(rows);
}

async function markAsRead(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const deviceId = ctx.params.deviceId;
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const messageId = b.message_id ?? b.id;

  if (messageId !== undefined && messageId !== null) {
    const msgId = intParam(String(messageId));
    if (msgId === null) return fail('message_id 必须为整数', 400, 'VALIDATION');
    const { changes } = await d.execute(
      `UPDATE messages SET is_read = 1, status = 'read'
        WHERE id = ? AND device_id = ?`,
      [msgId, deviceId],
    );
    if (changes === 0) return fail('消息不存在', 404, 'NOT_FOUND');
    return ok(null, '已标记为已读');
  }

  // 未指定 ID 时标记该设备全部
  const { changes } = await d.execute(
    `UPDATE messages SET is_read = 1, status = 'read' WHERE device_id = ? AND is_read = 0`,
    [deviceId],
  );
  return ok({ count: changes }, `已标记 ${changes} 条为已读`);
}

async function deleteMessage(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const { deviceId, messageId } = ctx.params;
  const msgId = intParam(messageId);
  if (msgId === null) return fail('消息 ID 无效', 400, 'VALIDATION');

  if (!(await canAccessDevice(d, ctx.user, deviceId))) {
    return fail('无权删除该设备的消息', 403, 'FORBIDDEN');
  }

  const { changes } = await d.execute(
    `DELETE FROM messages WHERE id = ? AND device_id = ?`,
    [msgId, deviceId],
  );
  if (changes === 0) return fail('消息不存在', 404, 'NOT_FOUND');
  return ok(null, '消息已删除');
}

async function syncMessages(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const deviceId = ctx.params.deviceId;
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  // 设备上报已显示的 ID 列表，同步状态
  const displayed = Array.isArray(b.displayed_ids) ? b.displayed_ids : [];
  let updated = 0;

  for (const id of displayed) {
    const numId = Number(id);
    if (!Number.isFinite(numId)) continue;
    const { changes } = await d.execute(
      `UPDATE messages SET status = 'displayed', is_read = 1, displayed_at = datetime('now')
        WHERE id = ? AND device_id = ?`,
      [numId, deviceId],
    );
    updated += changes;
  }

  // 返回需要下发的新消息
  const pending = await d.query(
    `SELECT id, title, content, priority, category, created_at
       FROM messages
      WHERE device_id = ? AND is_read = 0
      ORDER BY priority ASC, created_at DESC
      LIMIT 20`,
    [deviceId],
  );

  return ok({ synced: updated, messages: pending });
}

export const messageRoutes: Route[] = [
  { method: 'POST', pattern: '/api/message', handler: sendMessage, auth: 'user_or_device' },
  { method: 'GET', pattern: '/api/message/:deviceId', handler: getMessages, auth: 'user' },
  { method: 'GET', pattern: '/api/message/:deviceId/unread', handler: getUnreadMessages, auth: 'device' },
  { method: 'GET', pattern: '/api/message/:deviceId/pending', handler: getPendingMessages, auth: 'device' },
  { method: 'PUT', pattern: '/api/message/:deviceId/read', handler: markAsRead, auth: 'device' },
  { method: 'POST', pattern: '/api/message/:deviceId/sync', handler: syncMessages, auth: 'device' },
  { method: 'DELETE', pattern: '/api/message/:deviceId/:messageId', handler: deleteMessage, auth: 'user' },
];
