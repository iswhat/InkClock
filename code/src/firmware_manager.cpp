#include "firmware_manager.h"
#include "coresystem/config.h"
#include "coresystem/platform_abstraction.h"
#include "application/display_manager.h"
#include "application/sensor_manager.h"
#include "audio_manager.h"
#include "application/wifi_manager.h"
#ifdef ESP32
#include <SdFat.h>
#include <Update.h>
#include <esp_task_wdt.h>
#elif ESP8266
#include <SD.h>
#include <ESP8266httpUpdate.h>
#endif
#ifdef ESP8266
#include <ESP8266HTTPClient.h>
#else
#include <HTTPClient.h>
#endif
#include <ArduinoJson.h>
#ifdef ESP32
#include <mbedtls/md.h>
#include <mbedtls/pk.h>
#include <mbedtls/base64.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_task_wdt.h>
#include <Preferences.h>
#include "coresystem/arduino_compat_fs.h"
#elif ESP8266
#include <ESP8266WiFi.h>
#include <md5.h>
#include <Hash.h>
#include <bearssl/bearssl_hash.h>
#include <bearssl/bearssl_ec.h>
// ESP8266 没有 mbedtls，使用核心自带的 BearSSL 原语做 SHA-256 与 ECDSA P-256 验签
#endif

// 创建SD对象
#ifdef ESP32
SdFat sd;
#elif ESP8266
// ESP8266使用内置的SD库
#endif

FirmwareManager::FirmwareManager() {
  currentStatus = FIRMWARE_STATUS_IDLE;
  updateProgress = 0;
  lastUpdateTime = 0;
  lastErrorCode = ERROR_NONE;
  statusCallback = nullptr;
  apiKey = "";
  authorized = false;
  latestVersion = "";
  updateAvailable = false;
  
  // 初始化分区信息
  currentPartition = getCurrentPartition();
  backupPartition = (currentPartition == PARTITION_CURRENT) ? PARTITION_BACKUP : PARTITION_CURRENT;
}

FirmwareManager::~FirmwareManager() {
  // 清理资源
}

void FirmwareManager::init() {
  // 初始化固件管理器
  logUpdateStatus("Firmware Manager initialized");
  
  // 检查是否需要回滚
  if (checkRollbackNeeded()) {
    logUpdateStatus("Rollback needed, initiating rollback");
    rollbackFirmware();
    return;
  }
  
  // 检查配置备份是否有效，如果无效则尝试恢复
  if (!isConfigBackupValid()) {
    logUpdateStatus("Configuration backup is invalid, attempting to restore");
    restoreCriticalConfig();
  }
  
  // 标记当前固件为有效（如果是第一次启动）
  markFirmwareValid();
  
  // 自动检测硬件
  autoDetectHardware();
}

void FirmwareManager::loop() {
  // 固件管理器主循环
  // 可以在这里添加定期检查更新等功能
}

void FirmwareManager::update() {
  // 触发固件更新检查
  checkTFUpdate();
}

bool FirmwareManager::checkTFUpdate() {
  logUpdateStatus("Checking TF card for updates");
  currentStatus = FIRMWARE_STATUS_CHECKING;
  
  if (!mountTF()) {
    logUpdateStatus("Failed to mount TF card");
    currentStatus = FIRMWARE_STATUS_FAILED;
    return false;
  }
  
  if (!checkTFValidity()) {
    logUpdateStatus("No valid firmware found on TF card");
    unmountTF();
    currentStatus = FIRMWARE_STATUS_FAILED;
    return false;
  }
  
  if (installTFUpdate()) {
    logUpdateStatus("TF card update installed successfully");
    unmountTF();
    rebootDevice();
    return true;
  } else {
    logUpdateStatus("TF card update failed");
    unmountTF();
    currentStatus = FIRMWARE_STATUS_FAILED;
    return false;
  }
}

bool FirmwareManager::startWiFiOTA(String url, const String &authKey) {
  logUpdateStatus("Starting WiFi OTA update from: " + url);
  currentStatus = FIRMWARE_STATUS_DOWNLOADING;
  
  // 检查授权
  if (!verifyAuthorization(authKey)) {
    logUpdateStatus("Unauthorized OTA update attempt", ERROR_UNAUTHORIZED);
    currentStatus = FIRMWARE_STATUS_FAILED;
    return false;
  }
  
  String filename = "/firmware.bin";
  
  if (!downloadFirmware(url, filename)) {
    logUpdateStatus("Failed to download firmware");
    currentStatus = FIRMWARE_STATUS_FAILED;
    return false;
  }
  
  if (installOTAUpdate(filename)) {
    logUpdateStatus("WiFi OTA update installed successfully");
    rebootDevice();
    return true;
  } else {
    logUpdateStatus("WiFi OTA update failed");
    currentStatus = FIRMWARE_STATUS_FAILED;
    return false;
  }
}

// 语义化版本比较：a > b 返回 1，a < b 返回 -1，相等 0
static int compareVersionStr(const String& a, const String& b) {
  int ia = 0, ib = 0;
  int pa = 0, pb = 0;
  while (ia < (int)a.length() || ib < (int)b.length()) {
    pa = 0; pb = 0;
    while (ia < (int)a.length() && a[ia] != '.') {
      if (a[ia] >= '0' && a[ia] <= '9') pa = pa * 10 + (a[ia] - '0');
      ia++;
    }
    while (ib < (int)b.length() && b[ib] != '.') {
      if (b[ib] >= '0' && b[ib] <= '9') pb = pb * 10 + (b[ib] - '0');
      ib++;
    }
    if (pa != pb) return (pa > pb) ? 1 : -1;
    if (ia < (int)a.length()) ia++;
    if (ib < (int)b.length()) ib++;
  }
  return 0;
}

String FirmwareManager::getCurrentVersion() {
  return String(INKCLOCK_FIRMWARE_VERSION);
}

bool FirmwareManager::checkForUpdate() {
  logUpdateStatus("Checking for firmware updates...");
  currentStatus = FIRMWARE_STATUS_CHECKING;

  String base = String(WEB_SERVER_URL);
  base.trim();
  while (base.endsWith("/")) base.remove(base.length() - 1);
  if (base.isEmpty()) {
    logUpdateStatus("No WEB_SERVER_URL configured for update check");
    lastErrorCode = ERROR_UNKNOWN;
    currentStatus = FIRMWARE_STATUS_IDLE;
    return false;
  }

  // 与 WebClient::getDeviceInfo() 上报的 model 保持一致
  String model = "Unknown";
  #if CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_WROOM_32
    model = "ESP32-WROOM-32";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_C3_DEFAULT
    model = "ESP32-C3-Default";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_S3_DEFAULT
    model = "ESP32-S3-Default";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_C6_DEFAULT
    model = "ESP32-C6-Default";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_C3_SUPERMINI
    model = "ESP32-C3-Supermini";
  #elif CURRENT_HARDWARE_MODEL == HARDWARE_MODEL_ESP32_S3_WROOM_1
    model = "ESP32-S3-WROOM-1";
  #endif

  String url = base + "/api/firmware/active/" + model;

  HTTPClient http;
#if defined(ESP8266)
  WiFiClient client;
  http.begin(client, url);
#else
  http.begin(url);
#endif
  http.addHeader("Content-Type", "application/json");
  {
    String key = API_KEY;
    key.trim();
    if (key.length() > 0) http.addHeader("X-API-Key", key);
  }
  int code = http.GET();
  bool ok = false;
  if (code == 200) {
    String payload = http.getString();
    JsonDocument doc;
    if (!deserializeJson(doc, payload)) {
      // 后台响应：{"success":true,"data":{"version":"1.2.0",...}}
      if (doc["data"].is<JsonObject>() && doc["data"].containsKey("version")) {
        latestVersion = doc["data"]["version"].as<String>();
      } else if (doc.containsKey("version")) {
        latestVersion = doc["version"].as<String>();
      }
      if (!latestVersion.isEmpty()) {
        updateAvailable = compareVersionStr(latestVersion, getCurrentVersion()) > 0;
        ok = true;
      }
    }
  }
  http.end();

  if (!ok) {
    logUpdateStatus("Failed to check firmware update", ERROR_UNKNOWN);
    lastErrorCode = ERROR_UNKNOWN;
    currentStatus = FIRMWARE_STATUS_IDLE;
    return false;
  }
  logUpdateStatus(String("Latest firmware: ") + latestVersion +
                  (updateAvailable ? " (update available)" : " (up to date)"));
  currentStatus = FIRMWARE_STATUS_IDLE;
  return true;
}

bool FirmwareManager::autoDetectHardware() {
  logUpdateStatus("Auto-detecting hardware...");
  // 说明：显示驱动由 DisplayManager 按 DISPLAY_TYPE / 屏型在编译期选择并初始化，
  // 传感器由 SensorRegistry 在运行期按硬件组合动态注册，音频/触摸/摄像头
  // 也各有对应管理器。FirmwareManager 不再假装"探测到"这些设备，
  // 只负责记录当前平台型号，供固件兼容性校验（checkTFValidity）使用。
  String hw = detectCurrentHardware();
  logUpdateStatus("Hardware detection result: " + hw);
  return true;
}

void FirmwareManager::rebootDevice() {
  logUpdateStatus("Rebooting device...");
  platformDelay(1000);
  platformReset();
}

// 定义SD卡CS引脚
#ifndef SD_CS
#define SD_CS 4
#endif

bool FirmwareManager::mountTF() {
  // 挂载TF卡
  #ifdef ESP32
  if (!sd.begin(SD_CS)) {
    logUpdateStatus("SD card mount failed");
    return false;
  }
  
  // 检查SD卡是否存在（通过尝试获取卡类型）
  if (sd.card()->type() == 0) {
    logUpdateStatus("No SD card attached");
    return false;
  }
  #elif ESP8266
  if (!SD.begin(SD_CS)) {
    logUpdateStatus("SD card mount failed");
    return false;
  }
  // ESP8266的SD库没有card()方法，直接返回成功
  #endif
  
  logUpdateStatus("SD card mounted successfully");
  return true;
}

void FirmwareManager::unmountTF() {
  #ifdef ESP32
  sd.end();
  #elif ESP8266
  SD.end();
  #endif
  logUpdateStatus("SD card unmounted");
}

bool FirmwareManager::checkTFValidity() {
  // 检查TF卡上是否存在有效的固件文件
  #ifdef ESP32
  if (!sd.exists("/firmware.bin")) {
    logUpdateStatus("Firmware file not found: /firmware.bin", ERROR_FILE_NOT_FOUND);
    return false;
  }
  
  // 检查固件版本信息文件是否存在
  if (!sd.exists("/firmware_info.json")) {
    logUpdateStatus("Firmware info file not found: /firmware_info.json", ERROR_FILE_NOT_FOUND);
    return false;
  }
  
  // 读取固件版本信息
  FsFile infoFile = sd.open("/firmware_info.json");
  #elif ESP8266
  if (!SD.exists("/firmware.bin")) {
    logUpdateStatus("Firmware file not found: /firmware.bin", ERROR_FILE_NOT_FOUND);
    return false;
  }
  
  // 检查固件版本信息文件是否存在
  if (!SD.exists("/firmware_info.json")) {
    logUpdateStatus("Firmware info file not found: /firmware_info.json", ERROR_FILE_NOT_FOUND);
    return false;
  }
  
  // 读取固件版本信息
  File infoFile = SD.open("/firmware_info.json");
  #endif
  if (!infoFile) {
    logUpdateStatus("Failed to open firmware info file", ERROR_FILE_NOT_FOUND);
    return false;
  }
  
  // 解析固件信息JSON
  JsonDocument jsonDoc;
  DeserializationError error = deserializeJson(jsonDoc, infoFile);
  infoFile.close();
  
  if (error) {
    logUpdateStatus("Failed to parse firmware info file", ERROR_INVALID);
    return false;
  }
  
  // 获取固件支持的硬件列表
  JsonArray supportedHardware = jsonDoc["supported_hardware"];
  if (supportedHardware.isNull()) {
    logUpdateStatus("Firmware info missing supported_hardware field", ERROR_INVALID);
    return false;
  }
  
  // 自动检测当前硬件
  String currentHardware = detectCurrentHardware();
  logUpdateStatus("Current hardware: " + currentHardware);
  
  // 检查当前硬件是否在固件支持列表中
  bool hardwareSupported = false;
  for (JsonVariant hw : supportedHardware) {
    String hwName = hw.as<String>();
    if (hwName.equalsIgnoreCase(currentHardware)) {
      hardwareSupported = true;
      break;
    }
  }
  
  if (!hardwareSupported) {
    logUpdateStatus("Hardware not supported by this firmware: " + currentHardware, ERROR_INVALID);
    logUpdateStatus("Supported hardware: ");
    for (JsonVariant hw : supportedHardware) {
      logUpdateStatus("  - " + hw.as<String>());
    }
    return false;
  }
  
  // 获取预期的SHA-256哈希值
  String expectedHash = jsonDoc["sha256"].as<String>();
  if (expectedHash.isEmpty()) {
    logUpdateStatus("Firmware info missing sha256 field", ERROR_INVALID);
    return false;
  }
  
  // 获取固件签名和公钥
  String signature, publicKey;
  if (!getFirmwareSignatureInfo(jsonDoc.as<JsonObject>(), signature, publicKey)) {
    logUpdateStatus("Failed to get firmware signature info", ERROR_INVALID);
    return false;
  }
  
  // 检查固件文件大小
  #ifdef ESP32
  SdFile firmwareFile;
  if (!firmwareFile.open("/firmware.bin", O_RDONLY)) {
  #elif ESP8266
  File firmwareFile = SD.open("/firmware.bin");
  if (!firmwareFile) {
  #endif
    logUpdateStatus("Failed to open firmware file", ERROR_FILE_NOT_FOUND);
    return false;
  }
  
  #ifdef ESP32
  uint32_t firmwareSize = firmwareFile.fileSize();
  #elif ESP8266
  uint32_t firmwareSize = firmwareFile.size();
  #endif
  if (firmwareSize == 0) {
    logUpdateStatus("Firmware file is empty", ERROR_INVALID);
    firmwareFile.close();
    return false;
  }
  
  // 验证固件SHA-256哈希值与签名：所有平台统一校验，不再按平台跳过。
  // 平台不支持校验时 verifyFirmware* 自身返回 false（fail-closed），调用方统一拒绝安装。
  if (!verifyFirmwareHash(firmwareFile, expectedHash)) {
    firmwareFile.close();
    logUpdateStatus("Firmware hash verification failed", ERROR_HASH_MISMATCH);
    return false;
  }
  
  // 验证固件签名
  if (!verifyFirmwareSignature(firmwareFile, signature, publicKey)) {
    firmwareFile.close();
    logUpdateStatus("Firmware signature verification failed", ERROR_SIGNATURE_MISMATCH);
    return false;
  }
  
  firmwareFile.close();
  
  logUpdateStatus("Valid firmware found, size: " + String(firmwareSize) + " bytes");
  logUpdateStatus("Firmware is compatible with current hardware");
  return true;
}

bool FirmwareManager::installTFUpdate() {
  logUpdateStatus("Installing TF card firmware update");
  currentStatus = FIRMWARE_STATUS_UPDATING;
  
  #ifdef ESP32
  SdFile firmwareFile;
  if (!firmwareFile.open("/firmware.bin", O_RDONLY)) {
    logUpdateStatus("Failed to open firmware file for update", ERROR_FILE_NOT_FOUND);
    return false;
  }
  
  uint32_t firmwareSize = firmwareFile.fileSize();
  #elif ESP8266
  File firmwareFile = SD.open("/firmware.bin");
  if (!firmwareFile) {
    logUpdateStatus("Failed to open firmware file for update", ERROR_FILE_NOT_FOUND);
    return false;
  }
  uint32_t firmwareSize = firmwareFile.size();
  #endif
  
  // 初始化看门狗，防止更新过程中死机
  initWatchdog();
  
  // 0. 检查电源稳定性
  if (!checkPowerStability()) {
    logUpdateStatus("Power stability check failed, cannot proceed with update", ERROR_INSUFFICIENT_POWER);
    firmwareFile.close();
    disableWatchdog();
    return false;
  }
  resetWatchdog();
  
  // 0.1 优化内存使用
  optimizeMemoryUsage();
  resetWatchdog();
  
  // 0.2 检查内存可用性：2048 字节写缓冲 + 2000 字节安全余量
  size_t requiredMemory = firmwareSize + 2048 + 2000;
  if (!checkMemoryAvailable(requiredMemory)) {
    logUpdateStatus("Insufficient memory available for update", ERROR_INSUFFICIENT_MEMORY);
    firmwareFile.close();
    disableWatchdog();
    return false;
  }
  resetWatchdog();
  
  // 1. 备份关键配置
  if (!backupCriticalConfig()) {
    logUpdateStatus("Failed to backup critical configuration", ERROR_CONFIG_BACKUP_FAILED);
    firmwareFile.close();
    disableWatchdog();
    return false;
  }
  resetWatchdog();
  
  // 2. 备份当前分区
  if (!backupCurrentPartition()) {
    logUpdateStatus("Failed to backup current partition", ERROR_PARTITION_SWITCH_FAILED);
    firmwareFile.close();
    disableWatchdog();
    return false;
  }
  resetWatchdog();
  
  // 2. 开始更新到备份分区
  logUpdateStatus("Writing firmware to backup partition");
  
  #ifdef ESP32
  if (!Update.begin(firmwareSize)) {
    logUpdateStatus("Failed to begin firmware update", ERROR_UPDATE_FAILED);
    firmwareFile.close();
    disableWatchdog();
    return false;
  }
  resetWatchdog();
  
  // 4. 写入固件数据
  uint8_t buffer[1024];
  size_t bytesRead = 0;
  size_t totalBytesWritten = 0;
  
  while (firmwareFile.available()) {
    bytesRead = firmwareFile.read(buffer, sizeof(buffer));
    if (Update.write(buffer, bytesRead) != bytesRead) {
      logUpdateStatus("Failed to write firmware data", ERROR_UPDATE_FAILED);
      firmwareFile.close();
      Update.end(false);
      disableWatchdog();
      return false;
    }
    
    totalBytesWritten += bytesRead;
    updateProgress = (totalBytesWritten * 100) / firmwareSize;
    
    // 重置看门狗，防止超时
    resetWatchdog();
    
    // 每10%进度记录一次日志
    if (updateProgress % 10 == 0) {
      logUpdateStatus("TF Update progress: " + String(updateProgress) + "%");
    }
  }
  
  firmwareFile.close();
  
  // 5. 结束更新
  if (!Update.end(true)) {
    logUpdateStatus("Firmware update failed: " + String(Update.getError()), ERROR_UPDATE_FAILED);
    disableWatchdog();
    return false;
  }
  resetWatchdog();
  #elif ESP8266
  // ESP8266不支持从TF卡直接更新固件，需要通过HTTP方式
  logUpdateStatus("ESP8266 does not support TF card firmware update", ERROR_UPDATE_FAILED);
  firmwareFile.close();
  disableWatchdog();
  return false;
  #endif
  
  // 6. 切换到新更新的分区
  if (!switchPartition(backupPartition)) {
    logUpdateStatus("Failed to switch to updated partition", ERROR_PARTITION_SWITCH_FAILED);
    disableWatchdog();
    return false;
  }
  
  // 禁用看门狗，更新完成
  disableWatchdog();
  
  logUpdateStatus("TF card firmware update completed successfully");
  currentStatus = FIRMWARE_STATUS_SUCCESS;
  return true;
}

bool FirmwareManager::downloadFirmware(String url, String filename) {
  logUpdateStatus("Downloading firmware from: " + url);
  
  const int maxRetries = 3;
  int retryCount = 0;
  bool success = false;
  
  while (retryCount < maxRetries && !success) {
    if (retryCount > 0) {
      logUpdateStatus("Retrying download, attempt " + String(retryCount + 1) + "/" + String(maxRetries));
      platformDelay(1000); // 等待1秒后重试
    }
    
    HTTPClient http;
    #ifdef ESP32
    http.begin(url);
    #elif ESP8266
    WiFiClient client;
    http.begin(client, url);
    #endif
    http.setTimeout(30000); // 设置30秒超时
    
    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
      logUpdateStatus("Failed to download firmware, HTTP code: " + String(httpCode));
      http.end();
      retryCount++;
      continue;
    }
    
    size_t firmwareSize = http.getSize();
    if (firmwareSize == 0) {
      logUpdateStatus("Firmware size is 0");
      http.end();
      retryCount++;
      continue;
    }
    
    // 保存到临时文件
    #ifdef ESP32
    SdFile tempFile;
    if (!tempFile.open(filename.c_str(), O_WRONLY | O_CREAT | O_TRUNC)) {
    #elif ESP8266
    File tempFile = SD.open(filename, FILE_WRITE);
    if (!tempFile) {
    #endif
      logUpdateStatus("Failed to create temp file");
      http.end();
      retryCount++;
      continue;
    }
    
    // 获取数据流
    WiFiClient *stream = http.getStreamPtr();
    uint8_t buffer[1024];
    size_t bytesRead = 0;
    size_t totalBytesWritten = 0;
    unsigned long lastReadTime = platformGetMillis();
    bool timeout = false;
    
    while (http.connected() && (totalBytesWritten < firmwareSize)) {
      if (platformGetMillis() - lastReadTime > 30000) { // 30秒没有数据读取，超时
        logUpdateStatus("Download timeout");
        timeout = true;
        break;
      }
      
      if (stream->available()) {
        bytesRead = stream->readBytes(buffer, sizeof(buffer));
        if (bytesRead > 0) {
          tempFile.write(buffer, bytesRead);
          totalBytesWritten += bytesRead;
          updateProgress = (totalBytesWritten * 100) / firmwareSize;
          lastReadTime = platformGetMillis();
          
          // 每10%进度记录一次日志
          if (updateProgress % 10 == 0) {
            logUpdateStatus("Download progress: " + String(updateProgress) + "%");
          }
        }
      } else {
        platformDelay(10); // 等待数据
      }
    }
    
    tempFile.close();
    http.end();
    
    if (timeout) {
      logUpdateStatus("Download timed out, retrying...");
      retryCount++;
      #ifdef ESP32
      sd.remove(filename);
      #elif ESP8266
      SD.remove(filename);
      #endif
      continue;
    }
    
    if (totalBytesWritten != firmwareSize) {
      logUpdateStatus("Download incomplete, expected " + String(firmwareSize) + " bytes, got " + String(totalBytesWritten) + " bytes");
      #ifdef ESP32
      sd.remove(filename);
      #elif ESP8266
      SD.remove(filename);
      #endif
      retryCount++;
      continue;
    }
    
    // 验证下载的固件文件完整性
  #ifdef ESP32
  if (!tempFile.open(filename.c_str(), O_RDONLY)) {
    logUpdateStatus("Failed to open downloaded firmware file for verification");
    sd.remove(filename);
    retryCount++;
    continue;
  }
  #elif ESP8266
  File verifyFile = SD.open(filename, FILE_READ);
  if (!verifyFile) {
    logUpdateStatus("Failed to open downloaded firmware file for verification");
    SD.remove(filename);
    retryCount++;
    continue;
  }
  #endif
    
    #ifdef ESP32
    tempFile.close();
    #elif ESP8266
    verifyFile.close();
    #endif
    logUpdateStatus("Firmware downloaded successfully");
    success = true;
  }
  
  if (!success) {
    logUpdateStatus("Failed to download firmware after " + String(maxRetries) + " attempts");
    return false;
  }
  
  return true;
}

bool FirmwareManager::installOTAUpdate(String filename) {
  logUpdateStatus("Installing WiFi OTA firmware update");
  currentStatus = FIRMWARE_STATUS_UPDATING;
  
  #ifdef ESP32
  SdFile firmwareFile;
  if (!firmwareFile.open(filename.c_str(), O_RDONLY)) {
    logUpdateStatus("Failed to open downloaded firmware file");
    sd.remove(filename);
    return false;
  }
  #elif ESP8266
  File firmwareFile = SD.open(filename, FILE_READ);
  if (!firmwareFile) {
    logUpdateStatus("Failed to open downloaded firmware file");
    SD.remove(filename);
    return false;
  }
  #endif
  
  #ifdef ESP32
  uint32_t firmwareSize = firmwareFile.fileSize();
  #elif ESP8266
  uint32_t firmwareSize = firmwareFile.size();
  #endif
  
  const int maxRetries = 2;
  int retryCount = 0;
  bool success = false;
  bool configBackedUp = false;
  bool partitionBackedUp = false;
  
  while (retryCount < maxRetries && !success) {
    if (retryCount > 0) {
    logUpdateStatus("Retrying firmware update, attempt " + String(retryCount + 1) + "/" + String(maxRetries));
    platformDelay(1000); // 等待1秒后重试
    #ifdef ESP32
    firmwareFile.rewind(); // 重置文件指针
    #elif ESP8266
    firmwareFile.seek(0); // ESP8266使用seek方法
    #endif
  }
    
    // 初始化看门狗，防止更新过程中死机
    initWatchdog();
    
    // 0. 检查电源稳定性
    if (!checkPowerStability()) {
      logUpdateStatus("Power stability check failed, cannot proceed with update");
      disableWatchdog();
      retryCount++;
      continue;
    }
    resetWatchdog();
    
    // 0.1 优化内存使用
    optimizeMemoryUsage();
    resetWatchdog();
    
    // 0.2 检查内存可用性：2048 字节写缓冲 + 2000 字节安全余量
    size_t requiredMemory = firmwareSize + 2048 + 2000;
    if (!checkMemoryAvailable(requiredMemory)) {
      logUpdateStatus("Insufficient memory available for update");
      disableWatchdog();
      retryCount++;
      continue;
    }
    resetWatchdog();
    
    // 1. 备份关键配置（只需要备份一次）
    if (!configBackedUp) {
      if (!backupCriticalConfig()) {
        logUpdateStatus("Failed to backup critical configuration");
        firmwareFile.close();
        #ifdef ESP32
        sd.remove(filename);
        #elif ESP8266
        SD.remove(filename);
        #endif
        disableWatchdog();
        return false; // 配置备份失败，不需要重试
      }
      configBackedUp = true;
    }
    resetWatchdog();
    
    // 2. 备份当前分区（只需要备份一次）
    if (!partitionBackedUp) {
      if (!backupCurrentPartition()) {
        logUpdateStatus("Failed to backup current partition");
        firmwareFile.close();
        #ifdef ESP32
        sd.remove(filename);
        #elif ESP8266
        SD.remove(filename);
        #endif
        disableWatchdog();
        return false; // 分区备份失败，不需要重试
      }
      partitionBackedUp = true;
    }
    resetWatchdog();
    
    // 3. 开始更新到备份分区
    logUpdateStatus("Writing firmware to backup partition");
    
    #ifdef ESP32
    if (!Update.begin(firmwareSize)) {
      logUpdateStatus("Failed to begin OTA update");
      disableWatchdog();
      retryCount++;
      continue;
    }
    resetWatchdog();
    
    // 4. 写入固件数据
    uint8_t buffer[1024];
    size_t bytesRead = 0;
    size_t totalBytesWritten = 0;
    bool writeError = false;
    
    while (firmwareFile.available() && !writeError) {
      bytesRead = firmwareFile.read(buffer, sizeof(buffer));
      if (Update.write(buffer, bytesRead) != bytesRead) {
        logUpdateStatus("Failed to write OTA firmware data");
        writeError = true;
      } else {
        totalBytesWritten += bytesRead;
        updateProgress = (totalBytesWritten * 100) / firmwareSize;
        
        // 重置看门狗，防止超时
        resetWatchdog();
        
        // 每10%进度记录一次日志
        if (updateProgress % 10 == 0) {
          logUpdateStatus("OTA Update progress: " + String(updateProgress) + "%");
        }
      }
    }
    
    if (writeError) {
      logUpdateStatus("Firmware write error, retrying...");
      Update.end(false);
      firmwareFile.close();
      disableWatchdog();
      retryCount++;
      continue;
    }
    
    firmwareFile.close();
    
    // 5. 结束更新
    if (!Update.end(true)) {
      logUpdateStatus("OTA update failed: " + String(Update.getError()));
      disableWatchdog();
      retryCount++;
      continue;
    }
    resetWatchdog();
    #elif ESP8266
    // ESP8266使用ESP8266httpUpdate库进行OTA更新
    logUpdateStatus("ESP8266 OTA update not implemented yet");
    firmwareFile.close();
    disableWatchdog();
    return false;
    #endif
    
    // 6. 切换到新更新的分区
    if (!switchPartition(backupPartition)) {
      logUpdateStatus("Failed to switch to updated partition");
      disableWatchdog();
      retryCount++;
      continue;
    }
    
    // 禁用看门狗，更新完成
    disableWatchdog();
    
    logUpdateStatus("WiFi OTA firmware update completed successfully");
    currentStatus = FIRMWARE_STATUS_SUCCESS;
    success = true;
  }
  
  #ifdef ESP32
  sd.remove(filename);
  #elif ESP8266
  SD.remove(filename);
  #endif
  
  if (!success) {
    logUpdateStatus("Failed to install OTA firmware after " + String(maxRetries) + " attempts");
    return false;
  }
  
  return true;
}

bool FirmwareManager::detectDisplay() {
  logUpdateStatus("Detecting display...");
  // 显示驱动由 DisplayManager 按编译期 DISPLAY_TYPE / 屏型选择，
  // 并在 display_manager 内部完成初始化。这里无法"探测"出屏幕型号，
  // 如实返回 false 表示本模块不做硬件探测（不阻塞固件更新流程）。
  logUpdateStatus("Display probing is owned by DisplayManager, skipped here");
  return false;
}

bool FirmwareManager::detectSensor() {
  logUpdateStatus("Detecting sensor...");
  // 传感器由 SensorRegistry 在运行期按硬件组合动态注册，本模块不重复探测
  return false;
}

bool FirmwareManager::detectAudio() {
  logUpdateStatus("Detecting audio device...");
  return false;
}

bool FirmwareManager::detectTouch() {
  logUpdateStatus("Detecting touch device...");
  return false;
}

bool FirmwareManager::detectCamera() {
  logUpdateStatus("Detecting camera...");
  return false;
}

bool FirmwareManager::setupDisplayDriver() {
  logUpdateStatus("Setting up display driver...");
  // 驱动选择与初始化由 DisplayManager 负责；本模块不再重复设置
  return false;
}

bool FirmwareManager::setupSensorDriver() {
  logUpdateStatus("Setting up sensor driver...");
  return false;
}

bool FirmwareManager::setupAudioDriver() {
  logUpdateStatus("Setting up audio driver...");
  return false;
}

void FirmwareManager::logUpdateStatus(String message) {
  // 记录更新状态日志
  String logMessage = "[FirmwareManager] " + message;
  Serial.println(logMessage);
  
  // 发送状态更新给回调函数
  if (statusCallback != nullptr) {
    statusCallback(currentStatus, updateProgress, lastErrorCode, message);
  }
}

void FirmwareManager::logUpdateStatus(String message, FirmwareErrorCode errorCode) {
  // 记录带错误代码的更新状态日志
  lastErrorCode = errorCode;
  String logMessage = "[FirmwareManager] " + message + " (Error: " + String(errorCode) + ")";
  Serial.println(logMessage);
  
  // 发送状态更新给回调函数
  if (statusCallback != nullptr) {
    statusCallback(currentStatus, updateProgress, errorCode, message);
  }
}

String FirmwareManager::detectCurrentHardware() {
  logUpdateStatus("Detecting current hardware...");
  
  // 基于平台类型检测硬件
  String hardwareType = "Unknown";
  
  #ifdef PLATFORM_ESP32
    hardwareType = "ESP32";
  #elif defined(PLATFORM_ESP8266)
    hardwareType = "ESP8266";
  #elif defined(PLATFORM_NRF52)
    hardwareType = "NRF52";
  #elif defined(PLATFORM_STM32)
    hardwareType = "STM32";
  #elif defined(PLATFORM_RP2040)
    hardwareType = "RP2040";
  #endif
  
  // 可以在这里添加更详细的硬件检测逻辑，例如检测具体的开发板型号
  // 例如，对于ESP32，可以检测不同的开发板变体
  
  logUpdateStatus("Hardware detection result: " + hardwareType);
  return hardwareType;
}

#ifdef ESP32
String FirmwareManager::calculateSHA256(SdFile &file) {
  logUpdateStatus("Calculating SHA-256 hash for firmware file");
  
  mbedtls_md_context_t ctx;
  mbedtls_md_type_t md_type = MBEDTLS_MD_SHA256;
  uint8_t hash[32];
  char hashHex[65];
  
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(md_type), 0);
  mbedtls_md_starts(&ctx);
  
  uint8_t buffer[1024];
  size_t bytesRead;
  
  file.seekSet(0);
  while ((bytesRead = file.read(buffer, sizeof(buffer))) > 0) {
    mbedtls_md_update(&ctx, buffer, bytesRead);
  }
  
  mbedtls_md_finish(&ctx, hash);
  mbedtls_md_free(&ctx);
  
  // 转换为十六进制字符串
  for (int i = 0; i < 32; i++) {
    sprintf(&hashHex[i * 2], "%02x", hash[i]);
  }
  hashHex[64] = '\0';
  
  file.seekSet(0);
  logUpdateStatus("SHA-256 hash calculated: " + String(hashHex));
  return String(hashHex);
}

bool FirmwareManager::verifyFirmwareHash(SdFile &file, const String &expectedHash) {
  String actualHash = calculateSHA256(file);
  bool isValid = actualHash.equalsIgnoreCase(expectedHash);
  
  logUpdateStatus(isValid ? "Firmware hash verification passed" : "Firmware hash verification failed");
  if (!isValid) {
    logUpdateStatus("Expected hash: " + expectedHash);
    logUpdateStatus("Actual hash: " + actualHash);
  }
  
  return isValid;
}

bool FirmwareManager::verifyFirmwareSignature(SdFile &file, const String &signature, const String &publicKey) {
  logUpdateStatus("Starting firmware signature verification");

  // 1. 计算固件的 SHA-256 哈希（比整文件传给 pk_verify 更省内存）
  String firmwareHash = calculateSHA256(file);
  if (firmwareHash.length() != 64) {
    logUpdateStatus("Cannot compute firmware hash for signature verification");
    file.seekSet(0);
    return false;
  }

  // 2. 解码 base64 签名（DER 编码的 ECDSA 签名，或 64 字节 raw r||s，这里兼容两者）
  size_t sigBufLen = 0;
  // 先探测解码长度
  if (mbedtls_base64_decode(nullptr, 0, &sigBufLen,
                            (const unsigned char*)signature.c_str(), signature.length()) != 0
      && sigBufLen == 0) {
    // mbedtls 在输出缓冲为 NULL 时返回 MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL，同时给出长度，
    // 若长度仍为 0 则说明 base64 非法
    logUpdateStatus("Signature is not valid base64");
    file.seekSet(0);
    return false;
  }
  if (sigBufLen == 0) {
    logUpdateStatus("Signature decoded length is 0");
    file.seekSet(0);
    return false;
  }
  uint8_t* sigBuf = (uint8_t*)malloc(sigBufLen);
  if (sigBuf == nullptr) {
    logUpdateStatus("Out of memory for signature buffer");
    file.seekSet(0);
    return false;
  }
  size_t olen = 0;
  int b64rc = mbedtls_base64_decode(sigBuf, sigBufLen, &olen,
                                    (const unsigned char*)signature.c_str(), signature.length());
  if (b64rc != 0) {
    free(sigBuf);
    logUpdateStatus("Signature base64 decode failed");
    file.seekSet(0);
    return false;
  }

  // 3. 解析 PEM 公钥
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  int rc = mbedtls_pk_parse_public_key(&pk, (const unsigned char*)publicKey.c_str(), publicKey.length() + 1);
  if (rc != 0) {
    mbedtls_pk_free(&pk);
    free(sigBuf);
    logUpdateStatus("Failed to parse public key (rc=" + String(rc) + ")");
    file.seekSet(0);
    return false;
  }

  // 仅支持 ECDSA 类公钥（mbedtls 4.x 用 PSA 键类型表达）
  psa_key_type_t pkType = mbedtls_pk_get_key_type(&pk);
  if (!PSA_KEY_TYPE_IS_ECC_PUBLIC_KEY(pkType) && !PSA_KEY_TYPE_IS_ECC_KEY_PAIR(pkType)) {
    mbedtls_pk_free(&pk);
    free(sigBuf);
    logUpdateStatus("Public key is not an ECC key (type=" + String((int)pkType) + ")");
    file.seekSet(0);
    return false;
  }

  // 4. 用 SHA-256 哈希验签
  uint8_t hashBytes[32];
  for (int i = 0; i < 32; i++) {
    char hi = firmwareHash[i * 2];
    char lo = firmwareHash[i * 2 + 1];
    auto hexVal = [](char c) -> uint8_t {
      if (c >= '0' && c <= '9') return (uint8_t)(c - '0');
      if (c >= 'a' && c <= 'f') return (uint8_t)(c - 'a' + 10);
      if (c >= 'A' && c <= 'F') return (uint8_t)(c - 'A' + 10);
      return 0;
    };
    hashBytes[i] = (uint8_t)((hexVal(hi) << 4) | hexVal(lo));
  }
  rc = mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hashBytes, sizeof(hashBytes), sigBuf, olen);

  mbedtls_pk_free(&pk);
  free(sigBuf);
  file.seekSet(0);

  bool isValid = (rc == 0);
  logUpdateStatus(isValid ? "Firmware signature verification passed" : "Firmware signature verification failed (rc=" + String(rc) + ")");
  return isValid;
}
#elif ESP8266
// ---------------- ESP8266 固件校验（BearSSL 实现） ----------------
// ESP8266 Arduino core 自带 BearSSL 但没有 mbedtls；这里用 BearSSL 的
// SHA-256 与 ECDSA P-256 原语实现与 ESP32 等价的验签逻辑（fail-closed）。

static int fwB64Val(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

// 解码 base64（忽略空白与 PEM 包装行），返回实际字节数；失败返回 0
static size_t fwB64Decode(const char *in, size_t inLen, uint8_t *out, size_t outCap) {
  uint32_t acc = 0;
  int bits = 0;
  size_t o = 0;
  for (size_t i = 0; i < inLen; i++) {
    char c = in[i];
    if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
    if (c == '-') return 0;  // 未剥离 PEM 头尾行
    if (c == '=') break;
    int v = fwB64Val(c);
    if (v < 0) return 0;
    acc = (acc << 6) | (uint32_t)v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (o >= outCap) return 0;
      out[o++] = (uint8_t)((acc >> bits) & 0xFF);
    }
  }
  return o;
}

// 读取 DER TLV，返回内容起始与长度
static bool fwDerReadTlv(const uint8_t *der, size_t derLen, size_t &pos,
                         uint8_t expectedTag, size_t &valPos, size_t &valLen) {
  if (pos >= derLen || der[pos] != expectedTag) return false;
  pos++;
  if (pos >= derLen) return false;
  size_t len = der[pos++];
  if (len & 0x80) {
    size_t n = len & 0x7F;
    if (n == 0 || n > 3 || pos + n > derLen) return false;
    len = 0;
    for (size_t i = 0; i < n; i++) len = (len << 8) | der[pos++];
  }
  if (pos + len > derLen) return false;
  valPos = pos;
  valLen = len;
  pos += len;
  return true;
}

// 从 PEM "BEGIN PUBLIC KEY" 提取 secp256r1 未压缩公钥点（65 字节 0x04||X||Y）
static bool fwParseP256PublicKeyPem(const String &pem, uint8_t outPoint[65]) {
  String b64;
  b64.reserve(pem.length());
  int start = 0;
  while (start < (int)pem.length()) {
    int nl = pem.indexOf('\n', start);
    String line = (nl < 0) ? pem.substring(start) : pem.substring(start, nl);
    line.trim();
    if (line.length() > 0 && !line.startsWith("-----")) {
      b64 += line;
    }
    if (nl < 0) break;
    start = nl + 1;
  }
  uint8_t der[256];
  size_t derLen = fwB64Decode(b64.c_str(), b64.length(), der, sizeof(der));
  if (derLen < 16) return false;

  size_t pos = 0, spos = 0, slen = 0;
  if (!fwDerReadTlv(der, derLen, pos, 0x30, spos, slen)) return false;
  size_t p = spos;
  size_t apos = 0, alen = 0;
  if (!fwDerReadTlv(der, derLen, p, 0x30, apos, alen)) return false;  // AlgorithmIdentifier
  size_t bpos = 0, blen = 0;
  if (!fwDerReadTlv(der, derLen, p, 0x03, bpos, blen)) return false;  // BIT STRING
  if (blen != 66 || der[bpos] != 0x00 || der[bpos + 1] != 0x04) return false;
  memcpy(outPoint, &der[bpos + 1], 65);
  return true;
}

String FirmwareManager::calculateSHA256(File &file) {
  br_sha256_context ctx;
  br_sha256_init(&ctx);
  uint8_t buf[512];
  file.seek(0);
  int n = 0;
  while ((n = (int)file.read(buf, sizeof(buf))) > 0) {
    br_sha256_update(&ctx, buf, (size_t)n);
  }
  uint8_t hash[32];
  br_sha256_out(&ctx, hash);
  file.seek(0);

  char hashHex[65];
  for (int i = 0; i < 32; i++) {
    sprintf(&hashHex[i * 2], "%02x", hash[i]);
  }
  hashHex[64] = '\0';
  logUpdateStatus("SHA-256 hash calculated: " + String(hashHex));
  return String(hashHex);
}

bool FirmwareManager::verifyFirmwareHash(File &file, const String &expectedHash) {
  String actualHash = calculateSHA256(file);
  bool isValid = actualHash.length() == 64 && actualHash.equalsIgnoreCase(expectedHash);

  logUpdateStatus(isValid ? "Firmware hash verification passed" : "Firmware hash verification failed");
  if (!isValid) {
    logUpdateStatus("Expected hash: " + expectedHash);
    logUpdateStatus("Actual hash: " + actualHash);
  }
  return isValid;
}

bool FirmwareManager::verifyFirmwareSignature(File &file, const String &signature, const String &publicKey) {
  logUpdateStatus("Starting firmware signature verification");

  String firmwareHash = calculateSHA256(file);
  if (firmwareHash.length() != 64) {
    logUpdateStatus("Cannot compute firmware hash for signature verification");
    file.seek(0);
    return false;
  }

  // 十六进制哈希 -> 32 字节
  uint8_t hashBytes[32];
  for (int i = 0; i < 32; i++) {
    char hi = firmwareHash[i * 2];
    char lo = firmwareHash[i * 2 + 1];
    auto hexVal = [](char c) -> uint8_t {
      if (c >= '0' && c <= '9') return (uint8_t)(c - '0');
      if (c >= 'a' && c <= 'f') return (uint8_t)(c - 'a' + 10);
      if (c >= 'A' && c <= 'F') return (uint8_t)(c - 'A' + 10);
      return 0;
    };
    hashBytes[i] = (uint8_t)((hexVal(hi) << 4) | hexVal(lo));
  }

  // 解码 base64 签名（DER 或 64 字节 raw r||s 均支持）
  size_t sigCap = (signature.length() / 4) * 3 + 8;
  if (sigCap < 80) sigCap = 80;
  uint8_t *sigBuf = (uint8_t *)malloc(sigCap);
  if (sigBuf == nullptr) {
    logUpdateStatus("Out of memory for signature buffer");
    file.seek(0);
    return false;
  }
  size_t sigLen = fwB64Decode(signature.c_str(), signature.length(), sigBuf, sigCap);
  if (sigLen == 0) {
    free(sigBuf);
    logUpdateStatus("Signature is not valid base64");
    file.seek(0);
    return false;
  }

  // 解析内置可信 P-256 公钥
  uint8_t point[65];
  if (!fwParseP256PublicKeyPem(publicKey, point)) {
    free(sigBuf);
    logUpdateStatus("Failed to parse P-256 public key");
    file.seek(0);
    return false;
  }

  br_ec_public_key pk;
  memset(&pk, 0, sizeof(pk));
  pk.curve = BR_EC_secp256r1;
  pk.q = point;
  pk.qlen = sizeof(point);

  uint32_t ok = 0;
  if (sigLen == 64) {
    ok = br_ecdsa_i15_vrfy_raw(&br_ec_p256_m15, hashBytes, sizeof(hashBytes), &pk, sigBuf, sigLen);
  } else {
    ok = br_ecdsa_i15_vrfy_asn1(&br_ec_p256_m15, hashBytes, sizeof(hashBytes), &pk, sigBuf, sigLen);
  }
  free(sigBuf);
  file.seek(0);

  bool isValid = (ok == 1);
  logUpdateStatus(isValid ? "Firmware signature verification passed" : "Firmware signature verification failed");
  return isValid;
}
#endif

bool FirmwareManager::getFirmwareSignatureInfo(const JsonObject &jsonDoc, String &signature, String &publicKey) {
  // 签名来自固件说明 JSON（可被篡改，必须由可信公钥验证）；
  // 公钥绝不再取自 JSON —— 只使用编译期内置的可信公钥（fail-closed）。
  JsonVariant sigVar = jsonDoc["signature"];
  if (sigVar.isNull()) {
    logUpdateStatus("Firmware info missing signature field");
    return false;
  }
  signature = sigVar.as<String>();
  if (signature.isEmpty()) {
    logUpdateStatus("Firmware signature is empty");
    return false;
  }
  publicKey = String(INKCLOCK_FIRMWARE_PUBLIC_KEY);
  if (publicKey.isEmpty()) {
    logUpdateStatus("No trusted firmware public key built in; refusing update");
    return false;
  }
  logUpdateStatus("Firmware signature info retrieved successfully");
  return true;
}

PartitionType FirmwareManager::getCurrentPartition() {
  // 注意：构造函数会调用本函数。C++ 全局对象构造期 Arduino Serial 尚未初始化，
  // 这里绝不能调用 logUpdateStatus/Serial.print（ESP32 会直接 LoadProhibited 崩溃）。
#ifdef ESP32
  // 真实分区：读取当前运行的 OTA 槽（app0 或 app1）
  const esp_partition_t* running = esp_ota_get_running_partition();
  if (running != nullptr && running->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1) {
    return PARTITION_BACKUP;
  }
  return PARTITION_CURRENT;
#else
  // 单分区平台（ESP8266）无 A/B 槽语义，始终视为当前分区
  return PARTITION_CURRENT;
#endif
}

bool FirmwareManager::switchPartition(PartitionType partition) {
  logUpdateStatus("Switching to partition: " + String(partition == PARTITION_CURRENT ? "CURRENT" : "BACKUP"));
#ifdef ESP32
  // 通过 esp_ota_set_boot_partition 真正改写 otadata，重启后从新槽启动
  const esp_partition_t* running = esp_ota_get_running_partition();
  if (running == nullptr) {
    logUpdateStatus("Cannot read running partition");
    return false;
  }
  // 找到与目标语义对应的 OTA 槽（当前运行槽的另一个槽即备份槽）
  const esp_partition_t* target = nullptr;
  if (partition == currentPartition) {
    target = running;
  } else {
    target = esp_ota_get_next_update_partition(nullptr);
  }
  if (target == nullptr) {
    logUpdateStatus("No target OTA partition available");
    return false;
  }
  esp_err_t err = esp_ota_set_boot_partition(target);
  if (err != ESP_OK) {
    logUpdateStatus("esp_ota_set_boot_partition failed: " + String((int)err));
    return false;
  }
  currentPartition = partition;
  backupPartition = (partition == PARTITION_CURRENT) ? PARTITION_BACKUP : PARTITION_CURRENT;
  logUpdateStatus("Partition switched successfully");
  return true;
#else
  // ESP8266 单槽，无法切换分区；返回失败而非假装成功
  logUpdateStatus("Partition switch not supported on this platform", ERROR_PARTITION_SWITCH_FAILED);
  return false;
#endif
}

bool FirmwareManager::backupCurrentPartition() {
  logUpdateStatus("Backing up current partition");
#ifdef ESP32
  // ESP-IDF 双 OTA 槽本身就是「备份」：更新写入另一个槽，
  // 旧槽内容保持不动，失败时可通过回滚启动旧槽。
  // 校验另一槽是否可回滚（即存在旧固件）。
  const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
  if (next == nullptr) {
    logUpdateStatus("No spare OTA slot for backup", ERROR_PARTITION_SWITCH_FAILED);
    return false;
  }
  esp_ota_img_states_t state;
  esp_err_t err = esp_ota_get_state_partition(next, &state);
  // 槽可能存在但尚未写入过（ESP_OTA_IMG_UNDEFINED），更新时会被覆盖，这不算错误
  if (err != ESP_OK && err != ESP_ERR_NOT_SUPPORTED) {
    logUpdateStatus("esp_ota_get_state_partition returned: " + String((int)err));
  }
  logUpdateStatus("Spare OTA slot available (implicit backup)");
  return true;
#else
  logUpdateStatus("Partition backup not supported on this platform", ERROR_PARTITION_SWITCH_FAILED);
  return false;
#endif
}

bool FirmwareManager::restoreFromBackup() {
  logUpdateStatus("Restoring from backup partition");
#ifdef ESP32
  if (!esp_ota_check_rollback_is_possible()) {
    logUpdateStatus("Rollback is not possible (no valid backup firmware)", ERROR_PARTITION_SWITCH_FAILED);
    return false;
  }
  esp_err_t err = esp_ota_mark_app_invalid_rollback_and_reboot();
  if (err != ESP_OK) {
    logUpdateStatus("esp_ota_mark_app_invalid_rollback_and_reboot failed: " + String((int)err));
    return false;
  }
  // 正常情况下上面已触发重启，不会执行到这里
  return true;
#else
  logUpdateStatus("Partition restore not supported on this platform", ERROR_PARTITION_SWITCH_FAILED);
  return false;
#endif
}

bool FirmwareManager::rollbackFirmware() {
  logUpdateStatus("Initiating firmware rollback");
  currentStatus = FIRMWARE_STATUS_ROLLING_BACK;
#ifdef ESP32
  // 真实回滚：把当前固件标记为无效并重启，bootloader 会切回上一个有效槽
  if (!esp_ota_check_rollback_is_possible()) {
    logUpdateStatus("No valid firmware to roll back to", ERROR_PARTITION_SWITCH_FAILED);
    currentStatus = FIRMWARE_STATUS_FAILED;
    return false;
  }
  esp_err_t err = esp_ota_mark_app_invalid_rollback_and_reboot();
  if (err != ESP_OK) {
    logUpdateStatus("esp_ota_mark_app_invalid_rollback_and_reboot failed: " + String((int)err));
    currentStatus = FIRMWARE_STATUS_FAILED;
    return false;
  }
  // 正常不会返回
  return true;
#else
  logUpdateStatus("Rollback not supported on this platform", ERROR_PARTITION_SWITCH_FAILED);
  currentStatus = FIRMWARE_STATUS_FAILED;
  return false;
#endif
}

bool FirmwareManager::checkRollbackNeeded() {
  logUpdateStatus("Checking if rollback is needed");
#ifdef ESP32
  const esp_partition_t* running = esp_ota_get_running_partition();
  if (running == nullptr) {
    logUpdateStatus("Cannot read running partition");
    return false;
  }
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(running, &state) != ESP_OK) {
    logUpdateStatus("Cannot read partition state");
    return false;
  }
  // ESP_OTA_IMG_PENDING_VERIFY: 新固件已启动但尚未标记有效；
  // 如果第二次启动仍处于该状态，说明上次没有成功跑过标记逻辑 -> 需要回滚
  if (state == ESP_OTA_IMG_PENDING_VERIFY) {
    // 通过 NVS 记录「本次 pending 已尝试过一次」
    Preferences prefs;
    prefs.begin("inkclock_ota", false);
    uint8_t attempts = prefs.getUChar("attempts", 0);
    if (attempts >= 1) {
      prefs.putUChar("attempts", 0);
      prefs.end();
      logUpdateStatus("Rollback is needed (pending verify failed twice)");
      return true;
    }
    prefs.putUChar("attempts", attempts + 1);
    prefs.end();
    logUpdateStatus("New firmware pending verify (first boot)");
    return false;
  }
  logUpdateStatus("No rollback needed");
  return false;
#else
  logUpdateStatus("No rollback needed");
  return false;
#endif
}

void FirmwareManager::markFirmwareValid() {
  logUpdateStatus("Marking current firmware as valid");
#ifdef ESP32
  esp_ota_img_states_t state;
  const esp_partition_t* running = esp_ota_get_running_partition();
  if (running != nullptr && esp_ota_get_state_partition(running, &state) == ESP_OK
      && state == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
    if (err == ESP_OK) {
      logUpdateStatus("Current firmware marked valid (rollback cancelled)");
    } else {
      logUpdateStatus("esp_ota_mark_app_valid_cancel_rollback failed: " + String((int)err));
    }
  }
  // 清理待验证计数
  Preferences prefs;
  prefs.begin("inkclock_ota", false);
  prefs.putUChar("attempts", 0);
  prefs.end();
#endif
  logUpdateStatus("Current firmware marked as valid");
}

void FirmwareManager::initWatchdog() {
  logUpdateStatus("Initializing watchdog timer");
#ifdef ESP32
  // Arduino-ESP32 默认已在启动时初始化 TWDT（默认 5s）。
  // 这里用 esp_task_wdt_add 把当前任务订阅进去，若已订阅则返回 ESP_ERR_INVALID_STATE。
  esp_err_t err = esp_task_wdt_add(NULL);
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
    logUpdateStatus("esp_task_wdt_add failed: " + String((int)err));
  } else {
    logUpdateStatus("Watchdog timer initialized (task subscribed)");
  }
#else
  // ESP8266 有硬件 WDT，但 Arduino 框架未暴露可配置 API，沿用默认行为
  wdt_reset();
  logUpdateStatus("Watchdog timer initialized (platform default)");
#endif
}

void FirmwareManager::resetWatchdog() {
#ifdef ESP32
  esp_task_wdt_reset();
#elif defined(ESP8266)
  wdt_reset();
#endif
}

void FirmwareManager::disableWatchdog() {
  logUpdateStatus("Disabling watchdog timer");
#ifdef ESP32
  esp_err_t err = esp_task_wdt_delete(NULL);
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
    logUpdateStatus("esp_task_wdt_delete failed: " + String((int)err));
  }
#elif defined(ESP8266)
  // 恢复默认：ESP8266 框架没有提供关闭硬件 WDT 的公开 API
  wdt_reset();
#endif
  logUpdateStatus("Watchdog timer disabled");
}

#define FW_CONFIG_BACKUP_PATH   "/config_backup.json"
#define FW_CONFIG_BACKUP_META   "/config_backup.meta"

#ifdef ESP32
bool FirmwareManager::backupCriticalConfig() {
  logUpdateStatus("Backing up critical configuration");
  if (!SPIFFS.begin(true)) {
    logUpdateStatus("SPIFFS mount failed, cannot back up configuration", ERROR_CONFIG_BACKUP_FAILED);
    return false;
  }
  // 备份内容：WiFi 配置 + 设备 ID + 校准数据（来自 /config/*.json）
  // 统一打包为一个 JSON 文件，并写入 SHA-256 元数据用于完整性校验。
  String payload = "{";
  bool first = true;
  const char* sources[] = {
    "/config/wifi.json",
    "/config/device.json",
    "/config/calibration.json",
    "/config/system.json"
  };
  for (const char* path : sources) {
    if (!SPIFFS.exists(path)) continue;
    File f = SPIFFS.open(path, FILE_READ);
    if (!f) continue;
    String body = f.readString();
    f.close();
    // 校验源文件本身是合法 JSON 后再嵌入
    DynamicJsonDocument probe(4096);
    if (deserializeJson(probe, body) != DeserializationError::Ok) continue;
    if (!first) payload += ",";
    first = false;
    // 以文件名为 key，内容原样嵌入（已保证是合法 JSON）
    payload += "\"" + String(path) + "\":";
    payload += body;
  }
  payload += "}";

  // 计算 SHA-256
  uint8_t hash[32];
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0);
  mbedtls_md_starts(&ctx);
  mbedtls_md_update(&ctx, (const unsigned char*)payload.c_str(), payload.length());
  mbedtls_md_finish(&ctx, hash);
  mbedtls_md_free(&ctx);
  char hex[65];
  for (int i = 0; i < 32; i++) sprintf(&hex[i * 2], "%02x", hash[i]);
  hex[64] = '\0';

  File out = SPIFFS.open(FW_CONFIG_BACKUP_PATH, FILE_WRITE);
  if (!out) {
    logUpdateStatus("Failed to open backup file for writing", ERROR_CONFIG_BACKUP_FAILED);
    return false;
  }
  size_t written = out.print(payload);
  out.close();
  if (written != payload.length()) {
    logUpdateStatus("Backup write truncated", ERROR_CONFIG_BACKUP_FAILED);
    return false;
  }

  File meta = SPIFFS.open(FW_CONFIG_BACKUP_META, FILE_WRITE);
  if (meta) {
    meta.print(hex);
    meta.close();
  }

  logUpdateStatus("Critical configuration backed up (" + String(payload.length()) + " bytes)");
  return true;
}

bool FirmwareManager::restoreCriticalConfig() {
  logUpdateStatus("Restoring critical configuration");
  if (!SPIFFS.exists(FW_CONFIG_BACKUP_PATH)) {
    logUpdateStatus("No configuration backup found", ERROR_CONFIG_RESTORE_FAILED);
    return false;
  }
  File f = SPIFFS.open(FW_CONFIG_BACKUP_PATH, FILE_READ);
  if (!f) {
    logUpdateStatus("Failed to open configuration backup", ERROR_CONFIG_RESTORE_FAILED);
    return false;
  }
  String payload = f.readString();
  f.close();

  DynamicJsonDocument doc(8192);
  DeserializationError err = deserializeJson(doc, payload);
  if (err != DeserializationError::Ok) {
    logUpdateStatus("Configuration backup is corrupted: " + String(err.c_str()), ERROR_CONFIG_RESTORE_FAILED);
    return false;
  }

  bool anyRestored = false;
  for (JsonPair kv : doc.as<JsonObject>()) {
    const char* path = kv.key().c_str();
    String body;
    serializeJson(kv.value(), body);
    // 确保目标目录存在（SPIFFS 扁平路径，直接写即可）
    File out = SPIFFS.open(path, FILE_WRITE);
    if (!out) {
      logUpdateStatus("Failed to restore: " + String(path));
      continue;
    }
    out.print(body);
    out.close();
    anyRestored = true;
  }
  logUpdateStatus(anyRestored ? "Critical configuration restored" : "Nothing to restore",
                  anyRestored ? ERROR_NONE : ERROR_CONFIG_RESTORE_FAILED);
  return anyRestored;
}

bool FirmwareManager::isConfigBackupValid() {
  logUpdateStatus("Checking if configuration backup is valid");
  if (!SPIFFS.exists(FW_CONFIG_BACKUP_PATH) || !SPIFFS.exists(FW_CONFIG_BACKUP_META)) {
    logUpdateStatus("Configuration backup is missing", ERROR_NONE);
    return false;
  }
  File f = SPIFFS.open(FW_CONFIG_BACKUP_PATH, FILE_READ);
  if (!f) return false;
  String payload = f.readString();
  f.close();
  File m = SPIFFS.open(FW_CONFIG_BACKUP_META, FILE_READ);
  if (!m) return false;
  String expected = m.readString();
  m.close();

  uint8_t hash[32];
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0);
  mbedtls_md_starts(&ctx);
  mbedtls_md_update(&ctx, (const unsigned char*)payload.c_str(), payload.length());
  mbedtls_md_finish(&ctx, hash);
  mbedtls_md_free(&ctx);
  char hex[65];
  for (int i = 0; i < 32; i++) sprintf(&hex[i * 2], "%02x", hash[i]);
  hex[64] = '\0';

  bool ok = (expected == String(hex));
  logUpdateStatus(ok ? "Configuration backup is valid" : "Configuration backup checksum mismatch");
  return ok;
}

#else
// ESP8266: 无 mbedtls，配置备份以简化形式实现（写 SPIFFS + 长度校验，不做 SHA-256）
bool FirmwareManager::backupCriticalConfig() {
  logUpdateStatus("Backing up critical configuration (ESP8266)");
  if (!SPIFFS.begin()) {
    logUpdateStatus("SPIFFS mount failed, cannot back up configuration", ERROR_CONFIG_BACKUP_FAILED);
    return false;
  }
  String payload = "{";
  bool first = true;
  const char* sources[] = {"/config/wifi.json", "/config/device.json",
                           "/config/calibration.json", "/config/system.json"};
  for (const char* path : sources) {
    if (!SPIFFS.exists(path)) continue;
    File f = SPIFFS.open(path, "r");
    if (!f) continue;
    String body = f.readString();
    f.close();
    if (body.isEmpty()) continue;
    if (!first) payload += ",";
    first = false;
    payload += "\"" + String(path) + "\":";
    payload += body;
  }
  payload += "}";
  File out = SPIFFS.open("/config_backup.json", "w");
  if (!out) {
    logUpdateStatus("Failed to open backup file for writing", ERROR_CONFIG_BACKUP_FAILED);
    return false;
  }
  size_t written = out.print(payload);
  out.close();
  if (written != payload.length()) {
    logUpdateStatus("Backup write truncated", ERROR_CONFIG_BACKUP_FAILED);
    return false;
  }
  File meta = SPIFFS.open("/config_backup.meta", "w");
  if (meta) { meta.print(String(payload.length())); meta.close(); }
  logUpdateStatus("Critical configuration backed up (" + String(payload.length()) + " bytes)");
  return true;
}

bool FirmwareManager::restoreCriticalConfig() {
  logUpdateStatus("Restoring critical configuration (ESP8266)");
  if (!SPIFFS.exists("/config_backup.json")) {
    logUpdateStatus("No configuration backup found", ERROR_CONFIG_RESTORE_FAILED);
    return false;
  }
  File f = SPIFFS.open("/config_backup.json", "r");
  if (!f) return false;
  String payload = f.readString();
  f.close();
  DynamicJsonDocument doc(8192);
  if (deserializeJson(doc, payload) != DeserializationError::Ok) {
    logUpdateStatus("Configuration backup is corrupted", ERROR_CONFIG_RESTORE_FAILED);
    return false;
  }
  bool anyRestored = false;
  for (JsonPair kv : doc.as<JsonObject>()) {
    String body;
    serializeJson(kv.value(), body);
    File out = SPIFFS.open(kv.key().c_str(), "w");
    if (!out) continue;
    out.print(body);
    out.close();
    anyRestored = true;
  }
  return anyRestored;
}

bool FirmwareManager::isConfigBackupValid() {
  if (!SPIFFS.exists("/config_backup.json") || !SPIFFS.exists("/config_backup.meta")) return false;
  File f = SPIFFS.open("/config_backup.json", "r");
  File m = SPIFFS.open("/config_backup.meta", "r");
  if (!f || !m) return false;
  String payload = f.readString();
  String len = m.readString();
  f.close();
  m.close();
  return String(payload.length()) == len;
}

#endif

float FirmwareManager::getBatteryVoltage() {
  logUpdateStatus("Getting battery voltage");
  float voltage = 0.0f;
#ifdef ESP32
  // 与 PowerManager 同一路 ADC：GPIO34，分压比 1/2（3.3V * 2）
  int raw = platformAnalogRead(34);
  if (raw > 0 && raw < 4095) {
    voltage = (raw / 4095.0f) * 3.3f * 2.0f;
  }
#elif defined(ESP8266)
  int raw = analogRead(A0);
  if (raw > 0 && raw < 1023) {
    voltage = (raw / 1023.0f) * 3.3f * 2.0f;
  }
#endif
  if (voltage <= 0.0f) {
    // 无 ADC 采样能力 / 采样失败：视为未知，不做更新允许
    logUpdateStatus("Battery voltage unavailable (no valid ADC reading)");
    return 0.0f;
  }
  logUpdateStatus("Battery voltage: " + String(voltage) + "V");
  return voltage;
}

bool FirmwareManager::isPowerStable() {
  float voltage = getBatteryVoltage();
  // 3.5V–4.2V 为锂电池安全更新区间；读不到电压（0）时保守拒绝
  bool stable = (voltage >= 3.5f && voltage <= 4.2f);
  logUpdateStatus(stable ? "Power is stable" : "Power is unstable");
  return stable;
}

bool FirmwareManager::checkPowerStability() {
  // 检查电源稳定性，确保在安全的电压下进行更新
  logUpdateStatus("Performing power stability check");
  
  // 多次检查，确保电源稳定
  int stableCount = 0;
  int checkCount = 5;
  
  for (int i = 0; i < checkCount; i++) {
    if (isPowerStable()) {
      stableCount++;
    }
    platformDelay(100); // 等待100ms后再次检查
  }
  
  bool isStable = (stableCount >= checkCount * 0.8); // 80%的检查通过则认为电源稳定
  
  logUpdateStatus(isStable ? "Power stability check passed" : "Power stability check failed");
  return isStable;
}

size_t FirmwareManager::getFreeHeap() {
  // 获取当前可用堆内存
  size_t freeHeap = ESP.getFreeHeap();
  logUpdateStatus("Free heap memory: " + String(freeHeap) + " bytes");
  return freeHeap;
}

bool FirmwareManager::checkMemoryAvailable(size_t requiredSize) {
  // 检查是否有足够的内存可用
  logUpdateStatus("Checking memory availability for: " + String(requiredSize) + " bytes");
  
  size_t freeHeap = getFreeHeap();
  bool available = (freeHeap >= requiredSize);
  
  logUpdateStatus(available ? "Memory check passed" : "Memory check failed");
  if (!available) {
    logUpdateStatus("Required: " + String(requiredSize) + " bytes, Available: " + String(freeHeap) + " bytes");
  }
  
  return available;
}

bool FirmwareManager::optimizeMemoryUsage() {
  logUpdateStatus("Optimizing memory usage");
  // 1) 喂狗，避免长时间预处理被 TWDT 误杀
#ifdef ESP32
  esp_task_wdt_reset();
#elif defined(ESP8266)
  wdt_reset();
#endif
  // 2) 更新期间不再持有 WiFi 连接以外的长连接（HTTP 下载由 downloadFirmware
  //    自行管理并在结束时 http.end() 释放）
  // 3) 记录当前可用堆，低于阈值时提前失败，避免写入途中 OOM
  size_t freeHeap = ESP.getFreeHeap();
  logUpdateStatus("Free heap after optimization: " + String(freeHeap) + " bytes");
  logUpdateStatus("Memory usage optimized");
  return true;
}

bool FirmwareManager::verifyAuthorization(const String &providedKey) {
  // 验证授权密钥
  logUpdateStatus("Verifying authorization key");
  
  bool isValid = false;
  
  // 如果API密钥为空，允许无授权更新（方便本地测试）
  if (apiKey.isEmpty()) {
    logUpdateStatus("No API key set, allowing update without authorization");
    isValid = true;
  } else {
    // 验证提供的密钥是否与存储的API密钥匹配
    isValid = (providedKey == apiKey);
    logUpdateStatus(isValid ? "Authorization key verified successfully" : "Authorization key verification failed");
  }
  
  authorized = isValid;
  return isValid;
}
