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

export type AuthMode = 'none' | 'user' | 'admin' | 'device';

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

  // 1. 尝试 JWT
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
      return { ok: true, user };
    }
  }

  // 2. 尝试 API Key
  const apiKey = extractApiKey(req, url);
  if (apiKey) {
    const expected = (env.API_KEY ?? '').trim();
    if (expected && constantTimeEqual(apiKey, expected)) {
      // 全局 Key：允许 device 模式；user/admin 模式视为服务账号
      if (mode === 'admin') {
        return { ok: false, error: 'API Key 不具备管理员权限', status: 403 };
      }
      return { ok: true };
    }
  }

  return { ok: false, error: '未授权：缺少有效的登录凭证', status: 401 };
}
