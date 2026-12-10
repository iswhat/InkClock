import pathlib

p = pathlib.Path(__file__).resolve().parent.parent / "webserver_php" / "src" / "Utils" / "Database.php"
raw = p.read_bytes()
s = raw.decode("utf-8", errors="surrogateescape")

marker = (
    "    /**\r\n"
    "     * 获取最后插入的行 ID\r\n"
    "     * @return int 最后插入的行 ID\r\n"
    "     */\r\n"
    "    public function lastInsertId() {\r\n"
    "        return $this->db ? $this->db->lastInsertRowID() : 0;\r\n"
    "    }\r\n"
)
if s.count(marker) != 1:
    marker = marker.replace("\r\n", "\n")
assert s.count(marker) == 1, f"marker count={s.count(marker)}"

nl = "\r\n" if "\r\n" in marker else "\n"
repl = nl.join([
    "    /**",
    "     * 获取最后插入的行 ID（安全访问版本）",
    "     * NOTE(env-fix): 原文件中 lastInsertId() 在此处重复声明，触发",
    "     *   Fatal error: Cannot redeclare InkClock\\Utils\\Database::lastInsertId()",
    "     *   已将本重复方法改名，请勿再改回 lastInsertId。",
    "     */",
    "    public function lastInsertIdSafe() {",
    "        return $this->db ? $this->db->lastInsertRowID() : 0;",
    "    }",
    "",
])
s = s.replace(marker, repl)
p.write_bytes(s.encode("utf-8", errors="surrogateescape"))
print("patched ok")
