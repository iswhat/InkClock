#ifndef INKCLOCK_FORWARD_POWER_MANAGER_H
#define INKCLOCK_FORWARD_POWER_MANAGER_H

// ---------------------------------------------------------------------------
// 兼容转发头
//
// 本文件原先定义了一套与 application/power_manager.h 同名、同 guard 的
// PowerManager 类：私有构造 + getInstance() + updatePowerState()，但没有
// 对应的 .cpp（getInstance / updatePowerState 全部未定义）。
//
// 两个头文件共用 POWER_MANAGER_H 这个 guard，谁先被包含谁生效：
// main.cpp 经 core_system.h 先包含到本文件，于是用的是"私有构造"那一套，
// 而 application/power_manager.cpp 单独编译时用的是自己那一套 —— 同名类
// 在不同翻译单元里有不同定义，属于 ODR 违反，链接期符号混用。
//
// 现统一到 application/power_manager.h（有完整 .cpp 实现）。
// 注意这里必须用**独立**的 include guard：若沿用 POWER_MANAGER_H，
// 本文件先把该宏定义掉，application 版的 #ifndef 判断会失败，
// 整段类定义被跳过，PowerManager 退化成 incomplete type。
// ---------------------------------------------------------------------------
#include "../application/power_manager.h"

#endif // INKCLOCK_FORWARD_POWER_MANAGER_H
