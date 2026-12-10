# -*- coding: utf-8 -*-
"""在本地端口前置代理，抓取 PHP 内置服务器返回的原始字节，定位 500 来源"""
import json, pathlib, socket, subprocess, threading, time, urllib.request, urllib.error

BASE_DIR = pathlib.Path(__file__).resolve().parent.parent
PHP = BASE_DIR / "tools" / "php" / "php.exe"
WS = BASE_DIR / "webserver_php"
UP = ("127.0.0.1", 8899)
LPORT = 8898
ERRL = BASE_DIR / "tools" / "php_server.err.log"

fo = open(BASE_DIR / "tools" / "php_server.out.log", "wb")
fe = open(ERRL, "wb")
proc = subprocess.Popen([str(PHP), "-d", "display_errors=1", "-d", "html_errors=0",
                         "-d", "log_errors=1", "-S", "127.0.0.1:8899", "-t", "public", "public/router.php"],
                        cwd=str(WS), stdout=fo, stderr=fe, stdin=subprocess.DEVNULL)
for _ in range(40):
    time.sleep(0.25)
    try:
        urllib.request.urlopen("http://127.0.0.1:8899/index.html", timeout=2).read()
        break
    except Exception:
        continue

captured = []


def pump(sock):
    try:
        req = b""
        while b"\r\n\r\n" not in req:
            c = sock.recv(65536)
            if not c:
                return
            req += c
        head, _, body = req.partition(b"\r\n\r\n")
        clen = 0
        for line in head.split(b"\r\n"):
            if line.lower().startswith(b"content-length:"):
                clen = int(line.split(b":")[1])
        while len(body) < clen:
            body += sock.recv(65536)
        up = socket.create_connection(UP, timeout=20)
        up.sendall(head + b"\r\n\r\n" + body)
        resp = b""
        while True:
            d = up.recv(65536)
            if not d:
                break
            resp += d
        up.close()
        captured.append({"request": head.decode("latin-1"), "response_bytes": len(resp),
                         "response": resp.decode("latin-1")})
        sock.sendall(resp)
    except Exception as e:
        captured.append({"error": repr(e)})
    finally:
        sock.close()


def serve():
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("127.0.0.1", LPORT))
    srv.listen(50)
    srv.settimeout(120)
    while True:
        try:
            s, _ = srv.accept()
        except socket.timeout:
            return
        threading.Thread(target=pump, args=(s,), daemon=True).start()


threading.Thread(target=serve, daemon=True).start()


def call(method, path, body=None, headers=None):
    data = json.dumps(body).encode() if body is not None else None
    h = {"Accept": "application/json"}
    if body is not None:
        h["Content-Type"] = "application/json"
    h.update(headers or {})
    req = urllib.request.Request("http://127.0.0.1:%d%s" % (LPORT, path), data=data, headers=h, method=method)
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            return r.status, r.read()
    except urllib.error.HTTPError as e:
        return e.code, e.read()
    except Exception as e:
        return -1, repr(e).encode()


KEY = "0a1857e6117f11d2d4312443e18bdadae70aa1d5acbb3e73f6e610118aad2dfc"
tests = [
    ("login-bad", "POST", "/api/user/login", {"username": "nobody_env", "password": "wrong-pass"}, None),
    ("device-xapikey", "GET", "/api/device", None, {"X-API-Key": KEY}),
]
for name, m, p, b, h in tests:
    code, raw = call(m, p, b, h)
    print("=" * 70)
    print(f"{name}: {m} {p} -> {code}  ({len(raw)} bytes)")
    print(raw[:2500].decode("utf-8", "replace"))

print("\n" + "=" * 70)
print("RAW RESPONSES FROM UPSTREAM:")
for c in captured:
    print("-" * 60)
    print("REQ:", c.get("request", "")[:300].replace("\r\n", " | "))
    print("RESP BYTES:", c.get("response_bytes"), "ERR:", c.get("error"))
    print((c.get("response", "") or "")[:3000])

time.sleep(0.5)
print("\n" + "=" * 70)
print("PHP STDERR (filtered):")
txt = ERRL.read_text(encoding="utf-8", errors="replace")
for ln in txt.splitlines():
    if any(k in ln for k in ("Fatal", "Stack trace", "Uncaught", "Warning:", "Error:", "#")):
        print(ln)

proc.terminate()
try:
    proc.wait(timeout=10)
except subprocess.TimeoutExpired:
    proc.kill()
fo.close()
fe.close()
