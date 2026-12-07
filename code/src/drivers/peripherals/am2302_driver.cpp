#include "am2302_driver.h"
#include "single_wire_probe.h"
#include "coresystem/platform_abstraction.h"

// 定义DHT引脚
#define DHT_PIN 4

AM2302Driver::AM2302Driver() : tempOffset(0.0), humOffset(0.0), initialized(false) {
  // 构造函数
#ifdef HAVE_DHT_LIB
  dht = nullptr;
#endif
}

AM2302Driver::~AM2302Driver() {
  // 析构函数，清理资源
#ifdef HAVE_DHT_LIB
  if (dht != nullptr) {
    delete dht;
    dht = nullptr;
  }
#endif
}

bool AM2302Driver::init(const SensorConfig& config) {
  this->config = config;
  
#ifdef HAVE_DHT_LIB
  // 使用配置中的引脚，或默认引脚
  int pin = (config.pin != -1) ? config.pin : DHT_PIN;
  
  // 创建DHT对象，AM2302实际上是DHT22的防水版本
  dht = new DHT(pin, DHT22);
  
  // 初始化DHT传感器
  dht->begin();
  
  initialized = true;
  return true;
#else
  DEBUG_PRINTLN("AM2302驱动: DHT库不可用");
  initialized = false;
  return false;
#endif
}

bool AM2302Driver::readData(SensorData& data) {
  if (!initialized) {
    return false;
  }
  
#ifdef HAVE_DHT_LIB
  if (dht == nullptr) {
    return false;
  }
  
  // 读取温湿度数据
  float h = dht->readHumidity();
  float t = dht->readTemperature();
  
  // 检查数据是否有效
  if (isnan(h) || isnan(t)) {
    return false;
  }
  
  // 应用校准偏移量
  t += tempOffset;
  h += humOffset;
  
  // 填充传感器数据
  data.valid = true;
  data.timestamp = platformGetMillis();
  data.temperature = t;
  data.humidity = h;
  data.motionDetected = false; // AM2302不支持人体感应
  data.gasLevel = 0; // AM2302不支持气体检测
  data.flameDetected = false; // AM2302不支持火焰检测
  data.lightLevel = 0; // AM2302不支持光照检测
  
  return true;
#else
  DEBUG_PRINTLN("AM2302驱动: 读取功能不可用");
  return false;
#endif
}

void AM2302Driver::calibrate(float tempOffset, float humOffset) {
  this->tempOffset = tempOffset;
  this->humOffset = humOffset;
}

String AM2302Driver::getTypeName() const {
  return "AM2302温湿度传感器";
}

SensorType AM2302Driver::getType() const {
  return SENSOR_TYPE_AM2302;
}

void AM2302Driver::setConfig(const SensorConfig& config) {
  this->config = config;
  
  // 如果已经初始化，重新初始化传感器
  if (initialized) {
#ifdef HAVE_DHT_LIB
    delete dht;
    dht = nullptr;
#endif
    init(config);
  }
}

SensorConfig AM2302Driver::getConfig() const {
  return config;
}

bool AM2302Driver::matchHardware() {
  DEBUG_PRINTLN("检测 AM2302 硬件匹配...");

#ifdef HAVE_DHT_LIB
  // ===== 为什么这里必须极其保守 =====
  //
  // DHT 库的 read() 里有两个没有超时的忙等循环（DHT.cpp 第 378、386 行）：
  //
  //     while ((*portInputRegister(_port) & _bit) == portState) { ... }
  //     while (digitalRead(_pin) == level) { ... }
  //
  // 引脚悬空、没有上拉、或传感器不应答时，这两个循环永远不会退出。
  // 这不是"慢"，是"卡死"——实测单个驱动 22.7 秒，而这个值本身也只是
  // 被别的东西打断的结果，不是可控的上限。
  //
  // 库改不了（重装会被覆盖），所以策略是：**让不可能成功的调用根本不发生**。
  //
  // 三道闸门，任一不过就直接判定不匹配：

  // 三道闸门统一由 SingleWireProbe 实现，见 single_wire_probe.h。
  // 只有全部通过才允许进入协议握手——否则 DHT 库会在忙等循环里卡死。
  if (!SingleWireProbe::canAttempt(config.pin, "AM2302")) {
    return false;
  }

  // 通过三道闸门后，才真正进入协议握手。
  // DHT22 上电需要约 2 秒稳定期，这一步无法省，但只做一次，
  // 且此时已经确保该引脚上有设备。
  DHT tempDht(config.pin, DHT22);
  tempDht.begin();
  platformDelay(2000);

  float h = tempDht.readHumidity();
  float t = tempDht.readTemperature();

  if (!isnan(h) && !isnan(t)) {
    DEBUG_PRINTF("AM2302 硬件匹配成功，引脚 %d\n", config.pin);
    return true;
  }

  DEBUG_PRINTF("AM2302 引脚 %d 无有效读数，判定为不匹配\n", config.pin);
  return false;
#else
  DEBUG_PRINTLN("AM2302 驱动: 硬件探测功能不可用");
  return false;
#endif
}