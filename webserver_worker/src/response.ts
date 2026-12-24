import type { ApiResponse, Paginated } from './types';

/** 全局 CORS 允许来源；由 index.ts 在每次请求入口按 env.CORS_ORIGIN 配置 */
let defaultOrigin = '*';

export function configureCors(origin: string | undefined): void {
  const o = (origin ?? '').trim();
  defaultOrigin = o || '*';
}

const BASE_HEADERS: Record<string, string> = {
  'Content-Type': 'application/json; charset=utf-8',
  'Cache-Control': 'no-store',
  'X-Content-Type-Options': 'nosniff',
};

function withCors(headers: Record<string, string>, origin: string = defaultOrigin): Record<string, string> {
  return {
    ...headers,
    'Access-Control-Allow-Origin': origin,
    'Access-Control-Allow-Headers': 'Content-Type, X-API-Key, Authorization',
    'Access-Control-Allow-Methods': 'GET, POST, PUT, DELETE, OPTIONS',
    'Access-Control-Max-Age': '86400',
  };
}

/** 成功响应 */
export function ok<T>(data: T, message = 'success', status = 200, origin: string = defaultOrigin): Response {
  const body: ApiResponse<T> = {
    success: true,
    message,
    data,
    timestamp: Math.floor(Date.now() / 1000),
  };
  return new Response(JSON.stringify(body), {
    status,
    headers: withCors(BASE_HEADERS, origin),
  });
}

/** 失败响应 */
export function fail(
  message: string,
  status = 400,
  errorCode = 'ERROR',
  origin: string = defaultOrigin,
): Response {
  const body: ApiResponse = {
    success: false,
    message,
    error_code: errorCode,
    timestamp: Math.floor(Date.now() / 1000),
  };
  return new Response(JSON.stringify(body), {
    status,
    headers: withCors(BASE_HEADERS, origin),
  });
}

/** 分页响应 */
export function paginated<T>(
  items: T[],
  total: number,
  page: number,
  pageSize: number,
  origin: string = defaultOrigin,
): Response {
  const data: Paginated<T> = {
    items,
    total,
    page,
    page_size: pageSize,
    total_pages: Math.max(1, Math.ceil(total / pageSize)),
  };
  return ok(data, 'success', 200, origin);
}

/** CORS 预检响应 */
export function preflight(origin: string = defaultOrigin): Response {
  return new Response(null, { status: 204, headers: withCors({}, origin) });
}

/** 解析路径/查询中的整数参数；非法返回 null */
export function intParam(v: string | null | undefined): number | null {
  if (v === null || v === undefined) return null;
  const s = String(v).trim();
  if (!/^-?\d+$/.test(s)) return null;
  const n = Number(s);
  return Number.isSafeInteger(n) ? n : null;
}

/** 解析分页参数，带边界保护 */
export function parsePagination(query: URLSearchParams): { page: number; pageSize: number; offset: number } {
  const rawPage = parseInt(query.get('page') ?? '1', 10);
  const rawSize = parseInt(query.get('page_size') ?? query.get('limit') ?? '20', 10);
  const page = Number.isFinite(rawPage) && rawPage > 0 ? rawPage : 1;
  const pageSize = Number.isFinite(rawSize) && rawSize > 0 ? Math.min(rawSize, 200) : 20;
  return { page, pageSize, offset: (page - 1) * pageSize };
}
