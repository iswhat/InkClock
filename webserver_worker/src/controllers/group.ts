/**
 * DeviceGroupController — 10 条路由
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

async function createGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const name = str(b.name);
  if (!name) return fail('缺少分组名称', 400, 'VALIDATION');

  const exists = await d.queryOne(`SELECT id FROM device_groups WHERE name = ?`, [name]);
  if (exists) return fail('分组名称已存在', 409, 'DUPLICATE');

  const { lastRowId } = await d.execute(
    `INSERT INTO device_groups (name, description, parent_id) VALUES (?, ?, ?)`,
    [name, str(b.description) || null, b.parent_id ? Number(b.parent_id) : null],
  );
  return ok({ id: lastRowId }, '分组已创建', 201);
}

async function getGroups(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const rows = await d.query(
    `SELECT g.*,
            (SELECT COUNT(*) FROM device_group_devices gd WHERE gd.group_id = g.id) AS device_count
       FROM device_groups g ORDER BY g.id ASC`,
  );
  return ok(rows);
}

async function getGroupTree(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const rows = await d.query<{
    id: number;
    name: string;
    parent_id: number | null;
    description: string | null;
  }>(`SELECT * FROM device_groups ORDER BY id ASC`);

  // 组装树
  type Node = { id: number; name: string; description: string | null; children: Node[] };
  const map = new Map<number, Node>();
  for (const r of rows) {
    map.set(r.id, { id: r.id, name: r.name, description: r.description, children: [] });
  }
  const roots: Node[] = [];
  for (const r of rows) {
    const node = map.get(r.id)!;
    if (r.parent_id && map.has(r.parent_id)) {
      map.get(r.parent_id)!.children.push(node);
    } else {
      roots.push(node);
    }
  }
  return ok(roots);
}

async function getGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = Number(ctx.params.id);
  const row = await d.queryOne(`SELECT * FROM device_groups WHERE id = ?`, [id]);
  if (!row) return fail('分组不存在', 404, 'NOT_FOUND');
  return ok(row);
}

async function getChildGroups(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = Number(ctx.params.id);
  const rows = await d.query(`SELECT * FROM device_groups WHERE parent_id = ? ORDER BY id ASC`, [id]);
  return ok(rows);
}

async function updateGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = Number(ctx.params.id);
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const fields: string[] = [];
  const params: unknown[] = [];
  if (b.name !== undefined) {
    fields.push('name = ?');
    params.push(str(b.name));
  }
  if (b.description !== undefined) {
    fields.push('description = ?');
    params.push(str(b.description) || null);
  }
  if (b.parent_id !== undefined) {
    // 防环：不能把自己设为父节点
    if (Number(b.parent_id) === id) return fail('不能将分组设为自己的父节点', 400, 'VALIDATION');
    fields.push('parent_id = ?');
    params.push(b.parent_id ? Number(b.parent_id) : null);
  }

  if (fields.length === 0) return fail('没有要更新的字段', 400, 'VALIDATION');
  params.push(id);

  const { changes } = await d.execute(`UPDATE device_groups SET ${fields.join(', ')} WHERE id = ?`, params);
  if (changes === 0) return fail('分组不存在', 404, 'NOT_FOUND');
  return ok(null, '分组已更新');
}

async function deleteGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = Number(ctx.params.id);
  await d.execute(`DELETE FROM device_group_devices WHERE group_id = ?`, [id]);
  const { changes } = await d.execute(`DELETE FROM device_groups WHERE id = ?`, [id]);
  if (changes === 0) return fail('分组不存在', 404, 'NOT_FOUND');
  return ok(null, '分组已删除');
}

async function addDeviceToGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const groupId = Number(b.group_id);
  const deviceId = str(b.device_id);
  if (!groupId || !deviceId) return fail('缺少 group_id 或 device_id', 400, 'VALIDATION');

  const exists = await d.queryOne(
    `SELECT id FROM device_group_devices WHERE group_id = ? AND device_id = ?`,
    [groupId, deviceId],
  );
  if (exists) return fail('设备已在该分组中', 409, 'DUPLICATE');

  await d.execute(`INSERT INTO device_group_devices (group_id, device_id) VALUES (?, ?)`, [
    groupId,
    deviceId,
  ]);
  return ok(null, '已加入分组', 201);
}

async function removeDeviceFromGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const groupId = Number(b.group_id);
  const deviceId = str(b.device_id);
  if (!groupId || !deviceId) return fail('缺少 group_id 或 device_id', 400, 'VALIDATION');

  const { changes } = await d.execute(
    `DELETE FROM device_group_devices WHERE group_id = ? AND device_id = ?`,
    [groupId, deviceId],
  );
  if (changes === 0) return fail('设备不在该分组中', 404, 'NOT_FOUND');
  return ok(null, '已移出分组');
}

async function getDevicesByGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = Number(ctx.params.id);
  const rows = await d.query(
    `SELECT d.* FROM device_group_devices gd
       JOIN devices d ON d.device_id = gd.device_id
      WHERE gd.group_id = ? ORDER BY d.id DESC`,
    [id],
  );
  return ok(rows);
}

export const groupRoutes: Route[] = [
  { method: 'POST', pattern: '/api/group', handler: createGroup, auth: 'user' },
  { method: 'GET', pattern: '/api/group', handler: getGroups, auth: 'user' },
  { method: 'GET', pattern: '/api/group/tree', handler: getGroupTree, auth: 'user' },
  { method: 'POST', pattern: '/api/group/add_device', handler: addDeviceToGroup, auth: 'user' },
  { method: 'POST', pattern: '/api/group/remove_device', handler: removeDeviceFromGroup, auth: 'user' },
  { method: 'GET', pattern: '/api/group/devices/:id', handler: getDevicesByGroup, auth: 'user' },
  { method: 'GET', pattern: '/api/group/:id/children', handler: getChildGroups, auth: 'user' },
  { method: 'GET', pattern: '/api/group/:id', handler: getGroup, auth: 'user' },
  { method: 'PUT', pattern: '/api/group/:id', handler: updateGroup, auth: 'user' },
  { method: 'DELETE', pattern: '/api/group/:id', handler: deleteGroup, auth: 'user' },
];
