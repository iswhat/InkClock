"""
Wokwi 在线仿真本地宿主（按 wcode 页面真实握手协议实现）。

协议真相（来自 wokwi.com/_next/static/chunks/app/vscode/wcode/page-*.js）
========================================================================
wcode 页面在非 VS Code 宿主环境下会**主动**向 parent 发消息：

    const { port1, port2 } = new MessageChannel();
    port1.onmessage = (e) => { /* 分发 command */ };
    window.parent.postMessage(
        { command: "start", app: "wokwi", features: ["multi-mcu"], port: port2 },
        "*", [port2]
    );

宿主收到后，用拿到的 `port` 发回固件：

    port.postMessage({ command: "start", license, diagram, firmware, chips, ... })

页面读取的字段（注意没有 flashSections，只有 firmware）：

    const { diagram, firmware, chips, useGateway, pause, firmwareB64,
            disableSerialMonitor, flashSize, sdcards, mcus } = a;

firmware 可以是单个二进制（配合开头的偏移段）,也可以走 mcus 数组。
ESP32 需要 bootloader(0x0)+partitions(0x8000)+boot_app0(0xe000)+app(0x10000)，
因此这里把完整的分段拼成 wokwi 的 flash 段数组格式。

用法：
    python scripts/wokwi_host.py       # 然后浏览器打开 http://127.0.0.1:8899
"""

import base64
import http.server
import json
import os
import socketserver
import sys
import urllib.parse

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CODE = os.path.join(ROOT, 'code')
PORT = 8899


def read_license():
    p = os.path.expanduser(r'~\.wokwi\user.tok')
    if not os.path.exists(p):
        return '', ''
    key = ''
    for line in open(p, encoding='utf-8'):
        line = line.strip()
        if line and not line.startswith('#') and not line.startswith('ts='):
            key = line
            break
    uid = ''
    try:
        raw = base64.urlsafe_b64decode(key + '=' * (-len(key) % 4))
        qs = raw[:raw.find(0)].decode('utf-8', 'replace').lstrip('&')
        uid = urllib.parse.parse_qs(qs).get('u', [''])[0]
    except Exception:
        pass
    return key, uid


INDEX = r"""<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<title>InkClock · Wokwi 仿真</title>
<style>
  html,body{margin:0;height:100%;background:#1e1e1e;color:#ddd;
            font-family:"Segoe UI","Microsoft YaHei",sans-serif;overflow:hidden}
  #bar{height:34px;display:flex;align-items:center;gap:12px;padding:0 14px;
       background:#252526;border-bottom:1px solid #3c3c3c;font-size:13px}
  #dot{width:9px;height:9px;border-radius:50%;background:#888}
  #dot.on{background:#4ec9b0}#dot.err{background:#f14c4c}
  iframe{border:0;width:100%;height:calc(100% - 34px);display:block;background:#000}
  button{padding:3px 12px;background:#0e639c;color:#fff;border:0;
         border-radius:3px;cursor:pointer;font-size:12px}
  #log{position:absolute;right:0;bottom:0;width:420px;max-height:38%;
       background:rgba(0,0,0,.82);color:#bbb;font:11px/1.5 Consolas,monospace;
       padding:8px;overflow:auto;white-space:pre-wrap;display:none}
</style>
</head>
<body>
<div id="bar">
  <div id="dot"></div>
  <b>InkClock 仿真</b>
  <span id="status">初始化…</span>
  <button id="logbtn">日志</button>
  <button id="reload" style="margin-left:auto">重新运行</button>
</div>
<iframe id="sim" allow="clipboard-write"></iframe>
<div id="log"></div>

<script>
const dot = document.getElementById('dot');
const st  = document.getElementById('status');
const frm = document.getElementById('sim');
const logEl = document.getElementById('log');

function setStatus(s, cls){ st.textContent = s; dot.className = cls || ''; }
function log(s){
  const d = document.createElement('div');
  d.textContent = s;
  logEl.appendChild(d);
  logEl.scrollTop = logEl.scrollHeight;
}

let payload = null;
let port = null;
let serialBuf = '';

async function boot(){
  try {
    const r = await fetch('/api/payload');
    payload = await r.json();
    if (payload.error) throw new Error(payload.error);
  } catch(e){
    setStatus('固件加载失败', 'err'); log('ERR ' + e.message); return;
  }
  log('固件就绪: ' + payload.sections.length + ' 段');
  setStatus('等待仿真器握手…');
  frm.src = 'https://wokwi.com/vscode/wcode?v=4.1.0&g=40b4721&u=' +
            encodeURIComponent(payload.userId || '');
}

// 关键：wcode 页面会主动 postMessage 给 parent，
// 消息形如 { command:'start', app:'wokwi', features:[...], port: MessagePort }
window.addEventListener('message', (ev) => {
  const d = ev.data;
  if (!d || typeof d !== 'object') return;

  if (d.command === 'start' && d.port) {
    log('收到仿真器握手 (origin=' + ev.origin + ')');
    port = d.port;
    port.onmessage = onSim;

    // 用拿到的 port 回发启动数据
    port.postMessage(buildStart());
    setStatus('已下发固件，启动中…', 'on');
    return;
  }

  if (d.command === 'uartData' && d.bytes) {
    // 兼容不走 port 的情况
    onSerial(d.bytes);
  }
});

function buildStart(){
  return {
    command: 'start',
    license: payload.license,
    diagram: payload.diagram,
    firmware: payload.firmware,       // {offset, data(base64)}[] 形式
    firmwareB64: true,
    chips: [],
    useGateway: true,
    disableSerialMonitor: false,
    flashSize: payload.flashSize,
    gdbPort: 0
  };
}

function onSerial(bytes){
  const txt = new TextDecoder().decode(new Uint8Array(bytes));
  serialBuf += txt;
  log(txt.replace(/\n$/, ''));
  if (/\[BOOT\]|初始化完成|Core System initialized/.test(serialBuf)) {
    setStatus('固件运行中 ✓', 'on');
  }
}

function onSim(ev){
  const d = ev.data;
  if (!d || typeof d !== 'object') return;
  switch (d.command) {
    case 'uartData':
      if (d.bytes) onSerial(d.bytes);
      break;
    case 'status':
      log('status: ' + JSON.stringify(d).slice(0,160));
      break;
    case 'loadResource':
      log('loadResource: ' + (d.name || ''));
      break;
    case 'error':
      setStatus('仿真出错', 'err');
      log('ERROR ' + JSON.stringify(d).slice(0,300));
      break;
    case 'ready':
      setStatus('仿真器就绪', 'on');
      break;
    default:
      if (d.command) log('← ' + d.command);
  }
}

document.getElementById('reload').onclick = () => location.reload();
document.getElementById('logbtn').onclick = () => {
  logEl.style.display = logEl.style.display === 'block' ? 'none' : 'block';
};

boot();
</script>
</body>
</html>
"""


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=ROOT, **kwargs)

    def log_message(self, *a):
        pass

    def _json(self, obj, code=200):
        body = json.dumps(obj).encode('utf-8')
        self.send_response(code)
        self.send_header('Content-Type', 'application/json; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = urllib.parse.urlparse(self.path).path

        if path in ('/', '/index.html'):
            body = INDEX.encode('utf-8')
            self.send_response(200)
            self.send_header('Content-Type', 'text/html; charset=utf-8')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if path == '/api/payload':
            self._payload()
            return

        super().do_GET()

    def _payload(self):
        fa_path = os.path.join(CODE, 'flasher_args.json')
        if not os.path.exists(fa_path):
            self._json({'error': 'flasher_args.json 不存在，先跑 wokwi_prepare.py'}, 500)
            return

        fa = json.load(open(fa_path, encoding='utf-8'))
        sections = []
        for off, rel in fa.get('flash_files', {}).items():
            p = os.path.join(CODE, rel)
            if not os.path.exists(p):
                continue
            sections.append({
                'offset': int(off, 16),
                'data': base64.b64encode(open(p, 'rb').read()).decode('ascii'),
            })
        sections.sort(key=lambda s: s['offset'])

        dpath = os.path.join(CODE, 'diagram.json')
        diagram = json.load(open(dpath, encoding='utf-8')) \
            if os.path.exists(dpath) else {'parts': [], 'connections': []}

        key, uid = read_license()
        self._json({
            'sections': sections,
            'firmware': sections,      # wcode 读的是 firmware 字段
            'diagram': diagram,
            'license': key,
            'userId': uid,
            'flashSize': '4MB',
        })


def main():
    if not os.path.exists(os.path.join(CODE, 'flasher_args.json')):
        print('ERROR: code/flasher_args.json 不存在')
        return 1
    _, uid = read_license()
    print(f'license userId: {uid or "(未找到)"}')
    socketserver.TCPServer.allow_reuse_address = True
    with socketserver.TCPServer(('127.0.0.1', PORT), Handler) as httpd:
        print(f'Wokwi 仿真宿主: http://127.0.0.1:{PORT}')
        httpd.serve_forever()
    return 0


if __name__ == '__main__':
    sys.exit(main())
