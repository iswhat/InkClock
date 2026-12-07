import subprocess, sys, pathlib, json, re

PHP = r"E:\QwenPaw Documents\InkClock\tools\php\php.exe"
ROOT = pathlib.Path(r"E:\QwenPaw Documents\InkClock\webserver")

files = sorted(p for p in ROOT.rglob("*.php") if p.is_file())
ok, fails = [], []
print(f"scanning {len(files)} php files\n")

for f in files:
    r = subprocess.run([PHP, "-n", "-d", "display_errors=1", "-d", "error_reporting=E_ALL", "-l", str(f)],
                       capture_output=True, text=True, encoding="utf-8", errors="replace")
    out = (r.stdout or "") + (r.stderr or "")
    if r.returncode == 0 and "No syntax errors detected" in out:
        ok.append(str(f.relative_to(ROOT)))
    else:
        fails.append({"file": str(f.relative_to(ROOT)), "rc": r.returncode, "output": out.strip()})

print(f"PASS: {len(ok)}   FAIL: {len(fails)}\n")
for x in fails:
    print("=" * 70)
    print("FAILED:", x["file"], "(exit", x["rc"], ")")
    print(x["output"])

pathlib.Path(r"E:\QwenPaw Documents\InkClock\docs\_lint_raw.json").write_text(
    json.dumps({"total": len(files), "pass": ok, "fail": fails}, indent=2, ensure_ascii=False), encoding="utf-8")
