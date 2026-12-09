/**
 * @file display_ui_3_7inch.cpp
 * @brief 3.7 寸墨水屏 (480x280) 的界面绘制
 *
 * 从 display_manager.cpp 拆出。该文件原有 5158 行，其中 2256 行是 11 种屏型的
 * 绘制代码，而每台设备只用一种 —— 全编进去等于固件里躺着 10 种用不到的界面。
 *
 * 由 extra_scripts/config_src_filter.py 按屏幕尺寸只放行对应文件，
 * 其余文件不进编译列表。
 *
 * 编译条件用 INKCLOCK_UI_* 而不是 DISPLAY_TYPE：
 * 「屏幕多大」和「用什么介质」是两件事，同一套坐标可以画在墨水屏、TFT
 * 或虚拟显示缓冲上；只按 DISPLAY_TYPE 判断会把后两者挡掉。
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

#if INKCLOCK_UI_3_7INCH

void DisplayManager::drawUI_3_7inch() {
  if (displayDriver == nullptr) return;
  
  displayDriver->fillRect(0, 0, width, height, GxEPD_WHITE);
  
  drawStatusBar_3_7inch();
  drawTime_3_7inch();
  drawDate_3_7inch();
  drawWeather_3_7inch();
  drawSensor_3_7inch();
  drawCalendar_3_7inch();
  drawFestival_3_7inch();
  drawAlmanac_3_7inch();
  
  displayDriver->update();
}

void DisplayManager::drawStatusBar_3_7inch() {
  if (displayDriver == nullptr) return;
  
  auto powerManager = DependencyInjectionContainer::getInstance()->getPowerManager();
  auto messageManager = DependencyInjectionContainer::getInstance()->getMessageManager();
  
  if (!powerManager || !messageManager) return;
  
  int percentage = powerManager->getBatteryPercentage();
  int messageCount = messageManager->getUnreadMessageCount();
  
  int x = 2, y = 2;
  displayDriver->drawRect(x, y, 20, 10, GxEPD_BLACK);
  displayDriver->drawRect(x + 20, y + 2, 2, 6, GxEPD_BLACK);
  
  int levelWidth = 16 * percentage / 100;
  displayDriver->fillRect(x + 2, y + 2, levelWidth, 6, GxEPD_BLACK);
  
  displayDriver->drawString(x + 25, y, String(percentage) + "%", GxEPD_BLACK, GxEPD_WHITE, 1);
  
  if (messageCount > 0) {
    displayDriver->drawString(x + 55, y, "🔔" + String(messageCount), GxEPD_BLACK, GxEPD_WHITE, 1);
  }
}

void DisplayManager::drawTime_3_7inch() {
  if (displayDriver == nullptr) return;
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  if (!timeManager) return;
  
  TimeData time = timeManager->getTimeData();
  String timeStr = DisplayUtils::padStart(String(time.hour), 2, '0') + ":" + DisplayUtils::padStart(String(time.minute), 2, '0');
  
  displayDriver->drawString(0, 16, timeStr, GxEPD_BLACK, GxEPD_WHITE, 4);
}

void DisplayManager::drawDate_3_7inch() {
  if (displayDriver == nullptr) return;
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  auto lunarManager = DependencyInjectionContainer::getInstance()->getLunarManager();
  
  if (!timeManager) return;
  
  TimeData time = timeManager->getTimeData();
  
  String dateStr = String(time.year) + "-" + DisplayUtils::padStart(String(time.month), 2, '0') + "-" + DisplayUtils::padStart(String(time.day), 2, '0');
  String weekStr = getWeekString(time.weekday);
  displayDriver->drawString(0, 55, dateStr + " " + weekStr, GxEPD_BLACK, GxEPD_WHITE, 1);
  
  if (lunarManager) {
    LunarInfo lunar = lunarManager->getLunarInfo(time.year, time.month, time.day);
    displayDriver->drawString(0, 68, lunar.lunarMonth + "月" + lunar.lunarDay, GxEPD_GRAY2, GxEPD_WHITE, 1);
  }
}

void DisplayManager::drawWeather_3_7inch() {
  if (displayDriver == nullptr) return;
  
  auto weatherManager = DependencyInjectionContainer::getInstance()->getWeatherManager();
  if (!weatherManager) return;
  
  WeatherData weather = weatherManager->getWeatherData();
  
  displayDriver->drawString(0, 82, String(weather.temp, 0) + "°C", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  int forecastY = 105;
  for (int i = 0; i < 3; i++) {
    ForecastData forecast = weatherManager->getForecastData(i);
    if (forecast.date.length() > 0) {
      int x = i * 70;
      String icon = weatherManager->getWeatherIcon(forecast.condition);
      displayDriver->drawString(x, forecastY, icon, GxEPD_BLACK, GxEPD_WHITE, 1);
      displayDriver->drawString(x + 14, forecastY, String(forecast.tempDay, 0) + "°", GxEPD_BLUE, GxEPD_WHITE, 1);
    }
  }
}

void DisplayManager::drawSensor_3_7inch() {
  if (displayDriver == nullptr) return;
  
  auto sensorManager = DependencyInjectionContainer::getInstance()->getSensorManager();
  if (!sensorManager) return;
  
  SensorData sensor = sensorManager->getSensorData();
  
  displayDriver->drawLine(0, height - 15, 216, height - 15, GxEPD_GRAY2);
  
  int y = height - 12;
  displayDriver->drawString(5, y, "🌡️" + String(sensor.temperature, 1) + "°", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(75, y, "💧" + String(sensor.humidity, 0) + "%", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(145, y, "🌿优", GxEPD_BLACK, GxEPD_WHITE, 1);
}

void DisplayManager::drawCalendar_3_7inch() {
  if (displayDriver == nullptr) return;
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  if (!timeManager) return;
  
  TimeData time = timeManager->getTimeData();
  
  int x = 220, y = 5;
  String monthTitle = "📅 " + String(time.year) + "年" + String(time.month) + "月";
  displayDriver->drawString(x, y, monthTitle, GxEPD_BLACK, GxEPD_WHITE, 2);
  
  const char* weekdays[] = {"日", "一", "二", "三", "四", "五", "六"};
  int startX = x;
  int cellWidth = 35;
  int startY = y + 22;
  
  for (int i = 0; i < 7; i++) {
    displayDriver->drawString(startX + i * cellWidth, startY, weekdays[i], GxEPD_GRAY2, GxEPD_WHITE, 1);
  }
  
  int firstWeekday = DisplayUtils::getFirstWeekdayOfMonth(time.year, time.month);
  int daysInMonth = DisplayUtils::getDaysInMonth(time.year, time.month);
  
  int currentX = startX + firstWeekday * cellWidth;
  int currentY = startY + 14;
  
  for (int day = 1; day <= daysInMonth; day++) {
    if (day == time.day) {
      displayDriver->fillRect(currentX - 1, currentY - 1, cellWidth - 2, 12, GxEPD_BLACK);
      displayDriver->drawString(currentX, currentY, String(day), GxEPD_WHITE, GxEPD_BLACK, 1);
    } else {
      displayDriver->drawString(currentX, currentY, String(day), GxEPD_BLACK, GxEPD_WHITE, 1);
    }
    
    currentX += cellWidth;
    if (currentX > startX + 6 * cellWidth) {
      currentX = startX;
      currentY += 14;
    }
  }
}

void DisplayManager::drawFestival_3_7inch() {
  if (displayDriver == nullptr) return;
  
  int x = 220, y = 130;
  displayDriver->drawString(x, y, "🎉 节日", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(x, y + 14, "🌸 春分 (3月21日)", GxEPD_BLACK, GxEPD_WHITE, 1);
}

void DisplayManager::drawAlmanac_3_7inch() {
  if (displayDriver == nullptr) return;
  
  int x = 220, y = 165;
  displayDriver->drawString(x, y, "📜 黄历", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(x, y + 14, "宜：祭祀 祈福", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(x, y + 28, "忌：嫁娶 出行", GxEPD_RED, GxEPD_WHITE, 1);
}

#endif  // INKCLOCK_UI_3_7INCH
