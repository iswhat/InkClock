#ifndef DRIVER_REGISTRY_H
#define DRIVER_REGISTRY_H

#include <Arduino.h>
#include <vector>
#include <functional>
#include <memory>
#include <map>
#include <unordered_map>

// FreeRTOS headers
#if PLATFORM_ESP32
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#elif PLATFORM_ESP8266
// ESP8266 doesn't use FreeRTOS in the same way
#endif
#include "event_bus.h"
#include "../drivers/peripherals/sensor_driver.h"
#include "../drivers/peripherals/display_driver.h"
#include "../drivers/audio_driver.h"

// 驱动类型枚举
enum DriverType {
  DRIVER_TYPE_SENSOR,
  DRIVER_TYPE_DISPLAY,
  DRIVER_TYPE_AUDIO,
  DRIVER_TYPE_INPUT,
  DRIVER_TYPE_NETWORK,
  DRIVER_TYPE_STORAGE,
  DRIVER_TYPE_OTHER
};

// 驱动状态枚举
enum DriverStatus {
  DRIVER_STATUS_UNINITIALIZED,
  DRIVER_STATUS_INITIALIZING,
  DRIVER_STATUS_READY,
  DRIVER_STATUS_RUNNING,
  DRIVER_STATUS_ERROR,
  DRIVER_STATUS_DISABLED,
  DRIVER_STATUS_UNREGISTERED
};

// 设备状态枚举
enum DeviceStatus {
  DEVICE_STATUS_DISCONNECTED,
  DEVICE_STATUS_CONNECTING,
  DEVICE_STATUS_CONNECTED,
  DEVICE_STATUS_DISCOVERED,
  DEVICE_STATUS_ERROR
};

// 驱动信息结构
typedef struct {
  String name;
  String type;
  String version;
  String vendor;
  DriverType driverType;
  DriverStatus status;
  bool enabled;
  String deviceId;
  String deviceName;
  String deviceType;
  String firmwareVersion;
  unsigned long lastActiveTime;
  unsigned long startTime;
  int errorCount;
} DriverInfo;

// 设备信息结构
typedef struct {
  String deviceId;
  String deviceName;
  String deviceType;
  String driverName;
  DeviceStatus status;
  String connectionInfo;
  unsigned long discoveredTime;
  unsigned long lastUpdateTime;
  std::map<String, String> properties;
} DeviceInfo;

// 基础驱动接口，所有驱动类型都应继承自该接口
class IDriver {
public:
  virtual ~IDriver() {}
  
  // 获取驱动名称
  virtual String getName() const = 0;
  
  // 获取驱动类型
  virtual DriverType getDriverType() const = 0;
  
  // 检测驱动与硬件是否匹配
  virtual bool matchHardware() = 0;
  
  // 获取驱动状态
  virtual DriverStatus getStatus() const = 0;
  
  // 设置驱动状态
  virtual void setStatus(DriverStatus status) = 0;
  
  // 判断驱动是否启用
  virtual bool isEnabled() const = 0;
  
  // 设置驱动启用状态
  virtual void setEnabled(bool enabled) = 0;
};

// 驱动注册中心类
class DriverRegistry {
private:
  
  // 驱动列表
  std::map<String, ISensorDriver*> sensorDrivers;     // 传感器驱动，键为驱动名称
  std::map<String, IDisplayDriver*> displayDrivers;   // 显示驱动，键为驱动名称
  std::map<String, AudioDriver*> audioDrivers;        // 音频驱动，键为驱动名称
  
  // 设备信息列表
  std::map<String, DeviceInfo> deviceInfos;           // 设备信息，键为设备ID
  
  // 驱动信息列表
  std::map<String, DriverInfo> driverInfos;           // 驱动信息，键为驱动名称
  
  // 事件总线指针
  EventBus* eventBus;
  
  // 扫描配置
  bool scanningEnabled;
  unsigned long scanInterval;
  unsigned long lastScanTime;
  
  // 互斥锁
  #if PLATFORM_ESP32
  SemaphoreHandle_t registryMutex;
  #elif PLATFORM_ESP8266
  // ESP8266 doesn't use FreeRTOS semaphores
  #endif
  
  /**
   * @brief 构造函数
   * 
   * 私有构造函数，用于初始化驱动注册中心。
   */
  DriverRegistry() {
    // 周期扫描默认关闭。
    //
    // 原来开着 30 秒一次的全量扫描，后果是主循环里每半分钟就把
    // 所有驱动重新 init() 一遍——I2C 探测、单总线握手全部重来，
    // 期间主循环被完全占住（实测每轮扫描数百毫秒到数秒）。
    //
    // 而扫描本身在 init() 里已经完整做过一次了，硬件不会自己插拔。
    // 真有热插拔需求时，调用方显式调 scanDevices()，
    // 或者调 setScanningEnabled(true) 打开。
    scanningEnabled = false;
    scanInterval = 30000; // 仅在显式开启周期扫描时生效
    lastScanTime = 0;
    eventBus = EventBus::getInstance();
    #if PLATFORM_ESP32
    // 必须使用【递归】互斥量。
    //
    // 注册表存在明确的重入调用链：
    //   enableCompatibleModules()  持锁遍历 -> enableDriver()          再次取同一把锁
    //   disableIncompatibleModules() 持锁遍历 -> disableDriver()/updateDeviceStatus()
    //
    // xSemaphoreCreateMutex() 是非递归的，同一任务重复 xSemaphoreTake 会永久阻塞
    // （FreeRTOS 不检测这种自死锁）。实测表现为日志停在
    // "Enabling compatible modules..." 后不再输出，整机启动卡死。
    //
    // 改用递归互斥量后，本文件所有 Take/Give 必须同步换成 Recursive 版本。
    registryMutex = xSemaphoreCreateRecursiveMutex();
    #endif
  }
  
  // 私有方法：更新驱动状态
  void updateDriverStatus(const String& driverName, DriverStatus status) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    auto it = driverInfos.find(driverName);
    if (it != driverInfos.end()) {
      it->second.status = status;
      it->second.lastActiveTime = millis();
      
      // 发布驱动更新事件
      auto driverData = std::make_shared<DriverEventData>(it->second.name, it->second.type);
      eventBus->publish(EVENT_DRIVER_UPDATED, driverData);
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
  }
  
  // 私有方法：更新设备状态
  void updateDeviceStatus(const String& deviceId, DeviceStatus status) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    auto it = deviceInfos.find(deviceId);
    if (it != deviceInfos.end()) {
      it->second.status = status;
      it->second.lastUpdateTime = millis();
      
      // 发布设备状态变化事件
      auto deviceData = std::make_shared<DeviceEventData>(it->second.deviceName, it->second.deviceType, deviceId);
      eventBus->publish(EVENT_DEVICE_STATUS_CHANGED, deviceData);
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
  }
  
  // 私有方法：创建设备信息
  DeviceInfo createDeviceInfo(const String& deviceId, const String& deviceName, 
                              const String& deviceType, const String& driverName, 
                              DeviceStatus status, const String& connectionInfo) {
    DeviceInfo deviceInfo;
    deviceInfo.deviceId = deviceId;
    deviceInfo.deviceName = deviceName;
    deviceInfo.deviceType = deviceType;
    deviceInfo.driverName = driverName;
    deviceInfo.status = status;
    deviceInfo.connectionInfo = connectionInfo;
    deviceInfo.discoveredTime = millis();
    deviceInfo.lastUpdateTime = millis();
    return deviceInfo;
  }
  
  // 私有方法：发布设备发现事件
  void publishDeviceDiscovered(const DeviceInfo& deviceInfo) {
    auto deviceData = std::make_shared<DeviceEventData>(deviceInfo.deviceName, deviceInfo.deviceType, deviceInfo.deviceId);
    eventBus->publish(EVENT_DEVICE_DISCOVERED, deviceData);
  }
  
  // 私有方法：发布驱动错误事件
  void publishDriverError(const String& driverName, const String& message, int errorCode) {
    auto errorData = std::make_shared<SystemErrorEventData>(message, errorCode, driverName);
    eventBus->publish(EVENT_DRIVER_ERROR, errorData);
  }
  
  // 私有方法：发布设备连接事件
  void publishDeviceConnected(const DeviceInfo& deviceInfo) {
    auto deviceData = std::make_shared<DeviceEventData>(deviceInfo.deviceName, deviceInfo.deviceType, deviceInfo.deviceId);
    eventBus->publish(EVENT_DEVICE_CONNECTED, deviceData);
  }
  
  // 私有方法：处理传感器设备扫描结果
  void handleSensorScanResult(ISensorDriver* driver, bool initResult, const String& deviceId, const String& deviceName);

public:
  // 获取单例实例
  static DriverRegistry* getInstance() {
    static DriverRegistry instance;
    return &instance;
  }
  
  // 初始化驱动注册中心
  void init() {
    eventBus->publish(EVENT_SYSTEM_STARTUP, nullptr);
    Serial.println("DriverRegistry initialized");
    updateDriverStatus("DriverRegistry", DRIVER_STATUS_READY);
  }
  
  // 注册传感器驱动
  bool registerSensorDriver(ISensorDriver* driver) {
    if (driver == nullptr) {
      Serial.println("Error: Attempt to register null sensor driver");
      return false;
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    String driverName = driver->getTypeName();
    if (sensorDrivers.find(driverName) != sensorDrivers.end()) {
      Serial.printf("Error: Sensor driver already registered: %s\n", driverName.c_str());
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return false;
    }
    
    sensorDrivers[driverName] = driver;
    
    // 创建驱动信息
    DriverInfo info;
    info.name = driverName;
    info.type = "sensor";
    info.version = "1.0.0";
    info.vendor = "Unknown";
    info.driverType = DRIVER_TYPE_SENSOR;
    info.status = DRIVER_STATUS_UNINITIALIZED;
    info.enabled = false;
    info.deviceId = String(driver->getType());
    info.deviceName = driverName;
    info.deviceType = "sensor";
    info.firmwareVersion = "1.0.0";
    info.lastActiveTime = millis();
    info.startTime = millis();
    info.errorCount = 0;
    
    driverInfos[driverName] = info;
    
    // 发布驱动注册事件
    auto driverData = std::make_shared<DriverEventData>(info.name, info.type);
    eventBus->publish(EVENT_DRIVER_REGISTERED, driverData);
    
    Serial.printf("Sensor driver registered: %s\n", info.name.c_str());
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    return true;
  }
  
  // 注册显示驱动
  bool registerDisplayDriver(IDisplayDriver* driver) {
    if (driver == nullptr) {
      Serial.println("Error: Attempt to register null display driver");
      return false;
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    // 键名取自驱动自述，不再硬编码 "Eink_Driver"。
    // 参考同类实现：registerAudioDriver 用 driver->getType()，
    // registerSensorDriver 也用驱动自报的标识 —— 只有这里被写死了。
    String driverName = String(driver->getName());
    if (displayDrivers.find(driverName) != displayDrivers.end()) {
      Serial.printf("Error: Display driver already registered: %s\n", driverName.c_str());
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return false;
    }
    
    displayDrivers[driverName] = driver;
    
    // 创建驱动信息。
    // deviceId / deviceName 同样取自驱动，原来写死成 eink_display /
    // EinkDisplay，导致 TFT 驱动注册后仍显示为墨水屏。
    DriverInfo info;
    info.name = driverName;
    info.type = "display";
    info.version = "1.0.0";
    info.vendor = "Unknown";
    info.driverType = DRIVER_TYPE_DISPLAY;
    info.status = DRIVER_STATUS_UNINITIALIZED;
    info.enabled = false;
    info.deviceId = String(driver->getDeviceId());
    info.deviceName = driverName;
    info.deviceType = "display";
    info.firmwareVersion = "1.0.0";
    info.lastActiveTime = millis();
    info.startTime = millis();
    info.errorCount = 0;
    
    driverInfos[driverName] = info;
    
    // 发布驱动注册事件
    auto driverData = std::make_shared<DriverEventData>(info.name, info.type);
    eventBus->publish(EVENT_DRIVER_REGISTERED, driverData);
    
    Serial.printf("Display driver registered: %s\n", info.name.c_str());
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    return true;
  }
  
  // 注册音频驱动
  bool registerAudioDriver(AudioDriver* driver) {
    if (driver == nullptr) {
      Serial.println("Error: Attempt to register null audio driver");
      return false;
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    String driverName = String(driver->getType());
    if (audioDrivers.find(driverName) != audioDrivers.end()) {
      Serial.printf("Error: Audio driver already registered: %s\n", driverName.c_str());
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return false;
    }
    
    audioDrivers[driverName] = driver;
    
    // 创建驱动信息
    DriverInfo info;
    info.name = driverName;
    info.type = "audio";
    info.version = "1.0.0";
    info.vendor = "Unknown";
    info.driverType = DRIVER_TYPE_AUDIO;
    info.status = DRIVER_STATUS_UNINITIALIZED;
    info.enabled = false;
    info.deviceId = String(driver->getType());
    info.deviceName = "AudioDevice";
    info.deviceType = "audio";
    info.firmwareVersion = "1.0.0";
    info.lastActiveTime = millis();
    info.startTime = millis();
    info.errorCount = 0;
    
    driverInfos[driverName] = info;
    
    // 发布驱动注册事件
    auto driverData = std::make_shared<DriverEventData>(info.name, info.type);
    eventBus->publish(EVENT_DRIVER_REGISTERED, driverData);
    
    Serial.printf("Audio driver registered: %s\n", info.name.c_str());
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    return true;
  }
  
  // 卸载驱动
  bool unregisterDriver(const String& driverName) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    // 查找并移除传感器驱动
    auto sensorIt = sensorDrivers.find(driverName);
    if (sensorIt != sensorDrivers.end()) {
      // 发布驱动卸载事件
      auto driverData = std::make_shared<DriverEventData>(driverName, "sensor");
      eventBus->publish(EVENT_DRIVER_UNREGISTERED, driverData);
      
      // 更新驱动状态
      updateDriverStatus(driverName, DRIVER_STATUS_UNREGISTERED);
      
      delete sensorIt->second;
      sensorDrivers.erase(sensorIt);
      
      // 移除驱动信息
      driverInfos.erase(driverName);
      
      Serial.printf("Sensor driver unregistered: %s\n", driverName.c_str());
      
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return true;
    }
    
    // 查找并移除显示驱动
    auto displayIt = displayDrivers.find(driverName);
    if (displayIt != displayDrivers.end()) {
      // 发布驱动卸载事件
      auto driverData = std::make_shared<DriverEventData>(driverName, "display");
      eventBus->publish(EVENT_DRIVER_UNREGISTERED, driverData);
      
      // 更新驱动状态
      updateDriverStatus(driverName, DRIVER_STATUS_UNREGISTERED);
      
      delete displayIt->second;
      displayDrivers.erase(displayIt);
      
      // 移除驱动信息
      driverInfos.erase(driverName);
      
      Serial.printf("Display driver unregistered: %s\n", driverName.c_str());
      
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return true;
    }
    
    // 查找并移除音频驱动
    auto audioIt = audioDrivers.find(driverName);
    if (audioIt != audioDrivers.end()) {
      // 发布驱动卸载事件
      auto driverData = std::make_shared<DriverEventData>(driverName, "audio");
      eventBus->publish(EVENT_DRIVER_UNREGISTERED, driverData);
      
      // 更新驱动状态
      updateDriverStatus(driverName, DRIVER_STATUS_UNREGISTERED);
      
      delete audioIt->second;
      audioDrivers.erase(audioIt);
      
      // 移除驱动信息
      driverInfos.erase(driverName);
      
      Serial.printf("Audio driver unregistered: %s\n", driverName.c_str());
      
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return true;
    }
    
    Serial.printf("Error: Driver not found for unregistration: %s\n", driverName.c_str());
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return false;
  }
  
  // 获取所有传感器驱动
  std::vector<ISensorDriver*> getSensorDrivers() {
    std::vector<ISensorDriver*> drivers;
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (const auto& pair : sensorDrivers) {
      drivers.push_back(pair.second);
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return drivers;
  }
  
  // 获取所有显示驱动
  std::vector<IDisplayDriver*> getDisplayDrivers() {
    std::vector<IDisplayDriver*> drivers;
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (const auto& pair : displayDrivers) {
      drivers.push_back(pair.second);
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return drivers;
  }
  
  // 获取所有音频驱动
  std::vector<AudioDriver*> getAudioDrivers() {
    std::vector<AudioDriver*> drivers;
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (const auto& pair : audioDrivers) {
      drivers.push_back(pair.second);
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return drivers;
  }
  
  // 根据传感器类型获取驱动
  ISensorDriver* getSensorDriver(SensorType type) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (const auto& pair : sensorDrivers) {
      if (pair.second->getType() == type) {
        ISensorDriver* driver = pair.second;
        #if PLATFORM_ESP32
        if (registryMutex) {
          xSemaphoreGiveRecursive(registryMutex);
        }
        #endif
        return driver;
      }
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return nullptr;
  }
  
  // 根据驱动名称获取传感器驱动
  ISensorDriver* getSensorDriverByName(const String& name) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    auto it = sensorDrivers.find(name);
    if (it != sensorDrivers.end()) {
      ISensorDriver* driver = it->second;
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return driver;
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return nullptr;
  }
  
  // 根据显示类型获取驱动
  IDisplayDriver* getDisplayDriver(DisplayCategory type) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (const auto& pair : displayDrivers) {
      if (pair.second->getDisplayType() == type) {
        IDisplayDriver* driver = pair.second;
        #if PLATFORM_ESP32
        if (registryMutex) {
          xSemaphoreGiveRecursive(registryMutex);
        }
        #endif
        return driver;
      }
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return nullptr;
  }
  
  // 自动检测传感器驱动 - 优化版，减少初始化时间
  ISensorDriver* autoDetectSensorDriver() {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    std::vector<ISensorDriver*> drivers;
    for (const auto& pair : sensorDrivers) {
      drivers.push_back(pair.second);
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    for (auto driver : drivers) {
      String driverName = driver->getTypeName();
      updateDriverStatus(driverName, DRIVER_STATUS_INITIALIZING);
      
      // 先使用matchHardware()快速检测硬件，减少不必要的完整初始化
      if (driver->matchHardware()) {
        // 硬件匹配成功，进行完整初始化
        SensorConfig config;
        config.type = driver->getType();
        config.pin = -1;
        config.address = 0;
        config.updateInterval = 60000;
        config.tempOffset = 0.0;
        config.humOffset = 0.0;
        
        if (driver->init(config)) {
          updateDriverStatus(driverName, DRIVER_STATUS_READY);
          
          // 创建设备信息
          String deviceId = String(driver->getType());
          DeviceInfo deviceInfo = createDeviceInfo(deviceId, driverName, "sensor", 
                                                 driverName, DEVICE_STATUS_DISCOVERED, "Auto-detected");
          
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
          }
          #endif
          deviceInfos[deviceId] = deviceInfo;
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreGiveRecursive(registryMutex);
          }
          #endif
          
          // 发布传感器发现事件
          publishDeviceDiscovered(deviceInfo);
          
          return driver;
        }
      }
      
      updateDriverStatus(driverName, DRIVER_STATUS_ERROR);
      
      // 发布驱动错误事件
      publishDriverError(driverName, "Driver initialization failed", 2001);
    }
    return nullptr;
  }
  
  // 自动检测显示驱动（只支持EINK）
  IDisplayDriver* autoDetectDisplayDriver() {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    if (displayDrivers.empty()) {
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      Serial.println("No display drivers registered");
      return nullptr;
    }
    
    std::vector<IDisplayDriver*> drivers;
    for (const auto& pair : displayDrivers) {
      drivers.push_back(pair.second);
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    for (auto driver : drivers) {
      String driverName = String(driver->getName());
      updateDriverStatus(driverName, DRIVER_STATUS_INITIALIZING);
      
      // 先使用matchHardware()快速检测硬件，减少不必要的完整初始化
      if (driver->matchHardware()) {
        // 硬件匹配成功，进行完整初始化
        if (driver->init()) {
          updateDriverStatus(driverName, DRIVER_STATUS_READY);
          
          // 创建设备信息。deviceId / deviceName 都取自驱动，
          // 否则 TFT 驱动也会被登记成 eink_display。
          String deviceId = String(driver->getDeviceId());
          DeviceInfo deviceInfo = createDeviceInfo(deviceId, String(driver->getName()), "display",
                                                 driverName, DEVICE_STATUS_DISCOVERED, "Auto-detected");
          
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
          }
          #endif
          deviceInfos[deviceId] = deviceInfo;
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreGiveRecursive(registryMutex);
          }
          #endif
          
          // 发布设备发现事件
          publishDeviceDiscovered(deviceInfo);
          
          return driver;
        }
      }
      
      updateDriverStatus(driverName, DRIVER_STATUS_ERROR);
      
      // 发布驱动错误事件
      publishDriverError(driverName, "Eink driver initialization failed", 2002);
    }
    
    return nullptr;
  }
  
  // 自动检测音频驱动
  AudioDriver* autoDetectAudioDriver() {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    if (audioDrivers.empty()) {
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      Serial.println("No audio drivers registered");
      return nullptr;
    }
    
    std::vector<AudioDriver*> drivers;
    for (const auto& pair : audioDrivers) {
      drivers.push_back(pair.second);
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    for (auto driver : drivers) {
      String driverName = String(driver->getType());
      updateDriverStatus(driverName, DRIVER_STATUS_INITIALIZING);
      
      // 先使用matchHardware()快速检测硬件，减少不必要的完整初始化
      if (driver->matchHardware()) {
        // 硬件匹配成功，进行完整初始化
        if (driver->init()) {
          updateDriverStatus(driverName, DRIVER_STATUS_READY);
          
          // 创建设备信息
          String deviceId = String(driver->getType());
          DeviceInfo deviceInfo = createDeviceInfo(deviceId, "AudioDevice", "audio", 
                                                 driverName, DEVICE_STATUS_DISCOVERED, "Auto-detected");
          
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
          }
          #endif
          deviceInfos[deviceId] = deviceInfo;
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreGiveRecursive(registryMutex);
          }
          #endif
          
          // 发布设备发现事件
          publishDeviceDiscovered(deviceInfo);
          
          return driver;
        }
      }
      
      updateDriverStatus(driverName, DRIVER_STATUS_ERROR);
      
      // 发布驱动错误事件
      publishDriverError(driverName, "Audio driver initialization failed", 2003);
    }
    
    return nullptr;
  }
  
  // 启用驱动
  bool enableDriver(const String& driverName) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    auto it = driverInfos.find(driverName);
    if (it != driverInfos.end() && !it->second.enabled) {
      it->second.enabled = true;
      it->second.status = DRIVER_STATUS_RUNNING;
      it->second.lastActiveTime = millis();
      
      // 发布驱动启用事件
      auto driverData = std::make_shared<DriverEventData>(driverName, it->second.type);
      eventBus->publish(EVENT_DRIVER_ENABLED, driverData);
      
      Serial.printf("Driver enabled: %s\n", driverName.c_str());
      
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return true;
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return false;
  }
  
  // 禁用驱动
  bool disableDriver(const String& driverName) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    auto it = driverInfos.find(driverName);
    if (it != driverInfos.end() && it->second.enabled) {
      it->second.enabled = false;
      it->second.status = DRIVER_STATUS_DISABLED;
      
      // 发布驱动禁用事件
      auto driverData = std::make_shared<DriverEventData>(driverName, it->second.type);
      eventBus->publish(EVENT_DRIVER_DISABLED, driverData);
      
      Serial.printf("Driver disabled: %s\n", driverName.c_str());
      
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return true;
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return false;
  }
  
  // 获取驱动信息
  std::vector<DriverInfo> getDriverInfos() {
    std::vector<DriverInfo> infos;
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (const auto& pair : driverInfos) {
      infos.push_back(pair.second);
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return infos;
  }
  
  // 获取设备信息
  std::vector<DeviceInfo> getDeviceInfos() {
    std::vector<DeviceInfo> infos;
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (const auto& pair : deviceInfos) {
      infos.push_back(pair.second);
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return infos;
  }
  
  // 根据设备ID获取设备信息
  DeviceInfo* getDeviceInfo(const String& deviceId) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    auto it = deviceInfos.find(deviceId);
    if (it != deviceInfos.end()) {
      DeviceInfo* info = &(it->second);
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return info;
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return nullptr;
  }
  
  // 设置设备属性
  bool setDeviceProperty(const String& deviceId, const String& propertyName, const String& propertyValue) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    auto it = deviceInfos.find(deviceId);
    if (it != deviceInfos.end()) {
      it->second.properties[propertyName] = propertyValue;
      it->second.lastUpdateTime = millis();
      
      #if PLATFORM_ESP32
      if (registryMutex) {
        xSemaphoreGiveRecursive(registryMutex);
      }
      #endif
      return true;
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return false;
  }
  
  // 获取设备属性
  String getDeviceProperty(const String& deviceId, const String& propertyName) {
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    auto it = deviceInfos.find(deviceId);
    if (it != deviceInfos.end()) {
      auto propIt = it->second.properties.find(propertyName);
      if (propIt != it->second.properties.end()) {
        String value = propIt->second;
        #if PLATFORM_ESP32
        if (registryMutex) {
          xSemaphoreGiveRecursive(registryMutex);
        }
        #endif
        return value;
      }
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    return "";
  }
  
  // 扫描设备
  void scanDevices() {
    if (!scanningEnabled) {
      return;
    }
    
    Serial.println("Scanning for devices...");
    unsigned long scanStartTime = millis();
    
    // 标记所有设备为断开连接
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (auto& pair : deviceInfos) {
      if (pair.second.status == DEVICE_STATUS_CONNECTED) {
        updateDeviceStatus(pair.first, DEVICE_STATUS_DISCONNECTED);
      }
    }
    
    // 复制驱动列表，避免在扫描过程中修改
    std::vector<ISensorDriver*> sensorDriversCopy;
    for (const auto& pair : sensorDrivers) {
      sensorDriversCopy.push_back(pair.second);
    }
    
    std::vector<IDisplayDriver*> displayDriversCopy;
    for (const auto& pair : displayDrivers) {
      displayDriversCopy.push_back(pair.second);
    }
    
    std::vector<AudioDriver*> audioDriversCopy;
    for (const auto& pair : audioDrivers) {
      audioDriversCopy.push_back(pair.second);
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    // 扫描传感器设备
    for (auto driver : sensorDriversCopy) {
      String driverName = driver->getTypeName();
      String deviceId = String(driver->getType());
      String deviceName = driverName;
      
      updateDriverStatus(driverName, DRIVER_STATUS_INITIALIZING);
      
      // 尝试初始化驱动
      SensorConfig config;
      config.type = driver->getType();
      config.pin = -1;
      config.address = 0;
      config.updateInterval = 60000;
      config.tempOffset = 0.0;
      config.humOffset = 0.0;
      
      bool initResult = driver->init(config);
      
      if (initResult) {
        updateDriverStatus(driverName, DRIVER_STATUS_READY);
        
        #if PLATFORM_ESP32
        if (registryMutex) {
          xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
        }
        #endif
        auto it = deviceInfos.find(deviceId);
        if (it != deviceInfos.end()) {
          // 更新现有设备信息
          updateDeviceStatus(deviceId, DEVICE_STATUS_CONNECTED);
          it->second.lastUpdateTime = millis();
          
          // 发布设备发现和连接事件
          DeviceInfo tempDeviceInfo = it->second;
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreGiveRecursive(registryMutex);
          }
          #endif
          publishDeviceDiscovered(tempDeviceInfo);
          publishDeviceConnected(tempDeviceInfo);
        } else {
          // 创建新设备信息
          DeviceInfo deviceInfo = createDeviceInfo(deviceId, deviceName, "sensor", 
                                                 driverName, DEVICE_STATUS_CONNECTED, "Connected");
          deviceInfos[deviceId] = deviceInfo;
          
          // 发布设备发现和连接事件
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreGiveRecursive(registryMutex);
          }
          #endif
          publishDeviceDiscovered(deviceInfo);
          publishDeviceConnected(deviceInfo);
        }
      } else {
        updateDriverStatus(driverName, DRIVER_STATUS_ERROR);
        publishDriverError(driverName, "Device scan failed", 2003);
      }
    }
    
    // 扫描显示设备（只支持EINK）
    for (auto driver : displayDriversCopy) {
      String driverName = String(driver->getName());
      // deviceId / deviceName 取自驱动自身。
      // 原来用 DisplayCategory 枚举值当 deviceId、名字写死 EinkDisplay，
      // 结果 TFT 驱动被记成墨水屏。
      String deviceId = String(driver->getDeviceId());
      String deviceName = String(driver->getName());
      
      updateDriverStatus(driverName, DRIVER_STATUS_INITIALIZING);
      
      bool initResult = driver->init();
      
      if (initResult) {
        updateDriverStatus(driverName, DRIVER_STATUS_READY);
        
        #if PLATFORM_ESP32
        if (registryMutex) {
          xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
        }
        #endif
        auto it = deviceInfos.find(deviceId);
        if (it != deviceInfos.end()) {
          // 更新现有设备信息
          updateDeviceStatus(deviceId, DEVICE_STATUS_CONNECTED);
          it->second.lastUpdateTime = millis();
          
          // 发布设备发现和连接事件
          DeviceInfo tempDeviceInfo = it->second;
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreGiveRecursive(registryMutex);
          }
          #endif
          publishDeviceDiscovered(tempDeviceInfo);
          publishDeviceConnected(tempDeviceInfo);
        } else {
          // 创建新设备信息
          DeviceInfo deviceInfo = createDeviceInfo(deviceId, deviceName, "display", 
                                                 driverName, DEVICE_STATUS_CONNECTED, "Connected");
          deviceInfos[deviceId] = deviceInfo;
          
          // 发布设备发现和连接事件
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreGiveRecursive(registryMutex);
          }
          #endif
          publishDeviceDiscovered(deviceInfo);
          publishDeviceConnected(deviceInfo);
        }
      } else {
        updateDriverStatus(driverName, DRIVER_STATUS_ERROR);
        publishDriverError(driverName, "Eink device scan failed", 2004);
      }
    }
    
    // 扫描音频设备
    for (auto driver : audioDriversCopy) {
      String driverName = String(driver->getType());
      String deviceId = String(driver->getType());
      String deviceName = "AudioDevice";
      
      updateDriverStatus(driverName, DRIVER_STATUS_INITIALIZING);
      
      bool initResult = driver->init();
      
      if (initResult) {
        updateDriverStatus(driverName, DRIVER_STATUS_READY);
        
        #if PLATFORM_ESP32
        if (registryMutex) {
          xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
        }
        #endif
        auto it = deviceInfos.find(deviceId);
        if (it != deviceInfos.end()) {
          // 更新现有设备信息
          updateDeviceStatus(deviceId, DEVICE_STATUS_CONNECTED);
          it->second.lastUpdateTime = millis();
          
          // 发布设备发现和连接事件
          DeviceInfo tempDeviceInfo = it->second;
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreGiveRecursive(registryMutex);
          }
          #endif
          publishDeviceDiscovered(tempDeviceInfo);
          publishDeviceConnected(tempDeviceInfo);
        } else {
          // 创建新设备信息
          DeviceInfo deviceInfo = createDeviceInfo(deviceId, deviceName, "audio", 
                                                 driverName, DEVICE_STATUS_CONNECTED, "Connected");
          deviceInfos[deviceId] = deviceInfo;
          
          // 发布设备发现和连接事件
          #if PLATFORM_ESP32
          if (registryMutex) {
            xSemaphoreGiveRecursive(registryMutex);
          }
          #endif
          publishDeviceDiscovered(deviceInfo);
          publishDeviceConnected(deviceInfo);
        }
      } else {
        updateDriverStatus(driverName, DRIVER_STATUS_ERROR);
        publishDriverError(driverName, "Audio device scan failed", 2005);
      }
    }
    
    lastScanTime = millis();
    
    size_t deviceCount = 0;
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
      deviceCount = deviceInfos.size();
      xSemaphoreGiveRecursive(registryMutex);
    }
    #else
    deviceCount = deviceInfos.size();
    #endif
    
    Serial.printf("Device scan completed in %lu ms. Found %d devices.\n", millis() - scanStartTime, deviceCount);
  }
  
  // 设置扫描间隔
  void setScanInterval(unsigned long interval) {
    scanInterval = interval;
    Serial.printf("Device scan interval set to %lu ms\n", interval);
  }
  
  // 启用/禁用设备扫描
  void setScanningEnabled(bool enabled) {
    scanningEnabled = enabled;
    Serial.printf("Device scanning %s\n", enabled ? "enabled" : "disabled");
  }
  
  // 获取扫描状态
  bool isScanningEnabled() {
    return scanningEnabled;
  }
  
  // 循环处理。默认不做任何事——周期扫描默认关闭，见构造函数注释。
  void loop() {
    // 定期扫描设备。
    //
    // lastScanTime 必须在【进入扫描之前】打点，不能用扫描结束时的时间。
    // 原实现只在 scanDevices() 末尾赋值 lastScanTime = millis()：
    // 单轮扫描（含全部驱动 init）一旦耗时接近或超过 scanInterval，
    // 结束时的时间差会立刻再次超过间隔，下一轮 loop() 马上又全量扫描，
    // 形成"扫描—初始化—再扫描"的连续空转，把主循环占满。
    if (scanningEnabled && (millis() - lastScanTime > scanInterval)) {
      lastScanTime = millis();
      scanDevices();
    }
  }
  
  // 动态检测硬件变化
  bool detectHardwareChanges() {
    Serial.println("检测硬件变化...");
    
    bool hardwareChanged = false;
    
    // 记录当前设备状态
    std::map<String, bool> currentDevices;
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (auto& device : deviceInfos) {
      currentDevices[device.second.deviceId] = true;
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    // 执行硬件匹配检测
    performHardwareMatch();
    
    // 检测新增设备
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (auto& info : driverInfos) {
      if (info.second.status == DRIVER_STATUS_READY) {
        String deviceId = String(info.second.deviceId);
        if (currentDevices.find(deviceId) == currentDevices.end()) {
          // 新设备被检测到
          Serial.printf("检测到新设备: %s\n", info.second.name.c_str());
          hardwareChanged = true;
        }
      }
    }
    
    // 检测移除的设备
    for (auto& device : deviceInfos) {
      bool driverExists = false;
      for (auto& info : driverInfos) {
        if (info.second.name == device.second.driverName && info.second.status == DRIVER_STATUS_READY) {
          driverExists = true;
          break;
        }
      }
      
      if (!driverExists && device.second.status == DEVICE_STATUS_CONNECTED) {
        // 设备被移除
        Serial.printf("设备已移除: %s\n", device.second.deviceName.c_str());
        updateDeviceStatus(device.second.deviceId, DEVICE_STATUS_DISCONNECTED);
        hardwareChanged = true;
      }
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    if (hardwareChanged) {
      // 发布硬件变化事件
      eventBus->publish(EVENT_HARDWARE_CHANGED, nullptr);
      Serial.println("硬件变化检测完成，发现变化");
    } else {
      Serial.println("硬件变化检测完成，未发现变化");
    }
    
    return hardwareChanged;
  }
  
  // 重新适配硬件变化
  void reconfigureHardware() {
    Serial.println("重新适配硬件...");
    
    // 执行硬件匹配检测
    performHardwareMatch();
    
    // 启用兼容模块
    enableCompatibleModules();
    
    // 禁用不兼容模块
    disableIncompatibleModules();
    
    // 打印自检结果
    printSelfCheckResult();
    
    Serial.println("硬件重新适配完成");
  }
  
  // 清除所有驱动
  void clear() {
    // 发布系统关闭事件
    eventBus->publish(EVENT_SYSTEM_SHUTDOWN, nullptr);
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    Serial.println("Clearing all drivers...");
    
    // 清除传感器驱动
    for (const auto& pair : sensorDrivers) {
      // 发布驱动卸载事件
      auto driverData = std::make_shared<DriverEventData>(pair.first, "sensor");
      eventBus->publish(EVENT_DRIVER_UNREGISTERED, driverData);
      
      delete pair.second;
    }
    sensorDrivers.clear();
    
    // 清除显示驱动
    for (const auto& pair : displayDrivers) {
      // 发布驱动卸载事件
      // 键就是注册时用的名字，直接用，不要重新拼一个。
      String driverName = pair.first;
      auto driverData = std::make_shared<DriverEventData>(driverName, "display");
      eventBus->publish(EVENT_DRIVER_UNREGISTERED, driverData);
      
      delete pair.second;
    }
    displayDrivers.clear();
    
    // 清除音频驱动
    for (const auto& pair : audioDrivers) {
      // 发布驱动卸载事件
      String driverName = pair.first;
      auto driverData = std::make_shared<DriverEventData>(driverName, "audio");
      eventBus->publish(EVENT_DRIVER_UNREGISTERED, driverData);
      
      delete pair.second;
    }
    audioDrivers.clear();
    
    driverInfos.clear();
    deviceInfos.clear();
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    Serial.println("All drivers cleared");
  }
  
  // 执行驱动硬件匹配检测
  bool performHardwareMatch() {
    Serial.println("Performing hardware match detection...");
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    
    // 复制驱动列表，避免在检测过程中修改
    std::vector<ISensorDriver*> sensorDriversCopy;
    for (const auto& pair : sensorDrivers) {
      sensorDriversCopy.push_back(pair.second);
    }
    
    std::vector<IDisplayDriver*> displayDriversCopy;
    for (const auto& pair : displayDrivers) {
      displayDriversCopy.push_back(pair.second);
    }
    
    std::vector<AudioDriver*> audioDriversCopy;
    for (const auto& pair : audioDrivers) {
      audioDriversCopy.push_back(pair.second);
    }
    
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    bool allMatched = true;
    
    // 检测传感器驱动
    //
    // 这里有 70 多个传感器驱动，每个 matchHardware() 都会真的去 init()
    // 并 readData() 一次。在没有对应硬件的机器上（以及仿真环境里），
    // 每次探测都要等 I2C/1-Wire 超时，串行跑完会拖到分钟级，
    // 导致后面的显示驱动检测根本轮不到。
    //
    // 因此给检测加一个总时间预算：超时后立即停止继续探测，
    // 未检测的驱动标记为 UNKNOWN 而不是 ERROR——它们既没被证实存在，
    // 也没被证实不存在，标成 ERROR 会让上层误判为故障。
    Serial.println("Checking sensor drivers...");
    unsigned long matchBudgetMs = INKCLOCK_HWMATCH_BUDGET_MS;
    unsigned long matchStart = millis();
    int probeCount = 0;

    for (auto driver : sensorDriversCopy) {
      String driverName = driver->getTypeName();

      if (millis() - matchStart > matchBudgetMs) {
        updateDriverStatus(driverName, DRIVER_STATUS_UNINITIALIZED);
        continue;   // 预算耗尽，只标记不探测
      }

      probeCount++;
      Serial.printf("[probe %d/%d] %s ...\n",
                    probeCount, (int)sensorDriversCopy.size(), driverName.c_str());
      Serial.flush();
      bool matched = driver->matchHardware();

      if (matched) {
        Serial.printf("✓ %s driver matches hardware\n", driverName.c_str());
      } else {
        if (INKCLOCK_HWMATCH_VERBOSE) {
          Serial.printf("✗ %s driver does not match hardware\n", driverName.c_str());
        }
        allMatched = false;
      }

      updateDriverStatus(driverName, matched ? DRIVER_STATUS_READY : DRIVER_STATUS_ERROR);
    }

    Serial.printf("Sensor probe finished: %d probed, %lu ms elapsed\n",
                  probeCount, (unsigned long)(millis() - matchStart));
    
    // 检测显示驱动（只支持EINK）
    Serial.println("Checking display drivers...");
    for (auto driver : displayDriversCopy) {
      String driverName = String(driver->getName());
      bool matched = driver->matchHardware();
      
      if (matched) {
        Serial.printf("✓ %s driver matches hardware\n", driverName.c_str());
      } else {
        Serial.printf("✗ %s driver does not match hardware\n", driverName.c_str());
        allMatched = false;
      }
      
      // 更新驱动状态
      updateDriverStatus(driverName, matched ? DRIVER_STATUS_READY : DRIVER_STATUS_ERROR);
    }
    
    // 检测音频驱动
    Serial.println("Checking audio drivers...");
    for (auto driver : audioDriversCopy) {
      String driverName = String(driver->getType());
      bool matched = driver->matchHardware();
      
      if (matched) {
        Serial.printf("✓ %s driver matches hardware\n", driverName.c_str());
      } else {
        Serial.printf("✗ %s driver does not match hardware\n", driverName.c_str());
        allMatched = false;
      }
      
      // 更新驱动状态
      updateDriverStatus(driverName, matched ? DRIVER_STATUS_READY : DRIVER_STATUS_ERROR);
    }
    
    return allMatched;
  }
  
  // 根据检测结果启用兼容模块
  void enableCompatibleModules() {
    Serial.println("Enabling compatible modules...");
    
    // 启用所有状态为READY的驱动
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (auto& info : driverInfos) {
      if (info.second.status == DRIVER_STATUS_READY && !info.second.enabled) {
        enableDriver(info.second.name);
      }
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
  }
  
  // 禁用不支持的功能模块
  void disableIncompatibleModules() {
    Serial.println("Disabling incompatible modules...");
    
    // 禁用所有状态为ERROR的驱动
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (auto& info : driverInfos) {
      if (info.second.status == DRIVER_STATUS_ERROR && info.second.enabled) {
        disableDriver(info.second.name);
      }
    }
    
    // 标记设备为不可用
    for (auto& device : deviceInfos) {
      bool driverFound = false;
      for (auto& info : driverInfos) {
        // 原来只认 READY，但 enableCompatibleModules() 已经把匹配成功的
        // 驱动推进到 RUNNING 了。于是这里把已经正常运行的设备又标成 ERROR，
        // 打印出 "ERROR [display] TFT_Driver"，而驱动状态那一栏明明写着
        // "✓ RUNNING"。两处判断基准必须一致。
        if (info.second.name == device.second.driverName &&
            (info.second.status == DRIVER_STATUS_READY ||
             info.second.status == DRIVER_STATUS_RUNNING) &&
            info.second.enabled) {
          driverFound = true;
          break;
        }
      }
      
      if (!driverFound) {
        updateDeviceStatus(device.second.deviceId, DEVICE_STATUS_ERROR);
      }
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
  }
  
  // 打印自检结果
  void printSelfCheckResult() {
    Serial.println("====================================");
    Serial.println("Self-Check Results:");
    Serial.println("====================================");
    
    // 打印驱动状态
    Serial.println("Driver Status:");
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreTakeRecursive(registryMutex, portMAX_DELAY);
    }
    #endif
    for (auto& info : driverInfos) {
      String statusStr;
      switch (info.second.status) {
        case DRIVER_STATUS_READY:
          statusStr = "READY   ";
          break;
        case DRIVER_STATUS_ERROR:
          statusStr = "ERROR   ";
          break;
        case DRIVER_STATUS_DISABLED:
          statusStr = "DISABLED";
          break;
        // enableDriver() 会把状态置为 RUNNING，
        // 但这里原来没有对应分支，于是已启用的驱动被打成 "UNKNOWN"，
        // 出现 "✓ UNKNOWN [display] TFT_Driver" 这种自相矛盾的输出。
        case DRIVER_STATUS_RUNNING:
          statusStr = "RUNNING ";
          break;
        case DRIVER_STATUS_INITIALIZING:
          statusStr = "INITING ";
          break;
        case DRIVER_STATUS_UNINITIALIZED:
          statusStr = "UNINIT  ";
          break;
        default:
          statusStr = "UNKNOWN ";
          break;
      }
      
      String enabledStr = info.second.enabled ? "✓" : "✗";
      Serial.printf("%s %s [%s] %s\n", enabledStr, statusStr.c_str(), info.second.type.c_str(), info.second.name.c_str());
    }
    
    Serial.println();
    
    // 打印设备状态
    Serial.println("Device Status:");
    for (auto& device : deviceInfos) {
      String statusStr;
      switch (device.second.status) {
        case DEVICE_STATUS_CONNECTED:
          statusStr = "CONNECTED";
          break;
        case DEVICE_STATUS_DISCONNECTED:
          statusStr = "DISCONNECTED";
          break;
        case DEVICE_STATUS_ERROR:
          statusStr = "ERROR";
          break;
        case DEVICE_STATUS_DISCOVERED:
          statusStr = "DISCOVERED";
          break;
        default:
          statusStr = "UNKNOWN";
          break;
      }
      
      Serial.printf("%s [%s] %s\n", statusStr.c_str(), device.second.deviceType.c_str(), device.second.deviceName.c_str());
    }
    #if PLATFORM_ESP32
    if (registryMutex) {
      xSemaphoreGiveRecursive(registryMutex);
    }
    #endif
    
    // 发布自检完成事件
    eventBus->publish(EVENT_SYSTEM_ACTIVE, nullptr);
  }
};



// 驱动注册宏
template <typename T>
void registerSensorDriver() {
  DriverRegistry::getInstance()->registerSensorDriver(new T());
}

template <typename T>
void registerDisplayDriver() {
  DriverRegistry::getInstance()->registerDisplayDriver(new T());
}

template <typename T>
void registerAudioDriver() {
  DriverRegistry::getInstance()->registerAudioDriver(new T());
}

#endif // DRIVER_REGISTRY_H
