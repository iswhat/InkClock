/**
 * DeviceTagController — 11 条路由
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

async function createTag(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const name = str(b.name);
  if (!name) return fail('缺少标签名称', 400, 'VALIDATION');

  const exists = await d.queryOne(`SELECT id FROM device_tags WHERE name = ?`, [name]);
  if (exists) return fail('标签已存在', 409, 'DUPLICATE');

  const { lastRowId } = await d.execute(
    `INSERT INTO device_tags (name, color, description) VALUES (?, ?, ?)`,
    [name, str(b.color) || null, str(b.description) || null],
  );
  return ok({ id: lastRowId }, '标签已创建', 201);
}

async function getTags(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const rows = await d.query(
    `SELECT t.*,
            (SELECT COUNT(*) FROM device_tag_relations r WHERE r.tag_id = t.id) AS device_count
       FROM device_tags t ORDER BY t.id ASC`,
  );
  return ok(rows);
}

async function getTag(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const row = await d.queryOne(`SELECT * FROM device_tags WHERE id = ?`, [Number(ctx.params.id)]);
  if (!row) return fail('标签不存在', 404, 'NOT_FOUND');
  return ok(row);
}

async function updateTag(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = Number(ctx.params.id);
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const fields: string[] = [];
  const params: unknown[] = [];
  if (b.name !== undefined) {
    fields.push('name = ?');
    params.push(str(b.name));
  }
  if (b.color !== undefined) {
    fields.push('color = ?');
    params.push(str(b.color) || null);
  }
  if (b.description !== undefined) {
    fields.push('description = ?');
    params.push(str(b.description) || null);
  }
  if (fields.length === 0) return fail('没有要更新的字段', 400, 'VALIDATION');
  params.push(id);

  const { changes } = await d.execute(`UPDATE device_tags SET ${fields.join(', ')} WHERE id = ?`, params);
  if (changes === 0) return fail('标签不存在', 404, 'NOT_FOUND');
  return ok(null, '标签已更新');
}

async function deleteTag(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = Number(ctx.params.id);
  await d.execute(`DELETE FROM device_tag_relations WHERE tag_id = ?`, [id]);
  const { changes } = await d.execute(`DELETE FROM device_tags WHERE id = ?`, [id]);
  if (changes === 0) return fail('标签不存在', 404, 'NOT_FOUND');
  return ok(null, '标签已删除');
}

async function addTagToDevice(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const tagId = Number(b.tag_id);
  const deviceId = str(b.device_id);
  if (!tagId || !deviceId) return fail('缺少 tag_id 或 device_id', 400, 'VALIDATION');

  const exists = await d.queryOne(
    `SELECT id FROM device_tag_relations WHERE tag_id = ? AND device_id = ?`,
    [tagId, deviceId],
  );
  if (exists) return fail('设备已有该标签', 409, 'DUPLICATE');

  await d.execute(`INSERT INTO device_tag_relations (tag_id, device_id) VALUES (?, ?)`, [tagId, deviceId]);
  return ok(null, '标签已添加', 201);
}

async function removeTagFromDevice(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const tagId = Number(b.tag_id);
  const deviceId = str(b.device_id);
  if (!tagId || !deviceId) return fail('缺少 tag_id 或 device_id', 400, 'VALIDATION');

  const { changes } = await d.execute(
    `DELETE FROM device_tag_relations WHERE tag_id = ? AND device_id = ?`,
    [tagId, deviceId],
  );
  if (changes === 0) return fail('未找到关联', 404, 'NOT_FOUND');
  return ok(null, '标签已移除');
}

/** 批量为设备打标：{ tag_id, device_ids: [] } */
async function batchAddTags(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const tagId = Number(b.tag_id);
  const deviceIds = Array.isArray(b.device_ids) ? b.device_ids.map(String) : [];
  if (!tagId || deviceIds.length === 0) return fail('缺少 tag_id 或 device_ids', 400, 'VALIDATION');

  let added = 0;
  for (const devId of deviceIds) {
    const exists = await d.queryOne(
      `SELECT id FROM device_tag_relations WHERE tag_id = ? AND device_id = ?`,
      [tagId, devId],
    );
    if (!exists) {
      await d.execute(`INSERT INTO device_tag_relations (tag_id, device_id) VALUES (?, ?)`, [tagId, devId]);
      added++;
    }
  }
  return ok({ added, skipped: deviceIds.length - added }, '批量添加完成');
}

async function batchRemoveTags(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const tagId = Number(b.tag_id);
  const deviceIds = Array.isArray(b.device_ids) ? b.device_ids.map(String) : [];
  if (!tagId || deviceIds.length === 0) return fail('缺少 tag_id 或 device_ids', 400, 'VALIDATION');

  let removed = 0;
  for (const devId of deviceIds) {
    const { changes } = await d.execute(
      `DELETE FROM device_tag_relations WHERE tag_id = ? AND device_id = ?`,
      [tagId, devId],
    );
    removed += changes;
  }
  return ok({ removed }, '批量移除完成');
}

async function getDevicesByTag(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = Number(ctx.params.id);
  const rows = await d.query(
    `SELECT d.* FROM device_tag_relations r
       JOIN devices d ON d.device_id = r.device_id
      WHERE r.tag_id = ? ORDER BY d.id DESC`,
    [id],
  );
  return ok(rows);
}

async function getTagsByDevice(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const deviceId = ctx.params.deviceId;
  const rows = await d.query(
    `SELECT t.* FROM device_tag_relations r
       JOIN device_tags t ON t.id = r.tag_id
      WHERE r.device_id = ? ORDER BY t.id ASC`,
    [deviceId],
  );
  return ok(rows);
}

export const tagRoutes: Route[] = [
  { method: 'POST', pattern: '/api/tag', handler: createTag, auth: 'user' },
  { method: 'GET', pattern: '/api/tag', handler: getTags, auth: 'user' },
  { method: 'POST', pattern: '/api/tag/add_device', handler: addTagToDevice, auth: 'user' },
  { method: 'POST', pattern: '/api/tag/remove_device', handler: removeTagFromDevice, auth: 'user' },
  { method: 'POST', pattern: '/api/tag/batch_add', handler: batchAddTags, auth: 'user' },
  { method: 'POST', pattern: '/api/tag/batch_remove', handler: batchRemoveTags, auth: 'user' },
  { method: 'GET', pattern: '/api/tag/devices/:id', handler: getDevicesByTag, auth: 'user' },
  { method: 'GET', pattern: '/api/tag/device_tags/:deviceId', handler: getTagsByDevice, auth: 'user' },
  { method: 'GET', pattern: '/api/tag/:id', handler: getTag, auth: 'user' },
  { method: 'PUT', pattern: '/api/tag/:id', handler: updateTag, auth: 'user' },
  { method: 'DELETE', pattern: '/api/tag/:id', handler: deleteTag, auth: 'user' },
];
