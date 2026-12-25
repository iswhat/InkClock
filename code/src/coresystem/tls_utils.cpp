#include "coresystem/tls_utils.h"
#if PLATFORM_ESP32
#include "coresystem/tls_roots.h"
#endif

#if PLATFORM_ESP8266
#include <WiFiClientSecureBearSSL.h>
#include <new>
// ESP8266 DRAM 紧张：默认仅内置 2 张精简根证书；可用 -DINKCLOCK_ESP8266_BUILTIN_CA=0 关闭
#ifndef INKCLOCK_ESP8266_BUILTIN_CA
#define INKCLOCK_ESP8266_BUILTIN_CA 1
#endif
#if INKCLOCK_ESP8266_BUILTIN_CA
#include "coresystem/tls_roots_esp8266.h"
#endif
#endif

TlsClientSetup::TlsClientSetup() : verifying(false), src("insecure")
#if PLATFORM_ESP8266
    , anchors(nullptr)
#endif
{
}

TlsClientSetup::~TlsClientSetup() {
#if PLATFORM_ESP8266
    if (anchors) {
        delete anchors;
        anchors = nullptr;
    }
#endif
}

#if PLATFORM_ESP32 || PLATFORM_ESP8266
bool TlsClientSetup::apply(WiFiClientSecure& client, const String& configuredPem, bool verifyEnabled) {
#if PLATFORM_ESP8266
    if (anchors) {
        delete anchors;
        anchors = nullptr;
    }
#endif

    const char* pem = nullptr;
    const char* pemSrc = "insecure";
    if (verifyEnabled) {
        if (configuredPem.length() > 0) {
            pem = configuredPem.c_str();
            pemSrc = "config";
        } else {
#if PLATFORM_ESP32
            pem = INKCLOCK_DEFAULT_TLS_CA_PEM;
            pemSrc = "builtin";
#else
            // ESP8266 DRAM 极紧（约 80KB）：默认只内置 2 张精简根证书（ISRG Root X1 + GTS Root R1），
            // 用 -DINKCLOCK_ESP8266_BUILTIN_CA=0 可关闭；api.tls_ca_cert 配置始终优先并覆盖内置列表。
#if INKCLOCK_ESP8266_BUILTIN_CA
            pem = INKCLOCK_ESP8266_TLS_CA_PEM;
            pemSrc = "builtin-mini";
#else
            pem = nullptr;
            pemSrc = "no-ca";
#endif
#endif
        }
    }

    if (pem == nullptr) {
        verifying = false;
        src = pemSrc;
        client.setInsecure();
        return false;
    }

#if PLATFORM_ESP32
    client.setCACert(pem);
#else
    anchors = new (std::nothrow) BearSSL::X509List(pem);
    if (anchors == nullptr) {
        verifying = false;
        src = "failed";
        client.setInsecure();
        return false;
    }
    client.setTrustAnchors(anchors);
#endif
    verifying = true;
    src = pemSrc;
    return true;
}
#endif
