/**
 * 鉴权中间件
 *
 * 四种模式：
 *   none   — 公开接口（登录、注册、健康检查）
 *   device — 设备接口，校验 X-API-Key（固件使用）
 *   user   — 需要登录态（JWT）
 *   admin  — 需要管理员权限
 *
 * 兼容策略：
 *   - 携带合法 JWT → 识别为登录用户
 *   - 携带合法 API Key → 识别为设备或用户 API Key
 *   - 两者都无 → 401
 */

import { verifyJwt, constantTimeEqual } from './auth';
import type { AuthUser, Env, RequestContext } from './types';

export type AuthMode = 'none' | 'user' | 'admin' | 'device' | 'user_or_device';

/**
 * 凭证接受规则。
 *
 * 为什么需要 'user_or_device'：网页后台和硬件设备会调同一批接口。
 * 例如 POST /api/message —— 既可能是管理页下发消息（JWT 用户），
 * 也可能是设备回执（全局 Key）。原先只写 'device' 语义含糊，
 * 只写 'user' 又会挡掉设备。复合模式把"两者都行"显式表达出来。
 *
 * 另外两条既有约定保留：
 * - 'device' 也接受 JWT：设备端调试时用浏览器直接调接口是常态。
 * - admin 是 user 的子集关系，所以 acceptsUser 里包含 admin。
 */
function acceptsUser(mode: AuthMode): boolean {
  return mode === 'user' || mode === 'admin' ||
         mode === 'device' || mode === 'user_or_device';
}
function acceptsDevice(mode: AuthMode): boolean {
  return mode === 'device' || mode === 'user_or_device';
}

export interface AuthResult {
  ok: boolean;
  user?: AuthUser;
  error?: string;
  status?: number;
}

/** 从请求提取 Bearer Token */
function extractBearer(req: Request): string {
  const h = req.headers.get('Authorization') ?? '';
  const m = h.match(/^Bearer\s+(.+)$/i);
  return m ? m[1].trim() : '';
}

/** 从请求提取 API Key（头部优先，其次查询参数） */
function extractApiKey(req: Request, url: URL): string {
  const h = req.headers.get('X-API-Key');
  if (h) return h.trim();
  return (url.searchParams.get('api_key') || '').trim();
}

/**
 * 执行鉴权。
 * 注意：这里不直接查库校验用户 API Key 的有效性（性能考虑），
 * 仅在 admin/user 需要时由调用方补查。设备模式使用全局 API_KEY。
 */
export async function authenticate(
  ctx: RequestContext,
  mode: AuthMode,
): Promise<AuthResult> {
  if (mode === 'none') return { ok: true };

  const { req, env, url } = ctx;

  // 1. 尝试 JWT（网页登录用户）
  const bearer = extractBearer(req);
  if (bearer) {
    const payload = await verifyJwt(bearer, env.JWT_SECRET);
    if (payload) {
      const user: AuthUser = {
        id: payload.sub,
        username: payload.username,
        is_admin: !!payload.is_admin,
      };
      if (mode === 'admin' && !user.is_admin) {
        return { ok: false, error: '需要管理员权限', status: 403 };
      }
      // acceptsUser 是全量判定（含 admin / device），这里不需要再特判。
      if (!acceptsUser(mode)) {
        return { ok: false, error: '当前接口不接受用户凭证', status: 403 };
      }
      return { ok: true, user };
    }
  }

  // 2. 尝试全局 API Key（设备凭证）
  const apiKey = extractApiKey(req, url);
  if (apiKey) {
    const expected = (env.API_KEY ?? '').trim();
    if (expected && constantTimeEqual(apiKey, expected)) {
      if (!acceptsDevice(mode)) {
        // 原实现：admin 拒绝，其余一律放行。
        // 问题是 'user' 模式也被放行了 —— 全局 Key 于是成了万能钥匙，
        // 拿着它能调所有非 admin 接口。这里收紧：只有显式声明接受设备凭证的
        // 路由（device / user_or_device）才认这把 Key。
        return {
          ok: false,
          error: '该接口需要用户登录凭证，不接受设备 API Key',
          status: 403,
        };
      }
      return { ok: true };
    }
  }

  return { ok: false, error: '未授权：缺少有效的登录凭证', status: 401 };
}
