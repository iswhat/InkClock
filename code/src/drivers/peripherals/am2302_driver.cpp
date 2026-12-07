#include "am2302_driver.h"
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
  // 原来的实现会尝试 11 个候选 GPIO，每个引脚先 delay(2000) 再读两次。
  // 没有接传感器的板子上，每个引脚读取失败还会各自阻塞数百毫秒到数秒，
  // 实测单个驱动就要 22.7 秒。启动自检里有 20 多个传感器排队，
  // 光是这一个驱动就能把整个启动拖死（仿真环境直接超时，真机上则是
  // 开机几十秒黑屏）。
  //
  // 改成只看配置里指定的引脚：
  //   - 有配置 → 只测那一个引脚，一步到位；
  //   - 没配置 → 认为「这台机器没有接这个传感器」，直接返回 false。
  //
  // 盲目扫描引脚本来也不是可靠的自动识别手段：DHT 协议没有地址，
  // 任何响应单总线时序的器件都可能被误判。宁可漏检，也不要拖死启动。

  int pin = -1;
  if (config.pin >= 0) {
    pin = config.pin;
  } else {
    SensorConfig defaults;
    pin = -1;   // 未配置引脚，不做盲扫
  }

  if (pin < 0) {
    DEBUG_PRINTLN("AM2302 未配置引脚，跳过探测");
    return false;
  }

  DHT tempDht(pin, DHT22);
  tempDht.begin();

  // DHT22 上电后需要约 2 秒稳定期，这一步无法省略，但只做一次。
  platformDelay(2000);

  float h = tempDht.readHumidity();
  float t = tempDht.readTemperature();

  if (!isnan(h) && !isnan(t)) {
    DEBUG_PRINTF("AM2302 硬件匹配成功，引脚 %d\n", pin);
    return true;
  }

  DEBUG_PRINTF("AM2302 引脚 %d 无有效读数，判定为不匹配\n", pin);
  return false;
#else
  DEBUG_PRINTLN("AM2302 驱动: 硬件探测功能不可用");
  return false;
#endif
}