/**
 * FirmwarePushTaskController — 7 条路由
 */

import { createDb } from '../db';
import { ok, fail, parsePagination, paginated } from '../response';
import type { RequestContext, Route } from '../types';

function db(ctx: RequestContext) {
  return createDb(ctx.env.DB);
}

function str(v: unknown, fallback = ''): string {
  return v === undefined || v === null ? fallback : String(v).trim();
}

async function createPushTask(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const firmwareId = Number(b.firmware_id);
  if (!firmwareId) return fail('缺少 firmware_id', 400, 'VALIDATION');

  const fw = await d.queryOne<{ device_model: string | null }>(
    `SELECT device_model FROM firmware_versions WHERE id = ?`,
    [firmwareId],
  );
  if (!fw) return fail('固件版本不存在', 404, 'NOT_FOUND');

  const deviceIds = Array.isArray(b.device_ids) ? b.device_ids.map(String) : [];
  const { lastRowId } = await d.execute(
    `INSERT INTO firmware_push_tasks (firmware_id, device_model, status, total_devices)
     VALUES (?, ?, 'pending', ?)`,
    [firmwareId, fw.device_model, deviceIds.length],
  );

  for (const devId of deviceIds) {
    await d.execute(`INSERT INTO firmware_push_logs (task_id, device_id, status) VALUES (?, ?, 'pending')`, [
      lastRowId,
      devId,
    ]);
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
  const id = Number(ctx.params.id);
  const task = await d.queryOne(`SELECT * FROM firmware_push_tasks WHERE id = ?`, [id]);
  if (!task) return fail('任务不存在', 404, 'NOT_FOUND');

  const logs = await d.query(`SELECT * FROM firmware_push_logs WHERE task_id = ? ORDER BY id ASC`, [id]);
  return ok({ ...task, logs });
}

async function updatePushTaskStatus(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = Number(ctx.params.id);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const status = str(b.status);
  if (!status) return fail('缺少 status', 400, 'VALIDATION');

  const { changes } = await d.execute(
    `UPDATE firmware_push_tasks SET status = ?, updated_at = datetime('now') WHERE id = ?`,
    [status, id],
  );
  if (changes === 0) return fail('任务不存在', 404, 'NOT_FOUND');
  return ok(null, '任务状态已更新');
}

async function deletePushTask(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = Number(ctx.params.id);
  await d.execute(`DELETE FROM firmware_push_logs WHERE task_id = ?`, [id]);
  const { changes } = await d.execute(`DELETE FROM firmware_push_tasks WHERE id = ?`, [id]);
  if (changes === 0) return fail('任务不存在', 404, 'NOT_FOUND');
  return ok(null, '任务已删除');
}

async function addPushLog(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const taskId = Number(b.task_id);
  const deviceId = str(b.device_id);
  if (!taskId || !deviceId) return fail('缺少 task_id 或 device_id', 400, 'VALIDATION');

  const status = str(b.status) || 'pending';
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
  const taskId = Number(b.task_id);
  const logs = Array.isArray(b.logs) ? (b.logs as Array<Record<string, unknown>>) : [];
  if (!taskId || logs.length === 0) return fail('缺少 task_id 或 logs', 400, 'VALIDATION');

  for (const lg of logs) {
    await d.execute(
      `INSERT INTO firmware_push_logs (task_id, device_id, status, message) VALUES (?, ?, ?, ?)`,
      [taskId, str(lg.device_id), str(lg.status) || 'pending', str(lg.message) || null],
    );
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

  return ok({ added: logs.length }, '批量日志已添加', 201);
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
