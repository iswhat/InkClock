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

// ---- drawHeader (from display_manager.cpp) ----
void DisplayManager::drawHeader(String title) {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 根据屏幕尺寸动态调整标题栏高度
  int headerHeight;
  int textSize;
  int cursorX, cursorY;
  
  if (height < 400) {
    // 小屏幕
    headerHeight = 30;
    textSize = 2;
    cursorX = 15;
    cursorY = 20;
  } else {
    // 大屏幕
    headerHeight = 40;
    textSize = 3;
    cursorX = 20;
    cursorY = 28;
  }
  
  // 绘制标题栏背景
  displayDriver->fillRect(0, 0, width, headerHeight, GxEPD_BLACK);
  
  // 绘制标题
  displayDriver->drawString(cursorX, cursorY, title, GxEPD_WHITE, GxEPD_BLACK, textSize);
}

// ---- drawFooter (from display_manager.cpp) ----
void DisplayManager::drawFooter() {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 根据屏幕尺寸动态调整页脚位置和字体大小
  int textSize;
  int cursorX, cursorY;
  
  if (height < 400) {
    // 小屏幕
    textSize = 1;
    cursorX = 15;
    cursorY = height - 10;
  } else {
    // 大屏幕
    textSize = 1;
    cursorX = 20;
    cursorY = height - 20;
  }
  
  // 绘制页脚
  displayDriver->drawString(cursorX, cursorY, "家用网络智能墨水屏万年历 v1.0", GxEPD_GRAY2, GxEPD_WHITE, textSize);
}

// ---- clearScreen (from display_manager.cpp) ----
void DisplayManager::clearScreen() {
  if (displayDriver == nullptr) {
    return;
  }
  
  displayDriver->clear();
}

// ---- drawMessageNotificationContent (from display_manager.cpp) ----
void DisplayManager::drawMessageNotificationContent(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 绘制消息通知标题
  int titleSize = height < 400 ? 3 : 4;
  displayDriver->drawString(x, y, "新消息通知", GxEPD_RED, GxEPD_WHITE, titleSize);
  
  // 获取最新的消息（使用缓存）
  int messageCount = cachedUnreadMessageCount;
  displayDriver->drawString(x, y + (height < 400 ? 30 : 50), String(messageCount) + "条未读消息", GxEPD_BLACK, GxEPD_WHITE, height < 400 ? 2 : 3);
  
  // 绘制消息列表
  int messageY = y + (height < 400 ? 60 : 100);
  int messageItemHeight = height < 400 ? 40 : 60;
  
  // 这里假设MessageManager有获取消息列表的方法
  // 实际项目中需要根据具体实现调整
  auto messageManager = DependencyInjectionContainer::getInstance()->getMessageManager();
  for (int i = 0; i < min(messageCount, 5); i++) {
    // 绘制消息标题和摘要
    String message = "消息 " + String(i + 1);
    String time = "刚刚";
    MessagePriority priority = MESSAGE_PRIORITY_NORMAL;
    
    // 尝试获取实际的消息优先级
    if (messageManager && i < messageManager->getMessageCount()) {
      MessageData msgData = messageManager->getMessage(String(i + 1));
      if (msgData.valid) {
        priority = msgData.priority;
      }
    }
    
    drawMessageItem(x, messageY, message, time, priority);
    messageY += messageItemHeight;
  }
  
  // 绘制提示信息
  displayDriver->drawString(x, height - 30, "点击按钮切换回日历", GxEPD_GRAY2, GxEPD_WHITE, height < 400 ? 1 : 2);
}

// ---- drawDigitalClock (from display_manager.cpp) ----
void DisplayManager::drawDigitalClock(int x, int y, String time, String date) {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 根据当前主题获取字体大小
  int clockSize, dateSize;
  
  if (height < 400) {
    // 小屏幕
    clockSize = 4;
    dateSize = 1;
  } else {
    // 大屏幕
    clockSize = 7;
    dateSize = 2;
  }
  
  // 绘制时间
  displayDriver->drawString(x, y, time, GxEPD_BLACK, GxEPD_WHITE, clockSize);
  
  // 绘制日期
  if (dateSize > 0) {
    int dateY = height < 400 ? y + 50 + (clockSize - 5) * 8 : y + 90 + (clockSize - 8) * 12;
    displayDriver->drawString(x, dateY, date, GxEPD_RED, GxEPD_WHITE, dateSize);
  }
}

// ---- drawAnalogClock (from display_manager.cpp) ----
void DisplayManager::drawAnalogClock(int x, int y, int hour, int minute, int second, int millisecond, int radius) {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 时钟半径（外部未指定时按屏幕高度推断）
  if (radius <= 0) {
    radius = height < 400 ? 40 : 60;
  }
  
  // 绘制时钟外圆
  displayDriver->drawRect(x - radius, y - radius, radius * 2, radius * 2, GxEPD_BLACK);
  
  // 绘制时钟刻度
  for (int i = 0; i < 12; i++) {
    float angle = i * PI / 6 - PI / 2;
    int x1 = x + cos(angle) * (radius - 5);
    int y1 = y + sin(angle) * (radius - 5);
    int x2 = x + cos(angle) * radius;
    int y2 = y + sin(angle) * radius;
    displayDriver->drawLine(x1, y1, x2, y2, GxEPD_BLACK);
  }
  
  // 计算精确的角度（支持平滑动画）
  float totalSeconds = hour * 3600 + minute * 60 + second + millisecond / 1000.0;
  float hourAngle = (totalSeconds / 43200.0) * 2 * PI - PI / 2;
  float minuteAngle = (totalSeconds / 3600.0) * 2 * PI - PI / 2;
  float secondAngle = (totalSeconds / 60.0) * 2 * PI - PI / 2;
  
  // 绘制时针
  int hourX = x + cos(hourAngle) * (radius - 20);
  int hourY = y + sin(hourAngle) * (radius - 20);
  displayDriver->drawLine(x, y, hourX, hourY, GxEPD_BLACK);
  
  // 绘制分针
  int minuteX = x + cos(minuteAngle) * (radius - 10);
  int minuteY = y + sin(minuteAngle) * (radius - 10);
  displayDriver->drawLine(x, y, minuteX, minuteY, GxEPD_BLACK);
  
  // 绘制秒针 - 仅当showSeconds为true时显示
  if (showSeconds) {
    int secondX = x + cos(secondAngle) * (radius - 5);
    int secondY = y + sin(secondAngle) * (radius - 5);
    displayDriver->drawLine(x, y, secondX, secondY, GxEPD_RED);
  }
  
  // 绘制中心点
  displayDriver->drawRect(x - 2, y - 2, 4, 4, GxEPD_BLACK);
}

// ---- drawTextClock (from display_manager.cpp) ----
void DisplayManager::drawTextClock(int x, int y, int hour, int minute, int second) {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 根据屏幕尺寸设置字体大小
  int textSize = height < 400 ? 2 : 3;
  int lineHeight = height < 400 ? 30 : 40;
  
  // 构建文字时钟内容
  String text;
  
  // 上午/下午
  String period = hour < 12 ? "上午" : "下午";
  
  // 小时转换为12小时制
  int hour12 = hour % 12;
  if (hour12 == 0) hour12 = 12;
  
  // 构建时间文字描述
  text = "现在是" + period + "" + String(hour12) + "点";
  
  if (minute > 0) {
    text += String(minute) + "分";
  }
  
  if (showSeconds && second > 0) {
    text += String(second) + "秒";
  }
  
  // 绘制文字时钟
  displayDriver->drawString(x, y, text, GxEPD_BLACK, GxEPD_WHITE, textSize);
  
  // 绘制时区信息
  String timezoneText = "时区: " + currentTimeZone.abbreviation;
  displayDriver->drawString(x, y + lineHeight, timezoneText, GxEPD_GRAY2, GxEPD_WHITE, textSize - 1);
  
  // 绘制日期信息
  TimeData currentTime = cachedTimeData;
  String dateText = String(currentTime.year) + "年" + 
                    String(currentTime.month) + "月" + 
                    String(currentTime.day) + "日";
  displayDriver->drawString(x, y + lineHeight * 2, dateText, GxEPD_RED, GxEPD_WHITE, textSize - 1);
}

// ---- drawBatteryInfo (from display_manager.cpp) ----
void DisplayManager::drawBatteryInfo(int x, int y, float voltage, int percentage, bool isCharging) {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 根据电量百分比设置不同颜色
  uint16_t batteryColor = GxEPD_BLACK;
  if (percentage < 20) {
    batteryColor = GxEPD_RED;
  } 
  
  int batteryX = x;
  int batteryY = y;
  int batteryWidth = height < 400 ? 30 : 50;
  int batteryHeight = height < 400 ? 15 : 25;
  
  // 绘制电池图标
  displayDriver->drawRect(batteryX, batteryY, batteryWidth, batteryHeight, GxEPD_BLACK);
  displayDriver->drawRect(batteryX + batteryWidth, batteryY + (height < 400 ? 3 : 5), 
                         (height < 400 ? 4 : 6), batteryHeight - (height < 400 ? 6 : 10), GxEPD_BLACK);
  
  // 绘制电池电量
  int batteryLevelWidth = (batteryWidth - (height < 400 ? 4 : 6)) * percentage / 100;
  displayDriver->fillRect(batteryX + (height < 400 ? 2 : 3), batteryY + (height < 400 ? 2 : 3), 
                         batteryLevelWidth, batteryHeight - (height < 400 ? 4 : 6), batteryColor);
  
  // 绘制电量文字
  int textSize = height < 400 ? 2 : 3;
  int textX = batteryX + batteryWidth + (height < 400 ? 10 : 15);
  int textY = y + (height < 400 ? 12 : 20);
  displayDriver->drawString(textX, textY, String(percentage) + "%", batteryColor, GxEPD_WHITE, textSize);
  
  // 绘制充电状态或电压
  int statusY = y + (height < 400 ? 30 : 50);
  displayDriver->drawString(x, statusY, isCharging ? "充电中" : String(voltage, 1) + "V", GxEPD_BLACK, GxEPD_WHITE, height < 400 ? 1 : 2);
}

// ---- drawMessageNotification (from display_manager.cpp) ----
void DisplayManager::drawMessageNotification(int x, int y, int messageCount) {
  if (displayDriver == nullptr) {
    return;
  }
  
  int textSize = height < 400 ? 2 : 3;
  
  if (messageCount > 0) {
    // 检查是否有高优先级消息
    bool hasUrgentMessage = false;
    bool hasHighPriorityMessage = false;
    
    auto messageManager = DependencyInjectionContainer::getInstance()->getMessageManager();
    if (messageManager) {
      for (int i = 0; i < messageCount; i++) {
        MessageData message = messageManager->getMessage(String(i + 1));
        if (message.priority == MESSAGE_PRIORITY_URGENT) {
          hasUrgentMessage = true;
          break;
        } else if (message.priority == MESSAGE_PRIORITY_HIGH) {
          hasHighPriorityMessage = true;
        }
      }
    }
    
    // 根据优先级设置颜色
    uint16_t textColor = GxEPD_RED;
    uint16_t dotColor = GxEPD_RED;
    
    if (hasUrgentMessage) {
      textColor = GxEPD_RED;
      dotColor = GxEPD_RED;
    } else if (hasHighPriorityMessage) {
      textColor = GxEPD_RED;
      dotColor = GxEPD_RED;
    } else {
      textColor = GxEPD_BLACK;
      dotColor = GxEPD_BLACK;
    }
    
    displayDriver->drawString(x, y, String(messageCount) + "条新消息", textColor, GxEPD_WHITE, textSize);
    
    // 绘制圆点提示
    displayDriver->fillRect(x + (height < 400 ? 18 : 27), y - (height < 400 ? 2 : 3), 
                           height < 400 ? 6 : 10, height < 400 ? 6 : 10, dotColor);
  } else {
    displayDriver->drawString(x, y, "无新消息", GxEPD_BLACK, GxEPD_WHITE, textSize);
  }
}

// ---- drawStatusBar (from display_manager.cpp) ----
void DisplayManager::drawStatusBar(int x, int y, float voltage, int percentage, bool isCharging, int messageCount) {
  if (displayDriver == nullptr) {
    return;
  }
  
  int batteryWidth = height < 400 ? 24 : 28;
  int batteryHeight = height < 400 ? 12 : 14;
  int textSize = height < 400 ? 1 : 2;
  
  // 绘制电池图标
  displayDriver->drawRect(x, y, batteryWidth, batteryHeight, GxEPD_BLACK);
  // 电池正极
  displayDriver->drawRect(x + batteryWidth, y + (height < 400 ? 2 : 3), 
                         (height < 400 ? 3 : 4), batteryHeight - (height < 400 ? 4 : 6), GxEPD_BLACK);
  
  // 绘制电池电量
  int batteryLevelWidth = (batteryWidth - (height < 400 ? 4 : 6)) * percentage / 100;
  displayDriver->fillRect(x + (height < 400 ? 2 : 3), y + (height < 400 ? 2 : 3), 
                         batteryLevelWidth, batteryHeight - (height < 400 ? 4 : 6), GxEPD_BLACK);
  
  // 绘制电量百分比文字
  int textX = x + batteryWidth + (height < 400 ? 8 : 10);
  int textY = y + (height < 400 ? 10 : 12);
  displayDriver->drawString(textX, textY, String(percentage) + "%", GxEPD_BLACK, GxEPD_WHITE, textSize);
  
  // 绘制消息数量（在电量右侧）
  if (messageCount > 0) {
    int messageX = textX + (height < 400 ? 40 : 50);
    displayDriver->drawString(messageX, textY, "🔔 " + String(messageCount), GxEPD_BLACK, GxEPD_WHITE, textSize);
  }
}

// ---- drawWeather (from display_manager.cpp) ----
void DisplayManager::drawWeather(int x, int y, String city, String temp, String condition, String humidity, String wind) {
  if (displayDriver == nullptr) {
    return;
  }
  
  int textSize = height < 400 ? 1 : 2;
  int tempSize = height < 400 ? 3 : 4;
  
  // 绘制城市
  displayDriver->drawString(x, y, city, GxEPD_BLACK, GxEPD_WHITE, textSize);
  
  // 绘制当前温度
  displayDriver->drawString(x, y + (height < 400 ? 15 : 25), temp, GxEPD_BLACK, GxEPD_WHITE, tempSize);
  
  // 绘制天气状况
  displayDriver->drawString(x, y + (height < 400 ? 35 : 55), condition, GxEPD_BLACK, GxEPD_WHITE, textSize);
  
  // 绘制天气图标
  String weatherIcon = "☀️";
  ForecastData tomorrow, dayAfter;
  auto weatherManager = DependencyInjectionContainer::getInstance()->getWeatherManager();
  if (weatherManager) {
    weatherIcon = weatherManager->getWeatherIcon(condition);
    tomorrow = weatherManager->getForecastData(1);
    dayAfter = weatherManager->getForecastData(2);
  }
  displayDriver->drawString(x + (height < 400 ? 60 : 120), y + (height < 400 ? 25 : 45), weatherIcon, GxEPD_BLACK, GxEPD_WHITE, tempSize);
  
  // 一行显示今天、明天、后天天气预报（三个并列）
  if (weatherManager && tomorrow.date.length() > 0) {
    int forecastY = y + (height < 400 ? 55 : 85);
    String tomorrowIcon = weatherManager->getWeatherIcon(tomorrow.condition);
    String dayAfterIcon = "☀️";
    if (dayAfter.date.length() > 0) {
      dayAfterIcon = weatherManager->getWeatherIcon(dayAfter.condition);
    }
    
    // 绘制三个预报（一行显示）
    String forecastText = "今天 " + tomorrowIcon + " " + temp + "° | 明天 " + tomorrowIcon + " " + String(tomorrow.tempDay) + "°";
    if (dayAfter.date.length() > 0) {
      forecastText += " | 后天 " + dayAfterIcon + " " + String(dayAfter.tempDay) + "°";
    }
    displayDriver->drawString(x, forecastY, forecastText, GxEPD_BLACK, GxEPD_WHITE, textSize);
  }
  
  // 绘制 5 天温度趋势图表
  int chartY = y + (height < 400 ? 90 : 150);
  int chartWidth = leftPanelWidth - 40;
  int chartHeight = height < 400 ? 60 : 80;
  
  // 获取5天天气预报数据
  float temps[5] = {0};
  float minTemp = 100, maxTemp = -100;
  
  if (weatherManager) {
    for (int i = 0; i < 5; i++) {
      ForecastData forecast = weatherManager->getForecastData(i);
      temps[i] = forecast.tempDay;
      if (temps[i] < minTemp) minTemp = temps[i];
      if (temps[i] > maxTemp) maxTemp = temps[i];
    }
  }
  
  // 计算温度范围（添加一些边距）
  float tempRange = maxTemp - minTemp;
  if (tempRange == 0) tempRange = 10; // 防止除零
  
  // 绘制图表边框
  displayDriver->drawRect(x, chartY, chartWidth, chartHeight, GxEPD_BLACK);
  
  // 绘制温度趋势线
  for (int i = 0; i < 4; i++) {
    if (temps[i] == 0 || temps[i+1] == 0) continue;
    
    int x1 = x + (i * chartWidth) / 4;
    int y1 = chartY + chartHeight - static_cast<int>(((temps[i] - minTemp) / tempRange) * chartHeight);
    int x2 = x + ((i+1) * chartWidth) / 4;
    int y2 = chartY + chartHeight - static_cast<int>(((temps[i+1] - minTemp) / tempRange) * chartHeight);
    
    displayDriver->drawLine(x1, y1, x2, y2, GxEPD_BLACK);
  }
  
  // 绘制温度点
  for (int i = 0; i < 5; i++) {
    if (temps[i] == 0) continue;
    
    int px = x + (i * chartWidth) / 4;
    int py = chartY + chartHeight - static_cast<int>(((temps[i] - minTemp) / tempRange) * chartHeight);
    
    // 绘制点
    displayDriver->drawRect(px - 2, py - 2, 4, 4, GxEPD_BLACK);
    
    // 绘制温度值
    displayDriver->drawString(px - 10, py - 15, String(temps[i], 0) + "°", GxEPD_BLACK, GxEPD_WHITE, textSize - 1);
  }
  
  // 绘制图表标题
  displayDriver->drawString(x, chartY - 20, "5天温度趋势", GxEPD_BLACK, GxEPD_WHITE, textSize - 1);
  
  // 绘制空气质量和紫外线指数
  WeatherData weather;
  int extraInfoY = chartY + chartHeight + 20;
  if (weatherManager) {
    weather = weatherManager->getWeatherData();
    if (weather.airQuality > 0) {
      String aqiText = "空气质量: " + String(weather.airQuality) + " " + weather.airQualityLevel;
      displayDriver->drawString(x, extraInfoY, aqiText, GxEPD_BLACK, GxEPD_WHITE, textSize);
    }
    
    if (weather.uvIndex > 0) {
      String uvText = "紫外线: " + String(weather.uvIndex, 1) + " " + weather.uvIndexLevel;
      displayDriver->drawString(x, extraInfoY + 20, uvText, GxEPD_BLACK, GxEPD_WHITE, textSize);
    }
  }
}

// ---- drawSensorData (from display_manager.cpp) ----
void DisplayManager::drawSensorData(int x, int y, float temperature, float humidity) {
  if (displayDriver == nullptr) {
    return;
  }
  
  int titleSize = height < 400 ? 2 : 3;
  int dataSize = height < 400 ? 1 : 2;
  
  // 更新传感器数据历史记录
  tempHistory[sensorHistoryIndex] = temperature;
  humHistory[sensorHistoryIndex] = humidity;
  sensorHistoryIndex = (sensorHistoryIndex + 1) % MAX_SENSOR_HISTORY;
  
  // 检查传感器数据异常
  checkSensorAnomalies(temperature, humidity);
  
  // 绘制标题
  displayDriver->drawString(x, y, "室内环境监测", GxEPD_BLACK, GxEPD_WHITE, titleSize);
  
  // 绘制温度
  displayDriver->drawString(x, y + (height < 400 ? 30 : 50), "温度: " + String(temperature) + "°C", 
                         GxEPD_BLACK, GxEPD_WHITE, dataSize);
  
  // 绘制湿度
  displayDriver->drawString(x, y + (height < 400 ? 50 : 90), "湿度: " + String(humidity) + "%", 
                         GxEPD_BLACK, GxEPD_WHITE, dataSize);
  
  // 绘制气体传感器数据
  int gasLevel = 0;
  auto sensorManager = DependencyInjectionContainer::getInstance()->getSensorManager();
  if (sensorManager) {
    gasLevel = sensorManager->getGasLevel();
  }
  String gasStatus = "正常";
  uint16_t gasColor = GxEPD_BLACK;
  if (gasLevel > 800) {
    gasStatus = "异常";
    gasColor = GxEPD_RED;
  } else if (gasLevel > 500) {
    gasStatus = "警告";
    gasColor = GxEPD_RED;
  }
  displayDriver->drawString(x, y + (height < 400 ? 70 : 130), "空气质量: " + gasStatus, 
                         gasColor, GxEPD_WHITE, dataSize);
  
  // 绘制光照强度
  int lightLevel = 0;
  if (sensorManager) {
    lightLevel = sensorManager->getLightLevel();
  }
  String lightStatus = "暗";
  if (lightLevel > 500) {
    lightStatus = "亮";
  } else if (lightLevel > 200) {
    lightStatus = "中等";
  }
  displayDriver->drawString(x, y + (height < 400 ? 90 : 170), "光照: " + lightStatus, 
                         GxEPD_BLACK, GxEPD_WHITE, dataSize);
  
  // 绘制人体感应
  bool motionDetected = false;
  if (sensorManager) {
    motionDetected = sensorManager->getMotionDetected();
  }
  displayDriver->drawString(x, y + (height < 400 ? 110 : 210), String("人体感应: ") + (motionDetected ? "有人" : "无人"), 
                         GxEPD_BLACK, GxEPD_WHITE, dataSize);
  
  // 绘制火焰检测
  bool flameDetected = false;
  if (sensorManager) {
    flameDetected = sensorManager->getFlameDetected();
  }
  uint16_t flameColor = GxEPD_BLACK;
  if (flameDetected) {
    flameColor = GxEPD_RED;
  }
  displayDriver->drawString(x, y + (height < 400 ? 130 : 250), String("火焰检测: ") + (flameDetected ? "检测到" : "未检测到"), 
                         flameColor, GxEPD_WHITE, dataSize);
  
  // 绘制传感器数据趋势图表
  int chartY = y + (height < 400 ? 150 : 290);
  int chartWidth = leftPanelWidth - 40;
  int chartHeight = height < 400 ? 60 : 80;
  
  // 计算温度范围
  float minTemp = 100, maxTemp = -100;
  float minHum = 100, maxHum = -100;
  
  for (int i = 0; i < MAX_SENSOR_HISTORY; i++) {
    if (tempHistory[i] < minTemp) minTemp = tempHistory[i];
    if (tempHistory[i] > maxTemp) maxTemp = tempHistory[i];
    if (humHistory[i] < minHum) minHum = humHistory[i];
    if (humHistory[i] > maxHum) maxHum = humHistory[i];
  }
  
  // 添加一些边距
  minTemp -= 2;
  maxTemp += 2;
  minHum -= 5;
  maxHum += 5;
  
  // 计算温度和湿度范围（防止除零）
  float tempRange = maxTemp - minTemp;
  if (tempRange == 0) tempRange = 10;
  
  float humRange = maxHum - minHum;
  if (humRange == 0) humRange = 20;
  
  // 绘制图表边框
  displayDriver->drawRect(x, chartY, chartWidth, chartHeight, GxEPD_BLACK);
  
  // 绘制温度趋势线
  for (int i = 0; i < MAX_SENSOR_HISTORY - 1; i++) {
    int x1 = x + (i * chartWidth) / (MAX_SENSOR_HISTORY - 1);
    int y1 = chartY + chartHeight - static_cast<int>(((tempHistory[i] - minTemp) / tempRange) * chartHeight);
    int x2 = x + ((i+1) * chartWidth) / (MAX_SENSOR_HISTORY - 1);
    int y2 = chartY + chartHeight - static_cast<int>(((tempHistory[i+1] - minTemp) / tempRange) * chartHeight);
    
    displayDriver->drawLine(x1, y1, x2, y2, GxEPD_RED);
  }
  
  // 绘制湿度趋势线
  for (int i = 0; i < MAX_SENSOR_HISTORY - 1; i++) {
    int x1 = x + (i * chartWidth) / (MAX_SENSOR_HISTORY - 1);
    int y1 = chartY + chartHeight - static_cast<int>(((humHistory[i] - minHum) / humRange) * chartHeight);
    int x2 = x + ((i+1) * chartWidth) / (MAX_SENSOR_HISTORY - 1);
    int y2 = chartY + chartHeight - static_cast<int>(((humHistory[i+1] - minHum) / humRange) * chartHeight);
    
    displayDriver->drawLine(x1, y1, x2, y2, GxEPD_BLUE);
  }
  
  // 绘制温度点
  for (int i = 0; i < MAX_SENSOR_HISTORY; i++) {
    int px = x + (i * chartWidth) / (MAX_SENSOR_HISTORY - 1);
    int py = chartY + chartHeight - static_cast<int>(((tempHistory[i] - minTemp) / tempRange) * chartHeight);
    
    displayDriver->drawRect(px - 2, py - 2, 4, 4, GxEPD_RED);
  }
  
  // 绘制湿度点
  for (int i = 0; i < MAX_SENSOR_HISTORY; i++) {
    int px = x + (i * chartWidth) / (MAX_SENSOR_HISTORY - 1);
    int py = chartY + chartHeight - static_cast<int>(((humHistory[i] - minHum) / humRange) * chartHeight);
    
    displayDriver->drawRect(px - 1, py - 1, 2, 2, GxEPD_BLUE);
  }
  
  // 绘制图表标题
  displayDriver->drawString(x, chartY - 20, "温湿度趋势", GxEPD_BLACK, GxEPD_WHITE, dataSize);
  
  // 绘制图例
  displayDriver->fillRect(x + chartWidth - 60, chartY - 15, 8, 8, GxEPD_RED);
  displayDriver->drawString(x + chartWidth - 50, chartY - 15, "温度", GxEPD_BLACK, GxEPD_WHITE, dataSize - 1);
  
  displayDriver->fillRect(x + chartWidth - 30, chartY - 15, 8, 8, GxEPD_BLUE);
  displayDriver->drawString(x + chartWidth - 20, chartY - 15, "湿度", GxEPD_BLACK, GxEPD_WHITE, dataSize - 1);
}

// ---- setTimeZone (from display_manager.cpp) ----
void DisplayManager::setTimeZone(const TimeZone& tz) {
  currentTimeZone = tz;
  DEBUG_PRINTLN("时区已设置: " + tz.name + " (" + tz.abbreviation + ")");
  updateDisplay();
}

// ---- getCurrentTimeZone (from display_manager.cpp) ----
DisplayManager::TimeZone DisplayManager::getCurrentTimeZone() const {
  return currentTimeZone;
}

// ---- autoDetectTimeZone (from display_manager.cpp) ----
void DisplayManager::autoDetectTimeZone() {
  // 自动检测时区（简化实现）
  // 实际项目中可以通过网络或系统时间获取时区信息
  TimeZone defaultTz = {"中国标准时间", "CST", 8, false};
  setTimeZone(defaultTz);
  autoTimeZoneEnabled = true;
  DEBUG_PRINTLN("时区已自动检测并设置");
}

// ---- drawMessageItem (from display_manager.cpp) ----
void DisplayManager::drawMessageItem(int x, int y, String message, String time, MessagePriority priority) {
  if (displayDriver == nullptr) {
    return;
  }
  
  int textSize = height < 400 ? 1 : 2;
  int lineHeight = height < 400 ? 20 : 30;
  
  // 根据优先级设置颜色
  uint16_t textColor = GxEPD_BLACK;
  uint16_t priorityColor = GxEPD_GRAY2;
  
  switch (priority) {
    case MESSAGE_PRIORITY_URGENT:
      textColor = GxEPD_RED;
      priorityColor = GxEPD_RED;
      break;
    case MESSAGE_PRIORITY_HIGH:
      textColor = GxEPD_RED;
      priorityColor = GxEPD_RED;
      break;
    case MESSAGE_PRIORITY_NORMAL:
      textColor = GxEPD_BLACK;
      priorityColor = GxEPD_GRAY2;
      break;
    case MESSAGE_PRIORITY_LOW:
      textColor = GxEPD_GRAY2;
      priorityColor = GxEPD_GRAY2;
      break;
  }
  
  // 绘制优先级指示器
  displayDriver->fillRect(x - 15, y + 5, 8, 8, priorityColor);
  
  // 绘制消息内容
  displayDriver->drawString(x, y, message, textColor, GxEPD_WHITE, textSize);
  
  // 绘制时间
  displayDriver->drawString(x, y + lineHeight, time, GxEPD_GRAY2, GxEPD_WHITE, textSize - 1);
}

// ---- drawCalendarPage (from display_manager.cpp) ----
void DisplayManager::drawCalendarPage(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  displayDriver->drawString(x, y, "日历页面", GxEPD_BLACK, GxEPD_WHITE, 2);
  displayDriver->drawString(x, y + 30, "功能待实现", GxEPD_GRAY2, GxEPD_WHITE, 1);
}

// ---- drawStockPage (from display_manager.cpp) ----
void DisplayManager::drawStockPage(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  displayDriver->drawString(x, y, "股票页面", GxEPD_BLACK, GxEPD_WHITE, 2);
  displayDriver->drawString(x, y + 30, "功能待实现", GxEPD_GRAY2, GxEPD_WHITE, 1);
}

// ---- drawMessagePage (from display_manager.cpp) ----
void DisplayManager::drawMessagePage(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  displayDriver->drawString(x, y, "消息页面", GxEPD_BLACK, GxEPD_WHITE, 2);
  displayDriver->drawString(x, y + 30, "功能待实现", GxEPD_GRAY2, GxEPD_WHITE, 1);
}

// ---- drawPluginPage (from display_manager.cpp) ----
void DisplayManager::drawPluginPage(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  displayDriver->drawString(x, y, "插件页面", GxEPD_BLACK, GxEPD_WHITE, 2);
  displayDriver->drawString(x, y + 30, "功能待实现", GxEPD_GRAY2, GxEPD_WHITE, 1);
}

// ---- drawPluginManagePage (from display_manager.cpp) ----
void DisplayManager::drawPluginManagePage(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  displayDriver->drawString(x, y, "插件管理页面", GxEPD_BLACK, GxEPD_WHITE, 2);
  displayDriver->drawString(x, y + 30, "功能待实现", GxEPD_GRAY2, GxEPD_WHITE, 1);
}

// ---- drawSettingPage (from display_manager.cpp) ----
void DisplayManager::drawSettingPage(int x, int y) {
  if (displayDriver == nullptr) {
    return;
  }
  
  displayDriver->drawString(x, y, "设置页面", GxEPD_BLACK, GxEPD_WHITE, 2);
  displayDriver->drawString(x, y + 30, "功能待实现", GxEPD_GRAY2, GxEPD_WHITE, 1);
}

// ---- calculateFontSize (from display_manager.cpp) ----
uint8_t DisplayManager::calculateFontSize(uint16_t screenWidth, uint16_t screenHeight, String text, float widthRatio) {
  float availableWidth = screenWidth * widthRatio;
  int charCount = text.length();
  float pixelsPerChar = availableWidth / charCount;
  
  if (pixelsPerChar >= 30) return 6;
  if (pixelsPerChar >= 24) return 5;
  if (pixelsPerChar >= 18) return 4;
  if (pixelsPerChar >= 14) return 3;
  if (pixelsPerChar >= 10) return 2;
  return 1;
}

// ---- calculateTimeFontSize (from display_manager.cpp) ----
uint8_t DisplayManager::calculateTimeFontSize(uint16_t screenWidth) {
  if (screenWidth >= 800) return 6;
  if (screenWidth >= 480) return 5;
  if (screenWidth >= 400) return 4;
  if (screenWidth >= 300) return 4;
  if (screenWidth >= 250) return 3;
  if (screenWidth >= 200) return 3;
  if (screenWidth >= 150) return 2;
  return 1;
}

// ---- calculateDateFontSize (from display_manager.cpp) ----
uint8_t DisplayManager::calculateDateFontSize(uint16_t screenWidth) {
  if (screenWidth >= 800) return 2;
  if (screenWidth >= 480) return 2;
  if (screenWidth >= 400) return 2;
  if (screenWidth >= 300) return 1;
  if (screenWidth >= 250) return 1;
  if (screenWidth >= 200) return 1;
  return 1;
}

// ---- calculateWeatherFontSize (from display_manager.cpp) ----
uint8_t DisplayManager::calculateWeatherFontSize(uint16_t screenWidth) {
  if (screenWidth >= 800) return 3;
  if (screenWidth >= 480) return 2;
  if (screenWidth >= 400) return 2;
  if (screenWidth >= 300) return 2;
  if (screenWidth >= 250) return 2;
  if (screenWidth >= 200) return 2;
  if (screenWidth >= 150) return 1;
  return 1;
}

// ---- getRefreshAreaConfig (from display_manager.cpp) ----
DisplayManager::RefreshAreaConfig DisplayManager::getRefreshAreaConfig(ScreenSize size) {
  DisplayManager::RefreshAreaConfig config = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  
  switch (size) {
    case SCREEN_SIZE_7_5_INCH:
      config = {20, 50, 360, 100, 20, 160, 360, 60, 20, 230, 360, 30};
      break;
    case SCREEN_SIZE_7_3_INCH:
      config = {30, 80, 800, 120, 30, 220, 800, 150, 30, 380, 800, 120};
      break;
    case SCREEN_SIZE_6_INCH:
      config = {25, 70, 650, 100, 25, 180, 650, 120, 25, 300, 650, 100};
      break;
    case SCREEN_SIZE_5_83_INCH:
      config = {25, 70, 650, 90, 25, 175, 650, 110, 25, 290, 650, 90};
      break;
    case SCREEN_SIZE_4_2_INCH:
      config = {0, 14, 180, 50, 0, 75, 180, 40, 0, 285, 180, 15};
      break;
    case SCREEN_SIZE_3_7_INCH:
      config = {0, 16, 216, 50, 0, 82, 216, 40, 0, 265, 216, 15};
      break;
    case SCREEN_SIZE_2_9_INCH:
      config = {0, 18, 296, 30, 0, 55, 296, 30, 0, 110, 296, 18};
      break;
    case SCREEN_SIZE_2_66_INCH:
      config = {0, 16, 296, 30, 0, 68, 296, 30, 0, 137, 296, 15};
      break;
    case SCREEN_SIZE_2_13_INCH:
      config = {0, 14, 250, 30, 0, 56, 250, 30, 0, 106, 250, 16};
      break;
    case SCREEN_SIZE_1_54_INCH:
      config = {0, 14, 200, 30, 0, 65, 200, 30, 0, 184, 200, 16};
      break;
    case SCREEN_SIZE_1_44_INCH:
      config = {0, 12, 128, 30, 0, 62, 128, 30, 0, 114, 128, 14};
      break;
    case SCREEN_SIZE_1_02_INCH:
      config = {0, 10, 80, 25, 0, 52, 80, 25, 0, 112, 80, 16};
      break;
    default:
      config = {0, 20, 400, 60, 0, 90, 400, 50, 0, 250, 400, 30};
      break;
  }
  
  return config;
}

// ---- getWeekString (from display_manager.cpp) ----
String DisplayManager::getWeekString(int weekday) {
  switch (weekday) {
    case 0: return "周日";
    case 1: return "周一";
    case 2: return "周二";
    case 3: return "周三";
    case 4: return "周四";
    case 5: return "周五";
    case 6: return "周六";
    default: return "";
  }
}

