# -*- coding: utf-8 -*-
"""启动 PHP 内置服务器 -> 立即执行全部 HTTP 冒烟测试 -> 收集日志 -> 关闭服务器"""
import json, pathlib, sqlite3, subprocess, sys, time, urllib.request, urllib.error

BASE_DIR = pathlib.Path(__file__).resolve().parent.parent
PHP = BASE_DIR / "tools" / "php" / "php.exe"
WS = BASE_DIR / "webserver_php"
DB = WS / "db" / "inkclock.db"
ROOT_URL = "http://127.0.0.1:8899"
OUT_LOG = BASE_DIR / "tools" / "php_server.out.log"
ERR_LOG = BASE_DIR / "tools" / "php_server.err.log"

results = []


def call(method, path, body=None, headers=None, note=""):
    data = None
    h = {"Accept": "application/json", "User-Agent": "InkClock-EnvProbe/1.0"}
    if body is not None:
        data = json.dumps(body).encode()
        h["Content-Type"] = "application/json"
    if headers:
        h.update(headers)
    req = urllib.request.Request(ROOT_URL + path, data=data, headers=h, method=method)
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            code, raw, rh = r.status, r.read().decode("utf-8", "replace"), dict(r.headers)
    except urllib.error.HTTPError as e:
        code, raw, rh = e.code, e.read().decode("utf-8", "replace"), dict(e.headers)
    except Exception as e:
        code, raw, rh = -1, f"TRANSPORT ERROR: {e!r}", {}
    rec = {"note": note, "method": method, "path": path, "status": code,
           "headers": {k.lower(): v for k, v in rh.items() if k.lower() in
                       ("server", "x-powered-by", "x-api-version", "content-type")},
           "body": raw[:6000]}
    results.append(rec)
    print(f"[{code}] {method} {path}  {note}")
    print("      " + raw[:350].replace("\n", " ")[:350])
    return rec


def db_api_key():
    try:
        con = sqlite3.connect("file:%s?mode=ro" % DB.as_posix(), uri=True)
        cur = con.cursor()
        for t in ("users", "devices", "api_keys"):
            try:
                cols = [c[1] for c in cur.execute("PRAGMA table_info(%s)" % t)]
                if "api_key" in cols:
                    row = cur.execute("SELECT api_key FROM %s WHERE api_key IS NOT NULL AND api_key<>'' LIMIT 1" % t).fetchone()
                    if row:
                        con.close()
                        return row[0], t
            except sqlite3.Error:
                continue
        con.close()
    except Exception as e:
        print("db lookup failed:", e)
    return None, None


fo = open(OUT_LOG, "wb")
fe = open(ERR_LOG, "wb")
proc = subprocess.Popen([str(PHP), "-S", "127.0.0.1:8899", "-t", "public", "public/router.php"],
                        cwd=str(WS), stdout=fo, stderr=fe, stdin=subprocess.DEVNULL)
(BASE_DIR / "tools" / "php_server.pid").write_text(str(proc.pid))
print("server pid =", proc.pid)

ready = False
for _ in range(40):
    time.sleep(0.25)
    try:
        urllib.request.urlopen(ROOT_URL + "/api/health", timeout=2).read()
        ready = True
        break
    except urllib.error.HTTPError:
        ready = True
        break
    except Exception:
        continue
print("ready:", ready, "poll:", proc.poll())
if proc.poll() is not None:
    print("server died early; stderr:")
    fe.flush()
    print(ERR_LOG.read_text(encoding="utf-8", errors="replace")[-3000:])
    sys.exit(2)

try:
    print("=" * 72)
    print("A. 公开探活")
    call("GET", "/api/health", note="HealthController@check")
    call("GET", "/health", note="路由别名 /health")

    print("\nB. 任务指定接口")
    call("GET", "/api/system/health", note="任务要求路径")
    call("GET", "/api/system/version", note="任务要求路径")
    call("GET", "/api/system/info", note="实际存在的 system 接口")
    call("POST", "/api/user/login", body={"username": "nobody_env", "password": "wrong-pass"},
         note="错误凭据，期望 401 而非 500")
    call("GET", "/api/device", note="无 api_key，期望 401")

    key, keytable = db_api_key()
    print("\nC. 带 api_key（取自 %s）" % keytable)
    if key:
        call("GET", "/api/device", headers={"X-API-Key": key}, note="X-API-Key 头")
        call("GET", "/api/device", headers={"Authorization": "Bearer " + key}, note="Authorization Bearer")
        call("GET", "/api/device?api_key=" + key, note="query 传参")

    print("\nD. 其他核心接口")
    for p in ["/api/firmware", "/api/user/settings", "/api/system/settings",
              "/api/monitoring/status", "/api/user/info", "/api/nonexistent-route"]:
        call("GET", p, note="探测")

    print("\nE. 静态资源")
    call("GET", "/index.html", note="首页")
    call("GET", "/login.html", note="登录页")
finally:
    time.sleep(0.5)
    proc.terminate()
    try:
        proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        proc.kill()
    fo.close()
    fe.close()

summary = {"total": len(results), "codes": {},
           "server_errors": [r for r in results if r["status"] >= 500],
           "unreachable": [r for r in results if r["status"] == -1],
           "results": results}
for r in results:
    summary["codes"][str(r["status"])] = summary["codes"].get(str(r["status"]), 0) + 1
(BASE_DIR / "temp" / "_smoke_raw.json").write_text(
    json.dumps(summary, indent=2, ensure_ascii=False), encoding="utf-8")
print("\n" + "=" * 72)
print("状态码分布:", summary["codes"], " 5xx:", len(summary["server_errors"]))
