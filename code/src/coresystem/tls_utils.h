#ifndef CORESYSTEM_TLS_UTILS_H
#define CORESYSTEM_TLS_UTILS_H

#include <Arduino.h>
#include "coresystem/config.h"

#if PLATFORM_ESP32 || PLATFORM_ESP8266
#include <WiFiClientSecure.h>
#endif

#if PLATFORM_ESP8266
namespace BearSSL {
class X509List;
}
#endif

/**
 * 统一的 HTTPS 客户端证书校验策略：
 *   - 配置了 api.tls_ca_cert（自定义 PEM，可包含多张根证书）时使用该证书；
 *   - 否则在 api.tls_verify（默认 true）开启时使用内置根证书：
 *     ESP32 用 tls_roots.h（10 张常用 CA），ESP8266 用 tls_roots_esp8266.h（精简 2 张，
 *     可用 -DINKCLOCK_ESP8266_BUILTIN_CA=0 关闭）；
 *   - api.tls_verify=false 时退回 setInsecure（明确显式关闭，日志会提示）。
 *
 * ESP32 通过 setCACert() 传入 PEM；ESP8266 通过 BearSSL::X509List +
 * setTrustAnchors() 实现同等校验（需系统时间已通过 NTP 同步）。
 */
class TlsClientSetup {
public:
    TlsClientSetup();
    ~TlsClientSetup();

    /** 应用 TLS 策略，返回是否真正启用了证书校验 */
#if PLATFORM_ESP32 || PLATFORM_ESP8266
    bool apply(WiFiClientSecure& client, const String& configuredPem, bool verifyEnabled);
#endif
    bool isVerifying() const { return verifying; }
    /** "config" / "builtin" / "builtin-mini" / "no-ca" / "insecure" / "failed" */
    const char* source() const { return src; }

private:
    bool verifying;
    const char* src;
#if PLATFORM_ESP8266
    BearSSL::X509List* anchors;
#endif
};

#endif  // CORESYSTEM_TLS_UTILS_H
