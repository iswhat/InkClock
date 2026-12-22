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
static CoreSystem* getCoreSystem() {
  return CoreSystem::getInstance();
}

// 完整的HTML内容


WebServerManager::WebServerManager(int port) : server(port), port(port), initialized(false), isLoggedIn(false), currentUser(""), currentUserRole(ROLE_GUEST), lastLoginTime(0) {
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
    server.on("/api/firmware/check", HTTP_GET, std::bind(&WebServerManager::handleFirmwareCheck, this));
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

    // 原实现把上传的文件收进 std::vector 后并不保存，只是调了一下
    // reloadAllPlugins() 就跳转 "success=update"。
    // 同 handleAddPlugin：ESP32/ESP8266 无法运行期加载本机代码，
    // 插件只能编译期用 REGISTER_PLUGIN 注册，在线更新插件代码不可行。
    server.sendHeader("Location", "/plugins?error=unsupported");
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

    // 插件为编译期注册（REGISTER_PLUGIN），运行期没有可删除的插件实体；
    // 原实现调用 unregisterPlugin() 会把编译进固件的插件从注册表里抹掉，
    // 重启后又会回来，属于误导性行为。明确回 unsupported。
    server.sendHeader("Location", "/plugins?error=unsupported");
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



























