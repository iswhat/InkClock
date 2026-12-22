#ifndef CORESYSTEM_SECURITY_UTILS_H
#define CORESYSTEM_SECURITY_UTILS_H

#include <Arduino.h>

/**
 * 轻量加密工具（用于 WiFi 密码等敏感配置的落盘加密）。
 *
 * 算法：AES-256-CBC + PKCS#7 padding，随机 16 字节 IV。
 * 密钥：每台设备唯一的 32 字节随机密钥，首次使用时生成并持久化：
 *   - ESP32  : NVS namespace "inkclock_sec"，键 "wifi_key"
 *   - ESP8266: SPIFFS /wifi_key.bin
 * 存储格式（字符串）："ENC1:" + base64(IV[16] || ciphertext)
 * 兼容旧明文：没有 "ENC1:" 前缀的字符串按明文返回。
 *
 * 实现分派：
 *   - ESP32  : esp_aes（mbedtls port 的硬件 AES）
 *   - ESP8266: BearSSL br_aes_ct_cbcenc / br_aes_ct_cbcdec
 */
namespace security {

/** 对明文做 AES-256-CBC 加密，返回 "ENC1:<base64>"；失败返回空串 */
String encryptString(const String& plain);

/** 解密 "ENC1:<base64>"；若不是 ENC1 前缀则原样返回（兼容旧明文）；解密失败返回空串 */
String decryptString(const String& stored);

/** 是否已加密（ENC1 前缀） */
bool isEncrypted(const String& stored);

/** 确保设备密钥存在并返回密钥长度（失败返回 0） */
size_t ensureKey();

}  // namespace security

#endif  // CORESYSTEM_SECURITY_UTILS_H
