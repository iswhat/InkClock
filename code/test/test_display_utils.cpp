/*
 * DisplayUtils 单元测试（宿主侧）
 *
 * 覆盖：padStart 补零、月末天数（含闰年规则）、每月首日星期计算。
 */

#include <Arduino.h>
#include <cstdio>
#include <cstring>
#include "application/display/utils/display_utils.h"

// 桩对象的定义
HostSerialStub Serial;

static int g_total = 0;
static int g_failed = 0;

static void check_eq_int(const char* name, int actual, int expected) {
    g_total++;
    if (actual != expected) {
        g_failed++;
        std::printf("  FAIL %s: expected %d, got %d\n", name, expected, actual);
    }
}

static void check_eq_str(const char* name, const String& actual, const char* expected) {
    g_total++;
    if (actual != expected) {
        g_failed++;
        std::printf("  FAIL %s: expected \"%s\", got \"%s\"\n",
                    name, expected, actual.c_str());
    }
}

static void test_pad_start() {
    std::printf("[padStart]\n");

    // 需要补零
    check_eq_str("9 -> 09", DisplayUtils::padStart("9", 2, '0'), "09");
    check_eq_str("5 -> 0005", DisplayUtils::padStart("5", 4, '0'), "0005");
    check_eq_str("0 -> 00", DisplayUtils::padStart("0", 2, '0'), "00");

    // 已足够长：原样返回
    check_eq_str("1234@2", DisplayUtils::padStart("1234", 2, '0'), "1234");
    check_eq_str("1234@4", DisplayUtils::padStart("1234", 4, '0'), "1234");

    // 空串
    check_eq_str("empty@3", DisplayUtils::padStart("", 3, '0'), "000");

    // 其他填充字符
    check_eq_str("7->*7", DisplayUtils::padStart("7", 2, '*'), "*7");
}

static void test_days_in_month() {
    std::printf("[getDaysInMonth]\n");

    // 常规月份
    check_eq_int("2026-01", DisplayUtils::getDaysInMonth(2026, 1), 31);
    check_eq_int("2026-03", DisplayUtils::getDaysInMonth(2026, 3), 31);
    check_eq_int("2026-04", DisplayUtils::getDaysInMonth(2026, 4), 30);
    check_eq_int("2026-06", DisplayUtils::getDaysInMonth(2026, 6), 30);
    check_eq_int("2026-09", DisplayUtils::getDaysInMonth(2026, 9), 30);
    check_eq_int("2026-11", DisplayUtils::getDaysInMonth(2026, 11), 30);
    check_eq_int("2026-12", DisplayUtils::getDaysInMonth(2026, 12), 31);

    // 闰年规则
    check_eq_int("2024-02 leap(div4)",  DisplayUtils::getDaysInMonth(2024, 2), 29);
    check_eq_int("2026-02 common",     DisplayUtils::getDaysInMonth(2026, 2), 28);
    check_eq_int("1900-02 (div100)",   DisplayUtils::getDaysInMonth(1900, 2), 28);
    check_eq_int("2000-02 (div400)",   DisplayUtils::getDaysInMonth(2000, 2), 29);
    check_eq_int("2100-02 (div100)",   DisplayUtils::getDaysInMonth(2100, 2), 28);
}

static void test_first_weekday() {
    std::printf("[getFirstWeekdayOfMonth]\n");

    // 已知事实（tm_wday: 0=周日 .. 6=周六）
    // 2026-01-01 是周四
    check_eq_int("2026-01 -> Thu(4)", DisplayUtils::getFirstWeekdayOfMonth(2026, 1), 4);
    // 2024-01-01 是周一
    check_eq_int("2024-01 -> Mon(1)", DisplayUtils::getFirstWeekdayOfMonth(2024, 1), 1);
    // 2000-01-01 是周六
    check_eq_int("2000-01 -> Sat(6)", DisplayUtils::getFirstWeekdayOfMonth(2000, 1), 6);
    // 2026-12-01 是周二
    check_eq_int("2026-12 -> Tue(2)", DisplayUtils::getFirstWeekdayOfMonth(2026, 12), 2);

    // 结果必须在合法区间
    for (int y = 2020; y <= 2030; y++) {
        for (int m = 1; m <= 12; m++) {
            int w = DisplayUtils::getFirstWeekdayOfMonth(y, m);
            g_total++;
            if (w < 0 || w > 6) {
                g_failed++;
                std::printf("  FAIL weekday range %d-%02d: got %d\n", y, m, w);
            }
        }
    }
}

int main() {
    std::printf("=== DisplayUtils host tests ===\n\n");

    test_pad_start();
    test_days_in_month();
    test_first_weekday();

    std::printf("\n--------------------------------\n");
    std::printf("total=%d  failed=%d\n", g_total, g_failed);

    return g_failed == 0 ? 0 : 1;
}
