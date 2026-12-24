/**
 * FirmwareController — 8 条路由
 * 固件版本增删改查、发布、部署
 */

import { createDb } from '../db';
import { ok, fail, parsePagination, paginated, intParam } from '../response';
import type { RequestContext, Route } from '../types';

function db(ctx: RequestContext) {
  return createDb(ctx.env.DB);
}

function str(v: unknown, fallback = ''): string {
  return v === undefined || v === null ? fallback : String(v).trim();
}

async function addVersion(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const version = str(b.version);
  if (!version) return fail('缺少 version', 400, 'VALIDATION');

  const deviceModel = str(b.device_model);
  const exists = await d.queryOne(
    `SELECT id FROM firmware_versions WHERE version = ? AND device_model IS ?`,
    [version, deviceModel || null],
  );
  if (exists) return fail('该版本已存在', 409, 'DUPLICATE');

  let fileSize: number | null = null;
  if (b.file_size !== undefined && b.file_size !== null && b.file_size !== '') {
    fileSize = intParam(String(b.file_size));
    if (fileSize === null || fileSize < 0) return fail('file_size 必须为非负整数', 400, 'VALIDATION');
  }

  const { lastRowId } = await d.execute(
    `INSERT INTO firmware_versions
       (version, device_model, file_path, file_size, file_hash, release_notes, is_active)
     VALUES (?, ?, ?, ?, ?, ?, 0)`,
    [
      version,
      deviceModel || null,
      str(b.file_path) || null,
      fileSize,
      str(b.file_hash) || null,
      str(b.release_notes) || null,
    ],
  );
  return ok({ id: lastRowId }, '版本已添加', 201);
}

async function getAllVersions(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const model = str(ctx.query.get('device_model'));

  const where = model ? 'WHERE device_model = ?' : '';
  const params = model ? [model] : [];

  const { items, total } = await d.paginate(
    `SELECT * FROM firmware_versions ${where} ORDER BY id DESC`,
    params,
    page,
    pageSize,
  );
  return paginated(items, total, page, pageSize);
}

async function getActiveVersion(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const model = ctx.params.model;

  const row = await d.queryOne(
    `SELECT * FROM firmware_versions
      WHERE is_active = 1 AND (device_model = ? OR device_model IS NULL)
      ORDER BY id DESC LIMIT 1`,
    [model],
  );
  if (!row) return fail('没有可用的固件版本', 404, 'NOT_FOUND');
  return ok(row);
}

async function getVersion(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('版本 ID 无效', 400, 'VALIDATION');
  const row = await d.queryOne(`SELECT * FROM firmware_versions WHERE id = ?`, [id]);
  if (!row) return fail('版本不存在', 404, 'NOT_FOUND');
  return ok(row);
}

async function updateVersion(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('版本 ID 无效', 400, 'VALIDATION');
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const fields: string[] = [];
  const params: unknown[] = [];

  for (const [col, val] of [
    ['version', b.version],
    ['device_model', b.device_model],
    ['file_path', b.file_path],
    ['release_notes', b.release_notes],
  ] as const) {
    if (val !== undefined) {
      fields.push(`${col} = ?`);
      params.push(str(val) || null);
    }
  }
  if (b.file_size !== undefined) {
    if (b.file_size === null || b.file_size === '') {
      fields.push('file_size = ?');
      params.push(null);
    } else {
      const fileSize = intParam(String(b.file_size));
      if (fileSize === null || fileSize < 0) return fail('file_size 必须为非负整数', 400, 'VALIDATION');
      fields.push('file_size = ?');
      params.push(fileSize);
    }
  }
  if (b.file_hash !== undefined) {
    fields.push('file_hash = ?');
    params.push(str(b.file_hash) || null);
  }

  if (fields.length === 0) return fail('没有要更新的字段', 400, 'VALIDATION');

  params.push(id);
  const { changes } = await d.execute(
    `UPDATE firmware_versions SET ${fields.join(', ')} WHERE id = ?`,
    params,
  );
  if (changes === 0) return fail('版本不存在', 404, 'NOT_FOUND');
  return ok(null, '版本已更新');
}

async function publishVersion(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('版本 ID 无效', 400, 'VALIDATION');

  const ver = await d.queryOne<{ device_model: string | null }>(
    `SELECT device_model FROM firmware_versions WHERE id = ?`,
    [id],
  );
  if (!ver) return fail('版本不存在', 404, 'NOT_FOUND');

  // 同一型号只能有一个 active 版本
  if (ver.device_model) {
    await d.execute(
      `UPDATE firmware_versions SET is_active = 0 WHERE device_model = ?`,
      [ver.device_model],
    );
  } else {
    await d.execute(`UPDATE firmware_versions SET is_active = 0 WHERE device_model IS NULL`);
  }

  await d.execute(`UPDATE firmware_versions SET is_active = 1 WHERE id = ?`, [id]);
  return ok(null, '版本已发布');
}

async function deployVersion(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('版本 ID 无效', 400, 'VALIDATION');
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const ver = await d.queryOne<{ id: number; device_model: string | null }>(
    `SELECT id, device_model FROM firmware_versions WHERE id = ?`,
    [id],
  );
  if (!ver) return fail('版本不存在', 404, 'NOT_FOUND');

  // 目标设备：显式指定或该型号全部设备
  let devices: Array<{ device_id: string }>;
  const explicit = Array.isArray(b.device_ids) ? b.device_ids.map(String) : null;

  if (explicit && explicit.length) {
    // 去重 + 限制单次部署规模，避免超长 IN 列表与大量逐条插入
    const ids = Array.from(new Set(explicit.map((x) => x.trim()).filter(Boolean)));
    if (ids.length > 200) return fail('单次最多部署 200 台设备', 400, 'VALIDATION');
    devices = [];
    // 分块查询，每块 50 个占位符
    for (let i = 0; i < ids.length; i += 50) {
      const chunk = ids.slice(i, i + 50);
      const placeholders = chunk.map(() => '?').join(',');
      const rows = await d.query<{ device_id: string }>(
        `SELECT device_id FROM devices WHERE device_id IN (${placeholders})`,
        chunk,
      );
      devices.push(...rows);
    }
  } else if (ver.device_model) {
    devices = await d.query<{ device_id: string }>(
      `SELECT device_id FROM devices WHERE hardware_model = ?`,
      [ver.device_model],
    );
  } else {
    devices = await d.query<{ device_id: string }>(`SELECT device_id FROM devices`);
  }

  // 创建推送任务
  const { lastRowId: taskId } = await d.execute(
    `INSERT INTO firmware_push_tasks (firmware_id, device_model, status, total_devices)
     VALUES (?, ?, 'pending', ?)`,
    [ver.id, ver.device_model, devices.length],
  );

  // 批量写入推送日志（每批 50 条）
  for (let i = 0; i < devices.length; i += 50) {
    const chunk = devices.slice(i, i + 50);
    const stmts = chunk.map((dev) =>
      ctx.env.DB.prepare(
        `INSERT INTO firmware_push_logs (task_id, device_id, status) VALUES (?, ?, 'pending')`,
      ).bind(taskId, dev.device_id),
    );
    await d.batch(stmts);
  }

  return ok({ task_id: taskId, device_count: devices.length }, '部署任务已创建', 201);
}

async function deleteVersion(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('版本 ID 无效', 400, 'VALIDATION');

  const ver = await d.queryOne<{ is_active: number }>(
    `SELECT is_active FROM firmware_versions WHERE id = ?`,
    [id],
  );
  if (!ver) return fail('版本不存在', 404, 'NOT_FOUND');
  if (ver.is_active) return fail('不能删除已发布的版本，请先取消发布', 400, 'VALIDATION');

  await d.execute(`DELETE FROM firmware_versions WHERE id = ?`, [id]);
  return ok(null, '版本已删除');
}

export const firmwareRoutes: Route[] = [
  { method: 'POST', pattern: '/api/firmware', handler: addVersion, auth: 'admin' },
  { method: 'GET', pattern: '/api/firmware', handler: getAllVersions, auth: 'user' },
  { method: 'GET', pattern: '/api/firmware/active/:model', handler: getActiveVersion, auth: 'device' },
  { method: 'PUT', pattern: '/api/firmware/publish/:id', handler: publishVersion, auth: 'admin' },
  { method: 'POST', pattern: '/api/firmware/:id/deploy', handler: deployVersion, auth: 'admin' },
  { method: 'GET', pattern: '/api/firmware/:id', handler: getVersion, auth: 'user' },
  { method: 'PUT', pattern: '/api/firmware/:id', handler: updateVersion, auth: 'admin' },
  { method: 'DELETE', pattern: '/api/firmware/:id', handler: deleteVersion, auth: 'admin' },
];
