# -*- coding: utf-8 -*-
"""对比测试：直连 vs 代理，验证 500 是否由连接复用/keep-alive 引起"""
import http.client, json, pathlib, socket, subprocess, time, urllib.request

BASE_DIR = pathlib.Path(__file__).resolve().parent.parent
PHP = BASE_DIR / "tools" / "php" / "php.exe"
WS = BASE_DIR / "webserver_php"
ERRL = BASE_DIR / "tools" / "php_server.err.log"
KEY = "0a1857e6117f11d2d4312443e18bdadae70aa1d5acbb3e73f6e610118aad2dfc"

fo = open(BASE_DIR / "tools" / "php_server.out.log", "wb")
fe = open(ERRL, "wb")
proc = subprocess.Popen([str(PHP), "-S", "127.0.0.1:8899", "-t", "public", "public/router.php"],
                        cwd=str(WS), stdout=fo, stderr=fe, stdin=subprocess.DEVNULL)
for _ in range(40):
    time.sleep(0.25)
    try:
        urllib.request.urlopen("http://127.0.0.1:8899/index.html", timeout=2).read()
        break
    except Exception:
        continue

BODY = json.dumps({"username": "nobody_env", "password": "wrong-pass"})


def fresh_conn(conn_hdr):
    c = http.client.HTTPConnection("127.0.0.1", 8899, timeout=20)
    c.request("POST", "/api/user/login", body=BODY,
              headers={"Content-Type": "application/json",
                       "Accept": "application/json", "Connection": conn_hdr})
    r = c.getresponse()
    data = r.read()
    c.close()
    return r.status, data


def urllib_like():
    req = urllib.request.Request("http://127.0.0.1:8899/api/user/login",
                                 data=BODY.encode(),
                                 headers={"Content-Type": "application/json",
                                          "Accept": "application/json"},
                                 method="POST")
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            return r.status, r.read()
    except Exception as e:
        if hasattr(e, "code"):
            return e.code, e.read()
        return -1, repr(e).encode()


print("--- A. 独立连接 Connection: close ---")
for i in range(3):
    s, d = fresh_conn("close")
    print(f"  #{i}: {s} len={len(d)}")

print("--- B. 独立连接 keep-alive ---")
for i in range(3):
    s, d = fresh_conn("keep-alive")
    print(f"  #{i}: {s} len={len(d)}")

print("--- C. urllib（默认发 Connection: close）---")
for i in range(3):
    s, d = urllib_like()
    print(f"  #{i}: {s} len={len(d)}")

print("--- D. 同一 keep-alive 连接连续 3 次请求 ---")
c = http.client.HTTPConnection("127.0.0.1", 8899, timeout=20)
for i in range(3):
    try:
        c.request("GET", "/api/device?api_key=" + KEY,
                  headers={"Accept": "application/json", "Connection": "keep-alive"})
        r = c.getresponse()
        d = r.read()
        print(f"  #{i}: {r.status} len={len(d)}")
    except Exception as e:
        print(f"  #{i}: EXC {e!r}")
        c = http.client.HTTPConnection("127.0.0.1", 8899, timeout=20)
c.close()

print("--- E. 服务端进程状态 ---")
time.sleep(0.5)
print("  poll:", proc.poll(), "(None = 仍在运行)")

proc.terminate()
try:
    proc.wait(timeout=10)
except subprocess.TimeoutExpired:
    proc.kill()
fo.close()
fe.close()

print("--- F. 服务器日志中异常 ---")
txt = ERRL.read_text(encoding="utf-8", errors="replace")
bad = [ln for ln in txt.splitlines() if "Fatal" in ln or "Uncaught" in ln or "Warning:" in ln]
print("\n".join(bad[-20:]) or "  (无)")
