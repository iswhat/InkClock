# -*- coding: utf-8 -*-
"""定位 500 错误：直接从响应体/服务器 stderr 抓取 PHP 堆栈"""
import json, pathlib, subprocess, time, urllib.request, urllib.error

BASE_DIR = pathlib.Path(__file__).resolve().parent.parent
PHP = BASE_DIR / "tools" / "php" / "php.exe"
WS = BASE_DIR / "webserver_php"
URL = "http://127.0.0.1:8899"
ERR_LOG = BASE_DIR / "tools" / "php_server.err.log"

fo = open(BASE_DIR / "tools" / "php_server.out.log", "wb")
fe = open(ERR_LOG, "wb")
proc = subprocess.Popen([str(PHP), "-d", "display_errors=1", "-d", "log_errors=1",
                         "-S", "127.0.0.1:8899", "-t", "public", "public/router.php"],
                        cwd=str(WS), stdout=fo, stderr=fe, stdin=subprocess.DEVNULL)
for _ in range(40):
    time.sleep(0.25)
    try:
        urllib.request.urlopen(URL + "/index.html", timeout=2).read()
        break
    except Exception:
        continue


def post(path, body, headers=None):
    h = {"Content-Type": "application/json", "Accept": "application/json"}
    h.update(headers or {})
    req = urllib.request.Request(URL + path, data=json.dumps(body).encode(), headers=h, method="POST")
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            return r.status, r.read().decode("utf-8", "replace"), dict(r.headers)
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode("utf-8", "replace"), dict(e.headers)
    except Exception as e:
        return -1, repr(e), {}


def get(path, headers=None):
    h = {"Accept": "application/json"}
    h.update(headers or {})
    req = urllib.request.Request(URL + path, headers=h, method="GET")
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            return r.status, r.read().decode("utf-8", "replace"), dict(r.headers)
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode("utf-8", "replace"), dict(e.headers)
    except Exception as e:
        return -1, repr(e), {}


print("### 1) POST /api/user/login 错误凭据")
c, b, h = post("/api/user/login", {"username": "nobody_env", "password": "wrong-pass"})
print("status =", c, "| content-length =", h.get("Content-Length"), "| type =", h.get("Content-Type"))
print("body repr:", repr(b[:1500]))

KEY = "0a1857e6117f11d2d4312443e18bdadae70aa1d5acbb3e73f6e610118aad2dfc"
print("\n### 2) GET /api/device 带 api_key（3 种传递方式）")
for label, hdrs, p in [("X-API-Key", {"X-API-Key": KEY}, "/api/device"),
                       ("Bearer", {"Authorization": "Bearer " + KEY}, "/api/device"),
                       ("query", {}, "/api/device?api_key=" + KEY)]:
    c, b, h = get(p, hdrs)
    print(f"-- {label}: status={c} len={h.get('Content-Length')} body={repr(b[:600])}")

time.sleep(1)
proc.terminate()
try:
    proc.wait(timeout=10)
except subprocess.TimeoutExpired:
    proc.kill()
fo.close()
fe.close()

print("\n### 3) 服务器 stderr 中的 PHP 错误/堆栈")
txt = ERR_LOG.read_text(encoding="utf-8", errors="replace")
keep = [ln for ln in txt.splitlines() if any(k in ln for k in ("Fatal", "Stack trace", "#", "Warning:", "Error:", "Uncaught"))]
print("\n".join(keep[-80:]) or "(stderr 无 PHP 错误)")
