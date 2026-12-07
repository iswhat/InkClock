"""
通过 CDP 让 wcode 页面走【在线分支】并完成握手。

为什么之前两次都不行
====================
1. 定义 acquireVsCodeApi -> 页面切到离线模式（isOffline 返回 true），
   转而查找本地 bundle（link[href] 以 /.cache/entry.css 结尾）。
   我们拿不到那个 bundle（update-v2 只对带 Offline 特性的 license 下发），
   所以界面显示 "offline" 徽标但永远停在 Loading project...

2. 不定义 -> 页面走 `window.parent.postMessage({...start, port}, '*', [port])`。
   顶级窗口下 parent === self，browser 会丢弃 transfer 里的 MessagePort，
   于是页面内部 this.port 永远没被赋值，固件送不进去、串口没有输出。

本脚本的第三条路
================
在页面脚本执行【之前】，把 window.parent 替换成一个可控的代理对象，
并接管 window.parent.postMessage —— 这样我们能直接在页面上下文里
拿到那个 MessagePort，用它回发固件。

要点：
  - 不定义 acquireVsCodeApi，保持 isOffline === false，走在线仿真
  - 页面仍以为自己在校验 parent，实际是我们提供的 shim
  - 拿到 port 后立刻 port.postMessage(start + firmware)

用法：
    python scripts/wokwi_cdp.py [--wait 40]
"""

import argparse
import base64
import json
import os
import socket
import struct
import subprocess
import sys
import time
import urllib.parse
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CODE = os.path.join(ROOT, 'code')
CHROME = (r'C:\Users\iswhat\.qwenpaw\browser\playwright\chromium-1255'
          r'\chrome-win64\chrome.exe')
PORT = 9334


class MiniWS:
    def __init__(self, url):
        parsed = urllib.parse.urlparse(url)
        host, port = parsed.hostname, parsed.port or 80
        path = parsed.path + ('?' + parsed.query if parsed.query else '')
        self.sock = socket.create_connection((host, port), timeout=180)
        key = base64.b64encode(os.urandom(16)).decode()
        self.sock.sendall((
            f'GET {path} HTTP/1.1\r\nHost: {host}:{port}\r\n'
            'Upgrade: websocket\r\nConnection: Upgrade\r\n'
            f'Sec-WebSocket-Key: {key}\r\n'
            'Sec-WebSocket-Version: 13\r\n\r\n').encode())
        buf = b''
        while b'\r\n\r\n' not in buf:
            chunk = self.sock.recv(4096)
            if not chunk:
                raise RuntimeError('握手被关闭')
            buf += chunk
        head, _, rest = buf.partition(b'\r\n\r\n')
        if b'101' not in head.split(b'\r\n')[0]:
            raise RuntimeError('握手失败')
        self._buf = rest

    def _read_exact(self, n):
        while len(self._buf) < n:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise RuntimeError('连接关闭')
            self._buf += chunk
        out, self._buf = self._buf[:n], self._buf[n:]
        return out

    def send(self, text):
        p = text.encode()
        h = bytearray([0x81])
        n = len(p)
        m = os.urandom(4)
        if n < 126:
            h.append(0x80 | n)
        elif n < 65536:
            h.append(0x80 | 126); h += struct.pack('>H', n)
        else:
            h.append(0x80 | 127); h += struct.pack('>Q', n)
        h += m
        self.sock.sendall(bytes(h) + bytes(b ^ m[i % 4] for i, b in enumerate(p)))

    def recv(self):
        while True:
            b0, b1 = self._read_exact(2)
            op = b0 & 0x0F
            ln = b1 & 0x7F
            if ln == 126:
                ln = struct.unpack('>H', self._read_exact(2))[0]
            elif ln == 127:
                ln = struct.unpack('>Q', self._read_exact(8))[0]
            mk = self._read_exact(4) if (b1 & 0x80) else None
            d = self._read_exact(ln)
            if mk:
                d = bytes(b ^ mk[i % 4] for i, b in enumerate(d))
            if op == 0x1:
                return d.decode('utf-8', 'replace')
            if op == 0x8:
                raise RuntimeError('对端关闭')

    def close(self):
        try:
            self.sock.close()
        except Exception:
            pass


def read_license():
    p = os.path.expanduser(r'~\.wokwi\user.tok')
    key = ''
    if os.path.exists(p):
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


def load_payload():
    """准备固件与图示数据。

    firmware 格式的坑（来自 wcode/page-*.js 的实现）：

        let b = function({firmware, firmwareB64=false, mcus=[]}) {
          return "object" != typeof e || Array.isArray(e) || e instanceof ArrayBuffer
            ? { firmware: R(e, t), mcus: [...] }
            : null;
        }({firmware: y.firmware, firmwareB64: d, mcus: _});
        if (!b) return void n.write({command:"switchToBase64"});

    也就是说 firmware 若是普通对象（我们原来的 sections 数组元素结构），
    R() 不会被调用，b 为 null，页面发 switchToBase64 后直接停住，
    表现就是"点了播放没反应、串口空白、canvas 数为 0"。

    做法：把 flash_files 组装成整片 4MB 镜像（稀疏填充 0xFF），
    以 base64 字符串 + firmwareB64=true 下发。
    """
    args = json.load(open(os.path.join(CODE, 'flasher_args.json'), encoding='utf-8'))

    flash_size = 4 * 1024 * 1024
    image = bytearray(b'\xff' * flash_size)
    placed = []
    for off, rel in args.get('flash_files', {}).items():
        p = os.path.join(CODE, rel)
        if not os.path.exists(p):
            continue
        offset = int(off, 16)
        data = open(p, 'rb').read()
        if offset + len(data) > flash_size:
            raise SystemExit('固件超出 4MB 镜像容量')
        image[offset:offset + len(data)] = data
        placed.append((hex(offset), len(data)))

    dpath = os.path.join(CODE, 'diagram.json')
    diagram = (json.load(open(dpath, encoding='utf-8'))
               if os.path.exists(dpath) else {'parts': [], 'connections': []})
    key, uid = read_license()
    return {
        'firmwareB64': base64.b64encode(bytes(image)).decode('ascii'),
        'placed': placed,
        'diagram': diagram,
        'license': key,
        'userId': uid,
        'flashSize': '4MB',
    }


# 在页面脚本执行前运行：接管 window.parent.postMessage
BOOTSTRAP = r"""
(function(){
  var payload = __PAYLOAD__;
  window.__inkLog = [];
  window.__inkSerial = '';
  window.__inkTrace = [];
  var log = window.__inkLog;
  var trace = window.__inkTrace;
  log.push('bootstrap');

  var realParent = window.parent;

  // 页面会执行 window.parent.postMessage(msg, '*', [port])。
  // 这里直接截获，拿到 port 后立刻回发固件。
  var shim = {
    postMessage: function(msg, origin, transfer){
      log.push('captured:' + (msg && msg.command ? msg.command : '?'));
      try {
        trace.push('out:' + (msg && msg.command ? msg.command : '?') +
                   '/' + (msg ? Object.keys(msg).join(',') : 'null'));
      } catch(e){}
      var port = (transfer && transfer[0]) || (msg && msg.port);
      if (!port) { log.push('no-port'); return; }
      log.push('GOT-PORT');

      try {
        port.onmessage = function(e){
          var m = e.data;
          if (!m || typeof m !== 'object') return;
          var cmd = m.command || '?';
          trace.push(cmd);

          if (m.command === 'uartData' && m.bytes){
            try {
              window.__inkSerial += new TextDecoder().decode(new Uint8Array(m.bytes));
            } catch(err){}
            return;
          }

          if (m.command === 'loadResource'){
            // 引擎需要板子/芯片资源。宿主（VS Code 扩展）的职责是：
            //   1. 按 m.url 取回资源字节
            //   2. 用 port.postMessage({command:'resourceData', buffer}) 送回
            // 源码：
            //   this.port.write({command:"loadResource", namespace, name, url})
            //   port.listen("resourceData", e => { ...resolveResource(e.buffer) })
            // 不回应的话，引擎就永久停在等待状态 —— 这正是
            // "点了播放、startSim 已发、canvas 始终为 0" 的原因。
            log.push('loadResource:' + m.name);
            fetch(m.url)
              .then(function(r){ return r.arrayBuffer(); })
              .then(function(buf){
                port.postMessage({ command: 'resourceData', buffer: buf });
                log.push('resourceData-sent:' + m.name);
              })
              .catch(function(err){
                log.push('resource-fail:' + m.name + ':' + err.message);
              });
            return;
          }

          log.push('sim:' + m.command);
          if (m.command === 'error' || m.command === 'log'){
            try { log.push('detail:' + JSON.stringify(m).slice(0, 200)); } catch(x){}
          }
        };
      } catch(e){ log.push('onmessage-err'); }

      try {
        // 页面监听的是 command:"editor"，不是 "start"。
        // 源码：n.listen("editor", async t => {
        //         let {diagram, license, chips, readonly, ...} = t;
        //         let u = e.addFile("diagram.json", diagram, true);
        //       })
        // 注意 addFile 写的是**文件内容**，diagram 必须是 JSON 字符串；
        // 传对象会被当成 [object Object]，之后 JSON.parse 得到 null，
        // 在 mcusError 里就炸成 "Cannot read properties of null (reading 'parts')"。
        port.postMessage({
          command: 'editor',
          diagram: JSON.stringify(payload.diagram),
          license: payload.license,
          chips: [],
          readonly: false,
          hasTextEditor: true,
          hidePersonalInfo: false
        });
        log.push('editor-sent');

        // editor 建立文件系统之后再 start，真正启动仿真。
        setTimeout(function(){
          port.postMessage({
            command: 'start',
            license: payload.license,
            diagram: JSON.stringify(payload.diagram),
            firmware: payload.firmwareB64,
            firmwareB64: true,
            useGateway: true,
            flashSize: '4MB',
            mcus: [],
            chips: [],
            gdbPort: 0,
            disableSerialMonitor: false
          });
          log.push('firmware-sent');
        }, 800);
      } catch(e){ log.push('send-err:' + e.message); }
    },
    document: realParent.document,
    location: realParent.location,
    addEventListener: function(){},
    removeEventListener: function(){}
  };

  try {
    Object.defineProperty(window, 'parent', { value: shim, configurable: true });
    log.push('parent-shimmed');
  } catch(e){ log.push('shim-fail:' + e.message); }
})();
"""


def build_resolver_rules():
    """生成 Chrome 的 --host-resolver-rules，绕开本机的域名解析干扰。

    本机的实测现象（只读探测，不改任何系统配置）：

        wokwi.com           getaddrinfo 时好时坏
        wokwi.github.io     getaddrinfo 稳定失败 [Errno 11004]
        同 IP 段的其他域名   正常

    而 wcode 面板必须从
        https://wokwi.github.io/wokwi-boards/<board>/board.json?v=4
    读取板子定义。拿不到就报 "Failed to fetch"，
    整个仿真起不来 —— 这跟 diag 里看到的错误完全对应。

    兜底策略：用上游域名解析出 IP，再把这组 IP 映射给目标域名。
    全程只作用于本次 Chrome 进程，不动 hosts、不动系统 DNS。
    """
    import socket as _sock

    def works(host):
        try:
            _sock.getaddrinfo(host, 443, _sock.AF_INET)
            return True
        except Exception:
            return False

    rules = []
    forced = []

    # 页面运行必须的两个域名，一律建立映射。
    # wokwi.github.io 提供 board.json（板子定义），这是 "Failed to fetch" 的来源。
    for host in ('wokwi.github.io', 'wokwi.com'):
        ips = _resolve_via_alias(host)
        if ips:
            rules += [f'MAP {host} {ip}' for ip in ips]
            forced.append(f'{host} -> {ips[0]}'
                          + ('' if works(host) else '  (本机解析异常)'))

    if forced:
        print('  [i] 已启用进程级 host 映射：')
        for f in forced:
            print('      ', f)

    return ','.join(rules)


def _resolve_via_alias(host, alias=None):
    """拿到 host 的 A 记录。

    优先系统解析；失败时用 DoH。
    对 wokwi.github.io 这类被单独拦掉的子域，先试同 IP 池的 github.io。
    """
    import json as _json
    import socket as _sock
    import urllib.request as _req

    def via_system(h):
        try:
            return sorted({a[4][0] for a in
                           _sock.getaddrinfo(h, 443, _sock.AF_INET)})
        except Exception:
            return []

    ips = via_system(host)
    if ips:
        return ips

    # 同 IP 池的兄弟域名（GitHub Pages 所有 *.github.io 共用这几个地址）
    if host.endswith('.github.io'):
        ips = via_system('github.io')
        if ips:
            return ips

    for ep in ('https://223.5.5.5/resolve?name=%s&type=A' % host,
               'https://1.1.1.1/dns-query?name=%s&type=A' % host,
               'https://8.8.8.8/dns-query?name=%s&type=A' % host):
        try:
            r = _req.Request(ep, headers={'accept': 'application/dns-json'})
            with _req.urlopen(r, timeout=8) as resp:
                data = _json.loads(resp.read())
            got = [a['data'] for a in data.get('Answer', [])
                   if a.get('type') == 1 and a.get('data')]
            if got:
                return got
        except Exception:
            continue
    return []


def run(wait_s, out, diagram_path=None):
    profile = os.path.join(ROOT, 'temp', 'cdp-profile2')
    os.makedirs(profile, exist_ok=True)
    payload = load_payload()
    if diagram_path:
        payload['diagram'] = json.load(open(diagram_path, encoding='utf-8'))
        print(f'diagram: {diagram_path} '
              f'({len(payload["diagram"].get("parts", []))} parts)')
    print(f'firmware: {len(payload["firmwareB64"])} b64 chars, '
          f'placed={payload["placed"]}, userId={payload["userId"]}')

    # 系统 DNS 被干扰时，用进程级 host 映射兜底。
    # 不靠 getaddrinfo 探测结果做开关：本机实测 Python 侧解析成功、
    # 但 Chrome 侧同类请求仍报 Failed to fetch，探测会假阴性。
    # 因此只要映射里拿到 IP 就一律启用，成本可忽略。
    rules = build_resolver_rules()
    resolver_args = [f'--host-resolver-rules={rules}'] if rules else []

    proc = subprocess.Popen([
        CHROME, '--headless=new', '--disable-gpu', '--no-sandbox',
        f'--remote-debugging-port={PORT}', f'--user-data-dir={profile}',
        '--window-size=1280,800', *resolver_args, 'about:blank',
    ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    try:
        targets = None
        for _ in range(60):
            time.sleep(0.5)
            try:
                with urllib.request.urlopen(f'http://127.0.0.1:{PORT}/json/list',
                                            timeout=2) as r:
                    targets = json.loads(r.read())
                if targets:
                    break
            except Exception:
                continue
        if not targets:
            print('ERROR: CDP 未就绪')
            return 1

        ws = MiniWS(targets[0]['webSocketDebuggerUrl'])
        mid = [0]
        stalled = []

        def call(method, params=None, timeout=90):
            mid[0] += 1
            my = mid[0]
            ws.send(json.dumps({'id': my, 'method': method, 'params': params or {}}))
            deadline = time.time() + timeout
            while time.time() < deadline:
                try:
                    resp = json.loads(ws.recv())
                except Exception:
                    stalled.append(method)
                    return {}
                if resp.get('id') == my:
                    return resp
            return {}

        call('Page.enable')
        call('Runtime.enable')

        src = BOOTSTRAP.replace('__PAYLOAD__', json.dumps(payload))
        r = call('Page.addScriptToEvaluateOnNewDocument', {'source': src})
        print('bootstrap:', r.get('result'))

        url = ('https://wokwi.com/vscode/wcode?v=4.1.0&g=40b4721&u='
               + payload['userId'])
        call('Page.navigate', {'url': url})
        print('navigating…')
        time.sleep(wait_s)

        def js(expr):
            r = call('Runtime.evaluate', {'expression': expr, 'returnByValue': True})
            return r.get('result', {}).get('result', {}).get('value')

        print('\n--- LOG ---')
        print(js('JSON.stringify(window.__inkLog||[])'))

        # 点击绿色播放键启动仿真。
        # 面板结构：左上角 toolbar，第一个按钮是 Play。
        click = js(r"""
        (function(){
          var btns = Array.from(document.querySelectorAll('button'));
          var play = btns.find(function(b){
            var t = (b.getAttribute('aria-label')||'') + ' ' +
                    (b.getAttribute('title')||'') + ' ' + (b.textContent||'');
            return /play|start|run/i.test(t);
          });
          if (!play) {
            var bar = document.querySelector('header, [role=banner]');
            if (bar){ play = bar.querySelector('button'); }
          }
          if (play){ play.click(); return 'clicked:' +
                    (play.getAttribute('aria-label') || play.title || 'btn'); }
          return 'not-found';
        })()
        """)
        print('play click:', click)

        time.sleep(20)

        # 诊断：页面里是否已经挂载了 canvas / 仿真状态 / 错误
        diag = js(r"""
        (function(){
          var out = {canvases: 0, sizes: [], body: '',
                     loading: false, failed: false, iframes: 0,
                     scripts: 0, websockets: 0};
          var cs = document.querySelectorAll('canvas');
          out.canvases = cs.length;
          cs.forEach(function(c){ out.sizes.push(c.width + 'x' + c.height); });
          out.iframes = document.querySelectorAll('iframe').length;
          out.scripts = document.scripts.length;
          var txt = document.body.innerText || '';
          out.body = txt.replace(/\s+/g,' ').slice(0, 400);
          out.loading = /Loading project/.test(txt);
          out.failed = /Failed to start|Cannot read/i.test(txt);
          var pre = document.querySelector('pre, [class*=serial], [class*=terminal]');
          out.serial = pre ? (pre.textContent||'').slice(0,300) : '';
          return JSON.stringify(out);
        })()
        """)
        print('diag:', diag)

        # 页面在点击播放后与宿主的往来消息
        print('--- message trace ---')
        print(js('JSON.stringify(window.__inkTrace||[])'))

        print('\n--- LOG after play ---')
        print(js('JSON.stringify(window.__inkLog||[])'))
        print('--- SERIAL (last 3000) ---')
        s = js('(window.__inkSerial||"").slice(-3000)')
        print(s if s else '(empty)')

        # 启动断言：把"能跑起来"变成可判定的结果，
        # 而不是靠肉眼看截图。
        full = js('window.__inkSerial||""') or ''
        checks = [
            ('bootloader', 'POWERON_RESET' in full or 'SPI_FAST_FLASH_BOOT' in full),
            ('setup', '[BOOT] setup() entered' in full),
            ('coresystem', 'CoreSystem' in full),
            ('driver-registry', 'moduleRegistry' in full),
            ('eink-driver', 'Eink_Driver' in full),
        ]
        print('\n=== 启动断言 ===')
        passed = 0
        for name, ok in checks:
            print(f'  {"PASS" if ok else "FAIL"}  {name}')
            passed += 1 if ok else 0
        print(f'  => {passed}/{len(checks)} 通过')

        # 统计启动过程中报出的驱动不匹配项，这些是真实产品缺陷
        import re as _re
        mism = _re.findall(r'([^\r\n]{0,40})driver does not match hardware', full)
        if mism:
            print(f'\n=== 驱动不匹配 ({len(mism)} 项) ===')
            for m in dict.fromkeys(x.strip() for x in mism):
                print('  ✗', m)

        shot = call('Page.captureScreenshot', {'format': 'png'})
        data = shot.get('result', {}).get('data')
        if data:
            with open(out, 'wb') as f:
                f.write(base64.b64decode(data))
            print('screenshot ->', out, os.path.getsize(out))

        ws.close()
        return 0
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except Exception:
            proc.kill()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--wait', type=int, default=30)
    ap.add_argument('--out', default=os.path.join(ROOT, 'temp', 'cdp.png'))
    ap.add_argument('--diagram', default=None,
                    help='使用指定的 diagram.json，默认用 code/diagram.json')
    a = ap.parse_args()
    return run(a.wait, a.out, a.diagram)


if __name__ == '__main__':
    sys.exit(main())
