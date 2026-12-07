/**
 * NotificationController — 11 条路由
 */
import { createDb } from '../db';
import { ok, fail, parsePagination, paginated } from '../response';
function db(ctx) {
    return createDb(ctx.env.DB);
}
function str(v, fallback = '') {
    return v === undefined || v === null ? fallback : String(v).trim();
}
function userId(ctx) {
    return ctx.user?.id ?? 0;
}
async function getNotifications(ctx) {
    const d = db(ctx);
    const { page, pageSize } = parsePagination(ctx.query);
    const onlyUnread = ctx.query.get('unread') === '1';
    const uid = userId(ctx);
    const conds = ['(user_id IS NULL OR user_id = ?)'];
    const params = [uid];
    if (onlyUnread)
        conds.push('is_read = 0');
    const { items, total } = await d.paginate(`SELECT * FROM notifications WHERE ${conds.join(' AND ')} ORDER BY id DESC`, params, page, pageSize);
    return paginated(items, total, page, pageSize);
}
async function getUnreadCount(ctx) {
    const d = db(ctx);
    const uid = userId(ctx);
    const n = (await d.scalar(`SELECT COUNT(*) FROM notifications WHERE (user_id IS NULL OR user_id = ?) AND is_read = 0`, [uid])) ?? 0;
    return ok({ unread: n });
}
async function getNotificationStats(ctx) {
    const d = db(ctx);
    const uid = userId(ctx);
    const total = (await d.scalar(`SELECT COUNT(*) FROM notifications WHERE user_id IS NULL OR user_id = ?`, [uid])) ?? 0;
    const unread = (await d.scalar(`SELECT COUNT(*) FROM notifications WHERE (user_id IS NULL OR user_id = ?) AND is_read = 0`, [uid])) ?? 0;
    return ok({ total, unread, read: total - unread });
}
async function markAllAsRead(ctx) {
    const d = db(ctx);
    const uid = userId(ctx);
    const { changes } = await d.execute(`UPDATE notifications SET is_read = 1 WHERE (user_id IS NULL OR user_id = ?) AND is_read = 0`, [uid]);
    return ok({ count: changes }, `已标记 ${changes} 条为已读`);
}
async function getNotification(ctx) {
    const d = db(ctx);
    const row = await d.queryOne(`SELECT * FROM notifications WHERE id = ?`, [Number(ctx.params.id)]);
    if (!row)
        return fail('通知不存在', 404, 'NOT_FOUND');
    return ok(row);
}
async function publishNotification(ctx) {
    const d = db(ctx);
    const b = (ctx.body ?? {});
    const title = str(b.title);
    if (!title)
        return fail('缺少标题', 400, 'VALIDATION');
    const targetUser = b.user_id !== undefined && b.user_id !== null ? Number(b.user_id) : null;
    const { lastRowId } = await d.execute(`INSERT INTO notifications (user_id, title, content, type) VALUES (?, ?, ?, ?)`, [targetUser, title, str(b.content), str(b.type) || 'system']);
    return ok({ id: lastRowId }, '通知已发布', 201);
}
async function markAsRead(ctx) {
    const d = db(ctx);
    const id = Number(ctx.params.id);
    const { changes } = await d.execute(`UPDATE notifications SET is_read = 1 WHERE id = ?`, [id]);
    if (changes === 0)
        return fail('通知不存在', 404, 'NOT_FOUND');
    return ok(null, '已标记为已读');
}
async function deleteNotification(ctx) {
    const d = db(ctx);
    const id = Number(ctx.params.id);
    const { changes } = await d.execute(`DELETE FROM notifications WHERE id = ?`, [id]);
    if (changes === 0)
        return fail('通知不存在', 404, 'NOT_FOUND');
    return ok(null, '通知已删除');
}
export const notificationRoutes = [
    { method: 'GET', pattern: '/api/notification', handler: getNotifications, auth: 'user' },
    { method: 'GET', pattern: '/api/notification/unread-count', handler: getUnreadCount, auth: 'user' },
    { method: 'GET', pattern: '/api/notification/stats', handler: getNotificationStats, auth: 'user' },
    { method: 'PUT', pattern: '/api/notification/read-all', handler: markAllAsRead, auth: 'user' },
    { method: 'POST', pattern: '/api/notification/all-read', handler: markAllAsRead, auth: 'user' },
    { method: 'PUT', pattern: '/api/notification', handler: markAllAsRead, auth: 'user' },
    { method: 'POST', pattern: '/api/notification/publish', handler: publishNotification, auth: 'admin' },
    { method: 'PUT', pattern: '/api/notification/:id/read', handler: markAsRead, auth: 'user' },
    { method: 'GET', pattern: '/api/notification/:id', handler: getNotification, auth: 'user' },
    { method: 'PUT', pattern: '/api/notification/:id', handler: markAsRead, auth: 'user' },
    { method: 'DELETE', pattern: '/api/notification/:id', handler: deleteNotification, auth: 'user' },
];
