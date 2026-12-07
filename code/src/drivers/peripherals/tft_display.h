#ifndef TFT_DISPLAY_H
#define TFT_DISPLAY_H

#include <Arduino.h>
#include "display_driver.h"
#include "coresystem/config.h"

// TFT 显示驱动（TFT_eSPI + ILI9341）
//
// 定位：
//   - 墨水屏（EinkDisplay）是产品的真机主路径，但 Wokwi 没有对应的
//     e-paper 部件，行为只能靠串口日志间接验证。
//   - TFT 通路的价值在于「能真的看到画面」：Wokwi 提供 wokwi-ili9341，
//     可以直观确认 display_manager 的布局/绘制/刷新逻辑是正确的。
//     只有先证明绘制逻辑对，再谈墨水屏渲染才有意义。
//
// 与 EinkDisplay 的关系：
//   两者都实现 IDisplayDriver，由 DISPLAY_TYPE 二选一（Flash 占用紧张，
//   76~79%，不可能同时编两个驱动进来）。display_manager 对二者一视同仁。

#ifdef USE_TFT_DISPLAY
  // TFT_eSPI 的配置必须在它自己的头文件之前注入。
  //
  // TFT_eSPI 的加载顺序是：
  //   1. 若 __has_include(<tft_setup.h>) 成立，加载它
  //   2. 否则 #include <User_Setup_Select.h>（库内默认配置）
  // 库内默认配置的引脚与本项目不一致，接了屏也不亮。而把 tft_setup.h
  // 放进 include 路径的做法，在路径含空格时（本项目位于
  // "E:\QwenPaw Documents"）会被 PlatformIO 拆散，导致 __has_include
  // 找不到文件、静默回退到默认配置——这种"看起来配了其实没配"的状态
  // 最难排查。
  //
  // 因此改为显式包含：先定义 USER_SETUP_LOADED 阻止 TFT_eSPI 再去读
  // User_Setup_Select.h，然后直接把我们的配置引进来。这样不依赖
  // include 路径、不依赖 -include，重装依赖也不会被覆盖。
  #include <TFT_eSPI.h>
#endif

class TftDisplay : public IDisplayDriver {
public:
  TftDisplay();
  ~TftDisplay() override;

  bool init() override;
  void clear() override;
  void drawPixel(int16_t x, int16_t y, uint16_t color) override;
  void drawChar(int16_t x, int16_t y, unsigned char c,
                uint16_t color, uint16_t bg, uint8_t size) override;
  void drawString(int16_t x, int16_t y, const String& text,
                  uint16_t color, uint16_t bg, uint8_t size) override;
  void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override;
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override;
  void drawLine(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) override;
  void update() override;
  void update(int16_t x, int16_t y, int16_t w, int16_t h) override;

  int16_t getWidth() const override;
  int16_t getHeight() const override;
  int16_t measureTextWidth(const String& text, uint8_t size) const override;
  int16_t measureTextHeight(const String& text, uint8_t size) const override;

  void sleep() override;
  void wakeup() override;

  DisplayCategory getDisplayType() const override;
  bool matchHardware() override;

  const char* getName() const override;
  const char* getDeviceId() const override;

private:
  #ifdef USE_TFT_DISPLAY
    TFT_eSPI tft;
  #endif

  int16_t width;
  int16_t height;
  bool displayReady;

  // 静态维度（由 TFT_eSPI 的 ILI9341 定死），供 const 方法使用
  static const int16_t W = 240;
  static const int16_t H = 320;
};

#endif // TFT_DISPLAY_H
