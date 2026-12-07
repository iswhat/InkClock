// ============================================================================
// TFT_eSPI 用户配置 —— InkClock
// ============================================================================
//
// 这个文件取代 TFT_eSPI 库自带的 User_Setup.h。
// 通过 platformio.ini 里的
//   build_flags = -DUSER_SETUP_LOADED=1 -include $(PROJECT_DIR)/src/drivers/peripherals/tft_setup.h
// 强制包含，避免改动 libdeps 里的库文件（重新安装依赖就会被覆盖）。
//
// 为什么必须显式配置：
//   TFT_eSPI 不像其它库那样从构造函数收引脚，而是**编译期**通过宏决定
//   SPI 引脚、驱动 IC、屏幕方向。不配置时它沿用库内默认值（多为 ILI9341 +
//   另一套引脚），此时"能编译"但接上真实屏幕不亮——引脚对不上。
//   之前的构建日志里那条
//     #warning TOUCH_CS pin not defined
//   就是征兆：说明配置在生效，但用户配置里没写触摸引脚。

#define USER_SETUP_LOADED 1

// 哨兵宏：用于在别处静态断言本配置确实被注入到了当前翻译单元。
// 没有 instrumentation 时很难判断"配置到底生效没有"——
// 编译通过不代表引脚对不对，必须有个可验证的标记。
#define INKCLOCK_TFT_SETUP_APPLIED 1

// ---- 驱动 IC ----
#define ILI9341_DRIVER

// ---- 屏幕尺寸（ILI9341 常见为 240x320 竖屏，旋转后 320x240）----
#define TFT_WIDTH  240
#define TFT_HEIGHT 320

// ---- SPI 引脚 ----
// 与 coresystem/config.h 中的 TFT_* 宏保持一致。
// 这里必须写死数字：TFT_eSPI 在预处理阶段就用这些宏，
// 而 config.h 是运行时/编译单元级别的，来不及参与它的配置。
#define TFT_MOSI 23
#define TFT_MISO 19
#define TFT_SCLK 18
#define TFT_CS   15
#define TFT_DC   27
#define TFT_RST  -1   // -1 = 与 ESP32 复位共用
#define TFT_BL   -1   // -1 = 背光常亮（无独立控制引脚）

// ---- 字体 ----
#define LOAD_GLCD    // 内置 5x7（必需，drawString 依赖）
#define LOAD_FONT2   // 16px 无衬线
#define LOAD_FONT4   // 26px 无衬线
#define LOAD_GFXFF   // FreeFonts 支持
#define SMOOTH_FONT  // 抗锯齿

// ---- SPI 速率 ----
#define SPI_FREQUENCY  40000000   // 40MHz，ILI9341 可稳定跑到这个速率
#define SPI_READ_FREQUENCY 20000000

// ---- 不启用触摸 ----
// 本项目不用 TFT 触摸（墨水屏版本也没有触摸），
// 不定义 TOUCH_CS 即可。日志里那条 #warning 是无害提示，不是错误。
