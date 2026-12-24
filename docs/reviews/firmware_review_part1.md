# 固件代码审阅报告 · 第 1 部分（coresystem / firmware_manager）

范围：`code/src/coresystem/*`、`code/src/firmware_manager.*`。共 6 条，全部已修复并在三环境编译通过。

| 编号 | 问题 | 处理 |
| --- | --- | --- |
| F1-01 | `config_manager` 用非递归互斥量，持锁期间回调 `registerStorageBackend()` 再次加锁 → ESP32 死锁 | 改为 `xSemaphoreCreateRecursiveMutex` + `xSemaphoreTakeRecursive/GiveRecursive`；ESP8266 空实现同步补齐 |
| F1-02 | `MemoryManager` 三个优化入口互相调用（`optimizeMemoryUsage → defragmentMemory`、`checkMemoryWarning → optimizeMemoryUsage`、`allocateFromPool → optimizeMemoryUsage`）导致无限递归/持锁重入 | 统一为单向：外部 → `optimizeMemoryUsage → defragmentMemory`；`checkMemoryWarning` 只告警；`allocateFromPool` 内不再触发优化（同时避免迭代中改容器） |
| F1-03 | 固件验签公钥取自固件说明 JSON `public_key` 字段（可被篡改，等于没有验签） | 公钥只信任编译期内置 `INKCLOCK_FIRMWARE_PUBLIC_KEY`（`coresystem/config.h`），JSON 仅提供 `signature`；未配置公钥则拒绝更新（fail-closed） |
| F1-04 | `validateTFUpdate` 对 ESP8266 跳过哈希与签名校验（fail-open） | 删除平台分支，全平台统一校验；平台不支持时 `verifyFirmware*` 返回 false，统一拒绝安装 |
| F1-05 | `freeToPool` 缺越界/对齐/重复释放检查，可能越界写 `freeList` | 增加块起始对齐检查、重复释放检查、`freeBlocks >= blockCount` 防御 |
| F1-06 | `allocate/free` 未加锁；`free()` 对池内指针直接 `::free` 造成堆破坏 | `allocate/free` 加锁；`free()` 判断指针是否属于某个池，池内指针只归还空闲表并移除分配记录，不调用 `::free` |

验证：`esp32-wroom-32` / `esp32-virt` / `nodemcuv2` 三环境编译 SUCCESS。
