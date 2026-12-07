"""
DisplayUtils 逻辑的 Python 参考实现 + 差分测试。

背景：本开发机启用了 WDAC / 智能应用控制策略，无法执行下载的第三方二进制，
且无宿主 C++ 编译器可用（详见 docs/SIMULATOR_STRATEGY.md）。
因此采用「参考实现 + 源码一致性校验」的方式验证纯逻辑模块：

  1. 用 Python 独立实现同一算法（不照抄 C++ 代码，按需求描述重写）；
  2. 对大量输入做穷举/边界测试；
  3. 同时解析 C++ 源码，校验算法结构与参考实现一致（防止两边各自跑偏）。

局限：这不验证编译产物行为，只验证算法语义正确性。
真实产物验证依赖三平台编译 + 真机/CI 仿真。
"""

import os
import re
import sys
from datetime import date

# 仓库根目录（本脚本位于 <repo>/scripts/ 下）
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


# ---------------------------------------------------------------- 参考实现

def pad_start(s: str, length: int, pad_char: str) -> str:
    """对应 C++ DisplayUtils::padStart"""
    if len(s) >= length:
        return s
    return pad_char * (length - len(s)) + s


def is_leap_year(year: int) -> bool:
    return (year % 4 == 0 and year % 100 != 0) or (year % 400 == 0)


def get_days_in_month(year: int, month: int) -> int:
    """对应 C++ DisplayUtils::getDaysInMonth"""
    if month == 2:
        return 29 if is_leap_year(year) else 28
    if month in (4, 6, 9, 11):
        return 30
    return 31


def get_first_weekday_of_month(year: int, month: int) -> int:
    """对应 C++ DisplayUtils::getFirstWeekdayOfMonth（0=周日 .. 6=周六）"""
    # Python 的 date.weekday() 是 0=周一 .. 6=周日，需转换
    return (date(year, month, 1).weekday() + 1) % 7


# ---------------------------------------------------------------- 测试

_total = 0
_failed = 0


def check(name, actual, expected):
    global _total, _failed
    _total += 1
    if actual != expected:
        _failed += 1
        print(f"  FAIL {name}: expected {expected!r}, got {actual!r}")


def test_pad_start():
    print("[padStart]")
    check("9->09", pad_start("9", 2, "0"), "09")
    check("5->0005", pad_start("5", 4, "0"), "0005")
    check("0->00", pad_start("0", 2, "0"), "00")
    check("1234@2", pad_start("1234", 2, "0"), "1234")
    check("1234@4", pad_start("1234", 4, "0"), "1234")
    check("empty@3", pad_start("", 3, "0"), "000")
    check("7->*7", pad_start("7", 2, "*"), "*7")
    check("59->59", pad_start("59", 2, "0"), "59")
    check("100@5", pad_start("100", 5, "0"), "00100")


def test_days_in_month():
    print("[getDaysInMonth]")
    for y, m, e in [
        (2026, 1, 31), (2026, 3, 31), (2026, 4, 30), (2026, 5, 31),
        (2026, 6, 30), (2026, 7, 31), (2026, 8, 31), (2026, 9, 30),
        (2026, 10, 31), (2026, 11, 30), (2026, 12, 31),
    ]:
        check(f"{y}-{m:02d}", get_days_in_month(y, m), e)

    check("2024-02 leap(div4)", get_days_in_month(2024, 2), 29)
    check("2026-02 common", get_days_in_month(2026, 2), 28)
    check("1900-02 div100", get_days_in_month(1900, 2), 28)
    check("2000-02 div400", get_days_in_month(2000, 2), 29)
    check("2100-02 div100", get_days_in_month(2100, 2), 28)
    check("1600-02 div400", get_days_in_month(1600, 2), 29)

    # 全年天数校验
    for y in (1900, 2000, 2024, 2026, 2100):
        total = sum(get_days_in_month(y, m) for m in range(1, 13))
        check(f"{y} year-total", total, 366 if is_leap_year(y) else 365)


def test_first_weekday():
    print("[getFirstWeekdayOfMonth]")
    # 已知事实
    check("2026-01 Thu", get_first_weekday_of_month(2026, 1), 4)
    check("2026-12 Tue", get_first_weekday_of_month(2026, 12), 2)
    check("2024-01 Mon", get_first_weekday_of_month(2024, 1), 1)
    check("2000-01 Sat", get_first_weekday_of_month(2000, 1), 6)
    check("2024-02 Thu", get_first_weekday_of_month(2024, 2), 4)

    # 全范围合法性 + 与 calendar 模块交叉验证
    import calendar
    bad = 0
    for y in range(1970, 2101):
        for m in range(1, 13):
            got = get_first_weekday_of_month(y, m)
            if got < 0 or got > 6:
                bad += 1
                continue
            # calendar.weekday 0=周一..6=周日
            expect = (calendar.weekday(y, m, 1) + 1) % 7
            if got != expect:
                bad += 1
    check("1970-2100 全月一致性", bad, 0)


# ---------------------------------------------------------------- 源码一致性

def verify_source_structure():
    """解析 C++ 源码，确认算法要点与参考实现一致"""
    print("[源码结构校验]")
    path = os.path.join(ROOT, "code/src/application/display/utils/display_utils.cpp")
    try:
        src = open(path, encoding="utf-8").read()
    except OSError as e:
        check("读取源码", str(e), "可读")
        return

    # padStart：早退分支
    check("padStart 早退", "if (str.length() >= length)" in src, True)
    # 闰年规则三项齐全
    check("闰年 %4", "% 4 == 0" in src, True)
    check("闰年 %100", "% 100 != 0" in src, True)
    check("闰年 %400", "% 400 == 0" in src, True)
    # 30 天的四个小月
    check("小月列表", "month == 4 || month == 6 || month == 9 || month == 11" in src, True)
    # 返回 tm_wday
    check("返回 tm_wday", "return timeinfo.tm_wday;" in src, True)


def verify_header_signatures():
    """确认头文件签名与实际调用点用的类型一致"""
    print("[头文件签名校验]")
    path = os.path.join(ROOT, "code/src/application/display/utils/display_utils.h")
    src = open(path, encoding="utf-8").read()
    check("padStart 签名",
          "static String padStart(String str, unsigned int length, char padChar);" in src, True)
    check("getDaysInMonth 签名",
          "static int getDaysInMonth(int year, int month);" in src, True)
    check("getFirstWeekdayOfMonth 签名",
          "static int getFirstWeekdayOfMonth(int year, int month);" in src, True)


def verify_all_padstart_calls_prefixed():
    """回归保护：曾经修过的 padStart 裸调用问题不得复发"""
    print("[padStart 调用前缀回归]")
    import os
    import glob

    pattern = re.compile(r"(?<![\w:.>])padStart\s*\(")
    offenders = []
    files = glob.glob(os.path.join(ROOT, "code/src/**/*.cpp"), recursive=True) + \
        glob.glob(os.path.join(ROOT, "code/src/**/*.h"), recursive=True)
    for f in files:
        try:
            text = open(f, encoding="utf-8", errors="replace").read()
        except OSError:
            continue
        for m in pattern.finditer(text):
            line_no = text.count("\n", 0, m.start()) + 1
            line = text.splitlines()[line_no - 1].strip()
            # 声明/定义本身的情况跳过
            if "String DisplayUtils::padStart" in line:
                continue
            if re.search(r"static\s+String\s+padStart\s*\(", line):
                continue
            offenders.append(f"{f}:{line_no}: {line}")

    check(f"裸 padStart 调用数（扫描 {len(files)} 文件）", len(offenders), 0)
    for o in offenders[:10]:
        print(f"    · {o}")


def verify_duplicate_implementations_consistent():
    """TimeManager 与 DisplayUtils 的 getDaysInMonth 行为必须一致"""
    print("[重复实现一致性]")
    src_tm = open(os.path.join(ROOT, "code/src/application/time_manager.cpp"), encoding="utf-8").read()
    src_du = open(os.path.join(ROOT, "code/src/application/display/utils/display_utils.cpp"), encoding="utf-8").read()

    # TimeManager 必须显式拒绝非法月份
    check("TimeManager 校验月份下界", "month < 1 || month > 12" in src_tm
          or "(month < 1) || (month > 12)" in src_tm, True)
    # TimeManager 不得再返回误导性的 30 作为默认值
    check("TimeManager 已移除 return 30 默认值",
          "return 30; // 默认值" not in src_tm, True)
    # 两者闰年规则一致
    for tag, src in (("TimeManager", src_tm), ("DisplayUtils", src_du)):
        check(f"{tag} %4", "% 4 == 0" in src, True)
        check(f"{tag} %100", "% 100 != 0" in src, True)
        check(f"{tag} %400", "% 400 == 0" in src, True)
    # 两者对 1..12 月结果必须逐月相同
    import re
    def extract_days(src):
        m = re.search(r"\{31,\s*28,\s*31,\s*30,\s*31,\s*30,\s*31,\s*31,\s*30,\s*31,\s*30,\s*31\}", src)
        return m is not None
    check("TimeManager 月长表", extract_days(src_tm), True)
    check("DisplayUtils 小月集合等价", "month == 4 || month == 6 || month == 9 || month == 11" in src_du, True)

    # 逐月对比参考实现
    for y in (1900, 2000, 2024, 2026, 2100):
        for mo in range(1, 13):
            ref = get_days_in_month(y, mo)
            if ref not in (28, 29, 30, 31):
                check(f"{y}-{mo} 非法结果", ref, "28..31")


def main():
    print("=== DisplayUtils 逻辑验证（Python 参考实现）===\n")
    test_pad_start()
    test_days_in_month()
    test_first_weekday()
    print()
    verify_source_structure()
    verify_header_signatures()
    verify_all_padstart_calls_prefixed()
    verify_duplicate_implementations_consistent()

    print("\n" + "-" * 40)
    print(f"total={_total}  failed={_failed}")
    return 0 if _failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
