# Wokwi VS Code 插件配置（方案 B）

本文件记录 InkClock 使用 **VS Code + Wokwi 插件**做可视化仿真的完整配置。
CLI 无头仿真的说明见 `SIMULATOR_STRATEGY.md`。

## 已自动完成的部分

| 项目 | 状态 | 位置 |
|---|---|---|
| VS Code | 已安装（非系统盘） | `D:\Apps\VSCode` |
| Wokwi 插件 | v4.1.0 已安装 | `wokwi.wokwi-vscode` |
| PlatformIO 插件 | v3.3.4 已安装 | `platformio.platformio-ide` |
| C/C++ 插件 | v1.35.6 已安装 | `ms-vscode.cpptools` |
| 工作区文件 | 已创建 | `inkclock.code-workspace` |
| 构建/准备任务 | 已创建 | `.vscode/tasks.json` |
| GDB 调试配置 | 已创建 | `.vscode/launch.json` |
| 仿真专用构建环境 | 已创建 | `platformio.ini` → `env:esp32-wokwi` |
| 仿真镜像布局脚本 | 已创建 | `scripts/wokwi_prepare.py` |
| `WOKWI_CLI_TOKEN` | 已写入用户环境变量 | 用户级环境变量 |

## 需要你操作的唯一一步：激活 License

Wokwi 插件要求持有 license 才能运行仿真（`wokwi.toml` 里没有可绕过的开关）。
CLI 的 `WOKWI_CLI_TOKEN` 与插件 license 是两套凭据，不能互相替代。

操作步骤：

1. VS Code 已经打开 `inkclock.code-workspace`
2. 按 `F1`（或 `Ctrl+Shift+P`）
3. 输入并选择 **`Wokwi: Request a new License`**
4. VS Code 会询问是否在浏览器中打开 Wokwi 网站 → 点 **Open**
5. 在网页上点 **GET YOUR LICENSE**
6. 如要求登录，用你的 Wokwi 账号登录（此步只能你本人完成）
7. 浏览器确认把 license 发送给 VS Code（可能要点两次确认）
8. VS Code 左下角出现 `License activated for <你的名字>` 即成功

激活后 license 保存在 `%USERPROFILE%\.wokwi\`，之后无需重复授权。

## 激活后的日常工作流

```
F1 → Tasks: Run Task → "1. Build firmware (esp32-wroom-32)"
F1 → Wokwi: Start Simulator
```

或者直接用 `.vscode/tasks.json` 里的 **`2. Prepare Wokwi flash layout`**
（它会先依赖编译任务）。

需要看墨水屏画面时，在 `diagram.json` 的 `parts` 里加入实际屏幕部件
（如 `wokwi-ili9341` / `wokwi-waveshare-epaper-*`），接线到 ESP32 对应引脚。

## 关键配置说明

### `wokwi.toml`

```toml
[wokwi]
version = 1
firmware = "flasher_args.json"
elf = ".pio/build/esp32-wokwi/firmware.elf"
```

`firmware` 指向 `flasher_args.json` 而非 `.bin`，原因是 ESP32 只有应用镜像时
Wokwi 会套用自己的一套默认分区表，**该表没有 spiffs 分区**，而本固件大量依赖
SPIFFS，启动必然失败。

### `flasher_args.json` 里的 bootloader 双放

```json
"flash_files": {
  "0x0":    "bootloader.bin",
  "0x1000": "bootloader.bin",
  "0x8000": "partitions.bin",
  "0xe000": "boot_app0.bin",
  "0x10000":"firmware.bin"
}
```

`0x0` 与 `0x1000` 放同一份 bootloader 是刻意设计：

- 真机只从 `0x0` 读取 bootloader，布局完全标准
- Wokwi CLI 0.29.1 有怪癖：bootloader 只在 `0x0` 时会被挪到 `0x1000` 启动，
  导致读 `0x10000` 的应用时回绕到自己的 `0x1000` 处，表现为死循环
  `invalid header: 0x76207165`
- 两份内容相同，`0x1000` 处的副本覆盖自身不破坏任何东西

**未修改 bootloader 任何字节，只是让同一份二进制出现在两个地址。**

### `env:esp32-wokwi`

继承 `esp32-wroom-32`，额外加 `-DINKCLOCK_BOOT_LOG`，输出 `[BOOT]` 阶段日志
供 `scripts/sim_wokwi.py` 断言。正式固件环境不含该埋点，串口输出保持干净。

## 故障排查

| 现象 | 原因 | 处理 |
|---|---|---|
| `SPIFFS: spiffs partition could not be found` | 用的是 application-only 镜像，Wokwi 套了默认分区表 | 确认 `wokwi.toml` 的 `firmware` 指向 `flasher_args.json` |
| `invalid header: 0x76207165` 死循环 | bootloader 未同时放 `0x0` 和 `0x1000` | 重新运行 `scripts/wokwi_prepare.py` |
| 串口全程无输出 | `Serial.begin()` 未被调用（历史缺陷，已修复） | 确认 `main.cpp` 的 `setup()` 开头有 `Serial.begin(115200)` |
| `E (nnn) SPIFFS: mount failed, -10025` | 首次启动，分区未格式化 | **正常现象**，其后跟 `initialized successfully` 即可 |
| 插件提示需要 license | 未激活 | 见上文「需要你操作的唯一一步」 |
