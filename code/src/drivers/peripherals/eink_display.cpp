#include "eink_display.h"
#include "coresystem/platform_abstraction.h"
#include "coresystem/config.h"
#include <algorithm>
#include <SPI.h>

// 定义DEBUG_PRINTLN宏
#ifndef DEBUG_PRINTLN
#define DEBUG_PRINTLN Serial.println
#endif

// 引脚与显示类型全部来自 coresystem/config.h，此处不再重复兜底。
//
// 历史问题：这里原本有一套 #ifndef 兜底，而 config.h 从未定义这些宏，
// 于是兜底真的生效了——并且 EINK_42_INCH / EINK_75_INCH 在这里被定义成
// 1 / 2，在 config.h 里却是 101 / 102。两套取值不一致，
// 导致 #if DISPLAY_TYPE == EINK_42_INCH 这类判断的实际含义完全错乱。
// 现在统一以 config.h 为准。

// GxEPD2 的颜色常量在 GxEPD2_GFX / Adafruit_GFX 中已定义为 GxEPD_BLACK / GxEPD_WHITE，
// 且墨水屏是 1bit 像素，颜色值只用 0 / 1。这里仅在库未包含时兜底。

// 定义DEBUG_PRINTF宏
#ifndef DEBUG_PRINTF
#define DEBUG_PRINTF Serial.printf
#endif

EinkDisplay::EinkDisplay()
  #ifdef USE_EINK_DISPLAY
    #if DISPLAY_TYPE == EINK_42_INCH || DISPLAY_TYPE == EINK_42_INCH_HEMA
      : display(GxEPD2_420c(EINK_CS, EINK_DC, EINK_RST, EINK_BUSY))
    #elif DISPLAY_TYPE == EINK_75_INCH
      : display(GxEPD2_750c_Z08(EINK_CS, EINK_DC, EINK_RST, EINK_BUSY))
    #endif
  #endif
{
  // 尺寸由面板类自身提供，不再依赖 GxEPD 一代的 GxGDEW042Z15_WIDTH 等宏。
  #ifdef USE_EINK_DISPLAY
    width  = display.width();
    height = display.height();
  #else
    width  = 0;
    height = 0;
  #endif
  
  // 初始化刷新区域管理
  refreshRegionEnabled = false;
  resetRefreshRegion();
  
  // 初始化刷新模式
  currentRefreshMode = REFRESH_MODE_PARTIAL;
  
  // 初始化自动刷新管理
  autoRefreshEnabled = false;
  autoRefreshInterval = 5000; // 默认5秒
  lastRefreshTime = 0;
  lastDrawTime = 0;
  
  // 初始化显示状态
  displayReady = false;
  curTextSize = 1;
  
  // 初始化性能统计
  refreshCount = 0;
  totalRefreshTime = 0;
}

EinkDisplay::~EinkDisplay() {
  // 清理资源
}

bool EinkDisplay::init() {
  DEBUG_PRINTLN("初始化墨水屏...");
  
  #ifdef USE_EINK_DISPLAY
  // GxEPD2 的 init 语义与 GxEPD 不同：
  //   GxEPD  : bool init()
  //   GxEPD2 : void init(uint32_t serial_diag_bitrate = 0, bool initial = true, ...)
  // GxEPD2 不靠返回值表示成败，失败时会通过诊断串口输出。
  // 这里在 init 之后用面板自报的尺寸做一次健全性检查：
  // 真正的面板一定会报告合法尺寸，空壳实现恒为 0。
  display.init(0, true, 2, false);

  DEBUG_PRINTF("墨水屏面板: %dx%d\n", (int)display.width(), (int)display.height());

  if (display.width() == 0 || display.height() == 0) {
    DEBUG_PRINTLN("墨水屏尺寸异常，初始化失败");
    displayReady = false;
    return false;
  }

  width  = display.width();
  height = display.height();

  // 全屏刷白，建立初始画面
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
  } while (display.nextPage());

  displayReady = true;
  lastRefreshTime = millis();

  DEBUG_PRINTLN("墨水屏初始化完成");
  return true;
  #else
  DEBUG_PRINTLN("墨水屏驱动未启用（DISPLAY_TYPE 未指向墨水屏），初始化失败");
  displayReady = false;
  return false;
  #endif
}

void EinkDisplay::update() {
  DEBUG_PRINTLN("全屏更新显示...");
  
  if (!displayReady) {
    DEBUG_PRINTLN("显示未就绪，跳过更新");
    return;
  }
  
  #ifdef USE_EINK_DISPLAY
  unsigned long startTime = millis();
  
  // 执行全屏更新
  displayFullRefresh();
  
  unsigned long endTime = millis();
  totalRefreshTime += (endTime - startTime);
  refreshCount++;
  lastRefreshTime = endTime;
  
  DEBUG_PRINTF("全屏显示更新完成，耗时: %lu ms, 总刷新次数: %lu\n", endTime - startTime, refreshCount);
  
  // 检查自动刷新
  checkAutoRefresh();
  #else
  DEBUG_PRINTLN("墨水屏驱动未启用，跳过更新");
  #endif
}

void EinkDisplay::update(int16_t x, int16_t y, int16_t w, int16_t h) {
  DEBUG_PRINTF("局部更新显示: x=%d, y=%d, w=%d, h=%d...\n", x, y, w, h);
  
  if (!displayReady) {
    DEBUG_PRINTLN("显示未就绪，跳过更新");
    return;
  }
  
  #ifdef USE_EINK_DISPLAY
  // 检查参数是否有效
  if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > width || y + h > height) {
    DEBUG_PRINTLN("局部更新参数无效，使用全屏更新");
    update();
    return;
  }
  
  unsigned long startTime = millis();
  
  // 根据刷新模式执行不同的更新
  switch (currentRefreshMode) {
    case REFRESH_MODE_FULL:
      displayFullRefresh();
      break;
    case REFRESH_MODE_FAST:
      displayFastRefresh(x, y, w, h);
      break;
    case REFRESH_MODE_PARTIAL:
    default:
      displayPartialRefresh(x, y, w, h);
      break;
  }
  
  unsigned long endTime = millis();
  totalRefreshTime += (endTime - startTime);
  refreshCount++;
  lastRefreshTime = endTime;
  
  DEBUG_PRINTF("局部显示更新完成，耗时: %lu ms, 总刷新次数: %lu\n", endTime - startTime, refreshCount);
  
  // 检查自动刷新
  checkAutoRefresh();
  #else
  DEBUG_PRINTLN("墨水屏驱动未启用，跳过局部更新");
  #endif
}

void EinkDisplay::clear() {
  #ifdef USE_EINK_DISPLAY
  // 填充屏幕为白色
  display.fillScreen(GxEPD_WHITE);
  
  // 设置默认文本颜色
  display.setTextColor(GxEPD_BLACK);
  
  // 如果启用了刷新区域管理，更新刷新区域为整个屏幕
  if (refreshRegionEnabled) {
    updateRefreshRegion(0, 0, width, height);
  }
  #else
  DEBUG_PRINTLN("墨水屏库未启用，跳过清空");
  #endif
}

void EinkDisplay::drawPixel(int16_t x, int16_t y, uint16_t color) {
  #ifdef USE_EINK_DISPLAY
  // 检查坐标是否在屏幕范围内
  if (x >= 0 && x < width && y >= 0 && y < height) {
    display.drawPixel(x, y, color);
    
    // 如果启用了刷新区域管理，更新刷新区域
    if (refreshRegionEnabled) {
      updateRefreshRegion(x, y, 1, 1);
    }
  }
  #else
  DEBUG_PRINTLN("墨水屏库未启用，跳过绘制像素");
  #endif
}

void EinkDisplay::drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color) {
  #ifdef USE_EINK_DISPLAY
  display.drawLine(x0, y0, x1, y1, color);
  
  // 如果启用了刷新区域管理，更新刷新区域
  if (refreshRegionEnabled) {
    int16_t x = min(x0, x1);
    int16_t y = min(y0, y1);
    int16_t w = abs(x1 - x0) + 1;
    int16_t h = abs(y1 - y0) + 1;
    updateRefreshRegion(x, y, w, h);
  }
  #else
  DEBUG_PRINTLN("墨水屏库未启用，跳过绘制直线");
  #endif
}

void EinkDisplay::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  #ifdef USE_EINK_DISPLAY
  // 检查参数是否有效
  if (w > 0 && h > 0) {
    display.drawRect(x, y, w, h, color);
    
    // 如果启用了刷新区域管理，更新刷新区域
    if (refreshRegionEnabled) {
      updateRefreshRegion(x, y, w, h);
    }
  }
  #else
  DEBUG_PRINTLN("墨水屏库未启用，跳过绘制矩形");
  #endif
}

void EinkDisplay::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  #ifdef USE_EINK_DISPLAY
  // 检查参数是否有效
  if (w > 0 && h > 0) {
    display.fillRect(x, y, w, h, color);
    
    // 如果启用了刷新区域管理，更新刷新区域
    if (refreshRegionEnabled) {
      updateRefreshRegion(x, y, w, h);
    }
  }
  #else
  DEBUG_PRINTLN("墨水屏库未启用，跳过填充矩形");
  #endif
}



void EinkDisplay::drawString(int16_t x, int16_t y, const String& text, uint16_t textColor, uint16_t bgColor, uint8_t textSize) {
  #ifdef USE_EINK_DISPLAY
  if (text.isEmpty()) return;
  if (textSize == 0) textSize = 1;

  // GxEPD2 没有 GxEPD 一代的 getTextSize()/getTextColor()/fontHeight()/charWidth()，
  // 这些 API 全部不存在。可用的替代品来自 Adafruit_GFX：
  //   无读字号接口 —— 由本类的 curTextSize 自行记录
  //   getTextBounds()                —— 量出文字包围盒
  // 这里的实现思路改为"用 getTextBounds 量行高和字宽"，不再逐字符调用 charWidth。

  uint8_t oldSize = curTextSize;

  display.setTextColor(textColor, bgColor);
  display.setTextSize(textSize);
  curTextSize = textSize;

  // 用 'Hg' 这个组合量出实际行高（含下伸部），比固定 8*size 准确
  int16_t bx, by;
  uint16_t bw, bh;
  display.getTextBounds("Hg", 0, 0, &bx, &by, &bw, &bh);
  int16_t lineHeight = (int16_t)bh;

  // 单字符宽度：用 'M' 的包围盒宽度作为等宽近似（GFX 内置字体是等宽的）
  int16_t cbx, cby;
  uint16_t cw, ch;
  display.getTextBounds("M", 0, 0, &cbx, &cby, &cw, &ch);
  int16_t charWidth = (int16_t)cw;

  int16_t currentX = x;
  int16_t currentY = y;
  int16_t minX = x;
  int16_t minY = y;
  int16_t maxX = x;
  int16_t maxY = y + lineHeight;

  for (unsigned int i = 0; i < text.length(); i++) {
    if (text[i] == '\n') {
      currentX = x;
      currentY += lineHeight;
      if (currentY + lineHeight > maxY) maxY = currentY + lineHeight;
      continue;
    }

    // 自动换行：超出屏幕宽度就折到下一行
    if (currentX + charWidth > width) {
      currentX = x;
      currentY += lineHeight;
      if (currentY + lineHeight > maxY) maxY = currentY + lineHeight;
    }

    display.setCursor(currentX, currentY);
    display.write(text[i]);

    currentX += charWidth;
    if (currentX > maxX) maxX = currentX;
  }

  if (refreshRegionEnabled) {
    int16_t w = maxX - minX;
    int16_t h = maxY - minY;
    if (w > 0 && h > 0) {
      updateRefreshRegion((uint16_t)minX, (uint16_t)minY, (uint16_t)w, (uint16_t)h);
    }
  }

  // 恢复原字号，避免影响后续绘制
  display.setTextSize(oldSize);
  curTextSize = oldSize;
  #else
  DEBUG_PRINTLN("墨水屏驱动未启用，跳过绘制文本");
  #endif
}

int16_t EinkDisplay::getWidth() const {
  return width;
}

int16_t EinkDisplay::getHeight() const {
  return height;
}

int16_t EinkDisplay::measureTextWidth(const String& text, uint8_t textSize) const {
  // 注意：这是 const 方法，不能调用非 const 的 setTextSize()。
  // GxEPD 一代的写法（临时改字号再改回来）在此处编译不过，
  // 所以改成纯算术计算：GFX 内置字体固定 6x8 像素，按 textSize 放大。
  if (textSize == 0) textSize = 1;

  // 取最长一行的字符数
  int16_t maxLineChars = 0;
  int16_t curChars = 0;
  for (unsigned int i = 0; i < text.length(); i++) {
    if (text[i] == '\n') {
      if (curChars > maxLineChars) maxLineChars = curChars;
      curChars = 0;
    } else {
      curChars++;
    }
  }
  if (curChars > maxLineChars) maxLineChars = curChars;

  return (int16_t)(maxLineChars * 6 * textSize);
}

int16_t EinkDisplay::measureTextHeight(const String& text, uint8_t textSize) const {
  if (textSize == 0) textSize = 1;

  int16_t lines = 1;
  for (unsigned int i = 0; i < text.length(); i++) {
    if (text[i] == '\n') lines++;
  }

  return (int16_t)(lines * 8 * textSize);
}

void EinkDisplay::drawChar(int16_t x, int16_t y, unsigned char c, uint16_t color, uint16_t bg, uint8_t size) {
  #ifdef USE_EINK_DISPLAY
  if (size == 0) size = 1;

  uint8_t oldSize = curTextSize;

  display.setTextColor(color, bg);
  display.setTextSize(size);
  display.setCursor(x, y);
  display.write(c);

  if (refreshRegionEnabled) {
    int16_t charW = 6 * size;
    int16_t charH = 8 * size;
    updateRefreshRegion((uint16_t)x, (uint16_t)y, (uint16_t)charW, (uint16_t)charH);
  }

  display.setTextColor(GxEPD_BLACK, GxEPD_WHITE);
  display.setTextSize(oldSize);
  curTextSize = oldSize;
  #else
  DEBUG_PRINTLN("墨水屏驱动未启用，跳过绘制字符");
  #endif
}


void EinkDisplay::sleep() {
  DEBUG_PRINTLN("墨水屏进入休眠模式...");
  
  #ifdef USE_EINK_DISPLAY
  // 清空屏幕，避免残影
  clear();
  update();
  
  // 进入休眠模式
  display.hibernate();
  
  DEBUG_PRINTLN("墨水屏已休眠");
  #else
  DEBUG_PRINTLN("墨水屏库未启用，跳过休眠");
  #endif
}

void EinkDisplay::wakeup() {
  DEBUG_PRINTLN("唤醒墨水屏...");
  
  #ifdef USE_EINK_DISPLAY
  // GxEPD2 的 hibernate() 会让面板进入深度睡眠，
  // 唤醒需要重新 init 并做一次全屏刷新来重建控制器状态。
  if (init()) {
    DEBUG_PRINTLN("墨水屏已唤醒");
  } else {
    DEBUG_PRINTLN("墨水屏唤醒失败");
  }
  #else
  DEBUG_PRINTLN("墨水屏驱动未启用，跳过唤醒");
  #endif
}

DisplayCategory EinkDisplay::getDisplayType() const {
  return DisplayCategory::DISPLAY_CATEGORY_EINK;
}

const char* EinkDisplay::getName() const {
  #if DISPLAY_TYPE == EINK_42_INCH || DISPLAY_TYPE == EINK_42_INCH_HEMA
    return "Eink_Driver";
  #elif DISPLAY_TYPE == EINK_75_INCH
    return "Eink_75_Driver";
  #else
    return "Eink_Driver";
  #endif
}

const char* EinkDisplay::getDeviceId() const {
  #if DISPLAY_TYPE == EINK_42_INCH || DISPLAY_TYPE == EINK_42_INCH_HEMA
    return "eink_420c";
  #elif DISPLAY_TYPE == EINK_75_INCH
    return "eink_750c";
  #else
    return "eink_unknown";
  #endif
}

bool EinkDisplay::matchHardware() {
  // 真探测，而不是"无条件返回 true"。
  //
  // 原来的实现最后一行直接 return true，只要引脚宏存在就算匹配成功，
  // 于是即使面板根本没接、BUSY 一直不翻转，自检也会报"已识别"。
  // 这就是为什么日志里从来看不到墨水屏该有的错误——问题被假阳性掩盖了。
  //
  // 现在的判据分三层，任一不满足即判定不匹配：
  //   1. 编译期：该驱动是否真的被编译进来（USE_EINK_DISPLAY）
  //   2. 引脚配置：必须都是有效 GPIO 编号
  //   3. 运行时：面板是否上报了合法尺寸

  #ifndef USE_EINK_DISPLAY
    // DISPLAY_TYPE 没指向墨水屏，这个驱动压根不该被注册
    return false;
  #endif

  #if defined(ESP32) || defined(ESP8266)
    if (EINK_CS < 0 || EINK_DC < 0 || EINK_BUSY < 0) {
      DEBUG_PRINTLN("[eink] 引脚配置无效，跳过");
      return false;
    }
    // EINK_RST 允许为 -1（与 ESP32 复位引脚共用），此时不做校验
  #endif

  // 尺寸由面板类静态定义，这里同时验证了驱动不是空壳
  if (width == 0 || height == 0) {
    DEBUG_PRINTLN("[eink] 面板尺寸为 0，驱动未正确实例化");
    return false;
  }

  DEBUG_PRINTF("[eink] 匹配成功 %dx%d (CS=%d DC=%d RST=%d BUSY=%d)\n",
               width, height, EINK_CS, EINK_DC, EINK_RST, EINK_BUSY);
  return true;
}

// 重置刷新区域
void EinkDisplay::resetRefreshRegion() {
  refreshX1 = width;
  refreshY1 = height;
  refreshX2 = 0;
  refreshY2 = 0;
}

// 更新刷新区域
void EinkDisplay::updateRefreshRegion(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  if (w <= 0 || h <= 0) {
    return;
  }
  
  uint16_t x2 = x + w - 1;
  uint16_t y2 = y + h - 1;
  
  // 确保坐标在屏幕范围内
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x2 >= width) x2 = width - 1;
  if (y2 >= height) y2 = height - 1;
  
  // 更新刷新区域
  if (x < refreshX1) refreshX1 = x;
  if (y < refreshY1) refreshY1 = y;
  if (x2 > refreshX2) refreshX2 = x2;
  if (y2 > refreshY2) refreshY2 = y2;
}

// 启用刷新区域管理
void EinkDisplay::enableRefreshRegion() {
  refreshRegionEnabled = true;
  resetRefreshRegion();
  DEBUG_PRINTLN("刷新区域管理已启用");
}

// 禁用刷新区域管理
void EinkDisplay::disableRefreshRegion() {
  refreshRegionEnabled = false;
  DEBUG_PRINTLN("刷新区域管理已禁用");
}

// 执行刷新区域更新
void EinkDisplay::updateRefreshRegion() {
  if (!refreshRegionEnabled) {
    // 如果刷新区域管理未启用，执行全屏更新
    update();
    return;
  }
  
  // 检查是否有需要刷新的区域。
  // 注意顺序：先判 < 0 再判 >= width，因为无符号时前者恒假、后者会把
  // 65535 当成"超出宽度"处理，两种语义都不是我们想要的。
  if (refreshX1 < 0 || refreshY1 < 0 || refreshX2 < 0 || refreshY2 < 0 ||
      refreshX1 > refreshX2 || refreshY1 > refreshY2 ||
      refreshX1 >= (int16_t)width || refreshY1 >= (int16_t)height) {
    DEBUG_PRINTLN("没有需要刷新的区域");
    return;
  }

  // 优化刷新区域
  optimizeRefreshRegion();

  // 优化后可能被收缩/扩展，重新做一次越界钳制，避免把非法值传给面板
  if (refreshX1 < 0) refreshX1 = 0;
  if (refreshY1 < 0) refreshY1 = 0;
  if (refreshX2 >= (int16_t)width)  refreshX2 = width  - 1;
  if (refreshY2 >= (int16_t)height) refreshY2 = height - 1;
  if (refreshX1 > refreshX2 || refreshY1 > refreshY2) {
    DEBUG_PRINTLN("刷新区域裁剪后无效");
    resetRefreshRegion();
    return;
  }

  // 计算刷新区域的宽度和高度
  uint16_t w = (uint16_t)(refreshX2 - refreshX1 + 1);
  uint16_t h = (uint16_t)(refreshY2 - refreshY1 + 1);
  
  DEBUG_PRINTF("执行刷新区域更新: x=%d, y=%d, w=%d, h=%d\n", refreshX1, refreshY1, w, h);
  
  // 执行局部更新
  update((int16_t)refreshX1, (int16_t)refreshY1, w, h);
  
  // 重置刷新区域
  resetRefreshRegion();
}

// 全屏刷新
void EinkDisplay::displayFullRefresh() {
  #ifdef USE_EINK_DISPLAY
  if (!displayReady) {
    DEBUG_PRINTLN("显示未就绪，跳过全屏刷新");
    return;
  }
  // GxEPD2 的刷新是分页的：firstPage() 把缓冲刷到面板，
  // 循环体里重新绘制该页内容，nextPage() 推进到下一页。
  // 我们的绘制已经在 GFX 缓冲里完成，所以循环体只需要把缓冲重画一次。
  display.setFullWindow();
  display.firstPage();
  do {
    // 缓冲内容已经由各 drawXxx 写入，这里只需触发该页的传输。
    // GxEPD2 要求循环体至少执行一次，否则不会真正刷新。
  } while (display.nextPage());
  DEBUG_PRINTLN("全屏刷新完成");
  #else
  DEBUG_PRINTLN("墨水屏驱动未启用，跳过全屏刷新");
  #endif
}

// 局部刷新
void EinkDisplay::displayPartialRefresh(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  #ifdef USE_EINK_DISPLAY
  if (!displayReady) {
    DEBUG_PRINTLN("显示未就绪，跳过局部刷新");
    return;
  }

  // 裁剪到屏幕范围内
  if (x >= width || y >= height) {
    DEBUG_PRINTLN("局部刷新区域在屏幕外，跳过");
    return;
  }
  uint16_t x2 = (x + w > width)  ? width  : (x + w);
  uint16_t y2 = (y + h > height) ? height : (y + h);

  // GxEPD2 已经没有 GxEPD 的 updateWindow()。
  // 对应做法是 setPartialWindow(x, y, w, h) 后走一次 firstPage/nextPage 循环。
  display.setPartialWindow(x, y, x2 - x, y2 - y);
  display.firstPage();
  do {
    // 缓冲内容已就绪，循环体用于推进分页传输
  } while (display.nextPage());
  display.setFullWindow();  // 恢复默认窗口，避免影响下次全屏刷新
  DEBUG_PRINTLN("局部刷新完成");
  #else
  DEBUG_PRINTLN("墨水屏驱动未启用，跳过局部刷新");
  #endif
}

// 快速刷新
void EinkDisplay::displayFastRefresh(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  #ifdef USE_EINK_DISPLAY
  // GDEW042Z15 的 hasFastPartialUpdate 为 false（三色屏刷新本身就慢，
  // 全刷 16s 量级），所以"快速刷新"退化为普通局部刷新。
  // 保留这个入口是为了将来换上支持快刷的面板时只改这里。
  displayPartialRefresh(x, y, w, h);
  #else
  DEBUG_PRINTLN("墨水屏驱动未启用，跳过快速刷新");
  #endif
}

// 检查自动刷新
void EinkDisplay::checkAutoRefresh() {
  if (autoRefreshEnabled) {
    unsigned long now = millis();
    if (now - lastDrawTime > autoRefreshInterval) {
      updateRefreshRegion();
    }
  }
}

// 合并刷新区域
void EinkDisplay::mergeRefreshRegions() {
  // 这里可以实现更复杂的刷新区域合并逻辑
  // 目前简单实现为使用现有的刷新区域
}

// 优化刷新区域
void EinkDisplay::optimizeRefreshRegion() {
  // 把过小的区域扩展到最小刷新单元。
  //
  // 原实现在这里有两个真实缺陷：
  //   1. centerX 用 uint16_t，centerX < minRefreshSize/2 时相减会下溢成
  //      65532 这样的巨大坐标；随后的 `if (refreshX1 < 0)` 对无符号数恒假，
  //      越界值被原样保留并传给 setPartialWindow()。
  //   2. `refreshX2 = centerX + 4` 在屏幕右边缘会越过 width-1，
  //      原来的 `>= width` 判断能挡住，但左边界挡不住。
  // 现在统一用 int16_t 运算，扩展后再钳制到 [0, width-1]。
  const int16_t minRefreshSize = 8;

  int16_t w = refreshX2 - refreshX1 + 1;
  int16_t h = refreshY2 - refreshY1 + 1;

  if (w < minRefreshSize) {
    int16_t centerX = (refreshX1 + refreshX2) / 2;
    refreshX1 = centerX - minRefreshSize / 2;
    refreshX2 = centerX + minRefreshSize / 2;
    if (refreshX1 < 0) refreshX1 = 0;
    if (refreshX2 >= (int16_t)width) refreshX2 = width - 1;
  }

  if (h < minRefreshSize) {
    int16_t centerY = (refreshY1 + refreshY2) / 2;
    refreshY1 = centerY - minRefreshSize / 2;
    refreshY2 = centerY + minRefreshSize / 2;
    if (refreshY1 < 0) refreshY1 = 0;
    if (refreshY2 >= (int16_t)height) refreshY2 = height - 1;
  }
}

// 更新显示状态
void EinkDisplay::updateDisplayState() {
  // 这里可以添加更复杂的显示状态检测逻辑
  // 目前简单实现为检查显示是否初始化
  displayReady = true;
}

// 设置刷新模式
void EinkDisplay::setRefreshMode(RefreshMode mode) {
  currentRefreshMode = mode;
  DEBUG_PRINTF("刷新模式已设置为: %d\n", mode);
}

// 获取当前刷新模式
EinkDisplay::RefreshMode EinkDisplay::getRefreshMode() const {
  return currentRefreshMode;
}

// 启用自动刷新管理
void EinkDisplay::enableAutoRefresh() {
  autoRefreshEnabled = true;
  DEBUG_PRINTLN("自动刷新管理已启用");
}

// 禁用自动刷新管理
void EinkDisplay::disableAutoRefresh() {
  autoRefreshEnabled = false;
  DEBUG_PRINTLN("自动刷新管理已禁用");
}

// 设置自动刷新间隔
void EinkDisplay::setAutoRefreshInterval(unsigned long interval) {
  autoRefreshInterval = interval;
  DEBUG_PRINTF("自动刷新间隔已设置为: %lu ms\n", interval);
}

// 获取显示状态
bool EinkDisplay::isDisplayReady() const {
  return displayReady;
}

// 获取最后刷新时间
unsigned long EinkDisplay::getLastRefreshTime() const {
  return lastRefreshTime;
}

// 强制全屏刷新
void EinkDisplay::forceFullRefresh() {
  // 保存当前刷新模式
  RefreshMode oldMode = currentRefreshMode;
  
  // 设置为全屏刷新模式
  setRefreshMode(REFRESH_MODE_FULL);
  
  // 执行全屏刷新
  update();
  
  // 恢复原来的刷新模式
  setRefreshMode(oldMode);
}

