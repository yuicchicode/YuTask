#include "platform/windows/OverlayWindow.h"

#include "platform/windows/WindowMessages.h"

#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>
#include <array>
#include <cwctype>

namespace yutask::platform::windows {
namespace {

int clampInt(int value, int minValue, int maxValue) {
    return std::max(minValue, std::min(maxValue, value));
}

const wchar_t* positionKeyFromIndex(int index) {
    switch (index) {
    case 0: return L"left_top";
    case 1: return L"left_middle";
    case 2: return L"left_bottom";
    case 3: return L"right_top";
    case 4: return L"right_middle";
    case 5: return L"right_bottom";
    case 6: return L"top_middle";
    case 7: return L"bottom_middle";
    case 8: return L"manual";
    default: return L"right_top";
    }
}

int positionIndexFromKey(const std::wstring& key) {
    for (int i = 0; i < 9; ++i) {
        if (key == positionKeyFromIndex(i)) return i;
    }
    return 3;
}

void drawRoundBorder(HDC hdc, RECT rc, int radius, COLORREF fill, COLORREF stroke) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, stroke);
    HGDIOBJ oldBrush = SelectObject(hdc, brush);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);
}

void drawTextIn(HDC hdc, const std::wstring& text, RECT rc, UINT flags) {
    DrawTextW(hdc, text.c_str(), -1, &rc, flags);
}

std::wstring percentText(int value) {
    return std::to_wstring(clampInt(value, 0, 100)) + L"%";
}

int hexValue(wchar_t c) {
    if (c >= L'0' && c <= L'9') return c - L'0';
    c = static_cast<wchar_t>(std::towupper(c));
    if (c >= L'A' && c <= L'F') return 10 + (c - L'A');
    return -1;
}

COLORREF colorFromHex(const std::wstring& value, COLORREF fallback) {
    if (value.size() != 7 || value[0] != L'#') return fallback;
    int digits[6]{};
    for (int i = 0; i < 6; ++i) {
        digits[i] = hexValue(value[static_cast<std::size_t>(i + 1)]);
        if (digits[i] < 0) return fallback;
    }
    const int r = digits[0] * 16 + digits[1];
    const int g = digits[2] * 16 + digits[3];
    const int b = digits[4] * 16 + digits[5];
    return RGB(r, g, b);
}

COLORREF blendToward(COLORREF base, COLORREF target, int percent) {
    percent = clampInt(percent, 0, 100);
    const int inv = 100 - percent;
    const int r = (GetRValue(base) * inv + GetRValue(target) * percent) / 100;
    const int g = (GetGValue(base) * inv + GetGValue(target) * percent) / 100;
    const int b = (GetBValue(base) * inv + GetBValue(target) * percent) / 100;
    return RGB(r, g, b);
}

DWORD accentGradientColor(COLORREF color, BYTE alpha) {
    // SetWindowCompositionAttribute expects ABGR: 0xAABBGGRR.
    return (static_cast<DWORD>(alpha) << 24) |
        (static_cast<DWORD>(GetBValue(color)) << 16) |
        (static_cast<DWORD>(GetGValue(color)) << 8) |
        static_cast<DWORD>(GetRValue(color));
}

const wchar_t* visualModeKeyFromIndex(int index) {
    switch (index) {
    case 0: return L"solid";
    case 1: return L"blur";
    case 2: return L"acrylic";
    default: return L"acrylic";
    }
}

int visualModeIndexFromKey(const std::wstring& key) {
    for (int i = 0; i < 3; ++i) {
        if (key == visualModeKeyFromIndex(i)) return i;
    }
    return 2;
}

const wchar_t* tr(const yutask::storage::Settings& settings, const wchar_t* en, const wchar_t* pt) {
    return settings.language == L"pt" ? pt : en;
}

const wchar_t* languageKeyFromIndex(int index) {
    return index == 1 ? L"pt" : L"en";
}

int languageIndexFromKey(const std::wstring& key) {
    return key == L"pt" ? 1 : 0;
}

} // namespace

bool OverlayWindow::create(HINSTANCE instance, HWND owner) {
    instance_ = instance;
    owner_ = owner;

    WNDCLASSW wc{};
    wc.lpfnWndProc = OverlayWindow::WndProc;
    wc.hInstance = instance_;
    wc.lpszClassName = L"YuTaskOverlayWindow";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    const SIZE size = preferredSize();
    hwnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        wc.lpszClassName,
        L"YuTask Overlay",
        WS_POPUP,
        80,
        80,
        size.cx,
        size.cy,
        nullptr,
        nullptr,
        instance_,
        this);

    if (!hwnd_) return false;

    updateLayerAlpha();
    applyCompositionEffect();
    forceTopMost();
    return true;
}

void OverlayWindow::destroy() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void OverlayWindow::show(bool visible) {
    if (!hwnd_) return;
    ShowWindow(hwnd_, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
    if (visible) forceTopMost();
}

void OverlayWindow::setText(std::wstring text) {
    text_ = std::move(text);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void OverlayWindow::applySettings(const yutask::storage::Settings& settings) {
    settings_ = settings;
    if (!hwnd_) return;
    updateLayerAlpha();
    applyCompositionEffect();
    SetWindowPos(hwnd_, settings_.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void OverlayWindow::moveTo(const RECT& rect) {
    if (!hwnd_) return;
    SetWindowPos(hwnd_, settings_.alwaysOnTop ? HWND_TOPMOST : nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void OverlayWindow::startBlink(int count) {
    if (!hwnd_) return;
    blinkRemaining_ = count * 2;
    blinkOn_ = false;
    SetTimer(hwnd_, 1, 180, nullptr);
}

void OverlayWindow::openQuickPanel() {
    if (!hwnd_) return;
    expanded_ = true;
    page_ = PanelPage::Quick;
    resizeForCurrentPanel();
}

void OverlayWindow::openSettingsPanel() {
    if (!hwnd_) return;
    expanded_ = true;
    page_ = PanelPage::Visual;
    resizeForCurrentPanel();
}

void OverlayWindow::collapsePanel() {
    if (!hwnd_) return;
    expanded_ = false;
    resizeForCurrentPanel();
}

SIZE OverlayWindow::preferredSize() const {
    if (!expanded_) return SIZE{ 260, 40 };
    switch (page_) {
    case PanelPage::Quick: return SIZE{ 430, 306 };
    case PanelPage::Visual: return SIZE{ 430, 440 };
    case PanelPage::Behavior: return SIZE{ 430, 432 };
    case PanelPage::Position: return SIZE{ 430, 386 };
    }
    return SIZE{ 430, 306 };
}

LRESULT CALLBACK OverlayWindow::WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<OverlayWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
        self = reinterpret_cast<OverlayWindow*>(cs->lpCreateParams);
        if (!self) return FALSE;
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    return self ? self->handleMessage(msg, wparam, lparam) : DefWindowProcW(hwnd, msg, wparam, lparam);
}

LRESULT OverlayWindow::handleMessage(UINT msg, WPARAM wparam, LPARAM lparam) {
    switch (msg) {
    case WM_NCHITTEST: {
        POINT pt{ GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
        ScreenToClient(hwnd_, &pt);
        RECT control = controlRect();
        RECT grip = gripRect();

        if (expanded_) return HTCLIENT;
        if (!settings_.clickThrough) return HTCLIENT;
        if (PtInRect(&control, pt)) return HTCLIENT;
        if (settings_.overlayPosition == L"manual" && PtInRect(&grip, pt)) return HTCLIENT;
        return HTTRANSPARENT;
    }
    case WM_MOUSEMOVE: {
        if (!hovering_) {
            hovering_ = true;
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd_, 0 };
            TrackMouseEvent(&tme);
            updateLayerAlpha();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }

        POINT pt{ GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
        if (activeSlider_ >= 0) {
            updateSliderFromPoint(activeSlider_, pt.x);
            return 0;
        }

        if (dragging_) {
            POINT current{};
            GetCursorPos(&current);
            const int dx = current.x - dragStart_.x;
            const int dy = current.y - dragStart_.y;
            SetWindowPos(hwnd_, nullptr, dragWindowStart_.left + dx, dragWindowStart_.top + dy, 0, 0,
                SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        hovering_ = false;
        updateLayerAlpha();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN: {
        POINT pt{ GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
        RECT control = controlRect();
        RECT grip = gripRect();
        if (PtInRect(&control, pt)) {
            toggleExpanded();
            return 0;
        }

        if (expanded_) {
            for (int tab = 0; tab < 4; ++tab) {
                RECT tr = tabRect(tab);
                if (PtInRect(&tr, pt)) {
                    page_ = static_cast<PanelPage>(tab);
                    resizeForCurrentPanel();
                    return 0;
                }
            }

            if (page_ == PanelPage::Quick) {
                for (int i = 0; i < 6; ++i) {
                    RECT button = actionRect(i);
                    if (PtInRect(&button, pt)) {
                        if (i == 5) {
                            openSettingsPanel();
                            return 0;
                        }
                        const UINT messages[] = {
                            WM_YUTASK_OVERLAY_QUICK_STOPWATCH,
                            WM_YUTASK_OVERLAY_QUICK_COUNTDOWN,
                            WM_YUTASK_OVERLAY_PLAY_PAUSE,
                            WM_YUTASK_OVERLAY_FINISH,
                            WM_YUTASK_OVERLAY_PAUSE_ALL
                        };
                        PostMessageW(owner_, messages[i], 0, 0);
                        return 0;
                    }
                }
            } else if (page_ == PanelPage::Visual) {
                for (int i = 0; i < 3; ++i) {
                    RECT mode = visualModeRect(i);
                    if (PtInRect(&mode, pt)) {
                        PostMessageW(owner_, WM_YUTASK_OVERLAY_SET_VISUAL_MODE, static_cast<WPARAM>(i), 0);
                        return 0;
                    }
                }
                for (int i = 0; i < 3; ++i) {
                    RECT row = sliderRowRect(i);
                    if (PtInRect(&row, pt)) {
                        activeSlider_ = i;
                        SetCapture(hwnd_);
                        updateSliderFromPoint(i, pt.x);
                        return 0;
                    }
                }
                for (int i = 0; i < 4; ++i) {
                    RECT color = colorButtonRect(i);
                    if (PtInRect(&color, pt)) {
                        PostMessageW(owner_, WM_YUTASK_OVERLAY_CYCLE_COLOR, static_cast<WPARAM>(i), 0);
                        return 0;
                    }
                }
            } else if (page_ == PanelPage::Behavior) {
                for (int i = 0; i < 2; ++i) {
                    RECT lang = languageButtonRect(i);
                    if (PtInRect(&lang, pt)) {
                        PostMessageW(owner_, WM_YUTASK_OVERLAY_SET_LANGUAGE, static_cast<WPARAM>(i), 0);
                        return 0;
                    }
                }
                for (int i = 0; i < 4; ++i) {
                    RECT toggle = toggleRect(i);
                    if (PtInRect(&toggle, pt)) {
                        const UINT messages[] = {
                            WM_YUTASK_OVERLAY_TOGGLE_CLICK_THROUGH,
                            WM_YUTASK_OVERLAY_TOGGLE_HOVER_BOOST,
                            WM_YUTASK_OVERLAY_TOGGLE_ALWAYS_TOP,
                            WM_YUTASK_OVERLAY_TOGGLE_FULLSCREEN
                        };
                        PostMessageW(owner_, messages[i], 0, 0);
                        return 0;
                    }
                }
            } else if (page_ == PanelPage::Position) {
                for (int i = 0; i < 9; ++i) {
                    RECT pos = positionButtonRect(i);
                    if (PtInRect(&pos, pt)) {
                        PostMessageW(owner_, WM_YUTASK_OVERLAY_SET_POSITION, static_cast<WPARAM>(i), 0);
                        return 0;
                    }
                }
            }
        }

        const bool canDrag = settings_.overlayPosition == L"manual" && (PtInRect(&grip, pt) || (!settings_.clickThrough && !expanded_));
        if (canDrag) {
            dragging_ = true;
            SetCapture(hwnd_);
            GetCursorPos(&dragStart_);
            GetWindowRect(hwnd_, &dragWindowStart_);
            return 0;
        }
        return 0;
    }
    case WM_LBUTTONUP:
        if (activeSlider_ >= 0) {
            activeSlider_ = -1;
            ReleaseCapture();
            return 0;
        }
        if (dragging_) {
            dragging_ = false;
            ReleaseCapture();
            PostMessageW(owner_, WM_YUTASK_OVERLAY_DRAGGED, 0, 0);
        }
        return 0;
    case WM_TIMER:
        if (wparam == 1) {
            blinkOn_ = !blinkOn_;
            --blinkRemaining_;
            if (blinkRemaining_ <= 0) {
                KillTimer(hwnd_, 1);
                blinkOn_ = false;
            }
            updateLayerAlpha();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    case WM_WINDOWPOSCHANGING:
        if (settings_.alwaysOnTop) {
            auto* pos = reinterpret_cast<WINDOWPOS*>(lparam);
            pos->hwndInsertAfter = HWND_TOPMOST;
        }
        return DefWindowProcW(hwnd_, msg, wparam, lparam);
    case WM_PAINT:
        paint();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    default:
        return DefWindowProcW(hwnd_, msg, wparam, lparam);
    }
}

void OverlayWindow::paint() {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd_, &ps);
    RECT rc{};
    GetClientRect(hwnd_, &rc);

    const COLORREF bgColor = colorFromHex(settings_.backgroundColor, RGB(14, 14, 18));
    const COLORREF rawTextColor = colorFromHex(settings_.textColor, RGB(244, 244, 250));
    const COLORREF accentColor = colorFromHex(settings_.accentColor, RGB(124, 92, 255));
    const COLORREF borderColor = colorFromHex(settings_.borderColor, RGB(255, 255, 255));
    const bool compositionActive = settings_.visualMode != L"solid" && settings_.blurEnabled && settings_.blurStrength > 0;

    // The compact counter can rely on the Windows glass/acrylic backdrop, but the expanded
    // popup must always paint a real readable surface. Otherwise text may sit directly over
    // a busy desktop/game background and look broken.
    if (expanded_ || !compositionActive || blinkOn_) {
        HBRUSH bg = CreateSolidBrush(blinkOn_ ? RGB(120, 52, 52) : bgColor);
        FillRect(hdc, &rc, bg);
        DeleteObject(bg);
    }

    HPEN border = CreatePen(PS_SOLID, 1, blinkOn_ ? RGB(210, 96, 96) : blendToward(bgColor, borderColor, 34));
    HGDIOBJ oldPen = SelectObject(hdc, border);
    HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, expanded_ ? 16 : 10, expanded_ ? 16 : 10);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(border);

    SetBkMode(hdc, TRANSPARENT);
    const COLORREF effectiveTextColor = blendToward(bgColor, rawTextColor,
        clampInt(static_cast<int>(settings_.textOpacity * 100.0 + 0.5), 0, 100));
    SetTextColor(hdc, blinkOn_ ? RGB(255, 255, 255) : effectiveTextColor);
    HFONT timerFont = CreateFontW(-14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT smallFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(hdc, timerFont);

    const bool showHandles = hovering_ || settings_.overlayPosition == L"manual" || expanded_;

    RECT textRect = rc;
    textRect.left += settings_.overlayPosition == L"manual" ? 44 : 12;
    textRect.top = 0;
    textRect.bottom = expanded_ ? 42 : rc.bottom;
    textRect.right -= showHandles ? 44 : 12;
    DrawTextW(hdc, text_.c_str(), -1, &textRect, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

    if (settings_.overlayPosition == L"manual") {
        RECT grip = gripRect();
        HBRUSH gb = CreateSolidBrush(hovering_ || expanded_ ? blendToward(bgColor, accentColor, 18) : blendToward(bgColor, RGB(0, 0, 0), 10));
        FillRect(hdc, &grip, gb);
        DeleteObject(gb);
        SetTextColor(hdc, blendToward(bgColor, rawTextColor, 70));
        DrawTextW(hdc, L"⋮⋮", -1, &grip, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    if (showHandles) {
        RECT ctrl = controlRect();
        HBRUSH cb = CreateSolidBrush(expanded_ ? blendToward(bgColor, accentColor, 38) : blendToward(bgColor, accentColor, 20));
        FillRect(hdc, &ctrl, cb);
        DeleteObject(cb);
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextW(hdc, expanded_ ? L"×" : L"⚙", -1, &ctrl, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    if (expanded_) {
        SelectObject(hdc, smallFont);
        SetTextColor(hdc, RGB(176, 176, 188));
        const wchar_t* tabLabels[] = {
            tr(settings_, L"Tasks", L"Tarefas"),
            tr(settings_, L"Visual", L"Visual"),
            tr(settings_, L"System", L"Sistema"),
            tr(settings_, L"Position", L"Posição")
        };
        for (int i = 0; i < 4; ++i) {
            RECT tr = tabRect(i);
            const bool active = static_cast<int>(page_) == i;
            drawRoundBorder(hdc, tr, 10,
                active ? RGB(48, 48, 62) : RGB(24, 24, 31),
                active ? RGB(86, 86, 106) : RGB(44, 44, 56));
            SetTextColor(hdc, active ? RGB(246, 246, 252) : RGB(166, 166, 180));
            DrawTextW(hdc, tabLabels[i], -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        if (page_ == PanelPage::Quick) paintQuickPanel(hdc, rc);
        else if (page_ == PanelPage::Visual) paintVisualPanel(hdc, rc);
        else if (page_ == PanelPage::Behavior) paintBehaviorPanel(hdc, rc);
        else paintPositionPanel(hdc, rc);
    }

    SelectObject(hdc, oldFont);
    DeleteObject(timerFont);
    DeleteObject(smallFont);
    EndPaint(hwnd_, &ps);
}

void OverlayWindow::paintQuickPanel(HDC hdc, const RECT& rc) {
    HFONT buttonFont = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT smallFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    HGDIOBJ oldFont = SelectObject(hdc, smallFont);
    SetTextColor(hdc, RGB(176, 176, 188));
    RECT hint{ 16, 82, rc.right - 16, 104 };
    DrawTextW(hdc, tr(settings_, L"Quick panel attached to the timer", L"Painel rápido acoplado ao contador"), -1, &hint, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const wchar_t* labels[] = {
        tr(settings_, L"+ Stopwatch", L"+ Cronômetro"),
        L"+ 25 min",
        L"Play / Pause",
        tr(settings_, L"Finish", L"Finalizar"),
        tr(settings_, L"Pause all", L"Pausar tudo"),
        tr(settings_, L"Settings", L"Configurações")
    };
    for (int i = 0; i < 6; ++i) {
        RECT b = actionRect(i);
        drawRoundBorder(hdc, b, 10, i == 5 ? RGB(42, 42, 54) : RGB(31, 31, 40), i == 5 ? RGB(90, 90, 112) : RGB(58, 58, 72));
        SelectObject(hdc, buttonFont);
        SetTextColor(hdc, i == 5 ? RGB(210, 210, 228) : RGB(238, 238, 246));
        DrawTextW(hdc, labels[i], -1, &b, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    SelectObject(hdc, smallFont);
    SetTextColor(hdc, RGB(144, 144, 158));
    RECT meta{ 16, rc.bottom - 34, rc.right - 16, rc.bottom - 12 };
    std::wstring metaText = L"BG " + percentText(static_cast<int>(settings_.backgroundOpacity * 100.0 + 0.5)) +
        std::wstring(tr(settings_, L" · Text ", L" · Texto ")) + percentText(static_cast<int>(settings_.textOpacity * 100.0 + 0.5)) +
        std::wstring(L" · Blur ") + percentText(settings_.blurStrength);
    DrawTextW(hdc, metaText.c_str(), -1, &meta, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    SelectObject(hdc, oldFont);
    DeleteObject(buttonFont);
    DeleteObject(smallFont);
}

void OverlayWindow::paintVisualPanel(HDC hdc, const RECT& rc) {
    const COLORREF bgColor = colorFromHex(settings_.backgroundColor, RGB(14, 14, 18));
    const COLORREF rawTextColor = colorFromHex(settings_.textColor, RGB(244, 244, 250));
    const COLORREF accentColor = colorFromHex(settings_.accentColor, RGB(124, 92, 255));
    const COLORREF borderColor = colorFromHex(settings_.borderColor, RGB(255, 255, 255));
    const COLORREF textColor = blendToward(bgColor, rawTextColor,
        clampInt(static_cast<int>(settings_.textOpacity * 100.0 + 0.5), 0, 100));

    HFONT titleFont = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT smallFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    HGDIOBJ oldFont = SelectObject(hdc, titleFont);
    SetTextColor(hdc, textColor);
    RECT visualTitle{ 18, 88, rc.right - 18, 112 };
    DrawTextW(hdc, tr(settings_, L"Overlay visual", L"Visual do overlay"), -1, &visualTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const wchar_t* modeLabels[] = { tr(settings_, L"Light", L"Leve"), L"Blur", L"Acrylic" };
    const int selectedMode = currentVisualModeIndex();
    for (int i = 0; i < 3; ++i) {
        RECT b = visualModeRect(i);
        const bool active = i == selectedMode;
        drawRoundBorder(hdc, b, 10,
            active ? blendToward(bgColor, accentColor, 54) : blendToward(bgColor, rawTextColor, 8),
            active ? accentColor : blendToward(bgColor, borderColor, 26));
        SelectObject(hdc, smallFont);
        SetTextColor(hdc, textColor);
        DrawTextW(hdc, modeLabels[i], -1, &b, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    const wchar_t* sliderLabels[] = { tr(settings_, L"Background opacity", L"Translúcido do fundo"), tr(settings_, L"Text strength", L"Força do texto"), tr(settings_, L"Blur strength", L"Força do blur") };
    for (int i = 0; i < 3; ++i) {
        const int pct = sliderPercent(i);
        RECT row = sliderRowRect(i);
        RECT label{ row.left, row.top, row.left + 190, row.top + 22 };
        RECT value{ row.right - 54, row.top, row.right, row.top + 22 };
        SelectObject(hdc, smallFont);
        SetTextColor(hdc, blendToward(bgColor, rawTextColor, 78));
        DrawTextW(hdc, sliderLabels[i], -1, &label, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DrawTextW(hdc, percentText(pct).c_str(), -1, &value, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

        RECT track = sliderTrackRect(i);
        RECT filled = track;
        filled.right = filled.left + ((track.right - track.left) * pct) / 100;
        drawRoundBorder(hdc, track, 8, blendToward(bgColor, rawTextColor, 8), blendToward(bgColor, borderColor, 22));
        if (filled.right > filled.left) {
            drawRoundBorder(hdc, filled, 8, accentColor, accentColor);
        }
        const int knobX = track.left + ((track.right - track.left) * pct) / 100;
        RECT knob{ knobX - 7, track.top - 5, knobX + 7, track.bottom + 5 };
        drawRoundBorder(hdc, knob, 14, rawTextColor, rawTextColor);
    }

    SelectObject(hdc, titleFont);
    SetTextColor(hdc, textColor);
    RECT colorTitle{ 18, 318, rc.right - 18, 340 };
    DrawTextW(hdc, tr(settings_, L"Layout colors", L"Cores do layout"), -1, &colorTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const wchar_t* colorLabels[] = { tr(settings_, L"Background", L"Fundo"), tr(settings_, L"Text", L"Texto"), tr(settings_, L"Accent", L"Acento"), tr(settings_, L"Border", L"Borda") };
    const COLORREF colorValues[] = { bgColor, rawTextColor, accentColor, borderColor };
    for (int i = 0; i < 4; ++i) {
        RECT b = colorButtonRect(i);
        drawRoundBorder(hdc, b, 10, blendToward(bgColor, rawTextColor, 8), blendToward(bgColor, borderColor, 24));
        RECT swatch{ b.left + 10, b.top + 7, b.left + 32, b.bottom - 7 };
        drawRoundBorder(hdc, swatch, 7, colorValues[i], blendToward(colorValues[i], RGB(255, 255, 255), 35));
        RECT label{ b.left + 40, b.top, b.right - 8, b.bottom };
        SelectObject(hdc, smallFont);
        SetTextColor(hdc, textColor);
        DrawTextW(hdc, colorLabels[i], -1, &label, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    SelectObject(hdc, smallFont);
    SetTextColor(hdc, blendToward(bgColor, rawTextColor, 62));
    RECT note{ 18, rc.bottom - 30, rc.right - 18, rc.bottom - 10 };
    DrawTextW(hdc, tr(settings_, L"Acrylic is experimental. If it looks odd on your Windows, use Blur or Light.", L"Acrylic é experimental. Se ficar estranho no seu Windows, use Blur ou Leve."), -1, &note, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    SelectObject(hdc, oldFont);
    DeleteObject(titleFont);
    DeleteObject(smallFont);
}


void OverlayWindow::paintBehaviorPanel(HDC hdc, const RECT& rc) {
    const COLORREF bgColor = colorFromHex(settings_.backgroundColor, RGB(14, 14, 18));
    const COLORREF rawTextColor = colorFromHex(settings_.textColor, RGB(244, 244, 250));
    const COLORREF accentColor = colorFromHex(settings_.accentColor, RGB(124, 92, 255));
    const COLORREF borderColor = colorFromHex(settings_.borderColor, RGB(255, 255, 255));
    const COLORREF textColor = blendToward(bgColor, rawTextColor,
        clampInt(static_cast<int>(settings_.textOpacity * 100.0 + 0.5), 0, 100));

    HFONT titleFont = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT smallFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(hdc, titleFont);

    SetTextColor(hdc, textColor);
    RECT title{ 18, 88, rc.right - 18, 112 };
    DrawTextW(hdc, tr(settings_, L"System and behavior", L"Sistema e comportamento"), -1, &title, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    SelectObject(hdc, smallFont);
    SetTextColor(hdc, blendToward(bgColor, rawTextColor, 72));
    RECT languageLabel{ 18, 118, rc.right - 18, 138 };
    DrawTextW(hdc, tr(settings_, L"Language", L"Idioma"), -1, &languageLabel, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const wchar_t* languageLabels[] = { L"English", L"Português" };
    const int selectedLanguage = languageIndexFromKey(settings_.language);
    for (int i = 0; i < 2; ++i) {
        RECT b = languageButtonRect(i);
        const bool active = i == selectedLanguage;
        drawRoundBorder(hdc, b, 10,
            active ? blendToward(bgColor, accentColor, 55) : blendToward(bgColor, rawTextColor, 8),
            active ? accentColor : blendToward(bgColor, borderColor, 24));
        SetTextColor(hdc, textColor);
        DrawTextW(hdc, languageLabels[i], -1, &b, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    const wchar_t* toggleLabels[] = {
        tr(settings_, L"Click-through", L"Clique atravessa"),
        tr(settings_, L"Hover boost", L"Hover destaca"),
        tr(settings_, L"Always on top", L"Sempre no topo"),
        tr(settings_, L"Over fullscreen", L"Sobre fullscreen")
    };
    const wchar_t* descriptions[] = {
        tr(settings_, L"Lets clicks pass to the app below the timer.", L"Permite clicar no app que está por baixo do contador."),
        tr(settings_, L"Makes the timer more visible on hover.", L"Deixa o contador mais visível ao passar o mouse."),
        tr(settings_, L"Keeps the timer above other windows.", L"Mantém o contador acima das outras janelas."),
        tr(settings_, L"Tries to stay over fullscreen apps/games. Results may vary.", L"Tenta manter o contador sobre jogos/apps fullscreen. Pode variar.")
    };
    const bool toggleValues[] = { settings_.clickThrough, settings_.hoverBoost, settings_.alwaysOnTop, settings_.allowFullscreenOverlay };
    for (int i = 0; i < 4; ++i) {
        RECT t = toggleRect(i);
        drawRoundBorder(hdc, t, 10,
            toggleValues[i] ? blendToward(bgColor, accentColor, 55) : blendToward(bgColor, rawTextColor, 8),
            toggleValues[i] ? accentColor : blendToward(bgColor, borderColor, 24));
        SelectObject(hdc, smallFont);
        SetTextColor(hdc, textColor);
        DrawTextW(hdc, toggleLabels[i], -1, &t, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        RECT d{ t.left, t.bottom + 3, t.right, t.bottom + 28 };
        SetTextColor(hdc, blendToward(bgColor, rawTextColor, 58));
        DrawTextW(hdc, descriptions[i], -1, &d, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
    }

    SelectObject(hdc, oldFont);
    DeleteObject(titleFont);
    DeleteObject(smallFont);
}

void OverlayWindow::paintPositionPanel(HDC hdc, const RECT& rc) {
    const COLORREF bgColor = colorFromHex(settings_.backgroundColor, RGB(14, 14, 18));
    const COLORREF rawTextColor = colorFromHex(settings_.textColor, RGB(244, 244, 250));
    const COLORREF accentColor = colorFromHex(settings_.accentColor, RGB(124, 92, 255));
    const COLORREF borderColor = colorFromHex(settings_.borderColor, RGB(255, 255, 255));
    const COLORREF textColor = blendToward(bgColor, rawTextColor,
        clampInt(static_cast<int>(settings_.textOpacity * 100.0 + 0.5), 0, 100));

    HFONT titleFont = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT smallFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(hdc, titleFont);

    SetTextColor(hdc, textColor);
    RECT title{ 18, 88, rc.right - 18, 112 };
    DrawTextW(hdc, tr(settings_, L"Timer position", L"Posição do contador"), -1, &title, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const wchar_t* positionLabels[] = {
        tr(settings_, L"↖ Left top", L"↖ Esq cima"), tr(settings_, L"← Left mid", L"← Esq meio"), tr(settings_, L"↙ Left bottom", L"↙ Esq baixo"),
        tr(settings_, L"↗ Right top", L"↗ Dir cima"), tr(settings_, L"→ Right mid", L"→ Dir meio"), tr(settings_, L"↘ Right bottom", L"↘ Dir baixo"),
        tr(settings_, L"↑ Top", L"↑ Cima"), tr(settings_, L"↓ Bottom", L"↓ Baixo"), tr(settings_, L"✥ Manual", L"✥ Manual")
    };
    const int selected = currentPositionIndex();
    for (int i = 0; i < 9; ++i) {
        RECT b = positionButtonRect(i);
        const bool active = i == selected;
        drawRoundBorder(hdc, b, 9,
            active ? blendToward(bgColor, accentColor, 55) : blendToward(bgColor, rawTextColor, 8),
            active ? accentColor : blendToward(bgColor, borderColor, 24));
        SelectObject(hdc, smallFont);
        SetTextColor(hdc, textColor);
        DrawTextW(hdc, positionLabels[i], -1, &b, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    SelectObject(hdc, smallFont);
    SetTextColor(hdc, blendToward(bgColor, rawTextColor, 64));
    RECT note{ 18, rc.bottom - 68, rc.right - 18, rc.bottom - 18 };
    DrawTextW(hdc,
        tr(settings_, L"In Manual mode, drag using the left handle. If click-through is off, the whole timer body can be dragged.",
            L"No modo Manual, arraste pela alça à esquerda do contador. Se o clique atravessa estiver desligado, o corpo do contador também arrasta."),
        -1, &note, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);

    SelectObject(hdc, oldFont);
    DeleteObject(titleFont);
    DeleteObject(smallFont);
}

RECT OverlayWindow::controlRect() const {
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    rc.left = rc.right - 38;
    rc.bottom = expanded_ ? 40 : rc.bottom;
    return rc;
}

RECT OverlayWindow::gripRect() const {
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    rc.right = rc.left + 42;
    rc.bottom = expanded_ ? 40 : rc.bottom;
    return rc;
}

RECT OverlayWindow::tabRect(int index) const {
    const int left = 16 + index * 100;
    return RECT{ left, 52, left + 92, 76 };
}

RECT OverlayWindow::actionRect(int index) const {
    const int column = index % 2;
    const int row = index / 2;
    const int left = 18 + column * 204;
    const int top = 112 + row * 48;
    return RECT{ left, top, left + 190, top + 36 };
}

RECT OverlayWindow::visualModeRect(int index) const {
    const int left = 18 + index * 132;
    return RECT{ left, 118, left + 124, 148 };
}

RECT OverlayWindow::sliderRowRect(int index) const {
    const int top = 166 + index * 48;
    return RECT{ 18, top, 412, top + 42 };
}

RECT OverlayWindow::sliderTrackRect(int index) const {
    const int top = 194 + index * 48;
    return RECT{ 20, top, 410, top + 12 };
}

RECT OverlayWindow::colorButtonRect(int index) const {
    const int column = index % 2;
    const int row = index / 2;
    const int left = 18 + column * 204;
    const int top = 346 + row * 36;
    return RECT{ left, top, left + 190, top + 30 };
}

RECT OverlayWindow::toggleRect(int index) const {
    const int column = index % 2;
    const int row = index / 2;
    const int left = 18 + column * 204;
    const int top = 196 + row * 82;
    return RECT{ left, top, left + 190, top + 32 };
}

RECT OverlayWindow::languageButtonRect(int index) const {
    const int left = 18 + index * 204;
    return RECT{ left, 142, left + 190, 174 };
}

RECT OverlayWindow::positionButtonRect(int index) const {
    const int column = index % 3;
    const int row = index / 3;
    const int left = 18 + column * 132;
    const int top = 126 + row * 44;
    return RECT{ left, top, left + 122, top + 32 };
}

void OverlayWindow::toggleExpanded() {
    if (expanded_) collapsePanel();
    else openQuickPanel();
}

void OverlayWindow::resizeForCurrentPanel() {
    if (!hwnd_) return;
    RECT rc{};
    GetWindowRect(hwnd_, &rc);
    const int oldWidth = rc.right - rc.left;
    const int oldHeight = rc.bottom - rc.top;
    const SIZE size = preferredSize();

    int left = rc.left;
    int top = rc.top;

    HMONITOR monitor = MonitorFromRect(&rc, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{ sizeof(mi) };
    if (GetMonitorInfoW(monitor, &mi)) {
        const int monitorMidX = static_cast<int>(mi.rcWork.left) + (static_cast<int>(mi.rcWork.right - mi.rcWork.left)) / 2;
        const int monitorMidY = static_cast<int>(mi.rcWork.top) + (static_cast<int>(mi.rcWork.bottom - mi.rcWork.top)) / 2;
        const int centerX = rc.left + oldWidth / 2;
        const int centerY = rc.top + oldHeight / 2;
        if (centerX >= monitorMidX) left = rc.right - size.cx;
        if (centerY >= monitorMidY) top = rc.bottom - size.cy;
        const int minLeft = static_cast<int>(mi.rcWork.left) + 8;
        const int maxLeft = static_cast<int>(mi.rcWork.right) - size.cx - 8;
        const int minTop = static_cast<int>(mi.rcWork.top) + 8;
        const int maxTop = static_cast<int>(mi.rcWork.bottom) - size.cy - 8;

        left = std::max(minLeft, std::min(left, maxLeft));
        top = std::max(minTop, std::min(top, maxTop));
    }

    SetWindowPos(hwnd_, settings_.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, left, top, size.cx, size.cy,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
    updateLayerAlpha();
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void OverlayWindow::updateSliderFromPoint(int slider, int clientX) {
    RECT track = sliderTrackRect(slider);
    const int width = std::max(1, static_cast<int>(track.right - track.left));
    const int percent = clampInt(((clientX - track.left) * 100) / width, 0, 100);

    if (slider == 0) {
        settings_.backgroundOpacity = percent / 100.0;
        PostMessageW(owner_, WM_YUTASK_OVERLAY_SET_BG_OPACITY, static_cast<WPARAM>(percent), 0);
    } else if (slider == 1) {
        settings_.textOpacity = percent / 100.0;
        PostMessageW(owner_, WM_YUTASK_OVERLAY_SET_TEXT_OPACITY, static_cast<WPARAM>(percent), 0);
    } else if (slider == 2) {
        settings_.blurStrength = percent;
        settings_.blurEnabled = percent > 0;
        PostMessageW(owner_, WM_YUTASK_OVERLAY_SET_BLUR_STRENGTH, static_cast<WPARAM>(percent), 0);
    }
    applyCompositionEffect();
    updateLayerAlpha();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

int OverlayWindow::sliderPercent(int slider) const {
    if (slider == 0) return clampInt(static_cast<int>(settings_.backgroundOpacity * 100.0 + 0.5), 0, 100);
    if (slider == 1) return clampInt(static_cast<int>(settings_.textOpacity * 100.0 + 0.5), 0, 100);
    return clampInt(settings_.blurStrength, 0, 100);
}

int OverlayWindow::currentPositionIndex() const {
    return positionIndexFromKey(settings_.overlayPosition);
}

int OverlayWindow::currentVisualModeIndex() const {
    return visualModeIndexFromKey(settings_.visualMode);
}

void OverlayWindow::applyCompositionEffect() {
    if (!hwnd_) return;

    // Keep the classic DWM blur disabled by default. It is inconsistent on Windows 10/11,
    // but it is still useful as a fallback when SetWindowCompositionAttribute is unavailable.
    DWM_BLURBEHIND bb{};
    bb.dwFlags = DWM_BB_ENABLE;
    bb.fEnable = FALSE;
    DwmEnableBlurBehindWindow(hwnd_, &bb);

    MARGINS margins{ 0, 0, 0, 0 };
    DwmExtendFrameIntoClientArea(hwnd_, &margins);

    using SetWindowCompositionAttributeFn = BOOL(WINAPI*)(HWND, void*);
    struct AccentPolicy {
        int accentState;
        int accentFlags;
        int gradientColor;
        int animationId;
    };
    struct WindowCompositionAttribData {
        int attribute;
        void* data;
        SIZE_T sizeOfData;
    };

    constexpr int WCA_ACCENT_POLICY = 19;
    constexpr int ACCENT_DISABLED = 0;
    constexpr int ACCENT_ENABLE_BLURBEHIND = 3;
    constexpr int ACCENT_ENABLE_ACRYLICBLURBEHIND = 4;

    AccentPolicy accent{};
    accent.accentState = ACCENT_DISABLED;

    const bool wantsEffect = settings_.visualMode != L"solid" && settings_.blurEnabled && settings_.blurStrength > 0;
    if (wantsEffect) {
        const COLORREF bg = colorFromHex(settings_.backgroundColor, RGB(14, 14, 18));
        const int bgAlpha = clampInt(static_cast<int>(settings_.backgroundOpacity * 255.0 + 0.5), 0, 255);
        const int blurAlphaBoost = clampInt(settings_.blurStrength, 0, 100) / 3;
        const BYTE alpha = static_cast<BYTE>(clampInt(bgAlpha + blurAlphaBoost, 1, 230));
        accent.accentState = settings_.visualMode == L"acrylic" ? ACCENT_ENABLE_ACRYLICBLURBEHIND : ACCENT_ENABLE_BLURBEHIND;
        accent.accentFlags = 2;
        accent.gradientColor = static_cast<int>(accentGradientColor(bg, alpha));
    }

    WindowCompositionAttribData data{ WCA_ACCENT_POLICY, &accent, sizeof(accent) };
    auto* user32 = GetModuleHandleW(L"user32.dll");
    auto setComposition = reinterpret_cast<SetWindowCompositionAttributeFn>(
        user32 ? GetProcAddress(user32, "SetWindowCompositionAttribute") : nullptr);

    if (setComposition) {
        setComposition(hwnd_, &data);
    } else if (wantsEffect) {
        // Old fallback: not as pretty, but better than no backdrop on some systems.
        DWM_BLURBEHIND fallback{};
        fallback.dwFlags = DWM_BB_ENABLE;
        fallback.fEnable = TRUE;
        DwmEnableBlurBehindWindow(hwnd_, &fallback);
        MARGINS full{ -1 };
        DwmExtendFrameIntoClientArea(hwnd_, &full);
    }
}

void OverlayWindow::updateLayerAlpha() {
    if (!hwnd_) return;

    const bool compositionActive = settings_.visualMode != L"solid" && settings_.blurEnabled && settings_.blurStrength > 0;
    if (compositionActive) {
        // In glass/acrylic mode, avoid global alpha so text and controls stay readable.
        SetLayeredWindowAttributes(hwnd_, 0, blinkOn_ ? 235 : 255, LWA_ALPHA);
        return;
    }

    double opacity = std::max(0.03, std::min(1.0, settings_.backgroundOpacity));
    if (expanded_) opacity = std::max(opacity, 0.91);
    if (settings_.hoverBoost && hovering_) opacity = std::max(opacity, 0.62);
    if (blinkOn_) opacity = 0.82;

    const BYTE alpha = static_cast<BYTE>(std::max(8, std::min(255, static_cast<int>(opacity * 255.0))));
    SetLayeredWindowAttributes(hwnd_, 0, alpha, LWA_ALPHA);
}

void OverlayWindow::forceTopMost() {
    if (!hwnd_) return;
    SetWindowPos(hwnd_, settings_.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

} // namespace yutask::platform::windows
