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



// ---- hashPassword (from web_server.cpp) ----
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

// ---- ensureInitialCredentials (from web_server.cpp) ----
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

// ---- handleLogin (from web_server.cpp) ----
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

// ---- handleLogout (from web_server.cpp) ----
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

// ---- hasPermission (from web_server.cpp) ----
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

// ---- getUserRole (from web_server.cpp) ----
UserRole WebServerManager::getUserRole(const String& username) {
    // 这里可以从配置文件或数据库中获取用户角色
    // 暂时默认返回管理员角色
    return ROLE_ADMIN;
}

// ---- handleUserManagement (from web_server.cpp) ----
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

// ---- handleAddUser (from web_server.cpp) ----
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

// ---- handleUpdateUser (from web_server.cpp) ----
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

// ---- handleDeleteUser (from web_server.cpp) ----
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

// ---- handleUserListApi (from web_server.cpp) ----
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

// ---- isAuthenticated (from web_server.cpp) ----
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

// ---- handleForgotPassword (from web_server.cpp) ----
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

// ---- isValidEmail (from web_server.cpp) ----
bool WebServerManager::isValidEmail(const String& email) {
    // 简单的邮箱格式验证
    int atIndex = email.indexOf('@');
    int dotIndex = email.lastIndexOf('.');
    
    return atIndex > 0 && dotIndex > atIndex + 1 && dotIndex < email.length() - 1;
}

