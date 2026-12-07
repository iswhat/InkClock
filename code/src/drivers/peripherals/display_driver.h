#ifndef DISPLAY_DRIVER_H
#define DISPLAY_DRIVER_H

#ifdef ARDUINO
#include <Arduino.h>
#else
#include "../coresystem/arduino_compat.h"
#endif

// 显示类型枚举
enum class DisplayCategory {
  DISPLAY_CATEGORY_UNKNOWN,
  DISPLAY_CATEGORY_EINK,      // 电子墨水屏（支持黑白、三色、四色）
};

// 显示驱动抽象接口
class IDisplayDriver {
public:
  virtual ~IDisplayDriver() {}
  
  // 初始化驱动
  virtual bool init() = 0;
  
  // 清除屏幕
  virtual void clear() = 0;
  
  // 绘制像素点
  virtual void drawPixel(int16_t x, int16_t y, uint16_t color) = 0;
  
  // 绘制字符
  virtual void drawChar(int16_t x, int16_t y, unsigned char c, uint16_t color, uint16_t bg, uint8_t size) = 0;
  
  // 绘制字符串
  virtual void drawString(int16_t x, int16_t y, const String& text, uint16_t color, uint16_t bg, uint8_t size) = 0;
  
  // 绘制矩形
  virtual void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) = 0;
  
  // 填充矩形
  virtual void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) = 0;
  
  // 绘制直线
  virtual void drawLine(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) = 0;
  
  // 更新显示
  virtual void update() = 0;
  
  // 局部更新
  virtual void update(int16_t x, int16_t y, int16_t w, int16_t h) = 0;
  
  // 获取屏幕宽度
  virtual int16_t getWidth() const = 0;
  
  // 获取屏幕高度
  virtual int16_t getHeight() const = 0;
  
  // 测量文本宽度
  virtual int16_t measureTextWidth(const String& text, uint8_t size) const = 0;
  
  // 测量文本高度
  virtual int16_t measureTextHeight(const String& text, uint8_t size) const = 0;
  
  // 休眠
  virtual void sleep() = 0;
  
  // 唤醒
  virtual void wakeup() = 0;
  
  // 获取显示类型
  virtual DisplayCategory getDisplayType() const = 0;
  
  // 检测驱动与硬件是否匹配
  virtual bool matchHardware() = 0;

  // ---- 驱动自述身份 ----
  //
  // 为什么需要这两个方法：
  //   原来 DriverRegistry 在注册时把驱动名硬编码成 "Eink_Driver"，
  //   5 处都是。后果是无论装的是墨水屏还是 TFT，注册表里永远只有一个
  //   叫 Eink_Driver 的条目：
  //     - 日志打印 "显示驱动: TFT (ILI9341)" 之后紧接着
  //       "Display driver registered: Eink_Driver"，前后矛盾；
  //     - 状态跟踪、事件发布、错误上报全部指向错误的名字；
  //     - 若真要有第二个显示驱动，注册会因重名直接失败。
  //
  //   让驱动自报身份，注册表就变成真正的多态容器，
  //   新增驱动不必再改注册表代码。
  virtual const char* getName() const = 0;

  // 设备标识，用于 DriverInfo / 事件载荷。默认复用 getName()。
  virtual const char* getDeviceId() const { return getName(); }
};

// 显示驱动工厂类
template <typename T>
class DisplayDriverFactory {
public:
  static IDisplayDriver* create() {
    return new T();
  }
};

#endif // DISPLAY_DRIVER_H