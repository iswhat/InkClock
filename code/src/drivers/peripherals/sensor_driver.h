#ifndef SENSOR_DRIVER_H
#define SENSOR_DRIVER_H

#include <Arduino.h>
#include "../../coresystem/config.h"
#include "../../coresystem/data_types.h"

// 传感器类型枚举
enum SensorType {
  SENSOR_TYPE_AUTO_DETECT,  // 自动检测传感器类型
  
  // 温湿度传感器
  SENSOR_TYPE_DHT11,        // DHT11 温湿度传感器
  SENSOR_TYPE_DHT12,        // DHT12 温湿度传感器
  SENSOR_TYPE_DHT22,        // DHT22 温湿度传感器
  SENSOR_TYPE_AM2302,       // AOSONG AM2302 温湿度传感器
  SENSOR_TYPE_SHT20,        // Sensirion SHT20 温湿度传感器
  SENSOR_TYPE_SHT21,        // Sensirion SHT21 温湿度传感器
  SENSOR_TYPE_SHT30,        // Sensirion SHT30 温湿度传感器
  SENSOR_TYPE_SHT40,        // Sensirion SHT40 温湿度传感器
  SENSOR_TYPE_HDC1080,      // TI HDC1080 温湿度传感器
  SENSOR_TYPE_HTU21D,       // Measurement Specialties HTU21D 温湿度传感器
  SENSOR_TYPE_SI7021,       // Silicon Labs SI7021 温湿度传感器
  SENSOR_TYPE_BME280,       // Bosch BME280 温湿度气压传感器
  SENSOR_TYPE_BME680,       // Bosch BME680 温湿度气压气体传感器
  
  // 人体感应传感器
  SENSOR_TYPE_PIR,          // 通用人体感应传感器
  SENSOR_TYPE_HC_SR501,     // HC-SR501 人体感应传感器
  SENSOR_TYPE_HC_SR505,     // HC-SR505 人体感应传感器
  SENSOR_TYPE_RE200B,       // Excelitas RE200B 红外人体传感器
  SENSOR_TYPE_LD2410,       // 乐鑫 LD2410 毫米波雷达传感器
  
  // 气体传感器
  SENSOR_TYPE_MQ2,          // 武汉敏芯 MQ-2 气体传感器
  SENSOR_TYPE_MQ5,          // 深圳炜盛 MQ-5 气体传感器
  SENSOR_TYPE_MQ7,          // 广州汉威 MQ-7 气体传感器
  SENSOR_TYPE_MQ8,          // MQ-8 气体传感器
  SENSOR_TYPE_MQ135,        // 郑州炜盛 MQ-135 气体传感器
  SENSOR_TYPE_TGS2600,      // Figaro TGS2600 气体传感器
  SENSOR_TYPE_SGP30,        // Sensirion SGP30 气体传感器
  
  // 火焰传感器
  SENSOR_TYPE_IR_FLAME,     // 红外火焰传感器
  SENSOR_TYPE_UV_FLAME,     // 紫外线火焰传感器
  SENSOR_TYPE_YG1006_FLAME, // 杭州晶华 YG1006 火焰传感器
  
  // 光照传感器
  SENSOR_TYPE_BH1750,       // Rohm BH1750 光照传感器
  SENSOR_TYPE_VEML6075,     // VEML6075 光照传感器
  SENSOR_TYPE_TSL2561,      // ams TSL2561 光照传感器
  SENSOR_TYPE_GY30,         // 杭州晶华 GY30 光照传感器
  SENSOR_TYPE_SI1145,       // Silicon Labs SI1145 光照传感器
  
  // 气压传感器
  SENSOR_TYPE_BMP280,       // Bosch BMP280 气压传感器
  SENSOR_TYPE_BMP388,       // Bosch BMP388 气压传感器
  SENSOR_TYPE_LPS25HB       // STMicroelectronics LPS25HB 气压传感器
};



// 传感器配置结构
//
// 字段必须带默认值。原来的纯 C 风格 struct 没有任何初始化器，
// 使用方 `SensorConfig config;` 声明在栈上后只赋了部分字段，
// 未赋值的字段（典型如 gasThreshold）读出来是栈上的随机字节。
// 实测在 Wokwi 下 MQ 传感器打印出「阈值: 1061162458」这类垃圾值，
// 且每次扫描结果都不同，导致气体报警逻辑完全不可用。
typedef struct {
  SensorType type = SENSOR_TYPE_AUTO_DETECT; // 传感器类型
  int pin = -1;             // 传感器引脚（单总线传感器）；-1 表示使用驱动内默认引脚
  uint8_t address = 0;      // I2C 传感器地址
  float tempOffset = 0.0f;  // 温度校准偏移量
  float humOffset = 0.0f;   // 湿度校准偏移量
  unsigned long updateInterval = 60000; // 更新间隔（毫秒）

  // 报警阈值配置
  float tempMinThreshold = -40.0f;   // 温度下限报警阈值
  float tempMaxThreshold = 85.0f;    // 温度上限报警阈值
  float humidityMinThreshold = 0.0f; // 湿度下限报警阈值
  float humidityMaxThreshold = 100.0f; // 湿度上限报警阈值
  int gasThreshold = 0;    // 气体浓度报警阈值；0 表示使用驱动内默认值
  bool flameThreshold = false; // 火焰检测报警阈值
  int lightThreshold = 0;  // 光照强度报警阈值；0 表示使用驱动内默认值
} SensorConfig;

// 传感器抽象接口
class ISensorDriver {
public:
  virtual ~ISensorDriver() {}
  
  // 初始化传感器
  virtual bool init(const SensorConfig& config) = 0;
  
  // 读取传感器数据
  virtual bool readData(SensorData& data) = 0;
  
  // 校准传感器
  virtual void calibrate(float tempOffset, float humOffset) = 0;
  
  // 获取传感器类型名称
  virtual String getTypeName() const = 0;
  
  // 获取传感器类型
  virtual SensorType getType() const = 0;
  
  // 设置传感器配置
  virtual void setConfig(const SensorConfig& config) = 0;
  
  // 获取当前配置
  virtual SensorConfig getConfig() const = 0;
  
  // 检测驱动与硬件是否匹配
  virtual bool matchHardware() = 0;
};

// 传感器驱动工厂类
template <typename T>
class SensorDriverFactory {
public:
  static ISensorDriver* create() {
    return new T();
  }
};

#endif // SENSOR_DRIVER_H
