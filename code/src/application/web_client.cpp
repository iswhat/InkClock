#include "web_client.h"
#if defined(ESP32)
#include "../coresystem/arduino_compat_fs.h"
#elif defined(ESP8266)
#include <FS.h>
#include <LittleFS.h>
#endif
#include <ArduinoJson.h>
#if defined(ESP32)
#include <WiFi.h>
#elif defined(ESP8266)
#include <ESP8266WiFi.h>
#endif
#include "application/wifi_manager.h"
#include "application/message_manager.h"
#include "application/api_manager.h"
#include "coresystem/dependency_injection.h"
#include "coresystem/config_manager.h"


// WebServer配置
#define DEVICE_ID_FILE "/device_id.txt"

/**
 * @brief 构造统一的后台请求头（含 API 鉴权）
 *
 * 后台的 ApiAuthMiddleware 要求所有非公开接口携带 X-API-Key，
 * 缺失会直接返回 401。
 */
static String buildAuthHeaders() {
  String headers = "Content-Type: application/json";
  String key = API_KEY;
  key.trim();
  if (key.length() > 0) {
    headers += "\nX-API-Key: " + key;
  }
  return headers;
}

/**
 * @brief 规范化后台基础 URL（去掉尾部斜杠）
 */
static String normalizeBaseUrl(const String& base) {
  String url = base;
  url.trim();
  while (url.endsWith("/")) {
    url.remove(url.length() - 1);
  }
  return url;
}

WebClient::WebClient() {
  deviceId = "";
  lastRegisterAttempt = 0;
  lastMessageFetch = 0;
  // 从配置文件中获取Web服务器URL
  webServerUrls[0] = String(WEB_SERVER_URL); // 主URL
  webServerUrls[1] = String(WEB_SERVER_URL_BACKUP); // 备用URL
  webServerUrls[2] = String(WEB_SERVER_URL_SECONDARY_BACKUP); // 次备用URL
  apiKey = API_KEY;
  currentWebServerIndex = 0;
}

WebClient::~WebClient() {
  // 清理资源
}

void WebClient::init() {
  DEBUG_PRINTLN("初始化Web客户端...");
  
  // 初始化文件系统（如果未初始化）
  #if defined(ESP32)
  if (!SPIFFS.begin(false)) {
    DEBUG_PRINTLN("SPIFFS初始化失败");
    return;
  }
  #elif defined(ESP8266)
  if (!LittleFS.begin()) {
    DEBUG_PRINTLN("LittleFS初始化失败");
    return;
  }
  #endif
  
  // 读取设备ID
  deviceId = readDeviceId();
  if (deviceId.length() > 0) {
    DEBUG_PRINT("已读取设备ID: ");
    DEBUG_PRINTLN(deviceId);
  } else {
    DEBUG_PRINTLN("未找到设备ID，将进行注册");
  }
  
  // TLS 策略：配置了 api.tls_ca_cert（PEM 根证书）则使用它；
  // 否则 api.tls_verify（默认 true）开启时使用内置根证书；显式 false 才跳过校验。
  #if PLATFORM_ESP32 || PLATFORM_ESP8266
  String caCert = CONFIG_GET_STRING("api.tls_ca_cert", "");
  bool tlsVerify = CONFIG_GET_BOOL("api.tls_verify", true);
  bool verifying = tlsSetup.apply(client, caCert, tlsVerify);
  if (verifying) {
    DEBUG_PRINTLN(strcmp(tlsSetup.source(), "config") == 0
                      ? "WebClient TLS: 使用配置的根证书校验服务器"
                      : "WebClient TLS: 使用内置根证书校验服务器");
  } else if (strcmp(tlsSetup.source(), "no-ca") == 0) {
    DEBUG_PRINTLN("WebClient TLS: ESP8266 未内置根证书，请配置 api.tls_ca_cert 后启用证书校验");
  } else {
    DEBUG_PRINTLN("WebClient TLS: 未启用证书校验（api.tls_verify=false 或根证书初始化失败）");
  }
  #endif
  
  DEBUG_PRINTLN("Web客户端初始化完成");
}

void WebClient::loop() {
  // 检查WiFi连接
  WiFiManager* wifiManager = DependencyInjectionContainer::getInstance()->getWiFiManager();
  if (wifiManager == nullptr || !wifiManager->isConnected()) {
    return;
  }
  
  // 设备注册
  if (!isRegistered() && millis() - lastRegisterAttempt > 60000) {
    lastRegisterAttempt = millis();
    registerDevice();
  }
  
  // 定期获取消息
  if (isRegistered() && millis() - lastMessageFetch > 30000) {
    lastMessageFetch = millis();
    fetchMessages();
  }
}

bool WebClient::registerDevice() {
  DEBUG_PRINTLN("注册设备...");
  
  // 构建设备信息
  String deviceInfo = getDeviceInfo();
  
  // 尝试所有可用的Web服务器URL
  for (int i = 0; i < 3; i++) {
    String base = normalizeBaseUrl(webServerUrls[i]);
    if (base.length() == 0) {
      continue;
    }

    // 后台标准路由：POST /api/device
    String url = base + "/api/device";

    DEBUG_PRINT("尝试使用Web服务器: ");
    DEBUG_PRINTLN(url);

    // 使用API管理器发送POST请求
    ApiRequest req;
    req.url = url;
    req.method = "POST";
    req.headers = buildAuthHeaders();
    req.body = deviceInfo;
    req.timeout = 10000;
    req.type = API_TYPE_CUSTOM;
    req.cacheTime = 0;
    APIManager* apiManager = DependencyInjectionContainer::getInstance()->getAPIManager();
    if (apiManager == nullptr) {
      return false;
    }
    ApiResponse apiResponse = apiManager->sendRequest(req);

    // 检查请求结果
    if (apiResponse.status == API_STATUS_SUCCESS) {
      // 解析响应
      JsonDocument doc;
      if (parseJsonResponse(apiResponse.response, doc)) {
        JsonObject data = doc["data"].is<JsonObject>() ? doc["data"].as<JsonObject>() : doc.as<JsonObject>();
        String gotId = data["device_id"].is<String>() ? data["device_id"].as<String>() : "";
        if (gotId.length() == 0) {
          gotId = data["id"].is<String>() ? data["id"].as<String>() : "";
        }

        if (gotId.length() > 0) {
          deviceId = gotId;
          saveDeviceId(deviceId);
          DEBUG_PRINT("设备注册成功，ID: ");
          DEBUG_PRINTLN(deviceId);
          currentWebServerIndex = i;
          return true;
        }
      }

      DEBUG_PRINTLN("设备注册响应无法解析");
    } else {
      DEBUG_PRINTLN("设备注册失败: " + apiResponse.error);
    }
  }
  
  DEBUG_PRINTLN("所有Web服务器设备注册均失败");
  return false;
}

bool WebClient::fetchMessages() {
  DEBUG_PRINTLN("获取消息...");
  
  // 尝试所有可用的Web服务器URL
  for (int i = 0; i < 3; i++) {
    String base = normalizeBaseUrl(webServerUrls[i]);
    if (base.length() == 0) {
      continue;
    }

    // 后台标准路由：GET /api/message/{deviceId}/unread
    String url = base + "/api/message/" + deviceId + "/unread";

    DEBUG_PRINT("尝试使用Web服务器: ");
    DEBUG_PRINTLN(url);

    ApiRequest req;
    req.url = url;
    req.method = "GET";
    req.headers = buildAuthHeaders();
    req.timeout = 15000;
    req.type = API_TYPE_CUSTOM;
    req.cacheTime = 0;   // 消息必须实时，不能走缓存
    APIManager* apiManager = DependencyInjectionContainer::getInstance()->getAPIManager();
    if (apiManager == nullptr) {
      return false;
    }
    ApiResponse apiResponse = apiManager->sendRequest(req);

    // 检查请求结果
    if (apiResponse.status == API_STATUS_SUCCESS) {
      JsonDocument doc;
      if (parseJsonResponse(apiResponse.response, doc)) {
        JsonArray messages;
        if (doc["data"].is<JsonArray>()) {
          messages = doc["data"].as<JsonArray>();
        } else if (doc["messages"].is<JsonArray>()) {
          messages = doc["messages"].as<JsonArray>();
        }

        if (!messages.isNull() && messages.size() > 0) {
          processMessages(messages);
        }

        currentWebServerIndex = i;
        DEBUG_PRINTLN("获取消息成功");
        return true;
      }
    }

    DEBUG_PRINTLN("获取消息失败: " + apiResponse.error);
  }
  
  DEBUG_PRINTLN("所有Web服务器获取消息均失败");
  return false;
}

bool WebClient::sendMessage(String content, String type) {
  // 构建消息内容
  JsonDocument doc;
  doc["device_id"] = deviceId;
  doc["content"] = content;
  doc["type"] = type;
  
  String messageJson;
  serializeJson(doc, messageJson);
  
  // 尝试所有可用的Web服务器URL
  for (int i = 0; i < 3; i++) {
    String base = normalizeBaseUrl(webServerUrls[i]);
    if (base.length() == 0) {
      continue;
    }

    // 后台标准路由：POST /api/message
    String url = base + "/api/message";

    DEBUG_PRINT("尝试使用Web服务器: ");
    DEBUG_PRINTLN(url);

    ApiRequest req;
    req.url = url;
    req.method = "POST";
    req.headers = buildAuthHeaders();
    req.body = messageJson;
    req.timeout = 10000;
    req.type = API_TYPE_CUSTOM;
    req.cacheTime = 0;
    APIManager* apiManager = DependencyInjectionContainer::getInstance()->getAPIManager();
    if (apiManager == nullptr) {
      return false;
    }
    ApiResponse apiResponse = apiManager->sendRequest(req);

    // 检查请求结果
    if (apiResponse.status == API_STATUS_SUCCESS) {
      JsonDocument respDoc;
      if (parseJsonResponse(apiResponse.response, respDoc)) {
        bool ok = respDoc["success"].is<bool>() ? respDoc["success"].as<bool>() : true;
        if (ok) {
          DEBUG_PRINTLN("消息发送成功");
          currentWebServerIndex = i;
          return true;
        }
      }

      DEBUG_PRINTLN("消息发送失败");
    }
  }
  
  DEBUG_PRINTLN("所有Web服务器消息发送均失败");
  return false;
}

String WebClient::getDeviceInfo() {
  JsonDocument doc;
  
  // 设备信息
  doc["mac_address"] = WiFi.macAddress();
  WiFiManager* wifiManager = DependencyInjectionContainer::getInstance()->getWiFiManager();
  doc["ip_address"] = wifiManager != nullptr ? wifiManager->getIPAddress() : String("");
  
  // 硬件型号
  #if CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_C3_DEFAULT
    doc["model"] = "ESP32-C3-Default";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_S3_DEFAULT
    doc["model"] = "ESP32-S3-Default";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_C6_DEFAULT
    doc["model"] = "ESP32-C6-Default";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_C6_CUSTOM
    doc["model"] = "ESP32-C6-Custom";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_S2_DEFAULT
    doc["model"] = "ESP32-S2-Default";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_WROOM_32
    doc["model"] = "ESP32-WROOM-32";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_S3_PRO
    doc["model"] = "ESP32-S3-Pro";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_C3_SUPERMINI
    doc["model"] = "ESP32-C3-Supermini";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_PRO_S3
    doc["model"] = "ESP32-Pro-S3";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_S3_WROOM_1
    doc["model"] = "ESP32-S3-WROOM-1";
  #else
    doc["model"] = "Unknown";
  #endif
  
  doc["firmware_version"] = String(INKCLOCK_FIRMWARE_VERSION);
  
  String json;
  serializeJson(doc, json);
  return json;
}

String WebClient::readDeviceId() {
  #if defined(ESP32)
  if (!SPIFFS.exists(DEVICE_ID_FILE)) {
    return "";
  }
  
  File file = SPIFFS.open(DEVICE_ID_FILE, "r");
  #elif defined(ESP8266)
  if (!LittleFS.exists(DEVICE_ID_FILE)) {
    return "";
  }
  
  File file = LittleFS.open(DEVICE_ID_FILE, "r");
  #endif
  
  if (!file) {
    return "";
  }
  
  String id = file.readString();
  file.close();
  id.trim();
  return id;
}

void WebClient::saveDeviceId(String id) {
  #if defined(ESP32)
  File file = SPIFFS.open(DEVICE_ID_FILE, "w");
  #elif defined(ESP8266)
  File file = LittleFS.open(DEVICE_ID_FILE, "w");
  #endif
  
  if (file) {
    file.print(id);
    file.close();
    DEBUG_PRINT("设备ID已保存: ");
    DEBUG_PRINTLN(id);
  } else {
    DEBUG_PRINTLN("无法保存设备ID");
  }
}

bool WebClient::parseJsonResponse(String response, JsonDocument& doc) {
  // 找到JSON响应开始位置
  int jsonStart = response.indexOf('{');
  if (jsonStart == -1) {
    DEBUG_PRINTLN("响应中未找到JSON");
    return false;
  }
  
  // 提取JSON部分
  String json = response.substring(jsonStart);
  
  // 解析JSON
  DeserializationError error = deserializeJson(doc, json);
  if (error) {
    DEBUG_PRINT("JSON解析失败: ");
    DEBUG_PRINTLN(error.c_str());
    return false;
  }
  
  return true;
}

void WebClient::processMessages(JsonArray messages) {
  DEBUG_PRINT("处理消息，共 ");
  DEBUG_PRINT(messages.size());
  DEBUG_PRINTLN(" 条");
  
  for (JsonObject message : messages) {
    String sender = message["sender"].as<String>();
    String content = message["content"].as<String>();
    String type = message["type"].as<String>();
    
    // 添加到消息管理器
    MessageManager* messageManager = DependencyInjectionContainer::getInstance()->getMessageManager();
    if (messageManager != nullptr) {
      messageManager->addMessage(sender, content,
        type == "image" ? MESSAGE_IMAGE : (type == "audio" ? MESSAGE_AUDIO : MESSAGE_TEXT));
    }
  }
}