#include "coresystem/tls_utils.h"
#if PLATFORM_ESP32
#include "coresystem/tls_roots.h"
#endif

#if PLATFORM_ESP8266
#include <WiFiClientSecureBearSSL.h>
#include <new>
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
            // ESP8266 DRAM 极紧（约 80KB），不放内置根证书包；需显式配置 api.tls_ca_cert
            pem = nullptr;
            pemSrc = "no-ca";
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
