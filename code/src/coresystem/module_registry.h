#ifndef MODULE_REGISTRY_H
#define MODULE_REGISTRY_H

#include <Arduino.h>
#include <vector>
#include <map>
#include <memory>
#include <functional>
#include "event_bus.h"

// 模块类型枚举
enum ModuleType {
  MODULE_TYPE_DISPLAY,
  MODULE_TYPE_WIFI,
  MODULE_TYPE_TIME,
  MODULE_TYPE_LUNAR,
  MODULE_TYPE_WEATHER,
  MODULE_TYPE_SENSOR,
  MODULE_TYPE_BUTTON,
  MODULE_TYPE_FEEDBACK,
  MODULE_TYPE_POWER,
  MODULE_TYPE_WEB_SERVER,
  MODULE_TYPE_API,
  MODULE_TYPE_GEO,
  MODULE_TYPE_AUDIO,
  MODULE_TYPE_BLUETOOTH,
  MODULE_TYPE_CAMERA,
  MODULE_TYPE_STOCK,
  MODULE_TYPE_MESSAGE,
  MODULE_TYPE_PLUGIN,
  MODULE_TYPE_WEBCLIENT,
  MODULE_TYPE_FONT,
  MODULE_TYPE_FIRMWARE,
  MODULE_TYPE_TOUCH,
  MODULE_TYPE_SCENE
};

// 模块状态枚举
enum ModuleStatus {
  MODULE_STATUS_UNINITIALIZED,
  MODULE_STATUS_INITIALIZING,
  MODULE_STATUS_READY,
  MODULE_STATUS_RUNNING,
  MODULE_STATUS_ERROR,
  MODULE_STATUS_DISABLED,
  MODULE_STATUS_UNLOADED
};

// 模块信息结构
typedef struct {
  String name;
  ModuleType type;
  ModuleStatus status;
  bool enabled;
  bool loaded;
  unsigned long lastActiveTime;
  unsigned long startTime;
  int errorCount;
  void* modulePtr;
} ModuleInfo;

// 基础模块接口，所有模块都应继承自该接口
class IModule {
public:
  virtual ~IModule() {}

  // 初始化模块
  virtual void init() = 0;

  // 运行模块
  virtual void loop() {
    // 默认实现，子类可以重写
  }

  // 获取模块名称
  virtual String getName() const = 0;

  // 获取模块类型
  virtual ModuleType getModuleType() const = 0;

  // 检查模块是否需要运行
  virtual bool shouldRun() const {
    return false; // 默认不运行，需要运行的模块重写此方法返回true
  }

  // 模块类型的稳定标识。
  //
  // 为什么需要它：
  //   编译选项是 -fno-rtti，typeid / dynamic_cast 都不可用；
  //   而 ModuleRegistry::getModule<T>() 原先对所有模块做
  //   static_cast<T*>——static_cast 不校验真实类型，
  //   只要指针非空就"成功"，于是永远返回列表里的第一个模块，
  //   再被当成任意类型使用。注册多个模块后这是彻底的未定义行为。
  //
  //   这里改为比较类型标记的地址：每个 wrapper 覆写本方法，
  //   返回自己那个 staticTypeTag() 的地址。同一类型在所有编译
  //   单元里共享同一个静态局部变量（inline 成员函数的函数级
  //   static 只有一个实例），所以地址比较等价于类型比较，
  //   且不需要 RTTI。
  virtual const void* moduleTypeTag() const { return nullptr; }
};

// 通用模块包装器模板类，用于减少重复代码
// T: 具体的管理器类型（如DisplayManager, WiFiManager等）
template <typename T>
class GenericModuleWrapper : public IModule {
public:
  GenericModuleWrapper(const String& name, ModuleType type)
      : managerName(name), moduleType(type) {}

  void init() override {
    manager.init();
  }

  void loop() override {
    manager.loop();
  }

  String getName() const override {
    return managerName;
  }

  ModuleType getModuleType() const override {
    return moduleType;
  }

  // 获取包装的管理器引用
  T& getManager() {
    return manager;
  }

  const T& getManager() const {
    return manager;
  }

private:
  T manager;
  String managerName;
  ModuleType moduleType;
};

/*
 * GenericModuleWrapper使用示例：
 *
 * // 方式1：使用typedef简化类型名称
 * typedef GenericModuleWrapper<DisplayManager> DisplayModuleWrapper;
 * DisplayModuleWrapper displayModule("DisplayManager", MODULE_TYPE_DISPLAY);
 *
 * // 方式2：直接使用模板类
 * GenericModuleWrapper<WiFiManager> wifiModule("WiFiManager", MODULE_TYPE_WIFI);
 *
 * // 访问管理器
 * DisplayManager& displayManager = displayModule.getManager();
 *
 * // 旧的重复代码（可以替换）：
 * class DisplayModuleWrapper : public IModule {
 * public:
 *   void init() override { displayManager.init(); }
 *   void loop() override { displayManager.loop(); }
 *   String getName() const override { return "DisplayManager"; }
 *   ModuleType getModuleType() const override { return MODULE_TYPE_DISPLAY; }
 *   DisplayManager& getDisplayManager() { return displayManager; }
 * private:
 *   DisplayManager displayManager;
 * };
 */

// 模块注册中心类
class ModuleRegistry {
private:
  static ModuleRegistry* instance;
  
  // 模块信息列表
  std::vector<ModuleInfo> modules;
  
  // 事件总线指针
  EventBus* eventBus;
  
  // 私有构造函数
  ModuleRegistry() {
    eventBus = EventBus::getInstance();
  }
  
  // 私有方法：更新模块状态
  void updateModuleStatus(const String& moduleName, ModuleStatus status);
  
public:
  // 获取单例实例
  static ModuleRegistry* getInstance() {
    if (instance == nullptr) {
      instance = new ModuleRegistry();
    }
    return instance;
  }
  
  // 注册模块
  template <typename T>
  bool registerModule() {
    T* module = new T();
    return registerModule(module);
  }
  
  // 注册模块（使用指针）
  bool registerModule(IModule* module);
  
  // 卸载模块
  bool unregisterModule(const String& moduleName);
  
  // 加载模块
  bool loadModule(const String& moduleName);
  
  // 卸载模块
  bool unloadModule(const String& moduleName);
  
  // 启用模块
  bool enableModule(const String& moduleName);
  
  // 禁用模块
  bool disableModule(const String& moduleName);
  
  // 获取模块
  template <typename T>
  T* getModule() {
    // 按类型标记比对，而不是"指针非空就当成功"。
    // 原实现会对第一个已加载模块做 static_cast<T*> 并直接返回，
    // 类型不符时调用其虚函数等于在错误对象上操作。
    const void* want = T::staticTypeTag();
    if (want == nullptr) {
      return nullptr;
    }
    for (auto& module : modules) {
      if (module.loaded && module.enabled && module.modulePtr != nullptr &&
          static_cast<IModule*>(module.modulePtr)->moduleTypeTag() == want) {
        return static_cast<T*>(module.modulePtr);
      }
    }
    return nullptr;
  }
  
  // 根据名称获取模块
  void* getModuleByName(const String& moduleName);
  
  // 根据类型获取模块
  void* getModuleByType(ModuleType type);
  
  // 获取所有模块信息
  std::vector<ModuleInfo> getModulesInfo();
  
  // 运行所有启用的模块
  void runModules();
  
  // 清理未使用的模块
  void cleanupUnusedModules();
  
  // 初始化所有模块
  void initAllModules();
  
  // 关闭所有模块
  void shutdownAllModules();
};

// 模块注册宏
template <typename T>
void registerModule() {
  ModuleRegistry::getInstance()->registerModule<T>();
}

#endif // MODULE_REGISTRY_H
