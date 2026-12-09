/**
 * @file display_ui_7_5inch.cpp
 * @brief 7.5 寸墨水屏 (800x480) 的界面绘制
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

#if INKCLOCK_UI_7_5INCH

void DisplayManager::drawUI_7_5inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 清屏
  displayDriver->fillRect(0, 0, width, height, GxEPD_WHITE);
  
  // 计算左右面板位置
  leftPanelWidth = width * 0.45;
  int rightPanelX = leftPanelWidth;
  
  // 绘制左侧面板背景
  displayDriver->fillRect(0, 0, leftPanelWidth, height, GxEPD_WHITE);
  displayDriver->drawLine(leftPanelWidth, 0, leftPanelWidth, height, GxEPD_GRAY2);
  
  // 绘制右侧面板背景（浅灰色）
  displayDriver->fillRect(rightPanelX, 0, width - rightPanelX, height, GxEPD_GRAY2);
  
  // 绘制左侧内容
  drawLeftPanel_7_5inch();
  
  // 绘制右侧内容
  drawRightPanel_7_5inch();
  
  // 刷新显示
  displayDriver->update();
}

void DisplayManager::drawLeftPanel_7_5inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  int x = 20, y = 20;
  
  // 状态栏
  drawStatusBar_7_5inch();
  y = 50;
  
  // 时间显示（64px 粗体）
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  if (timeManager) {
    TimeData time = timeManager->getTimeData();
    String timeStr = DisplayUtils::padStart(String(time.hour), 2, '0') + ":" + DisplayUtils::padStart(String(time.minute), 2, '0') + ":" + DisplayUtils::padStart(String(time.second), 2, '0');
    displayDriver->drawString(x, y, timeStr, GxEPD_BLACK, GxEPD_WHITE, 6);
  }
  
  // 日期和农历（16px）
  y += 70;
  drawDate_7_5inch(x, y);
  
  // 天气区域（蓝色渐变背景）
  y += 30;
  drawWeather_7_5inch(x, y);
  
  // 传感器区域（绿色渐变背景）
  y += 100;
  drawSensor_7_5inch(x, y);
}

void DisplayManager::drawStatusBar_7_5inch() {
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
  
  int x = 20, y = 20;
  
  // 绘制电池图标 (32x16px)
  displayDriver->drawRect(x, y, 32, 16, GxEPD_BLACK);
  displayDriver->drawRect(x + 32, y + 4, 3, 8, GxEPD_BLACK);
  
  // 绘制电量
  int levelWidth = 26 * percentage / 100;
  displayDriver->fillRect(x + 3, y + 3, levelWidth, 10, GxEPD_BLACK);
  
  // 绘制百分比文字
  displayDriver->drawString(x + 38, y + 2, String(percentage) + "%", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  // 绘制消息数量
  if (messageCount > 0) {
    displayDriver->drawString(x + 90, y + 2, "🔔 " + String(messageCount) + "条", GxEPD_BLACK, GxEPD_WHITE, 2);
  }
}

void DisplayManager::drawDate_7_5inch(int x, int y) {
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
  
  // 农历日期
  String lunarStr = "";
  if (lunarManager) {
    LunarInfo lunar = lunarManager->getLunarInfo(time.year, time.month, time.day);
    lunarStr = " | " + lunar.lunarMonth + "月" + lunar.lunarDay;
  }
  
  displayDriver->drawString(x, y, dateStr + " " + weekStr + lunarStr, GxEPD_BLACK, GxEPD_WHITE, 2);
}

void DisplayManager::drawWeather_7_5inch(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto weatherManager = DependencyInjectionContainer::getInstance()->getWeatherManager();
  if (!weatherManager) {
    return;
  }
  
  WeatherData weather = weatherManager->getWeatherData();
  
  // 绘制背景框（蓝色渐变效果用单色代替）
  displayDriver->fillRect(x, y, 320, 100, GxEPD_GRAY2);
  displayDriver->drawRect(x, y, 320, 100, GxEPD_BLUE);
  
  // 城市
  displayDriver->drawString(x + 10, y + 5, "📍 北京市", GxEPD_BLUE, GxEPD_WHITE, 2);
  
  // 当前温度（32px 粗体）
  displayDriver->drawString(x + 10, y + 25, String(weather.temp, 0) + "°C", GxEPD_BLACK, GxEPD_WHITE, 4);
  
  // 天气状况
  displayDriver->drawString(x + 10, y + 60, weather.condition, GxEPD_GRAY2, GxEPD_WHITE, 2);
  
  // 天气预报（三天横向排列）
  int forecastX = x + 150;
  for (int i = 0; i < 3; i++) {
    ForecastData forecast = weatherManager->getForecastData(i);
    if (forecast.date.length() > 0) {
      String dayStr = (i == 0) ? "今天" : ((i == 1) ? "明天" : "后天");
      String icon = weatherManager->getWeatherIcon(forecast.condition);
      displayDriver->drawString(forecastX + i * 55, y + 5, dayStr, GxEPD_GRAY2, GxEPD_WHITE, 1);
      displayDriver->drawString(forecastX + i * 55, y + 20, icon, GxEPD_BLACK, GxEPD_WHITE, 3);
      displayDriver->drawString(forecastX + i * 55, y + 50, String(forecast.tempDay, 0) + "°", GxEPD_BLUE, GxEPD_WHITE, 2);
    }
  }
}

void DisplayManager::drawSensor_7_5inch(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto sensorManager = DependencyInjectionContainer::getInstance()->getSensorManager();
  if (!sensorManager) {
    return;
  }
  
  SensorData sensor = sensorManager->getSensorData();
  
  // 绘制背景框（绿色渐变效果用单色代替）
  displayDriver->fillRect(x, y, 320, 80, GxEPD_GRAY2);
  displayDriver->drawRect(x, y, 320, 80, GxEPD_BLACK);
  
  // 标题
  displayDriver->drawString(x + 10, y + 5, "🌡️ 室内环境", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  // 传感器数据（3 列）
  displayDriver->drawString(x + 10, y + 30, "温度", GxEPD_GRAY2, GxEPD_WHITE, 1);
  displayDriver->drawString(x + 10, y + 48, String(sensor.temperature, 1) + "°C", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  displayDriver->drawString(x + 110, y + 30, "湿度", GxEPD_GRAY2, GxEPD_WHITE, 1);
  displayDriver->drawString(x + 110, y + 48, String(sensor.humidity, 0) + "%", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  displayDriver->drawString(x + 210, y + 30, "空气质量", GxEPD_GRAY2, GxEPD_WHITE, 1);
  displayDriver->drawString(x + 210, y + 48, "优", GxEPD_BLACK, GxEPD_WHITE, 2);
}

void DisplayManager::drawRightPanel_7_5inch() {
  if (displayDriver == nullptr) {
    return;
  }
  
  int x = leftPanelWidth + 20, y = 20;
  
  // 日历
  drawCalendar_7_5inch(x, y);
  y += 200;
  
  // 节日
  drawFestival_7_5inch(x, y);
  y += 60;
  
  // 黄历
  drawAlmanac_7_5inch(x, y);
  y += 60;
  
  // 股票信息
  drawStockInfo_7_5inch(x, y);
  y += 80;
  
  // 消息通知
  drawMessageInfo_7_5inch(x, y);
  y += 60;
  
  // 系统状态
  drawSystemStatus_7_5inch(x, y);
}

void DisplayManager::drawStockInfo_7_5inch(int x, int y) {
  if (displayDriver == nullptr) return;
  
  auto stockManager = DependencyInjectionContainer::getInstance()->getStockManager();
  
  // 绘制股票标题
  displayDriver->drawString(x, y, "📈 股票", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  // 示例股票数据（实际应从股票管理器获取）
  int stockY = y + 20;
  displayDriver->drawString(x, stockY, "上证指数: 3200.50 +0.8%", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(x, stockY + 15, "深证成指: 10500.20 +1.2%", GxEPD_BLACK, GxEPD_WHITE, 1);
}

void DisplayManager::drawMessageInfo_7_5inch(int x, int y) {
  if (displayDriver == nullptr) return;
  
  auto messageManager = DependencyInjectionContainer::getInstance()->getMessageManager();
  int messageCount = 0;
  if (messageManager) {
    messageCount = messageManager->getUnreadMessageCount();
  }
  
  // 绘制消息标题
  displayDriver->drawString(x, y, "🔔 消息", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  // 消息数量
  int messageY = y + 20;
  displayDriver->drawString(x, messageY, "未读消息: " + String(messageCount) + "条", GxEPD_BLACK, GxEPD_WHITE, 1);
}

void DisplayManager::drawSystemStatus_7_5inch(int x, int y) {
  if (displayDriver == nullptr) return;
  
  auto powerManager = DependencyInjectionContainer::getInstance()->getPowerManager();
  int batteryPercentage = 100;
  bool isCharging = false;
  if (powerManager) {
    batteryPercentage = powerManager->getBatteryPercentage();
    isCharging = powerManager->getChargingStatus();
  }
  
  // 绘制系统状态标题
  displayDriver->drawString(x, y, "⚙️ 系统", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  // 系统信息
  int statusY = y + 20;
  displayDriver->drawString(x, statusY, "电量: " + String(batteryPercentage) + "% " + (isCharging ? "充电中" : ""), GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(x, statusY + 15, "网络: 已连接", GxEPD_BLACK, GxEPD_WHITE, 1);
  displayDriver->drawString(x, statusY + 30, "版本: v1.0.0", GxEPD_BLACK, GxEPD_WHITE, 1);
}

void DisplayManager::drawCalendar_7_5inch(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  if (!timeManager) {
    return;
  }
  
  TimeData time = timeManager->getTimeData();
  
  // 绘制日历标题
  String monthTitle = "📅 " + String(time.year) + "年" + String(time.month) + "月";
  displayDriver->drawString(x, y, monthTitle, GxEPD_BLACK, GxEPD_WHITE, 3);
  
  // 绘制星期标题
  const char* weekdays[] = {"日", "一", "二", "三", "四", "五", "六"};
  int startX = x;
  int cellWidth = 50;
  int cellHeight = 35;
  int startY = y + 30;
  
  for (int i = 0; i < 7; i++) {
    displayDriver->drawString(startX + i * cellWidth, startY, weekdays[i], GxEPD_GRAY2, GxEPD_WHITE, 1);
  }
  
  // 计算当月第一天是星期几和总天数
  int firstWeekday = DisplayUtils::getFirstWeekdayOfMonth(time.year, time.month);
  int daysInMonth = DisplayUtils::getDaysInMonth(time.year, time.month);
  
  // 绘制日期
  int currentX = startX + firstWeekday * cellWidth;
  int currentY = startY + 20;
  
  for (int day = 1; day <= daysInMonth; day++) {
    if (day == time.day) {
      // 今天：反色显示
      displayDriver->fillRect(currentX - 2, currentY - 2, cellWidth - 2, cellHeight, GxEPD_BLACK);
      displayDriver->drawString(currentX, currentY, String(day), GxEPD_WHITE, GxEPD_BLACK, 2);
    } else {
      displayDriver->drawString(currentX, currentY, String(day), GxEPD_BLACK, GxEPD_WHITE, 2);
    }
    
    currentX += cellWidth;
    if (currentX > startX + 6 * cellWidth) {
      currentX = startX;
      currentY += cellHeight;
    }
  }
}

void DisplayManager::drawFestival_7_5inch(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  if (!timeManager) {
    return;
  }
  
  TimeData time = timeManager->getTimeData();
  
  // 绘制节日标题
  displayDriver->drawString(x, y, "🎉 节日", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  // 示例节日数据（实际应从节日管理器获取）
  int festivalY = y + 20;
  
  // 春分示例
  displayDriver->drawString(x, festivalY, "🌸 春分 (3 月 21 日)", GxEPD_BLACK, GxEPD_WHITE, 1);
  festivalY += 15;
  
  // 清明示例
  displayDriver->drawString(x, festivalY, "🎊 清明 (4 月 5 日)", GxEPD_BLACK, GxEPD_WHITE, 1);
}

void DisplayManager::drawAlmanac_7_5inch(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  auto lunarManager = DependencyInjectionContainer::getInstance()->getLunarManager();
  if (!lunarManager) {
    return;
  }
  
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  if (!timeManager) {
    return;
  }
  
  TimeData time = timeManager->getTimeData();
  LunarInfo lunar = lunarManager->getLunarInfo(time.year, time.month, time.day);
  
  // 绘制黄历标题
  displayDriver->drawString(x, y, "📜 黄历", GxEPD_BLACK, GxEPD_WHITE, 2);
  
  // 绘制宜忌
  int almanacY = y + 20;
  
  // 示例宜忌（实际应从农历管理器获取）
  String goodItems = "宜：祭祀 祈福 求嗣";
  String badItems = "忌：嫁娶 出行 动土";
  
  displayDriver->drawString(x, almanacY, goodItems, GxEPD_BLACK, GxEPD_WHITE, 1);
  almanacY += 15;
  displayDriver->drawString(x, almanacY, badItems, GxEPD_RED, GxEPD_WHITE, 1);
}

#endif  // INKCLOCK_UI_7_5INCH
