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

DisplayManager::DisplayManager() {
  displayDriver = nullptr;
  currentRightPage = RIGHT_PAGE_CALENDAR;
  currentClockMode = CLOCK_MODE_DIGITAL;
  showSeconds = false; // 默认不显示秒针
  width = 0;
  height = 0;
  leftPanelWidth = 0;
  rightPanelWidth = 0;

  // LayoutConfig 是裸 struct（成员都无默认值），而 currentLayout 是普通类成员，
  // 不显式初始化就是未定义值。后果很隐蔽：
  //   - screenSize 是垃圾枚举值，drawLeftPanel() 的 switch 落到随机分支，
  //     每台设备跑出来的布局都不一样，甚至走了完全错误的屏型绘制函数；
  //   - leftPanelRatio 是垃圾浮点，leftPanelWidth 算出离谱的宽度；
  //   - showBorders 为真时还会多画一圈本不该有的分割线。
  // 这里给出确定的默认值：4.2 寸横屏、左右 45% / 55% 分栏、无边框。
  // 真正的屏型会在 init() 里按驱动实际尺寸覆盖（见 syncScreenSizeFromDriver）。
  currentLayout.mode = LAYOUT_MODE_STANDARD;
  currentLayout.leftPanelRatio = 0.45f;
  currentLayout.rightPanelRatio = 0.55f;
  currentLayout.fontSize = 1;
  currentLayout.spacing = 2;
  currentLayout.showBorders = false;
  currentLayout.orientation = ORIENTATION_HORIZONTAL;
  currentLayout.screenSize = SCREEN_SIZE_4_2_INCH;
  lastMessageCount = 0;
  lastBatteryPercentage = 100;
  lastTemperature = 0.0;
  lastHumidity = 0.0;
  lastClockSecond = -1;
  
  // 初始化时区管理
  currentTimeZone = {"UTC", "UTC", 0, false};
  autoTimeZoneEnabled = false;
  
  // 初始化内容类型最后更新时间
  lastClockUpdateTime = 0;
  lastWeatherUpdateTime = 0;
  lastSensorUpdateTime = 0;
  lastStockUpdateTime = 0;
  lastMessageUpdateTime = 0;
  lastCalendarUpdateTime = 0;
  lastFullRefreshTime = 0;
  firstDrawPending = true;   // 首屏必须无条件整屏绘制一次
  
  // 初始化报警显示相关变量
  alarmShowing = false;
  currentAlarmType = "";
  currentAlarmMessage = "";
  lastAlarmUpdateTime = 0;
  alarmBlinkState = false;
  lastBlinkTime = 0;
  alarmStartTime = 0;
  
  // 初始化消息提醒动画相关变量
  messageAnimationActive = false;
  messageAnimationStartTime = 0;
  messageAnimationLastUpdate = 0;
  messageAnimationFrame = 0;
  messageAnimationDirection = true;
  
  // 初始化传感器异常检测相关变量
  sensorAnomalyDetected = false;
  sensorAnomalyType = "";
  sensorAnomalyStartTime = 0;
  sensorAlarmActive = false;
  
  // 初始化本地缓存数据
  cachedTimeData = TimeData{0, 0, 0, 0, 0, 0, 0, "", "", ""};
  cachedWeatherData = WeatherData{"", 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, 0, "未知", "", 0, "未知", 0, 0.0f, "未知", 0.0f, 0, 0};
  cachedSensorData = SensorData{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, false, 0, false};
  cachedBatteryPercentage = 100;
  cachedBatteryVoltage = 0.0;
  cachedIsCharging = false;
  cachedUnreadMessageCount = 0;
  
  // 初始化传感器数据历史记录
  for (int i = 0; i < MAX_SENSOR_HISTORY; i++) {
    tempHistory[i] = 0.0;
    humHistory[i] = 0.0;
  }
  sensorHistoryIndex = 0;
  
  // 初始化GIF播放相关变量
  gifPlaying = false;
  gifStopped = false;
  gifLoopCount = -1;
  gifCurrentLoop = 0;
  gifLastFrameTime = 0;
  gifFrameInterval = 100;
  gifCurrentFrame = 0;
  gifTotalFrames = 0;
  currentGifPath = "";
  gifBuffer = nullptr;
  gifBufferSize = 0;
  
  // 初始化布局管理器
  layoutManager = std::make_unique<LayoutManager>();
  
  // 订阅事件
  EVENT_SUBSCRIBE(EVENT_ALARM_TRIGGERED, [this](EventType type, std::shared_ptr<EventData> data) {
    if (data) {
      auto alarmData = static_cast<AlarmEventData*>(data.get());
      if (alarmData) {
        this->showAlarm(alarmData->alarmType, alarmData->message);
      }
    }
  }, "DisplayManager");
  
  EVENT_SUBSCRIBE(EVENT_TIME_UPDATED, [this](EventType type, std::shared_ptr<EventData> data) {
    if (data) {
      auto timeData = static_cast<TimeDataEventData*>(data.get());
      if (timeData) {
        cachedTimeData = timeData->timeData;
        this->updateDisplay();
      }
    }
  }, "DisplayManager");
  
  EVENT_SUBSCRIBE(EVENT_WEATHER_UPDATED, [this](EventType type, std::shared_ptr<EventData> data) {
    if (data) {
      auto weatherData = static_cast<WeatherDataEventData*>(data.get());
      if (weatherData) {
        cachedWeatherData = weatherData->weatherData;
        this->updateDisplay();
      }
    }
  }, "DisplayManager");
  
  EVENT_SUBSCRIBE(EVENT_SENSOR_DATA_UPDATED, [this](EventType type, std::shared_ptr<EventData> data) {
    if (data) {
      auto sensorData = static_cast<SensorDataEventData*>(data.get());
      if (sensorData) {
        cachedSensorData = sensorData->sensorData;
        this->updateDisplay();
      }
    }
  }, "DisplayManager");
  
  EVENT_SUBSCRIBE(EVENT_POWER_STATE_CHANGED, [this](EventType type, std::shared_ptr<EventData> data) {
    if (data) {
      auto powerData = static_cast<PowerStateEventData*>(data.get());
      if (powerData) {
        cachedBatteryPercentage = powerData->batteryPercentage;
        cachedIsCharging = powerData->isCharging;
        this->updateDisplay();
      }
    }
  }, "DisplayManager");
  
  EVENT_SUBSCRIBE(EVENT_MESSAGE_RECEIVED, [this](EventType type, std::shared_ptr<EventData> data) {
    if (data) {
      auto messageData = static_cast<MessageEventData*>(data.get());
      if (messageData) {
        // 以发布方携带的真实未读数为准（而不是本地 ++，避免多源漂移）
        cachedUnreadMessageCount = messageData->unreadCount;
        this->updateDisplay();
      }
    }
  }, "DisplayManager");

  EVENT_SUBSCRIBE(EVENT_MESSAGE_READ, [this](EventType type, std::shared_ptr<EventData> data) {
    if (data) {
      auto messageData = static_cast<MessageEventData*>(data.get());
      if (messageData) {
        cachedUnreadMessageCount = messageData->unreadCount;
      }
    }
  }, "DisplayManager");
}



DisplayManager::~DisplayManager() {
  // Resource cleanup: unique_ptr will automatically delete displayDriver
  // No manual delete needed with smart pointer
  displayDriver.reset();
}

bool DisplayManager::init() {
  if (displayDriver == nullptr) {
    DEBUG_PRINTLN("错误：显示驱动未设置");
    return false;
  }
  
  // 初始化显示驱动
  if (!displayDriver->init()) {
    DEBUG_PRINTLN("显示驱动初始化失败");
    return false;
  }
  
  // 获取屏幕尺寸
  width = displayDriver->getWidth();
  height = displayDriver->getHeight();

  // 按驱动上报的真实像素尺寸选定屏型与分栏比例。
  //
  // 原实现完全没有这一步：setScreenSize() 在整个工程里只被 getNextScreenSize()
  // 自己调用，页面永远看到的是构造函数里的默认值（修复前甚至是垃圾值）。
  // 结果是"接 4.2 寸屏、按别的尺寸坐标画"这类错配，界面完全错位。
  // 以驱动尺寸为准，因为驱动最清楚自己接的是什么面板。
  syncScreenSizeFromDriver();
  applyLayout();

  // 使用布局管理器计算布局
  layoutManager->calculateLayout(width, height, leftPanelWidth, rightPanelWidth);
  
  // EVENT_ALARM_TRIGGERED 的订阅已在构造函数里完成（init() 原先又订阅了一次，
  // 导致每条报警事件被处理两次：showAlarm 被调用两遍）。此处不再重复订阅。

  DEBUG_PRINTLN("显示管理器初始化完成");
  return true;
}

void DisplayManager::setDisplayDriver(IDisplayDriver* driver) {
  // Security: Use reset() instead of manual delete with unique_ptr
  displayDriver.reset(driver);
}

void DisplayManager::showSplashScreen() {
  if (displayDriver == nullptr) {
    return;
  }
  
  clearScreen();
  
  // 根据屏幕尺寸动态调整启动画面
  int textSize;
  int titleX, titleY, versionX, versionY;
  
  if (height < 400) {
    // 小屏幕
    textSize = 2;
    titleX = width / 2 - 60;
    titleY = height / 2 - 20;
    versionX = width / 2 - 70;
    versionY = height / 2 + 10;
  } else {
    // 大屏幕
    textSize = 4;
    titleX = width / 2 - 120;
    titleY = height / 2 - 40;
    versionX = width / 2 - 150;
    versionY = height / 2 + 20;
  }
  
  displayDriver->drawString(titleX, titleY, "智能墨水屏", GxEPD_BLACK, GxEPD_WHITE, textSize);
  displayDriver->drawString(versionX, versionY, "万年历 v1.0", GxEPD_BLACK, GxEPD_WHITE, textSize);
  
  displayDriver->update();
}

void DisplayManager::updateDisplay() {
  if (displayDriver == nullptr) {
    return;
  }
  
  // 如果处于报警状态，只更新报警显示
  if (alarmShowing) {
    updateAlarmDisplay();
    return;
  }
  
  unsigned long currentTime = millis();
  bool isLowPowerMode = false;
  auto powerManager = DependencyInjectionContainer::getInstance()->getPowerManager();
  if (powerManager) {
    isLowPowerMode = powerManager->getLowPowerMode();
  }
  
  // 根据低功耗模式调整刷新间隔倍率
  int refreshMultiplier = isLowPowerMode ? 6 : 1; // 低功耗模式下刷新间隔延长6倍
  
  // 检查是否需要刷新
  //
  // 首屏例外：PowerManager 的 shouldUpdateDisplay() 是"按刷新间隔节流"，
  // 而它在构造时就把 lastDisplayUpdateTime 设成了 millis()，正常间隔
  // 是 60000ms。启动阶段 updateDisplay() 只过了几百毫秒就调用，
  // 于是这里恒返 false 直接退出 —— 屏幕永远停在启动画面上，
  // 主界面一帧都没画过（表现为"日志说绘制完成，但帧缓冲全白"）。
  //
  // 首屏必须无条件放行：设备上电后第一件该做的事就是把完整界面显示出来。
  if (!firstDrawPending && powerManager && !powerManager->shouldUpdateDisplay()) {
    return;
  }
  
  // 标记需要刷新的区域
  bool needFullRefresh = false;
  bool needLeftPanelRefresh = false;
  bool needRightPanelRefresh = false;
  bool needClockRefresh = false;
  bool needWeatherRefresh = false;
  bool needSensorRefresh = false;
  bool needBatteryRefresh = false;
  bool needMessageRefresh = false;
  bool needCalendarRefresh = false;
  
  // 获取当前时间的秒数，用于判断是否需要刷新时钟
  int currentSecond = cachedTimeData.second;
  
  // 1. 检查时钟区域 - 更精确的控制
  if (showSeconds) {
    // 显示秒针时，每500毫秒刷新一次时钟区域，平衡动画效果和性能
    if (currentTime - lastClockUpdateTime >= ALARM_ICON_BLINK_INTERVAL) {
      needClockRefresh = true;
      needLeftPanelRefresh = true;
      lastClockUpdateTime = currentTime;
    }
  } else {
    // 不显示秒针时，每分钟刷新一次时钟区域
    if (currentTime - lastClockUpdateTime >= CLOCK_UPDATE_INTERVAL) {
      needClockRefresh = true;
      needLeftPanelRefresh = true;
      lastClockUpdateTime = currentTime;
    }
  }
  
  // 2. 检查天气信息 - 每 2 小时更新一次
  if (currentTime - lastWeatherUpdateTime >= WEATHER_UPDATE_INTERVAL) {
    needWeatherRefresh = true;
    needLeftPanelRefresh = true;
    lastWeatherUpdateTime = currentTime;
  }
  
  // 3. 检查传感器数据 - 温度或湿度变化超过±2 时刷新，或至少每 30 分钟刷新一次
  if ((abs(cachedSensorData.temperature - lastTemperature) >= TEMP_CHANGE_THRESHOLD || 
       abs(cachedSensorData.humidity - lastHumidity) >= HUMIDITY_CHANGE_THRESHOLD) ||
      (currentTime - lastSensorUpdateTime >= SENSOR_UPDATE_INTERVAL)) { // 30 分钟
    needSensorRefresh = true;
    needLeftPanelRefresh = true;
    lastTemperature = cachedSensorData.temperature;
    lastHumidity = cachedSensorData.humidity;
    lastSensorUpdateTime = currentTime;
  }
  
  // 4. 检查电池信息
  if (abs(cachedBatteryPercentage - lastBatteryPercentage) > BATTERY_CHANGE_THRESHOLD) {
    needBatteryRefresh = true;
    needLeftPanelRefresh = true;
    lastBatteryPercentage = cachedBatteryPercentage;
  }
  
  // 5. 检查消息通知
  if (cachedUnreadMessageCount != lastMessageCount) {
    needMessageRefresh = true;
    needLeftPanelRefresh = true;
    lastMessageCount = cachedUnreadMessageCount;
    lastMessageUpdateTime = currentTime;
  }
  
  // 6. 检查右侧面板内容
  if (currentRightPage == RIGHT_PAGE_STOCK && currentTime - lastStockUpdateTime >= STOCK_UPDATE_INTERVAL * refreshMultiplier) {
    needRightPanelRefresh = true;
    lastStockUpdateTime = currentTime;
  } else if (currentRightPage == RIGHT_PAGE_CALENDAR && currentTime - lastCalendarUpdateTime >= CALENDAR_UPDATE_INTERVAL * refreshMultiplier) {
    needCalendarRefresh = true;
    needRightPanelRefresh = true;
    lastCalendarUpdateTime = currentTime;
  }
  
  // 7. 检查是否需要全屏刷新（每天至少一次或内容变化较大时）
  //    首屏例外：启动时各内容都没有「变化量」，若按变化驱动会一直不画，
  //    导致设备上电后长时间白屏。首帧无条件整屏绘制一次。
  if (firstDrawPending ||
      currentTime - lastFullRefreshTime >= FULL_REFRESH_INTERVAL || // 每天一次
      (needLeftPanelRefresh && needRightPanelRefresh && isLowPowerMode)) {
    needFullRefresh = true;
    lastFullRefreshTime = currentTime;
  }
  
  // 8. 检查是否有新消息通知，需要替换日历显示
  if (cachedUnreadMessageCount > 0 && currentRightPage == RIGHT_PAGE_CALENDAR) {
    needRightPanelRefresh = true;
    needCalendarRefresh = true;
  }
  
  // 执行刷新
  if (needFullRefresh) {
    // 全屏刷新
    Serial.printf("[layout] full refresh: screenSize=%d %dx%d leftPanelWidth=%d\n",
                  (int)currentLayout.screenSize, (int)width, (int)height,
                  (int)leftPanelWidth);
    firstDrawPending = false;
    drawLeftPanel();
    // 只有"分栏型"屏型才需要单独画右栏。
    //
    // 工程里存在两套并行的绘制体系：
    //   A. drawUI_<尺寸>()      —— 一次画完整屏（4.2 寸及以下都是这种）
    //   B. drawLeftPanel() + drawRightPanel() —— 左右分栏各画各的
    // 原先无条件两者都调，于是一屏被画两遍：drawUI_4_2inch() 已经画好
    // 日历，drawRightPanelDefault() 又在同一片区域铺白重画"日历页面 /
    // 功能待实现"这种占位内容，把真实界面盖掉一半。
    if (usesSplitPanel()) {
      drawRightPanel();
    }
    displayDriver->update();
  } else {
    // 更精细的局部刷新
    if (needLeftPanelRefresh) {
      // 只刷新需要更新的区域
      if (needClockRefresh) {
        // 只刷新时钟区域（根据当前时钟模式）
        auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
        if (timeManager) {
          if (currentClockMode == CLOCK_MODE_DIGITAL) {
            drawDigitalClock(20, 60, timeManager->getTimeString(), timeManager->getDateString());
            // 精确计算时钟区域的刷新范围
            int clockHeight = height < 400 ? 120 : 200;
            displayDriver->update(0, 0, leftPanelWidth, clockHeight);
          } else if (currentClockMode == CLOCK_MODE_ANALOG) {
            TimeData timeData = timeManager->getTimeData();
            int millisecond = millis() % 1000;
            drawAnalogClock(leftPanelWidth / 2, 120, timeData.hour, timeData.minute, timeData.second);
            // 精确计算模拟时钟区域的刷新范围
            int clockRadius = height < 400 ? 40 : 60;
            int clockX = leftPanelWidth / 2;
            int clockY = 120;
            displayDriver->update(clockX - clockRadius - 10, clockY - clockRadius - 10, clockRadius * 2 + 20, clockRadius * 2 + 20);
          } else if (currentClockMode == CLOCK_MODE_TEXT) {
            TimeData timeData = timeManager->getTimeData();
            drawTextClock(20, 60, timeData.hour, timeData.minute, timeData.second);
            // 精确计算文字时钟区域的刷新范围
            int clockHeight = height < 400 ? 120 : 200;
            displayDriver->update(0, 0, leftPanelWidth, clockHeight);
          }
        }
      }
      
      if (needWeatherRefresh) {
        // 只刷新天气区域
        auto weatherManager = DependencyInjectionContainer::getInstance()->getWeatherManager();
        if (weatherManager) {
          WeatherData weather = weatherManager->getWeatherData();
          int weatherY = height < 400 ? 140 : 220;
          int weatherHeight = height < 400 ? 100 : 150;
          drawWeather(20, weatherY, weather.city, 
                      (weather.temp != 0 ? String(weather.temp) : "--") + "°C", 
                      weather.condition, "", "");
          displayDriver->update(0, weatherY, leftPanelWidth, weatherHeight);
        }
      }
      
      if (needSensorRefresh) {
        // 只刷新传感器数据区域
        auto sensorManager = DependencyInjectionContainer::getInstance()->getSensorManager();
        if (sensorManager) {
          SensorData sensor = sensorManager->getSensorData();
          int sensorY = height < 400 ? 220 : 340;
          int sensorHeight = height < 400 ? 80 : 120;
          drawSensorData(20, sensorY, sensor.temperature, sensor.humidity);
          displayDriver->update(0, sensorY, leftPanelWidth, sensorHeight);
        }
      }
      
      if (needBatteryRefresh || needMessageRefresh) {
        // 只刷新底部区域
        auto powerManager = DependencyInjectionContainer::getInstance()->getPowerManager();
        auto messageManager = DependencyInjectionContainer::getInstance()->getMessageManager();
        if (powerManager && messageManager) {
          float batteryVoltage = powerManager->getBatteryVoltage();
          int batteryPercentage = powerManager->getBatteryPercentage();
          bool isCharging = powerManager->getChargingStatus();
          int messageCount = messageManager->getUnreadMessageCount();
          
          // 绘制左上角状态栏（电量和消息）
          drawStatusBar(20, 20, batteryVoltage, batteryPercentage, isCharging, messageCount);
          displayDriver->update(0, 0, leftPanelWidth, height < 400 ? 40 : 60);
          
          // 如果有新消息，启动消息提醒动画
          if (needMessageRefresh && messageCount > 0) {
            startMessageAnimation();
          }
        }
      }
    }
    
    if (needRightPanelRefresh) {
      // 只刷新右侧面板
      drawRightPanel();
      displayDriver->update(leftPanelWidth, 0, rightPanelWidth, height);
    }
  }
  
  // 更新消息提醒动画
  updateMessageAnimation();
  
  // 更新传感器报警状态
  updateSensorAlarm();
}

void DisplayManager::updateDisplayPartial() {
  if (!displayDriver) {
    return;
  }
  
  unsigned long currentTime = millis();
  
  // 获取各种数据
  auto timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  auto weatherManager = DependencyInjectionContainer::getInstance()->getWeatherManager();
  auto sensorManager = DependencyInjectionContainer::getInstance()->getSensorManager();
  auto powerManager = DependencyInjectionContainer::getInstance()->getPowerManager();
  auto messageManager = DependencyInjectionContainer::getInstance()->getMessageManager();
  auto stockManager = DependencyInjectionContainer::getInstance()->getStockManager();
  
  // 检查是否需要刷新时钟
  bool needClockRefresh = false;
  if (timeManager) {
    TimeData timeData = timeManager->getTimeData();
    if (timeData.second != lastClockSecond) {
      needClockRefresh = true;
      lastClockSecond = timeData.second;
    }
  }
  
  // 检查是否需要刷新天气
  bool needWeatherRefresh = false;
  if (weatherManager && currentTime - lastWeatherUpdateTime >= WEATHER_UPDATE_INTERVAL) {
    needWeatherRefresh = true;
    lastWeatherUpdateTime = currentTime;
  }
  
  // 检查是否需要刷新传感器数据
  bool needSensorRefresh = false;
  if (sensorManager) {
    SensorData sensor = sensorManager->getSensorData();
    if ((abs(sensor.temperature - lastTemperature) >= 0.5 || 
         abs(sensor.humidity - lastHumidity) >= 5.0) ||
        (currentTime - lastSensorUpdateTime >= SENSOR_UPDATE_INTERVAL_FAST)) { // 5 分钟
      needSensorRefresh = true;
      lastTemperature = sensor.temperature;
      lastHumidity = sensor.humidity;
      lastSensorUpdateTime = currentTime;
    }
  }
  
  // 检查是否需要刷新电池信息
  bool needBatteryRefresh = false;
  if (powerManager) {
    int batteryPercentage = powerManager->getBatteryPercentage();
    if (abs(batteryPercentage - lastBatteryPercentage) > 5) {
      needBatteryRefresh = true;
      lastBatteryPercentage = batteryPercentage;
    }
  }
  
  // 检查是否需要刷新消息通知
  bool needMessageRefresh = false;
  if (messageManager) {
    int messageCount = messageManager->getUnreadMessageCount();
    if (messageCount != lastMessageCount) {
      needMessageRefresh = true;
      lastMessageCount = messageCount;
      lastMessageUpdateTime = currentTime;
    }
  }
  
  // 检查是否需要刷新右侧面板
  bool needRightPanelRefresh = false;
  if (currentRightPage == RIGHT_PAGE_STOCK && stockManager) {
    if (currentTime - lastStockUpdateTime >= STOCK_UPDATE_INTERVAL) { // 5 分钟
      needRightPanelRefresh = true;
      lastStockUpdateTime = currentTime;
    }
  } else if (currentRightPage == RIGHT_PAGE_CALENDAR) {
    if (currentTime - lastCalendarUpdateTime >= CALENDAR_UPDATE_INTERVAL) { // 1 小时
      needRightPanelRefresh = true;
      lastCalendarUpdateTime = currentTime;
    }
  }
  
  // 执行局部刷新
  if (needClockRefresh) {
    // 只刷新时钟区域
    if (timeManager) {
      if (currentClockMode == CLOCK_MODE_DIGITAL) {
        drawDigitalClock(20, 60, timeManager->getTimeString(), timeManager->getDateString());
        // 精确计算时钟区域的刷新范围
        int clockHeight = height < 400 ? 120 : 200;
        displayDriver->update(0, 0, leftPanelWidth, clockHeight);
      } else if (currentClockMode == CLOCK_MODE_ANALOG) {
        TimeData timeData = timeManager->getTimeData();
        drawAnalogClock(leftPanelWidth / 2, 120, timeData.hour, timeData.minute, timeData.second);
        // 精确计算模拟时钟区域的刷新范围
        int clockRadius = height < 400 ? 40 : 60;
        int clockX = leftPanelWidth / 2;
        int clockY = 120;
        displayDriver->update(clockX - clockRadius - 10, clockY - clockRadius - 10, clockRadius * 2 + 20, clockRadius * 2 + 20);
      } else if (currentClockMode == CLOCK_MODE_TEXT) {
        TimeData timeData = timeManager->getTimeData();
        drawTextClock(20, 60, timeData.hour, timeData.minute, timeData.second);
        // 精确计算文字时钟区域的刷新范围
        int clockHeight = height < 400 ? 120 : 200;
        displayDriver->update(0, 0, leftPanelWidth, clockHeight);
      }
    }
  }
  
  if (needWeatherRefresh && weatherManager) {
    // 只刷新天气区域
    WeatherData weather = weatherManager->getWeatherData();
    int weatherY = height < 400 ? 140 : 220;
    int weatherHeight = height < 400 ? 100 : 150;
    drawWeather(20, weatherY, weather.city, 
                (weather.temp != 0 ? String(weather.temp) : "--") + "°C", 
                weather.condition, "", "");
    displayDriver->update(0, weatherY, leftPanelWidth, weatherHeight);
  }
  
  if (needSensorRefresh && sensorManager) {
    // 只刷新传感器数据区域
    SensorData sensor = sensorManager->getSensorData();
    int sensorY = height < 400 ? 220 : 340;
    int sensorHeight = height < 400 ? 80 : 120;
    drawSensorData(20, sensorY, sensor.temperature, sensor.humidity);
    displayDriver->update(0, sensorY, leftPanelWidth, sensorHeight);
  }
  
  if (needBatteryRefresh || needMessageRefresh) {
    // 只刷新底部区域
    if (powerManager && messageManager) {
      float batteryVoltage = powerManager->getBatteryVoltage();
      int batteryPercentage = powerManager->getBatteryPercentage();
      bool isCharging = powerManager->getChargingStatus();
      int messageCount = messageManager->getUnreadMessageCount();
      
      // 绘制左上角状态栏（电量和消息）
      drawStatusBar(20, 20, batteryVoltage, batteryPercentage, isCharging, messageCount);
      displayDriver->update(0, 0, leftPanelWidth, height < 400 ? 40 : 60);
      
      // 如果有新消息，启动消息提醒动画
      if (needMessageRefresh && messageCount > 0) {
        startMessageAnimation();
      }
    }
  }
  
  if (needRightPanelRefresh) {
    // 只刷新右侧面板
    drawRightPanel();
    displayDriver->update(leftPanelWidth, 0, rightPanelWidth, height);
  }
  
  // 更新消息提醒动画
  updateMessageAnimation();
  
  // 更新传感器报警状态
  updateSensorAlarm();
}




void DisplayManager::showMessage(String message, uint32_t duration) {
  if (displayDriver == nullptr) {
    return;
  }

  // ---------------------------------------------------------------------
  // 消息提示：只在底部画一条提示栏，不覆盖主界面。
  //
  // 原先的实现是 clearScreen() + update()（整屏全刷约 2 秒），
  // 结束时再 updateDisplay()（又一次全屏重绘）。用户看到的是
  // "弹一次消息闪两次屏"，在墨水屏上尤其刺眼。
  //
  // 改成提示栏的原因：
  //   - 墨水屏是双稳态的，只要不清屏，主界面内容就一直在，
  //     所以根本不需要"保存-恢复"整套帧缓冲（30KB 起步，
  //     RGB565 整屏 234KB，早就触发过 bad_alloc）。
  //   - 恢复时也不需要重绘主界面：把提示栏这一条擦掉即可，
  //     局部刷新一次，约 0.3 秒。
  // ---------------------------------------------------------------------

  const int textSize   = (height < 400) ? 2 : 3;
  const int barH       = (height < 400) ? 36 : 48;
  const int barMargin  = 8;
  const int barX       = barMargin;
  const int barY       = height - barH - barMargin;
  const int barW       = width - barMargin * 2;
  const int textPadY   = barY + (barH - textSize * 8) / 2;

  static bool isMessageShowing = false;
  static unsigned long messageStartTime = 0;
  static uint32_t messageDuration = 0;

  if (!isMessageShowing) {
    isMessageShowing = true;
    messageStartTime = millis();
    messageDuration = duration;

    // 画提示栏：白底 + 黑框 + 居中文字
    displayDriver->fillRect(barX, barY, barW, barH,
                            GxEPD_WHITE);
    displayDriver->drawRect(barX, barY, barW, barH, GxEPD_BLACK);
    displayDriver->drawString(barX + 6, textPadY, message,
                              GxEPD_BLACK, GxEPD_WHITE, textSize);

    // 只刷这一条
    displayDriver->update(barX, barY, barW, barH);

    DEBUG_PRINTF("消息提示: %s (%lu ms)，局部刷新 (%d,%d %dx%d)\n",
                 message.c_str(), duration, barX, barY, barW, barH);
    return;
  }

  if (millis() - messageStartTime < messageDuration) {
    return;
  }

  isMessageShowing = false;

  // 擦掉提示栏：只把这一条刷白，主界面其余部分保持不动。
  // 注意这里**不调用** updateDisplay()。
  displayDriver->fillRect(barX, barY, barW, barH,
                          GxEPD_WHITE);
  displayDriver->update(barX, barY, barW, barH);

  DEBUG_PRINTLN("消息提示结束，局部擦除");
}










/**
 * @brief 当前屏型是否使用"左右分栏"绘制体系
 *
 * 4.2 寸及以下走 drawUI_<尺寸>() 整屏自绘，右栏已经包含在里面，
 * 再调一次 drawRightPanel() 就是重复绘制、互相覆盖。
 * 只有 7.5 / 7.3 / 6 / 5.83 寸这几个大屏型是真正的分栏实现。
 */











// 绘制左上角状态栏（电量和消息）

// 其他绘制方法的实现...
// 由于篇幅限制，这里省略了部分绘制方法的实现
// 实际使用时需要将所有绘制方法从eink_display.cpp迁移到这里




// 其他绘制方法的实现可以从eink_display.cpp迁移过来，这里省略...

// 时区管理方法实现



// 绘制消息项（支持优先级显示）

// 消息提醒动画方法实现



// 图片显示功能实现
bool DisplayManager::drawImage(String imagePath, int x, int y, int width, int height) {
  if (displayDriver == nullptr) {
    return false;
  }
  
  DEBUG_PRINT("绘制图片: ");
  DEBUG_PRINTLN(imagePath);
  
  // 实现从SPIFFS绘制图片
  // 注意：实际实现需要使用合适的图片解码库，如TJpgDec或PNGdec
  
  // 这里只是一个示例实现，实际使用时需要根据图片格式和解码库调整
  DEBUG_PRINTLN("图片绘制功能待实现");
  return false;
}

bool DisplayManager::drawImageFromBuffer(uint8_t* buffer, int bufferSize, int x, int y, int width, int height) {
  if (displayDriver == nullptr) {
    return false;
  }
  
  DEBUG_PRINTLN("从缓冲区绘制图片");
  
  // 实现从缓冲区绘制图片
  // 注意：实际实现需要使用合适的图片解码库，如TJpgDec或PNGdec
  
  DEBUG_PRINTLN("缓冲区图片绘制功能待实现");
  return false;
}

bool DisplayManager::drawImageFromURL(String url, int x, int y, int width, int height) {
  if (displayDriver == nullptr) {
    return false;
  }
  
  DEBUG_PRINT("从URL绘制图片: ");
  DEBUG_PRINTLN(url);
  
  // 实现从URL绘制图片
  // 注意：需要先下载图片到缓冲区，然后调用drawImageFromBuffer
  
  DEBUG_PRINTLN("URL图片绘制功能待实现");
  return false;
}

// GIF显示功能实现
bool DisplayManager::drawGIF(String gifPath, int x, int y, int width, int height) {
  if (displayDriver == nullptr) {
    return false;
  }
  
  DEBUG_PRINT("绘制GIF图片: ");
  DEBUG_PRINTLN(gifPath);
  
  // 实现从SPIFFS绘制GIF
  // 注意：需要引入GIF解码库，如GIFDecoder或TFT_eSPI的GIF功能
  
  DEBUG_PRINTLN("GIF绘制功能待实现");
  return false;
}

bool DisplayManager::drawGIFFromBuffer(uint8_t* buffer, int bufferSize, int x, int y, int width, int height) {
  if (displayDriver == nullptr) {
    return false;
  }
  
  DEBUG_PRINTLN("从缓冲区绘制GIF图片");
  
  // 实现从缓冲区绘制GIF
  // 注意：需要引入GIF解码库，如GIFDecoder或TFT_eSPI的GIF功能
  
  DEBUG_PRINTLN("缓冲区GIF绘制功能待实现");
  return false;
}

bool DisplayManager::drawGIFFromURL(String url, int x, int y, int width, int height) {
  if (displayDriver == nullptr) {
    return false;
  }
  
  DEBUG_PRINT("从URL绘制GIF图片: ");
  DEBUG_PRINTLN(url);
  
  // 实现从URL绘制GIF
  // 注意：需要先下载GIF到缓冲区，然后调用drawGIFFromBuffer
  
  DEBUG_PRINTLN("URL GIF绘制功能待实现");
  return false;
}

bool DisplayManager::drawAnimatedGIF(String gifPath, int x, int y, int width, int height, int loopCount) {
  if (displayDriver == nullptr) {
    return false;
  }
  
  DEBUG_PRINT("绘制动画GIF: ");
  DEBUG_PRINTLN(gifPath);
  
  // 初始化GIF播放参数
  gifPlaying = true;
  gifStopped = false;
  this->gifLoopCount = loopCount;
  gifCurrentLoop = 0;
  gifCurrentFrame = 0;
  gifLastFrameTime = millis();
  currentGifPath = gifPath;
  
  // 实现动画GIF绘制
  // 1. 使用GIF解码库解析GIF文件
  // 2. 获取GIF总帧数和每帧间隔
  // 3. 循环绘制每一帧，使用局部刷新提高效率
  // 4. 根据loopCount控制循环次数
  
  DEBUG_PRINTLN("动画GIF绘制功能待实现");
  
  // 目前未引入GIF解码库，直接返回
  gifPlaying = false;
  return false;
}

void DisplayManager::stopGIF() {
  DEBUG_PRINTLN("停止GIF播放");
  gifStopped = true;
  gifPlaying = false;
}

bool DisplayManager::isGIFPlaying() {
  return gifPlaying;
}

// 传感器异常检测和报警方法实现




// 布局管理方法




// 屏幕方向管理方法实现



// 屏幕尺寸管理方法实现



/**
 * @brief 按显示驱动上报的像素尺寸反推屏型
 *
 * 屏型枚举与像素尺寸一一对应（见 display_manager.h 中 ScreenSize 的注释）。
 * 这里用"宽高完全匹配才认"的方式判断，避免把 400x300 的屏误判成别的尺寸；
 * 匹配不到时保持现有值，不做猜测。
 */


// 日历页面绘制方法

// 股票页面绘制方法

// 消息页面绘制方法

// 插件页面绘制方法

// 插件管理页面绘制方法

// 设置页面绘制方法

// ========== 小屏幕 UI 绘制函数（3 寸以下，竖屏单栏） ==========

// 2.9 寸 (296x128) UI 绘制
// ========== 小屏幕 UI 绘制函数（2.13 寸，竖屏单栏） ==========

// ========== 小屏幕 UI 绘制函数（1.54 寸，竖屏单栏，方形） ==========

// ========== 大屏幕 UI 绘制函数（3 寸以上，横屏双栏） ==========

// 7.5 寸 (800x480) UI 绘制
// 股票信息绘制
// 消息通知绘制
// 系统状态绘制
// ========== 3.7 寸 (480x280) UI 绘制 ==========

// ========== 2.66 寸 (296x152) UI 绘制 ==========

// ========== 1.44 寸 (128x128) UI 绘制 ==========

// ========== 1.02 寸 (80x128) UI 绘制 ==========

// ========== 7.3 寸 (1920x1080) UI 绘制 ==========

// 7.3寸股票信息绘制
// 7.3寸消息通知绘制
// 7.3寸系统状态绘制
// ========== 6 寸 (1448x1072) UI 绘制 ==========

// 6寸股票信息绘制
// 6寸消息通知绘制
// 6寸系统状态绘制
// ========== 5.83 寸 (1448x1072) UI 绘制 ==========

// 5.83寸股票信息绘制
// 5.83寸消息通知绘制
// 5.83寸系统状态绘制
// 日历绘制函数
// 节日绘制函数
// 黄历绘制函数






