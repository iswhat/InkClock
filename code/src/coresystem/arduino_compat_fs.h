/**
 * @brief 平台兼容层：统一 ESP32 / ESP8266 的文件系统与网络头文件差异
 *
 * - ESP32 提供 <SPIFFS.h>，ESP8266 只有 <LittleFS.h> / <FS.h>
 * - ESP32 的 WiFi 头为 <WiFi.h>，ESP8266 为 <ESP8266WiFi.h>
 * - ESP32 的 HTTP 客户端为 <HTTPClient.h>，ESP8266 为 <ESP8266HTTPClient.h>
 *
 * 用法：把 `<SPIFFS.h>` 换成 `"coresystem/arduino_compat_fs.h"`。
 */

#ifndef ARDUINO_COMPAT_FS_H
#define ARDUINO_COMPAT_FS_H

#if defined(ESP32)
  #include <SPIFFS.h>
  #include <WiFi.h>
  #include <HTTPClient.h>
  // 统一别名：供只使用 SPIFFS 接口的代码在两种平台下编译
  #if !defined(USE_SPIFFS_COMPAT)
    #define USE_SPIFFS_COMPAT 1
  #endif
#elif defined(ESP8266)
  #include <LittleFS.h>
  #include <ESP8266WiFi.h>
  #include <ESP8266HTTPClient.h>
  #define SPIFFS LittleFS
  // ESP8266 的 FS 未提供 FILE_READ 常量，补上兼容定义
  #ifndef FILE_READ
    #define FILE_READ "r"
  #endif
  #ifndef FILE_WRITE
    #define FILE_WRITE "w"
  #endif
  #ifndef FILE_APPEND
    #define FILE_APPEND "a"
  #endif
#else
  #include <WiFi.h>
  #include <HTTPClient.h>
#endif

#endif // ARDUINO_COMPAT_FS_H
