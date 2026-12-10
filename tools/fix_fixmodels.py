import pathlib

p = pathlib.Path(__file__).resolve().parent.parent / "webserver_php" / "src" / "Database" / "fix_models.php"
s = p.read_bytes().decode("utf-8", errors="surrogateescape")
orig = s

s = s.replace(
    'if (strpos((string)$method->invoke($this->db->prepare) !== false) {',
    'if (strpos((string)$method->getName(), \'prepare\') !== false) {'
)
s = s.replace(
    'echo "Fixing $className::$method->getName() . "()\\n";',
    'echo "Fixing $className::" . $method->getName() . "()\\n";'
)
s = s.replace(
    'echo "  Needs fix in $className::$method->getName() . "()\\n";',
    'echo "  Needs fix in $className::" . $method->getName() . "()\\n";'
)
# 该脚本只是维护性辅助脚本，不参与运行时；除语法外不再改动逻辑

assert s != orig, "no replacement applied"
p.write_bytes(s.encode("utf-8", errors="surrogateescape"))
print("patched fix_models.php")
