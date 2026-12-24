/**
 * 资源归属校验辅助
 *
 * 设备归属模型与 PHP 版一致：
 *   - 管理员（is_admin）可访问全部设备
 *   - 普通用户只能访问 user_devices 中绑定到自己、或 devices.user_id 等于自己的设备
 */

import type { Db } from './db';
import type { AuthUser } from './types';

export async function canAccessDevice(
  d: Db,
  user: AuthUser | undefined,
  deviceId: string,
): Promise<boolean> {
  if (user?.is_admin) return true;
  if (!user) return false;
  const row = await d.queryOne(
    `SELECT 1 AS ok WHERE EXISTS (
        SELECT 1 FROM user_devices WHERE user_id = ? AND device_id = ?
     ) OR EXISTS (
        SELECT 1 FROM devices WHERE device_id = ? AND user_id = ?
     )`,
    [user.id, deviceId, deviceId, user.id],
  );
  return !!row;
}
