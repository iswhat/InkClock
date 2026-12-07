const BASE_HEADERS = {
    'Content-Type': 'application/json; charset=utf-8',
    'Cache-Control': 'no-store',
    'X-Content-Type-Options': 'nosniff',
};
function withCors(headers, origin = '*') {
    return {
        ...headers,
        'Access-Control-Allow-Origin': origin,
        'Access-Control-Allow-Headers': 'Content-Type, X-API-Key, Authorization',
        'Access-Control-Allow-Methods': 'GET, POST, PUT, DELETE, OPTIONS',
        'Access-Control-Max-Age': '86400',
    };
}
/** 成功响应 */
export function ok(data, message = 'success', status = 200, origin = '*') {
    const body = {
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
export function fail(message, status = 400, errorCode = 'ERROR', origin = '*') {
    const body = {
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
export function paginated(items, total, page, pageSize, origin = '*') {
    const data = {
        items,
        total,
        page,
        page_size: pageSize,
        total_pages: Math.max(1, Math.ceil(total / pageSize)),
    };
    return ok(data, 'success', 200, origin);
}
/** CORS 预检响应 */
export function preflight(origin = '*') {
    return new Response(null, { status: 204, headers: withCors({}, origin) });
}
/** 解析分页参数，带边界保护 */
export function parsePagination(query) {
    const rawPage = parseInt(query.get('page') ?? '1', 10);
    const rawSize = parseInt(query.get('page_size') ?? query.get('limit') ?? '20', 10);
    const page = Number.isFinite(rawPage) && rawPage > 0 ? rawPage : 1;
    const pageSize = Number.isFinite(rawSize) && rawSize > 0 ? Math.min(rawSize, 200) : 20;
    return { page, pageSize, offset: (page - 1) * pageSize };
}
