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



// ---- handleSensorData (from web_server.cpp) ----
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

// ---- handleApi (from web_server.cpp) ----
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

// ---- getIPAddress (from web_server.cpp) ----
String WebServerManager::getIPAddress() {
    return WiFi.localIP().toString();
}

// ---- generateQRCodeURL (from web_server.cpp) ----
String WebServerManager::generateQRCodeURL() {
    String url = "http://" + getIPAddress() + ":8080";
    return "https://api.qrserver.com/v1/create-qr-code/?size=200x200&data=" + url;
}

// ---- handleMessagePush (from web_server.cpp) ----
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

// ---- handleDeviceStatus (from web_server.cpp) ----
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
    doc["system"]["version"] = String(INKCLOCK_FIRMWARE_VERSION);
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

// ---- handleMessageGet (from web_server.cpp) ----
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

// ---- handleMessageDelete (from web_server.cpp) ----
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

// ---- handleMessageMarkRead (from web_server.cpp) ----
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

// ---- handleWiFiConfig (from web_server.cpp) ----
void WebServerManager::handleWiFiConfig() {
    DEBUG_PRINTLN("处理WiFi配置页面请求");
    server.send(200, "text/html", wifi_config_html);
}

// ---- handleUpdateWiFiConfig (from web_server.cpp) ----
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

// ---- handleWiFiStatus (from web_server.cpp) ----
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

// ---- handleStockListApi (from web_server.cpp) ----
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

// ---- handleStockAddApi (from web_server.cpp) ----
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

// ---- handleStockDeleteApi (from web_server.cpp) ----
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

// ---- handleFontSetDefaultApi (from web_server.cpp) ----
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

// ---- handleFontDeleteApi (from web_server.cpp) ----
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

// ---- sendJsonResponse (from web_server.cpp) ----
void WebServerManager::sendJsonResponse(const String& json, int statusCode) {
    server.send(statusCode, "application/json", json);
}

// ---- handleFirmwareUpdate (from web_server.cpp) ----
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

// ---- handleFirmwareCheck (from web_server.cpp) ----
void WebServerManager::handleFirmwareCheck() {
    DEBUG_PRINTLN("处理固件检查更新请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json", "{\"success\": false, \"message\": \"Unauthorized\"}");
        return;
    }

    auto firmwareManager = DependencyInjectionContainer::getInstance()->getFirmwareManager();
    if (!firmwareManager) {
        server.send(500, "application/json", "{\"success\": false, \"message\": \"Firmware manager not available\"}");
        return;
    }

    bool ok = firmwareManager->checkForUpdate();

    JsonDocument doc;
    doc["success"] = ok;
    doc["current_version"] = firmwareManager->getCurrentVersion();
    doc["latest_version"] = firmwareManager->getLatestVersion();
    doc["update_available"] = firmwareManager->isUpdateAvailable();
    String out;
    serializeJson(doc, out);
    server.send(ok ? 200 : 502, "application/json", out);
}

// ---- handleFirmwareStatus (from web_server.cpp) ----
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

// ---- handleFirmwareRollback (from web_server.cpp) ----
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

// ---- handleUploadFont (from web_server.cpp) ----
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

// ---- handleFactoryReset (from web_server.cpp) ----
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

// ---- handleRemoteControl (from web_server.cpp) ----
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

// ---- handleDataSync (from web_server.cpp) ----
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

// ---- handleRefreshDisplay (from web_server.cpp) ----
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

// ---- handlePluginListApi (from web_server.cpp) ----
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

// ---- handleFontListApi (from web_server.cpp) ----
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

// ---- handleTFCardStatusApi (from web_server.cpp) ----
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

// ---- handleTFCardFilesApi (from web_server.cpp) ----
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

// ---- handleTFCardDeleteApi (from web_server.cpp) ----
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

// ---- handlePluginEnableApi (from web_server.cpp) ----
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

// ---- handlePluginDisableApi (from web_server.cpp) ----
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

// ---- handlePluginDeleteApi (from web_server.cpp) ----
void WebServerManager::handlePluginDeleteApi() {
    DEBUG_PRINTLN("处理插件删除API请求");

    if (!isAuthenticated()) {
        server.send(401, "application/json",
                    "{\"status\": \"error\", \"message\": \"unauthorized\"}");
        return;
    }

    // 插件为编译期注册（REGISTER_PLUGIN），固件里不存在可删除的插件实体；
    // 原实现调用 unregisterPlugin() 只是把注册表里的名字抹掉，重启即恢复，属误导。
    // 与 handleDeletePlugin 保持一致：明确返回 unsupported。
    JsonDocument doc;
    doc["status"] = "unsupported";
    doc["message"] = "插件为编译期注册，运行期不支持删除";

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
}

