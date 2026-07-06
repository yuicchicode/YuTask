#pragma once

#include <windows.h>

namespace yutask::ui {

struct ThemeColors {
    COLORREF background = RGB(18, 18, 22);
    COLORREF surface = RGB(28, 28, 34);
    COLORREF text = RGB(230, 230, 235);
    COLORREF subtleText = RGB(160, 160, 170);
    COLORREF accent = RGB(180, 150, 255);
};

class Theme {
public:
    static ThemeColors dark();
    static ThemeColors light();
};

} // namespace yutask::ui
