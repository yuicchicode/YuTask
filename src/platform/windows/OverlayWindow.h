#pragma once

#include "storage/Storage.h"

#include <string>
#include <windows.h>

namespace yutask::platform::windows {

class OverlayWindow {
public:
    bool create(HINSTANCE instance, HWND owner);
    void destroy();
    void show(bool visible);
    void setText(std::wstring text);
    void applySettings(const yutask::storage::Settings& settings);
    void moveTo(const RECT& rect);
    void startBlink(int count);
    void openQuickPanel();
    void openSettingsPanel();
    void collapsePanel();
    HWND hwnd() const { return hwnd_; }
    SIZE preferredSize() const;

private:
    enum class PanelPage { Quick, Visual, Behavior, Position };

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
    LRESULT handleMessage(UINT msg, WPARAM wparam, LPARAM lparam);
    void paint();
    void paintQuickPanel(HDC hdc, const RECT& rc);
    void paintVisualPanel(HDC hdc, const RECT& rc);
    void paintBehaviorPanel(HDC hdc, const RECT& rc);
    void paintPositionPanel(HDC hdc, const RECT& rc);
    RECT controlRect() const;
    RECT gripRect() const;
    RECT tabRect(int index) const;
    RECT actionRect(int index) const;
    RECT visualModeRect(int index) const;
    RECT sliderRowRect(int index) const;
    RECT sliderTrackRect(int index) const;
    RECT colorButtonRect(int index) const;
    RECT toggleRect(int index) const;
    RECT languageButtonRect(int index) const;
    RECT positionButtonRect(int index) const;
    void toggleExpanded();
    void resizeForCurrentPanel();
    void updateSliderFromPoint(int slider, int clientX);
    int sliderPercent(int slider) const;
    int currentPositionIndex() const;
    int currentVisualModeIndex() const;
    void applyCompositionEffect();
    void updateLayerAlpha();
    void forceTopMost();

    HWND hwnd_ = nullptr;
    HWND owner_ = nullptr;
    HINSTANCE instance_ = nullptr;
    std::wstring text_ = L"YuTask · 00:00:00";
    yutask::storage::Settings settings_;
    bool hovering_ = false;
    bool dragging_ = false;
    int activeSlider_ = -1;
    POINT dragStart_{};
    RECT dragWindowStart_{};
    int blinkRemaining_ = 0;
    bool blinkOn_ = false;
    bool expanded_ = false;
    PanelPage page_ = PanelPage::Quick;
};

} // namespace yutask::platform::windows
