/**
 * @file display_ui_2_9inch.cpp
 * @brief 2.9 寸墨水屏 (296x128) 的界面绘制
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

#if INKCLOCK_UI_2_9INCH

void DisplayManager::drawUI_2_9inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 清屏
  displayDriver->fillRect(0, 0, width, height, GxEPD_WHITE);
  
  // 绘制各个组件
  drawStatusBar_2_9inch();
  drawTime_2_9inch();
  drawDate_2_9inch();
  drawWeather_2_9inch();
  drawSensor_2_9inch();
  
  // 刷新显示
  displayDriver->update();
}

void DisplayManager::drawStatusBar_2_9inch() {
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
  
  // 绘制电池图标 (18x9px)
  int x = 2, y = 2;
  displayDriver->drawRect(x, y, 18, 9, GxEPD_BLACK);
  displayDriver->drawRect(x + 18, y + 2, 2, 5, GxEPD_BLACK);
  
  // 绘制电量
  int levelWidth = 14 * percentage / 100;
  displayDriver->fillRect(x + 2, y + 2, levelWidth, 5, GxEPD_BLACK);
  
  // 绘制百分比文字
  displayDriver->drawString(x + 22, y, String(percentage) + "%", GxEPD_BLACK, GxEPD_WHITE, 1);
  
  // 绘制消息数量
  if (messageCount > 0) {
    displayDriver->drawString(x + 50, y, "🔔 " + String(messageCount), GxEPD_BLACK, GxEPD_WHITE, 1);
  }
  
  // 绘制分隔线
  displayDriver->drawLine(0, 13, width, 13, GxEPD_GRAY2);
}

void DisplayManager::drawTime_2_9inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  if (!timeManager) {
    return;
  }
  
  TimeData time = timeManager->getTimeData();
  String timeStr = DisplayUtils::padStart(String(time.hour), 2, '0') + ":" + DisplayUtils::padStart(String(time.minute), 2, '0');
  
  // 绘制时间 (22px 粗体)
  displayDriver->drawString(0, 18, timeStr, GxEPD_BLACK, GxEPD_WHITE, 3);
}

void DisplayManager::drawDate_2_9inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  auto lunarManager = DependencyInjectionContainer::getInstance()->getLunarManager();
  
  if (!timeManager) {
    return;
  }
  
  TimeData time = timeManager->getTimeData();
  
  // 公历日期
  String dateStr = String(time.year) + "-" + DisplayUtils::padStart(String(time.month), 2, '0') + "-" + DisplayUtils::padStart(String(time.day), 2, '0');
  String weekStr = getWeekString(time.weekday);
  displayDriver->drawString(0, 45, dateStr + " " + weekStr, GxEPD_BLACK, GxEPD_WHITE, 1);
  
  // 农历日期
  if (lunarManager) {
    LunarInfo lunar = lunarManager->getLunarInfo(time.year, time.month, time.day);
    displayDriver->drawString(0, 56, lunar.lunarMonth + "月" + lunar.lunarDay, GxEPD_GRAY2, GxEPD_WHITE, 1);
  }
}

void DisplayManager::drawWeather_2_9inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto weatherManager = DependencyInjectionContainer::getInstance()->getWeatherManager();
  if (!weatherManager) {
    return;
  }
  
  WeatherData weather = weatherManager->getWeatherData();
  
  // 绘制当前温度 (14px 粗体)
  displayDriver->drawString(0, 65, String(weather.temp, 0) + "°C", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  // 绘制天气预报（三天横向排列）
  int forecastY = 85;
  for (int i = 0; i < 3 && i < 3; i++) {
    ForecastData forecast = weatherManager->getForecastData(i);
    if (forecast.date.length() > 0) {
      int x = i * 95;
      String icon = weatherManager->getWeatherIcon(forecast.condition);
      displayDriver->drawString(x, forecastY, icon, GxEPD_BLACK, GxEPD_WHITE, 2);
      displayDriver->drawString(x + 20, forecastY, String(forecast.tempDay, 0) + "°", GxEPD_BLUE, GxEPD_WHITE, 1);
    }
  }
}

void DisplayManager::drawSensor_2_9inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto sensorManager = DependencyInjectionContainer::getInstance()->getSensorManager();
  if (!sensorManager) {
    return;
  }
  
  SensorData sensor = sensorManager->getSensorData();
  
  // 绘制分隔线
  displayDriver->drawLine(0, height - 22, width, height - 22, GxEPD_GRAY2);
  
  // 绘制传感器数据（底部横向三列）
  int y = height - 18;
  if (sensor.valid) {
    displayDriver->drawString(5, y, "🌡️" + String(sensor.temperature, 1) + "°", GxEPD_BLACK, GxEPD_WHITE, 1);
    displayDriver->drawString(width / 3, y, "💧" + String(sensor.humidity, 0) + "%", GxEPD_BLACK, GxEPD_WHITE, 1);
    displayDriver->drawString(width * 2 / 3, y, "🌿优", GxEPD_BLACK, GxEPD_WHITE, 1);
  } else {
    displayDriver->drawString(5, y, "传感器数据无效", GxEPD_GRAY2, GxEPD_WHITE, 1);
  }
}

#endif  // INKCLOCK_UI_2_9INCH
