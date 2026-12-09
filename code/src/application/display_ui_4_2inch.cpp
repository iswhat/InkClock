/**
 * @file display_ui_4_2inch.cpp
 * @brief 4.2 寸墨水屏 (400x300) 的界面绘制
 *
 * 这个文件从 display_manager.cpp 中拆出来，原因很直接：
 * display_manager.cpp 有 5158 行，其中 2419 行是 12 种屏型的绘制代码，
 * 而每台设备只会用到其中一种。全部编译进去，等于固件里躺着 11 种用不到的界面。
 *
 * 拆分后由 extra_scripts/config_src_filter.py 按 DISPLAY_TYPE 决定编译哪几个，
 * 没选中的屏型文件根本不进编译列表 —— 这才是「按硬件生成固件」该有的样子。
 *
 * 拆分时函数内容保持逐字不变，只把「用到但不在本类里的成员」通过
 * display_manager.h 的声明访问。
 */

#include "display_manager.h"
#include "time_manager.h"
#include "weather_manager.h"
#include "sensor_manager.h"
#include "stock_manager.h"
#include "message_manager.h"
#include "power_manager.h"
#include "lunar_manager.h"
#include "../coresystem/dependency_injection.h"
#include "display/utils/display_utils.h"
#include <vector>
#include <memory>


// 本文件只在需要 400x300 界面时参与编译。
//
// 用 INKCLOCK_UI_4_2INCH 而不是 DISPLAY_TYPE == EINK_42_INCH 作为条件，
// 是因为「屏幕多大」和「用哪种显示介质」是两件事：
//   同一块 400x300 的界面，可以画在墨水屏上，也可以画在 TFT 上，
//   甚至画进虚拟显示缓冲里用于仿真和出图验证。
// 只按 DISPLAY_TYPE 判断会把 TFT 与虚拟显示这两条路一起挡掉 ——
// 第一次拆分尝试就踩到了这个坑：esp32-virt（TFT 驱动 + 400x300）
// 链接时报 undefined reference to DisplayManager::drawUI_4_2inch()。
//
// INKCLOCK_UI_* 由 extra_scripts/config_src_filter.py 按
// EINK 尺寸 / TFT 尺寸 / 虚拟显示尺寸统一推导后通过 build_flags 注入。
#if INKCLOCK_UI_4_2INCH

// ========== 4.2 寸 (400x300) UI 绘制 ==========

void DisplayManager::drawUI_4_2inch() {
  if (displayDriver == nullptr) return;
  
  displayDriver->fillRect(0, 0, width, height, GxEPD_WHITE);
  
  drawStatusBar_4_2inch();
  drawTime_4_2inch();
  drawDate_4_2inch();
  drawWeather_4_2inch();
  drawSensor_4_2inch();
  drawCalendar_4_2inch();
  drawFestival_4_2inch();
  drawAlmanac_4_2inch();
  
  displayDriver->update();
}

void DisplayManager::drawStatusBar_4_2inch() {
  if (displayDriver == nullptr) return;
  
  auto powerManager = DependencyInjectionContainer::getInstance()->getPowerManager();
  auto messageManager = DependencyInjectionContainer::getInstance()->getMessageManager();
  
  if (!powerManager || !messageManager) return;
  
  int percentage = powerManager->getBatteryPercentage();
  int messageCount = messageManager->getUnreadMessageCount();
  
  int x = 2, y = 2;
  displayDriver->drawRect(x, y, 18, 9, GxEPD_BLACK);
  displayDriver->drawRect(x + 18, y + 2, 2, 5, GxEPD_BLACK);
  
  int levelWidth = 14 * percentage / 100;
  displayDriver->fillRect(x + 2, y + 2, levelWidth, 5, GxEPD_BLACK);
  
  displayDriver->drawString(x + 22, y, String(percentage) + "%", GxEPD_BLACK, GxEPD_WHITE, 1);
  
  if (messageCount > 0) {
    displayDriver->drawString(x + 50, y, "🔔" + String(messageCount), GxEPD_BLACK, GxEPD_WHITE, 1);
  }
}

void DisplayManager::drawTime_4_2inch() {
  if (displayDriver == nullptr) return;
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  if (!timeManager) return;
  
  TimeData time = timeManager->getTimeData();
  String timeStr = DisplayUtils::padStart(String(time.hour), 2, '0') + ":" + DisplayUtils::padStart(String(time.minute), 2, '0');
  
  displayDriver->drawString(0, 14, timeStr, GxEPD_BLACK, GxEPD_WHITE, 4);
}

void DisplayManager::drawDate_4_2inch() {
  if (displayDriver == nullptr) return;
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  auto lunarManager = DependencyInjectionContainer::getInstance()->getLunarManager();
  
  if (!timeManager) return;
  
  TimeData time = timeManager->getTimeData();
  
  String dateStr = String(time.year) + "-" + DisplayUtils::padStart(String(time.month), 2, '0') + "-" + DisplayUtils::padStart(String(time.day), 2, '0');
  String weekStr = getWeekString(time.weekday);
  displayDriver->drawString(0, 50, dateStr + " " + weekStr, GxEPD_BLACK, GxEPD_WHITE, 1);
  
  if (lunarManager) {
    LunarInfo lunar = lunarManager->getLunarInfo(time.year, time.month, time.day);
    displayDriver->drawString(0, 62, lunar.lunarMonth + "月" + lunar.lunarDay, GxEPD_GRAY2, GxEPD_WHITE, 1);
  }
}

void DisplayManager::drawWeather_4_2inch() {
  if (displayDriver == nullptr) return;
  
  auto weatherManager = DependencyInjectionContainer::getInstance()->getWeatherManager();
  if (!weatherManager) return;
  
  WeatherData weather = weatherManager->getWeatherData();
  
  displayDriver->drawString(0, 75, String(weather.temp, 0) + "°C", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  int forecastY = 95;
  for (int i = 0; i < 3; i++) {
    ForecastData forecast = weatherManager->getForecastData(i);
    if (forecast.date.length() > 0) {
      int x = i * 60;
      String icon = weatherManager->getWeatherIcon(forecast.condition);
      displayDriver->drawString(x, forecastY, icon, GxEPD_BLACK, GxEPD_WHITE, 1);
      displayDriver->drawString(x + 12, forecastY, String(forecast.tempDay, 0) + "°", GxEPD_BLUE, GxEPD_WHITE, 1);
    }
  }
}

void DisplayManager::drawSensor_4_2inch() {
  if (displayDriver == nullptr) return;
  
  auto sensorManager = DependencyInjectionContainer::getInstance()->getSensorManager();
  if (!sensorManager) return;
  
  SensorData sensor = sensorManager->getSensorData();
  
  displayDriver->drawLine(0, height - 15, 180, height - 15, GxEPD_GRAY2);
  
  int y = height - 12;
  displayDriver->drawString(5, y, "🌡️" + String(sensor.temperature, 1) + "°", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(60, y, "💧" + String(sensor.humidity, 0) + "%", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(115, y, "🌿优", GxEPD_BLACK, GxEPD_WHITE, 1);
}

void DisplayManager::drawCalendar_4_2inch() {
  if (displayDriver == nullptr) return;
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  if (!timeManager) return;
  
  TimeData time = timeManager->getTimeData();
  
  int x = 185, y = 5;
  String monthTitle = "📅 " + String(time.month) + "月";
  displayDriver->drawString(x, y, monthTitle, GxEPD_BLACK, GxEPD_WHITE, 2);
  
  const char* weekdays[] = {"日", "一", "二", "三", "四", "五", "六"};
  int startX = x;
  int cellWidth = 30;
  int startY = y + 20;
  
  for (int i = 0; i < 7; i++) {
    displayDriver->drawString(startX + i * cellWidth, startY, weekdays[i], GxEPD_GRAY2, GxEPD_WHITE, 1);
  }
  
  int firstWeekday = DisplayUtils::getFirstWeekdayOfMonth(time.year, time.month);
  int daysInMonth = DisplayUtils::getDaysInMonth(time.year, time.month);
  
  int currentX = startX + firstWeekday * cellWidth;
  int currentY = startY + 12;
  
  for (int day = 1; day <= daysInMonth; day++) {
    if (day == time.day) {
      displayDriver->fillRect(currentX - 1, currentY - 1, cellWidth - 2, 10, GxEPD_BLACK);
      displayDriver->drawString(currentX, currentY, String(day), GxEPD_WHITE, GxEPD_BLACK, 1);
    } else {
      displayDriver->drawString(currentX, currentY, String(day), GxEPD_BLACK, GxEPD_WHITE, 1);
    }
    
    currentX += cellWidth;
    if (currentX > startX + 6 * cellWidth) {
      currentX = startX;
      currentY += 12;
    }
  }
}

void DisplayManager::drawFestival_4_2inch() {
  if (displayDriver == nullptr) return;
  
  int x = 185, y = 130;
  displayDriver->drawString(x, y, "🎉 节日", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(x, y + 12, "🌸 春分 (3月21日)", GxEPD_BLACK, GxEPD_WHITE, 1);
}

void DisplayManager::drawAlmanac_4_2inch() {
  if (displayDriver == nullptr) return;
  
  int x = 185, y = 160;
  displayDriver->drawString(x, y, "📜 黄历", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(x, y + 12, "宜：祭祀 祈福", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(x, y + 24, "忌：嫁娶 出行", GxEPD_RED, GxEPD_WHITE, 1);
}

#endif  // INKCLOCK_UI_4_2INCH
