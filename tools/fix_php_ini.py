import re, pathlib

# 路径按脚本自身位置推断（本文件在 tools/ 下）
TOOLS = pathlib.Path(__file__).resolve().parent
ini = TOOLS / "php" / "php.ini"
src = ini.read_text(encoding="utf-8", errors="replace")
lines = src.splitlines()

WANT = {"sqlite3", "pdo_sqlite", "mbstring", "openssl", "curl", "fileinfo",
        "gd", "zip", "intl", "exif", "openssl"}
out = []
extdir_done = False
for ln in lines:
    s = ln.strip()
    if s.startswith(";extension_dir ="):
        out.append('extension_dir = "ext"')
        extdir_done = True
        continue
    m = re.match(r"^;\s*(extension|zend_extension)\s*=\s*([A-Za-z0-9_]+)\s*$", s)
    if m and m.group(2).lower() in WANT:
        out.append(f"{m.group(1)}={m.group(2)}")
        continue
    out.append(ln)

if not extdir_done:
    out.insert(0, 'extension_dir = "ext"')

out += [
    "",
    "[InkClock]",
    "date.timezone = Asia/Shanghai",
    "memory_limit = 512M",
    "display_errors = On",
    "display_startup_errors = On",
    "error_reporting = E_ALL",
    "log_errors = On",
    # error_log 用相对路径：php.ini 里的相对路径相对 PHP 的工作目录，
    # 写死绝对路径会让整份配置换个 clone 位置就失效。
    'error_log = "php_errors.log"',
    "upload_max_filesize = 32M",
    "post_max_size = 32M",
]
ini.write_text("\n".join(out) + "\n", encoding="ascii", errors="replace")
print("php.ini patched, lines:", len(out))
