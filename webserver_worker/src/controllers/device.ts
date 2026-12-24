/**
 * DeviceController — 5 条路由
 * 设备注册、列表、详情、删除、状态更新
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

/** 由 MAC 推导幂等设备 ID */
function deriveDeviceId(mac: string): string {
  const clean = mac.replace(/[^0-9a-fA-F]/g, '').toUpperCase();
  let hash = 0x811c9dc5;
  for (let i = 0; i < clean.length; i++) {
    hash ^= clean.charCodeAt(i);
    hash = Math.imul(hash, 0x01000193) >>> 0;
  }
  return `IC-${hash.toString(16).padStart(8, '0').toUpperCase()}`;
}

async function registerDevice(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;

  const mac = str(b.mac_address);
  const ip = str(b.ip_address);
  const model = str(b.model) || str(b.hardware_model);
  const fwVersion = str(b.firmware_version);
  const givenId = str(b.device_id);

  if (!mac && !givenId) return fail('缺少 mac_address 或 device_id', 400, 'VALIDATION');

  const deviceId = givenId || deriveDeviceId(mac);
  const now = new Date().toISOString();

  const existing = await d.queryOne<{ id: number }>(
    `SELECT id FROM devices WHERE device_id = ?`,
    [deviceId],
  );

  if (existing) {
    await d.execute(
      `UPDATE devices
          SET mac_address = ?, ip_address = ?, hardware_model = ?,
              firmware_version = ?, status = 1, last_seen = ?
        WHERE device_id = ?`,
      [mac || null, ip || null, model || null, fwVersion || null, now, deviceId],
    );
  } else {
    await d.execute(
      `INSERT INTO devices
         (device_id, name, mac_address, ip_address, hardware_model, firmware_version, status, last_seen)
       VALUES (?, ?, ?, ?, ?, ?, 1, ?)`,
      [deviceId, model || deviceId, mac || null, ip || null, model || null, fwVersion || null, now],
    );
  }

  return ok({ device_id: deviceId, id: deviceId }, '设备已注册');
}

async function getDevices(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const keyword = str(ctx.query.get('keyword'));
  const status = ctx.query.get('status');

  const conds: string[] = [];
  const params: unknown[] = [];

  if (keyword) {
    conds.push('(d.device_id LIKE ? OR d.name LIKE ? OR d.mac_address LIKE ?)');
    params.push(`%${keyword}%`, `%${keyword}%`, `%${keyword}%`);
  }
  if (status !== null && status !== '') {
    const st = intParam(status);
    if (st === null) return fail('status 参数必须为整数', 400, 'VALIDATION');
    conds.push('d.status = ?');
    params.push(st);
  }

  // 普通用户只能看到自己绑定的设备（与 PHP 版行为一致）
  if (!ctx.user?.is_admin) {
    if (!ctx.user) return fail('需要登录', 401, 'UNAUTHORIZED');
    conds.push(
      `(d.user_id = ? OR EXISTS (SELECT 1 FROM user_devices ud WHERE ud.device_id = d.device_id AND ud.user_id = ?))`,
    );
    params.push(ctx.user.id, ctx.user.id);
  }

  const where = conds.length ? `WHERE ${conds.join(' AND ')}` : '';
  const { items, total } = await d.paginate(
    `SELECT d.* FROM devices d ${where} ORDER BY d.id DESC`,
    params,
    page,
    pageSize,
  );
  return paginated(items, total, page, pageSize);
}

async function getDevice(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = ctx.params.id;

  // 支持按数字主键或 device_id 查询
  const row = /^\d+$/.test(id)
    ? await d.queryOne(`SELECT * FROM devices WHERE id = ?`, [Number(id)])
    : await d.queryOne(`SELECT * FROM devices WHERE device_id = ?`, [id]);

  if (!row) return fail('设备不存在', 404, 'NOT_FOUND');

  const devId = String((row as Record<string, unknown>).device_id ?? '');
  if (!(await canAccessDevice(d, ctx.user, devId))) {
    return fail('无权访问该设备', 403, 'FORBIDDEN');
  }

  // 附带标签与分组（关系表存的是 device_id 字符串，不是数字主键）
  const tags = await d.query(
    `SELECT t.id, t.name, t.color
       FROM device_tag_relations r JOIN device_tags t ON t.id = r.tag_id
      WHERE r.device_id = ?`,
    [devId],
  );
  const groups = await d.query(
    `SELECT g.id, g.name
       FROM device_group_devices gd JOIN device_groups g ON g.id = gd.group_id
      WHERE gd.device_id = ?`,
    [devId],
  );
  return ok({ ...row, tags, groups });
}

async function deleteDevice(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const id = ctx.params.id;

  const dev = /^\d+$/.test(id)
    ? await d.queryOne<{ device_id: string }>(`SELECT device_id FROM devices WHERE id = ?`, [Number(id)])
    : await d.queryOne<{ device_id: string }>(`SELECT device_id FROM devices WHERE device_id = ?`, [id]);

  if (!dev) return fail('设备不存在', 404, 'NOT_FOUND');

  if (!(await canAccessDevice(d, ctx.user, dev.device_id))) {
    return fail('无权删除该设备', 403, 'FORBIDDEN');
  }

  // 级联清理关联数据
  await d.execute(`DELETE FROM user_devices WHERE device_id = ?`, [dev.device_id]);
  await d.execute(`DELETE FROM device_group_devices WHERE device_id = ?`, [dev.device_id]);
  await d.execute(`DELETE FROM device_tag_relations WHERE device_id = ?`, [dev.device_id]);
  await d.execute(`DELETE FROM device_plugins WHERE device_id = ?`, [dev.device_id]);
  await d.execute(`DELETE FROM messages WHERE device_id = ?`, [dev.device_id]);
  await d.execute(`DELETE FROM devices WHERE device_id = ?`, [dev.device_id]);

  return ok(null, '设备已删除');
}

async function updateDeviceStatus(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = (ctx.body ?? {}) as Record<string, unknown>;
  const deviceId = str(b.device_id);
  if (!deviceId) return fail('缺少 device_id', 400, 'VALIDATION');

  const status = b.status !== undefined ? intParam(String(b.status)) : 1;
  if (status === null) return fail('status 必须为整数', 400, 'VALIDATION');
  const now = new Date().toISOString();

  const { changes } = await d.execute(
    `UPDATE devices SET status = ?, last_seen = ?, ip_address = COALESCE(?, ip_address)
      WHERE device_id = ?`,
    [status, now, str(b.ip_address) || null, deviceId],
  );
  if (changes === 0) return fail('设备不存在', 404, 'NOT_FOUND');
  return ok(null, '状态已更新');
}

export const deviceRoutes: Route[] = [
  { method: 'POST', pattern: '/api/device', handler: registerDevice, auth: 'user_or_device' },
  { method: 'GET', pattern: '/api/device', handler: getDevices, auth: 'user' },
  { method: 'POST', pattern: '/api/device/status', handler: updateDeviceStatus, auth: 'user_or_device' },
  { method: 'GET', pattern: '/api/device/:id', handler: getDevice, auth: 'user' },
  { method: 'DELETE', pattern: '/api/device/:id', handler: deleteDevice, auth: 'user' },
];
