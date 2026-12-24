/**
 * UserController — 25 条路由
 *
 * 覆盖：注册、登录、用户信息、设备绑定、密码管理、个人设置、用户 CRUD
 */

import { hashPassword, verifyPassword, signJwt, sha256Hex } from '../auth';
// ---------------------------------------------------------------------------
// 密码重置令牌工具
// ---------------------------------------------------------------------------

/** 生成 32 字节（64 个十六进制字符）随机令牌 */
function newToken(): string {
  const bytes = new Uint8Array(32);
  crypto.getRandomValues(bytes);
  return Array.from(bytes, (b) => b.toString(16).padStart(2, '0')).join('');
}

// sha256Hex 从 '../auth' 导入，此处不再重复定义。
//
// 这里原本有一份功能完全相同的本地实现，同时文件顶部又从 '../auth' 导入了
// 同名函数 —— 导入声明与本地声明冲突（tsc 报 TS2440）。两份实现等价，
// 保留 auth.ts 里的那一份，它是模块级唯一来源，其他文件也共用。

import { createDb } from '../db';
import { ok, fail, parsePagination, paginated } from '../response';
import type { RequestContext, Route, AuthUser } from '../types';

function db(ctx: RequestContext) {
  return createDb(ctx.env.DB);
}

function body(ctx: RequestContext): Record<string, unknown> {
  return (ctx.body ?? {}) as Record<string, unknown>;
}

function str(v: unknown, fallback = ''): string {
  return v === undefined || v === null ? fallback : String(v).trim();
}

/** 校验密码强度：至少 8 位，含字母与数字 */
function validatePassword(pwd: string): string | null {
  if (pwd.length < 8) return '密码长度至少 8 位';
  if (!/[A-Za-z]/.test(pwd)) return '密码必须包含字母';
  if (!/\d/.test(pwd)) return '密码必须包含数字';
  return null;
}

// ---------------------------------------------------------------------------
// 注册 / 登录
// ---------------------------------------------------------------------------

async function register(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = body(ctx);
  const username = str(b.username);
  const password = str(b.password);
  const email = str(b.email);

  if (!username || username.length < 3) return fail('用户名至少 3 个字符', 400, 'VALIDATION');
  if (!password) return fail('密码不能为空', 400, 'VALIDATION');
  const pwdErr = validatePassword(password);
  if (pwdErr) return fail(pwdErr, 400, 'VALIDATION');

  const exists = await d.queryOne<{ id: number }>(`SELECT id FROM users WHERE username = ?`, [username]);
  if (exists) return fail('用户名已存在', 409, 'DUPLICATE');

  const hash = await hashPassword(password);
  const count = await d.scalar<number>(`SELECT COUNT(*) FROM users`);
  // 第一个注册的用户自动成为管理员
  const isAdmin = (count ?? 0) === 0 ? 1 : 0;
  const apiKey = await sha256Hex(`${username}:${Date.now()}:${Math.random()}`);

  const { lastRowId } = await d.execute(
    `INSERT INTO users (username, email, password_hash, api_key, is_admin, status)
     VALUES (?, ?, ?, ?, ?, 1)`,
    [username, email || null, hash, apiKey, isAdmin],
  );

  return ok({ id: lastRowId, username, is_admin: !!isAdmin }, '注册成功', 201);
}

async function login(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const b = body(ctx);
  const username = str(b.username);
  const password = str(b.password);

  if (!username || !password) return fail('用户名和密码不能为空', 400, 'VALIDATION');

  const user = await d.queryOne<{
    id: number;
    username: string;
    password_hash: string;
    is_admin: number;
    status: number;
    must_change_password: number;
  }>(
    `SELECT id, username, password_hash, is_admin, status, must_change_password
       FROM users WHERE username = ?`,
    [username],
  );

  if (!user) return fail('用户名或密码错误', 401, 'INVALID_CREDENTIALS');
  if (user.status !== 1) return fail('账号已被禁用', 403, 'ACCOUNT_DISABLED');

  const valid = await verifyPassword(password, user.password_hash);
  if (!valid) return fail('用户名或密码错误', 401, 'INVALID_CREDENTIALS');

  await d.execute(`UPDATE users SET last_login = datetime('now') WHERE id = ?`, [user.id]);

  const token = await signJwt(
    {
      sub: user.id,
      username: user.username,
      is_admin: !!user.is_admin,
      pv: (await sha256Hex(user.password_hash)).slice(0, 16),
    },
    ctx.env.JWT_SECRET,
  );

  return ok({
    token,
    user: {
      id: user.id,
      username: user.username,
      is_admin: !!user.is_admin,
      must_change_password: !!user.must_change_password,
    },
  }, '登录成功');
}

async function createFirstAdmin(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  const count = await d.scalar<number>(`SELECT COUNT(*) FROM users`);
  if ((count ?? 0) > 0) return fail('管理员已存在', 409, 'ALREADY_INITIALIZED');

  const b = body(ctx);
  const username = str(b.username) || 'admin';
  const password = str(b.password);
  if (!password) return fail('密码不能为空', 400, 'VALIDATION');
  const pwdErr = validatePassword(password);
  if (pwdErr) return fail(pwdErr, 400, 'VALIDATION');

  const hash = await hashPassword(password);
  const apiKey = await sha256Hex(`admin:${Date.now()}`);
  const { lastRowId } = await d.execute(
    `INSERT INTO users (username, password_hash, api_key, is_admin, status)
     VALUES (?, ?, ?, 1, 1)`,
    [username, hash, apiKey],
  );
  return ok({ id: lastRowId, username }, '管理员创建成功', 201);
}

async function checkUsers(ctx: RequestContext): Promise<Response> {
  const d = db(ctx);
  // 只返回是否存在/数量，不下发用户名明细（避免给撞库与定向攻击提供名单）
  const count = (await d.scalar<number>(`SELECT COUNT(*) FROM users`)) ?? 0;
  if (count === 0) return ok({ exist: false, count: 0 });
  return ok({ exist: true, count });
}

// ---------------------------------------------------------------------------
// 用户信息
// ---------------------------------------------------------------------------

function needUser(ctx: RequestContext): AuthUser | Response {
  if (!ctx.user) return fail('需要登录', 401, 'UNAUTHORIZED');
  return ctx.user;
}

async function getInfo(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;

  const d = db(ctx);
  const row = await d.queryOne<Record<string, unknown>>(
    `SELECT id, username, email, is_admin, status, last_login, created_at
       FROM users WHERE id = ?`,
    [u.id],
  );
  if (!row) return fail('用户不存在', 404, 'NOT_FOUND');
  return ok(row);
}

async function getProfile(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const d = db(ctx);
  const row = await d.queryOne(
    `SELECT id, username, email, is_admin, last_login, created_at FROM users WHERE id = ?`,
    [u.id],
  );
  return ok(row);
}

async function updateProfile(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const b = body(ctx);
  const d = db(ctx);

  const email = str(b.email);
  if (email && !/^[^@\s]+@[^@\s]+\.[^@\s]+$/.test(email)) {
    return fail('邮箱格式不正确', 400, 'VALIDATION');
  }
  await d.execute(`UPDATE users SET email = ?, updated_at = datetime('now') WHERE id = ?`, [
    email || null,
    u.id,
  ]);
  return ok(null, '资料已更新');
}

// ---------------------------------------------------------------------------
// 设备绑定
// ---------------------------------------------------------------------------

async function getDevices(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const d = db(ctx);

  const rows = await d.query(
    `SELECT d.*, ud.nickname, ud.bound_at
       FROM user_devices ud
       JOIN devices d ON d.device_id = ud.device_id
      WHERE ud.user_id = ?
      ORDER BY ud.bound_at DESC`,
    [u.id],
  );
  return ok(rows);
}

async function bindDevice(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const b = body(ctx);
  const deviceId = str(b.device_id);
  const nickname = str(b.nickname);
  if (!deviceId) return fail('缺少 device_id', 400, 'VALIDATION');

  const d = db(ctx);
  const dev = await d.queryOne<{ device_id: string; user_id: number | null }>(
    `SELECT device_id, user_id FROM devices WHERE device_id = ?`,
    [deviceId],
  );
  if (!dev) return fail('设备不存在', 404, 'NOT_FOUND');

  // 已被其他用户绑定的设备不能被抢占（管理员除外）
  if (dev.user_id && dev.user_id !== u.id && !u.is_admin) {
    return fail('该设备已被其他用户绑定', 403, 'FORBIDDEN');
  }
  const boundByOther = await d.queryOne(
    `SELECT id FROM user_devices WHERE device_id = ? AND user_id != ?`,
    [deviceId, u.id],
  );
  if (boundByOther) return fail('该设备已被其他用户绑定', 403, 'FORBIDDEN');

  const existing = await d.queryOne(
    `SELECT id FROM user_devices WHERE user_id = ? AND device_id = ?`,
    [u.id, deviceId],
  );
  if (existing) return fail('该设备已绑定', 409, 'DUPLICATE');

  await d.execute(`INSERT INTO user_devices (user_id, device_id, nickname) VALUES (?, ?, ?)`, [
    u.id,
    deviceId,
    nickname || null,
  ]);
  await d.execute(`UPDATE devices SET user_id = ? WHERE device_id = ?`, [u.id, deviceId]);
  return ok(null, '绑定成功', 201);
}

async function unbindDevice(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const deviceId = str(body(ctx).device_id);
  if (!deviceId) return fail('缺少 device_id', 400, 'VALIDATION');

  const d = db(ctx);
  const { changes } = await d.execute(
    `DELETE FROM user_devices WHERE user_id = ? AND device_id = ?`,
    [u.id, deviceId],
  );
  if (changes === 0) return fail('未找到绑定关系', 404, 'NOT_FOUND');
  return ok(null, '解绑成功');
}

async function updateDeviceNickname(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const b = body(ctx);
  const deviceId = str(b.device_id);
  const nickname = str(b.nickname);
  if (!deviceId) return fail('缺少 device_id', 400, 'VALIDATION');

  const d = db(ctx);
  const { changes } = await d.execute(
    `UPDATE user_devices SET nickname = ? WHERE user_id = ? AND device_id = ?`,
    [nickname || null, u.id, deviceId],
  );
  if (changes === 0) return fail('未找到绑定关系', 404, 'NOT_FOUND');
  return ok(null, '昵称已更新');
}

// ---------------------------------------------------------------------------
// 密码管理
// ---------------------------------------------------------------------------

async function checkPasswordChange(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const d = db(ctx);
  const row = await d.queryOne<{ must_change_password: number }>(
    `SELECT must_change_password FROM users WHERE id = ?`,
    [u.id],
  );
  return ok({ must_change_password: !!row?.must_change_password });
}

async function changePassword(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const b = body(ctx);
  const oldPwd = str(b.old_password);
  const newPwd = str(b.new_password);
  if (!oldPwd || !newPwd) return fail('原密码和新密码不能为空', 400, 'VALIDATION');
  const pwdErr = validatePassword(newPwd);
  if (pwdErr) return fail(pwdErr, 400, 'VALIDATION');

  const d = db(ctx);
  const row = await d.queryOne<{ password_hash: string }>(
    `SELECT password_hash FROM users WHERE id = ?`,
    [u.id],
  );
  if (!row) return fail('用户不存在', 404, 'NOT_FOUND');

  const valid = await verifyPassword(oldPwd, row.password_hash);
  if (!valid) return fail('原密码错误', 401, 'INVALID_CREDENTIALS');

  await d.execute(
    `UPDATE users SET password_hash = ?, must_change_password = 0, updated_at = datetime('now')
      WHERE id = ?`,
    [await hashPassword(newPwd), u.id],
  );
  return ok(null, '密码已修改');
}

async function forceResetPassword(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  if (!u.is_admin) return fail('需要管理员权限', 403, 'FORBIDDEN');

  const b = body(ctx);
  const userId = Number(b.user_id);
  const newPwd = str(b.new_password);
  if (!userId || !newPwd) return fail('缺少 user_id 或 new_password', 400, 'VALIDATION');
  const pwdErr = validatePassword(newPwd);
  if (pwdErr) return fail(pwdErr, 400, 'VALIDATION');

  const d = db(ctx);
  await d.execute(
    `UPDATE users SET password_hash = ?, must_change_password = 1, updated_at = datetime('now')
      WHERE id = ?`,
    [await hashPassword(newPwd), userId],
  );
  return ok(null, '密码已重置，用户下次登录需修改');
}

async function forgotPassword(ctx: RequestContext): Promise<Response> {
  const email = str(body(ctx).email);
  if (!email) return fail('缺少邮箱', 400, 'VALIDATION');

  const d = db(ctx);
  const user = await d.queryOne<{ id: number }>(`SELECT id FROM users WHERE email = ?`, [email]);

  // 无论用户是否存在都返回相同响应，避免账号枚举
  if (user) {
    // 签发一次性重置令牌：32 字节随机数，库里只存 SHA-256 哈希，
    // 有效期 30 分钟，用过即废。明文令牌只在此刻返回一次。
    const raw = newToken();
    const hash = await sha256Hex(raw);
    const expires = new Date(Date.now() + 30 * 60 * 1000).toISOString();

    // 同一用户旧的未使用令牌全部作废，避免堆积
    await d.execute(
      `UPDATE password_reset_tokens SET used_at = datetime('now')
        WHERE user_id = ? AND used_at IS NULL`,
      [user.id],
    );
    await d.execute(
      `INSERT INTO password_reset_tokens (user_id, token_hash, expires_at)
       VALUES (?, ?, ?)`,
      [user.id, hash, expires],
    );
    await d.log('info', `密码重置令牌已签发`, { user_id: user.id });

    // 安全要求：明文令牌绝不能在 auth:'none' 的响应里返回
    // （知道邮箱就能拿 token → 改任意账号密码，含 admin）。
    // Worker 尚未接入邮件通道，默认不下发；仅当部署方显式配置
    // ALLOW_RESET_TOKEN_RESPONSE=true（本地调试用）时才回显。
    if (str(ctx.env.ALLOW_RESET_TOKEN_RESPONSE) === 'true') {
      return ok(
        { reset_token: raw, expires_at: expires },
        '重置令牌已签发，30 分钟内有效',
      );
    }
    console.log('[auth] 密码重置令牌已签发，但当前未配置邮件下发通道', { user_id: user.id });
  }
  return ok(null, '如果该邮箱存在，重置链接已发送');
}

async function resetPassword(ctx: RequestContext): Promise<Response> {
  const b = body(ctx);
  const token = str(b.token);
  const newPwd = str(b.new_password);
  if (!token || !newPwd) return fail('缺少 token 或新密码', 400, 'VALIDATION');
  const pwdErr = validatePassword(newPwd);
  if (pwdErr) return fail(pwdErr, 400, 'VALIDATION');

  const d = db(ctx);

  // 令牌必须来自 forgotPassword 签发的那一次，且未使用、未过期。
  //
  // 这里刻意不再接受"用户 ID 当令牌"：此前 Number(token) 把 "1" 直接
  // 当作 admin 的 ID，配合 auth:'none' 任何人一条请求就能接管管理员账号。
  const hash = await sha256Hex(token);
  const row = await d.queryOne<{ id: number; user_id: number; expires_at: string }>(
    `SELECT id, user_id, expires_at FROM password_reset_tokens
      WHERE token_hash = ? AND used_at IS NULL`,
    [hash],
  );

  if (!row) return fail('无效或已使用的重置令牌', 400, 'INVALID_TOKEN');
  if (new Date(row.expires_at).getTime() < Date.now()) {
    return fail('重置令牌已过期', 400, 'TOKEN_EXPIRED');
  }

  await d.execute(
    `UPDATE users SET password_hash = ?, must_change_password = 0, updated_at = datetime('now')
      WHERE id = ?`,
    [await hashPassword(newPwd), row.user_id],
  );

  // 立即消费：同一令牌不能用第二次
  await d.execute(
    `UPDATE password_reset_tokens SET used_at = datetime('now') WHERE id = ?`,
    [row.id],
  );

  return ok(null, '密码已重置');
}

// ---------------------------------------------------------------------------
// 用户设置
// ---------------------------------------------------------------------------

async function getSettings(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const d = db(ctx);
  const rows = await d.query<{ key_name: string; value: string }>(
    `SELECT key_name, value FROM user_settings WHERE user_id = ?`,
    [u.id],
  );
  const settings: Record<string, string> = {};
  for (const r of rows) settings[r.key_name] = r.value;
  return ok(settings);
}

async function updateSettings(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const b = body(ctx);
  const d = db(ctx);
  const entries = Object.entries(b).filter(([k]) => k !== 'id' && k !== 'user_id');
  if (entries.length === 0) return fail('没有要更新的设置项', 400, 'VALIDATION');

  for (const [k, v] of entries) {
    await d.execute(
      `INSERT INTO user_settings (user_id, key_name, value)
       VALUES (?, ?, ?)
       ON CONFLICT(user_id, key_name) DO UPDATE SET value = excluded.value, updated_at = datetime('now')`,
      [u.id, k, String(v ?? '')],
    );
  }
  return ok(null, '设置已保存');
}

async function resetSettings(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  const d = db(ctx);
  await d.execute(`DELETE FROM user_settings WHERE user_id = ?`, [u.id]);
  return ok(null, '设置已重置');
}

// ---------------------------------------------------------------------------
// 用户 CRUD（管理员）
// ---------------------------------------------------------------------------

async function getUsers(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  if (!u.is_admin) return fail('需要管理员权限', 403, 'FORBIDDEN');

  const d = db(ctx);
  const { page, pageSize } = parsePagination(ctx.query);
  const keyword = str(ctx.query.get('keyword'));

  const where = keyword ? `WHERE username LIKE ? OR email LIKE ?` : '';
  const params = keyword ? [`%${keyword}%`, `%${keyword}%`] : [];

  const { items, total } = await d.paginate(
    `SELECT id, username, email, is_admin, status, last_login, created_at
       FROM users ${where} ORDER BY id DESC`,
    params,
    page,
    pageSize,
  );
  return paginated(items, total, page, pageSize);
}

async function getUser(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;

  const id = Number(ctx.params.id);
  if (u.id !== id && !u.is_admin) return fail('无权访问', 403, 'FORBIDDEN');

  const d = db(ctx);
  const row = await d.queryOne(
    `SELECT id, username, email, is_admin, status, last_login, created_at FROM users WHERE id = ?`,
    [id],
  );
  if (!row) return fail('用户不存在', 404, 'NOT_FOUND');
  return ok(row);
}

async function addUser(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  if (!u.is_admin) return fail('需要管理员权限', 403, 'FORBIDDEN');

  const b = body(ctx);
  const username = str(b.username);
  const password = str(b.password);
  const email = str(b.email);
  const isAdmin = b.is_admin ? 1 : 0;

  if (!username || username.length < 3) return fail('用户名至少 3 个字符', 400, 'VALIDATION');
  const pwdErr = validatePassword(password);
  if (pwdErr) return fail(pwdErr, 400, 'VALIDATION');

  const d = db(ctx);
  const exists = await d.queryOne(`SELECT id FROM users WHERE username = ?`, [username]);
  if (exists) return fail('用户名已存在', 409, 'DUPLICATE');

  const apiKey = await sha256Hex(`${username}:${Date.now()}`);
  const { lastRowId } = await d.execute(
    `INSERT INTO users (username, email, password_hash, api_key, is_admin, status)
     VALUES (?, ?, ?, ?, ?, 1)`,
    [username, email || null, await hashPassword(password), apiKey, isAdmin],
  );
  return ok({ id: lastRowId }, '用户创建成功', 201);
}

async function updateUser(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;

  const id = Number(ctx.params.id);
  if (u.id !== id && !u.is_admin) return fail('无权修改', 403, 'FORBIDDEN');

  const b = body(ctx);
  const d = db(ctx);
  const fields: string[] = [];
  const params: unknown[] = [];

  if (b.email !== undefined) {
    fields.push('email = ?');
    params.push(str(b.email) || null);
  }
  // 仅管理员可改权限与状态
  if (u.is_admin) {
    if (b.is_admin !== undefined) {
      fields.push('is_admin = ?');
      params.push(b.is_admin ? 1 : 0);
    }
    if (b.status !== undefined) {
      fields.push('status = ?');
      params.push(Number(b.status));
    }
  }
  if (b.password !== undefined) {
    const pwdErr = validatePassword(str(b.password));
    if (pwdErr) return fail(pwdErr, 400, 'VALIDATION');
    fields.push('password_hash = ?');
    params.push(await hashPassword(str(b.password)));
  }

  if (fields.length === 0) return fail('没有要更新的字段', 400, 'VALIDATION');

  params.push(id);
  await d.execute(`UPDATE users SET ${fields.join(', ')}, updated_at = datetime('now') WHERE id = ?`, params);
  return ok(null, '用户已更新');
}

async function deleteUser(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  if (!u.is_admin) return fail('需要管理员权限', 403, 'FORBIDDEN');

  const id = Number(ctx.params.id);
  if (id === u.id) return fail('不能删除自己', 400, 'VALIDATION');

  const d = db(ctx);
  const { changes } = await d.execute(`DELETE FROM users WHERE id = ?`, [id]);
  if (changes === 0) return fail('用户不存在', 404, 'NOT_FOUND');
  return ok(null, '用户已删除');
}

async function getUserStats(ctx: RequestContext): Promise<Response> {
  const u = needUser(ctx);
  if (u instanceof Response) return u;
  if (!u.is_admin) return fail('需要管理员权限', 403, 'FORBIDDEN');

  const d = db(ctx);
  const total = (await d.scalar<number>(`SELECT COUNT(*) FROM users`)) ?? 0;
  const active = (await d.scalar<number>(`SELECT COUNT(*) FROM users WHERE status = 1`)) ?? 0;
  const admins = (await d.scalar<number>(`SELECT COUNT(*) FROM users WHERE is_admin = 1`)) ?? 0;
  const today = (await d.scalar<number>(
    `SELECT COUNT(*) FROM users WHERE date(created_at) = date('now')`,
  )) ?? 0;

  return ok({ total, active, admins, today });
}

// ---------------------------------------------------------------------------
// 路由表
// ---------------------------------------------------------------------------

export const userRoutes: Route[] = [
  { method: 'POST', pattern: '/api/user/register', handler: register, auth: 'none' },
  { method: 'POST', pattern: '/api/user/login', handler: login, auth: 'none' },
  { method: 'POST', pattern: '/api/user/first-admin', handler: createFirstAdmin, auth: 'none' },
  { method: 'GET', pattern: '/api/user/exist', handler: checkUsers, auth: 'none' },
  { method: 'POST', pattern: '/api/user/forgot-password', handler: forgotPassword, auth: 'none' },
  { method: 'POST', pattern: '/api/user/reset-password', handler: resetPassword, auth: 'none' },

  { method: 'GET', pattern: '/api/user/info', handler: getInfo, auth: 'user' },
  { method: 'GET', pattern: '/api/user/profile', handler: getProfile, auth: 'user' },
  { method: 'PUT', pattern: '/api/user/profile', handler: updateProfile, auth: 'user' },
  { method: 'GET', pattern: '/api/user/devices', handler: getDevices, auth: 'user' },
  { method: 'POST', pattern: '/api/user/bind', handler: bindDevice, auth: 'user' },
  { method: 'POST', pattern: '/api/user/unbind', handler: unbindDevice, auth: 'user' },
  { method: 'PUT', pattern: '/api/user/device', handler: updateDeviceNickname, auth: 'user' },
  { method: 'GET', pattern: '/api/user/password-status', handler: checkPasswordChange, auth: 'user' },
  { method: 'POST', pattern: '/api/user/change-password', handler: changePassword, auth: 'user' },
  { method: 'POST', pattern: '/api/user/force-reset-password', handler: forceResetPassword, auth: 'user' },
  { method: 'GET', pattern: '/api/user/settings', handler: getSettings, auth: 'user' },
  { method: 'PUT', pattern: '/api/user/settings', handler: updateSettings, auth: 'user' },
  { method: 'POST', pattern: '/api/user/settings/reset', handler: resetSettings, auth: 'user' },

  { method: 'GET', pattern: '/api/user/stats', handler: getUserStats, auth: 'admin' },
  { method: 'GET', pattern: '/api/user', handler: getUsers, auth: 'admin' },
  { method: 'POST', pattern: '/api/user', handler: addUser, auth: 'admin' },
  { method: 'GET', pattern: '/api/user/:id', handler: getUser, auth: 'user' },
  { method: 'PUT', pattern: '/api/user/:id', handler: updateUser, auth: 'user' },
  { method: 'DELETE', pattern: '/api/user/:id', handler: deleteUser, auth: 'admin' },
];
