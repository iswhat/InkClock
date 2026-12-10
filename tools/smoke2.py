# -*- coding: utf-8 -*-
import json, pathlib, re, sqlite3, urllib.request, urllib.error

BASE = "http://127.0.0.1:8899"
ROOT = pathlib.Path(__file__).resolve().parent.parent
DB = ROOT / "webserver_php" / "db" / "inkclock.db"
results = []


def call(method, path, body=None, headers=None, note=""):
    url = BASE + path
    data = None
    h = {"Accept": "application/json", "User-Agent": "InkClock-EnvProbe/1.0"}
    if body is not None:
        data = json.dumps(body).encode()
        h["Content-Type"] = "application/json"
    if headers:
        h.update(headers)
    req = urllib.request.Request(url, data=data, headers=h, method=method)
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            code, raw, rh = r.status, r.read().decode("utf-8", "replace"), dict(r.headers)
    except urllib.error.HTTPError as e:
        code, raw, rh = e.code, e.read().decode("utf-8", "replace"), dict(e.headers)
    except Exception as e:
        code, raw, rh = -1, f"TRANSPORT ERROR: {e!r}", {}
    rec = {"note": note, "method": method, "path": path, "status": code,
           "content_type": rh.get("Content-Type", ""),
           "headers": {k: v for k, v in rh.items() if k.lower() in
                       ("server", "x-powered-by", "x-api-version", "content-type")},
           "body": raw[:6000]}
    results.append(rec)
    print(f"[{code}] {method} {path}  {note}")
    print("      " + raw[:400].replace("\n", " ")[:400])
    return rec


def db_api_key():
    try:
        con = sqlite3.connect(f"file:{DB}?mode=ro", uri=True)
        cur = con.cursor()
        for t in ("users", "devices", "api_keys"):
            try:
                cols = [c[1] for c in cur.execute(f"PRAGMA table_info({t})")]
                if "api_key" in cols:
                    row = cur.execute(
                        f"SELECT api_key FROM {t} WHERE api_key IS NOT NULL AND api_key<>'' LIMIT 1").fetchone()
                    if row:
                        con.close()
                        return row[0], t
            except sqlite3.Error:
                continue
        con.close()
    except Exception as e:
        print("db lookup failed:", e)
    return None, None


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
print(f"\nC. 带 api_key（取自 {keytable}）")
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

summary = {"total": len(results), "codes": {},
           "server_errors": [r for r in results if r["status"] >= 500],
           "unreachable": [r for r in results if r["status"] == -1],
           "results": results}
for r in results:
    summary["codes"][str(r["status"])] = summary["codes"].get(str(r["status"]), 0) + 1

(ROOT / "temp" / "_smoke_raw.json").write_text(
    json.dumps(summary, indent=2, ensure_ascii=False), encoding="utf-8")
print("\n" + "=" * 72)
print("状态码分布:", summary["codes"])
print("5xx:", len(summary["server_errors"]))
