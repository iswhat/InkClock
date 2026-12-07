#ifndef HOST_ARDUINO_STUB_H
#define HOST_ARDUINO_STUB_H

/*
 * 宿主侧 Arduino 桩（仅用于 native 单元测试）
 *
 * 目的：让不依赖硬件外设的纯逻辑模块能在 Windows/Linux 上直接编译运行，
 * 从而在本机应用控制策略下仍能持续验证逻辑正确性。
 *
 * 覆盖范围：只实现被测试模块实际用到的 API（String、整数类型、min/max 等）。
 * 不要在这里加入任何硬件相关实现 —— 那属于仿真器/真机的职责。
 */

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <algorithm>

// 常见 Arduino 类型别名
typedef uint8_t  byte;
typedef uint16_t word;
typedef bool     boolean;

// 字符串类：用 std::string 承载，保持 Arduino String 的常用接口形态
class String {
public:
    std::string s;

    String() {}
    String(const char* v) : s(v ? v : "") {}
    String(const std::string& v) : s(v) {}
    String(char c) : s(1, c) {}
    String(int v) : s(std::to_string(v)) {}
    String(unsigned int v) : s(std::to_string(v)) {}
    String(long v) : s(std::to_string(v)) {}
    String(unsigned long v) : s(std::to_string(v)) {}
    String(float v) : s(std::to_string(v)) {}
    String(double v) : s(std::to_string(v)) {}

    unsigned int length() const { return static_cast<unsigned int>(s.size()); }
    const char* c_str() const { return s.c_str(); }

    bool operator==(const String& o) const { return s == o.s; }
    bool operator!=(const String& o) const { return s != o.s; }
    bool operator==(const char* o) const { return s == (o ? o : ""); }
    bool operator!=(const char* o) const { return s != (o ? o : ""); }

    String& operator+=(const String& o) { s += o.s; return *this; }
    String& operator+=(const char* o) { if (o) s += o; return *this; }
    String& operator+=(char c) { s += c; return *this; }

    String operator+(const String& o) const { String r(*this); r.s += o.s; return r; }
    String operator+(const char* o) const { String r(*this); if (o) r.s += o; return r; }

    char operator[](unsigned int i) const { return i < s.size() ? s[i] : '\0'; }

    int toInt() const { return std::atoi(s.c_str()); }
    float toFloat() const { return static_cast<float>(std::atof(s.c_str())); }

    bool startsWith(const String& p) const {
        return s.rfind(p.s, 0) == 0;
    }
    bool endsWith(const String& p) const {
        if (p.s.size() > s.size()) return false;
        return s.compare(s.size() - p.s.size(), p.s.size(), p.s) == 0;
    }
    int indexOf(char c) const {
        size_t p = s.find(c);
        return p == std::string::npos ? -1 : static_cast<int>(p);
    }
    String substring(unsigned int from) const {
        if (from >= s.size()) return String();
        return String(s.substr(from));
    }
    String substring(unsigned int from, unsigned int to) const {
        if (from >= s.size() || to <= from) return String();
        return String(s.substr(from, to - from));
    }
};

inline String operator+(const char* a, const String& b) {
    String r(a);
    r.s += b.s;
    return r;
}

#ifndef constrain
#define constrain(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#endif

#ifndef ARDUINO
#define ARDUINO 0
#endif

// 简单的串口输出桩：测试里用 printf 观察
struct HostSerialStub {
    void begin(unsigned long) {}
    void print(const char* v) { std::printf("%s", v ? v : ""); }
    void print(const String& v) { std::printf("%s", v.c_str()); }
    void println(const char* v = "") { std::printf("%s\n", v ? v : ""); }
    void println(const String& v) { std::printf("%s\n", v.c_str()); }
    void printf(const char* fmt, ...) {}
};
extern HostSerialStub Serial;

// 时间相关：Windows 上用 _mkgmtime 等价物，标准库的 mktime 已是本地时区，
// 但纯计算月份天数/星期几时差别不影响结果，故直接用标准库。

#endif // HOST_ARDUINO_STUB_H
