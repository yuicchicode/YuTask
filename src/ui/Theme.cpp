#include "ui/Theme.h"

namespace yutask::ui {

ThemeColors Theme::dark() { return {}; }

ThemeColors Theme::light() {
    ThemeColors c;
    c.background = RGB(245, 245, 248);
    c.surface = RGB(255, 255, 255);
    c.text = RGB(28, 28, 34);
    c.subtleText = RGB(90, 90, 100);
    c.accent = RGB(95, 70, 180);
    return c;
}

} // namespace yutask::ui
