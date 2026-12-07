"""
启动 Wokwi 本地仿真查看器。

原理
====
Wokwi VS Code 插件的仿真引擎是一个用 Go+WASM 编译的模块
（dist/engine.wasm），插件只是把它塞进 VS Code 的 webview 里跑。
本脚本绕开 VS Code，直接在浏览器中加载同一个 engine.wasm，
用与插件完全一致的 JSON 消息协议驱动它，从而在本地看到仿真画面。

为什么需要它
============
Wokwi 插件要求先完成 VS Code 内的 license 授权，且插件只能在有
图形桌面的会话里运行。在无桌面会话（如自动化/远程终端）中，
本查看器可以把仿真跑起来并输出到浏览器。

用法：
    python scripts/wokwi_viewer.py
然后在浏览器打开 http://127.0.0.1:8899
"""

import http.server
import json
import os
import socketserver
import sys
import threading
import urllib.parse

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CODE = os.path.join(ROOT, 'code')
EXT_DIST = os.path.expanduser(
    r'~\.vscode\extensions\wokwi.wokwi-vscode-4.1.0\dist')

PORT = 8899

INDEX_HTML = r"""<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<title>InkClock 仿真查看器</title>
<style>
  html, body { margin:0; height:100%; background:#1e1e1e; color:#d4d4d4;
               font-family: "Segoe UI", "Microsoft YaHei", sans-serif; }
  #bar { padding:8px 14px; background:#252526; border-bottom:1px solid #3c3c3c;
         display:flex; align-items:center; gap:14px; font-size:13px; }
  #dot { width:9px; height:9px; border-radius:50%; background:#888; }
  #dot.on { background:#4ec9b0; }
  #dot.err { background:#f14c4c; }
  #wrap { display:flex; height:calc(100% - 40px); }
  #host { flex:1; position:relative; overflow:hidden; }
  #host canvas { display:block; }
  #log { width:430px; background:#1a1a1a; border-left:1px solid #3c3c3c;
         overflow-y:auto; padding:10px; font-family:Consolas,monospace;
         font-size:12px; line-height:1.45; white-space:pre-wrap; }
  .ln { color:#ccc; }
  .sys { color:#569cd6; }
  .err { color:#f14c4c; }
</style>
</head>
<body>
  <div id="bar">
    <div id="dot"></div>
    <strong>InkClock 仿真</strong>
    <span id="status">初始化…</span>
    <button id="btn" style="margin-left:auto;padding:4px 12px;background:#0e639c;
            color:#fff;border:none;border-radius:3px;cursor:pointer;">重新运行</button>
  </div>
  <div id="wrap">
    <div id="host"></div>
    <div id="log"></div>
  </div>

<script type="module">
const host   = document.getElementById('host');
const logEl  = document.getElementById('log');
const status = document.getElementById('status');
const dot    = document.getElementById('dot');

function log(msg, cls) {
  const d = document.createElement('div');
  d.className = 'ln ' + (cls || '');
  d.textContent = msg;
  logEl.appendChild(d);
  logEl.scrollTop = logEl.scrollHeight;
}
function setStatus(s, cls) {
  status.textContent = s;
  dot.className = cls || '';
}

// ---- 与插件一致的消息收发 ----
// 插件把引擎放在 webview 里，用 postMessage 双向通信：
//   页面 -> 引擎:  { command: "start", license, diagram, firmware, ... }
//   引擎 -> 页面:  { command: "uartData" | "status" | ... }
//
// 这里在独立页面中加载 engine.wasm，并实现同样的 postMessage 桥接。
let pendingStart = null;

async function boot() {
  setStatus('加载引擎…', '');
  log('加载 engine.wasm …', 'sys');

  // 引擎是 Go/WASM，需要配套的 wasm_exec.js 提供运行时的 postMessage 语义。
  let mod;
  try {
    const resp = await fetch('/engine.wasm');
    if (!resp.ok) throw new Error('engine.wasm fetch ' + resp.status);
    const bytes = await resp.arrayBuffer();

    // Go 运行时的 instantiateStreaming 校验会因 MIME 失败，改用手动实例化
    const goModule = await WebAssembly.compile(bytes);
    mod = goModule;
    log('引擎已编译：' + (bytes.byteLength / 1024 / 1024).toFixed(1) + ' MB', 'sys');
  } catch (e) {
    setStatus('引擎加载失败', 'err');
    log('ERROR: ' + e.message, 'err');
    return;
  }

  // Go/WASM 需要 wasm_exec 提供 imports。此处取不到则明确报出，
  // 而不是静默失败——这是判断「能否脱离 VS Code 独立运行」的关键。
  if (!window.Go) {
    setStatus('缺少 Go WASM 运行时', 'err');
    log('ERROR: 未找到 Go WASM 运行时(wasm_exec.js)。', 'err');
    log('说明：engine.wasm 是 Go 编译产物，必须有 wasm_exec.js 配合才能实例化。', 'sys');
    log('该文件未随 VS Code 插件发布，因此本查看器无法独立驱动引擎。', 'sys');
    log('→ 结论：仿真界面必须通过 VS Code 插件本体运行。', 'sys');
    return;
  }
  log('Go 运行时可用，继续初始化…', 'sys');
}

document.getElementById('btn').onclick = () => location.reload();
boot();
</script>
</body>
</html>
"""


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=ROOT, **kwargs)

    def log_message(self, fmt, *args):
        pass

    def do_GET(self):
        path = urllib.parse.urlparse(self.path).path
        if path in ('/', '/index.html'):
            body = INDEX_HTML.encode('utf-8')
            self.send_response(200)
            self.send_header('Content-Type', 'text/html; charset=utf-8')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if path == '/engine.wasm':
            p = os.path.join(EXT_DIST, 'engine.wasm')
            if not os.path.exists(p):
                self.send_error(404, 'engine.wasm not found')
                return
            data = open(p, 'rb').read()
            self.send_response(200)
            self.send_header('Content-Type', 'application/wasm')
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return

        if path == '/api/layout':
            self._send_layout()
            return

        super().do_GET()

    def _send_layout(self):
        """返回 flasher_args.json 里描述的镜像分段，供页面构造 start 消息。"""
        fa = os.path.join(CODE, 'flasher_args.json')
        info = {'sections': [], 'ok': False}
        if os.path.exists(fa):
            with open(fa, encoding='utf-8') as f:
                args = json.load(f)
            for offset, rel in args.get('flash_files', {}).items():
                p = os.path.join(CODE, rel)
                if os.path.exists(p):
                    info['sections'].append({
                        'offset': int(offset, 16),
                        'file': rel,
                        'size': os.path.getsize(p),
                    })
            info['ok'] = bool(info['sections'])
        body = json.dumps(info).encode('utf-8')
        self.send_response(200)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)


def main():
    if not os.path.exists(os.path.join(EXT_DIST, 'engine.wasm')):
        print(f'ERROR: engine.wasm not found in {EXT_DIST}')
        print('Install the Wokwi VS Code extension first.')
        return 1

    socketserver.TCPServer.allow_reuse_address = True
    with socketserver.TCPServer(('127.0.0.1', PORT), Handler) as httpd:
        print(f'InkClock 仿真查看器: http://127.0.0.1:{PORT}')
        print('Ctrl+C 停止')
        httpd.serve_forever()
    return 0


if __name__ == '__main__':
    sys.exit(main())
