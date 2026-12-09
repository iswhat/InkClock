#ifndef VIRTUAL_DISPLAY_H
#define VIRTUAL_DISPLAY_H

#include <Arduino.h>
#include <vector>

#include "../peripherals/display_driver.h"

// 虚拟显示驱动：把绘图结果画进一块内存位图，再通过串口导出成 PNG。
//
// 为什么需要它：
//   QEMU 的 esp32 机器没有 SPI 屏模型，Wokwi 又受免费额度限制。
//   但"屏幕内容"本质就是像素，与具体面板无关——只要实现同一套
//   IDisplayDriver 接口，把绘制结果留在内存里，主机侧就能渲染成图片。
//   这样验证的是真正的 display_manager 绘制逻辑：布局对不对、
//   文字有没有重叠、进度条位置是否合理。
//
// 像素格式：2 bit/px 位打包（白 / 黑 / 红 / 灰）。
//   为什么不存 RGB565：
//     400x300 RGB565 = 240,000 字节。ESP32 内部 RAM 可用堆约 300KB，
//     一次连续申请 234KB 会直接 operator new 失败 → 抛 bad_alloc →
//     std::terminate → panic abort。这不是仿真环境的问题，
//     真机上同样会崩——真实 TFT 驱动是流式写屏、根本不做整屏缓冲，
//     恰恰就是因为放不下。
//   2bpp 只占 400*300*2/8 = 30,000 字节，稳妥可用；
//   而且这个调色板正好对应 GDEW042Z15 这类三色墨水屏的真实能力，
//   比 RGB565 更贴近实际显示效果。
//
// 导出时按 1 字节/像素发送调色板索引（数据量大但协议简单），
// 字节缓冲只在发送过程中逐像素展开，不额外占用内存。

class VirtualDisplay : public IDisplayDriver {
public:
  // 一次文字绘制的记录。
  //
  // 为什么不在固件里把字画成点阵：
  //   界面里有大量中文，内嵌 CJK 点阵字库要几百 KB，
  //   Flash 只剩 20% 空间，塞不下；ASCII 5x7 又渲染不了中文。
  //   但"文字内容和坐标"本身很小——把 drawString 的参数记下来，
  //   随帧一起导出，由主机侧用系统字体（微软雅黑）绘制，
  //   就能得到可读的、位置准确的中文界面。
  //   位图负责图形（线框、进度条），文字交给主机叠加。
  struct TextRec {
    int16_t x, y;
    uint8_t size;
    uint16_t color;
    String text;
  };

public:
  // 调色板索引
  enum : uint8_t {
    PAL_WHITE = 0,
    PAL_BLACK = 1,
    PAL_RED   = 2,
    PAL_GRAY  = 3,
  };

  VirtualDisplay()
      : w(0), h(0), initialized(false), frameId(0), dumpRequested(false) {}

  bool init() override {
#if defined(DISPLAY_WIDTH) && defined(DISPLAY_HEIGHT)
    w = DISPLAY_WIDTH;
    h = DISPLAY_HEIGHT;
#else
    w = 400;
    h = 300;
#endif
    // 2bpp 位图：每 4 个像素占 1 字节
    size_t bytes = ((size_t)w * h + 3) / 4;
    buf.assign(bytes, (uint8_t)((PAL_WHITE << 6) | (PAL_WHITE << 4) |
                                (PAL_WHITE << 2) | PAL_WHITE));
    initialized = true;
    Serial.printf("[vdisp] 虚拟显示 %dx%d 就绪（2bpp，%u 字节位图）\n",
                  (int)w, (int)h, (unsigned)bytes);
    return true;
  }

  void clear() override {
    if (!initialized) return;
    texts.clear();
    std::fill(buf.begin(), buf.end(),
              (uint8_t)((PAL_WHITE << 6) | (PAL_WHITE << 4) |
                        (PAL_WHITE << 2) | PAL_WHITE));
  }

  void drawPixel(int16_t x, int16_t y, uint16_t color) override {
    if (!initialized || x < 0 || y < 0 || x >= w || y >= h) return;
    setPixel(x, y, mapColor(color));
  }

  void drawChar(int16_t x, int16_t y, unsigned char c,
                uint16_t color, uint16_t bg, uint8_t size) override {
    // 单字符绘制只铺背景。
    // 字形由主机按 drawString 记录的文字渲染——见 TextRec 的说明。
    // 这里保留这个接口是因为 IDisplayDriver 要求实现它，
    // 而且有些调用方会逐字符画（那种情况下文字无法还原，只能看背景块）。
    if (!initialized) return;
    (void)c; (void)color;
    fillRect(x, y, 6 * size, 8 * size, bg);
  }

  /**
   * @brief 估算字符串的显示列数
   *
   * String::length() 返回的是**字节数**，不是字符数。
   * UTF-8 下一个汉字占 3 字节、一个 emoji 占 4 字节，
   * 直接拿 length() * 6 当宽度会把中文背景块算成实际的 3 倍宽，
   * 铺底时越过面板边界盖住隔壁区域（表现为日历压到时钟上）。
   *
   * 这里按 UTF-8 前导字节统计**字符**数，并让全角字符按 2 列计。
   */
  static int16_t textColumns(const String& text) {
    int16_t cols = 0;
    const size_t n = text.length();
    for (size_t i = 0; i < n;) {
      const unsigned char c = (unsigned char)text[i];
      size_t adv;
      bool wide;
      if (c < 0x80) {
        adv = 1;
        wide = false;              // ASCII 半角
      } else if ((c >> 5) == 0x06) {
        adv = 2;
        wide = true;               // 2 字节，CJK 标点等
      } else if ((c >> 4) == 0x0E) {
        adv = 3;
        wide = true;               // 3 字节，汉字
      } else {
        adv = 4;
        wide = true;               // 4 字节，emoji
      }
      cols += wide ? 2 : 1;
      i += adv;
    }
    return cols;
  }

  void drawString(int16_t x, int16_t y, const String& text,
                  uint16_t color, uint16_t bg, uint8_t size) override {
    if (!initialized) return;

    // 背景铺底，保证旧内容被覆盖。
    // 宽度按**字符列数**算，不是字节数 —— 见 textColumns()。
    fillRect(x, y, (int16_t)(textColumns(text) * 3 * size),
             (int16_t)(8 * size), bg);

#if defined(INKCLOCK_VDISP_DUMP)
    // 记录文本，供主机侧用真实字体渲染
    texts.push_back(TextRec{x, y, size, color, text});
#endif

    (void)color;
  }

  void drawRect(int16_t x, int16_t y, int16_t rw, int16_t rh,
                uint16_t color) override {
    if (rw <= 0 || rh <= 0) return;
    drawLine(x, y, x + rw - 1, y, color);
    drawLine(x, y + rh - 1, x + rw - 1, y + rh - 1, color);
    drawLine(x, y, x, y + rh - 1, color);
    drawLine(x + rw - 1, y, x + rw - 1, y + rh - 1, color);
  }

  void fillRect(int16_t x, int16_t y, int16_t rw, int16_t rh,
                uint16_t color) override {
    if (!initialized || rw <= 0 || rh <= 0) return;
    uint8_t idx = mapColor(color);
    int16_t x1 = max((int16_t)0, x);
    int16_t y1 = max((int16_t)0, y);
    int16_t x2 = min((int16_t)(w - 1), (int16_t)(x + rw - 1));
    int16_t y2 = min((int16_t)(h - 1), (int16_t)(y + rh - 1));
    for (int16_t yy = y1; yy <= y2; yy++) {
      for (int16_t xx = x1; xx <= x2; xx++) {
        setPixel(xx, yy, idx);
      }
    }
  }

  void drawLine(int16_t x1, int16_t y1, int16_t x2, int16_t y2,
                uint16_t color) override {
    uint8_t idx = mapColor(color);
    int16_t dx = abs(x2 - x1), sx = x1 < x2 ? 1 : -1;
    int16_t dy = -abs(y2 - y1), sy = y1 < y2 ? 1 : -1;
    int16_t err = dx + dy;
    while (true) {
      if (x1 >= 0 && y1 >= 0 && x1 < w && y1 < h) setPixel(x1, y1, idx);
      if (x1 == x2 && y1 == y2) break;
      int16_t e2 = 2 * err;
      if (e2 >= dy) { err += dy; x1 += sx; }
      if (e2 <= dx) { err += dx; y1 += sy; }
    }
  }

  void update() override { dumpRequested = true; }
  void update(int16_t x, int16_t y, int16_t rw, int16_t rh) override {
    (void)x; (void)y; (void)rw; (void)rh;
    dumpRequested = true;
  }

  int16_t getWidth() const override { return w; }
  int16_t getHeight() const override { return h; }

  int16_t measureTextWidth(const String& text, uint8_t size) const override {
    // 同上：按字符列数算，中文每字 2 列而不是 3 字节。
    return (int16_t)(textColumns(text) * 3 * size);
  }
  int16_t measureTextHeight(const String& text, uint8_t size) const override {
    return 8 * size;
  }

  void sleep() override {}
  void wakeup() override {}

  // DisplayCategory 目前只有 EINK 一个有效值，TFT 驱动也是复用它
  // （见 tft_display.cpp 的说明）。归到 UNKNOWN 会让 display_manager
  // 直接跳过这个驱动。
  DisplayCategory getDisplayType() const override {
    return DisplayCategory::DISPLAY_CATEGORY_EINK;
  }

  bool matchHardware() override { return true; }

  const char* getName() const override { return "Virtual_Display"; }
  const char* getDeviceId() const override { return "vdisp_mem"; }

  // ---- 帧导出 ----
  //
  // 协议（纯 ASCII 头 + 二进制体）：
  //   VDISP_BEGIN <w> <h> <frame_id>\n
  //   <w*h 字节，每字节一个调色板索引 0..3>
  //   VDISP_END\n
  //
  // 按 1 字节/像素发送是为了协议简单、主机侧不用解位。
  // 数据量比 2bpp 大 4 倍，但 QEMU 的虚拟串口不限波特率，
  // 这点数据量可以忽略。真机不会开启这个导出。
  void pollDump() {
    if (!initialized) return;
    if (!dumpRequested && frameId > 0) return;   // 首帧兜底
    dumpRequested = false;

#if defined(INKCLOCK_VDISP_DUMP)
    frameId++;

    // 导出前先统计非白像素，便于区分两种故障：
    //   - 计数为 0：根本没往缓冲里画（绘制路径没走到）
    //   - 计数 >0 但图还是白的：坐标或颜色映射有问题
    int nonWhite = 0;
    for (int16_t y = 0; y < h; y++) {
      for (int16_t x = 0; x < w; x++) {
        if (getIndex(x, y) != PAL_WHITE) nonWhite++;
      }
    }
    Serial.printf("[vdisp] 导出前统计: 非白像素 %d / %d\n",
                  nonWhite, (int)w * (int)h);

    char header[64];
    int n = snprintf(header, sizeof(header), "VDISP_BEGIN %d %d %u\n",
                     (int)w, (int)h, (unsigned)frameId);
    Serial.write((const uint8_t*)header, n);

    // 文本记录紧跟在头之后、位图之前，用长度前缀避免分隔符歧义：
    //   VDISP_TEXT <x> <y> <size> <color> <len>\n<len 字节 UTF-8>
    //   VDISP_TEXTS_END\n
    for (const auto& t : texts) {
      char th[96];
      int tn = snprintf(th, sizeof(th), "VDISP_TEXT %d %d %d %u %u\n",
                        (int)t.x, (int)t.y, (int)t.size,
                        (unsigned)t.color, (unsigned)t.text.length());
      Serial.write((const uint8_t*)th, tn);
      if (t.text.length() > 0) {
        Serial.write((const uint8_t*)t.text.c_str(), t.text.length());
      }
    }
    const char* txEnd = "VDISP_TEXTS_END\n";
    Serial.write((const uint8_t*)txEnd, strlen(txEnd));

    // 逐像素展开，不额外申请大缓冲
    for (int16_t y = 0; y < h; y++) {
      for (int16_t x = 0; x < w; x++) {
        uint8_t v = getIndex(x, y);
        Serial.write(&v, 1);
      }
    }

    const char* tail = "VDISP_END\n";
    Serial.write((const uint8_t*)tail, strlen(tail));
    Serial.flush();

    // 这一行是 ASCII，出现在数据块之后，主机侧按长度跳过数据即可
    Serial.printf("[vdisp] 已导出帧 #%u (%dx%d)\n",
                  (unsigned)frameId, (int)w, (int)h);

    // 导出完就把文字记录清掉。
    //
    // texts 是"这一帧画了哪些文字"的累加日志，不是常驻历史。
    // 原先从不清空，于是启动画面的两条文字会一直躺在数组里，
    // 后续每次导出都把它们一起发出去，主机侧就画出"启动画面文字
    // 叠在主界面中间"这种本不存在的重影。
    texts.clear();
#endif
  }

private:
  // RGB565 → 调色板索引。
  // display_manager 传进来的是面板色常量（0x0000 黑 / 0xFFFF 白 /
  // 0xF800 红），与 TFT_eSPI、GxEPD2 的取值一致。
  uint8_t mapColor(uint16_t c) const {
    uint8_t r = (c >> 11) & 0x1F;
    uint8_t g = (c >> 5) & 0x3F;
    uint8_t b = c & 0x1F;

    // 纯红：红通道高、绿蓝都很低
    if (r > 16 && g < 20 && b < 12) return PAL_RED;

    // 按亮度判黑白
    uint16_t lum = (uint16_t)(r * 2 + g + b);
    if (lum < 40)  return PAL_BLACK;
    if (lum > 100) return PAL_WHITE;
    return PAL_GRAY;
  }

  inline uint8_t getIndex(int16_t x, int16_t y) const {
    size_t p = (size_t)y * w + x;      // 像素序号
    size_t byte = p >> 2;              // 每字节 4 个像素
    uint8_t shift = (uint8_t)(6 - ((p & 3) << 1));
    return (buf[byte] >> shift) & 0x03;
  }

  inline void setPixel(int16_t x, int16_t y, uint8_t idx) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    size_t p = (size_t)y * w + x;
    size_t byte = p >> 2;
    uint8_t shift = (uint8_t)(6 - ((p & 3) << 1));
    buf[byte] = (uint8_t)((buf[byte] & ~(0x03 << shift)) |
                          ((idx & 0x03) << shift));
  }

  int16_t w, h;
  bool initialized;
  unsigned frameId;
  std::vector<uint8_t> buf;
  std::vector<TextRec> texts;
  bool dumpRequested;
};

#endif // VIRTUAL_DISPLAY_H
