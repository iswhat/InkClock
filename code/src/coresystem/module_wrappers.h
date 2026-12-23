#ifndef MODULE_WRAPPERS_H
#define MODULE_WRAPPERS_H

/**
 * @file module_wrappers.h
 * @brief 功能模块包装器集中定义
 *
 * 背景：这些包装器原先直接定义在 main.cpp 中，导致其它编译单元
 * （如 web_server.cpp）只能拿到前向声明，无法调用 getXxxManager()。
 * 集中到独立头文件后，任何模块都可以安全地访问具体类型。
 */

#include <Arduino.h>
#include "config.h"
#include "coresystem/module_registry.h"

#if ENABLE_MESSAGE
  #include "application/message_manager.h"
  // 由 main.cpp 定义并注册进 DI 的全局实例；wrapper 不另持一份。
  extern MessageManager g_messageManager;
#endif

#if ENABLE_STOCK
  #include "application/stock_manager.h"
#endif

#if ENABLE_SCENE
  #include "application/scene_manager.h"
#endif

#if ENABLE_MESSAGE
/**
 * @brief 消息模块包装器
 */
class MessageModuleWrapper : public IModule {
public:
    MessageModuleWrapper() {}

    void init() override {
        g_messageManager.init();
    }

    void loop() override {
        g_messageManager.loop();
    }

    String getName() const override {
        return "MessageManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }

    ModuleType getModuleType() const override {
        return MODULE_TYPE_MESSAGE;
    }

    bool shouldRun() const override {
        return true;
    }

    MessageManager& getMessageManager() {
        return g_messageManager;
    }
};
#endif // ENABLE_MESSAGE

#if ENABLE_SCENE
/**
 * @brief 场景模块包装器
 */
class SceneModuleWrapper : public IModule {public:
    SceneModuleWrapper() : sceneManager() {}

    void init() override {
        sceneManager.init();
    }

    void loop() override {
        sceneManager.loop();
    }

    String getName() const override {
        return "SceneManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }

    ModuleType getModuleType() const override {
        return MODULE_TYPE_SCENE;
    }

    bool shouldRun() const override {
        return true;
    }

    SceneManager& getSceneManager() {
        return sceneManager;
    }

private:
    SceneManager sceneManager;
};
#endif // ENABLE_SCENE

#if ENABLE_STOCK
/**
 * @brief 股票模块包装器
 */
class StockModuleWrapper : public IModule {
public:
    StockModuleWrapper() : stockManager() {}

    void init() override {
        stockManager.init();
    }

    void loop() override {
        stockManager.loop();
    }

    String getName() const override {
        return "StockManager";
    }
    // 类型标记：地址等价于类型（无 RTTI，见 IModule::moduleTypeTag）
    const void* moduleTypeTag() const override { return staticTypeTag(); }
    static const void* staticTypeTag() {
      static const char tag = 0;
      return &tag;
    }

    ModuleType getModuleType() const override {
        return MODULE_TYPE_STOCK;
    }

    bool shouldRun() const override {
        return true;
    }

    StockManager& getStockManager() {
        return stockManager;
    }

private:
    StockManager stockManager;
};
#endif // ENABLE_STOCK

#endif // MODULE_WRAPPERS_H
