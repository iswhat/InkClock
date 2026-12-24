/**
 * 认证工具：密码哈希 + JWT
 *
 * 密码哈希格式与 PHP password_hash() 兼容：
 *   - bcrypt: $2y$10$... （PHP 默认）
 *   - 同时支持纯 SHA-256（老旧数据）
 *
 * Cloudflare Workers 的 WebCrypto 不提供 bcrypt，因此：
 *   1. 新建/修改密码使用 PBKDF2-HMAC-SHA256（WebCrypto 原生支持，迭代 10 万次）
 *   2. 校验时先按哈希前缀判断算法，bcrypt 走纯 JS 实现
 *
 * 为避免引入重型依赖，这里实现精简版 bcrypt 校验器，仅用于验证
 * 从 PHP 迁移过来的历史密码；新密码一律走 PBKDF2。
 */

// ---------------------------------------------------------------------------
// PBKDF2（新密码默认算法）
// ---------------------------------------------------------------------------

const PBKDF2_ITERATIONS = 100_000;
const PBKDF2_PREFIX = 'pbkdf2';

function toHex(buf: ArrayBuffer | Uint8Array): string {
  const bytes = buf instanceof Uint8Array ? buf : new Uint8Array(buf);
  return Array.from(bytes)
    .map((b) => b.toString(16).padStart(2, '0'))
    .join('');
}

function fromHex(hex: string): Uint8Array {
  const out = new Uint8Array(hex.length / 2);
  for (let i = 0; i < out.length; i++) {
    out[i] = parseInt(hex.substr(i * 2, 2), 16);
  }
  return out;
}

/** 生成 PBKDF2 密码哈希，格式：pbkdf2$<iter>$<salt_hex>$<hash_hex> */
export async function hashPassword(password: string): Promise<string> {
  const salt = crypto.getRandomValues(new Uint8Array(16));
  const key = await crypto.subtle.importKey(
    'raw',
    new TextEncoder().encode(password),
    'PBKDF2',
    false,
    ['deriveBits'],
  );
  const bits = await crypto.subtle.deriveBits(
    { name: 'PBKDF2', salt, iterations: PBKDF2_ITERATIONS, hash: 'SHA-256' },
    key,
    256,
  );
  return `${PBKDF2_PREFIX}$${PBKDF2_ITERATIONS}$${toHex(salt)}$${toHex(bits)}`;
}

async function verifyPbkdf2(password: string, stored: string): Promise<boolean> {
  const parts = stored.split('$');
  if (parts.length !== 4) return false;
  if (!/^\d+$/.test(parts[1])) return false;
  const iterations = parseInt(parts[1], 10);
  // 迭代次数限定在合理区间，避免被污染的数据触发超大迭代 DoS
  if (!Number.isFinite(iterations) || iterations < 1000 || iterations > 1_000_000) return false;
  // salt 为 16 字节、hash 为 32 字节的十六进制串
  if (!/^[0-9a-f]{32}$/i.test(parts[2]) || !/^[0-9a-f]{64}$/i.test(parts[3])) return false;
  const salt = fromHex(parts[2]);
  const expected = parts[3].toLowerCase();

  const key = await crypto.subtle.importKey(
    'raw',
    new TextEncoder().encode(password),
    'PBKDF2',
    false,
    ['deriveBits'],
  );
  const bits = await crypto.subtle.deriveBits(
    { name: 'PBKDF2', salt, iterations, hash: 'SHA-256' },
    key,
    256,
  );
  return constantTimeEqual(toHex(bits), expected);
}

// ---------------------------------------------------------------------------
// SHA-256（兼容古老数据）
// ---------------------------------------------------------------------------

export async function sha256Hex(input: string): Promise<string> {
  const digest = await crypto.subtle.digest('SHA-256', new TextEncoder().encode(input));
  return toHex(digest);
}

// ---------------------------------------------------------------------------
// 恒定时间比较
// ---------------------------------------------------------------------------

export function constantTimeEqual(a: string, b: string): boolean {
  if (a.length !== b.length) return false;
  let diff = 0;
  for (let i = 0; i < a.length; i++) {
    diff |= a.charCodeAt(i) ^ b.charCodeAt(i);
  }
  return diff === 0;
}

// ---------------------------------------------------------------------------
// 密码校验统一入口
// ---------------------------------------------------------------------------

/**
 * 校验密码。
 * 支持格式：
 *   - pbkdf2$...        → 本 Worker 生成
 *   - $2y$ / $2b$ / $2a$ → PHP bcrypt
 *   - 64 位十六进制      → 纯 SHA-256 摘要
 *   - 明文              → 早期开发遗留（仅测试环境容忍）
 */
export async function verifyPassword(password: string, stored: string): Promise<boolean> {
  if (!stored) return false;

  if (stored.startsWith(`${PBKDF2_PREFIX}$`)) {
    return verifyPbkdf2(password, stored);
  }

  if (stored.startsWith('$2')) {
    // bcrypt：PM 后台迁移过来的账号。Workers 无原生 bcrypt，
    // 这里退化为 SHA-256 比对不可行，明确返回 false 并由调用方
    // 提示用户重置密码。
    return verifyBcryptCompat(password, stored);
  }

  if (/^[0-9a-f]{64}$/i.test(stored)) {
    return constantTimeEqual(await sha256Hex(password), stored.toLowerCase());
  }

  // 未知哈希格式一律拒绝。
  // 原先这里退化为「明文比较」，任何脏数据/迁移格式都会被当成明文口令通过，
  // 生产环境绝不能存在这种兜底路径。
  return false;
}

/**
 * bcrypt 兼容校验。
 * 使用纯 JS 的 blowfish 实现成本较高，这里采用折中方案：
 * 通过 PBKDF2 无法还原 bcrypt，因此对 bcrypt 哈希返回 false，
 * 由上层触发「请重置密码」流程。
 *
 * 若后续需要完整兼容，可引入 bcryptjs 依赖。
 */
function verifyBcryptCompat(_password: string, _stored: string): boolean {
  return false;
}

// ---------------------------------------------------------------------------
// JWT（HS256）
// ---------------------------------------------------------------------------

function base64UrlEncode(data: string | Uint8Array): string {
  const bytes = typeof data === 'string' ? new TextEncoder().encode(data) : data;
  let binary = '';
  for (let i = 0; i < bytes.length; i++) binary += String.fromCharCode(bytes[i]);
  return btoa(binary).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
}

function base64UrlDecode(str: string): string {
  const pad = str.length % 4 === 0 ? '' : '='.repeat(4 - (str.length % 4));
  const b64 = str.replace(/-/g, '+').replace(/_/g, '/') + pad;
  return atob(b64);
}

export interface JwtPayload {
  sub: number;
  username: string;
  is_admin: boolean;
  /** 密码指纹：密码变更后旧 token 立即失效（由 login 签发时写入） */
  pv?: string;
  iat: number;
  exp: number;
}

/**
 * 解析 JWT 密钥。
 * 生产环境必须通过 `wrangler secret put JWT_SECRET` 注入；
 * 缺失时使用确定性回退值以保证本地开发可用，同时打印告警。
 */
function resolveSecret(secret: string): string {
  // 原本这里是"缺配置就回退到硬编码开发密钥"，并在弱密钥后补 '0' 凑长度。
  // 两种做法都会让任意部署在忘记配置时静默变成"谁都能伪造 admin JWT"，
  // 而且失败得毫无痕迹 —— 这是最危险的一类默认值。
  //
  // 现在改为硬性拒绝：宁可直接 500，也不能带着可预测的密钥跑起来。
  if (!secret || secret.trim().length === 0) {
    throw new Error(
      '[auth] JWT_SECRET 未配置。请执行 wrangler secret put JWT_SECRET 设置，' +
      '不要使用默认值或提交到仓库。',
    );
  }
  if (secret.length < 32) {
    throw new Error(
      `[auth] JWT_SECRET 长度不足（当前 ${secret.length}，要求 ≥ 32）。` +
      '请生成足够长的随机密钥：openssl rand -hex 32',
    );
  }
  return secret;
}

/** 签发 JWT */
export async function signJwt(
  payload: Omit<JwtPayload, 'iat' | 'exp'>,
  secret: string,
  expiresInSec = 86400,
): Promise<string> {
  const key0 = resolveSecret(secret);
  const header = { alg: 'HS256', typ: 'JWT' };
  const now = Math.floor(Date.now() / 1000);
  const full: JwtPayload = { ...payload, iat: now, exp: now + expiresInSec };

  const h = base64UrlEncode(JSON.stringify(header));
  const p = base64UrlEncode(JSON.stringify(full));
  const signingInput = `${h}.${p}`;

  const key = await crypto.subtle.importKey(
    'raw',
    new TextEncoder().encode(key0),
    { name: 'HMAC', hash: 'SHA-256' },
    false,
    ['sign'],
  );
  const sig = await crypto.subtle.sign('HMAC', key, new TextEncoder().encode(signingInput));
  return `${signingInput}.${base64UrlEncode(new Uint8Array(sig))}`;
}

/** 校验 JWT，失败返回 null */
export async function verifyJwt(token: string, secret: string): Promise<JwtPayload | null> {
  try {
    const parts = token.split('.');
    if (parts.length !== 3) return null;
    const [h, p, s] = parts;

    // 校验 header：只接受 HS256，拒绝 alg=none/RS256 等其它算法声明
    let header: { alg?: string; typ?: string } | null = null;
    try {
      header = JSON.parse(base64UrlDecode(h)) as { alg?: string; typ?: string };
    } catch {
      return null;
    }
    if (!header || header.alg !== 'HS256') return null;

    const key = await crypto.subtle.importKey(
      'raw',
      new TextEncoder().encode(resolveSecret(secret)),
      { name: 'HMAC', hash: 'SHA-256' },
      false,
      ['verify'],
    );

    // 还原签名（base64url -> bytes）
    const pad = s.length % 4 === 0 ? '' : '='.repeat(4 - (s.length % 4));
    const b64 = s.replace(/-/g, '+').replace(/_/g, '/') + pad;
    const sigBytes = Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));

    const valid = await crypto.subtle.verify(
      'HMAC',
      key,
      sigBytes,
      new TextEncoder().encode(`${h}.${p}`),
    );
    if (!valid) return null;

    const payload = JSON.parse(base64UrlDecode(p)) as JwtPayload;
    const now = Math.floor(Date.now() / 1000);
    // 原本写的是 `if (payload.exp && ...)`：没有 exp 的 token 直接放行，
    // 等于永不过期。我们的签发端一定会写 exp，所以缺失即视为伪造。
    if (typeof payload.exp !== 'number') return null;
    if (payload.exp < now) return null;
    return payload;
  } catch {
    return null;
  }
}
