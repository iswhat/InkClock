# 固件代码审阅报告 · 第 2 部分（main.cpp / application / drivers / plugins）

范围：入口与启动流程、`application/*`、`drivers/*`、`plugins/*`。静态扫描（危险函数、锁、TLS、事件总线、残留文件）+ 重点文件通读。

## 已修复

| 编号 | 问题 | 处理 |
| --- | --- | --- |
| F2-01 | `plugin_manager.cpp` `reloadAllPlugins()` 持非递归锁调用 `reloadPlugin()`（其内部再加锁）→ 死锁 | 先在锁内拷贝插件名快照，释放锁后逐个 `reloadPlugin()` |
| F2-02 | 插件依赖解析 `enablePluginWithDependencies` / `disablePluginWithDependents` 无环防护，循环依赖时无限递归 | 增加 `thread_local` 递归深度守卫（上限 16） |
| F2-03 | `event_bus.h` `unsubscribeByModule()` 在 range-for 中 `erase` 当前元素（迭代器失效 UB） | 改为迭代器循环，`erase` 后用返回值继续 |
| F2-04 | `event_bus.h` 队列排空为 `while (true)`，若 handler 回调中继续发布同一事件会无限循环 | 单次发布最多排空 32 个事件 |
| F2-05 | `api_manager.cpp` / `web_client.cpp` 无条件 `setInsecure()`，HTTPS 不校验证书（设备令牌可被 MITM） | ESP32：配置 `api.tls_ca_cert`（PEM 根证书）时 `setCACert` 并启用校验，否则保留旧行为并打印提示；`setCertificateVerify(true)` 无根证书时拒绝伪启用；ESP8266 仅支持指纹固定，保持 `setInsecure` 并日志明示 |
| F2-06 | 工作区残留 `driver_registry.h.bak`、`display_manager_image_patch.cpp.disabled` | 移出 `code/` 到 `temp/_trash/`（未入库文件） |
| F2-07 | 入口问题：此前怀疑 `main.cpp` 缺 `setup()/loop()` | 已确认两函数位于 `main.cpp`（`setup()` 内为分阶段初始化 + 看门狗），此项关闭 |

## 复核未见问题的点

- `main.cpp` 启动顺序：看门狗/配置/存储/网络/显示/插件依次初始化，失败路径有 `initSystem()` 兜底；无阻塞式长循环；
- `drivers/` 中 `display_manager` 已拆分为 4 个文件（主文件/widgets/layout/alarm），未发现新增缓冲区越界；
- 未再发现 `strcpy/strcat/sprintf` 危险用法、`TODO/FIXME` 遗留标记；
- `storage_manager`、`error_handling` 的互斥量未见嵌套加锁。

## 验证

- `esp32-wroom-32`、`esp32-virt` 编译 SUCCESS；
- `nodemcuv2` 首次失败（BearSSL 无 `setCACert`），按平台守卫修正后编译 SUCCESS。
