/**
 * FirmwarePushTaskController — 7 条路由
 */

import { createDb } from '../db';
import { ok, fail, parsePagination, paginated, intParam } from '../response';
import { canAccessDevice } from '../access';
import type { RequestContext, Route } from '../types';

const TASK_STATUSES = new Set(['pending', 'running', 'completed', 'failed', 'cancelled']);
const LOG_STATUSES = new Set(['pending', 'success', 'failed']);

function db(ctx: RequestContext) {
  return createDb(ctx.env.DB);
}

function str(v: unknown, fallback = ''): string {
  return v === undefined || v === null ? fallback : String(v).trim();
}

async function createPushTask(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const firmwareId = intParam(b.firmware_id === undefined ? null : String(b.firmware_id));
  if (firmwareId === null) return fail('缺少或非法 firmware_id', 400, 'VALIDATION');

  const fw = await d.queryOne<{ device_model: string | null }>(
    `SELECT device_model FROM firmware_versions WHERE id = ?`,
    [firmwareId],
  );
  if (!fw) return fail('固件版本不存在', 404, 'NOT_FOUND');

  const deviceIds = Array.isArray(b.device_ids)
    ? Array.from(new Set(b.device_ids.map((x) => String(x).trim()).filter(Boolean)))
    : [];
  if (deviceIds.length > 200) return fail('单次最多推送 200 台设备', 400, 'VALIDATION');

  const { lastRowId } = await d.execute(
    `INSERT INTO firmware_push_tasks (firmware_id, device_model, status, total_devices)
     VALUES (?, ?, 'pending', ?)`,
    [firmwareId, fw.device_model, deviceIds.length],
  );

  // 批量写入推送日志（每批 50 条）
  for (let i = 0; i < deviceIds.length; i += 50) {
    const chunk = deviceIds.slice(i, i + 50);
    const stmts = chunk.map((devId) =>
      ctx.env.DB.prepare(
        `INSERT INTO firmware_push_logs (task_id, device_id, status) VALUES (?, ?, 'pending')`,
      ).bind(lastRowId, devId),
    );
    await d.batch(stmts);
  }
  return ok({ id: lastRowId }, '推送任务已创建', 201);
}

async function getPushTasks(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const { items, total } = await d.paginate(
    `SELECT t.*, f.version AS firmware_version
       FROM firmware_push_tasks t
       LEFT JOIN firmware_versions f ON f.id = t.firmware_id
      ORDER BY t.id DESC`,
    [],
    page,
    pageSize,
  );
  return paginated(items, total, page, pageSize);
}

async function getPushTask(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('任务 ID 无效', 400, 'VALIDATION');
  const task = await d.queryOne(`SELECT * FROM firmware_push_tasks WHERE id = ?`, [id]);
  if (!task) return fail('任务不存在', 404, 'NOT_FOUND');

  const logs = await d.query(`SELECT * FROM firmware_push_logs WHERE task_id = ? ORDER BY id ASC`, [id]);
  return ok({ ...task, logs });
}

async function updatePushTaskStatus(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('任务 ID 无效', 400, 'VALIDATION');
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const status = str(b.status);
  if (!status) return fail('缺少 status', 400, 'VALIDATION');
  if (!TASK_STATUSES.has(status)) {
    return fail(`status 非法，允许值：${Array.from(TASK_STATUSES).join('/')}`, 400, 'VALIDATION');
  }

  const { changes } = await d.execute(
    `UPDATE firmware_push_tasks SET status = ?, updated_at = datetime('now') WHERE id = ?`,
    [status, id],
  );
  if (changes === 0) return fail('任务不存在', 404, 'NOT_FOUND');
  return ok(null, '任务状态已更新');
}

async function deletePushTask(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('任务 ID 无效', 400, 'VALIDATION');
  await d.execute(`DELETE FROM firmware_push_logs WHERE task_id = ?`, [id]);
  const { changes } = await d.execute(`DELETE FROM firmware_push_tasks WHERE id = ?`, [id]);
  if (changes === 0) return fail('任务不存在', 404, 'NOT_FOUND');
  return ok(null, '任务已删除');
}

async function addPushLog(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const taskId = intParam(b.task_id === undefined ? null : String(b.task_id));
  const deviceId = str(b.device_id);
  if (taskId === null || !deviceId) return fail('缺少 task_id 或 device_id', 400, 'VALIDATION');

  const task = await d.queryOne(`SELECT id FROM firmware_push_tasks WHERE id = ?`, [taskId]);
  if (!task) return fail('任务不存在', 404, 'NOT_FOUND');

  const status = str(b.status) || 'pending';
  if (!LOG_STATUSES.has(status)) return fail('status 必须为 pending/success/failed', 400, 'VALIDATION');

  // 普通登录用户只能给自己绑定的设备写日志；设备侧（API Key）不受限
  if (ctx.user && !ctx.user.is_admin && !(await canAccessDevice(d, ctx.user, deviceId))) {
    return fail('无权操作该设备', 403, 'FORBIDDEN');
  }

  await d.execute(
    `INSERT INTO firmware_push_logs (task_id, device_id, status, message) VALUES (?, ?, ?, ?)`,
    [taskId, deviceId, status, str(b.message) || null],
  );

  // 同步更新任务统计
  const success = (await d.scalar<number>(
    `SELECT COUNT(*) FROM firmware_push_logs WHERE task_id = ? AND status = 'success'`,
    [taskId],
  )) ?? 0;
  const failCount = (await d.scalar<number>(
    `SELECT COUNT(*) FROM firmware_push_logs WHERE task_id = ? AND status = 'failed'`,
    [taskId],
  )) ?? 0;

  await d.execute(
    `UPDATE firmware_push_tasks SET success_count = ?, fail_count = ?, updated_at = datetime('now')
      WHERE id = ?`,
    [success, failCount, taskId],
  );

  return ok(null, '日志已添加', 201);
}

async function batchAddPushLogs(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const taskId = intParam(b.task_id === undefined ? null : String(b.task_id));
  const logs = Array.isArray(b.logs) ? (b.logs as Array<Record<string, unknown>>) : [];
  if (taskId === null || logs.length === 0) return fail('缺少 task_id 或 logs', 400, 'VALIDATION');
  if (logs.length > 100) return fail('单次最多上报 100 条日志', 400, 'VALIDATION');

  const task = await d.queryOne(`SELECT id FROM firmware_push_tasks WHERE id = ?`, [taskId]);
  if (!task) return fail('任务不存在', 404, 'NOT_FOUND');

  let added = 0;
  for (const lg of logs) {
    const devId = str(lg.device_id);
    if (!devId) continue;
    const status = str(lg.status) || 'pending';
    if (!LOG_STATUSES.has(status)) return fail('status 必须为 pending/success/failed', 400, 'VALIDATION');
    if (ctx.user && !ctx.user.is_admin && !(await canAccessDevice(d, ctx.user, devId))) {
      return fail('无权操作该设备', 403, 'FORBIDDEN');
    }
    await d.execute(
      `INSERT INTO firmware_push_logs (task_id, device_id, status, message) VALUES (?, ?, ?, ?)`,
      [taskId, devId, status, str(lg.message) || null],
    );
    added++;
  }

  const success = (await d.scalar<number>(
    `SELECT COUNT(*) FROM firmware_push_logs WHERE task_id = ? AND status = 'success'`,
    [taskId],
  )) ?? 0;
  const failCount = (await d.scalar<number>(
    `SELECT COUNT(*) FROM firmware_push_logs WHERE task_id = ? AND status = 'failed'`,
    [taskId],
  )) ?? 0;
  await d.execute(
    `UPDATE firmware_push_tasks SET success_count = ?, fail_count = ?, updated_at = datetime('now')
      WHERE id = ?`,
    [success, failCount, taskId],
  );

  return ok({ added }, '批量日志已添加', 201);
}

export const pushTaskRoutes: Route[] = [
  { method: 'POST', pattern: '/api/push_task', handler: createPushTask, auth: 'admin' },
  { method: 'GET', pattern: '/api/push_task', handler: getPushTasks, auth: 'user' },
  { method: 'POST', pattern: '/api/push_task/add_log', handler: addPushLog, auth: 'user_or_device' },
  { method: 'POST', pattern: '/api/push_task/batch_log', handler: batchAddPushLogs, auth: 'user_or_device' },
  { method: 'GET', pattern: '/api/push_task/:id', handler: getPushTask, auth: 'user' },
  { method: 'PUT', pattern: '/api/push_task/:id', handler: updatePushTaskStatus, auth: 'admin' },
  { method: 'DELETE', pattern: '/api/push_task/:id', handler: deletePushTask, auth: 'admin' },
];
