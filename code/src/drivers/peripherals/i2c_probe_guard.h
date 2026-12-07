#ifndef I2C_PROBE_GUARD_H
#define I2C_PROBE_GUARD_H

#include <Arduino.h>
#include <Wire.h>

// I2C 设备探测的超时守卫。
//
// 问题：各传感器驱动的 matchHardware() 会直接调 Wire.beginTransmission()
// 探测地址。总线上没有设备时，底层要等 SCL 拉高才返回，
// 在缺少上拉电阻、总线异常、或仿真器没有 I2C 外设模型的环境里，
// 这一步要等满一个完整的 I2C 超时周期（实测单次 1-1.5 秒）。
// 二十多个传感器串行探测下来就是十几秒。
//
// 做法：探测前先做一次「总线上到底有没有人应答」的整体判断，
// 如果整条总线都是空的，就直接跳过所有 I2C 驱动，不必逐个撞超时。
// 这一步只需要扫一遍地址空间 0x08-0x77，命中即返回，
// 全空的情况下总耗时也只有一次扫描。

class I2CProbeGuard {
public:

  // 扫描总线，返回线上是否有任何设备应答。
  //
  // 结果要缓存：一次启动内总线拓扑不会变，重复扫描没有意义。
  // 若确实需要热插拔后重新探测，调 invalidate()。
  static bool busHasAnyDevice() {
    if (scanned) {
      return busAlive;
    }

    scanned = true;
    busAlive = false;

    // 探测前必须确保 I2C 已经起来。各驱动自己会在 init() 里调
    // Wire.begin()，但 matchHardware() 可能在任何一个 init() 之前
    // 被调用，直接 beginTransmission 会因外设未初始化而异常。
    // 这里幂等地启一次：Wire.begin() 重复调用是安全的。
    static bool wireStarted = false;
    if (!wireStarted) {
      Wire.begin();
      wireStarted = true;
      delay(6);   // 给总线一点稳定时间，成本可忽略
    }

    for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
      Wire.beginTransmission(addr);
      uint8_t err = Wire.endTransmission();
      if (err == 0) {
        Serial.printf("[i2c] 总线探测到设备 0x%02X\n", addr);
        busAlive = true;
        break;
      }
    }

    if (!busAlive) {
      Serial.println("[i2c] 总线上未探测到任何设备，跳过所有 I2C 传感器");
    }
    return busAlive;
  }

  // 探测某个具体地址上有没有设备。
  // 总线整体为空时就不要再单独试了，直接返回 false。
  static bool devicePresent(uint8_t addr) {
    if (!busHasAnyDevice()) {
      return false;
    }
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
  }

  // 总线拓扑变化后（例如运行期重新扫描）清除缓存。
  static void invalidate() {
    scanned = false;
    busAlive = false;
  }

private:
  static bool scanned;
  static bool busAlive;
};

// 单一定义放在头文件里，避免多翻译单元重复定义。
// C++17 起 inline 变量可安全定义在头文件。
inline bool I2CProbeGuard::scanned = false;
inline bool I2CProbeGuard::busAlive = false;

#endif // I2C_PROBE_GUARD_H
