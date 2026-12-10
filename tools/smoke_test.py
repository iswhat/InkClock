# -*- coding: utf-8 -*-
"""InkClock API 冒烟测试：真实 HTTP 请求 + 状态码 + 响应体记录"""
import json, pathlib, re, sqlite3, sys, urllib.request, urllib.error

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
            code, raw = r.status, r.read().decode("utf-8", "replace")
            rh = dict(r.headers)
    except urllib.error.HTTPError as e:
        code, raw = e.code, e.read().decode("utf-8", "replace")
        rh = dict(e.headers)
    except Exception as e:
        code, raw, rh = -1, f"TRANSPORT ERROR: {e!r}", {}
    rec = {"note": note, "method": method, "path": path, "status": code,
           "content_type": rh.get("Content-Type", ""), "body": raw[:4000]}
    results.append(rec)
    print(f"[{code}] {method} {path}  {note}")
    print("      " + raw[:500].replace("\n", " ")[:500])
    return rec


# 1. 无 api_key 的 API_KEY 表（用于带 key 的请求）
def db_api_key():
    try:
        con = sqlite3.connect(f"file:{DB}?mode=ro", uri=True)
        cur = con.cursor()
        for t in ("users", "devices", "api_keys"):
            try:
                cols = [c[1] for c in cur.execute(f"PRAGMA table_info({t})")]
                if "api_key" in cols:
                    row = cur.execute(f"SELECT api_key FROM {t} WHERE api_key IS NOT NULL AND api_key<>'' LIMIT 1").fetchone()
                    if row:
                        return row[0], t
            except sqlite3.Error:
                continue
        con.close()
    except Exception as e:
        print("db api_key lookup failed:", e)
    return None, None


print("=" * 72)
print("A. 公开探活")
call("GET", "/api/health", note="HealthController@check")
call("GET", "/health", note="别名 /health")

print("\nB. 任务指定接口")
call("GET", "/api/system/health", note="任务要求（可能不存在）")
call("GET", "/api/system/version", note="任务要求（可能不存在）")
call("GET", "/api/system/info", note="真实存在的 system 接口")
call("POST", "/api/user/login", body={"username": "nobody_env", "password": "wrong-pass"}, note="错误凭据，期望 401")
call("GET", "/api/device", note="无 api_key，期望 401")

key, keytable = db_api_key()
print(f"\nC. 带 api_key 请求（来源表: {keytable}）")
if key:
    call("GET", "/api/device", headers={"X-API-Key": key}, note="X-API-Key 头")
    call("GET", "/api/device", headers={"Authorization": f"Bearer {key}"}, note="Bearer 头")
    call("GET", "/api/device?api_key=" + key, note="query api_key")
else:
    print("  (数据库中未找到 api_key，跳过)")

print("\nD. 其他核心读接口（无凭据）")
for p in ["/api/firmware", "/api/user/settings", "/api/system/settings",
          "/api/monitoring/status", "/api/user/info", "/api/nonexistent-route"]:
    call("GET", p, note="探测")

print("\nE. 静态资源")
call("GET", "/index.html", note="首页静态文件")
call("GET", "/login.html", note="登录页")

# 汇总
summary = {"total": len(results),
           "codes": {},
           "server_errors": [r for r in results if r["status"] == 500],
           "results": results}
for r in results:
    summary["codes"][str(r["status"])] = summary["codes"].get(str(r["status"]), 0) + 1

out = ROOT / "temp" / "_smoke_raw.json"
out.write_text(json.dumps(summary, indent=2, ensure_ascii=False), encoding="utf-8")
print("\n" + "=" * 72)
print("状态码分布:", summary["codes"])
print("500 数量:", len(summary["server_errors"]), "-> 详见", out)
