# InkClock 后端路由契约

本文件由 `temp/php_contract.json` 自动生成，是 PHP 版（`webserver_php/`）与
Worker 版（`webserver_worker/`）**共同遵循**的接口契约。

- 路由总数：**118**
- 控制器数：**15**
- 响应信封：`{ success, message, data?, error_code?, timestamp }`

> 修改任何一条路由，必须同时更新两套实现，并运行
> `webserver_worker/scripts/diff-routes.mjs` 校验一致性。

---

## UserController（25 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `POST` | `/api/user/register` | `register` | none |
| `POST` | `/api/user/login` | `login` | none |
| `GET` | `/api/user/info` | `getInfo` | user |
| `GET` | `/api/user/devices` | `getDevices` | user |
| `POST` | `/api/user/bind` | `bindDevice` | user |
| `POST` | `/api/user/unbind` | `unbindDevice` | user |
| `PUT` | `/api/user/device` | `updateDeviceNickname` | user |
| `GET` | `/api/user/exist` | `checkUsers` | none |
| `POST` | `/api/user/first-admin` | `createFirstAdmin` | none |
| `POST` | `/api/user/forgot-password` | `forgotPassword` | none |
| `POST` | `/api/user/reset-password` | `resetPassword` | none |
| `GET` | `/api/user/password-status` | `checkPasswordChange` | user |
| `POST` | `/api/user/change-password` | `changePassword` | user |
| `POST` | `/api/user/force-reset-password` | `forceResetPassword` | user |
| `GET` | `/api/user/settings` | `getSettings` | user |
| `PUT` | `/api/user/settings` | `updateSettings` | user |
| `POST` | `/api/user/settings/reset` | `resetSettings` | user |
| `GET` | `/api/user/profile` | `getProfile` | user |
| `PUT` | `/api/user/profile` | `updateProfile` | user |
| `GET` | `/api/user` | `getUsers` | user |
| `POST` | `/api/user` | `addUser` | user |
| `GET` | `/api/user/stats` | `getUserStats` | user |
| `GET` | `/api/user/{id}` | `getUser` | user |
| `PUT` | `/api/user/{id}` | `updateUser` | user |
| `DELETE` | `/api/user/{id}` | `deleteUser` | user |

## PluginController（14 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `GET` | `/api/plugin` | `getPlugins` | user |
| `GET` | `/api/plugin/stats` | `getPluginStats` | user |
| `GET` | `/api/plugin/device/{deviceId}` | `getDevicePlugins` | user |
| `GET` | `/api/plugin/pending` | `getPendingPlugins` | user |
| `POST` | `/api/plugin/external` | `addExternalPlugin` | user |
| `POST` | `/api/plugin/upload` | `uploadPlugin` | user |
| `POST` | `/api/plugin/initialize` | `initializePlugins` | user |
| `POST` | `/api/plugin/init` | `initPluginsApi` | user |
| `GET` | `/api/plugin/{id}` | `getPlugin` | user |
| `PUT` | `/api/plugin/{id}/toggle` | `togglePlugin` | user |
| `POST` | `/api/plugin/approve/{id}` | `approvePlugin` | user |
| `POST` | `/api/plugin/device/{deviceId}/enable/{pluginId}` | `enablePluginForDevice` | user |
| `POST` | `/api/plugin/device/{deviceId}/disable/{pluginId}` | `disablePluginForDevice` | user |
| `DELETE` | `/api/plugin/{id}` | `deletePlugin` | user |

## DeviceTagController（11 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `POST` | `/api/tag` | `createTag` | user |
| `GET` | `/api/tag` | `getTags` | user |
| `GET` | `/api/tag/{id}` | `getTag` | user |
| `PUT` | `/api/tag/{id}` | `updateTag` | user |
| `DELETE` | `/api/tag/{id}` | `deleteTag` | user |
| `POST` | `/api/tag/add_device` | `addTagToDevice` | user |
| `POST` | `/api/tag/remove_device` | `removeTagFromDevice` | user |
| `POST` | `/api/tag/batch_add` | `batchAddTagsToDevices` | user |
| `POST` | `/api/tag/batch_remove` | `batchRemoveTagsFromDevices` | user |
| `GET` | `/api/tag/devices/{id}` | `getDevicesByTag` | user |
| `GET` | `/api/tag/device_tags/{deviceId}` | `getTagsByDevice` | user |

## NotificationController（11 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `GET` | `/api/notification` | `getNotifications` | user |
| `GET` | `/api/notification/unread-count` | `getUnreadCount` | user |
| `GET` | `/api/notification/stats` | `getNotificationStats` | user |
| `PUT` | `/api/notification/read-all` | `markAllAsRead` | user |
| `POST` | `/api/notification/all-read` | `markAllAsRead` | user |
| `GET` | `/api/notification/{id}` | `getNotification` | user |
| `POST` | `/api/notification/publish` | `publishNotification` | user |
| `PUT` | `/api/notification` | `markAllAsRead` | user |
| `PUT` | `/api/notification/{id}` | `markAsRead` | user |
| `PUT` | `/api/notification/{id}/read` | `markAsRead` | user |
| `DELETE` | `/api/notification/{id}` | `deleteNotification` | user |

## DeviceGroupController（10 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `POST` | `/api/group` | `createGroup` | user |
| `GET` | `/api/group` | `getGroups` | user |
| `GET` | `/api/group/tree` | `getGroupTree` | user |
| `GET` | `/api/group/{id}` | `getGroup` | user |
| `GET` | `/api/group/{id}/children` | `getChildGroups` | user |
| `PUT` | `/api/group/{id}` | `updateGroup` | user |
| `DELETE` | `/api/group/{id}` | `deleteGroup` | user |
| `POST` | `/api/group/add_device` | `addDeviceToGroup` | user |
| `POST` | `/api/group/remove_device` | `removeDeviceFromGroup` | user |
| `GET` | `/api/group/devices/{id}` | `getDevicesByGroup` | user |

## FirmwareController（8 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `POST` | `/api/firmware` | `addVersion` | user |
| `GET` | `/api/firmware` | `getAllVersions` | user |
| `GET` | `/api/firmware/active/{model}` | `getActiveVersion` | user |
| `GET` | `/api/firmware/{id}` | `getVersion` | user |
| `PUT` | `/api/firmware/{id}` | `updateVersion` | user |
| `PUT` | `/api/firmware/publish/{id}` | `publishVersion` | user |
| `POST` | `/api/firmware/{id}/deploy` | `deployVersion` | user |
| `DELETE` | `/api/firmware/{id}` | `deleteVersion` | user |

## MessageController（7 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `POST` | `/api/message` | `sendMessage` | user |
| `GET` | `/api/message/{deviceId}` | `getMessages` | user |
| `GET` | `/api/message/{deviceId}/unread` | `getUnreadMessages` | user |
| `PUT` | `/api/message/{deviceId}/read` | `markAsRead` | user |
| `DELETE` | `/api/message/{deviceId}/{messageId}` | `deleteMessage` | user |
| `POST` | `/api/message/{deviceId}/sync` | `syncMessages` | user |
| `GET` | `/api/message/{deviceId}/pending` | `getPendingMessages` | user |

## FirmwarePushTaskController（7 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `POST` | `/api/push_task` | `createPushTask` | user |
| `GET` | `/api/push_task` | `getPushTasks` | user |
| `GET` | `/api/push_task/{id}` | `getPushTask` | user |
| `PUT` | `/api/push_task/{id}` | `updatePushTaskStatus` | user |
| `DELETE` | `/api/push_task/{id}` | `deletePushTask` | user |
| `POST` | `/api/push_task/add_log` | `addPushLog` | user |
| `POST` | `/api/push_task/batch_log` | `batchAddPushLogs` | user |

## SystemController（7 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `GET` | `/api/system/settings` | `getSettings` | user |
| `PUT` | `/api/system/settings` | `updateSettings` | user |
| `POST` | `/api/system/settings/reset` | `resetSettings` | user |
| `GET` | `/api/system/info` | `getSystemInfo` | user |
| `GET` | `/api/system/database/backup` | `backupDatabase` | user |
| `POST` | `/api/system/restart` | `restartSystem` | user |
| `POST` | `/api/system/cache/clear` | `clearCache` | user |

## DeviceController（5 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `POST` | `/api/device` | `registerDevice` | user |
| `GET` | `/api/device` | `getDevices` | user |
| `GET` | `/api/device/{id}` | `getDevice` | user |
| `DELETE` | `/api/device/{id}` | `deleteDevice` | user |
| `POST` | `/api/device/status` | `updateDeviceStatus` | user |

## ApiGatewayController（4 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `GET` | `/api/gateway/*` | `gateway` | user |
| `POST` | `/api/gateway/*` | `gateway` | user |
| `PUT` | `/api/gateway/*` | `gateway` | user |
| `DELETE` | `/api/gateway/*` | `gateway` | user |

## ConfigController（3 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `GET` | `/api/config` | `getAll` | user |
| `PUT` | `/api/config` | `update` | user |
| `GET` | `/api/config/{key}` | `get` | user |

## MonitoringController（3 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `GET` | `/api/monitoring/status` | `getSystemStatus` | user |
| `GET` | `/api/monitoring/metrics` | `getApiMetrics` | user |
| `GET` | `/api/monitoring/logs` | `getLogAnalysis` | user |

## HealthController（2 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `GET` | `/health` | `check` | none |
| `GET` | `/api/health` | `check` | none |

## StatusController（1 条）

| 方法 | 路径 | 处理器 | 鉴权 |
|------|------|--------|------|
| `GET` | `/api/status` | `getStatus` | none |


---

## 鉴权级别说明

| 级别 | 判定方式 |
|------|----------|
| `none` | 公开接口，无需凭证 |
| `device` | 需 `X-API-Key` 头（固件使用） |
| `user` | 需 `Authorization: Bearer <JWT>` |
| `admin` | 需 JWT 且 `is_admin = true` |

## 分页约定

列表类接口统一接受 `page`（默认 1）与 `page_size`（默认 20，上限 200），
返回：

```json
{
  "success": true,
  "data": {
    "items": [],
    "total": 0,
    "page": 1,
    "page_size": 20,
    "total_pages": 1
  }
}
```

## 错误码

| error_code | HTTP | 含义 |
|------------|------|------|
| `VALIDATION` | 400 | 参数校验失败 |
| `UNAUTHORIZED` | 401 | 缺少或无效凭证 |
| `INVALID_CREDENTIALS` | 401 | 用户名或密码错误 |
| `FORBIDDEN` | 403 | 权限不足 |
| `NOT_FOUND` | 404 | 资源或路由不存在 |
| `DUPLICATE` | 409 | 资源冲突 |
| `NOT_IMPLEMENTED` | 404 | 网关接口未实现 |
| `INTERNAL_ERROR` | 500 | 服务器内部错误 |
