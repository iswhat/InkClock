#ifndef SINGLE_WIRE_PROBE_H
#define SINGLE_WIRE_PROBE_H

#include <Arduino.h>

// 单总线传感器（DHT22 / AM2302 等）的探测前置检查。
//
// 背景：DHT 库的 read() 内部有两个不带超时的忙等循环，
// 引脚悬空或器件不应答时会永久卡住。库无法修改（重装即覆盖），
// 因此所有调用点都必须先过这套检查，让不可能成功的握手根本不发生。
//
//   while ((*portInputRegister(_port) & _bit) == portState) { ... }
//   while (digitalRead(_pin) == level) { ... }
//
// 任一检查不通过就直接判定「本机没有这个传感器」。

class SingleWireProbe {
public:

  // 该引脚能否承载 DHT 单总线通信。
  //
  // ESP32 上要避开：
  //   6-11   SPI flash 专用，读写会直接崩
  //   34-39  仅输入，无法作为双向数据线
  // 另外 0/2/12/15 是 strapping 脚，上电时电平被采样，
  // 接传感器可能影响启动模式——但不是致命错误，只在日志里提示。
  static bool isValidGpio(int pin) {
#if defined(ESP32)
    if (pin < 0 || pin > 48) return false;
    if (pin >= 6 && pin <= 11) return false;
    if (pin >= 34 && pin <= 39) return false;
    return true;
#else
    return pin >= 0;
#endif
  }

  static bool isStrappingGpio(int pin) {
#if defined(ESP32)
    return (pin == 0 || pin == 2 || pin == 12 || pin == 15);
#else
    return false;
#endif
  }

  // 线上「看起来有没有东西」。
  //
  // DHT 数据线靠上拉电阻保持高电平。若把引脚设为上拉输入后读到的
  // 仍然是低电平，说明这脚被短接到地、或者根本不是一条可用的数据线，
  // 此时进入协议层必然卡死在忙等循环里。
  //
  // 只做一次极短采样，不进入协议层，成本可以忽略。
  static bool lineLooksAlive(int pin) {
    pinMode(pin, INPUT_PULLUP);
    delayMicroseconds(50);
    return digitalRead(pin) == HIGH;
  }

  // 三道闸门合一的便捷入口。
  // 返回 true 表示「可以进行握手尝试」，false 表示应当直接跳过。
  static bool canAttempt(int pin, const char* tag) {
    if (pin < 0) {
      Serial.printf("[%s] 未配置引脚，跳过探测\n", tag);
      return false;
    }
    if (!isValidGpio(pin)) {
      Serial.printf("[%s] 引脚 %d 不适合单总线（flash/仅输入区），跳过探测\n", tag, pin);
      return false;
    }
    if (isStrappingGpio(pin)) {
      Serial.printf("[%s] 注意：引脚 %d 是 strapping 脚，可能影响启动模式\n", tag, pin);
    }
    if (!lineLooksAlive(pin)) {
      Serial.printf("[%s] 引脚 %d 持续低电平，线上无设备，跳过探测\n", tag, pin);
      return false;
    }
    return true;
  }
};

#endif // SINGLE_WIRE_PROBE_H
