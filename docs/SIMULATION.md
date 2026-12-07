# InkClock 可视化仿真

**状态：已跑通，可反复运行。**

```
scripts\sim_live.cmd          # 直接跑
scripts\sim_live.cmd build    # 先编译再跑
scripts\sim_live.cmd build 90 # 编译 + 跑 90 秒
```

截图输出到 `temp\sim.png`，串口全文与启动断言打印在控制台。

---

## 一条命令背后的原理

仿真界面来自 `https://wokwi.com/vscode/wcode`，也就是 Wokwi 给 VS Code
扩展用的那个面板。它可以在普通浏览器里打开，但需要宿主完成握手。
`scripts/wokwi_cdp.py` 用 Chrome DevTools Protocol 扮演这个宿主。

### 握手协议（读 wcode/page-*.js 源码得出）

面板按宿主环境分三条路：

```js
let r = {command:"start", app:"wokwi", features:["multi-mcu"]}, n = false;
if      (typeof tauriInit       === "function") tauriInit(port);
else if (typeof acquireVsCodeApi === "function") { this.port = acquireVsCodeApi(); … }
else    { window.parent.postMessage({…r, port}, "*", [port]); n = true; }
n || this.write(r);
```

面板随后等宿主下发：

| 命令 | 作用 |
|---|---|
| `editor` | 建立文件系统：`diagram` 必须以 **JSON 字符串**写入 `diagram.json` |
| `start` | 启动仿真：`firmware` + `firmwareB64` + `flashSize` |
| `resourceData` | 回应 `loadResource`：宿主抓取 `url` 并回传 `buffer` |

面板回传：`diagramChange`、`loadResource`、`uartData`、`sim:run` 等。

### 几个必须知道的坑

**1. 不能用 `acquireVsCodeApi`**
它会让面板的 `isOffline` 变 true：

```js
get isOffline(){ return typeof acquireVsCodeApi === "function" || typeof tauriInit === "function" }
```

接着去找本地 bundle（`link[href]` 以 `/.cache/entry.css` 结尾）。
而那个 bundle 只对带 **Offline 特性** 的 license 下发，
`GET /api/vscode/update-v2` 对社区版只返回 `date` 和 `sha`，没有 `bundle` 字段。
结果就是界面出现 "offline" 徽标、然后永远停在 "Loading project…"。

**2. 顶级窗口里 `postMessage` 的 transfer 会丢 port**
`window.parent === window` 时，transfer 列表里的 `MessagePort` 被浏览器丢弃，
面板内部的 `this.port` 永远没被赋值，于是点了播放毫无反应、串口空白、canvas 数为 0。

解法：在页面脚本执行**之前**（`Page.addScriptToEvaluateOnNewDocument`）
把 `window.parent` 换成可控 shim，截获那次 `postMessage`，拿到真实 port。

**3. `diagram` 必须是字符串**
`addFile("diagram.json", diagram, true)` 写的是文件内容。
传对象会被当成 `"[object Object]"`，之后 `JSON.parse` 得 null，
在 `mcusError()` 里炸成 `Cannot read properties of null (reading 'parts')`。

**4. `firmware` 必须是 ArrayBuffer 或 base64 字符串**
```js
let b = function({firmware, firmwareB64=false, mcus=[]}) {
  return "object" != typeof e || Array.isArray(e) || e instanceof ArrayBuffer
    ? { firmware: R(e, t), mcus: […] }
    : null;
}(…);
if (!b) return void n.write({command:"switchToBase64"});
```
传分段数组对象会返回 null，面板发 `switchToBase64` 后停住。
本项目改为拼整片 4MB 镜像（稀疏填充 0xFF）+ `firmwareB64: true`。

**5. 必须回应 `loadResource`**
引擎需要 `esp32-v3-rom.bin` 等资源：

```js
this.port.write({command:"loadResource", namespace, name, url})
port.listen("resourceData", e => { …resolveResource(e.buffer) })
```

不回应就永久挂起 —— 这正是「`startSim` 已发出、canvas 始终为 0」的真正原因。
宿主职责是 `fetch(url)` 后回传 `{command:'resourceData', buffer}`。

---

## 走过的弯路（不必重试）

| 方案 | 结果 | 原因 |
|---|---|---|
| `iframe` 嵌 wokwi.com | 灰色占位 | `file://` 宿主下跨域，握手不可达 |
| VS Code 插件离线模式 | 卡 Loading | license 无 Offline 特性，拿不到 bundle |
| 反向代理 wokwi.com | 403 | 防盗链拦 Host/Origin |
| `--host-resolver-rules` | 不可行 | Next.js 绝对路径 + 需完整站点镜像 |
| CDP 定义 `acquireVsCodeApi` | 卡 Loading | 触发离线模式（见坑 1） |
| CDP + parent shim | **成功** | 走在线分支，拿到真实 port |

---

## 仿真当前暴露的固件缺陷

`E (662) SPIFFS: mount failed, -10025` —— SPIFFS 挂载失败，配置无法持久化。
属于 P0，真机同样存在。

驱动探测阶段大量误报不匹配（AM2302 / BH1750 / BME280 / BME680 / BMP388 /
DHT22 / GY30），因为仿真图上没有接这些器件，属预期。
但至少应做到**按实际接线静默跳过**，而不是打出 `✗ … does not match hardware`
噪声。这一点列入 P2 清理。

---

## 硬件接线（diagram.json）

| 部件 | id | 说明 |
|---|---|---|
| `board-esp32-devkit-c-v4` | `esp` | 主控，`attrs.flashSize: "4"` |
| `wokwi-pushbutton` | `btn1` | 接 IO0，BOOT |
| `wokwi-led` | `led1` | 接 IO5，状态灯 |
| `wokwi-resistor` | `r1` | 220Ω 限流 |

墨水屏部件尚未接入。代码默认 `GDEW042Z15`（4.2" 三色 400×300，UC8176，
CS=5 / DC=17 / RST=16 / BUSY=4），但 Wokwi 没有该型号部件，
需要改用 `ili9341` 之类的 TFT 做画面通路验证，或替换为受支持的墨水屏组件。
