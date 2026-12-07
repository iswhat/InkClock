#ifndef LAYOUT_MANAGER_H
#define LAYOUT_MANAGER_H

#include <Arduino.h>

// 复用 display_manager.h 中的 LayoutMode / LayoutConfig 定义，避免重复定义。
// 若已被包含，则直接使用；否则引入 display_manager.h。
#ifndef DISPLAY_MANAGER_H
#include "../../display_manager.h"
#endif

class LayoutManager {
private:
    LayoutConfig currentLayout;

public:
    LayoutManager();
    void setLayout(LayoutMode mode);
    LayoutConfig getLayout() const;
    void calculateLayout(int width, int height, int& leftPanelWidth, int& rightPanelWidth);
    void calculateLayout(int width, int height, uint16_t& leftPanelWidth, uint16_t& rightPanelWidth);
};

#endif // LAYOUT_MANAGER_H
