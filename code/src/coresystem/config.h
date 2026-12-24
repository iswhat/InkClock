#ifndef CONFIG_H
#define CONFIG_H

// Debug macros
#define DEBUG_MODE false
#if DEBUG_MODE
#define DEBUG_PRINT(x) Serial.print(x)
#define DEBUG_PRINTLN(x) Serial.println(x)
#define DEBUG_PRINTF(...) Serial.printf(__VA_ARGS__)
#else
#define DEBUG_PRINT(x)
#define DEBUG_PRINTLN(x)
#define DEBUG_PRINTF(...) 
#endif

// Library availability macros
#define HAVE_DHT_LIB 1
#define HAVE_BH1750_LIB 1
#define HAVE_BME280_LIB 1
#define HAVE_BME680_LIB 1
#define HAVE_BMP3XX_LIB 1
#define HAVE_EINK_LIB 1
#define HAVE_HDC1080_LIB 1
#define HAVE_HTU21D_LIB 1
#define HAVE_SHT21_LIB 1
#define HAVE_SGP30_LIB 1
#define HAVE_SI1145_LIB 1
#define HAVE_SHT31_LIB 1
#define HAVE_SHT4X_LIB 1
#define HAVE_SI7021_LIB 1
#define HAVE_TSL2561_LIB 1

// Message manager constants
#define MAX_MESSAGES 100
#define MESSAGE_UPDATE_INTERVAL 300000 // 5分钟更新一次消息

// Time manager constants
#define TIME_ZONE_OFFSET 8 // 时区偏移，东八区
#define NTP_SERVER "pool.ntp.org" // 主NTP服务器
#define NTP_SERVER_BACKUP "time.nist.gov" // 备用NTP服务器
#define CLOCK_REFRESH_INTERVAL 60000 // 时钟刷新间隔，1分钟
#define NTP_UPDATE_INTERVAL 3600000 // NTP更新间隔，1小时

// WiFi manager constants
#define WIFI_SSID "your_ssid" // WiFi名称
#define WIFI_PASSWORD "your_password" // WiFi密码
#define WIFI_RECONNECT_INTERVAL 5000 // WiFi重连间隔，5秒

// API manager constants
#define API_CACHE_CLEANUP_INTERVAL 300000 // API缓存清理间隔，5分钟
#define API_DEFAULT_TIMEOUT 5000 // API默认超时时间，5秒
#define API_MAX_CACHE_SIZE 20 // API最大缓存项数

// Stock manager constants
#define MAX_STOCKS 20
#define STOCK_UPDATE_INTERVAL 300000 // 5分钟更新一次股票数据
static const char* const STOCK_CODES[] = {"600000", "600519", "000858", "000001"}; // 默认股票代码列表

// Geo manager constants
#define GEO_CONFIG_API_URL "https://restapi.amap.com/v3/geocode/regeo"
#define GEO_CITY_ID ""
#define GEO_CITY_NAME ""
#define GEO_LATITUDE 0.0
#define GEO_LONGITUDE 0.0
#define GEO_API_KEY ""
#define AUTO_DETECT_LOCATION true // 是否自动检测地理位置

// Weather manager constants
#define WEATHER_API_URL ""
#define WEATHER_API_URL_BACKUP ""
#define WEATHER_API_URL_SECONDARY_BACKUP ""
#define WEATHER_API_URL_TERTIARY_BACKUP ""
#define WEATHER_API_KEY ""
#define WEATHER_API_KEY_BACKUP ""
#define WEATHER_UPDATE_INTERVAL 3600000 // 1小时更新一次天气数据

// Firmware identity
#define INKCLOCK_FIRMWARE_VERSION "1.0.0"

// Web client constants
#define WEB_SERVER_URL ""
#define WEB_SERVER_URL_BACKUP ""
#define WEB_SERVER_URL_SECONDARY_BACKUP ""
#define API_KEY ""

// Platform macros
#ifdef ESP32
#define PLATFORM_ESP32 1
#define PLATFORM_ESP8266 0
#define PLATFORM_NAME "ESP32"
#elif defined(ESP8266)
#define PLATFORM_ESP32 0
#define PLATFORM_ESP8266 1
#define PLATFORM_NAME "ESP8266"
#else
#define PLATFORM_ESP32 0
#define PLATFORM_ESP8266 0
#define PLATFORM_NRF52 0
#define PLATFORM_STM32 0
#define PLATFORM_RP2040 0
#define PLATFORM_NAME "Unknown"
#endif

// Audio module macros
typedef enum {
    AUDIO_DRIVER_NONE,
    AUDIO_DRIVER_SPEAKER,
    AUDIO_DRIVER_HEADPHONE
} AudioDriverType;
#define AUDIO_DRIVER_TYPE AUDIO_DRIVER_NONE
#define AUDIO_VOLUME 70
#define AUDIO_RECORD_DURATION 30

// WiFi+Bluetooth module macros
typedef enum {
    WIFI_BT_NONE,
    WIFI_BT_INTERNAL,
    WIFI_BT_EXTERNAL
} WiFiBTModuleType;
#define WIFI_BT_MODULE_TYPE WIFI_BT_INTERNAL
#define HAS_WIFI_BT 1

// TF card reader macros
typedef enum {
    TF_READER_NONE,
    TF_READER_INTERNAL,
    TF_READER_EXTERNAL
} TFReaderType;
#define TF_CARD_READER_TYPE TF_READER_NONE
#define HAS_TF_CARD 0

// TF 卡片选引脚（ENABLE_TF_CARD=1 时使用）
#ifndef SD_CS
  #define SD_CS 5
#endif

// 报警显示配置（ENABLE_ALARM_DISPLAY=1 时使用）
#ifndef ALARM_TIMEOUT
  #define ALARM_TIMEOUT           60000UL  // 报警自动恢复时间：60 秒
#endif
#ifndef ALARM_BLINK_INTERVAL
  #define ALARM_BLINK_INTERVAL    500UL    // 报警闪烁间隔：0.5 秒
#endif
#ifndef ALARM_TEXT_SIZE
  #define ALARM_TEXT_SIZE         2        // 报警文字字号
#endif
#ifndef ALARM_FULL_REFRESH
  #define ALARM_FULL_REFRESH      0        // 1=全屏刷新，0=局部刷新（墨水屏更快）
#endif
#ifndef BLACK
  #define BLACK 0x0000
#endif
#ifndef WHITE
  #define WHITE 0xFFFF
#endif

// Display macros
//
// 注意：这里的取值必须用 #define，不能用裸 enum。
// 旧 eink_driver.h 里曾是 `#if DISPLAY_TYPE == EINK_42_INCH` 这样的预处理比较，
// 而裸 enum 的成员在预处理阶段并不存在，未定义标识符一律被当作 0，
// 导致所有 #elif 分支的判定都失去意义（实测一个分支都没命中，
// GxEPD 的头文件从未被包含，驱动退化成空实现）。
#define EINK_42_INCH_HEMA   100
#define EINK_42_INCH        101
#define EINK_75_INCH        102
#define LCD_DISPLAY         103

// 仿真/调试用的 TFT 显示（ILI9341 等 SPI TFT）。
// 与上面同一套编号空间，供预处理比较使用。
#define DISPLAY_TFT_ILI9341 200

typedef enum {
    DisplayType_EINK_42_INCH_HEMA = EINK_42_INCH_HEMA,
    DisplayType_EINK_42_INCH      = EINK_42_INCH,
    DisplayType_EINK_75_INCH      = EINK_75_INCH,
    DisplayType_LCD               = LCD_DISPLAY
} DisplayType;

// 当前使用的显示类型。默认保持与原来一致的 4.2 寸三色墨水屏。
#ifndef DISPLAY_TYPE
  #define DISPLAY_TYPE EINK_42_INCH_HEMA
#endif

// ============ 显示驱动选择 ============
//
// 由 DISPLAY_TYPE 推导出实际启用的驱动。
// 这样做的好处：只需改 DISPLAY_TYPE 一个地方，不必在多个文件里
// 同时维护 USE_EINK_DISPLAY / USE_TFT_DISPLAY。
//
// 历史教训：USE_EINK_DISPLAY 在这个宏出现之前从未被任何地方 #define，
// 导致 eink_display.cpp 的全部真实实现都被
// #ifdef 排除，编译进固件的是"init 返回 false、drawPixel 空函数体、
// getWidth 恒 0"的空壳。而 matchHardware() 无条件返回 true，
// 让自检看起来一切正常，问题被隐藏了很久。
#if DISPLAY_TYPE == EINK_42_INCH || DISPLAY_TYPE == EINK_42_INCH_HEMA \
    || DISPLAY_TYPE == EINK_75_INCH
  #define USE_EINK_DISPLAY 1
#elif DISPLAY_TYPE == DISPLAY_TFT_ILI9341
  #define USE_TFT_DISPLAY 1
#endif

// ============ 墨水屏引脚 ============
//
// GDEW042Z15（4.2" 三色 400x300，UC8176）与 GDEW075Z09（7.5" 三色）共用这套接法。
// 这些值此前散落在 eink_display.cpp 与 eink_driver.cpp 的 #ifndef 兜底里（eink_driver.cpp 已删除），
// 且两处取值互相冲突（eink_driver.cpp 的 EINK_DC=4 实际撞上了 BUSY 引脚），
// 现统一到这里作为唯一来源。
#ifndef EINK_CS
  #define EINK_CS     5
#endif
#ifndef EINK_DC
  #define EINK_DC     17
#endif
#ifndef EINK_RST
  #define EINK_RST    16
#endif
#ifndef EINK_BUSY
  #define EINK_BUSY   4
#endif

// ============ TFT 引脚（ILI9341） ============
//
// 用于 Wokwi 仿真验证显示通路，也可作为真实产品的备选硬件。
// Wokwi 的 wokwi-ili9341 部件按以下接线时，仿真可直接出画面。
#ifndef TFT_CS
  #define TFT_CS      15
#endif
#ifndef TFT_DC
  #define TFT_DC      27
#endif
#ifndef TFT_RST
  #define TFT_RST     -1   // -1 表示与 ESP32 复位共用
#endif
#ifndef TFT_MOSI
  #define TFT_MOSI    23
#endif
#ifndef TFT_MISO
  #define TFT_MISO    19
#endif
#ifndef TFT_SCLK
  #define TFT_SCLK    18
#endif
#ifndef TFT_BL
  #define TFT_BL      -1   // 背光，-1 表示常亮
#endif

// ===========================================================================
// 功能开关
// ===========================================================================
//
// 【重要】开关分两类，含义完全不同：
//
//   1. 有位开关（生效中）—— 有 `#if` / `#else` 真正消费它，改值会改变固件。
//      改之前先 grep 确认；标了"生效中"的都是核实过的。
//
//   2. 预留位开关（未接线）—— 只有定义，全工程没有任何 `#if` 读它。改值
//      不影响编译产物。它们存在的意义是记录"这块硬件/功能在产品规划里
//      算哪一档"，最终应由 `/config/hardware.json` 的硬件组合驱动，
//      而不是编译期宏。在配置系统落地前，保持为 0 以免造成"已支持"的误解。
//
// 判据来源：scripts/check_flags.py 会列出每个开关的真实消费点。
// 新增开关时请同步跑一次，别让"声明了但没接线"的开关悄悄出现。

// --- 传感器：预留位 ---
// 传感器不由编译期开关决定。SensorRegistry 在运行期按硬件组合动态注册，
// 见 main.cpp 的"注册传感器驱动"。这些宏没有任何消费者，保留仅作规划记录。
#define ENABLE_DHT22 0
#define ENABLE_AM2302 0
#define ENABLE_SHT20 0
#define ENABLE_SHT30 0
#define ENABLE_SHT40 0
#define ENABLE_HDC1080 0
#define ENABLE_BME280 0
#define ENABLE_BME680 0
#define ENABLE_HC_SR501 0
#define ENABLE_HC_SR505 0
#define ENABLE_RCWL_0516 0
#define ENABLE_LD2410 0
#define ENABLE_MQ2 0
#define ENABLE_MQ5 0
#define ENABLE_MQ7 0
#define ENABLE_MQ135 0
#define ENABLE_SGP30 0
#define ENABLE_IR_FLAME 0
#define ENABLE_YG1006 0
#define ENABLE_UV_FLAME 0
#define ENABLE_LPS25HB 0
#define ENABLE_BMP388 0

// --- 硬件模块 ---
#define ENABLE_TF_CARD 1            // 生效中：main.cpp 条件编译 SD 初始化

// --- 摄像头型号：预留位，且与 CURRENT_HARDWARE_MODEL 重复 ---
// 真正的型号判据是 CURRENT_HARDWARE_MODEL（见 camera_manager.cpp 的
// HARDWARE_MODEL_ESP32_CAM 比较）。这四个开关没有任何消费者，改它们
// 不会改变编译出的固件 —— 要加摄像头型号请扩展 HARDWARE_MODEL_*。
#define ENABLE_CAMERA_GC0308 0
#define ENABLE_CAMERA_OV2640 0
#define ENABLE_CAMERA_OV5640 0
#define ENABLE_CAMERA_ESP32_CAM 0

// --- 功能 ---
#define ENABLE_FONT 1               // 生效中：main.cpp
#define ENABLE_AUDIO 1              // 生效中：main.cpp
#define ENABLE_FIRMWARE 1           // 生效中：main.cpp
#define ENABLE_BLUETOOTH 0          // 生效中：bluetooth_manager / scene_manager
#define ENABLE_WEBCLIENT 1          // 生效中：main.cpp
#define ENABLE_PLUGIN 1             // 生效中：scene_manager / dependency_injection
#define ENABLE_TOUCH 0              // 生效中：main.cpp
#define ENABLE_WIFI 1               // 生效中：scene_manager

// --- 告警与消息：预留位 ---
// 均为 0 且无消费者。注意 ENABLE_TEXT_MESSAGE 原为 1，但没有任何代码
// 依据它启用功能，属于"声明已支持、实际未实现"，已归零。
#define ENABLE_TEXT_MESSAGE 0
#define ENABLE_VIDEO_MESSAGE 0
#define ENABLE_VOICE_MESSAGE 0
#define ENABLE_FIRE_ALARM 0
#define ENABLE_GAS_ALARM 0
#define ENABLE_TEMPERATURE_HUMIDITY_DISPLAY 0

// --- 节能：预留位 ---
// 无消费者。低功耗逻辑目前在 PowerManager 里独立实现，不看这两个宏。
#define ENABLE_MOTION_SAVING 0
#define ENABLE_LIGHT_SAVING 0

// --- 与 main.cpp 条件编译保持一致的附加功能开关 ---
#define ENABLE_CAMERA 1             // 生效中：camera_manager / main.cpp
#define ENABLE_STOCK 1              // 生效中：web_server / module_wrappers
#define ENABLE_MESSAGE 1            // 生效中：web_server / module_wrappers
#define ENABLE_SCENE 1              // 生效中：module_wrappers / main.cpp
#define ENABLE_IPV6 1               // 生效中：main.cpp
#define ENABLE_ALARM_DISPLAY 1      // 生效中：display_manager

// 预留位。TF 卡管理功能由 ENABLE_TF_CARD 与 StorageManager 承载，
// 这个宏原为 1 却无人消费，改了也不影响固件。
#define ENABLE_TF_CARD_MANAGEMENT 0

// ============ 硬件型号标识 ============
// 注意：这些宏必须始终有定义。若某个标识符未定义，预处理器会按 0 参与比较，
// 出现 "0 == 0" 恒真，进而选错分支（曾导致非 S3 平台误包含 esp_camera.h）。
// ============ 硬件匹配探测的时间与日志预算 ============
//
// 系统启动时会对全部传感器驱动逐个调用 matchHardware()，而基类实现是
// 「真的 init() 一次 + readData() 一次」。没有对应硬件的机器上，每次都
// 要白等 I2C/1-Wire 超时。70 多个驱动串行跑下来是分钟级，且排在后面的
// 显示驱动会被彻底饿死——表现为"屏幕驱动注册成功却从不初始化"。
//
// 给探测一个总时间预算：超时就停止继续探测，剩余驱动保持未初始化状态。
// 真机上传感器数量有限，预算内足够跑完；没插的板子则快速跳过。
#ifndef INKCLOCK_HWMATCH_BUDGET_MS
  #define INKCLOCK_HWMATCH_BUDGET_MS 3000
#endif

// 探测失败的逐条日志默认关闭。70 多条 "✗ xxx driver does not match hardware"
// 会淹没串口，反而不容易看到真正重要的信息。
// 需要排查时在 platformio.ini 里加 -DINKCLOCK_HWMATCH_VERBOSE=1。
#ifndef INKCLOCK_HWMATCH_VERBOSE
  #define INKCLOCK_HWMATCH_VERBOSE 0
#endif

#define HARDWARE_MODEL_ESP32_C3_DEFAULT    1
#define HARDWARE_MODEL_ESP32_S3_DEFAULT    2
#define HARDWARE_MODEL_ESP32_S3_WROOM_1    3
#define HARDWARE_MODEL_ESP32_C6_DEFAULT    4
#define HARDWARE_MODEL_ESP32_C6_CUSTOM     5
#define HARDWARE_MODEL_ESP32_S2_DEFAULT    6
#define HARDWARE_MODEL_ESP32_WROOM_32      7
#define HARDWARE_MODEL_ESP32_S3_PRO        8
#define HARDWARE_MODEL_ESP32_C3_SUPERMINI  9
#define HARDWARE_MODEL_ESP32_PRO_S3        10
#define HARDWARE_MODEL_ESP32_CAM           11

// 当前目标板型：由 PlatformIO 构建宏自动推导
#ifndef CURRENT_HARDWARE_MODEL
  #if defined(CONFIG_IDF_TARGET_ESP32C3)
    #define CURRENT_HARDWARE_MODEL HARDWARE_MODEL_ESP32_C3_DEFAULT
  #elif defined(CONFIG_IDF_TARGET_ESP32C6)
    #define CURRENT_HARDWARE_MODEL HARDWARE_MODEL_ESP32_C6_DEFAULT
  #elif defined(CONFIG_IDF_TARGET_ESP32S2)
    #define CURRENT_HARDWARE_MODEL HARDWARE_MODEL_ESP32_S2_DEFAULT
  #elif defined(CONFIG_IDF_TARGET_ESP32S3)
    #define CURRENT_HARDWARE_MODEL HARDWARE_MODEL_ESP32_S3_DEFAULT
  #elif defined(ARDUINO_ARCH_ESP8266)
    #define CURRENT_HARDWARE_MODEL HARDWARE_MODEL_ESP32_WROOM_32
  #else
    // 经典 ESP32（esp32dev / wroom-32）
    #define CURRENT_HARDWARE_MODEL HARDWARE_MODEL_ESP32_WROOM_32
  #endif
#endif

// Power management macros
#define LOW_POWER_MODE_ENABLED 0
#define NO_MOTION_TIMEOUT 30000
#define NIGHT_LIGHT_THRESHOLD 100
#define LIGHT_CHANGE_THRESHOLD 50
#define NORMAL_REFRESH_INTERVAL 60000
#define LOW_POWER_REFRESH_INTERVAL 300000
// 新增：电量临界阈值和刷新间隔
#define CRITICAL_BATTERY_THRESHOLD 10
#define CRITICAL_LOW_POWER_REFRESH_INTERVAL 600000
#define MIN_REFRESH_INTERVAL 10000
#define MAX_REFRESH_INTERVAL 3600000

// 电池电压定义
#define FULL_BATTERY_VOLTAGE 4.2
#define EMPTY_BATTERY_VOLTAGE 3.0
#define LOW_BATTERY_THRESHOLD 20

// 充电相关定义
#define CHARGING_PROTECTION_ENABLED 1
#define CHARGING_POWER_MIN 5.0
#define CHARGING_POWER_MAX 18.0
#define DC_POWER_SUPPORTED 0
#define ONLY_USB_POWER_SUPPORTED 1

// 充电状态引脚定义
#define CHARGE_STATUS_PIN -1
#define BATTERY_ADC_PIN 34

// 人体感应传感器引脚定义
#define PIR_SENSOR_PIN -1

// 光照传感器引脚定义
#define LIGHT_SENSOR_PIN -1

// 气体传感器引脚定义
#define GAS_SENSOR_PIN -1

// 火焰传感器引脚定义
#define FLAME_SENSOR_PIN -1

// 充电接口类型
typedef enum {
  USB_TYPE_A,
  USB_TYPE_C,
  USB_TYPE_B,
  DC_JACK
} ChargingInterfaceType;

// 充电保护电路状态
typedef enum {
  PROTECTION_OK,
  PROTECTION_OVER_VOLTAGE,
  PROTECTION_OVER_CURRENT,
  PROTECTION_OVER_TEMPERATURE,
  PROTECTION_SHORT_CIRCUIT
} ChargingProtectionStatus;

// ========================================
// 安全配置 - 敏感信息
// ========================================
// 注意：以下配置应在实际部署时通过环境变量或配置文件覆盖
// 不要将真实密码提交到版本控制系统

// Web 服务器默认凭据（仅用于首次启动）
#ifndef WEB_SERVER_DEFAULT_USERNAME
  #define WEB_SERVER_DEFAULT_USERNAME "admin"
#endif

#ifndef WEB_SERVER_DEFAULT_PASSWORD
  // 安全说明：此处不再是可用的默认密码。
  // 首次启动时由 WebServerManager 生成设备唯一的随机密码，
  // 显示在设备屏幕 / 串口日志中，并置 forceChange 标记要求首次登录后修改。
  // 保留此宏仅为兼容旧配置读取路径，其值为空即表示"尚未初始化"。
  #define WEB_SERVER_DEFAULT_PASSWORD ""
#endif

// API 密钥占位符（应从配置文件或环境变量读取）
#ifndef WEB_SERVER_API_KEY
  #define WEB_SERVER_API_KEY ""
#endif

// 数据库加密密钥（应使用安全随机数生成）
#ifndef DB_ENCRYPTION_KEY
  #define DB_ENCRYPTION_KEY ""
#endif

#endif // CONFIG_H
// ---------------------------------------------------------------------------
// 固件更新验签公钥（PEM 格式，ECDSA P-256）。
// 默认留空 = 未配置可信公钥，设备将拒绝所有 TF/OTA 固件更新（fail-closed）。
// 发布固件时在 platformio.ini 的 build_flags 里用
//   -DINKCLOCK_FIRMWARE_PUBLIC_KEY='"-----BEGIN PUBLIC KEY-----\n...\n-----END PUBLIC KEY-----\n"'
// 或直接在本文件填写生成的公钥 PEM 字符串（注意换行写成 \n）。
#ifndef INKCLOCK_FIRMWARE_PUBLIC_KEY
#define INKCLOCK_FIRMWARE_PUBLIC_KEY ""
#endif
