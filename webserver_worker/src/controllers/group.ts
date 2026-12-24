/**
 * DeviceGroupController — 10 条路由
 */

import { createDb } from '../db';
import { ok, fail, intParam } from '../response';
import { canAccessDevice } from '../access';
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

  let parentId: number | null = null;
  if (b.parent_id !== undefined && b.parent_id !== null && b.parent_id !== '') {
    parentId = intParam(String(b.parent_id));
    if (parentId === null) return fail('parent_id 必须为整数', 400, 'VALIDATION');
    const parent = await d.queryOne(`SELECT id FROM device_groups WHERE id = ?`, [parentId]);
    if (!parent) return fail('父分组不存在', 404, 'NOT_FOUND');
  }

  const { lastRowId } = await d.execute(
    `INSERT INTO device_groups (name, description, parent_id) VALUES (?, ?, ?)`,
    [name, str(b.description) || null, parentId],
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
  const id = intParam(ctx.params.id);
  if (id === null) return fail('分组 ID 无效', 400, 'VALIDATION');
  const row = await d.queryOne(`SELECT * FROM device_groups WHERE id = ?`, [id]);
  if (!row) return fail('分组不存在', 404, 'NOT_FOUND');
  return ok(row);
}

async function getChildGroups(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('分组 ID 无效', 400, 'VALIDATION');
  const rows = await d.query(`SELECT * FROM device_groups WHERE parent_id = ? ORDER BY id ASC`, [id]);
  return ok(rows);
}

async function updateGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('分组 ID 无效', 400, 'VALIDATION');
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
    let newParent: number | null = null;
    if (b.parent_id !== null && b.parent_id !== '') {
      newParent = intParam(String(b.parent_id));
      if (newParent === null) return fail('parent_id 必须为整数', 400, 'VALIDATION');
    }
    if (newParent !== null) {
      // 防环：不能把自己设为父节点，也不能把祖先/其后代设为父节点
      if (newParent === id) return fail('不能将分组设为自己的父节点', 400, 'VALIDATION');
      const all = await d.query<{ id: number; parent_id: number | null }>(
        `SELECT id, parent_id FROM device_groups`,
      );
      const parentMap = new Map<number, number | null>();
      for (const r of all) parentMap.set(r.id, r.parent_id);
      if (!parentMap.has(newParent)) return fail('父分组不存在', 404, 'NOT_FOUND');
      let cursor: number | null | undefined = newParent;
      const seen = new Set<number>();
      while (cursor !== null && cursor !== undefined) {
        if (cursor === id) return fail('不能将分组移动到其子分组下（循环引用）', 400, 'VALIDATION');
        if (seen.has(cursor)) break;
        seen.add(cursor);
        cursor = parentMap.get(cursor) ?? null;
      }
    }
    fields.push('parent_id = ?');
    params.push(newParent);
  }

  if (fields.length === 0) return fail('没有要更新的字段', 400, 'VALIDATION');
  params.push(id);

  const { changes } = await d.execute(`UPDATE device_groups SET ${fields.join(', ')} WHERE id = ?`, params);
  if (changes === 0) return fail('分组不存在', 404, 'NOT_FOUND');
  return ok(null, '分组已更新');
}

async function deleteGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('分组 ID 无效', 400, 'VALIDATION');
  await d.execute(`DELETE FROM device_group_devices WHERE group_id = ?`, [id]);
  // 子分组提升为根分组，避免留下指向已删除分组的孤儿 parent_id
  await d.execute(`UPDATE device_groups SET parent_id = NULL WHERE parent_id = ?`, [id]);
  const { changes } = await d.execute(`DELETE FROM device_groups WHERE id = ?`, [id]);
  if (changes === 0) return fail('分组不存在', 404, 'NOT_FOUND');
  return ok(null, '分组已删除');
}

async function addDeviceToGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const groupId = intParam(b.group_id === undefined ? null : String(b.group_id));
  const deviceId = str(b.device_id);
  if (groupId === null || !deviceId) return fail('缺少 group_id 或 device_id', 400, 'VALIDATION');

  if (!(await canAccessDevice(d, ctx.user, deviceId))) {
    return fail('无权操作该设备', 403, 'FORBIDDEN');
  }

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
  const groupId = intParam(b.group_id === undefined ? null : String(b.group_id));
  const deviceId = str(b.device_id);
  if (groupId === null || !deviceId) return fail('缺少 group_id 或 device_id', 400, 'VALIDATION');

  if (!(await canAccessDevice(d, ctx.user, deviceId))) {
    return fail('无权操作该设备', 403, 'FORBIDDEN');
  }

  const { changes } = await d.execute(
    `DELETE FROM device_group_devices WHERE group_id = ? AND device_id = ?`,
    [groupId, deviceId],
  );
  if (changes === 0) return fail('设备不在该分组中', 404, 'NOT_FOUND');
  return ok(null, '已移出分组');
}

async function getDevicesByGroup(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = intParam(ctx.params.id);
  if (id === null) return fail('分组 ID 无效', 400, 'VALIDATION');
  const rows = await d.query<{ device_id: string }>(
    `SELECT d.* FROM device_group_devices gd
       JOIN devices d ON d.device_id = gd.device_id
      WHERE gd.group_id = ? ORDER BY d.id DESC`,
    [id],
  );
  if (ctx.user?.is_admin) return ok(rows);
  // 普通用户只能看到自己有权访问的设备
  const visible: typeof rows = [];
  for (const r of rows) {
    if (await canAccessDevice(d, ctx.user, r.device_id)) visible.push(r);
  }
  return ok(visible);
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
