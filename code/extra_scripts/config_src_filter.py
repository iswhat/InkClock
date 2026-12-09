"""
按 config.h 中的 ENABLE_* 宏动态生成 build_src_filter。

为什么需要这个脚本
==================
产品设计（doc/系统二次开发说明.md 第七章、tool/generate_firmware.py）承诺：
「根据实际需求生成最简固件」「没有蓝牙模块，固件中就不用包含蓝牙相关代码」。

但实测发现这条链子在最后一环断了：
  - generate_firmware.py 确实把 ENABLE_XXX 写成 0/1；
  - 但 platformio.ini 从来没有配置过 build_src_filter，
    所以 82 个 .cpp 全部参与编译；
  - 而 51 个 ENABLE_ 宏里有 35 个在源码中没有任何 #if 消费，
    其余多数也只是语句级守卫，宏为 0 时代码仍被编译、仍被链接。

结果：临时关闭 7 个功能（股票/相机/音频/插件/消息/场景/WebClient）后，
Flash 只从 96.1% 降到 95.8%，仅省 6468 字节 —— 等于没做。

本脚本把「最后一环」接上：在构建开始时读 config.h，把宏值为 0 的模块
对应的 .cpp 直接从编译列表里剔除。这样宏开关才真正作用于固件体积。

设计原则
========
1. 只排除「整个文件都可以不要」的模块，不排除被其他模块依赖的核心文件；
2. 排除后若出现 undefined reference，说明该文件不是真正可选的，
   应把它从 MODULE_MAP 里移除，而不是加空实现掩盖问题；
3. 每个宏的值必须是明确的 0 或 1，读不到就按 1（保守：宁可不排除）。
"""

import os
import re

Import("env")

PROJECT_DIR = env.subst("$PROJECT_DIR")
CONFIG_H = os.path.join(PROJECT_DIR, "src", "coresystem", "config.h")

# 宏 -> 可以整体排除的源文件（路径相对 src/）
#
# 收录条件：该文件的功能完全由这个宏控制，且没有其它必需模块反转依赖它。
# 被排除时，引用方应通过 #if 守卫或 DI 返回 nullptr 自然降级。
MODULE_MAP = {
    "ENABLE_STOCK":     ["application/stock_manager.cpp"],
    "ENABLE_AUDIO":     ["audio_manager.cpp"],
    "ENABLE_CAMERA":    ["camera_manager.cpp"],
    "ENABLE_TOUCH":     ["touch_manager.cpp"],
    "ENABLE_BLUETOOTH": ["bluetooth_manager.cpp"],
    "ENABLE_PLUGIN":    ["coresystem/plugin_manager.cpp"],
}

# 明确**不**纳入排除的文件及原因（避免后人误加）：
#   drivers/audio_driver.cpp     —— driver_registry.h 无条件引用 AudioDriver
#   application/image_decoder.cpp —— 目前零引用，属死代码，应单独清理而非靠开关
#   plugins/example_plugin.cpp   —— 与 plugin_manager 是两套 API，需先理清关系


def read_macros(path):
    """从 config.h 读取 ENABLE_* 的数值。读不到的宏不出现在返回值里。"""
    if not os.path.exists(path):
        print("[src_filter] 警告: 找不到 %s，不做任何排除" % path)
        return {}
    text = open(path, "r", encoding="utf-8", errors="replace").read()
    result = {}
    for name, value in re.findall(r"^\s*#\s*define\s+(ENABLE_\w+)\s+(\d)\b", text, re.M):
        result[name] = int(value)
    return result


def module_is_off(macros, macro):
    """只有明确读到 0 才算关闭。缺失或非 0 一律视为开启。"""
    return macros.get(macro, 1) == 0


def build_filter():
    macros = read_macros(CONFIG_H)
    exclude = []
    for macro, files in MODULE_MAP.items():
        if module_is_off(macros, macro):
            exclude.extend(files)

    # 默认全收，再逐个排除
    filters = ["+<*>"]
    for f in exclude:
        filters.append("-<%s>" % f.replace("\\", "/"))

    if exclude:
        print("[src_filter] 按 config.h 排除 %d 个源文件:" % len(exclude))
        for f in exclude:
            print("[src_filter]   - %s" % f)
    else:
        print("[src_filter] 全部模块启用，不排除任何文件")

    return filters


env.Replace(PROJECT_SRC_FILTER=build_filter())
