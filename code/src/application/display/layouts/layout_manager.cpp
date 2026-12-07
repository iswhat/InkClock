#include "layout_manager.h"

LayoutManager::LayoutManager() {
    currentLayout.mode = LAYOUT_MODE_STANDARD;
    currentLayout.leftPanelRatio = 0.45f;   // 左侧面板比例 45%
    currentLayout.rightPanelRatio = 0.55f;  // 右侧面板比例 55%
    currentLayout.fontSize = 12;            // 基础字体大小
    currentLayout.spacing = 8;              // 元素间距
    currentLayout.showBorders = false;      // 默认不显示边框
    currentLayout.orientation = ORIENTATION_HORIZONTAL;
    currentLayout.screenSize = SCREEN_SIZE_7_5_INCH;
}

void LayoutManager::setLayout(LayoutMode mode) {
    currentLayout.mode = mode;
}

LayoutConfig LayoutManager::getLayout() const {
    return currentLayout;
}

void LayoutManager::calculateLayout(int width, int height, int& leftPanelWidth, int& rightPanelWidth) {
    // 初始化分屏布局参数 - 根据屏幕宽度动态调整
    // 小屏幕（< 600像素）：左侧面板宽度约为总宽度的1/2
    // 大屏幕（>= 600像素）：左侧面板宽度约为总宽度的1/3
    (void)height;
    if (width < 600) {
        leftPanelWidth = width / 2;
    } else {
        leftPanelWidth = width / 3;
    }
    rightPanelWidth = width - leftPanelWidth;
}

void LayoutManager::calculateLayout(int width, int height, uint16_t& leftPanelWidth, uint16_t& rightPanelWidth) {
    int l = 0;
    int r = 0;
    calculateLayout(width, height, l, r);
    leftPanelWidth = static_cast<uint16_t>(l);
    rightPanelWidth = static_cast<uint16_t>(r);
}
