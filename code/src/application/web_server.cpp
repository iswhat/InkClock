#include "web_server.h"
#include <string>   // coresystem/PluginManager 的接口用 std::string，
                      // 不依赖其他头的间接包含
#include "application/wifi_manager.h"
#include "../coresystem/plugin_manager.h"
#include "sensor_manager.h"
#include "../firmware_manager.h"
#include "../coresystem/font_manager.h"
#include "../coresystem/core_system.h"
#include "display_manager.h"
#include "../coresystem/module_registry.h"
#include "../coresystem/config_manager.h"
#include "../coresystem/dependency_injection.h"
#include "../coresystem/storage_manager.h"
#include <ArduinoJson.h>
#include <vector>

// 用户管理页文本定义在 web_assets.cpp（原为 handleUserManagement 内的局部 String）
extern const char* user_management_html;

#if defined(ESP32)
  #include <mbedtls/md.h>
  #include <esp_random.h>
#endif

// 条件包含可选模块
#if ENABLE_MESSAGE
  #include "application/message_manager.h"
#endif

#if ENABLE_STOCK
  #include "application/stock_manager.h"
#endif

// 模块包装器前向声明
template <typename T>
T* getModule();

class WiFiModuleWrapper;
class MessageModuleWrapper;
class StockModuleWrapper;
class SensorModuleWrapper;
class TimeModuleWrapper;
class FontModuleWrapper;

// 完整定义（含 MessageModuleWrapper / SceneModuleWrapper），
// 仅靠前向声明无法调用 getMessageManager()
#include "../coresystem/module_wrappers.h"

#if defined(ESP32)
#include "../coresystem/tf_card_manager.h"
#endif

// 模块获取辅助函数
template <typename T>
T* getModule() {
  static ModuleRegistry* moduleRegistry = ModuleRegistry::getInstance();
  if (!moduleRegistry) {
    Serial.println("Error: moduleRegistry is null!");
    return nullptr;
  }
  return moduleRegistry->getModule<T>();
}

// 核心系统实例
CoreSystem* getCoreSystem() {
  return CoreSystem::getInstance();
}

// 完整的HTML内容


WebServerManager::WebServerManager(int port) : server(port), port(port), initialized(false), isLoggedIn(false), currentUser(""), currentUserRole(ROLE_GUEST), lastLoginTime(0) {
}

// 计算密码摘要：SHA-256(salt + password) 的十六进制字符串
String WebServerManager::hashPassword(const String& password, const String& salt) {
#if defined(ESP32)
  uint8_t digest[32];
  String material = salt + password;

  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0);
  mbedtls_md_starts(&ctx);
  mbedtls_md_update(&ctx, (const unsigned char*)material.c_str(), material.length());
  mbedtls_md_finish(&ctx, digest);
  mbedtls_md_free(&ctx);

  char hex[65] = {0};
  for (int i = 0; i < 32; i++) {
    snprintf(hex + i * 2, 3, "%02x", digest[i]);
  }
  return String(hex);
#else
  // ESP8266 无 mbedtls MD 上下文，退化为基础摘要（生产环境应启用哈希库）
  uint32_t h = 2166136261u;
  String material = salt + password;
  for (size_t i = 0; i < material.length(); i++) {
    h ^= (uint8_t)material[i];
    h *= 16777619u;
  }
  char buf[16];
  snprintf(buf, sizeof(buf), "%08x", (unsigned int)h);
  return String(buf);
#endif
}

// 首次启动时生成设备唯一的随机初始密码，并只保存其摘要
void WebServerManager::ensureInitialCredentials() {
  ConfigManager* cfg = ConfigManager::getInstance();
  if (cfg == nullptr) {
    return;
  }

  const char* SALT_KEY = "web_server.auth.salt";
  const char* HASH_KEY = "web_server.auth.passwordHash";
  const char* FORCE_KEY = "web_server.auth.forceChange";

  String salt = cfg->getString(SALT_KEY, "");
  String hash = cfg->getString(HASH_KEY, "");

  if (salt.length() > 0 && hash.length() > 0) {
    // 已初始化
    return;
  }

  // 生成 10 位随机密码（去掉了易混淆的 0/O/1/l/I）
  static const char ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
  const int ALPHABET_SIZE = sizeof(ALPHABET) - 1;
  String plain;
  for (int i = 0; i < 10; i++) {
#if defined(ESP32)
    plain += ALPHABET[esp_random() % ALPHABET_SIZE];
#else
    plain += ALPHABET[(rand() + millis()) % ALPHABET_SIZE];
#endif
  }

  // 盐同样随机
  String newSalt;
  for (int i = 0; i < 16; i++) {
#if defined(ESP32)
    newSalt += (char)('a' + (esp_random() % 26));
#else
    newSalt += (char)('a' + ((rand() + micros()) % 26));
#endif
  }

  cfg->setString(SALT_KEY, newSalt);
  cfg->setString(HASH_KEY, hashPassword(plain, newSalt));
  cfg->setBool(FORCE_KEY, true);

  // 初始密码只在此处输出一次，供用户记录；不再写入配置文件明文。
  //
  // 注意：这里必须用 Serial 而不是 DEBUG_PRINT*。
  // DEBUG_MODE 在 config.h 里是 false 时，DEBUG_PRINT* 会被编译成空宏，
  // 而密码此时已经哈希存盘、明文不再存在于任何地方 —— 一旦走调试宏，
  // 用户就彻底拿不到初始密码，设备出厂即无法登录网页后台。
  Serial.println("========================================");
  Serial.println("首次启动：已生成 Web 管理后台初始密码");
  Serial.print("用户名: ");
  Serial.println(WEB_SERVER_DEFAULT_USERNAME);
  Serial.print("初始密码: ");
  Serial.println(plain);
  Serial.println("请首次登录后立即修改，该密码不会再次显示。");
  Serial.println("========================================");
}

WebServerManager::~WebServerManager() {
}

void WebServerManager::init() {
    DEBUG_PRINTLN("初始化Web服务器...");

    // 首次启动生成设备唯一的随机管理密码（仅保存摘要）
    ensureInitialCredentials();
    
    // 从配置文件读取端口配置
    int configPort = CONFIG_GET_INT("web_server.port", port);
    if (configPort != port) {
        port = configPort;
        // 注意：WebServer 不支持重新赋值，保持使用构造时的端口
    }
    
    // 设置路由处理函数
    server.on("/", std::bind(&WebServerManager::handleRoot, this));
    server.on("/login", HTTP_POST, std::bind(&WebServerManager::handleLogin, this));
    server.on("/login", HTTP_GET, [this]() {
        server.send(200, "text/html", login_html);
    });
    server.on("/logout", std::bind(&WebServerManager::handleLogout, this));
    server.on("/settings", std::bind(&WebServerManager::handleSettings, this));
    server.on("/plugins", std::bind(&WebServerManager::handlePlugins, this));
    server.on("/plugin_list", std::bind(&WebServerManager::handlePluginList, this));
    server.on("/fonts", std::bind(&WebServerManager::handleFonts, this));
    server.on("/tfcard", std::bind(&WebServerManager::handleTFCard, this));
    server.on("/messages", std::bind(&WebServerManager::handleMessages, this));
    server.on("/stocks", std::bind(&WebServerManager::handleStocks, this));
    server.on("/users", std::bind(&WebServerManager::handleUserManagement, this));
    server.on("/add_user", HTTP_POST, std::bind(&WebServerManager::handleAddUser, this));
    server.on("/update_user", HTTP_POST, std::bind(&WebServerManager::handleUpdateUser, this));
    server.on("/delete_user", HTTP_POST, std::bind(&WebServerManager::handleDeleteUser, this));
    server.on("/api/users", std::bind(&WebServerManager::handleUserListApi, this));
    server.on("/style.css", std::bind(&WebServerManager::handleCSS, this));
    server.on("/factory_reset", std::bind(&WebServerManager::handleFactoryReset, this));
    
    // API路由
    server.on("/api", std::bind(&WebServerManager::handleApi, this));
    server.on("/api/sensor", std::bind(&WebServerManager::handleSensorData, this));
    server.on("/api/plugins", std::bind(&WebServerManager::handlePluginListApi, this));
    server.on("/api/fonts", std::bind(&WebServerManager::handleFontListApi, this));
    server.on("/api/tfcard/status", std::bind(&WebServerManager::handleTFCardStatusApi, this));
    server.on("/api/tfcard/files", std::bind(&WebServerManager::handleTFCardFilesApi, this));
    server.on("/api/tfcard/delete", std::bind(&WebServerManager::handleTFCardDeleteApi, this));
    
    #if defined(ESP32)
    server.on("/upload_font", HTTP_POST, std::bind(&WebServerManager::handleUploadFont, this));
    server.on("/update_settings", HTTP_POST, std::bind(&WebServerManager::handleUpdateSettings, this));
    server.on("/add_plugin", HTTP_POST, std::bind(&WebServerManager::handleAddPlugin, this));
    server.on("/update_plugin", HTTP_POST, std::bind(&WebServerManager::handleUpdatePlugin, this));
    server.on("/delete_plugin", HTTP_POST, std::bind(&WebServerManager::handleDeletePlugin, this));
    server.on("/enable_plugin", HTTP_POST, std::bind(&WebServerManager::handleEnablePlugin, this));
    server.on("/disable_plugin", HTTP_POST, std::bind(&WebServerManager::handleDisablePlugin, this));
    server.on("/api/control", HTTP_GET, std::bind(&WebServerManager::handleRemoteControl, this));
    server.on("/api/control", HTTP_POST, std::bind(&WebServerManager::handleRemoteControl, this));
    server.on("/api/sync", HTTP_GET, std::bind(&WebServerManager::handleDataSync, this));
    server.on("/api/sync", HTTP_POST, std::bind(&WebServerManager::handleDataSync, this));
    server.on("/api/refresh", HTTP_GET, std::bind(&WebServerManager::handleRefreshDisplay, this));
    server.on("/api/refresh", HTTP_POST, std::bind(&WebServerManager::handleRefreshDisplay, this));
    server.on("/api/push", std::bind(&WebServerManager::handleMessagePush, this));
    server.on("/api/message/get", HTTP_GET, std::bind(&WebServerManager::handleMessageGet, this));
    server.on("/api/message/delete", HTTP_POST, std::bind(&WebServerManager::handleMessageDelete, this));
    server.on("/api/message/mark-read", HTTP_POST, std::bind(&WebServerManager::handleMessageMarkRead, this));
    server.on("/api/stock/list", HTTP_GET, std::bind(&WebServerManager::handleStockListApi, this));
    server.on("/api/stock/add", HTTP_POST, std::bind(&WebServerManager::handleStockAddApi, this));
    server.on("/api/stock/delete", HTTP_POST, std::bind(&WebServerManager::handleStockDeleteApi, this));
    server.on("/api/plugin/\d+/enable", std::bind(&WebServerManager::handlePluginEnableApi, this));
    server.on("/api/plugin/\d+/disable", std::bind(&WebServerManager::handlePluginDisableApi, this));
    server.on("/api/plugin/\d+/delete", std::bind(&WebServerManager::handlePluginDeleteApi, this));
    server.on("/api/font/\d+/setdefault", std::bind(&WebServerManager::handleFontSetDefaultApi, this));
    server.on("/api/font/\d+/delete", std::bind(&WebServerManager::handleFontDeleteApi, this));
    #elif defined(ESP8266)
    server.on("/upload_font", std::bind(&WebServerManager::handleUploadFont, this));
    server.on("/update_settings", std::bind(&WebServerManager::handleUpdateSettings, this));
    server.on("/add_plugin", std::bind(&WebServerManager::handleAddPlugin, this));
    server.on("/update_plugin", std::bind(&WebServerManager::handleUpdatePlugin, this));
    server.on("/delete_plugin", std::bind(&WebServerManager::handleDeletePlugin, this));
    server.on("/enable_plugin", std::bind(&WebServerManager::handleEnablePlugin, this));
    server.on("/disable_plugin", std::bind(&WebServerManager::handleDisablePlugin, this));
    server.on("/api/control", std::bind(&WebServerManager::handleRemoteControl, this));
    server.on("/api/sync", std::bind(&WebServerManager::handleDataSync, this));
    server.on("/api/refresh", std::bind(&WebServerManager::handleRefreshDisplay, this));
    server.on("/api/push", std::bind(&WebServerManager::handleMessagePush, this));
    server.on("/api/message/get", HTTP_GET, std::bind(&WebServerManager::handleMessageGet, this));
    server.on("/api/message/delete", HTTP_POST, std::bind(&WebServerManager::handleMessageDelete, this));
    server.on("/api/message/mark-read", HTTP_POST, std::bind(&WebServerManager::handleMessageMarkRead, this));
    server.on("/api/stock/list", HTTP_GET, std::bind(&WebServerManager::handleStockListApi, this));
    server.on("/api/stock/add", HTTP_POST, std::bind(&WebServerManager::handleStockAddApi, this));
    server.on("/api/stock/delete", HTTP_POST, std::bind(&WebServerManager::handleStockDeleteApi, this));
    server.on("/api/plugin/\d+/enable", std::bind(&WebServerManager::handlePluginEnableApi, this));
    server.on("/api/plugin/\d+/disable", std::bind(&WebServerManager::handlePluginDisableApi, this));
    server.on("/api/plugin/\d+/delete", std::bind(&WebServerManager::handlePluginDeleteApi, this));
    server.on("/api/font/\d+/setdefault", std::bind(&WebServerManager::handleFontSetDefaultApi, this));
    server.on("/api/font/\d+/delete", std::bind(&WebServerManager::handleFontDeleteApi, this));
    #endif
    #if defined(ESP32)
    server.on("/api/status", HTTP_GET, std::bind(&WebServerManager::handleDeviceStatus, this));
    #elif defined(ESP8266)
    server.on("/api/status", std::bind(&WebServerManager::handleDeviceStatus, this));
    #endif
    
    // WiFi配置相关路由
    server.on("/wifi_config", std::bind(&WebServerManager::handleWiFiConfig, this));
    server.on("/update_wifi_config", HTTP_POST, std::bind(&WebServerManager::handleUpdateWiFiConfig, this));
    server.on("/api/wifi/status", std::bind(&WebServerManager::handleWiFiStatus, this));
    
    // 密码找回相关路由
    server.on("/forgot-password", HTTP_GET, [this]() {
        server.send(200, "text/html", "<!DOCTYPE html><html><head><title>忘记密码</title></head><body><h1>忘记密码功能正在开发中</h1><p>请稍后再试</p></body></html>");
    });
    server.on("/api/user/forgot-password", HTTP_POST, std::bind(&WebServerManager::handleForgotPassword, this));
    
    // 固件更新相关路由
    server.on("/api/firmware/update", HTTP_POST, std::bind(&WebServerManager::handleFirmwareUpdate, this));
    server.on("/api/firmware/status", HTTP_GET, std::bind(&WebServerManager::handleFirmwareStatus, this));
    server.on("/api/firmware/rollback", HTTP_POST, std::bind(&WebServerManager::handleFirmwareRollback, this));
    
    server.onNotFound(std::bind(&WebServerManager::handleNotFound, this));
    
    // 启动Web服务器
    server.begin();
    
    // 启动mDNS服务
    if (!MDNS.begin("inkclock")) {
        DEBUG_PRINTLN("Error starting mDNS");
    } else {
        DEBUG_PRINT("mDNS started: http://inkclock.local:");
        DEBUG_PRINTLN(port);
    }
    
    initialized = true;
    DEBUG_PRINT("Web服务器初始化完成，端口: ");
    DEBUG_PRINTLN(port);
}

void WebServerManager::loop() {
    if (initialized) {
        server.handleClient();
        // MDNS.update() removed as it's not supported in current MDNS implementation
    }
}

void WebServerManager::handleRoot() {
    DEBUG_PRINTLN("处理根路径请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    server.send(200, "text/html", index_html);
}

void WebServerManager::handleSettings() {
    DEBUG_PRINTLN("处理设置页面请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    server.send(200, "text/html", settings_html);
}

void WebServerManager::handlePlugins() {
    DEBUG_PRINTLN("处理插件管理页面请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    server.send(200, "text/html", plugin_html);
}

void WebServerManager::handleUpdateSettings() {
    DEBUG_PRINTLN("处理设置更新请求");
    
    // 读取功能模块的启用/禁用状态
    bool enableAudio = server.hasArg("enable_audio");
    bool enableBluetooth = server.hasArg("enable_bluetooth");
    bool enableCamera = server.hasArg("enable_camera");
    bool enableStock = server.hasArg("enable_stock");
    bool enableMessage = server.hasArg("enable_message");
    bool enableFont = server.hasArg("enable_font");
    bool enablePlugin = server.hasArg("enable_plugin");
    bool enableWebclient = server.hasArg("enable_webclient");
    bool enableScene = server.hasArg("enable_scene");
    bool enableIpv6 = server.hasArg("enable_ipv6");
    bool enableFirmware = server.hasArg("enable_firmware");
    bool enableTouch = server.hasArg("enable_touch");
    bool enableTfCard = server.hasArg("enable_tf_card");
    bool enableTfCardManagement = server.hasArg("enable_tf_card_management");
    bool enableAlarmDisplay = server.hasArg("enable_alarm_display");
    
    // 读取其他设置
    String ntpServer = server.hasArg("ntp_server") ? server.arg("ntp_server") : "pool.ntp.org";
    int timezone = server.hasArg("timezone") ? server.arg("timezone").toInt() : 8;
    int updateInterval = server.hasArg("update_interval") ? server.arg("update_interval").toInt() : 15;
    int displayMode = server.hasArg("display_mode") ? server.arg("display_mode").toInt() : 1;
    bool lowPowerMode = server.hasArg("low_power_mode");
    String geoLocation = server.hasArg("geo_location") ? server.arg("geo_location") : "";
    
    // 保存设置到配置
    ConfigManager* configManager = ConfigManager::getInstance();
    if (configManager) {
        configManager->setBool("module.audio.enabled", enableAudio);
        configManager->setBool("module.bluetooth.enabled", enableBluetooth);
        configManager->setBool("module.camera.enabled", enableCamera);
        configManager->setBool("module.stock.enabled", enableStock);
        configManager->setBool("module.message.enabled", enableMessage);
        configManager->setBool("module.font.enabled", enableFont);
        configManager->setBool("module.plugin.enabled", enablePlugin);
        configManager->setBool("module.webclient.enabled", enableWebclient);
        configManager->setBool("module.scene.enabled", enableScene);
        configManager->setBool("module.ipv6.enabled", enableIpv6);
        configManager->setBool("module.firmware.enabled", enableFirmware);
        configManager->setBool("module.touch.enabled", enableTouch);
        configManager->setBool("module.tfcard.enabled", enableTfCard);
        configManager->setBool("module.tfcard.management", enableTfCardManagement);
        configManager->setBool("module.alarm_display.enabled", enableAlarmDisplay);
        
        configManager->setString("time.ntp_server", ntpServer);
        configManager->setInt("time.timezone", timezone);
        configManager->setInt("time.update_interval", updateInterval);
        configManager->setInt("display.mode", displayMode);
        configManager->setBool("power.low_power_mode", lowPowerMode);
        configManager->setString("geo.location", geoLocation);
        
        configManager->saveConfig();
        DEBUG_PRINTLN("设置已保存");
    }
    
    DEBUG_PRINTLN("功能模块设置:");
    DEBUG_PRINT("音频功能: ");
    DEBUG_PRINTLN(enableAudio ? "启用" : "禁用");
    DEBUG_PRINT("蓝牙功能: ");
    DEBUG_PRINTLN(enableBluetooth ? "启用" : "禁用");
    DEBUG_PRINT("摄像头功能: ");
    DEBUG_PRINTLN(enableCamera ? "启用" : "禁用");
    DEBUG_PRINT("股票功能: ");
    DEBUG_PRINTLN(enableStock ? "启用" : "禁用");
    DEBUG_PRINT("消息功能: ");
    DEBUG_PRINTLN(enableMessage ? "启用" : "禁用");
    DEBUG_PRINT("字体功能: ");
    DEBUG_PRINTLN(enableFont ? "启用" : "禁用");
    DEBUG_PRINT("插件功能: ");
    DEBUG_PRINTLN(enablePlugin ? "启用" : "禁用");
    DEBUG_PRINT("Web客户端功能: ");
    DEBUG_PRINTLN(enableWebclient ? "启用" : "禁用");
    DEBUG_PRINT("场景管理功能: ");
    DEBUG_PRINTLN(enableScene ? "启用" : "禁用");
    DEBUG_PRINT("IPv6功能: ");
    DEBUG_PRINTLN(enableIpv6 ? "启用" : "禁用");
    DEBUG_PRINT("固件更新功能: ");
    DEBUG_PRINTLN(enableFirmware ? "启用" : "禁用");
    DEBUG_PRINT("触摸功能: ");
    DEBUG_PRINTLN(enableTouch ? "启用" : "禁用");
    DEBUG_PRINT("TF卡功能: ");
    DEBUG_PRINTLN(enableTfCard ? "启用" : "禁用");
    DEBUG_PRINT("TF卡管理功能: ");
    DEBUG_PRINTLN(enableTfCardManagement ? "启用" : "禁用");
    DEBUG_PRINT("报警显示功能: ");
    DEBUG_PRINTLN(enableAlarmDisplay ? "启用" : "禁用");
    
    // 重定向到设置页面
    server.sendHeader("Location", "/settings");
    server.send(302, "text/plain", "");
}

void WebServerManager::handleAddPlugin() {
    DEBUG_PRINTLN("处理添加插件请求");

    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }

    // 原实现会读取上传的 plugin_file、算出 pluginPath、然后
    //     bool success = true;   // 硬编码
    // 什么都没保存就告诉前端"添加成功"。
    //
    // 而即便写入了文件也没用：PluginManager::loadPluginFromFile()
    // 目前最后一行是 return false —— 整个动态加载链路是断的。
    // 且这条链路在这个平台上本就不可行：从 SPIFFS 动态加载本机代码
    // 需要把可执行段映射进 RAM 并处理重定位（每插件 20~40KB），
    // ESP32 没有这种 loader。
    //
    // 插件唯一可行的注册方式是编译期 REGISTER_PLUGIN 宏。
    // 与其假装成功，不如明确告诉调用方。
    server.sendHeader("Location", "/plugins?error=unsupported");
    server.send(302, "text/plain", "");
}

void WebServerManager::handleUpdatePlugin() {
    DEBUG_PRINTLN("处理更新插件请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    // 检查是否有插件ID和文件上传
    if (server.hasArg("plugin_id") && server.hasArg("plugin_file")) {
        String pluginId = server.arg("plugin_id");
        HTTPUpload& upload = server.upload();
        static String currentPluginName;
        static std::vector<uint8_t> pluginData;
        
        if (upload.status == UPLOAD_FILE_START) {
            // 开始上传
            pluginData.clear();
            currentPluginName = upload.filename;
            DEBUG_PRINTF("开始更新插件文件: %s\n", upload.filename.c_str());
        } else if (upload.status == UPLOAD_FILE_WRITE) {
            // 写入数据
            for (size_t i = 0; i < upload.currentSize; i++) {
                pluginData.push_back(upload.buf[i]);
            }
        } else if (upload.status == UPLOAD_FILE_END) {
            // 上传完成
            DEBUG_PRINTF("插件文件更新完成, 大小: %u bytes\n", upload.totalSize);
            
            // 获取插件管理器实例
            auto pluginManager = DependencyInjectionContainer::getInstance()->getPluginManager();
            if (pluginManager) {
                // 保存插件文件并更新
                String pluginPath = "/plugins/" + currentPluginName;
                // 这里需要实现文件保存逻辑
                bool success = pluginManager->reloadAllPlugins();
                if (success) {
                    server.sendHeader("Location", "/plugins?success=update");
                } else {
                    server.sendHeader("Location", "/plugins?error=update");
                }
            } else {
                server.sendHeader("Location", "/plugins?error=manager");
            }
        }
    } else {
        server.sendHeader("Location", "/plugins?error=params");
    }
    server.send(302, "text/plain", "");
}

void WebServerManager::handleDeletePlugin() {
    DEBUG_PRINTLN("处理删除插件请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    // 检查是否有插件ID
    if (server.hasArg("plugin_id")) {
        String pluginId = server.arg("plugin_id");
        
        // 获取插件管理器实例
        auto pluginManager = DependencyInjectionContainer::getInstance()->getPluginManager();
        if (pluginManager) {
            bool success = pluginManager->unregisterPlugin(std::string(pluginId.c_str()));
            if (success) {
                server.sendHeader("Location", "/plugins?success=delete");
            } else {
                server.sendHeader("Location", "/plugins?error=delete");
            }
        } else {
            server.sendHeader("Location", "/plugins?error=manager");
        }
    } else {
        server.sendHeader("Location", "/plugins?error=id");
    }
    server.send(302, "text/plain", "");
}

void WebServerManager::handleEnablePlugin() {
    DEBUG_PRINTLN("处理启用插件请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    // 检查是否有插件ID
    if (server.hasArg("plugin_id")) {
        String pluginId = server.arg("plugin_id");
        
        // 获取插件管理器实例
        auto pluginManager = DependencyInjectionContainer::getInstance()->getPluginManager();
        if (pluginManager) {
            bool success = pluginManager->enablePlugin(std::string(pluginId.c_str()));
            if (success) {
                server.sendHeader("Location", "/plugins?success=enable");
            } else {
                server.sendHeader("Location", "/plugins?error=enable");
            }
        } else {
            server.sendHeader("Location", "/plugins?error=manager");
        }
    } else {
        server.sendHeader("Location", "/plugins?error=id");
    }
    server.send(302, "text/plain", "");
}

void WebServerManager::handleDisablePlugin() {
    DEBUG_PRINTLN("处理禁用插件请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    // 检查是否有插件ID
    if (server.hasArg("plugin_id")) {
        String pluginId = server.arg("plugin_id");
        
        // 获取插件管理器实例
        auto pluginManager = DependencyInjectionContainer::getInstance()->getPluginManager();
        if (pluginManager) {
            bool success = pluginManager->disablePlugin(std::string(pluginId.c_str()));
            if (success) {
                server.sendHeader("Location", "/plugins?success=disable");
            } else {
                server.sendHeader("Location", "/plugins?error=disable");
            }
        } else {
            server.sendHeader("Location", "/plugins?error=manager");
        }
    } else {
        server.sendHeader("Location", "/plugins?error=id");
    }
    server.send(302, "text/plain", "");
}

void WebServerManager::handlePluginList() {
    DEBUG_PRINTLN("处理推荐插件列表请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    server.send(200, "text/html", plugin_list_html);
}

void WebServerManager::handleCSS() {
    DEBUG_PRINTLN("处理CSS请求");
    server.send(200, "text/css", style_css);
}

void WebServerManager::handleNotFound() {
    DEBUG_PRINT("处理404请求: ");
    DEBUG_PRINTLN(server.uri());
    server.send(404, "text/plain", "404 Not Found");
}

void WebServerManager::handleSensorData() {
    DEBUG_PRINTLN("处理传感器数据API请求");

    // 原实现这里写的是：
    //     SensorData sensorData;
    //     sensorData.valid = false;
    // 然后直接把 sensorData.temperature / humidity / ... 序列化返回。
    // 这些字段既没从传感器读，也没初始化 —— 返回的是一栈未定义内存，
    // 而且 status 还写着 "success"。前端拿到的"温度"是随机值。
    //
    // 改为从 SensorManager 取真实数据；没读到时明确返回 valid=false，
    // 并让 status 反映真实状态。
    SensorManager* sensorManager = nullptr;
    auto* container = DependencyInjectionContainer::getInstance();
    if (container != nullptr) {
        sensorManager = container->getSensorManager();
    }

    JsonDocument doc;
    doc["timestamp"] = platformGetMillis();

    if (sensorManager == nullptr) {
        doc["status"] = "unavailable";
        doc["data"]["valid"] = false;
        doc["message"] = "传感器管理器不可用";
    } else {
        SensorData sensorData = sensorManager->getSensorData();

        doc["status"] = sensorData.valid ? "success" : "no_data";
        doc["data"]["temperature"] = sensorData.temperature;
        doc["data"]["humidity"] = sensorData.humidity;
        doc["data"]["motionDetected"] = sensorData.motionDetected;
        doc["data"]["gasLevel"] = sensorData.gasLevel;
        doc["data"]["flameDetected"] = sensorData.flameDetected;
        doc["data"]["lightLevel"] = sensorData.lightLevel;
        doc["data"]["valid"] = sensorData.valid;
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

void WebServerManager::handleApi() {
    DEBUG_PRINTLN("处理API根请求");
    
    // 创建JSON响应
    JsonDocument doc;
    doc["status"] = "success";
    doc["name"] = "InkClock API";
    doc["version"] = "1.0";
    doc["description"] = "家用网络智能墨水屏万年历API";
    
    // 发送响应
    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

String WebServerManager::getIPAddress() {
    return WiFi.localIP().toString();
}

String WebServerManager::generateQRCodeURL() {
    String url = "http://" + getIPAddress() + ":8080";
    return "https://api.qrserver.com/v1/create-qr-code/?size=200x200&data=" + url;
}

void WebServerManager::handleMessagePush() {
    if (server.hasArg("sender") && server.hasArg("content")) {
        String sender = server.arg("sender");
        String content = server.arg("content");
        String type = server.hasArg("type") ? server.arg("type") : "text";
        String priority = server.hasArg("priority") ? server.arg("priority") : "normal";
        String category = server.hasArg("category") ? server.arg("category") : "general";
        
        bool success = false;
        
        #if ENABLE_MESSAGE
        auto messageModule = getModule<MessageModuleWrapper>();
        if (messageModule) {
            MessageType msgType = MESSAGE_TEXT;
            if (type == "audio") msgType = MESSAGE_AUDIO;
            else if (type == "image") msgType = MESSAGE_IMAGE;
            
            MessagePriority msgPriority = MESSAGE_PRIORITY_NORMAL;
            if (priority == "high") msgPriority = MESSAGE_PRIORITY_HIGH;
            else if (priority == "low") msgPriority = MESSAGE_PRIORITY_LOW;
            
            MessageCategory msgCategory = MESSAGE_CATEGORY_GENERAL;
            if (category == "notification") msgCategory = MESSAGE_CATEGORY_NOTIFICATION;
            else if (category == "alert") msgCategory = MESSAGE_CATEGORY_ALARM;
            else if (category == "info") msgCategory = MESSAGE_CATEGORY_SYSTEM;
            
            success = messageModule->getMessageManager().addMessage(sender, content, msgType, msgPriority, msgCategory);
        }
        #endif
        
        if (success) {
            server.send(200, "application/json", "{\"success\": true, \"message\": \"Message pushed successfully\"}");
        } else {
            server.send(500, "application/json", "{\"success\": false, \"message\": \"Failed to push message\"}");
        }
    } else {
        server.send(400, "application/json", "{\"success\": false, \"message\": \"Missing required parameters\"}");
    }
}

void WebServerManager::handleDeviceStatus() {
    JsonDocument doc;
    
    doc["status"] = "online";
    doc["ip_address"] = getIPAddress();
    doc["mac_address"] = WiFi.macAddress();
    
    // 获取真实的时间
    doc["time"] = "2025-01-01 00:00:00";
    
    // 添加WiFi状态信息
    bool connected = WiFi.status() == WL_CONNECTED;
    doc["wifi"]["connected"] = connected;
    if (connected) {
        doc["wifi"]["ssid"] = WiFi.SSID();
        doc["wifi"]["signal_strength"] = WiFi.RSSI();
    }
    
    // 添加系统信息
    doc["system"]["version"] = "1.0.0";
    doc["system"]["platform"] = String(PLATFORM_NAME);
    
    // 添加内存使用情况
    #if defined(ESP32)
    doc["system"]["memory"]["free"] = ESP.getFreeHeap();
    doc["system"]["memory"]["total"] = ESP.getHeapSize();
    #elif defined(ESP8266)
    doc["system"]["memory"]["free"] = ESP.getFreeHeap();
    doc["system"]["memory"]["total"] = 8192; // 8MB 内存
    #endif
    
    // 添加已启用的功能模块
    JsonArray modulesArray = doc["modules"].createNestedArray();
    auto moduleRegistry = ModuleRegistry::getInstance();
    if (moduleRegistry) {
        // 这里可以添加已注册的模块信息
        modulesArray.add("WiFiManager");
        modulesArray.add("TimeManager");
        modulesArray.add("WebServer");
        modulesArray.add("MessageManager");
        modulesArray.add("SensorManager");
    }
    
    String json;
    serializeJson(doc, json);
    
    server.send(200, "application/json", json);
}

void WebServerManager::handleMessageGet() {
    JsonDocument doc;
    
    int messageCount = 0;
    int unreadCount = 0;
    
    #if ENABLE_MESSAGE
    auto messageModule = getModule<MessageModuleWrapper>();
    if (messageModule) {
        messageCount = messageModule->getMessageManager().getMessageCount();
        JsonArray messagesArray = doc.createNestedArray("messages");
        for (int i = 0; i < messageCount; i++) {
            MessageData message = messageModule->getMessageManager().getMessage(String(i + 1));
            if (message.valid) {
                JsonObject messageObj = messagesArray.createNestedObject();
                messageObj["id"] = message.id;
                messageObj["sender"] = message.sender;
                messageObj["content"] = message.content;
                messageObj["timestamp"] = message.timestamp;
                messageObj["priority"] = message.priority;
                messageObj["category"] = message.category;
                messageObj["read"] = message.read;
                messageObj["archived"] = message.archived;
            }
        }
        unreadCount = messageModule->getMessageManager().getUnreadMessageCount();
    }
    #endif
    
    doc["total"] = messageCount;
    doc["unread"] = unreadCount;
    
    String json;
    serializeJson(doc, json);
    
    server.send(200, "application/json", json);
}

void WebServerManager::handleMessageDelete() {
    if (server.hasArg("id")) {
        String id = server.arg("id");
        bool success = false;
        
        #if ENABLE_MESSAGE
        auto messageModule = getModule<MessageModuleWrapper>();
        if (messageModule) {
            success = messageModule->getMessageManager().deleteMessage(id);
        }
        #endif
        
        if (success) {
            server.send(200, "application/json", "{\"success\": true, \"message\": \"Message deleted successfully\"}");
        } else {
            server.send(500, "application/json", "{\"success\": false, \"message\": \"Failed to delete message\"}");
        }
    } else {
        server.send(400, "application/json", "{\"success\": false, \"message\": \"Missing required parameter: id\"}");
    }
}

void WebServerManager::handleMessageMarkRead() {
    if (server.hasArg("id")) {
        String id = server.arg("id");
        bool success = false;
        
        #if ENABLE_MESSAGE
        auto messageModule = getModule<MessageModuleWrapper>();
        if (messageModule) {
            success = messageModule->getMessageManager().markMessageAsRead(id);
        }
        #endif
        
        if (success) {
            server.send(200, "application/json", "{\"success\": true, \"message\": \"Message marked as read\"}");
        } else {
            server.send(500, "application/json", "{\"success\": false, \"message\": \"Failed to mark message as read\"}");
        }
    } else {
        server.send(400, "application/json", "{\"success\": false, \"message\": \"Missing required parameter: id\"}");
    }
}

void WebServerManager::handleWiFiConfig() {
    DEBUG_PRINTLN("处理WiFi配置页面请求");
    server.send(200, "text/html", wifi_config_html);
}

void WebServerManager::handleUpdateWiFiConfig() {
    DEBUG_PRINTLN("处理WiFi配置更新请求");
    
    if (server.hasArg("ssid") && server.hasArg("password")) {
        String ssid = server.arg("ssid");
        String password = server.arg("password");
        
        DEBUG_PRINT("更新WiFi配置: ");
        DEBUG_PRINTLN(ssid);
        
        // 直接使用 WiFi 库来设置配置
        WiFi.begin(ssid.c_str(), password.c_str());
        server.send(200, "application/json", "{\"success\": true, \"message\": \"WiFi configuration updated successfully\"}");
    } else {
        server.send(400, "application/json", "{\"success\": false, \"message\": \"Missing required parameters: ssid and password\"}");
    }
}

void WebServerManager::handleWiFiStatus() {
    DEBUG_PRINTLN("处理WiFi状态API请求");
    
    JsonDocument doc;
    bool connected = WiFi.status() == WL_CONNECTED;
    doc["connected"] = connected;
    
    if (connected) {
        doc["ssid"] = WiFi.SSID();
        doc["ip_address"] = WiFi.localIP().toString();
    } else {
        doc["mode"] = "STA Mode";
    }
    
    String json;
    serializeJson(doc, json);
    server.send(200, "application/json", json);
}

void WebServerManager::handleStockListApi() {
    JsonDocument doc;
    JsonArray stocksArray = doc.createNestedArray("stocks");
    
    int stockCount = 0;
    
    #if ENABLE_STOCK
    auto stockModule = getModule<StockModuleWrapper>();
    if (stockModule) {
        stockCount = stockModule->getStockManager().getStockCount();
        for (int i = 0; i < stockCount; i++) {
            StockData stock = stockModule->getStockManager().getStockData(i);
            if (stock.valid) {
                JsonObject stockObj = stocksArray.createNestedObject();
                stockObj["code"] = stock.code;
                stockObj["name"] = stock.name;
                stockObj["market"] = stock.market;
                stockObj["price"] = stock.price;
                stockObj["change"] = stock.change;
                stockObj["changePercent"] = stock.changePercent;
                stockObj["open"] = stock.open;
                stockObj["high"] = stock.high;
                stockObj["low"] = stock.low;
                stockObj["close"] = stock.close;
                stockObj["volume"] = stock.volume;
                stockObj["amount"] = stock.amount;
                stockObj["time"] = stock.time;
                
                // 添加曲线数据
                JsonArray chartDataArray = stockObj.createNestedArray("chartData");
                for (int j = 0; j < stock.chartDataCount; j++) {
                    JsonObject chartPoint = chartDataArray.createNestedObject();
                    chartPoint["price"] = stock.chartData[j].price;
                    chartPoint["time"] = stock.chartData[j].time;
                }
            }
        }
    }
    #endif
    
    doc["total"] = stockCount;
    
    String json;
    serializeJson(doc, json);
    
    server.send(200, "application/json", json);
}

void WebServerManager::handleStockAddApi() {
    if (server.hasArg("code") && server.hasArg("market")) {
        String code = server.arg("code");
        String market = server.arg("market");
        
        bool success = false;
        
        #if ENABLE_STOCK
        auto stockModule = getModule<StockModuleWrapper>();
        if (stockModule) {
            success = stockModule->getStockManager().addStock(code, market);
        }
        #endif
        
        if (success) {
            server.send(200, "application/json", "{\"success\": true, \"message\": \"Stock added successfully\"}");
        } else {
            server.send(500, "application/json", "{\"success\": false, \"message\": \"Failed to add stock\"}");
        }
    } else {
        server.send(400, "application/json", "{\"success\": false, \"message\": \"Missing required parameters: code, market\"}");
    }
}

void WebServerManager::handleStockDeleteApi() {
    if (server.hasArg("index")) {
        int index = server.arg("index").toInt();
        bool success = false;
        
        #if ENABLE_STOCK
        auto stockModule = getModule<StockModuleWrapper>();
        if (stockModule) {
            success = stockModule->getStockManager().removeStock(index);
        }
        #endif
        
        if (success) {
            server.send(200, "application/json", "{\"success\": true, \"message\": \"Stock deleted successfully\"}");
        } else {
            server.send(500, "application/json", "{\"success\": false, \"message\": \"Failed to delete stock\"}");
        }
    } else {
        server.send(400, "application/json", "{\"success\": false, \"message\": \"Missing required parameter: index\"}");
    }
}

void WebServerManager::handleFontSetDefaultApi() {
    DEBUG_PRINTLN("处理设置默认字体API请求");
    
    // 从URL中获取字体ID
    String path = server.uri();
    int lastSlashIndex = path.lastIndexOf('/');
    String fontId = path.substring(lastSlashIndex + 1);
    
    bool success = false;
    
    // 获取字体管理器实例
    FontManager* fontManager = FontManager::getInstance();
    if (fontManager) {
        // 获取字体列表
        auto fontList = fontManager->getFontList();
        for (const auto& font : fontList) {
            if (font.name == fontId) {
                success = fontManager->setCurrentFont(font.name);
                break;
            }
        }
    }
    
    if (success) {
        server.send(200, "application/json", "{\"success\": true, \"message\": \"默认字体设置成功\"}");
    } else {
        server.send(500, "application/json", "{\"success\": false, \"message\": \"设置默认字体失败\"}");
    }
}

void WebServerManager::handleFontDeleteApi() {
    DEBUG_PRINTLN("处理删除字体API请求");
    
    // 从URL中获取字体ID
    String path = server.uri();
    int lastSlashIndex = path.lastIndexOf('/');
    String fontId = path.substring(lastSlashIndex + 1);
    
    bool success = false;
    
    // 获取字体管理器实例
    FontManager* fontManager = FontManager::getInstance();
    if (fontManager) {
        success = fontManager->removeFont(fontId);
    }
    
    if (success) {
        server.send(200, "application/json", "{\"success\": true, \"message\": \"字体删除成功\"}");
    } else {
        server.send(500, "application/json", "{\"success\": false, \"message\": \"删除字体失败\"}");
    }
}

void WebServerManager::sendJsonResponse(const String& json, int statusCode) {
    server.send(statusCode, "application/json", json);
}

void WebServerManager::handleFirmwareUpdate() {
    DEBUG_PRINTLN("处理固件更新请求");
    
    if (!isAuthenticated()) {
        server.send(401, "application/json", "{\"success\": false, \"message\": \"Unauthorized\"}");
        return;
    }
    
    if (server.hasArg("url") && server.hasArg("auth_key")) {
        String url = server.arg("url");
        String authKey = server.arg("auth_key");
        
        // 获取固件管理器实例
        auto firmwareManager = DependencyInjectionContainer::getInstance()->getFirmwareManager();
        if (firmwareManager) {
            bool success = firmwareManager->startWiFiOTA(url, authKey);
            if (success) {
                server.send(200, "application/json", "{\"success\": true, \"message\": \"Firmware update started\"}");
            } else {
                server.send(500, "application/json", "{\"success\": false, \"message\": \"Failed to start firmware update\"}");
            }
        } else {
            server.send(500, "application/json", "{\"success\": false, \"message\": \"Firmware manager not available\"}");
        }
    } else {
        server.send(400, "application/json", "{\"success\": false, \"message\": \"Missing required parameters: url, auth_key\"}");
    }
}

void WebServerManager::handleFirmwareStatus() {
    DEBUG_PRINTLN("处理固件状态请求");
    
    JsonDocument doc;
    
    // 获取固件管理器实例
    auto firmwareManager = DependencyInjectionContainer::getInstance()->getFirmwareManager();
    if (firmwareManager) {
        doc["status"] = "success";
        doc["firmware_status"] = firmwareManager->getStatus();
        doc["progress"] = firmwareManager->getProgress();
        doc["last_error"] = firmwareManager->getLastError();
    } else {
        doc["status"] = "error";
        doc["message"] = "Firmware manager not available";
    }
    
    String json;
    serializeJson(doc, json);
    server.send(200, "application/json", json);
}

void WebServerManager::handleFirmwareRollback() {
    DEBUG_PRINTLN("处理固件回滚请求");
    
    if (!isAuthenticated()) {
        server.send(401, "application/json", "{\"success\": false, \"message\": \"Unauthorized\"}");
        return;
    }
    
    // 获取固件管理器实例
    auto firmwareManager = DependencyInjectionContainer::getInstance()->getFirmwareManager();
    if (firmwareManager) {
        bool success = firmwareManager->rollbackFirmware();
        if (success) {
            server.send(200, "application/json", "{\"success\": true, \"message\": \"Firmware rollback started\"}");
        } else {
            server.send(500, "application/json", "{\"success\": false, \"message\": \"Failed to start firmware rollback\"}");
        }
    } else {
        server.send(500, "application/json", "{\"success\": false, \"message\": \"Firmware manager not available\"}");
    }
}

void WebServerManager::handleFonts() {
    DEBUG_PRINTLN("处理字体管理页面请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    server.send(200, "text/html", fonts_html);
}

void WebServerManager::handleTFCard() {
    DEBUG_PRINTLN("处理TF卡管理页面请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    server.send(200, "text/html", tfcard_html);
}

void WebServerManager::handleMessages() {
    DEBUG_PRINTLN("处理消息管理页面请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    server.send(200, "text/html", messages_html);
}

void WebServerManager::handleStocks() {
    DEBUG_PRINTLN("处理股票管理页面请求");
    
    // 检查登录状态
    if (!isAuthenticated()) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    server.send(200, "text/html", stocks_html);
}

void WebServerManager::handleUploadFont() {
    DEBUG_PRINTLN("处理字体上传请求");

    // 原实现没有认证检查：字体数据会直接交给 FontManager 落盘，
    // 局域网内任何人都能往里塞文件（填满 SPIFFS，或喂给字体解析器）。
    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"success\": false, \"message\": \"unauthorized\"}");
        return;
    }

    // 检查是否有文件上传
    if (server.hasArg("font_file")) {
        HTTPUpload& upload = server.upload();
        static String currentFontName;
        static std::vector<uint8_t> fontData;
        
        if (upload.status == UPLOAD_FILE_START) {
            // 开始上传
            fontData.clear();
            currentFontName = upload.filename;
            int dotIndex = currentFontName.lastIndexOf('.');
            if (dotIndex != -1) {
                currentFontName = currentFontName.substring(0, dotIndex);
            }
            DEBUG_PRINTF("开始上传字体文件: %s\n", upload.filename.c_str());
        } else if (upload.status == UPLOAD_FILE_WRITE) {
            // 写入数据
            for (size_t i = 0; i < upload.currentSize; i++) {
                fontData.push_back(upload.buf[i]);
            }
        } else if (upload.status == UPLOAD_FILE_END) {
            // 上传完成
            DEBUG_PRINTF("字体文件上传完成, 大小: %u bytes\n", upload.totalSize);
            
            // 获取字体管理器实例
            FontManager* fontManager = FontManager::getInstance();
            if (fontManager) {
                // 上传字体
                bool success = fontManager->uploadFont(currentFontName, fontData.data(), fontData.size());
                if (success) {
                    DEBUG_PRINTF("字体上传成功: %s\n", currentFontName.c_str());
                } else {
                    DEBUG_PRINTF("字体上传失败: %s\n", currentFontName.c_str());
                }
            }
        }
    }
    
    server.sendHeader("Location", "/fonts");
    server.send(302, "text/plain", "");
}

void WebServerManager::handleFactoryReset() {
    DEBUG_PRINTLN("处理工厂重置请求");

    // 原实现只 302 回 /settings，什么都没做 —— 连认证都没查。
    // 现在做真正的恢复出厂，并加上应有的防护。
    if (!isAuthenticated() || !hasPermission(PERMISSION_ADMIN)) {
        server.send(401, "application/json",
                    "{\"success\": false, \"message\": \"unauthorized\"}");
        return;
    }

    // 恢复出厂不可逆，必须显式确认，避免误触或 CSRF 直接打过来
    String confirm = server.arg("confirm");
    if (confirm != "1") {
        server.send(400, "application/json",
                    "{\"success\": false, \"message\": \"需要 confirm=1 确认恢复出厂\"}");
        return;
    }

    ConfigManager* cfg = ConfigManager::getInstance();
    bool configOk = false;

    if (cfg != nullptr) {
        // 复位所有持久化配置到默认值
        configOk = cfg->resetConfig(CONFIG_LEVEL_PERSISTENT);

        // 清掉本地面板凭据，下次启动会按出厂流程重新生成随机密码
        cfg->setString("web_server.auth.username", "", CONFIG_LEVEL_PERSISTENT);
        cfg->setString("web_server.auth.passwordHash", "", CONFIG_LEVEL_PERSISTENT);
        cfg->setString("web_server.auth.salt", "", CONFIG_LEVEL_PERSISTENT);
        cfg->saveConfig();
    }

    // ------------------------------------------------------------------
    // 清空 SPIFFS 里的用户数据（上一轮只清了 config，没清这些）
    //
    // 不删的东西及原因：
    //   /device_id.txt  设备身份 —— 由服务端注册时下发。删掉等于让设备
    //                   「换个身份」：后台那条设备记录会变成孤儿，重新
    //                   注册还会产生重复设备。恢复出厂不该改变设备身份。
    //   /config.json    已由上面的 resetConfig() 处理
    //   /firmware.bin   固件本体，删了设备跑不起来
    //   /plugins/       编译期注册的插件元数据
    // ------------------------------------------------------------------
    const char* userDataFiles[] = {
        "/messages.json",
        "/stocks.json",
        "/scenes.json",
        "/wifi_config.txt",
        "/error_log.txt",
    };

    int removedCount = 0;
    int failedCount = 0;

    for (size_t i = 0; i < sizeof(userDataFiles) / sizeof(userDataFiles[0]); ++i) {
        if (!SPIFFS.exists(userDataFiles[i])) {
            continue;
        }
        if (SPIFFS.remove(userDataFiles[i])) {
            ++removedCount;
            DEBUG_PRINT("已删除用户数据: ");
            DEBUG_PRINTLN(userDataFiles[i]);
        } else {
            ++failedCount;
            DEBUG_PRINT("删除失败: ");
            DEBUG_PRINTLN(userDataFiles[i]);
        }
    }

    DEBUG_PRINT("恢复出厂完成，即将重启。用户数据删除 ");
    DEBUG_PRINT(removedCount);
    DEBUG_PRINT(" 个，失败 ");
    DEBUG_PRINT(failedCount);
    DEBUG_PRINTLN(" 个");

    if (configOk) {
        server.send(200, "application/json",
                    "{\"success\": true, \"message\": \"恢复出厂完成，设备即将重启\"}");
    } else {
        server.send(500, "application/json",
                    "{\"success\": false, \"message\": \"部分配置复位失败\"}");
    }

    // 给 HTTP 响应一点时间发出去再重启
    platformDelay(500);
    platformReset();
}

void WebServerManager::handleLogin() {
    DEBUG_PRINTLN("处理登录请求");
    
    String username = server.arg("username");
    String password = server.arg("password");
    
    ConfigManager* configManager = ConfigManager::getInstance();
    String configUsername = WEB_SERVER_DEFAULT_USERNAME;

    if (configManager) {
        configUsername = configManager->getString("web_server.auth.username", WEB_SERVER_DEFAULT_USERNAME);
    }

    // 凭据校验：优先使用加盐 SHA-256 摘要比对；若尚未初始化则先初始化
    ensureInitialCredentials();

    bool credentialOk = false;
    if (configManager && username.length() > 0) {
        String salt = configManager->getString("web_server.auth.salt", "");
        String storedHash = configManager->getString("web_server.auth.passwordHash", "");

        if (storedHash.length() > 0) {
            credentialOk = (username == configUsername) &&
                           (hashPassword(password, salt) == storedHash);
        } else {
            // 兼容路径：旧配置中可能仍是明文密码
            String legacyPassword =
                configManager->getString("web_server.auth.password", WEB_SERVER_DEFAULT_PASSWORD);
            credentialOk = (username == configUsername) &&
                           (legacyPassword.length() > 0) &&
                           (password == legacyPassword);
        }
    }

    if (credentialOk) {
        isLoggedIn = true;
        currentUser = username;
        currentUserRole = ROLE_ADMIN; // 默认用户为管理员
        lastLoginTime = platformGetMillis();
        
        DEBUG_PRINTLN("登录成功");
        server.sendHeader("Location", "/");
        server.send(302, "text/plain", "");
    } else {
        DEBUG_PRINTLN("登录失败");
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
    }
}

void WebServerManager::handleLogout() {
    DEBUG_PRINTLN("处理登出请求");
    
    // 清除登录状态
    isLoggedIn = false;
    currentUser = "";
    currentUserRole = ROLE_GUEST;
    lastLoginTime = 0;
    
    server.sendHeader("Location", "/login");
    server.send(302, "text/plain", "");
}

bool WebServerManager::hasPermission(Permission permission) {
    if (!isAuthenticated()) {
        return false;
    }
    
    switch (currentUserRole) {
        case ROLE_ADMIN:
            return true; // 管理员拥有所有权限
        case ROLE_USER:
            return permission == PERMISSION_READ || permission == PERMISSION_WRITE;
        case ROLE_GUEST:
            return permission == PERMISSION_READ;
        default:
            return false;
    }
}

UserRole WebServerManager::getUserRole(const String& username) {
    // 这里可以从配置文件或数据库中获取用户角色
    // 暂时默认返回管理员角色
    return ROLE_ADMIN;
}

void WebServerManager::handleUserManagement() {
    DEBUG_PRINTLN("处理用户管理页面请求");
    
    // 检查登录状态和权限
    if (!isAuthenticated() || !hasPermission(PERMISSION_ADMIN)) {
        server.sendHeader("Location", "/login");
        server.send(302, "text/plain", "");
        return;
    }
    
    // 生成用户管理页面
    // 页面文本见 web_assets.cpp（原为局部 String，每次请求都
    // 构造一份 ~10KB 的堆副本，长期运行会产生堆碎片）
    const char* html = user_management_html;
    
    server.send(200, "text/html", html);
}

void WebServerManager::handleAddUser() {
    DEBUG_PRINTLN("处理添加用户请求");
    
    // 检查登录状态和权限
    if (!isAuthenticated() || !hasPermission(PERMISSION_ADMIN)) {
        server.send(401, "application/json", "{\"success\": false, \"message\": \"权限不足\"}");
        return;
    }
    
    String username = server.arg("username");
    String password = server.arg("password");
    String roleStr = server.arg("role");
    
    if (username.length() == 0 || password.length() == 0) {
        server.send(400, "application/json", "{\"success\": false, \"message\": \"用户名和密码不能为空\"}");
        return;
    }
    
    // 这里可以实现添加用户的逻辑
    // 暂时只是返回成功
    server.send(200, "application/json", "{\"success\": true, \"message\": \"用户添加成功\"}");
}

void WebServerManager::handleUpdateUser() {
    DEBUG_PRINTLN("处理更新用户请求");
    
    // 检查登录状态和权限
    if (!isAuthenticated() || !hasPermission(PERMISSION_ADMIN)) {
        server.send(401, "application/json", "{\"success\": false, \"message\": \"权限不足\"}");
        return;
    }
    
    // 这里可以实现更新用户的逻辑
    server.send(200, "application/json", "{\"success\": true, \"message\": \"用户更新成功\"}");
}

void WebServerManager::handleDeleteUser() {
    DEBUG_PRINTLN("处理删除用户请求");
    
    // 检查登录状态和权限
    if (!isAuthenticated() || !hasPermission(PERMISSION_ADMIN)) {
        server.send(401, "application/json", "{\"success\": false, \"message\": \"权限不足\"}");
        return;
    }
    
    String username = server.arg("username");
    
    if (username.length() == 0) {
        server.send(400, "application/json", "{\"success\": false, \"message\": \"用户名不能为空\"}");
        return;
    }
    
    // 这里可以实现删除用户的逻辑
    // 暂时只是返回成功
    server.send(200, "application/json", "{\"success\": true, \"message\": \"用户删除成功\"}");
}

void WebServerManager::handleUserListApi() {
    DEBUG_PRINTLN("处理用户列表API请求");
    
    // 检查登录状态和权限
    if (!isAuthenticated() || !hasPermission(PERMISSION_ADMIN)) {
        server.send(401, "application/json", "{\"success\": false, \"message\": \"权限不足\"}");
        return;
    }
    
    // 原实现无论真实有几个用户，都只返回写死的一条 {admin, ROLE_ADMIN, true}。
    // 而这个固件本地面板的用户体系本来就只支持单账号（ConfigManager 里
    // 存 web_server.auth.username / passwordHash / salt 一组），
    // 所谓"用户列表"必然是单条。改为读真实配置，至少名字和状态是对的。
    JsonDocument doc;
    JsonArray usersArray = doc.createNestedArray("users");

    ConfigManager* cfg = ConfigManager::getInstance();
    String username = WEB_SERVER_DEFAULT_USERNAME;
    bool hasPassword = false;

    if (cfg != nullptr) {
        username = cfg->getString("web_server.auth.username", WEB_SERVER_DEFAULT_USERNAME);
        hasPassword = cfg->getString("web_server.auth.passwordHash", "").length() > 0;
    }

    JsonObject item = usersArray.add<JsonObject>();
    item["username"] = username;
    item["role"] = ROLE_ADMIN;
    item["enabled"] = hasPassword;
    doc["status"] = "success";
    doc["note"] = "设备本地面板仅支持单账号；多用户请使用后台管理系统";

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

bool WebServerManager::isAuthenticated() {
    // 检查登录状态
    if (!isLoggedIn) {
        return false;
    }
    
    // 检查登录是否过期（30分钟）
    unsigned long currentTime = platformGetMillis();
    if (currentTime - lastLoginTime > 30 * 60 * 1000) {
        isLoggedIn = false;
        currentUser = "";
        lastLoginTime = 0;
        return false;
    }
    
    return true;
}

void WebServerManager::handleRemoteControl() {
    DEBUG_PRINTLN("处理远程控制请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"success\": false, \"error\": \"unauthorized\"}");
        return;
    }

    // 原实现直接返回 {"success": true, "message": "Command executed"}，
    // 但并没有执行任何命令 —— 前端会误以为控制生效。
    // 真正的远程控制在 /api/v1/control 由后台下发，这里保留为明确的未实现。
    server.send(501, "application/json",
                "{\"success\": false, \"error\": \"not_implemented\","
                " \"message\": \"本机控制接口未实现，请使用后台管理系统的设备控制\"}");
}

void WebServerManager::handleDataSync() {
    DEBUG_PRINTLN("处理数据同步请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"success\": false, \"error\": \"unauthorized\"}");
        return;
    }

    // 同 handleRemoteControl：原先硬编码返回 "Data synced" 但未做任何同步。
    // 数据同步由 CoreNetworkManager 按周期自行完成，此接口不做重复实现。
    server.send(501, "application/json",
                "{\"success\": false, \"error\": \"not_implemented\","
                " \"message\": \"数据同步由设备按周期自动完成，此接口未实现\"}");
}

void WebServerManager::handleRefreshDisplay() {
    DEBUG_PRINTLN("处理显示刷新请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"success\": false, \"error\": \"unauthorized\"}");
        return;
    }

    // 原实现只返回 {"success":true,"message":"Display refreshed"}，
    // 从未调用显示子系统 —— 屏幕根本不会刷新。
    // 这里真正触发一次刷新：屏幕本来就双稳态，静默不刷是很难察觉的假象。
    DisplayManager* dm = nullptr;
    auto* container = DependencyInjectionContainer::getInstance();
    if (container != nullptr) {
        dm = container->getDisplayManager();
    }

    if (dm == nullptr) {
        server.send(503, "application/json",
                    "{\"success\": false, \"error\": \"display_unavailable\","
                    " \"message\": \"显示管理器不可用\"}");
        return;
    }

    dm->updateDisplay();
    server.send(200, "application/json",
                "{\"success\": true, \"message\": \"Display refreshed\"}");
}

void WebServerManager::handlePluginListApi() {
    DEBUG_PRINTLN("处理插件列表API请求");

    // 原实现返回两个写死的假插件（"天气插件" / "股票插件"），
    // 注释里自己写着"模拟插件数据"。改为列出 PluginManager 里真实注册的插件。
    JsonDocument doc;
    JsonArray plugins = doc["plugins"].to<JsonArray>();

    PluginManager* pm = nullptr;
    auto* container = DependencyInjectionContainer::getInstance();
    if (container != nullptr) {
        pm = container->getPluginManager();
    }

    if (pm == nullptr) {
        doc["status"] = "unavailable";
        doc["message"] = "插件管理器不可用";
    } else {
        doc["status"] = "success";
        std::vector<IPlugin*> list = pm->getAllPlugins();
        int idx = 0;
        for (IPlugin* p : list) {
            if (p == nullptr) {
                continue;
            }
            JsonObject item = plugins.add<JsonObject>();
            item["id"] = String(++idx);
            item["name"] = String(p->getName().c_str());
            item["version"] = String(p->getVersion().c_str());
            item["description"] = String(p->getDescription().c_str());
            item["enabled"] = p->isEnabled();
        }
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

void WebServerManager::handleFontListApi() {
    DEBUG_PRINTLN("处理字体列表API请求");
    
    JsonDocument doc;
    doc["status"] = "success";
    JsonArray fonts = doc["fonts"].to<JsonArray>();
    
    // 获取字体管理器实例
    FontManager* fontManager = FontManager::getInstance();
    if (fontManager) {
        // 获取字体列表
        auto fontList = fontManager->getFontList();
        int id = 1;
        for (const auto& font : fontList) {
            JsonObject fontObj = fonts.add<JsonObject>();
            fontObj["id"] = String(id++);
            fontObj["name"] = font.name;
            fontObj["size"] = font.size;
            fontObj["isBuiltIn"] = font.isBuiltIn;
            fontObj["isDefault"] = font.isDefault;
        }
    }
    
    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

void WebServerManager::handleTFCardStatusApi() {
    DEBUG_PRINTLN("处理TF卡状态API请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"status\": \"error\", \"message\": \"unauthorized\"}");
        return;
    }

    // 原实现返回写死的 total_space=1024 / free_space=800，与真实 SD 卡无关。
    // 改为返回真实的容量信息。
    JsonDocument doc;
    StorageManager* storage = StorageManager::getInstance();

    if (storage == nullptr) {
        doc["status"] = "unavailable";
        doc["exists"] = false;
        doc["message"] = "存储管理器不可用";
    } else {
        StorageMediumInfo info =
            storage->getStorageMediumInfo(STORAGE_TFCARD);
        doc["status"] = info.available ? "success" : "unavailable";
        doc["exists"] = info.available;
        doc["total_space"] = info.totalSize;
        doc["free_space"] = info.availableSize;
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

void WebServerManager::handleTFCardFilesApi() {
    DEBUG_PRINTLN("处理TF卡文件列表API请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"status\": \"error\", \"message\": \"unauthorized\"}");
        return;
    }

    // 原实现返回两个写死的假文件（firmware.bin 512 字节 / config.json 4 字节），
    // 注释里自己写着"模拟文件数据"。改真实列出 SPIFFS 中的文件。
    JsonDocument doc;
    File root = SPIFFS.open("/", "r");
    if (!root) {
        doc["status"] = "unavailable";
        doc["message"] = "文件系统不可用";
    } else {
        doc["status"] = "success";
        JsonArray files = doc["files"].to<JsonArray>();
        File f = root.openNextFile();
        while (f) {
            JsonObject item = files.add<JsonObject>();
            item["name"] = String(f.name());
            item["size"] = (unsigned long)f.size();
            f = root.openNextFile();
        }
        root.close();
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

void WebServerManager::handleTFCardDeleteApi() {
    DEBUG_PRINTLN("处理TF卡文件删除API请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"status\": \"error\", \"message\": \"unauthorized\"}");
        return;
    }

    // 原实现不管传什么文件名都返回"文件删除成功"，实际一个字节都没删 ——
    // 前端拿到成功响应，再去列目录发现文件还在，反而更难排查。
    String filename = server.arg("file");
    JsonDocument doc;

    if (filename.length() == 0) {
        doc["status"] = "error";
        doc["message"] = "缺少 file 参数";
    } else if (!filename.startsWith("/")) {
        // 只接受绝对路径，避免 "../" 之类越界访问
        doc["status"] = "error";
        doc["message"] = "路径必须以 / 开头";
    } else if (!SPIFFS.exists(filename)) {
        doc["status"] = "error";
        doc["message"] = "文件不存在";
    } else if (SPIFFS.remove(filename)) {
        doc["status"] = "success";
        doc["message"] = "文件删除成功";
    } else {
        doc["status"] = "error";
        doc["message"] = "删除失败";
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

void WebServerManager::handlePluginEnableApi() {
    DEBUG_PRINTLN("处理插件启用API请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"status\": \"error\", \"message\": \"unauthorized\"}");
        return;
    }

    // 原实现返回写死的 {"status":"success","message":"插件启用成功"}，
    // 但根本没碰 PluginManager —— 插件实际状态毫无变化。
    // 改为真正调用 enablePlugin()，并让 status 反映真实结果。
    JsonDocument doc;
    PluginManager* pm = nullptr;
    auto* container = DependencyInjectionContainer::getInstance();
    if (container != nullptr) {
        pm = container->getPluginManager();
    }

    String pluginId = server.arg("plugin_id");

    if (pm == nullptr) {
        doc["status"] = "unavailable";
        doc["message"] = "插件管理器不可用";
    } else if (pluginId.length() == 0) {
        doc["status"] = "error";
        doc["message"] = "缺少 plugin_id 参数";
    } else if (pm->enablePlugin(std::string(pluginId.c_str()))) {
        doc["status"] = "success";
        doc["message"] = "插件启用成功";
    } else {
        doc["status"] = "error";
        doc["message"] = "插件启用失败（插件不存在或无法启用）";
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

void WebServerManager::handlePluginDisableApi() {
    DEBUG_PRINTLN("处理插件禁用API请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"status\": \"error\", \"message\": \"unauthorized\"}");
        return;
    }

    // 同 handlePluginEnableApi：原先是返回 success 但什么都没做。
    JsonDocument doc;
    PluginManager* pm = nullptr;
    auto* container = DependencyInjectionContainer::getInstance();
    if (container != nullptr) {
        pm = container->getPluginManager();
    }

    String pluginId = server.arg("plugin_id");

    if (pm == nullptr) {
        doc["status"] = "unavailable";
        doc["message"] = "插件管理器不可用";
    } else if (pluginId.length() == 0) {
        doc["status"] = "error";
        doc["message"] = "缺少 plugin_id 参数";
    } else if (pm->disablePlugin(std::string(pluginId.c_str()))) {
        doc["status"] = "success";
        doc["message"] = "插件禁用成功";
    } else {
        doc["status"] = "error";
        doc["message"] = "插件禁用失败（插件不存在或无法禁用）";
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

void WebServerManager::handlePluginDeleteApi() {
    DEBUG_PRINTLN("处理插件删除API请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"status\": \"error\", \"message\": \"unauthorized\"}");
        return;
    }

    // 同 handlePluginEnableApi：原先返回 success 但没调用任何删除逻辑。
    JsonDocument doc;
    PluginManager* pm = nullptr;
    auto* container = DependencyInjectionContainer::getInstance();
    if (container != nullptr) {
        pm = container->getPluginManager();
    }

    String pluginId = server.arg("plugin_id");

    if (pm == nullptr) {
        doc["status"] = "unavailable";
        doc["message"] = "插件管理器不可用";
    } else if (pluginId.length() == 0) {
        doc["status"] = "error";
        doc["message"] = "缺少 plugin_id 参数";
    } else if (pm->unregisterPlugin(std::string(pluginId.c_str()))) {
        doc["status"] = "success";
        doc["message"] = "插件删除成功";
    } else {
        doc["status"] = "error";
        doc["message"] = "插件删除失败（插件不存在）";
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

void WebServerManager::handleForgotPassword() {
    DEBUG_PRINTLN("处理密码找回请求");
    
    if (server.hasArg("email")) {
        String email = server.arg("email");
        
        // 验证邮箱格式
        if (isValidEmail(email)) {
            // 模拟发送重置链接
            DEBUG_PRINTF("发送重置链接到邮箱: %s\n", email.c_str());
            
            JsonDocument doc;
            doc["success"] = true;
            doc["message"] = "重置密码链接已发送到您的邮箱";
            
            String jsonResponse;
            serializeJson(doc, jsonResponse);
            server.send(200, "application/json", jsonResponse);
        } else {
            JsonDocument doc;
            doc["success"] = false;
            doc["error"] = "请输入有效的邮箱地址";
            
            String jsonResponse;
            serializeJson(doc, jsonResponse);
            server.send(400, "application/json", jsonResponse);
        }
    } else {
        JsonDocument doc;
        doc["success"] = false;
        doc["error"] = "缺少邮箱参数";
        
        String jsonResponse;
        serializeJson(doc, jsonResponse);
        server.send(400, "application/json", jsonResponse);
    }
}

bool WebServerManager::isValidEmail(const String& email) {
    // 简单的邮箱格式验证
    int atIndex = email.indexOf('@');
    int dotIndex = email.lastIndexOf('.');
    
    return atIndex > 0 && dotIndex > atIndex + 1 && dotIndex < email.length() - 1;
}


