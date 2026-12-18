/**
 * @file main.cpp
 * @brief 家用网络智能墨水屏万年历主程序
 * @author iswhat
 * @date 2025-12-26
 * @version 1.1
 * 
 * 该文件是家用网络智能墨水屏万年历的主入口文件，负责初始化所有模块、
 * 调度各模块的循环任务，并处理模块间的交互。
 * 
 * 主要功能：
 * 1. 系统初始化和模块管理
 * 2. 任务调度和循环执行
 * 3. 异常处理和系统容错
 * 4. 系统安全模式保障
 */

#include <Arduino.h>
#include "coresystem/config.h"
#include "coresystem/config_manager.h"
#include "coresystem/core_system.h"
#include "coresystem/platform_abstraction.h"
#include "coresystem/dependency_injection.h"
#include "application/display_manager.h"
#include "drivers/peripherals/display_driver.h"
// 两个显示驱动按 DISPLAY_TYPE 二选一编译（见 platformio.ini 的 build_src_filter）。
// eink_display 是墨水屏真机路径，tft_display 是仿真可见路径。
#ifdef USE_EINK_DISPLAY
  #include "drivers/peripherals/eink_display.h"
#endif
#ifdef USE_TFT_DISPLAY
  #include "drivers/peripherals/tft_display.h"
#if defined(INKCLOCK_VIRTUAL_DISPLAY)
#include "drivers/peripherals/virtual_display.h"
#endif
#endif
#include "application/wifi_manager.h"
#include "application/time_manager.h"
#include "application/weather_manager.h"
#include "application/sensor_manager.h"
#include "button_manager.h"
#include "application/web_server.h"
#include "application/power_manager.h"
#include "application/lunar_manager.h"
#include "application/api_manager.h"
#include "application/geo_manager.h"
#include "coresystem/spiffs_manager.h"
#include "application/feedback_manager.h"
#include "coresystem/hardware_detector.h"
#include "coresystem/feature_manager.h"
#include "coresystem/performance_monitor.h"
#include "coresystem/storage_manager.h"
#include "coresystem/error_handling.h"
#include "coresystem/network_manager.h"
#include <memory>  // 添加智能指针支持
#include "coresystem/module_registry.h"  // 添加模块注册表支持

// 全局变量用于按钮回调 - 移到类定义之后

// 传感器驱动头文件
#include "drivers/peripherals/dht22_driver.h"
#include "drivers/peripherals/sht30_driver.h"
#include "drivers/peripherals/am2302_driver.h"
#include "drivers/peripherals/sht20_driver.h"
#include "drivers/peripherals/sht21_driver.h"
#include "drivers/peripherals/sht40_driver.h"
#include "drivers/peripherals/hdc1080_driver.h"
#include "drivers/peripherals/htu21d_driver.h"
#include "drivers/peripherals/si7021_driver.h"
#include "drivers/peripherals/bme280_driver.h"
#include "drivers/peripherals/bme680_driver.h"
#include "drivers/peripherals/lps25hb_driver.h"
#include "drivers/peripherals/bmp388_driver.h"
#include "drivers/peripherals/hc_sr501_driver.h"
#include "drivers/peripherals/hc_sr505_driver.h"
#include "drivers/peripherals/re200b_driver.h"
#include "drivers/peripherals/ld2410_driver.h"
#include "drivers/peripherals/bh1750_driver.h"
#include "drivers/peripherals/tsl2561_driver.h"
#include "drivers/peripherals/gy30_driver.h"
#include "drivers/peripherals/si1145_driver.h"
#include "drivers/peripherals/mq2_driver.h"
#include "drivers/peripherals/mq5_driver.h"
#include "drivers/peripherals/mq7_driver.h"
#include "drivers/peripherals/mq135_driver.h"
#include "drivers/peripherals/tgs2600_driver.h"
#include "drivers/peripherals/sgp30_driver.h"
#include "drivers/peripherals/ir_flame_driver.h"

#if ENABLE_AUDIO
  #include "audio_manager.h"
#endif

#if ENABLE_BLUETOOTH
  #include "bluetooth_manager.h"
#endif

#if ENABLE_CAMERA
  #include "camera_manager.h"
#endif

#if ENABLE_STOCK
  #include "application/stock_manager.h"
#endif

#if ENABLE_MESSAGE
  #include "application/message_manager.h"
#endif

#if ENABLE_PLUGIN
  // 用 coresystem/ 版：这是全工程唯一有 .cpp 实现的 PluginManager。
  // 原先包含的 extensions/plugin_manager.h 声明了一整套同名类但没有任何
  // 实现文件，与 coresystem 版构成 ODR 冲突。详见 registerModules() 的说明。
  #include "coresystem/plugin_manager.h"
#endif

#if ENABLE_WEBCLIENT
  #include "application/web_client.h"
#endif

#if ENABLE_SCENE
  #include "application/scene_manager.h"
#endif

#if ENABLE_FONT
  #include "coresystem/font_manager.h"
#endif

#if ENABLE_TF_CARD
  #include "coresystem/tf_card_manager.h"
#endif

#include "coresystem/module_wrappers.h"

#if ENABLE_IPV6
  #include "ipv6_server.h"
#endif

#if ENABLE_FIRMWARE
  #include "firmware_manager.h"
#endif

#if ENABLE_TOUCH
  #include "touch_manager.h"
#endif

/**
 * @brief 全局对象实例
 *
 * 所有功能模块的全局实例，用于在setup和loop函数中访问各个模块
 */
// Security: Use smart pointer instead of raw pointer to prevent memory leaks and dangling pointers
std::unique_ptr<ModuleRegistry> moduleRegistry;

// ---------------------------------------------------------------------------
// 核心管理器实例
//
// 这些管理器此前只作为各 ModuleWrapper 的私有成员存在，而 ModuleWrapper 需要
// 模块注册表才能被创建。注册表默认关闭时它们从未被构造，DependencyInjection
// 容器也就永远取不到实例 —— 而 DisplayManager 的每个绘制函数都以
//     auto timeManager = ...->getTimeManager();
//     if (!timeManager) return;
// 开头，于是整屏一帧都画不出来（表现为"能启动、能打印完成、屏幕全白"）。
//
// 这里显式持有实例并注册进 DI 容器，使显示链路不再依赖模块注册表。
// ---------------------------------------------------------------------------
// 统一加 g_ 前缀：工程里另有若干同名全局*指针*（如 scene_manager.cpp
// 的 SensorManager* sensorManager），同名会让链接期符号直接冲突。
TimeManager g_timeManager;
LunarManager g_lunarManager;
WeatherManager g_weatherManager;
SensorManager g_sensorManager;
PowerManager g_powerManager;
MessageManager g_messageManager;
#if ENABLE_FIRMWARE
// FirmwareManager 原先只存在于 FirmwareModuleWrapper 私有成员里，而模块注册表
// 默认关闭时 wrapper 不会被构造，DependencyInjection 的 getFirmwareManager()
// 永远返回 nullptr —— /api/firmware/* 三个接口实际全部不可用。
// 显式持有一个全局实例并注册进 DI 容器，与其它核心管理器一致。
FirmwareManager g_firmwareManager;
#endif

/**
 * @brief 把管理器实例注册进依赖注入容器
 *
 * 必须在任何 getXxxManager() 调用之前执行。
 * 原工程从未调用 registerInstance()/registerFactory()，容器恒空，
 * 这是"设备能跑但屏幕上什么都没有"的根本原因。
 */
void registerDependencyInjection() {
  DependencyInjectionContainer* di = DependencyInjectionContainer::getInstance();
  if (di == nullptr) {
    Serial.println("错误：依赖注入容器创建失败");
    return;
  }

  di->registerInstance(&g_timeManager, String("TimeManager"));
  di->registerInstance(&g_lunarManager, String("LunarManager"));
  di->registerInstance(&g_weatherManager, String("WeatherManager"));
  di->registerInstance(&g_sensorManager, String("SensorManager"));
  di->registerInstance(&g_powerManager, String("PowerManager"));
  di->registerInstance(&g_messageManager, String("MessageManager"));
#if ENABLE_FIRMWARE
  di->registerInstance(&g_firmwareManager, String("FirmwareManager"));
#endif

  // 单例类型：通过各自的 getInstance() 取得已有实例
  ConfigManager* cfg = ConfigManager::getInstance();
  if (cfg != nullptr) {
    di->registerInstance(cfg, String("ConfigManager"));
  }
  ErrorHandlingManager* err = ErrorHandlingManager::getInstance();
  if (err != nullptr) {
    di->registerInstance(err, String("ErrorHandlingManager"));
  }
  di->registerInstance(&CoreNetworkManager::getInstance(),
                       String("CoreNetworkManager"));

  Serial.println("依赖注入容器注册完成");
}

/**
 * @brief 初始化显示链路所依赖的核心管理器
 *
 * 这些 init() 原本只在 ModuleWrapper::init() 里调用，而 ModuleWrapper 依赖
 * 模块注册表。注册表关闭时 init() 一次都没执行，时间/天气/传感器数据为空，
 * 即使绘制分支进入了也只会画出空白骨架。
 *
 * 用静态标志保证幂等：将来打开 INKCLOCK_ENABLE_MODULE_REGISTRY 时，
 * 模块层再调一次 init() 也不会重复注册中断/定时器。
 */
void initCoreManagers() {
  static bool initialized = false;
  if (initialized) {
    return;
  }
  initialized = true;

  g_powerManager.init();
  g_timeManager.init();
  g_lunarManager.init();
  g_weatherManager.init();
  g_sensorManager.init();
  g_messageManager.init();
#if ENABLE_FIRMWARE
  g_firmwareManager.init();
#endif

  Serial.println("核心管理器初始化完成");
}

// 模块获取辅助函数
template <typename T>
T* getModule() {
  if (!moduleRegistry) {
    // 只在首次报错，避免在 loop() 中逐帧刷屏。
    // 实际运行中曾因此产生上万行 "moduleRegistry is null!" 日志，
    // 严重拖慢串口输出并掩盖真正问题。
    static bool reported = false;
    if (!reported) {
      reported = true;
      Serial.println("Error: moduleRegistry is null! (further occurrences suppressed)");
    }
    return nullptr;
  }
  return moduleRegistry->getModule<T>();
}

// 条件注册可选模块
#if ENABLE_AUDIO
  class AudioModuleWrapper : public IModule {
  public:
    AudioModuleWrapper() : audioManager() {}
    
    void init() override {
      audioManager.init();
    }
    
    void loop() override {
      audioManager.loop();
    }
    
    String getName() const override {
      return "AudioManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }
    
    ModuleType getModuleType() const override {
      return MODULE_TYPE_AUDIO;
    }
    
    bool shouldRun() const override {
      return true;
    }
    
    AudioManager& getAudioManager() {
      return audioManager;
    }
    
  private:
    AudioManager audioManager;
  };
#endif

#if ENABLE_SCENE
  // SceneModuleWrapper 定义在 coresystem/module_wrappers.h
#endif

#if ENABLE_BLUETOOTH
  class BluetoothModuleWrapper : public IModule {
  public:
    BluetoothModuleWrapper() : bluetoothManager() {}
    
    void init() override {
      bluetoothManager.init();
    }
    
    void loop() override {
      bluetoothManager.loop();
    }
    
    String getName() const override {
      return "BluetoothManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }
    
    ModuleType getModuleType() const override {
      return MODULE_TYPE_BLUETOOTH;
    }
    
    bool shouldRun() const override {
      return true;
    }
    
    BluetoothManager& getBluetoothManager() {
      return bluetoothManager;
    }
    
  private:
    BluetoothManager bluetoothManager;
  };
#endif

#if ENABLE_CAMERA
  class CameraModuleWrapper : public IModule {
  public:
    CameraModuleWrapper() : cameraManager() {}
    
    void init() override {
      cameraManager.init();
    }
    
    void loop() override {
      cameraManager.loop();
    }
    
    String getName() const override {
      return "CameraManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }
    
    ModuleType getModuleType() const override {
      return MODULE_TYPE_CAMERA;
    }
    
    bool shouldRun() const override {
      return true;
    }
    
    CameraManager& getCameraManager() {
      return cameraManager;
    }
    
  private:
    CameraManager cameraManager;
  };
#endif

#if ENABLE_STOCK
  // StockModuleWrapper 定义在 coresystem/module_wrappers.h
#endif

#if ENABLE_MESSAGE
  // MessageModuleWrapper 定义在 coresystem/module_wrappers.h
#endif

#if ENABLE_PLUGIN
  class PluginModuleWrapper : public IModule {
  public:
    // 不持有 PluginManager 成员：coresystem/PluginManager 是单例，
    // 且拷贝/默认构造已删除（见 plugin_manager.h 的 = delete）。
    PluginModuleWrapper() = default;

    void init() override {
      PluginManager::getInstance().initializeAll();
    }
    
    void loop() override {
      PluginManager::getInstance().updateAll();
    }
    
    String getName() const override {
      return "PluginManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }
    
    ModuleType getModuleType() const override {
      return MODULE_TYPE_PLUGIN;
    }
    
    bool shouldRun() const override {
      return true;
    }
    
    PluginManager& getPluginManager() {
      // coresystem/PluginManager 是单例且禁用了拷贝构造，
      // 不能作为成员按值持有 —— 改返回单例引用。
      return PluginManager::getInstance();
    }
  };
#endif

#if ENABLE_WEBCLIENT
  class WebClientModuleWrapper : public IModule {
  public:
    WebClientModuleWrapper() : webClient() {}
    
    void init() override {
      webClient.init();
    }
    
    void loop() override {
      webClient.loop();
    }
    
    String getName() const override {
      return "WebClient";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }
    
    ModuleType getModuleType() const override {
      return MODULE_TYPE_WEBCLIENT;
    }
    
    bool shouldRun() const override {
      return true;
    }
    
    WebClient& getWebClient() {
      return webClient;
    }
    
  private:
    WebClient webClient;
  };
#endif

#if ENABLE_FONT
  class FontModuleWrapper : public IModule {
  public:
    FontModuleWrapper() {}
    
    void init() override {
      FontManager::getInstance()->init();
    }
    
    void loop() override {
      // FontManager 没有 loop() 方法，这里留空
    }
    
    String getName() const override {
      return "FontManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }
    
    ModuleType getModuleType() const override {
      return MODULE_TYPE_FONT;
    }
    
    FontManager& getFontManager() {
      return *FontManager::getInstance();
    }
  };
#endif

#if ENABLE_FIRMWARE
  class FirmwareModuleWrapper : public IModule {
  public:
    FirmwareModuleWrapper() : firmwareManager() {}
    
    void init() override {
      firmwareManager.init();
    }
    
    void loop() override {
      firmwareManager.loop();
    }
    
    String getName() const override {
      return "FirmwareManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }
    
    ModuleType getModuleType() const override {
      return MODULE_TYPE_FIRMWARE;
    }
    
    bool shouldRun() const override {
      return true;
    }
    
    FirmwareManager& getFirmwareManager() {
      return firmwareManager;
    }
    
  private:
    FirmwareManager firmwareManager;
  };
#endif

#if ENABLE_TOUCH
  class TouchModuleWrapper : public IModule {
  public:
    TouchModuleWrapper() : touchManager() {}
    
    void init() override {
      touchManager.init();
    }
    
    void loop() override {
      touchManager.loop();
    }
    
    String getName() const override {
      return "TouchManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }
    
    ModuleType getModuleType() const override {
      return MODULE_TYPE_TOUCH;
    }
    
    bool shouldRun() const override {
      return true;
    }
    
    TouchManager& getTouchManager() {
      return touchManager;
    }
    
  private:
    TouchManager touchManager;
  };
#endif

// 核心模块包装器
class DisplayModuleWrapper : public IModule {
  public:
    DisplayModuleWrapper() : displayManager() {}
    
    void init() override {
      displayManager.init();
    }
    
    void loop() override {
      // DisplayManager 没有 loop() 方法，这里留空
    }
    
    String getName() const override {
      return "DisplayManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }
    
    ModuleType getModuleType() const override {
      return MODULE_TYPE_DISPLAY;
    }
    
    DisplayManager& getDisplayManager() {
      return displayManager;
    }
    
  private:
    DisplayManager displayManager;
};

class WiFiModuleWrapper : public IModule {
public:
  WiFiModuleWrapper() : wifiManager() {}
  
  void init() override {
    wifiManager.init();
  }
  
  void loop() override {
    wifiManager.loop();
  }
  
  String getName() const override {
    return "WiFiManager";
  }
  // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
  const void* moduleTypeTag() const override { return staticTypeTag(); }
  static const void* staticTypeTag() {
    static const char tag = 0;
    return &tag;
  }
  
  ModuleType getModuleType() const override {
    return MODULE_TYPE_WIFI;
  }
  
  bool shouldRun() const override {
    return true;
  }
  
  WiFiManager& getWiFiManager() {
    return wifiManager;
  }
  
private:
  WiFiManager wifiManager;
};

class TimeModuleWrapper : public IModule {
public:
  TimeModuleWrapper() : timeManager() {}
  
  void init() override {
    timeManager.init();
  }
  
  void loop() override {
    timeManager.loop();
  }
  
  String getName() const override {
    return "TimeManager";
  }
  // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
  const void* moduleTypeTag() const override { return staticTypeTag(); }
  static const void* staticTypeTag() {
    static const char tag = 0;
    return &tag;
  }
  
  ModuleType getModuleType() const override {
    return MODULE_TYPE_TIME;
  }
  
  bool shouldRun() const override {
    return true;
  }
  
  TimeManager& getTimeManager() {
    return timeManager;
  }
  
private:
  TimeManager timeManager;
};

class LunarModuleWrapper : public IModule {
public:
  LunarModuleWrapper() : lunarManager() {}
  
  void init() override {
    lunarManager.init();
  }
  
  void loop() override {
    lunarManager.loop();
  }
  
  String getName() const override {
    return "LunarManager";
  }
  // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
  const void* moduleTypeTag() const override { return staticTypeTag(); }
  static const void* staticTypeTag() {
    static const char tag = 0;
    return &tag;
  }
  
  ModuleType getModuleType() const override {
    return MODULE_TYPE_LUNAR;
  }
  
  bool shouldRun() const override {
    return true;
  }
  
  LunarManager& getLunarManager() {
    return lunarManager;
  }
  
private:
  LunarManager lunarManager;
};

class WeatherModuleWrapper : public IModule {
public:
  WeatherModuleWrapper() : weatherManager() {}
  
  void init() override {
    weatherManager.init();
  }
  
  void loop() override {
    weatherManager.loop();
  }
  
  String getName() const override {
    return "WeatherManager";
  }
  // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
  const void* moduleTypeTag() const override { return staticTypeTag(); }
  static const void* staticTypeTag() {
    static const char tag = 0;
    return &tag;
  }
  
  ModuleType getModuleType() const override {
    return MODULE_TYPE_WEATHER;
  }
  
  bool shouldRun() const override {
    return true;
  }
  
  WeatherManager& getWeatherManager() {
    return weatherManager;
  }
  
private:
  WeatherManager weatherManager;
};

class SensorModuleWrapper : public IModule {
public:
  SensorModuleWrapper() : sensorManager() {}
  
  void init() override {
    sensorManager.init();
  }
  
  void loop() override {
    sensorManager.loop();
  }
  
  String getName() const override {
    return "SensorManager";
  }
  // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
  const void* moduleTypeTag() const override { return staticTypeTag(); }
  static const void* staticTypeTag() {
    static const char tag = 0;
    return &tag;
  }
  
  ModuleType getModuleType() const override {
    return MODULE_TYPE_SENSOR;
  }
  
  bool shouldRun() const override {
    return true;
  }
  
  SensorManager& getSensorManager() {
    return sensorManager;
  }
  
private:
  SensorManager sensorManager;
};

class ButtonModuleWrapper : public IModule {
public:
  ButtonModuleWrapper() : buttonManager() {}
  
  void init() override {
    buttonManager.init();
  }
  
  void loop() override {
    buttonManager.loop();
  }
  
  String getName() const override {
    return "ButtonManager";
  }
  // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
  const void* moduleTypeTag() const override { return staticTypeTag(); }
  static const void* staticTypeTag() {
    static const char tag = 0;
    return &tag;
  }
  
  ModuleType getModuleType() const override {
    return MODULE_TYPE_BUTTON;
  }
  
  bool shouldRun() const override {
    return true;
  }
  
  ButtonManager& getButtonManager() {
    return buttonManager;
  }
  
private:
  ButtonManager buttonManager;
};

class FeedbackModuleWrapper : public IModule {
public:
  FeedbackModuleWrapper() : feedbackManager() {}
  
  void init() override {
    feedbackManager.init();
  }
  
  void loop() override {
    feedbackManager.update();
  }
  
  String getName() const override {
    return "FeedbackManager";
  }
  // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
  const void* moduleTypeTag() const override { return staticTypeTag(); }
  static const void* staticTypeTag() {
    static const char tag = 0;
    return &tag;
  }
  
  ModuleType getModuleType() const override {
    return MODULE_TYPE_FEEDBACK;
  }
  
  bool shouldRun() const override {
    return true;
  }
  
  FeedbackManager& getFeedbackManager() {
    return feedbackManager;
  }
  
private:
  FeedbackManager feedbackManager;
};

class PowerModuleWrapper : public IModule {
  public:
    PowerModuleWrapper() {}
    
    void init() override {
      auto powerManager = DependencyInjectionContainer::getInstance()->getPowerManager();
      if (powerManager) {
        powerManager->init();
      }
    }
    
    void loop() override {
      auto powerManager = DependencyInjectionContainer::getInstance()->getPowerManager();
      if (powerManager) {
        powerManager->updatePowerState();
      }
    }
    
    String getName() const override {
      return "PowerManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }
    
    ModuleType getModuleType() const override {
      return MODULE_TYPE_POWER;
    }
    
    bool shouldRun() const override {
      return true;
    }
    
    PowerManager& getPowerManager() {
      // 容器取不到时回退到全局实例，避免 return *nullptr 直接崩溃。
      static PowerManager* cached = nullptr;
      if (cached == nullptr) {
        cached = DependencyInjectionContainer::getInstance()->getPowerManager();
        if (cached == nullptr) {
          cached = &g_powerManager;
        }
      }
      return *cached;
    }
};

class WebServerModuleWrapper : public IModule {
public:
  WebServerModuleWrapper() : webServerManager(8080) {}
  
  void init() override {
    webServerManager.init();
  }
  
  void loop() override {
    webServerManager.loop();
  }
  
  String getName() const override {
    return "WebServerManager";
  }
  // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
  const void* moduleTypeTag() const override { return staticTypeTag(); }
  static const void* staticTypeTag() {
    static const char tag = 0;
    return &tag;
  }
  
  ModuleType getModuleType() const override {
    return MODULE_TYPE_WEB_SERVER;
  }
  
  bool shouldRun() const override {
    return true;
  }
  
  WebServerManager& getWebServerManager() {
    return webServerManager;
  }
  
private:
  WebServerManager webServerManager;
};

class APIModuleWrapper : public IModule {
public:
  APIModuleWrapper() : apiManager() {}
  
  void init() override {
    apiManager.init();
  }
  
  void loop() override {
    // APIManager 没有 loop() 方法，这里留空
  }
  
  String getName() const override {
    return "APIManager";
  }
  // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
  const void* moduleTypeTag() const override { return staticTypeTag(); }
  static const void* staticTypeTag() {
    static const char tag = 0;
    return &tag;
  }
  
  ModuleType getModuleType() const override {
    return MODULE_TYPE_API;
  }
  
  APIManager& getAPIManager() {
    return apiManager;
  }
  
private:
  APIManager apiManager;
};

class GeoModuleWrapper : public IModule {
public:
  GeoModuleWrapper() : geoManager() {}
  
  void init() override {
    geoManager.init();
  }
  
  void loop() override {
    geoManager.loop();
  }
  
  String getName() const override {
    return "GeoManager";
  }
  // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
  const void* moduleTypeTag() const override { return staticTypeTag(); }
  static const void* staticTypeTag() {
    static const char tag = 0;
    return &tag;
  }
  
  ModuleType getModuleType() const override {
    return MODULE_TYPE_GEO;
  }
  
  bool shouldRun() const override {
    return true;
  }
  
  GeoManager& getGeoManager() {
    return geoManager;
  }
  
private:
  GeoManager geoManager;
};

// 全局变量用于按钮回调 - 使用依赖注入容器获取实例
ButtonModuleWrapper* globalButtonModule = nullptr;
FeedbackModuleWrapper* globalFeedbackModule = nullptr;
DisplayModuleWrapper* globalDisplayModule = nullptr;

/**
 * @brief 初始化函数
 * 
 * 设备启动时执行的初始化函数，负责初始化所有功能模块
 * 执行顺序：
 * 1. 串口初始化
 * 2. 固件管理器初始化（硬件自动检测）
 * 3. 显示驱动初始化
 * 4. 蓝牙管理模块初始化
 * 5. 传感器和其他不需要WiFi的模块初始化
 * 6. Web客户端初始化
 * 7. WiFi连接（如果未配置则等待蓝牙配置）
 * 8. 需要WiFi的模块初始化
 * 9. Web服务器和IPv6服务器初始化
 * 10. 初始数据更新
 * 11. 初始页面显示
 */
// 初始化基础系统组件
void initSystem() {
  // 初始化串口通信，用于调试输出
  Serial.begin(115200);
  platformDelay(1000);

  // 打印启动信息
  Serial.println("===== 家用网络智能墨水屏万年历 =====");

  // Security: Initialize moduleRegistry before use to prevent null pointer access
  // 正常路径下 setup() 已提前创建，此处只在安全模式等路径下兜底。
  if (!moduleRegistry) {
    moduleRegistry = std::unique_ptr<ModuleRegistry>(ModuleRegistry::getInstance());
  }
  if (moduleRegistry) {
    Serial.println("ModuleRegistry initialized");
  } else {
    Serial.println("Warning: ModuleRegistry initialization returned null");
  }

  // 初始化SPIFFS，确保在其他模块之前初始化
  initSPIFFS();
  Serial.println("SPIFFS初始化完成");
  
  // 初始化错误处理系统
  ErrorHandlingManager* errorHandler = ErrorHandlingManager::getInstance();
  if (errorHandler) {
    errorHandler->init();
    Serial.println("错误处理系统初始化完成");
  } else {
    Serial.println("警告: 错误处理系统初始化失败");
  }
  
  // 初始化硬件检测器，用于硬件资源评估
  HardwareDetector* hardwareDetector = HardwareDetector::getInstance();
  if (hardwareDetector->init()) {
    // 执行硬件资源检测
    hardwareDetector->detectResources();
    hardwareDetector->evaluateCapabilities();
    
    // 获取硬件评估结果
    HardwareEvaluationResult result = hardwareDetector->getEvaluationResult();
    Serial.printf("硬件评估完成: 得分=%.2f, 级别=%d\n", result.overallScore, result.overallLevel);
    Serial.printf("硬件平台: %s\n", result.platform.c_str());
    Serial.printf("总内存: %.2f KB\n", result.totalMemory);
    Serial.printf("总存储: %.2f KB\n", result.totalStorage);
    
    Serial.println("硬件检测器初始化完成");
  } else {
    Serial.println("硬件检测器初始化失败");
  }
  
  // 初始化功能管理器，用于功能降级策略
  FeatureManager* featureManager = FeatureManager::getInstance();
  if (featureManager->init()) {
    // 评估功能级别
    featureManager->evaluateFeatures();
    
    // 打印功能状态
    std::vector<FeatureConfig> featureConfigs = featureManager->getAllFeatureConfigs();
    Serial.println("功能状态:");
    for (const auto& config : featureConfigs) {
      if (featureManager->isFeatureEnabled(config.name)) {
        Serial.printf("%s: 级别=%d, 状态=启用\n", config.name.c_str(), config.currentLevel);
      } else {
        Serial.printf("%s: 级别=%d, 状态=禁用\n", config.name.c_str(), config.currentLevel);
      }
    }
    
    Serial.println("功能管理器初始化完成");
  } else {
    Serial.println("功能管理器初始化失败");
  }
  
  // 初始化性能监控器，用于实时性能监控和预警
  PerformanceMonitor* performanceMonitor = PerformanceMonitor::getInstance();
  if (performanceMonitor->init()) {
    // 运行基准测试
    float benchmarkTime = performanceMonitor->runBenchmark();
    Serial.printf("性能基准测试完成: %.2f ms\n", benchmarkTime);
    
    // 检查系统健康状态
    performanceMonitor->checkSystemHealth();
    
    Serial.println("性能监控器初始化完成");
  } else {
    Serial.println("性能监控器初始化失败");
  }
  
  // 初始化存储管理器，用于分层存储管理
  StorageManager* storageManager = StorageManager::getInstance();
  if (storageManager->init()) {
    // 检查存储系统健康状态
    if (storageManager->checkHealth()) {
      Serial.println("存储系统健康状态良好");
    } else {
      Serial.println("存储系统健康状态异常");
    }
    
    // 打印存储介质信息
    std::vector<StorageMediumInfo> storageInfos = storageManager->getAllStorageMediumInfo();
    for (const auto& info : storageInfos) {
      if (info.available) {
        Serial.printf("存储介质: %s, 总容量: %.2f MB, 可用容量: %.2f MB\n", 
                    info.name.c_str(), 
                    (float)info.totalSize / (1024 * 1024), 
                    (float)info.availableSize / (1024 * 1024));
      }
    }
    
    Serial.println("存储管理器初始化完成");
  } else {
    Serial.println("存储管理器初始化失败");
  }
  
  // 初始化电源管理，影响系统运行模式
  auto powerModule = getModule<PowerModuleWrapper>();
  if (powerModule) {
    powerModule->init();        // 电源管理和低功耗控制
    Serial.println("电源管理初始化完成");
  }
}

#if defined(INKCLOCK_VIRTUAL_DISPLAY)
// 虚拟显示实例的裸指针。
//
// 注册表里存的是 IDisplayDriver*，但帧缓冲导出（pollDump）是
// 虚拟驱动特有的能力，不属于通用接口。为了不污染 IDisplayDriver，
// 这里单独持有具体类型的指针，主循环直接调它。
static VirtualDisplay* g_virtualDisplay = nullptr;
#endif

void registerHardwareDrivers() {
  Serial.println("注册硬件驱动...");
  
  // 注册显示驱动：DISPLAY_TYPE 决定编译进来的是哪一个。
  // 虚拟显示优先级最高——它用于在没有硬件（或没有仿真器屏幕模型）的
  // 环境里验证 display_manager 的绘制逻辑。
  #if defined(INKCLOCK_VIRTUAL_DISPLAY)
    Serial.println("显示驱动: 虚拟 (内存帧缓冲)");
    g_virtualDisplay = new VirtualDisplay();
    DriverRegistry::getInstance()->registerDisplayDriver(g_virtualDisplay);
  #elif defined(USE_EINK_DISPLAY)
    Serial.println("显示驱动: 墨水屏 (GxEPD2)");
    registerDisplayDriver<EinkDisplay>();
  #elif defined(USE_TFT_DISPLAY)
    Serial.println("显示驱动: TFT (ILI9341)");
    registerDisplayDriver<TftDisplay>();
  #else
    Serial.println("警告: 未启用任何显示驱动");
  #endif
  
  // 注册所有传感器驱动到驱动注册表
  Serial.println("注册传感器驱动...");
  
  // 温湿度传感器驱动
  registerSensorDriver<DHT22Driver>();
  registerSensorDriver<SHT30Driver>();
  registerSensorDriver<AM2302Driver>();
  registerSensorDriver<SHT20Driver>();
  registerSensorDriver<SHT21Driver>();
  registerSensorDriver<SHT40Driver>();
  registerSensorDriver<HDC1080Driver>();
  registerSensorDriver<HTU21DDriver>();
  registerSensorDriver<SI7021Driver>();
  registerSensorDriver<BME280Driver>();
  registerSensorDriver<BME680Driver>();
  registerSensorDriver<LPS25HBDriver>();
  registerSensorDriver<BMP388Driver>();
  
  // 人体感应传感器驱动
  registerSensorDriver<HC_SR501Driver>();
  registerSensorDriver<HC_SR505Driver>();
  registerSensorDriver<RE200BDriver>();
  registerSensorDriver<LD2410Driver>();
  
  // 光照传感器驱动
  registerSensorDriver<BH1750Driver>();
  registerSensorDriver<TSL2561Driver>();
  registerSensorDriver<GY30Driver>();
  registerSensorDriver<SI1145Driver>();
  
  // 气体传感器驱动
  registerSensorDriver<MQ2Driver>();
  registerSensorDriver<MQ5Driver>();
  registerSensorDriver<MQ7Driver>();
  registerSensorDriver<MQ135Driver>();
  registerSensorDriver<TGS2600Driver>();
  registerSensorDriver<SGP30Driver>();
  
  // 火焰传感器驱动
  registerSensorDriver<IRFlameDriver>();
  
  Serial.println("传感器驱动注册完成");
}

// 初始化显示系统
void initDisplaySystem() {
  // 使用驱动注册表自动检测并获取显示驱动
  DriverRegistry* registry = DriverRegistry::getInstance();
  IDisplayDriver* displayDriver = nullptr;

  // 如果配置了固定的显示类型，则直接获取对应驱动
  #if DISPLAY_TYPE != EINK_75_INCH
    displayDriver = registry->autoDetectDisplayDriver();
    Serial.print("使用配置的显示驱动: ");
  #else
    // 否则自动检测显示驱动
    displayDriver = registry->autoDetectDisplayDriver();
    Serial.print("自动检测显示驱动: ");
  #endif

  if (displayDriver == nullptr) {
    // 如果无法获取显示驱动，使用默认的墨水屏驱动
    // 修复：使用DriverRegistry获取驱动，避免手动new导致的内存泄漏
    Serial.println("未找到匹配的显示驱动，尝试从注册表获取默认墨水屏驱动");
    displayDriver = registry->autoDetectDisplayDriver();
    if (displayDriver == nullptr) {
      Serial.println("错误：无法获取任何显示驱动！");
      // 进入安全模式，不继续初始化显示系统
      return;
    }
  } else {
    Serial.println("成功获取显示驱动");
  }

  // 获取显示模块并设置显示驱动
  // 显示模块直接持有实例。
  // 模块注册表默认关闭（原因见 registerModules() 的注释），
  // 所以这里不能依赖 getModule<DisplayModuleWrapper>()。
  // 显示子系统本身是链接干净的，独立创建即可工作。
  static DisplayModuleWrapper* displayModule = nullptr;
  if (displayModule == nullptr) {
    displayModule = new DisplayModuleWrapper();
  }
  if (displayModule) {
    // 设置显示驱动（displayDriver的所有权转移给displayManager）
    displayModule->getDisplayManager().setDisplayDriver(displayDriver);
    
    // 初始化显示管理器，显示启动画面
    displayModule->init();
    if (displayModule->getDisplayManager().getDisplayDriver() == nullptr) {
      Serial.println("错误：显示管理器未接管显示驱动");
    } else {
      displayModule->getDisplayManager().showSplashScreen();
      Serial.println("显示管理器初始化完成");

#if defined(INKCLOCK_VDISP_MAINSCREEN)
      // 启动画面之后立刻绘制一次主界面。
      // 目的：在没有传感器数据、没有网络、没有模块层的环境里，
      // 单独验证 display_manager 的布局与绘制逻辑本身是否正确。
      // 数据为空时界面应该是"空白骨架"，但框架、分隔线、
      // 时间/日期/天气/传感器的占位区域必须出现在正确位置。
      // 先把启动画面导出成独立的一帧。
      //
      // pollDump() 是按"上一次绘制到现在"导出的，如果这里不插一次，
      // 启动画面会一直留在帧缓冲里，被随后 updateDisplay() 的部分覆盖，
      // 最终导出的图上就会看到"启动画面文字叠在主界面中间"这种重影。
      // 真机上看不出这个问题（墨水屏是整屏刷新），但它会污染仿真验证结果。
      if (g_virtualDisplay != nullptr) {
        g_virtualDisplay->pollDump();
      }

      Serial.println("[vd] 绘制主界面 (updateDisplay)");
      displayModule->getDisplayManager().updateDisplay();
      Serial.println("[vd] 主界面绘制完成");
#endif
    }
  }
}

// 初始化输入设备
void initInputDevices() {
  // 初始化输入设备，用于用户交互
  ButtonModuleWrapper* buttonModule = getModule<ButtonModuleWrapper>();
  FeedbackModuleWrapper* feedbackModule = getModule<FeedbackModuleWrapper>();
  DisplayModuleWrapper* displayModule = getModule<DisplayModuleWrapper>();
  CoreSystem* coreSystem = CoreSystem::getInstance();
  
  // 更新全局变量，使用模块注册表获取实例
  globalButtonModule = buttonModule;
  globalFeedbackModule = feedbackModule;
  globalDisplayModule = displayModule;
  
  if (buttonModule) {
    buttonModule->getButtonManager().init();       // 按键事件处理
  }
  
  if (feedbackModule) {
    // 初始化状态反馈管理器
    feedbackModule->getFeedbackManager().init();
    // 设置LED引脚（从配置文件读取，避免硬编码）
    if (coreSystem) {
      // 使用ConfigManager的宏来获取配置
      int powerLedPin = CONFIG_GET_INT("led.power_pin", 13);
      int wifiLedPin = CONFIG_GET_INT("led.wifi_pin", 12);
      int btLedPin = CONFIG_GET_INT("led.bt_pin", 14);
      feedbackModule->getFeedbackManager().setLEDPins(powerLedPin, wifiLedPin, btLedPin);
      // 设置屏幕驱动
      // 通过DriverRegistry获取显示驱动
      DriverRegistry* registry = DriverRegistry::getInstance();
      IDisplayDriver* displayDriver = registry->autoDetectDisplayDriver();
      if (displayDriver) {
        feedbackModule->getFeedbackManager().setDisplayDriver((void*)displayDriver);
      }
    }
  }
  
  // 设置按键回调函数，用于处理按键事件，包括报警状态下切换回主界面
  if (buttonModule && displayModule && feedbackModule) {
    // 转换lambda为函数指针（需要使用std::function或其他方式，这里简化处理）
    buttonModule->getButtonManager().setCallback([](int buttonIndex, ButtonEvent event) {
      ButtonModuleWrapper* buttonModule = getModule<ButtonModuleWrapper>();
      FeedbackModuleWrapper* feedbackModule = getModule<FeedbackModuleWrapper>();
      DisplayModuleWrapper* displayModule = getModule<DisplayModuleWrapper>();
      
      if (!buttonModule || !feedbackModule || !displayModule) {
        return;
      }
      
      // 记录用户活动，用于场景切换
      #if ENABLE_SCENE
        SceneModuleWrapper* sceneModule = getModule<SceneModuleWrapper>();
        if (sceneModule) {
          SceneManager& sceneManager = sceneModule->getSceneManager();
          sceneManager.recordUserActivity();
        }
      #endif
      
      if (displayModule->getDisplayManager().isAlarmShowing()) {
        // 如果处于报警状态，任何按键都切换回主界面
        displayModule->getDisplayManager().hideAlarm();
        return;
      }
      
      // 单按钮操作逻辑
      switch (event) {
        case BUTTON_CLICK:
          {
            // 单击：切换右侧页面（日历/股票/消息）
            // 使用DisplayManager的成员变量而不是static变量，避免多线程安全问题
            RightPageType currentPage = displayModule->getDisplayManager().getCurrentRightPage();
            switch (currentPage) {
              case RIGHT_PAGE_CALENDAR:
                currentPage = RIGHT_PAGE_STOCK;
                break;
              case RIGHT_PAGE_STOCK:
                currentPage = RIGHT_PAGE_MESSAGE;
                break;
              case RIGHT_PAGE_MESSAGE:
                currentPage = RIGHT_PAGE_CALENDAR;
                break;
              default:
                currentPage = RIGHT_PAGE_CALENDAR;
                break;
            }
            displayModule->getDisplayManager().switchRightPage(currentPage);
            displayModule->getDisplayManager().updateDisplay();
            // 触发反馈
            feedbackModule->getFeedbackManager().triggerFeedback(FEEDBACK_CLICK);
          }
          break;
          
        case BUTTON_DOUBLE_CLICK:
          {
            // 双击：切换显示模式（数字/模拟/文字时钟）
            displayModule->getDisplayManager().toggleClockMode();
            displayModule->getDisplayManager().updateDisplay();
            // 触发反馈
            feedbackModule->getFeedbackManager().triggerFeedback(FEEDBACK_DOUBLE_CLICK);
          }
          break;
          
        case BUTTON_TRIPLE_CLICK:
          {
            // 三连击：切换到下一个场景
            #if ENABLE_SCENE
              SceneModuleWrapper* sceneModule = getModule<SceneModuleWrapper>();
              if (sceneModule) {
                SceneManager& sceneManager = sceneModule->getSceneManager();
                sceneManager.switchToNextScene();
                // 显示当前场景名称
                displayModule->getDisplayManager().showMessage("场景: " + sceneManager.getSceneConfig(sceneManager.getCurrentScene()).name, 2000);
              }
            #endif
            // 触发反馈
            feedbackModule->getFeedbackManager().triggerFeedback(FEEDBACK_TRIPLE_CLICK);
          }
          break;
          
        case BUTTON_LONG_PRESS:
          {
            // 长按：开机/关机
            DEBUG_PRINTLN("长按：开机/关机");
            // 触发反馈
            feedbackModule->getFeedbackManager().triggerFeedback(FEEDBACK_LONG_PRESS);
          }
          break;
          
        case BUTTON_POWER_OFF:
          {
            // 长按5秒以上：关机
            DEBUG_PRINTLN("长按 5 秒以上：关机");
            // 触发反馈
            feedbackModule->getFeedbackManager().triggerFeedback(FEEDBACK_POWER_OFF);

            // 添加确认机制：显示提示并等待用户确认
            displayModule->getDisplayManager().showMessage("长按再次关机", 3000);

            // 使用非阻塞方式等待，允许用户取消
            unsigned long waitStartTime = millis();
            bool userCancelled = false;
            while (millis() - waitStartTime < 500) {
              // 检查是否有新的按键事件（用户取消）
              // 这里可以添加按键检测逻辑来取消关机
              delay(10); // 短暂延迟，降低 CPU 占用
            }
            
            // 检查是否有新的按键事件（用户取消）
            // 注意：这里使用简单的延时，实际应用中可能需要更复杂的确认机制
            Serial.println("设备将在 3 秒后进入深度睡眠模式...");
            displayModule->getDisplayManager().showMessage("进入睡眠模式...", 3000);

            // 使用非阻塞方式延迟 3 秒，给用户时间取消
            unsigned long shutdownStartTime = millis();
            while (millis() - shutdownStartTime < 3000) {
              // 检查是否有新的按键事件（用户取消）
              // 这里可以添加按键检测逻辑来取消关机
              delay(10); // 短暂延迟，降低 CPU 占用
            }

            // 进入深度睡眠模式（定时唤醒）
            // 修改：设置定时唤醒，而不是永久睡眠，防止设备无法唤醒
            platformDeepSleep(60ULL * 60ULL * 1000000ULL); // 1 小时后自动唤醒，使用 ULL 避免整数溢出
          }
          break;
          
        default:
          break;
      }
    });
  }
  Serial.println("按键管理器初始化完成");
  Serial.println("状态反馈管理器初始化完成");
  
  #if ENABLE_TOUCH
    TouchModuleWrapper* touchModule = getModule<TouchModuleWrapper>();
    if (touchModule) {
      touchModule->getTouchManager().init();        // 触摸事件处理
    }
    Serial.println("触摸管理器初始化完成");
  #endif
}

// 初始化本地模块（不需要网络）
void initLocalModules() {
  // 初始化蓝牙管理模块，用于首次WiFi配置
  #if ENABLE_BLUETOOTH
    auto bluetoothModule = getModule<BluetoothModuleWrapper>();
    if (bluetoothModule) {
      bluetoothModule->init();
      Serial.println("蓝牙管理初始化完成");
    }
  #endif
  
  // 初始化本地传感器和不需要网络的模块
  auto sensorModule = getModule<SensorModuleWrapper>();
  if (sensorModule) {
    sensorModule->init();       // 温湿度传感器管理
    Serial.println("传感器管理器初始化完成");
  }
  
  #if ENABLE_AUDIO
    auto audioModule = getModule<AudioModuleWrapper>();
    if (audioModule) {
      audioModule->init();        // 音频录制和播放管理
      Serial.println("音频管理器初始化完成");
    }
  #endif
  
  #if ENABLE_MESSAGE
    auto messageModule = getModule<MessageModuleWrapper>();
    if (messageModule) {
      messageModule->init();      // 消息接收和存储
      Serial.println("消息管理器初始化完成");
    }
  #endif

  #if ENABLE_SCENE
    auto sceneModule = getModule<SceneModuleWrapper>();
    if (sceneModule) {
      sceneModule->init();        // 场景模式管理
      Serial.println("场景管理器初始化完成");
    }
  #endif
  
  #if ENABLE_PLUGIN
    auto pluginModule = getModule<PluginModuleWrapper>();
    if (pluginModule) {
      pluginModule->init();       // 插件加载和管理
      Serial.println("插件管理器初始化完成");
    }
  #endif
  
  #if ENABLE_TF_CARD
    initTFCard(SD_CS);          // TF卡初始化
    Serial.println("TF卡初始化完成");
  #endif
  
  #if ENABLE_FONT
    auto fontModule = getModule<FontModuleWrapper>();
    if (fontModule) {
      fontModule->init();         // 字体管理初始化
      Serial.println("字体管理器初始化完成");
    }
  #endif
  
  #if ENABLE_CAMERA
    auto cameraModule = getModule<CameraModuleWrapper>();
    if (cameraModule) {
      cameraModule->init();       // 摄像头管理
      Serial.println("摄像头管理器初始化完成");
    }
  #endif
}

// 初始化网络相关模块
void initNetworkModules() {
  // 初始化网络通信相关模块
  #if ENABLE_WEBCLIENT
    auto webClientModule = getModule<WebClientModuleWrapper>();
    if (webClientModule) {
      webClientModule->init();           // Web客户端，用于与云端服务器通信
      Serial.println("Web客户端初始化完成");
    }
  #endif
  
  auto apiModule = getModule<APIModuleWrapper>();
  if (apiModule) {
    apiModule->init();          // API管理器，用于统一处理所有外部API请求
    Serial.println("API管理器初始化完成");
  }
  
  auto geoModule = getModule<GeoModuleWrapper>();
  if (geoModule) {
    geoModule->init();          // 地理位置管理器，用于自动检测和管理地理位置
    Serial.println("地理位置管理器初始化完成");
  }
  
  // 初始化WiFi模块
  auto wifiModule = getModule<WiFiModuleWrapper>();
  if (wifiModule) {
    wifiModule->init();
    Serial.println("WiFi管理器初始化完成");
  }
}

// 初始化需要网络的模块
void initNetworkDependentModules() {
  // 初始化需要WiFi的模块
  auto timeModule = getModule<TimeModuleWrapper>();
  if (timeModule) {
    timeModule->init();         // NTP时间同步
    Serial.println("时间管理器初始化完成");
  }
  
  auto weatherModule = getModule<WeatherModuleWrapper>();
  if (weatherModule) {
    weatherModule->init();      // 天气数据获取
    Serial.println("天气管理器初始化完成");
  }
  
  #if ENABLE_STOCK
    auto stockModule = getModule<StockModuleWrapper>();
    if (stockModule) {
      stockModule->init();        // 股票数据获取和显示
      Serial.println("股票管理器初始化完成");
    }
  #endif
  
  auto lunarModule = getModule<LunarModuleWrapper>();
  if (lunarModule) {
    lunarModule->init();        // 农历管理模块
    Serial.println("农历管理器初始化完成");
  }
  
  // 初始化Web服务器
  
  auto webServerModule = getModule<WebServerModuleWrapper>();
  if (webServerModule) {
    webServerModule->init();
    Serial.println("Web服务器初始化完成");
  }
}

// 更新初始数据
void updateInitialData() {
  // 更新初始数据
  auto timeModule = getModule<TimeModuleWrapper>();
  if (timeModule) {
    timeModule->getTimeManager().update();       // 更新时间
    Serial.println("时间数据更新完成");
  }
  
  auto weatherModule = getModule<WeatherModuleWrapper>();
  if (weatherModule) {
    weatherModule->getWeatherManager().update();    // 更新天气
    Serial.println("天气数据更新完成");
  }
  
  auto sensorModule = getModule<SensorModuleWrapper>();
  if (sensorModule) {
    sensorModule->getSensorManager().update();     // 更新传感器数据
    Serial.println("传感器数据更新完成");
  }
  
  #if ENABLE_STOCK
    auto stockModule = getModule<StockModuleWrapper>();
    if (stockModule) {
      stockModule->getStockManager().update();      // 更新股票数据
      Serial.println("股票数据更新完成");
    }
  #endif
  
  auto lunarModule = getModule<LunarModuleWrapper>();
  if (lunarModule) {
    lunarModule->getLunarManager().update();      // 更新农历数据
    Serial.println("农历数据更新完成");
  }
  
  // 显示初始页面
  auto displayModule = getModule<DisplayModuleWrapper>();
  if (displayModule) {
    displayModule->getDisplayManager().updateDisplay();
    Serial.println("初始页面显示完成");
  }
}

// 注册所有功能模块。
//
// 背景（这是本工程最严重的一处缺陷）：
//   原实现一次 registerModule() 都没调用过，ModuleRegistry 的 modules
//   列表恒为空，所有 getModule<T>() 一律返回 nullptr。
//   于是 initInputDevices / initLocalModules / initNetworkModules /
//   initDisplaySystem 里那些 `if (module)` 全部落空——
//   设备能启动、能持续打印日志，但所有功能模块（显示、按键、场景、
//   消息、传感器…）从未生效。屏幕永远是白的，原因就在这里，
//   与仿真器有没有屏幕模型无关。
//
// 注册顺序即初始化顺序：先电源与显示，再本地交互，
// 最后才是网络相关，避免网络模块先于 WiFi 栈就绪。
void registerModules() {
  // 默认关闭：模块层目前**无法链接**，不是一个开关的问题。
  //
  // 实测（esp32-virt 链接阶段）暴露的缺失符号：
  //   PowerManager::updatePowerState()     声明于 coresystem/power_manager.h，
  //                                        全工程无实现
  //   PluginManager::loadPlugins/updateURLPlugin/unregisterPlugin(String)
  //                                        声明于 extensions/plugin_manager.h，
  //                                        该头**没有任何 .cpp**；
  //                                        而 coresystem/plugin_manager.cpp
  //                                        实现的是另一套同名 API（ODR 冲突）
  //   timeManager / messageManager / apiManager
  //                                        各管理器内部 extern 引用的全局实例，
  //                                        从未定义（模块化改造的遗留）
  //
  // 所以打开这段不是"启用功能"，而是"暴露一批未实现接口"。
  // 要真正启用，得先把上述全局引用改成 getModule<T>() 查询，
  // 并统一 PluginManager 的两套 API——那是独立的一次重构。
#if INKCLOCK_ENABLE_MODULE_REGISTRY
  ModuleRegistry* reg = ModuleRegistry::getInstance();
  int n = 0;

  // 基础设施：电源、显示、按键、反馈
  reg->registerModule<PowerModuleWrapper>();      n++;
  reg->registerModule<DisplayModuleWrapper>();    n++;
  reg->registerModule<ButtonModuleWrapper>();     n++;
  reg->registerModule<FeedbackModuleWrapper>();   n++;

  // 数据与服务
  reg->registerModule<SensorModuleWrapper>();     n++;
  reg->registerModule<TimeModuleWrapper>();       n++;
  reg->registerModule<LunarModuleWrapper>();      n++;
  reg->registerModule<WeatherModuleWrapper>();    n++;
  reg->registerModule<GeoModuleWrapper>();        n++;

  // 网络与对外接口
  reg->registerModule<WiFiModuleWrapper>();       n++;
  reg->registerModule<APIModuleWrapper>();        n++;
  reg->registerModule<WebServerModuleWrapper>();  n++;

  // 以下 wrapper 的类定义本身就在 #if 里（见文件上方各 class），
  // 宏关闭时类型根本不存在，注册也必须同条件，
  // 否则编译报 "not declared in this scope"。
#if ENABLE_WEBCLIENT
  reg->registerModule<WebClientModuleWrapper>();  n++;
#endif
#if ENABLE_FIRMWARE
  reg->registerModule<FirmwareModuleWrapper>();   n++;
#endif
#if ENABLE_TOUCH
  reg->registerModule<TouchModuleWrapper>();      n++;
#endif
#if ENABLE_BLUETOOTH
  reg->registerModule<BluetoothModuleWrapper>();  n++;
#endif
#if ENABLE_AUDIO
  reg->registerModule<AudioModuleWrapper>();      n++;
#endif
#if ENABLE_MESSAGE
  reg->registerModule<MessageModuleWrapper>();    n++;
#endif
#if ENABLE_SCENE
  reg->registerModule<SceneModuleWrapper>();      n++;
#endif
#if ENABLE_STOCK
  reg->registerModule<StockModuleWrapper>();      n++;
#endif
  // 插件模块暂不注册：
  //   extensions/plugin_manager.h 声明了一整套 PluginManager API
  //   （loadPlugins / updateURLPlugin / registerURLPlugin …），
  //   但全工程没有对应的 .cpp 实现；真正有实现的
  //   coresystem/plugin_manager.cpp 是**另一套同名 API**
  //   （scanPlugins / initializeAll / updateAll …），两者同名同类，
  //   构成 ODR 冲突。一旦实例化 PluginModuleWrapper，
  //   链接器就会要求 extensions 那套的符号，直接报一堆
  //   undefined reference。这里先不注册，待插件子系统统一后再开。
#if ENABLE_FONT
  reg->registerModule<FontModuleWrapper>();       n++;
#endif
#if ENABLE_CAMERA
  reg->registerModule<CameraModuleWrapper>();     n++;
#endif

  Serial.printf("模块注册完成: %d 个\n", n);
#else
  Serial.println("模块注册已跳过（INKCLOCK_ENABLE_MODULE_REGISTRY=0）");
#endif
}

void setup() {
  // 串口必须最先初始化。
  // 原实现只在 initSystem() 里调用 Serial.begin()，而 initSystem() 仅在
  // 核心系统初始化失败时才执行 —— 正常启动路径下 CoreSystem 构造与 init()
  // 期间的所有日志全部落空，串口全程静默，极易被误判为"固件卡死"。
  Serial.begin(115200);
  delay(500);

#if defined(INKCLOCK_BOOT_LOG)
  Serial.println();
  Serial.println("[BOOT] setup() entered");
#endif

  // 初始化核心系统（底层操作系统）
  CoreSystem* coreSystem = CoreSystem::getInstance();
#if defined(INKCLOCK_BOOT_LOG)
  Serial.println("[BOOT] CoreSystem instance created");
#endif

  // 模块注册表必须在任何 getModule<T>() 调用之前就绪。
  // 原实现只在核心系统初始化失败的安全模式里才创建 moduleRegistry，
  // 导致正常启动路径下 moduleRegistry 始终为空，loop() 中所有
  // getModule<T>() 全部返回 nullptr —— 设备能跑但没有任何功能模块生效。
  if (!moduleRegistry) {
    moduleRegistry = std::unique_ptr<ModuleRegistry>(ModuleRegistry::getInstance());
  }
#if defined(INKCLOCK_BOOT_LOG)
  Serial.printf("[BOOT] moduleRegistry ready: %d\n", moduleRegistry ? 1 : 0);
#endif

  // 模块注册必须早于任何 getModule<T>()。
  // 原实现从未调用 registerModule()，注册表恒空，所有模块形同不存在。
  registerModules();

  // 依赖注入注册必须早于任何 getXxxManager()。
  // 原实现全工程零调用 registerInstance()，容器恒空，显示链路全部空转。
  registerDependencyInjection();

  // 驱动注册必须早于 coreSystem->init()。
  // coreSystem->init() 内部会调用 driverRegistry->scanDevices()，
  // 而原实现只在"核心系统初始化失败"的安全模式分支里注册驱动，
  // 正常启动路径下注册表恒为空 —— scanDevices() 恒报 Found 0 devices，
  // 墨水屏与所有传感器均不会被探测到，设备能跑但没有任何硬件功能。
  registerHardwareDrivers();

#if defined(INKCLOCK_BOOT_LOG)
  Serial.println("[BOOT] calling coreSystem->init()");
#endif
  bool coreOk = coreSystem->init();
#if defined(INKCLOCK_BOOT_LOG)
  Serial.printf("[BOOT] coreSystem->init() returned %d\n", (int)coreOk);
#endif
  if (!coreOk) {
    Serial.println("核心系统初始化失败，进入安全模式");
    // 安全模式下只初始化必要功能
    initSystem();
    registerHardwareDrivers();
    initCoreManagers();
    initDisplaySystem();
    return;
  }
  
  // 核心管理器必须在显示初始化之前完成 init()，否则界面只有空白骨架。
  initCoreManagers();

  // 初始化应用层模块
  initInputDevices();
  initLocalModules();
  initNetworkModules();
  initNetworkDependentModules();
  updateInitialData();

  // 显示系统依赖已注册的显示驱动，必须在 registerHardwareDrivers() 之后。
  // 原实现仅在安全模式分支调用，正常路径下显示驱动创建后无人接管，
  // 墨水屏始终停留在出厂白屏。
  initDisplaySystem();
  
  // 打印初始化完成信息
  Serial.println("===== 初始化完成 =====");
}

/**
 * @brief 主循环函数
 * 
 * 设备启动后持续执行的主循环，负责调度各模块的循环任务
 * 执行顺序：
 * 1. 各模块的循环任务处理
 * 2. 根据电源管理建议更新显示
 * 3. 定期更新数据
 */
void loop() {

#if defined(INKCLOCK_VIRTUAL_DISPLAY)
  // 把虚拟显示的帧缓冲导出到串口。
  // 放在 loop 开头，保证每轮都检查；实际导出由 update() 触发，
  // 只有画面真正变化时才写串口。
  if (g_virtualDisplay != nullptr) {
    g_virtualDisplay->pollDump();
  }
#endif

  // 软件看门狗
  //
  // 原来的写法是在本函数开头先把 lastWatchdogReset 置为"现在"，末尾再拿
  // "现在 - lastWatchdogReset" 去比 60 秒。同一轮循环里这两个时刻的差值
  // 恒等于本轮耗时，绝无可能超过 60 秒 —— 这个看门狗从写下来那天起就是死代码。
  //
  // 正确的判据是"距离上一轮循环开始已经过去多久"：如果某一轮卡在某个
  // 阻塞调用里出不来，下一轮进来时这个差值就会远超阈值。
  static unsigned long lastLoopStart = 0;
  static const unsigned long WATCHDOG_TIMEOUT = 60000; // 单轮耗时上限，60 秒

  unsigned long loopStart = platformGetMillis();

  // 上一轮到现在已经过了多久？超过阈值说明某处卡死过。
  // 第一轮 lastLoopStart 为 0，差值等于开机时刻，需要跳过。
  if (lastLoopStart != 0 && (loopStart - lastLoopStart) > WATCHDOG_TIMEOUT) {
    Serial.printf("[WATCHDOG] 上一轮循环耗时 %lu ms，超过阈值 %lu ms，重启\n",
                  loopStart - lastLoopStart, WATCHDOG_TIMEOUT);
    Serial.flush();
    platformDelay(100);
    platformReset();
  }
  lastLoopStart = loopStart;

  // 获取核心系统实例
  CoreSystem* coreSystem = CoreSystem::getInstance();
  
  // 运行核心系统（底层操作系统）
  coreSystem->run();
  
  // 处理各个模块的循环任务
  // 核心功能模块 - 优先执行
  auto wifiModule = getModule<WiFiModuleWrapper>();
  if (wifiModule) {
    wifiModule->loop();           // WiFi状态监测和重连（核心网络功能）
  }
  
  auto powerModule = getModule<PowerModuleWrapper>();
  if (powerModule) {
    powerModule->loop();          // 电源状态监测和低功耗控制（影响系统运行模式）
  }
  
  // 实时交互模块 - 需要快速响应
  auto buttonModule = getModule<ButtonModuleWrapper>();
  if (buttonModule) {
    buttonModule->loop();         // 按键事件检测（实时交互）
  }
  
  auto feedbackModule = getModule<FeedbackModuleWrapper>();
  if (feedbackModule) {
    feedbackModule->loop();      // 操作反馈系统（实时响应）
  }
  
  #if ENABLE_TOUCH
    auto touchModule = getModule<TouchModuleWrapper>();
    if (touchModule) {
      touchModule->loop();          // 触摸事件检测（实时交互）
    }
  #endif
  
  // 时间基准模块 - 影响其他模块的时间戳
  auto timeModule = getModule<TimeModuleWrapper>();
  if (timeModule) {
    timeModule->loop();           // 时间更新和同步（系统时间基准）
  }
  
  // 地理位置模块 - 影响天气等数据
  auto geoModule = getModule<GeoModuleWrapper>();
  if (geoModule) {
    geoModule->loop();            // 地理位置更新和管理
  }
  
  // 数据获取模块 - 顺序执行，避免并发网络请求
  auto sensorModule = getModule<SensorModuleWrapper>();
  if (sensorModule) {
    sensorModule->loop();         // 传感器数据采集（本地传感器，响应快）
  }
  
  auto lunarModule = getModule<LunarModuleWrapper>();
  if (lunarModule) {
    lunarModule->loop();          // 农历管理模块循环
  }
  
  auto weatherModule = getModule<WeatherModuleWrapper>();
  if (weatherModule) {
    weatherModule->loop();        // 天气数据管理
  }
  
  #if ENABLE_STOCK
    auto stockModule = getModule<StockModuleWrapper>();
    if (stockModule) {
      stockModule->loop();          // 股票数据管理
    }
  #endif
  
  // 扩展功能模块 - 资源消耗较大，放在后面
  #if ENABLE_AUDIO
    auto audioModule = getModule<AudioModuleWrapper>();
    if (audioModule) {
      audioModule->loop();          // 音频播放控制
    }
  #endif
  
  #if ENABLE_BLUETOOTH
    auto bluetoothModule = getModule<BluetoothModuleWrapper>();
    if (bluetoothModule) {
      bluetoothModule->loop();      // 蓝牙连接管理
    }
  #endif
  
  #if ENABLE_CAMERA
    auto cameraModule = getModule<CameraModuleWrapper>();
    if (cameraModule) {
      cameraModule->loop();         // 摄像头状态管理
    }
  #endif
  
  // 网络服务模块
  auto webServerModule = getModule<WebServerModuleWrapper>();
  if (webServerModule) {
    webServerModule->loop();      // Web服务器请求处理
  }
  
  #if ENABLE_WEBCLIENT
    auto webClientModule = getModule<WebClientModuleWrapper>();
    if (webClientModule) {
      webClientModule->loop();             // 与云端服务器通信
    }
  #endif
  
  // 后台功能模块
  #if ENABLE_MESSAGE
    auto messageModule = getModule<MessageModuleWrapper>();
    if (messageModule) {
      messageModule->loop();       // 消息处理和通知
    }
  #endif

  #if ENABLE_SCENE
    auto sceneModule = getModule<SceneModuleWrapper>();
    if (sceneModule) {
      sceneModule->loop();         // 场景模式管理
    }
  #endif
  
  #if ENABLE_PLUGIN
    auto pluginModule = getModule<PluginModuleWrapper>();
    if (pluginModule) {
      pluginModule->loop();         // 插件更新和显示
    }
  #endif
  
  #if ENABLE_FIRMWARE
    auto firmwareModule = getModule<FirmwareModuleWrapper>();
    if (firmwareModule) {
      firmwareModule->loop();       // 固件更新检查
    }
  #endif
  
  // 根据power_manager的建议更新显示，减少不必要的刷新
  auto powerModule2 = getModule<PowerModuleWrapper>();
  auto displayModule = getModule<DisplayModuleWrapper>();
  if (powerModule2 && displayModule) {
    if (powerModule2->getPowerManager().shouldUpdateDisplay()) {
      // 使用局部刷新更新显示，降低功耗
      displayModule->getDisplayManager().updateDisplayPartial();
    }
  }
  
  // 定期更新数据 - 为每个模块使用独立的更新间隔，避免不必要的数据刷新
  static unsigned long lastTimeUpdate = 0;
  static unsigned long lastWeatherUpdate = 0;
  static unsigned long lastSensorUpdate = 0;
  static unsigned long lastLunarUpdate = 0;
  
  unsigned long now = platformGetMillis();
  
  // 定义缺失的常量
  static const unsigned long WEATHER_REFRESH_INTERVAL = 300000; // 5分钟
  static const unsigned long SENSOR_REFRESH_INTERVAL = 60000;   // 1分钟
  static const unsigned long STOCK_REFRESH_INTERVAL = 600000;   // 10分钟
  
  // 更新时间（根据time_manager的配置）
  auto timeModuleUpdate = getModule<TimeModuleWrapper>();
  if (timeModuleUpdate) {
    if (now - lastTimeUpdate > CLOCK_REFRESH_INTERVAL) {
      lastTimeUpdate = now;
      timeModuleUpdate->getTimeManager().update();       // 更新时间
    }
  }
  
  // 更新天气（根据weather_manager的配置）
  auto weatherModuleUpdate = getModule<WeatherModuleWrapper>();
  if (weatherModuleUpdate) {
    if (now - lastWeatherUpdate > WEATHER_REFRESH_INTERVAL) {
      lastWeatherUpdate = now;
      weatherModuleUpdate->getWeatherManager().update();    // 更新天气
    }
  }
  
  // 更新传感器数据（根据sensor_manager的配置）
  auto sensorModuleUpdate = getModule<SensorModuleWrapper>();
  if (sensorModuleUpdate) {
    if (now - lastSensorUpdate > SENSOR_REFRESH_INTERVAL) {
      lastSensorUpdate = now;
      sensorModuleUpdate->getSensorManager().update();     // 更新传感器数据
    }
  }
  
  #if ENABLE_STOCK
    static unsigned long lastStockUpdate = 0;
    // 更新股票数据（根据stock_manager的配置）
    auto stockModuleUpdate = getModule<StockModuleWrapper>();
    if (stockModuleUpdate) {
      if (now - lastStockUpdate > STOCK_REFRESH_INTERVAL) {
        lastStockUpdate = now;
        stockModuleUpdate->getStockManager().update();      // 更新股票数据
      }
    }
  #endif
  
  // 更新农历数据（根据lunar_manager的配置，每天更新一次）
  auto lunarModuleUpdate = getModule<LunarModuleWrapper>();
  if (lunarModuleUpdate) {
    if (now - lastLunarUpdate > 86400000) { // 24小时
      lastLunarUpdate = now;
      lunarModuleUpdate->getLunarManager().update();      // 更新农历数据
    }
  }
  
  // 软件看门狗的超时判定已移到函数开头（见那里的注释）：
  // 本轮结束时无法判断"本轮是否超时"，只能由下一轮进来时回头看。
  
  // 定期监控硬件资源使用情况
  static unsigned long lastHardwareMonitor = 0;
  static const unsigned long HARDWARE_MONITOR_INTERVAL = 60000; // 60秒
  
  if (now - lastHardwareMonitor > HARDWARE_MONITOR_INTERVAL) {
    lastHardwareMonitor = now;
    HardwareDetector* hardwareDetector = HardwareDetector::getInstance();
    hardwareDetector->monitorResources();
    
    // 监控功能状态
    FeatureManager* featureManager = FeatureManager::getInstance();
    featureManager->monitorFeatures();
    
    // 运行性能监控周期
    PerformanceMonitor* performanceMonitor = PerformanceMonitor::getInstance();
    performanceMonitor->runMonitoringCycle();
    
    // 执行存储系统清理和优化
    StorageManager* storageManager = StorageManager::getInstance();
    storageManager->cleanup();
    storageManager->optimize();
    
    // 每5分钟打印一次性能报告
    static unsigned long lastReportTime = 0;
    if (now - lastReportTime > 300000) { // 5分钟
      lastReportTime = now;
      String performanceReport = performanceMonitor->getPerformanceReport();
      Serial.println(performanceReport);
      
      // 打印存储使用情况
      auto storageUsage = storageManager->getStorageUsage();
      Serial.println("存储使用情况:");
      for (const auto& pair : storageUsage) {
        StorageMediumInfo info = storageManager->getStorageMediumInfo(pair.first);
        Serial.printf("%s: %.2f MB 已使用\n", info.name.c_str(), (float)pair.second / (1024 * 1024));
      }
    }
  }
  
  // 短暂延迟，降低CPU占用
  platformDelay(10);
}
