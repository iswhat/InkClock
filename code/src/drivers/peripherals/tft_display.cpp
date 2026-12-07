#include "tft_display.h"

// ==== 配置生效自检 ====
// 这里只验证哨兵宏，不验证 TFT_eSPI.cpp 那个翻译单元。
// 后者由 platformio.ini 的 -include 保证（对所有翻译单元生效）；
// 若 -include 丢失，TFT_eSPI.cpp 会退回库内默认引脚（PIN_D7/D6/...），
// 编译照样通过，但接屏不亮。因此下面这条断言虽只保护本单元，
// 配合 `python -m platformio run -e esp32-tft` 的 Flash 数值变化
// （78.7% 默认配置 / 78.2% 自定义配置）可交叉确认。
#ifdef USE_TFT_DISPLAY
  #ifndef INKCLOCK_TFT_SETUP_APPLIED
    #error "tft_setup.h not applied. Check -include in platformio.ini [env:esp32-tft]"
  #endif
#endif

#include "coresystem/config.h"
#include "coresystem/platform_abstraction.h"
#include <SPI.h>

#ifndef DEBUG_PRINTLN
#define DEBUG_PRINTLN Serial.println
#endif
#ifndef DEBUG_PRINTF
#define DEBUG_PRINTF Serial.printf
#endif

// TFT 的颜色是 RGB565（16bit），与墨水屏的 1bit（0/1）语义不同。
// display_manager 里判定"黑/白"时用的是 BLACK(0x0000) / WHITE(0xFFFF)，
// 这些值在 RGB565 下同样成立（纯黑 / 纯白），所以不需要额外映射。
// 但墨水屏专用的 GxEPD_BLACK=0 / GxEPD_WHITE=1 在 TFT 上会变成
// 近乎全黑，必须在入口处做归一化。
static inline uint16_t normalizeColor(uint16_t c) {
  // 兼容两种颜色来源：
  //   - RGB565 真实色（0x0000 / 0xFFFF / 0xF800 ...）原样保留
  //   - 墨水屏的 0（黑）/ 1（白）标记
  if (c == 1) return 0xFFFF;   // GxEPD_WHITE
  if (c == 0) return 0x0000;   // GxEPD_BLACK
  return c;
}

TftDisplay::TftDisplay()
  #ifdef USE_TFT_DISPLAY
    : tft()
  #endif
{
  width = 0;
  height = 0;
  displayReady = false;
}

TftDisplay::~TftDisplay() {
}

bool TftDisplay::init() {
  DEBUG_PRINTLN("[tft] 初始化 TFT_eSPI...");

  #ifdef USE_TFT_DISPLAY
  // 引脚全部来自 config.h，由 TFT_eSPI 的 User_Setup 或运行时 SPI 配置决定。
  // 这里显式 setRotation(1) 得到 320x240 横向布局，与 UI 设计比例接近。
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);

  width  = tft.width();
  height = tft.height();

  if (width <= 0 || height <= 0) {
    DEBUG_PRINTLN("[tft] 尺寸异常，初始化失败");
    displayReady = false;
    return false;
  }

  displayReady = true;
  DEBUG_PRINTF("[tft] 初始化完成 %dx%d\n", (int)width, (int)height);
  return true;
  #else
  DEBUG_PRINTLN("[tft] TFT 驱动未启用（DISPLAY_TYPE 未指向 TFT）");
  displayReady = false;
  return false;
  #endif
}

void TftDisplay::clear() {
  #ifdef USE_TFT_DISPLAY
  if (!displayReady) return;
  tft.fillScreen(TFT_WHITE);
  #endif
}

void TftDisplay::drawPixel(int16_t x, int16_t y, uint16_t color) {
  #ifdef USE_TFT_DISPLAY
  if (!displayReady) return;
  if (x < 0 || y < 0 || x >= width || y >= height) return;
  tft.drawPixel(x, y, normalizeColor(color));
  #endif
}

void TftDisplay::drawChar(int16_t x, int16_t y, unsigned char c,
                          uint16_t color, uint16_t bg, uint8_t size) {
  #ifdef USE_TFT_DISPLAY
  if (!displayReady) return;
  if (size == 0) size = 1;
  tft.setTextColor(normalizeColor(color), normalizeColor(bg));
  tft.setTextSize(size);
  tft.setCursor(x, y);
  tft.write(c);
  #endif
}

void TftDisplay::drawString(int16_t x, int16_t y, const String& text,
                            uint16_t color, uint16_t bg, uint8_t size) {
  #ifdef USE_TFT_DISPLAY
  if (!displayReady || text.isEmpty()) return;
  if (size == 0) size = 1;
  tft.setTextColor(normalizeColor(color), normalizeColor(bg));
  tft.setTextSize(size);
  tft.setCursor(x, y);
  tft.print(text);
  #endif
}

void TftDisplay::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  #ifdef USE_TFT_DISPLAY
  if (!displayReady || w <= 0 || h <= 0) return;
  tft.drawRect(x, y, w, h, normalizeColor(color));
  #endif
}

void TftDisplay::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  #ifdef USE_TFT_DISPLAY
  if (!displayReady || w <= 0 || h <= 0) return;
  tft.fillRect(x, y, w, h, normalizeColor(color));
  #endif
}

void TftDisplay::drawLine(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
  #ifdef USE_TFT_DISPLAY
  if (!displayReady) return;
  tft.drawLine(x1, y1, x2, y2, normalizeColor(color));
  #endif
}

void TftDisplay::update() {
  // TFT 是直写显存，drawXxx 已经立即生效，不需要整屏提交。
  // 保留这个方法是为了接口一致（display_manager 会在绘制完成后统一调用）。
  #ifdef USE_TFT_DISPLAY
  if (!displayReady) return;
  static unsigned long lastLog = 0;
  unsigned long now = millis();
  if (now - lastLog > 30000) {
    lastLog = now;
    DEBUG_PRINTLN("[tft] 画面已更新");
  }
  #endif
}

void TftDisplay::update(int16_t x, int16_t y, int16_t w, int16_t h) {
  // 同上：局部刷新在 TFT 上无需额外动作
  (void)x; (void)y; (void)w; (void)h;
  update();
}

int16_t TftDisplay::getWidth() const {
  return width > 0 ? width : W;
}

int16_t TftDisplay::getHeight() const {
  return height > 0 ? height : H;
}

int16_t TftDisplay::measureTextWidth(const String& text, uint8_t size) const {
  if (size == 0) size = 1;
  // TFT_eSPI 内置字体为 6x8 像素，宽度按 size 倍放大
  return (int16_t)text.length() * 6 * size;
}

int16_t TftDisplay::measureTextHeight(const String& text, uint8_t size) const {
  if (size == 0) size = 1;
  int lines = 1;
  for (unsigned int i = 0; i < text.length(); i++) {
    if (text[i] == '\n') lines++;
  }
  return (int16_t)(8 * size * lines);
}

void TftDisplay::sleep() {
  #ifdef USE_TFT_DISPLAY
  if (!displayReady) return;
  DEBUG_PRINTLN("[tft] 关闭背光/显示进入低功耗");
  // ILI9341 的 DISPON/DISPOFF 由 TFT_eSPI 的 writecommand 控制，
  // 这里用背光引脚（若配置）或直接关闭显示输出。
  #if TFT_BL >= 0
    digitalWrite(TFT_BL, LOW);
  #endif
  #endif
}

void TftDisplay::wakeup() {
  #ifdef USE_TFT_DISPLAY
  if (!displayReady) {
    init();
    return;
  }
  #if TFT_BL >= 0
    digitalWrite(TFT_BL, HIGH);
  #endif
  DEBUG_PRINTLN("[tft] 显示已恢复");
  #endif
}

DisplayCategory TftDisplay::getDisplayType() const {
  // 注意：DisplayCategory 目前只有 EINK 一个有效值。
  // TFT 归到 UNKNOWN 会让 display_manager 直接跳过它，
  // 所以这里复用 EINK 类别（二者同属"整屏位图"模型）。
  // 后续若要严格区分，应扩展 DisplayCategory 枚举。
  return DisplayCategory::DISPLAY_CATEGORY_EINK;
}

const char* TftDisplay::getName() const {
  return "TFT_Driver";
}

const char* TftDisplay::getDeviceId() const {
  return "tft_ili9341";
}

bool TftDisplay::matchHardware() {
  #ifndef USE_TFT_DISPLAY
    return false;
  #endif

  // checkDisplayDrivers() 是在 init() 之前调用的，所以这里不能依赖
  // width/height —— 它们要到 init() 成功之后才有值。原来的写法
  // 在这里必然返回 false，于是 TFT 被判定为不匹配，随后
  // disableIncompatibleModules() 又把它标成 ERROR，
  // 打印出 "ERROR [display] TFT_Driver"，但屏幕其实完全正常。
  //
  // matchHardware() 回答的是「这套硬件配置上能不能用这个驱动」，
  // 与「是否已经初始化」是两件事。对 TFT 来说，能编译进来就说明引脚
  // 配置已被 -include 注入并过了静态断言，此时唯一还能出错的是
  // TFT_eSPI 初始化本身，那属于 init() 的职责，不归这里判断。

  #if !defined(TFT_CS) || !defined(TFT_DC) || !defined(TFT_RST)
    DEBUG_PRINTLN("[tft] 引脚宏不完整，判定为不匹配");
    return false;
  #endif

  if (width > 0 && height > 0) {
    DEBUG_PRINTF("[tft] 匹配成功 %dx%d\n", (int)width, (int)height);
  } else {
    DEBUG_PRINTLN("[tft] 引脚配置完整，驱动可用（尚未初始化）");
  }
  return true;
}
