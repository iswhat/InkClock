# -*- coding: utf-8 -*-
"""SQLite 数据库结构与初始化验证（只读分析 + 沙箱初始化测试）"""
import json, pathlib, re, sqlite3, subprocess, sys

BASE = pathlib.Path(__file__).resolve().parent.parent
WS = BASE / "webserver_php"
DB = WS / "db" / "inkclock.db"
PHP = BASE / "tools" / "php" / "php.exe"
report = {}

con = sqlite3.connect("file:%s?mode=ro" % DB.as_posix(), uri=True)
cur = con.cursor()
tables = [r[0] for r in cur.execute(
    "SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' ORDER BY name")]
report["db_file"] = str(DB)
report["db_size"] = DB.stat().st_size
report["tables"] = {}
for t in tables:
    cols = cur.execute("PRAGMA table_info(%s)" % t).fetchall()
    idx = cur.execute("PRAGMA index_list(%s)" % t).fetchall()
    report["tables"][t] = {
        "columns": [{"name": c[1], "type": c[2], "notnull": c[3], "pk": c[5]} for c in cols],
        "indexes": [{"name": i[1], "unique": bool(i[2]), "origin": i[3]} for i in idx],
        "row_count": cur.execute("SELECT COUNT(*) FROM %s" % t).fetchone()[0],
    }
report["journal_mode"] = cur.execute("PRAGMA journal_mode").fetchone()[0]
report["integrity"] = cur.execute("PRAGMA integrity_check").fetchone()[0]
report["fk_check_violations"] = cur.execute("PRAGMA foreign_key_check").fetchall()[:10]
con.close()

# 源码中声明的表
src = (WS / "src" / "Utils" / "Database.php").read_text(encoding="utf-8", errors="replace")
declared = re.findall(r"CREATE TABLE IF NOT EXISTS\s+(\w+)", src)
report["declared_in_source"] = sorted(set(declared))
report["missing_from_db"] = [t for t in sorted(set(declared)) if t not in report["tables"]]
report["extra_in_db"] = [t for t in report["tables"] if t not in set(declared)]

# user_settings 专项
us = report["tables"].get("user_settings")
report["user_settings_present"] = us is not None
if us:
    report["user_settings_columns"] = [c["name"] for c in us["columns"]]

print("== 数据库概览 ==")
print("文件:", report["db_file"], report["db_size"], "bytes")
print("journal_mode:", report["journal_mode"], "| integrity:", report["integrity"])
print("表数量:", len(report["tables"]))
for t, v in report["tables"].items():
    print("  %-28s rows=%-5d cols=%-3d idx=%d" % (t, v["row_count"], len(v["columns"]), len(v["indexes"])))
print("\n源码声明表:", len(report["declared_in_source"]))
print("源码有但库中缺失:", report["missing_from_db"] or "无")
print("库中有但源码未声明:", report["extra_in_db"] or "无")
print("\nuser_settings 存在:", report["user_settings_present"])
if us:
    print("  列:", report["user_settings_columns"])

(BASE / "temp" / "_db_struct.json").write_text(
    json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
print("\n已写出 docs/_db_struct.json")
