#include "display_manager.h"
#include "time_manager.h"
#include "weather_manager.h"
#include "sensor_manager.h"
#include "stock_manager.h"
#include "message_manager.h"
#include "power_manager.h"
#include "lunar_manager.h"
#include "../coresystem/dependency_injection.h"
#include "image_decoder_config.h"
#include "display/drawers/clock_drawer.h"
#include "display/drawers/weather_drawer.h"
#include "display/drawers/sensor_drawer.h"
#include "display/drawers/status_drawer.h"
#include "display/layouts/layout_manager.h"
#include "display/utils/display_utils.h"
#include "../coresystem/gxepd_colors.h"   // GxEPD_BLACK / GxEPD_WHITE
#include <vector>
#include <memory>

// ---- switchRightPage (from display_manager.cpp) ----
void DisplayManager::switchRightPage(RightPageType page) {
  currentRightPage = page;
  updateDisplay();
}

// ---- toggleClockMode (from display_manager.cpp) ----
void DisplayManager::toggleClockMode() {
  switch (currentClockMode) {
    case CLOCK_MODE_DIGITAL:
      currentClockMode = CLOCK_MODE_ANALOG;
      break;
    case CLOCK_MODE_ANALOG:
      currentClockMode = CLOCK_MODE_TEXT;
      break;
    case CLOCK_MODE_TEXT:
      currentClockMode = CLOCK_MODE_DIGITAL;
      break;
  }
  updateDisplay();
}

// ---- getCurrentRightPage (from display_manager.cpp) ----
RightPageType DisplayManager::getCurrentRightPage() const {
  return currentRightPage;
}

// ---- getCurrentClockMode (from display_manager.cpp) ----
ClockMode DisplayManager::getCurrentClockMode() const {
  return currentClockMode;
}

// ---- getWidth (from display_manager.cpp) ----
int16_t DisplayManager::getWidth() const {
  return width;
}

// ---- getHeight (from display_manager.cpp) ----
int16_t DisplayManager::getHeight() const {
  return height;
}

// ---- usesSplitPanel (from display_manager.cpp) ----
bool DisplayManager::usesSplitPanel() const {
  switch (currentLayout.screenSize) {
    case SCREEN_SIZE_7_5_INCH:
    case SCREEN_SIZE_7_3_INCH:
    case SCREEN_SIZE_6_INCH:
    case SCREEN_SIZE_5_83_INCH:
      return true;
    default:
      return false;
  }
}

// ---- drawLeftPanel (from display_manager.cpp) ----
void DisplayManager::drawLeftPanel() {
  if (displayDriver == nullptr) {
    return;
  }

  Serial.printf("[layout] drawLeftPanel screenSize=%d\n",
                (int)currentLayout.screenSize);

  switch (currentLayout.screenSize) {
#if INKCLOCK_UI_2_9INCH
    case SCREEN_SIZE_2_9_INCH:
      drawUI_2_9inch();
      break;
#endif
#if INKCLOCK_UI_2_13INCH
    case SCREEN_SIZE_2_13_INCH:
      drawUI_2_13inch();
      break;
#endif
#if INKCLOCK_UI_1_54INCH
    case SCREEN_SIZE_1_54_INCH:
      drawUI_1_54inch();
      break;
#endif
#if INKCLOCK_UI_4_2INCH
    case SCREEN_SIZE_4_2_INCH:
      drawUI_4_2inch();
      break;
#endif
#if INKCLOCK_UI_3_7INCH
    case SCREEN_SIZE_3_7_INCH:
      drawUI_3_7inch();
      break;
#endif
#if INKCLOCK_UI_2_66INCH
    case SCREEN_SIZE_2_66_INCH:
      drawUI_2_66inch();
      break;
#endif
#if INKCLOCK_UI_1_44INCH
    case SCREEN_SIZE_1_44_INCH:
      drawUI_1_44inch();
      break;
#endif
#if INKCLOCK_UI_1_02INCH
    case SCREEN_SIZE_1_02_INCH:
      drawUI_1_02inch();
      break;
#endif
#if INKCLOCK_UI_7_5INCH
    case SCREEN_SIZE_7_5_INCH:
      drawUI_7_5inch();
      break;
#endif
#if INKCLOCK_UI_7_3INCH
    case SCREEN_SIZE_7_3_INCH:
      drawUI_7_3inch();
      break;
#endif
#if INKCLOCK_UI_6INCH
    case SCREEN_SIZE_6_INCH:
      drawUI_6inch();
      break;
#endif
#if INKCLOCK_UI_5_83INCH
    case SCREEN_SIZE_5_83_INCH:
      drawUI_5_83inch();
      break;
#endif
    default:
      drawLeftPanelDefault();
      break;
  }
}

// ---- drawLeftPanelDefault (from display_manager.cpp) ----
void DisplayManager::drawLeftPanelDefault() {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 根据屏幕方向绘制左侧面板背景
  if (currentLayout.orientation == ORIENTATION_HORIZONTAL) {
    // 横向布局：左右分栏
    displayDriver->fillRect(0, 0, leftPanelWidth, height, GxEPD_WHITE);
  } else {
    // 竖向布局：上下分栏
    displayDriver->fillRect(0, 0, width, leftPanelHeight, GxEPD_WHITE);
  }
  
  // 绘制分割线（已在 applyLayout 中绘制）
  
  // 获取各种数据，使用本地缓存的数据
  String timeStr = "--:--:--";
  String dateStr = "YYYY-MM-DD";
  
  // 从缓存中获取数据
  TimeData currentTime = cachedTimeData;
  WeatherData weather = cachedWeatherData;
  SensorData sensor = cachedSensorData;
  float batteryVoltage = cachedBatteryVoltage;
  int batteryPercentage = cachedBatteryPercentage;
  bool isCharging = cachedIsCharging;
  int messageCount = cachedUnreadMessageCount;
  
  // 构建时间字符串
  timeStr = String(currentTime.hour < 10 ? "0" : "") + String(currentTime.hour) + ":" + 
            String(currentTime.minute < 10 ? "0" : "") + String(currentTime.minute) + ":" + 
            String(currentTime.second < 10 ? "0" : "") + String(currentTime.second);
  
  // 构建日期字符串
  dateStr = String(currentTime.year) + "-" + 
            String(currentTime.month < 10 ? "0" : "") + String(currentTime.month) + "-" + 
            String(currentTime.day < 10 ? "0" : "") + String(currentTime.day);
    
    // 绘制时钟（根据当前时钟模式）
    if (currentClockMode == CLOCK_MODE_DIGITAL) {
      // 数字时钟 - 占用左侧 35% 高度，时间位置下移
      int clockSectionHeight = leftPanelHeight * 0.35;
      int startY = clockSectionHeight * 0.15;  // 距离顶部 15% 的间距
      drawDigitalClock(20, startY + 30, timeStr, dateStr);  // Y 坐标下移
    } else if (currentClockMode == CLOCK_MODE_ANALOG) {
      // 模拟时钟 - 占用左侧 35% 高度，位置下移
      int clockSectionHeight = leftPanelHeight * 0.35;
      int centerX = leftPanelWidth / 2;
      int centerY = (clockSectionHeight / 2) + 30;  // 位置下移
      int radius = (int)min((int)leftPanelWidth, clockSectionHeight) / 2 - 10;
      
      // 获取当前时间的时、分、秒
      int hour = 0;
      int minute = 0;
      int second = 0;
      int millisecond = millis() % 1000;
      
      if (timeStr.length() >= 8) {
        hour = timeStr.substring(0, 2).toInt();
        minute = timeStr.substring(3, 5).toInt();
        second = timeStr.substring(6, 8).toInt();
      }
      
      drawAnalogClock(centerX, centerY, hour, minute, second, millisecond, radius);
    } else if (currentClockMode == CLOCK_MODE_TEXT) {
      // 文字时钟 - 占用左侧 35% 高度，位置下移
      int clockSectionHeight = leftPanelHeight * 0.35;
      int startY = clockSectionHeight * 0.15;  // 距离顶部 15% 的间距
      
      // 获取当前时间的时、分、秒
      int hour = 0;
      int minute = 0;
      int second = 0;
      
      if (timeStr.length() >= 8) {
        hour = timeStr.substring(0, 2).toInt();
        minute = timeStr.substring(3, 5).toInt();
        second = timeStr.substring(6, 8).toInt();
      }
      
      drawTextClock(20, startY + 30, hour, minute, second);  // Y 坐标下移
    }
    
    // 绘制公历和农历年月日信息（合并到一行）
    // 获取当前日期的农历信息
    LunarInfo lunarInfo;
    auto lunarManager = DependencyInjectionContainer::getInstance()->getLunarManager();
    if (lunarManager) {
      lunarInfo = lunarManager->getLunarInfo(currentTime.year, currentTime.month, currentTime.day);
    }
    
    // 构建公历和农历日期字符串（合并到一行）
    String gregorianStr = String(currentTime.year) + "-" + 
                         (currentTime.month < 10 ? "0" : "") + String(currentTime.month) + "-" + 
                         (currentTime.day < 10 ? "0" : "") + String(currentTime.day);
    
    String lunarStr = lunarInfo.lunarDate;
    
    // 绘制在时钟下方（仍在 35% 区域内，一行显示）
    int clockSectionHeight = leftPanelHeight * 0.35;
    int dateY = clockSectionHeight * 0.15 + 80;  // 时间下方
    String combinedDate = gregorianStr + " | " + lunarStr;
    displayDriver->drawString(20, dateY, combinedDate, GxEPD_BLACK, GxEPD_WHITE, height < 400 ? 1 : 2);
    
    // 绘制天气信息，调整位置到 35% 区域下方
    drawWeather(20, clockSectionHeight + 10, weather.city,
                (weather.temp != 0 ? String(weather.temp) : "--") + "°C", 
                weather.condition, "", "");
    
    // 绘制室内温湿度，调整位置到天气信息下方
  drawSensorData(20, height < 400 ? 180 : 280, sensor.temperature, sensor.humidity);
  
  // 绘制左上角状态栏（电量和消息）
  drawStatusBar(20, 20, batteryVoltage, batteryPercentage, isCharging, messageCount);
}

// ---- drawRightPanel (from display_manager.cpp) ----
void DisplayManager::drawRightPanel() {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 根据屏幕尺寸调用对应的 UI 绘制函数
  switch (currentLayout.screenSize) {
#if INKCLOCK_UI_7_5INCH
    case SCREEN_SIZE_7_5_INCH:
      drawRightPanel_7_5inch();
      break;
#endif
#if INKCLOCK_UI_7_3INCH
    case SCREEN_SIZE_7_3_INCH:
      drawRightPanel_7_3inch();
      break;
#endif
#if INKCLOCK_UI_6INCH
    case SCREEN_SIZE_6_INCH:
      drawRightPanel_6inch();
      break;
#endif
#if INKCLOCK_UI_5_83INCH
    case SCREEN_SIZE_5_83_INCH:
      drawRightPanel_5_83inch();
      break;
#endif
    default:
      // 其他尺寸使用原有绘制逻辑
      drawRightPanelDefault();
      break;
  }
}

// ---- drawRightPanelDefault (from display_manager.cpp) ----
void DisplayManager::drawRightPanelDefault() {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 根据屏幕方向绘制右侧面板背景
  if (currentLayout.orientation == ORIENTATION_HORIZONTAL) {
    // 横向布局：左右分栏
    displayDriver->fillRect(leftPanelWidth, 0, rightPanelWidth, height, GxEPD_WHITE);
  } else {
    // 竖向布局：上下分栏
    displayDriver->fillRect(0, leftPanelHeight, width, rightPanelHeight, GxEPD_WHITE);
  }
  
  // 检查是否有新消息，如果有且当前页面是日历，则显示消息通知
  int messageCount = cachedUnreadMessageCount;
  bool showMessageNotification = (messageCount > 0 && currentRightPage == RIGHT_PAGE_CALENDAR);
  
  // 根据当前右侧页面绘制不同内容
  if (showMessageNotification) {
    // 当有消息通知时，替换日历显示为消息内容
    drawMessageNotificationContent(leftPanelWidth + 20, 20);
  } else {
    // 正常显示当前页面内容
    switch (currentRightPage) {
      case RIGHT_PAGE_CALENDAR: {
        drawCalendarPage(leftPanelWidth + 20, 30);
        
        // 在月历下方绘制当前日的节日和黄历信息，确保完整显示（上下排列的两个独立模块）
        // 获取当前日期
        auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
        auto lunarManager = DependencyInjectionContainer::getInstance()->getLunarManager();
        if (timeManager && lunarManager) {
          TimeData currentTime = timeManager->getTimeData();
          LunarInfo lunarInfo = lunarManager->getLunarInfo(currentTime.year, currentTime.month, currentTime.day);
          
          // 绘制节日模块（紧凑布局，独立模块）
          if (!lunarInfo.festival.name.isEmpty()) {
            // 节日信息一行显示：节日名称 · 日期 · 倒计时
            String festivalLine = lunarInfo.festival.name + " · 4 月 5 日 · 还有 18 天";
            displayDriver->drawString(leftPanelWidth + 20, height - 85, festivalLine, GxEPD_RED, GxEPD_WHITE, height < 400 ? 1 : 2);
          }
          
          // 绘制黄历模块（紧凑布局，独立模块，上下排列）
          if (!lunarInfo.lunarCalendar.yi.isEmpty() && !lunarInfo.lunarCalendar.ji.isEmpty()) {
            // 黄历标题
            displayDriver->drawString(leftPanelWidth + 20, height - 120, "📜 黄历", GxEPD_BLACK, GxEPD_WHITE, height < 400 ? 2 : 3);
            // 宜（一行显示）
            String yiText = "✅ 宜：" + lunarInfo.lunarCalendar.yi;
            displayDriver->drawString(leftPanelWidth + 20, height - 95, yiText, GxEPD_BLACK, GxEPD_WHITE, height < 400 ? 1 : 2);
            // 忌（一行显示）
            String jiText = "❌ 忌：" + lunarInfo.lunarCalendar.ji;
            displayDriver->drawString(leftPanelWidth + 20, height - 75, jiText, GxEPD_BLACK, GxEPD_WHITE, height < 400 ? 1 : 2);
          }
        }
        
        break;
      }
      case RIGHT_PAGE_STOCK:
        drawStockPage(leftPanelWidth + 20, 20);
        break;
      case RIGHT_PAGE_MESSAGE:
        drawMessagePage(leftPanelWidth + 20, 20);
        break;
      case RIGHT_PAGE_PLUGIN:
        drawPluginPage(leftPanelWidth + 20, 20);
        break;
      case RIGHT_PAGE_PLUGIN_MANAGE:
        drawPluginManagePage(leftPanelWidth + 20, 20);
        break;
      case RIGHT_PAGE_SETTING:
        drawSettingPage(leftPanelWidth + 20, 20);
        break;
      default:
        // 绘制默认页面
        int textSize = height < 400 ? 2 : 3;
        displayDriver->drawString(leftPanelWidth + 20, 20, "页面未定义", GxEPD_BLACK, GxEPD_WHITE, textSize);
        break;
    }
  }
}

// ---- setLayoutMode (from display_manager.cpp) ----
void DisplayManager::setLayoutMode(LayoutMode mode) {
  layoutMode = mode;
  
  // 根据布局模式设置布局配置
  switch (mode) {
    case LAYOUT_MODE_COMPACT:
      currentLayout = {
        LAYOUT_MODE_COMPACT,
        0.4f,   // 左侧面板比例 40%（较小）
        0.6f,   // 右侧面板比例 60%（较大）
        10,     // 基础字体大小（较小）
        6,      // 元素间距（较小）
        false,  // 不显示边框
        currentLayout.orientation  // 保持当前屏幕方向
      };
      break;
    case LAYOUT_MODE_STANDARD:
      currentLayout = {
        LAYOUT_MODE_STANDARD,
        0.45f,  // 左侧面板比例 45%（较小）
        0.55f,  // 右侧面板比例 55%（较大，用于日历/消息/图片）
        12,     // 基础字体大小
        8,      // 元素间距
        false,  // 不显示边框
        currentLayout.orientation  // 保持当前屏幕方向
      };
      break;
    case LAYOUT_MODE_EXTENDED:
      currentLayout = {
        LAYOUT_MODE_EXTENDED,
        0.5f,   // 左侧面板比例 50%
        0.5f,   // 右侧面板比例 50%
        14,     // 基础字体大小（较大）
        10,     // 元素间距（较大）
        true,   // 显示边框
        currentLayout.orientation  // 保持当前屏幕方向
      };
      break;
    case LAYOUT_MODE_CUSTOM:
      // 保持当前自定义配置
      currentLayout.mode = LAYOUT_MODE_CUSTOM;
      break;
  }
  
  // 应用布局
  applyLayout();
}

// ---- getLayoutMode (from display_manager.cpp) ----
LayoutMode DisplayManager::getLayoutMode() const {
  return layoutMode;
}

// ---- setCustomLayout (from display_manager.cpp) ----
void DisplayManager::setCustomLayout(float leftPanelRatio, float rightPanelRatio) {
  // 确保比例有效
  leftPanelRatio = constrain(leftPanelRatio, 0.1f, 0.9f);
  rightPanelRatio = constrain(rightPanelRatio, 0.1f, 0.9f);
  
  // 调整比例，确保总和为1.0
  float total = leftPanelRatio + rightPanelRatio;
  if (total != 1.0f) {
    leftPanelRatio /= total;
    rightPanelRatio /= total;
  }
  
  // 更新布局配置
  currentLayout = {
    LAYOUT_MODE_CUSTOM,
    leftPanelRatio,
    rightPanelRatio,
    currentLayout.fontSize,
    currentLayout.spacing,
    currentLayout.showBorders
  };
  
  layoutMode = LAYOUT_MODE_CUSTOM;
  
  // 应用布局
  applyLayout();
}

// ---- getCurrentLayout (from display_manager.cpp) ----
LayoutConfig DisplayManager::getCurrentLayout() const {
  return currentLayout;
}

// ---- setScreenOrientation (from display_manager.cpp) ----
void DisplayManager::setScreenOrientation(ScreenOrientation orientation) {
  currentLayout.orientation = orientation;
  applyLayout();
}

// ---- getScreenOrientation (from display_manager.cpp) ----
ScreenOrientation DisplayManager::getScreenOrientation() const {
  return currentLayout.orientation;
}

// ---- toggleScreenOrientation (from display_manager.cpp) ----
void DisplayManager::toggleScreenOrientation() {
  // 切换屏幕方向
  if (currentLayout.orientation == ORIENTATION_HORIZONTAL) {
    setScreenOrientation(ORIENTATION_VERTICAL);
  } else {
    setScreenOrientation(ORIENTATION_HORIZONTAL);
  }
}

// ---- setScreenSize (from display_manager.cpp) ----
void DisplayManager::setScreenSize(ScreenSize size) {
  currentLayout.screenSize = size;
  
  // 根据屏幕尺寸自动调整布局
  // 3 寸以下只支持竖屏单栏
  if (size == SCREEN_SIZE_2_9_INCH || size == SCREEN_SIZE_2_66_INCH || 
      size == SCREEN_SIZE_2_13_INCH || size == SCREEN_SIZE_1_54_INCH || 
      size == SCREEN_SIZE_1_44_INCH || size == SCREEN_SIZE_1_02_INCH) {
    // 3 寸以下强制竖向布局
    if (currentLayout.orientation != ORIENTATION_VERTICAL) {
      setScreenOrientation(ORIENTATION_VERTICAL);
    }
  } else if (size == SCREEN_SIZE_3_7_INCH || size == SCREEN_SIZE_4_2_INCH) {
    // 3-4.2 寸默认竖向，允许切换
    if (currentLayout.orientation != ORIENTATION_VERTICAL) {
      setScreenOrientation(ORIENTATION_VERTICAL);
    }
  } else {
    // 4.2 寸以上默认横向
    if (currentLayout.orientation != ORIENTATION_HORIZONTAL) {
      setScreenOrientation(ORIENTATION_HORIZONTAL);
    }
  }
  
  applyLayout();
}

// ---- getScreenSize (from display_manager.cpp) ----
ScreenSize DisplayManager::getScreenSize() const {
  return currentLayout.screenSize;
}

// ---- getNextScreenSize (from display_manager.cpp) ----
void DisplayManager::getNextScreenSize() {
  // 切换到下一个屏幕尺寸
  switch (currentLayout.screenSize) {
    case SCREEN_SIZE_7_5_INCH:
      setScreenSize(SCREEN_SIZE_4_2_INCH);
      break;
    case SCREEN_SIZE_4_2_INCH:
      setScreenSize(SCREEN_SIZE_2_9_INCH);
      break;
    case SCREEN_SIZE_2_9_INCH:
      setScreenSize(SCREEN_SIZE_7_5_INCH);
      break;
  }
}

// ---- syncScreenSizeFromDriver (from display_manager.cpp) ----
void DisplayManager::syncScreenSizeFromDriver() {
  if (displayDriver == nullptr) {
    return;
  }

  const uint16_t w = displayDriver->getWidth();
  const uint16_t h = displayDriver->getHeight();

  struct SizeMap {
    uint16_t w;
    uint16_t h;
    ScreenSize size;
  };
  static const SizeMap kMap[] = {
    {800, 480, SCREEN_SIZE_7_5_INCH},
    {400, 300, SCREEN_SIZE_4_2_INCH},
    {480, 280, SCREEN_SIZE_3_7_INCH},
    {296, 128, SCREEN_SIZE_2_9_INCH},
    {296, 152, SCREEN_SIZE_2_66_INCH},
    {250, 122, SCREEN_SIZE_2_13_INCH},
    {200, 200, SCREEN_SIZE_1_54_INCH},
    {128, 128, SCREEN_SIZE_1_44_INCH},
    {80, 128, SCREEN_SIZE_1_02_INCH},
  };

  for (const SizeMap& m : kMap) {
    if (w == m.w && h == m.h) {
      currentLayout.screenSize = m.size;
      // 用 Serial 而不是 DEBUG_PRINT：后者受 config.h 里 DEBUG_MODE 控制，
      // 当前 DEBUG_MODE = false 会把整条语句编译成空。
      // 屏型错配是"界面整体错位"这类故障的根因之一，这条信息值得常驻输出。
      Serial.printf("[layout] driver %ux%u -> screenSize=%d\n", w, h, (int)m.size);
      return;
    }
  }

  Serial.printf("[layout] driver %ux%u 无匹配屏型, 沿用 screenSize=%d\n",
                w, h, (int)currentLayout.screenSize);
}

// ---- applyLayout (from display_manager.cpp) ----
void DisplayManager::applyLayout() {
  if (!displayDriver) {
    return;
  }
  
  // 根据屏幕尺寸获取屏幕尺寸
  switch (currentLayout.screenSize) {
    case SCREEN_SIZE_7_5_INCH:
      width = 800;
      height = 480;
      break;
    case SCREEN_SIZE_7_3_INCH:
      width = 1920;
      height = 1080;
      break;
    case SCREEN_SIZE_6_INCH:
      width = 1448;
      height = 1072;
      break;
    case SCREEN_SIZE_5_83_INCH:
      width = 1448;
      height = 1072;
      break;
    case SCREEN_SIZE_4_2_INCH:
      width = 400;
      height = 300;
      break;
    case SCREEN_SIZE_3_7_INCH:
      width = 480;
      height = 280;
      break;
    case SCREEN_SIZE_2_9_INCH:
      width = 296;
      height = 128;
      break;
    case SCREEN_SIZE_2_66_INCH:
      width = 296;
      height = 152;
      break;
    case SCREEN_SIZE_2_13_INCH:
      width = 250;
      height = 122;
      break;
    case SCREEN_SIZE_1_54_INCH:
      width = 200;
      height = 200;
      break;
    case SCREEN_SIZE_1_44_INCH:
      width = 128;
      height = 128;
      break;
    case SCREEN_SIZE_1_02_INCH:
      width = 80;
      height = 128;
      break;
    default:
      // 从驱动获取实际尺寸
      width = displayDriver->getWidth();
      height = displayDriver->getHeight();
      break;
  }
  
  // 根据屏幕方向计算面板尺寸
  if (currentLayout.orientation == ORIENTATION_HORIZONTAL) {
    // 横向布局：左右分栏
    leftPanelWidth = static_cast<uint16_t>(width * currentLayout.leftPanelRatio);
    rightPanelWidth = width - leftPanelWidth;
    leftPanelHeight = height;
    rightPanelHeight = height;
  } else {
    // 竖向布局：上下分栏
    leftPanelWidth = width;
    rightPanelWidth = width;
    leftPanelHeight = static_cast<uint16_t>(height * currentLayout.leftPanelRatio);
    rightPanelHeight = height - leftPanelHeight;
  }
  
  // 如果显示边框，绘制边框
  if (currentLayout.showBorders && displayDriver) {
    if (currentLayout.orientation == ORIENTATION_HORIZONTAL) {
      // 横向布局：绘制垂直分割线
      displayDriver->drawLine(leftPanelWidth - 1, 0, leftPanelWidth - 1, height - 1, COLOR_DIVIDER_LINE);
    } else {
      // 竖向布局：绘制水平分割线
      displayDriver->drawLine(0, leftPanelHeight - 1, width - 1, leftPanelHeight - 1, COLOR_DIVIDER_LINE);
    }
  }
  
  // 注意：这里**不**调用 updateDisplay()。
  //
  // 计算布局本身是纯状态操作，没有任何"必须立刻刷屏"的理由。
  // 原实现顺手 updateDisplay() 带来两个实际故障：
  //   1) init() 里调 applyLayout() 时，各 DI 管理器尚未初始化，
  //      updateDisplay() 内部的时间/天气/传感器绘制全部因空指针提前 return，
  //      结果先清了一屏白，什么也没画上；
  //   2) applyLayout() ← updateDisplay() 的隐式耦合让调用顺序变得脆弱，
  //      任何在布局之前触发的绘制都会拿到半初始化的状态。
  // 需要刷新的地方（init 完成后、配置变更后）由调用方显式调用 updateDisplay()。
}

