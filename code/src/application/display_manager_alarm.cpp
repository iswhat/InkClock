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

// ---- showAlarm (from display_manager.cpp) ----
void DisplayManager::showAlarm(String alarmType, String message) {
  #if ENABLE_ALARM_DISPLAY
  DEBUG_PRINTLN("显示报警信息...");
  
  alarmShowing = true;
  currentAlarmType = alarmType;
  currentAlarmMessage = message;
  lastAlarmUpdateTime = millis();
  lastBlinkTime = millis();
  alarmBlinkState = true;
  alarmStartTime = millis(); // 记录报警开始时间
  
  // 立即更新显示
  updateAlarmDisplay();
  #endif
}

// ---- hideAlarm (from display_manager.cpp) ----
void DisplayManager::hideAlarm() {
  #if ENABLE_ALARM_DISPLAY
  DEBUG_PRINTLN("隐藏报警信息...");
  
  alarmShowing = false;
  currentAlarmType = "";
  currentAlarmMessage = "";
  
  // 立即更新显示，恢复正常界面
  updateDisplay();
  #endif
}

// ---- updateAlarmDisplay (from display_manager.cpp) ----
void DisplayManager::updateAlarmDisplay() {
  #if ENABLE_ALARM_DISPLAY
  if (!alarmShowing || displayDriver == nullptr) {
    return;
  }
  
  unsigned long currentTime = millis();
  
  // 检查是否需要自动恢复（超过报警超时时间）
  if (currentTime - alarmStartTime >= ALARM_TIMEOUT) {
    hideAlarm();
    return;
  }
  
  // 检查是否需要刷新闪烁效果
  if (currentTime - lastBlinkTime >= ALARM_BLINK_INTERVAL) {
    alarmBlinkState = !alarmBlinkState;
    lastBlinkTime = currentTime;
  }
  
  // 清除屏幕
  displayDriver->clear();
  
  // 设置报警文字大小
  // 注意：IDisplayDriver接口中没有setFontSize方法，我们直接在drawString中指定大小
  
  // 居中显示报警信息
  String fullMessage = currentAlarmType + "\n" + currentAlarmMessage;
  
  // 计算文字位置
  int16_t x = (width - displayDriver->measureTextWidth(fullMessage, ALARM_TEXT_SIZE)) / 2;
  int16_t y = (height - displayDriver->measureTextHeight(fullMessage, ALARM_TEXT_SIZE)) / 2;
  
  // 绘制报警信息
  displayDriver->drawString(x, y, fullMessage, alarmBlinkState ? BLACK : WHITE, alarmBlinkState ? WHITE : BLACK, ALARM_TEXT_SIZE);
  
  // 根据配置选择刷新方式
  #if ALARM_FULL_REFRESH
    displayDriver->update();
  #else
    // 局部刷新
    displayDriver->update(0, 0, width, height);
  #endif
  
  lastAlarmUpdateTime = currentTime;
  #endif
}

// ---- startMessageAnimation (from display_manager.cpp) ----
void DisplayManager::startMessageAnimation() {
  messageAnimationActive = true;
  messageAnimationStartTime = millis();
  messageAnimationLastUpdate = millis();
  messageAnimationFrame = 0;
  messageAnimationDirection = true;
  DEBUG_PRINTLN("消息提醒动画已启动");
}

// ---- stopMessageAnimation (from display_manager.cpp) ----
void DisplayManager::stopMessageAnimation() {
  messageAnimationActive = false;
  messageAnimationFrame = 0;
  DEBUG_PRINTLN("消息提醒动画已停止");
}

// ---- updateMessageAnimation (from display_manager.cpp) ----
void DisplayManager::updateMessageAnimation() {
  if (!messageAnimationActive) {
    return;
  }
  
  unsigned long currentTime = millis();
  
  // 每50毫秒更新一帧动画
  if (currentTime - messageAnimationLastUpdate >= 50) {
    messageAnimationLastUpdate = currentTime;
    
    // 更新动画帧
    if (messageAnimationDirection) {
      messageAnimationFrame++;
      if (messageAnimationFrame >= 10) {
        messageAnimationDirection = false;
      }
    } else {
      messageAnimationFrame--;
      if (messageAnimationFrame <= 0) {
        messageAnimationDirection = true;
      }
    }
    
    // 绘制动画效果
    if (displayDriver != nullptr) {
      // 计算动画位置和大小
      int animationX = leftPanelWidth - 40;
      int animationY = 20;
      int animationSize = 20 + messageAnimationFrame * 2;
      
      // 清除之前的动画
      displayDriver->fillRect(animationX - 5, animationY - 5, 40, 40, GxEPD_WHITE);
      
      // 绘制新的动画帧（闪烁效果）
      uint16_t color = messageAnimationFrame % 2 == 0 ? GxEPD_RED : GxEPD_WHITE;
      displayDriver->fillRect(animationX, animationY, animationSize, animationSize, color);
      
      // 局部更新显示
      displayDriver->update(animationX - 10, animationY - 10, 50, 50);
    }
    
    // 检查动画是否应该结束（10 秒后自动停止）
    if (currentTime - messageAnimationStartTime >= MESSAGE_ANIMATION_DURATION) {
      stopMessageAnimation();
    }
  }
}

// ---- checkSensorAnomalies (from display_manager.cpp) ----
void DisplayManager::checkSensorAnomalies(float temperature, float humidity) {
  // 定义异常阈值
  const float TEMP_MIN = 0.0;
  const float TEMP_MAX = 40.0;
  const float HUM_MIN = 20.0;
  const float HUM_MAX = 80.0;
  
  // 检查温度异常
  if (temperature < TEMP_MIN || temperature > TEMP_MAX) {
    String anomalyType = "温度异常: " + String(temperature) + "°C";
    startSensorAlarm(anomalyType);
    return;
  }
  
  // 检查湿度异常
  if (humidity < HUM_MIN || humidity > HUM_MAX) {
    String anomalyType = "湿度异常: " + String(humidity) + "%";
    startSensorAlarm(anomalyType);
    return;
  }
  
  // 检查温度变化率异常（基于历史数据）
  if (MAX_SENSOR_HISTORY > 1) {
    int prevIndex = (sensorHistoryIndex - 1 + MAX_SENSOR_HISTORY) % MAX_SENSOR_HISTORY;
    float tempDiff = abs(temperature - tempHistory[prevIndex]);
    
    // 如果温度变化超过5°C，触发异常
    if (tempDiff > 5.0) {
      String anomalyType = "温度突变: " + String(tempDiff) + "°C";
      startSensorAlarm(anomalyType);
      return;
    }
  }
  
  // 没有异常，停止报警
  if (sensorAlarmActive) {
    stopSensorAlarm();
  }
}

// ---- startSensorAlarm (from display_manager.cpp) ----
void DisplayManager::startSensorAlarm(String anomalyType) {
  sensorAnomalyDetected = true;
  sensorAnomalyType = anomalyType;
  sensorAnomalyStartTime = millis();
  sensorAlarmActive = true;
  
  DEBUG_PRINTLN("传感器报警已启动: " + anomalyType);
  
  // 触发报警事件
  auto alarmData = std::make_shared<AlarmEventData>("传感器异常", anomalyType);
  EVENT_PUBLISH(EVENT_ALARM_TRIGGERED, alarmData);
}

// ---- stopSensorAlarm (from display_manager.cpp) ----
void DisplayManager::stopSensorAlarm() {
  sensorAnomalyDetected = false;
  sensorAnomalyType = "";
  sensorAlarmActive = false;
  
  DEBUG_PRINTLN("传感器报警已停止");
}

// ---- updateSensorAlarm (from display_manager.cpp) ----
void DisplayManager::updateSensorAlarm() {
  if (!sensorAlarmActive) {
    return;
  }
  
  unsigned long currentTime = millis();
  
  // 检查报警是否应该自动停止（30 秒后）
  if (currentTime - sensorAnomalyStartTime >= SENSOR_ANOMALY_TIMEOUT) {
    stopSensorAlarm();
    return;
  }
  
  // 绘制报警指示
  if (displayDriver != nullptr) {
    // 计算报警指示位置
    int alarmX = leftPanelWidth - 30;
    int alarmY = height - 30;
    
    // 清除之前的报警指示
    displayDriver->fillRect(alarmX - 5, alarmY - 5, 30, 30, COLOR_WHITE);
    
    // 绘制闪烁的报警指示
    static bool blinkState = false;
    static unsigned long lastBlinkTime = 0;
    
    if (currentTime - lastBlinkTime >= ALARM_ICON_BLINK_INTERVAL) {
      blinkState = !blinkState;
      lastBlinkTime = currentTime;
    }
    
    if (blinkState) {
      displayDriver->fillRect(alarmX, alarmY, 20, 20, COLOR_BLACK);
    }
    
    // 局部更新显示
    displayDriver->update(alarmX - 10, alarmY - 10, 40, 40);
  }
}

