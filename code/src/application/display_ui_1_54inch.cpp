/**
 * @file display_ui_1_54inch.cpp
 * @brief 1.54 寸墨水屏 (200x200) 的界面绘制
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

#if INKCLOCK_UI_1_54INCH

void DisplayManager::drawUI_1_54inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  displayDriver->fillRect(0, 0, width, height, GxEPD_WHITE);
  
  drawStatusBar_1_54inch();
  drawTime_1_54inch();
  drawDate_1_54inch();
  drawWeather_1_54inch();
  drawSensor_1_54inch();
  
  displayDriver->update();
}

void DisplayManager::drawStatusBar_1_54inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto powerManager = DependencyInjectionContainer::getInstance()->getPowerManager();
  auto messageManager = DependencyInjectionContainer::getInstance()->getMessageManager();
  
  if (!powerManager || !messageManager) {
    return;
  }
  
  int percentage = powerManager->getBatteryPercentage();
  int messageCount = messageManager->getUnreadMessageCount();
  
  int x = 2, y = 2;
  displayDriver->drawRect(x, y, 14, 7, GxEPD_BLACK);
  displayDriver->drawRect(x + 14, y + 2, 2, 3, GxEPD_BLACK);
  
  int levelWidth = 10 * percentage / 100;
  displayDriver->fillRect(x + 2, y + 2, levelWidth, 3, GxEPD_BLACK);
  
  displayDriver->drawString(x + 18, y, String(percentage) + "%", GxEPD_BLACK, GxEPD_WHITE, 1);
  
  if (messageCount > 0) {
    displayDriver->drawString(x + 45, y, "🔔" + String(messageCount), GxEPD_BLACK, GxEPD_WHITE, 1);
  }
  
  displayDriver->drawLine(0, 10, width, 10, GxEPD_GRAY2);
}

void DisplayManager::drawTime_1_54inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  if (!timeManager) {
    return;
  }
  
  TimeData time = timeManager->getTimeData();
  String timeStr = DisplayUtils::padStart(String(time.hour), 2, '0') + ":" + DisplayUtils::padStart(String(time.minute), 2, '0');
  
  displayDriver->drawString(0, 14, timeStr, GxEPD_BLACK, GxEPD_WHITE, 3);
}

void DisplayManager::drawDate_1_54inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  auto lunarManager = DependencyInjectionContainer::getInstance()->getLunarManager();
  
  if (!timeManager) {
    return;
  }
  
  TimeData time = timeManager->getTimeData();
  
  String dateStr = DisplayUtils::padStart(String(time.month), 2, '0') + "-" + DisplayUtils::padStart(String(time.day), 2, '0');
  String weekStr = getWeekString(time.weekday);
  displayDriver->drawString(0, 40, dateStr + " " + weekStr, GxEPD_BLACK, GxEPD_WHITE, 1);
  
  if (lunarManager) {
    LunarInfo lunar = lunarManager->getLunarInfo(time.year, time.month, time.day);
    displayDriver->drawString(0, 52, lunar.lunarMonth + lunar.lunarDay, GxEPD_GRAY2, GxEPD_WHITE, 1);
  }
}

void DisplayManager::drawWeather_1_54inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto weatherManager = DependencyInjectionContainer::getInstance()->getWeatherManager();
  if (!weatherManager) {
    return;
  }
  
  WeatherData weather = weatherManager->getWeatherData();
  
  displayDriver->drawString(0, 65, String(weather.temp, 0) + "°C", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  ForecastData forecast = weatherManager->getForecastData(0);
  if (forecast.date.length() > 0) {
    String icon = weatherManager->getWeatherIcon(forecast.condition);
    displayDriver->drawString(50, 65, icon, GxEPD_BLACK, GxEPD_WHITE, 2);
  }
}

void DisplayManager::drawSensor_1_54inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto sensorManager = DependencyInjectionContainer::getInstance()->getSensorManager();
  if (!sensorManager) {
    return;
  }
  
  SensorData sensor = sensorManager->getSensorData();
  
  displayDriver->drawLine(0, height - 16, width, height - 16, GxEPD_GRAY2);
  
  int y = height - 12;
  if (sensor.valid) {
    displayDriver->drawString(5, y, "🌡️" + String(sensor.temperature, 1) + "°", GxEPD_BLACK, GxEPD_WHITE, 1);
    displayDriver->drawString(width / 2, y, "💧" + String(sensor.humidity, 0) + "%", GxEPD_BLACK, GxEPD_WHITE, 1);
  } else {
    displayDriver->drawString(5, y, "传感器数据无效", GxEPD_GRAY2, GxEPD_WHITE, 1);
  }
}

#endif  // INKCLOCK_UI_1_54INCH
