#include "coresystem/security_utils.h"

#include <string.h>
#include <stdlib.h>

#if defined(ESP32)
#include <Preferences.h>
#include <esp_random.h>
#include <mbedtls/base64.h>
#include "coresystem/arduino_compat_fs.h"
#include <aes/esp_aes.h>
#elif defined(ESP8266)
#include <FS.h>
#include <bearssl/bearssl_block.h>
#include <base64.h>
#include <osapi.h>
#endif

namespace security {

static const char* ENC_PREFIX = "ENC1:";
static const size_t KEY_LEN = 32;
static const size_t IV_LEN = 16;
static const char* NVS_NS = "inkclock_sec";
static const char* NVS_KEY = "wifi_key";
static const char* SPIFFS_KEY_PATH = "/wifi_key.bin";

// ---------------- 随机数 ----------------
static void fillRandom(uint8_t* buf, size_t len) {
#if defined(ESP32)
    esp_fill_random(buf, len);
#else
    for (size_t i = 0; i < len; i++) {
        if ((i & 3) == 0) {
            uint32_t r = os_random();
            size_t n = (len - i >= 4) ? 4 : (len - i);
            memcpy(buf + i, &r, n);
        }
    }
#endif
}

// ---------------- 设备密钥 ----------------
static bool loadKey(uint8_t key[KEY_LEN]) {
#if defined(ESP32)
    Preferences prefs;
    if (!prefs.begin(NVS_NS, true)) return false;
    size_t n = prefs.getBytes(NVS_KEY, key, KEY_LEN);
    prefs.end();
    return n == KEY_LEN;
#else
    if (!SPIFFS.begin()) return false;
    bool ok = false;
    if (SPIFFS.exists(SPIFFS_KEY_PATH)) {
        File f = SPIFFS.open(SPIFFS_KEY_PATH, "r");
        if (f && f.size() == KEY_LEN) {
            ok = (f.read(key, KEY_LEN) == KEY_LEN);
        }
        if (f) f.close();
    }
    SPIFFS.end();
    return ok;
#endif
}

static bool storeKey(const uint8_t key[KEY_LEN]) {
#if defined(ESP32)
    Preferences prefs;
    if (!prefs.begin(NVS_NS, false)) return false;
    size_t n = prefs.putBytes(NVS_KEY, key, KEY_LEN);
    prefs.end();
    return n == KEY_LEN;
#else
    if (!SPIFFS.begin()) return false;
    File f = SPIFFS.open(SPIFFS_KEY_PATH, "w");
    bool ok = false;
    if (f) {
        ok = (f.write(key, KEY_LEN) == KEY_LEN);
        f.close();
    }
    SPIFFS.end();
    return ok;
#endif
}

size_t ensureKey() {
    uint8_t key[KEY_LEN];
    if (loadKey(key)) return KEY_LEN;
    fillRandom(key, KEY_LEN);
    if (!storeKey(key)) return 0;
    return KEY_LEN;
}

// ---------------- base64 ----------------
#if defined(ESP32)
static String b64encode(const uint8_t* data, size_t len) {
    size_t outLen = 0;
    mbedtls_base64_encode(nullptr, 0, &outLen, data, len);
    if (outLen == 0) return String();
    uint8_t* out = (uint8_t*)malloc(outLen + 1);
    if (!out) return String();
    size_t real = 0;
    if (mbedtls_base64_encode(out, outLen, &real, data, len) != 0) {
        free(out);
        return String();
    }
    out[real] = '\0';
    String s((const char*)out);
    free(out);
    return s;
}

static bool b64decode(const String& in, uint8_t** out, size_t* outLen) {
    size_t len = 0;
    mbedtls_base64_decode(nullptr, 0, &len,
                          (const unsigned char*)in.c_str(), in.length());
    if (len == 0) return false;
    uint8_t* buf = (uint8_t*)malloc(len);
    if (!buf) return false;
    size_t real = 0;
    if (mbedtls_base64_decode(buf, len, &real,
                              (const unsigned char*)in.c_str(), in.length()) != 0) {
        free(buf);
        return false;
    }
    *out = buf;
    *outLen = real;
    return true;
}
#else
static String b64encode(const uint8_t* data, size_t len) {
    return base64::encode(data, len);
}

static int b64val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static bool b64decode(const String& in, uint8_t** out, size_t* outLen) {
    size_t n = in.length();
    if (n == 0 || (n % 4) != 0) return false;
    size_t cap = (n / 4) * 3;
    uint8_t* buf = (uint8_t*)malloc(cap);
    if (!buf) return false;
    size_t o = 0;
    for (size_t i = 0; i < n; i += 4) {
        int a = b64val(in[i]);
        int b = b64val(in[i + 1]);
        int c = (in[i + 2] == '=') ? -2 : b64val(in[i + 2]);
        int d = (in[i + 3] == '=') ? -2 : b64val(in[i + 3]);
        if (a < 0 || b < 0 || c == -1 || d == -1 || c == -2 && d != -2) {
            free(buf);
            return false;
        }
        uint32_t triple = ((uint32_t)a << 18) | ((uint32_t)b << 12)
                        | ((c < 0 ? 0 : (uint32_t)c) << 6)
                        | (d < 0 ? 0 : (uint32_t)d);
        buf[o++] = (triple >> 16) & 0xFF;
        if (c >= 0) buf[o++] = (triple >> 8) & 0xFF;
        if (d >= 0) buf[o++] = triple & 0xFF;
    }
    *out = buf;
    *outLen = o;
    return true;
}
#endif

// ---------------- AES-CBC 平台封装 ----------------
static bool aesCbcEncrypt(const uint8_t key[KEY_LEN], const uint8_t iv[IV_LEN],
                          uint8_t* data, size_t len) {
#if defined(ESP32)
    esp_aes_context ctx;
    esp_aes_init(&ctx);
    int rc = esp_aes_setkey(&ctx, key, KEY_LEN * 8);
    if (rc == 0) {
        rc = esp_aes_crypt_cbc(&ctx, ESP_AES_ENCRYPT, len, (unsigned char*)iv, data, data);
    }
    esp_aes_free(&ctx);
    return rc == 0;
#else
    br_aes_ct_cbcenc_keys ctx;
    br_aes_ct_cbcenc_init(&ctx, key, KEY_LEN);
    uint8_t ivCopy[IV_LEN];
    memcpy(ivCopy, iv, IV_LEN);
    br_aes_ct_cbcenc_run(&ctx, ivCopy, data, len);
    return true;
#endif
}

static bool aesCbcDecrypt(const uint8_t key[KEY_LEN], const uint8_t iv[IV_LEN],
                          uint8_t* data, size_t len) {
#if defined(ESP32)
    esp_aes_context ctx;
    esp_aes_init(&ctx);
    int rc = esp_aes_setkey(&ctx, key, KEY_LEN * 8);
    if (rc == 0) {
        rc = esp_aes_crypt_cbc(&ctx, ESP_AES_DECRYPT, len, (unsigned char*)iv, data, data);
    }
    esp_aes_free(&ctx);
    return rc == 0;
#else
    br_aes_ct_cbcdec_keys ctx;
    br_aes_ct_cbcdec_init(&ctx, key, KEY_LEN);
    uint8_t ivCopy[IV_LEN];
    memcpy(ivCopy, iv, IV_LEN);
    br_aes_ct_cbcdec_run(&ctx, ivCopy, data, len);
    return true;
#endif
}

// ---------------- 对外接口 ----------------
bool isEncrypted(const String& stored) {
    return stored.startsWith(ENC_PREFIX);
}

String encryptString(const String& plain) {
    if (ensureKey() != KEY_LEN) return String();

    uint8_t key[KEY_LEN];
    if (!loadKey(key)) return String();

    // PKCS#7 padding 到 16 字节边界
    size_t padLen = IV_LEN - (plain.length() % IV_LEN);
    size_t total = IV_LEN + plain.length() + padLen;
    uint8_t* buf = (uint8_t*)malloc(total);
    if (!buf) return String();

    uint8_t iv[IV_LEN];
    fillRandom(iv, IV_LEN);
    memcpy(buf, iv, IV_LEN);

    uint8_t* ct = buf + IV_LEN;
    memcpy(ct, plain.c_str(), plain.length());
    memset(ct + plain.length(), (int)padLen, padLen);

    if (!aesCbcEncrypt(key, iv, ct, plain.length() + padLen)) {
        free(buf);
        return String();
    }

    String b64 = b64encode(buf, total);
    free(buf);
    if (b64.isEmpty()) return String();
    return String(ENC_PREFIX) + b64;
}

String decryptString(const String& stored) {
    if (!isEncrypted(stored)) {
        // 兼容旧明文配置
        return stored;
    }
    if (ensureKey() != KEY_LEN) return String();

    uint8_t key[KEY_LEN];
    if (!loadKey(key)) return String();

    String body = stored.substring(strlen(ENC_PREFIX));
    uint8_t* raw = nullptr;
    size_t rawLen = 0;
    if (!b64decode(body, &raw, &rawLen)) return String();
    if (rawLen < IV_LEN + 1 || ((rawLen - IV_LEN) % IV_LEN) != 0) {
        free(raw);
        return String();
    }

    uint8_t iv[IV_LEN];
    memcpy(iv, raw, IV_LEN);
    uint8_t* ct = raw + IV_LEN;
    size_t ctLen = rawLen - IV_LEN;

    if (!aesCbcDecrypt(key, iv, ct, ctLen)) {
        free(raw);
        return String();
    }

    // 去掉 PKCS#7 padding
    uint8_t pad = ct[ctLen - 1];
    if (pad == 0 || pad > IV_LEN || pad > ctLen) {
        free(raw);
        return String();
    }
    size_t plainLen = ctLen - pad;
    // ESP8266 的 String 没有 (const char*, size_t) 构造，先复制到临时缓冲区
    char* tmp = (char*)malloc(plainLen + 1);
    if (!tmp) {
        free(raw);
        return String();
    }
    memcpy(tmp, ct, plainLen);
    tmp[plainLen] = '\0';
    String result(tmp);
    free(tmp);
    free(raw);
    return result;
}

}  // namespace security
