#include "platform/windows/MainWindow.h"

#include "app/App.h"
#include "core/Task.h"

#include <algorithm>
#include <commctrl.h>
#include <sstream>
#include <string>

namespace yutask::platform::windows {
namespace {
constexpr int ID_NAME = 4001;
constexpr int ID_MODE = 4002;
constexpr int ID_TIME = 4003;
constexpr int ID_START_NOW = 4004;
constexpr int ID_SCHEDULE = 4005;
constexpr int ID_SCHEDULE_MIN = 4006;
constexpr int ID_ADD = 4007;
constexpr int ID_TASK_LIST = 4008;
constexpr int ID_PLAY_PAUSE = 4009;
constexpr int ID_FINISH = 4010;
constexpr int ID_PIN = 4011;
constexpr int ID_DUPLICATE = 4012;
constexpr int ID_REOPEN = 4013;
constexpr int ID_DELETE = 4014;
constexpr int ID_HISTORY = 4015;
constexpr int ID_SETTINGS = 4016;

constexpr int ID_CFG_SHOW_OVERLAY = 4101;
constexpr int ID_CFG_ALWAYS_TOP = 4102;
constexpr int ID_CFG_CLICK_THROUGH = 4103;
constexpr int ID_CFG_HOVER_BOOST = 4104;
constexpr int ID_CFG_BLUR = 4105;
constexpr int ID_CFG_BG_OPACITY = 4106;
constexpr int ID_CFG_TEXT_OPACITY = 4107;
constexpr int ID_CFG_POSITION = 4108;
constexpr int ID_CFG_MONITOR = 4109;
constexpr int ID_CFG_MANUAL_X = 4110;
constexpr int ID_CFG_MANUAL_Y = 4111;
constexpr int ID_CFG_HK_PLAY = 4112;
constexpr int ID_CFG_HK_FINISH = 4113;
constexpr int ID_CFG_HK_TOGGLE = 4114;
constexpr int ID_CFG_HK_OPEN = 4115;
constexpr int ID_CFG_HK_EMERGENCY = 4116;
constexpr int ID_CFG_APPLY = 4117;

constexpr COLORREF COLOR_BG = RGB(16, 16, 21);
constexpr COLORREF COLOR_PANEL = RGB(25, 25, 32);
constexpr COLORREF COLOR_EDIT = RGB(34, 34, 43);
constexpr COLORREF COLOR_TEXT = RGB(238, 238, 244);
constexpr COLORREF COLOR_ACCENT = RGB(106, 128, 255);

HWND child(HWND parent, int id) { return GetDlgItem(parent, id); }

std::int64_t parseTimeSeconds(const std::wstring& text) {
    int a = 0, b = 0, c = 0;
    if (swscanf_s(text.c_str(), L"%d:%d:%d", &a, &b, &c) == 3) return a * 3600LL + b * 60LL + c;
    if (swscanf_s(text.c_str(), L"%d:%d", &a, &b) == 2) return a * 60LL + b;
    if (swscanf_s(text.c_str(), L"%d", &a) == 1) return a * 60LL;
    return 0;
}

std::wstring getText(HWND h) {
    const int len = GetWindowTextLengthW(h);
    std::wstring text(static_cast<std::size_t>(len + 1), L'\0');
    GetWindowTextW(h, text.data(), len + 1);
    text.resize(static_cast<std::size_t>(len));
    return text;
}

void setText(HWND h, const std::wstring& text) {
    SetWindowTextW(h, text.c_str());
}

int parseInt(HWND h, int fallback) {
    const auto text = getText(h);
    if (text.empty()) return fallback;
    try { return std::stoi(text); }
    catch (...) { return fallback; }
}

int clampInt(int value, int minValue, int maxValue) {
    return std::max(minValue, std::min(maxValue, value));
}

std::wstring statusLabel(core::TaskStatus status) {
    if (status == core::TaskStatus::Running) return L"Rodando";
    if (status == core::TaskStatus::Exceeded) return L"Excedida";
    if (status == core::TaskStatus::Paused) return L"Pausada";
    if (status == core::TaskStatus::Scheduled) return L"Agendada";
    if (status == core::TaskStatus::Finished) return L"Finalizada";
    if (status == core::TaskStatus::Cancelled) return L"Cancelada";
    return L"Pendente";
}

std::wstring modeLabel(core::TaskMode mode) {
    return mode == core::TaskMode::Countdown ? L"Countdown" : L"Stopwatch";
}

void setCheck(HWND parent, int id, bool checked) {
    SendMessageW(child(parent, id), BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
}

bool isChecked(HWND parent, int id) {
    return SendMessageW(child(parent, id), BM_GETCHECK, 0, 0) == BST_CHECKED;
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
    if (key == L"left_top") return 0;
    if (key == L"left_middle") return 1;
    if (key == L"left_bottom") return 2;
    if (key == L"right_top") return 3;
    if (key == L"right_middle") return 4;
    if (key == L"right_bottom") return 5;
    if (key == L"top_middle") return 6;
    if (key == L"bottom_middle") return 7;
    if (key == L"manual") return 8;
    return 3;
}

void addColumn(HWND list, int index, int width, const wchar_t* text) {
    LVCOLUMNW col{};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    col.pszText = const_cast<wchar_t*>(text);
    col.cx = width;
    col.iSubItem = index;
    ListView_InsertColumn(list, index, &col);
}

void setSubItem(HWND list, int row, int column, const std::wstring& text) {
    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = row;
    item.iSubItem = column;
    item.pszText = const_cast<wchar_t*>(text.c_str());
    ListView_SetItem(list, &item);
}

} // namespace

bool MainWindow::create(HINSTANCE instance, yutask::app::App* app) {
    instance_ = instance;
    app_ = app;

    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES };
    InitCommonControlsEx(&icc);

    bgBrush_ = CreateSolidBrush(COLOR_BG);
    panelBrush_ = CreateSolidBrush(COLOR_PANEL);
    editBrush_ = CreateSolidBrush(COLOR_EDIT);

    WNDCLASSW wc{};
    wc.lpfnWndProc = MainWindow::WndProc;
    wc.hInstance = instance_;
    wc.lpszClassName = L"YuTaskMainWindow";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = bgBrush_;
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    hwnd_ = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"YuTask · Control Panel",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1180, 780,
        nullptr, nullptr, instance_, this);

    return hwnd_ != nullptr;
}

void MainWindow::show(int cmd) {
    if (!hwnd_) return;
    ShowWindow(hwnd_, cmd);
    SetForegroundWindow(hwnd_);
    syncSettingsToControls();
    refreshTasks();
}

void MainWindow::hide() {
    if (hwnd_) ShowWindow(hwnd_, SW_HIDE);
}

void MainWindow::refreshTasks() {
    if (!hwnd_ || !app_) return;
    HWND list = child(hwnd_, ID_TASK_LIST);
    if (!list) return;

    const std::uint64_t previousSelection = selectedTaskId();
    const auto& tasks = app_->taskManager().tasks();

    auto itemIdAt = [&](int row) -> std::uint64_t {
        LVITEMW item{};
        item.mask = LVIF_PARAM;
        item.iItem = row;
        if (!ListView_GetItem(list, &item)) return 0;
        return static_cast<std::uint64_t>(item.lParam);
    };

    bool sameRows = ListView_GetItemCount(list) == static_cast<int>(tasks.size());
    if (sameRows) {
        for (int i = 0; i < static_cast<int>(tasks.size()); ++i) {
            if (itemIdAt(i) != tasks[static_cast<std::size_t>(i)].id) {
                sameRows = false;
                break;
            }
        }
    }

    if (!sameRows) {
        SendMessageW(list, WM_SETREDRAW, FALSE, 0);
        ListView_DeleteAllItems(list);
        int row = 0;
        for (const auto& task : tasks) {
            std::wstring name = task.pinned ? L"★ " + task.name : task.name;
            LVITEMW item{};
            item.mask = LVIF_TEXT | LVIF_PARAM;
            item.iItem = row;
            item.iSubItem = 0;
            item.pszText = const_cast<wchar_t*>(name.c_str());
            item.lParam = static_cast<LPARAM>(task.id);
            const int inserted = ListView_InsertItem(list, &item);
            setSubItem(list, inserted, 1, core::format_task_for_overlay(task));
            setSubItem(list, inserted, 2, statusLabel(task.status));
            setSubItem(list, inserted, 3, modeLabel(task.mode));
            setSubItem(list, inserted, 4, task.limitSeconds > 0 ? core::format_duration(task.limitSeconds) : L"—");
            ++row;
        }
        SendMessageW(list, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(list, nullptr, TRUE);
    } else {
        // Timer ticks update only the text. We do not delete/recreate rows every
        // second, because that steals selection/focus and makes action buttons
        // feel broken when the user tries to pause or finish a task.
        for (int row = 0; row < static_cast<int>(tasks.size()); ++row) {
            const auto& task = tasks[static_cast<std::size_t>(row)];
            std::wstring name = task.pinned ? L"★ " + task.name : task.name;
            setSubItem(list, row, 0, name);
            setSubItem(list, row, 1, core::format_task_for_overlay(task));
            setSubItem(list, row, 2, statusLabel(task.status));
            setSubItem(list, row, 3, modeLabel(task.mode));
            setSubItem(list, row, 4, task.limitSeconds > 0 ? core::format_duration(task.limitSeconds) : L"—");
        }
    }

    if (previousSelection != 0) {
        for (int row = 0; row < ListView_GetItemCount(list); ++row) {
            if (itemIdAt(row) == previousSelection) {
                ListView_SetItemState(list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
                break;
            }
        }
    }
    updateButtonStates();
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
        self = reinterpret_cast<MainWindow*>(cs->lpCreateParams);
        if (!self) return FALSE;
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    return self ? self->handleMessage(msg, wparam, lparam) : DefWindowProcW(hwnd, msg, wparam, lparam);
}

LRESULT MainWindow::handleMessage(UINT msg, WPARAM wparam, LPARAM lparam) {
    switch (msg) {
    case WM_CREATE:
        createControls();
        syncSettingsToControls();
        refreshTasks();
        return 0;
    case WM_SIZE:
        layoutControls(LOWORD(lparam), HIWORD(lparam));
        return 0;
    case WM_PAINT:
        paintBackground();
        return 0;
    case WM_COMMAND: {
        const int id = LOWORD(wparam);
        if (id == ID_ADD) addTaskFromControls();
        else if (id == ID_PLAY_PAUSE) app_->playPauseTask(selectedTaskId());
        else if (id == ID_FINISH) app_->finishTask(selectedTaskId());
        else if (id == ID_PIN) app_->pinTask(selectedTaskId());
        else if (id == ID_DUPLICATE) app_->duplicateTask(selectedTaskId());
        else if (id == ID_REOPEN) app_->reopenTask(selectedTaskId());
        else if (id == ID_DELETE) app_->deleteTask(selectedTaskId());
        else if (id == ID_HISTORY) showHistory();
        else if (id == ID_SETTINGS) showSettings();
        else if (id == ID_CFG_APPLY) applySettingsFromControls();
        return 0;
    }
    case WM_NOTIFY: {
        const auto* hdr = reinterpret_cast<NMHDR*>(lparam);
        if (hdr && hdr->idFrom == ID_TASK_LIST && hdr->code == LVN_ITEMCHANGED) updateButtonStates();
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = reinterpret_cast<HDC>(wparam);
        HWND ctl = reinterpret_cast<HWND>(lparam);
        RECT cr{};
        GetWindowRect(ctl, &cr);
        MapWindowPoints(nullptr, hwnd_, reinterpret_cast<POINT*>(&cr), 2);
        SetTextColor(hdc, COLOR_TEXT);
        SetBkMode(hdc, TRANSPARENT);
        const bool insidePanel = (cr.top >= 96 && ((cr.left >= 24 && cr.left < 744) || (cr.left >= 764 && cr.left < 1138)));
        return reinterpret_cast<LRESULT>(insidePanel ? panelBrush_ : bgBrush_);
    }
    case WM_CTLCOLORBTN: {
        HDC hdc = reinterpret_cast<HDC>(wparam);
        SetTextColor(hdc, COLOR_TEXT);
        SetBkMode(hdc, TRANSPARENT);
        return reinterpret_cast<LRESULT>(panelBrush_);
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = reinterpret_cast<HDC>(wparam);
        SetTextColor(hdc, COLOR_TEXT);
        SetBkColor(hdc, COLOR_EDIT);
        return reinterpret_cast<LRESULT>(editBrush_);
    }
    case WM_CLOSE:
        if (app_->settings().minimizeToTray) {
            hide();
            return 0;
        }
        DestroyWindow(hwnd_);
        return 0;
    case WM_DESTROY:
        if (uiFont_) { DeleteObject(uiFont_); uiFont_ = nullptr; }
        if (titleFont_) { DeleteObject(titleFont_); titleFont_ = nullptr; }
        if (smallFont_) { DeleteObject(smallFont_); smallFont_ = nullptr; }
        if (bgBrush_) { DeleteObject(bgBrush_); bgBrush_ = nullptr; }
        if (panelBrush_) { DeleteObject(panelBrush_); panelBrush_ = nullptr; }
        if (editBrush_) { DeleteObject(editBrush_); editBrush_ = nullptr; }
        return 0;
    default:
        return DefWindowProcW(hwnd_, msg, wparam, lparam);
    }
}

void MainWindow::createControls() {
    uiFont_ = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    titleFont_ = CreateFontW(-27, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    smallFont_ = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    auto make = [&](LPCWSTR cls, LPCWSTR text, DWORD style, int x, int y, int w, int h, int id, DWORD ex = 0) {
        HWND hWnd = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
            hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
        SendMessageW(hWnd, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);
        return hWnd;
    };
    auto label = [&](LPCWSTR text, int x, int y, int w, int height, HFONT font = nullptr) {
        HWND control = make(L"STATIC", text, SS_LEFT, x, y, w, height, 0);
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font ? font : uiFont_), TRUE);
        return control;
    };

    label(L"YuTask", 32, 20, 180, 34, titleFont_);
    label(L"Create tasks here and keep only the floating timer on screen.", 34, 58, 520, 20, smallFont_);

    // Left side: task workflow. Keep all creation controls inside this card so
    // no control can overlap the settings sidebar.
    label(L"New task", 44, 114, 160, 24);
    label(L"Name", 44, 148, 120, 18, smallFont_);
    make(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 44, 168, 270, 30, ID_NAME, WS_EX_CLIENTEDGE);

    label(L"Mode", 330, 148, 80, 18, smallFont_);
    HWND mode = make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 330, 168, 140, 150, ID_MODE);
    SendMessageW(mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Stopwatch"));
    SendMessageW(mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Countdown"));
    SendMessageW(mode, CB_SETCURSEL, 0, 0);

    label(L"Time / limit", 486, 148, 120, 18, smallFont_);
    make(L"EDIT", L"25:00", WS_BORDER | ES_AUTOHSCROLL, 486, 168, 96, 30, ID_TIME, WS_EX_CLIENTEDGE);
    make(L"BUTTON", L"Start now", BS_AUTOCHECKBOX, 594, 168, 122, 28, ID_START_NOW);
    SendMessageW(child(hwnd_, ID_START_NOW), BM_SETCHECK, BST_CHECKED, 0);

    make(L"BUTTON", L"Save task", BS_DEFPUSHBUTTON, 594, 208, 122, 34, ID_ADD);
    make(L"BUTTON", L"Schedule", BS_AUTOCHECKBOX, 44, 213, 90, 26, ID_SCHEDULE);
    make(L"EDIT", L"50", WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER, 140, 213, 70, 26, ID_SCHEDULE_MIN, WS_EX_CLIENTEDGE);
    label(L"minutes from now", 220, 217, 210, 20, smallFont_);

    label(L"Tasks", 44, 276, 160, 24);
    label(L"Select a task and use the actions below. The list keeps its selection while the timer runs.", 112, 280, 520, 18, smallFont_);
    HWND list = make(WC_LISTVIEWW, L"", LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER, 44, 306, 676, 298, ID_TASK_LIST, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    ListView_SetBkColor(list, COLOR_PANEL);
    ListView_SetTextBkColor(list, COLOR_PANEL);
    ListView_SetTextColor(list, COLOR_TEXT);
    addColumn(list, 0, 190, L"Task");
    addColumn(list, 1, 170, L"Overlay");
    addColumn(list, 2, 96, L"Status");
    addColumn(list, 3, 100, L"Mode");
    addColumn(list, 4, 90, L"Limit");

    make(L"BUTTON", L"Play/Pause", BS_PUSHBUTTON, 44, 622, 80, 34, ID_PLAY_PAUSE);
    make(L"BUTTON", L"Finish", BS_PUSHBUTTON, 132, 622, 92, 34, ID_FINISH);
    make(L"BUTTON", L"Pin", BS_PUSHBUTTON, 232, 622, 74, 34, ID_PIN);
    make(L"BUTTON", L"Duplicate", BS_PUSHBUTTON, 314, 622, 86, 34, ID_DUPLICATE);
    make(L"BUTTON", L"Reopen", BS_PUSHBUTTON, 408, 622, 80, 34, ID_REOPEN);
    make(L"BUTTON", L"Delete", BS_PUSHBUTTON, 496, 622, 78, 34, ID_DELETE);
    make(L"BUTTON", L"History", BS_PUSHBUTTON, 582, 622, 94, 34, ID_HISTORY);

    // Right side: settings sidebar.
    label(L"Overlay", 786, 114, 200, 24);
    label(L"Visual, position and hotkey settings for the floating timer.", 786, 140, 312, 18, smallFont_);

    make(L"BUTTON", L"Show overlay", BS_AUTOCHECKBOX, 786, 174, 150, 24, ID_CFG_SHOW_OVERLAY);
    make(L"BUTTON", L"Always on top", BS_AUTOCHECKBOX, 956, 174, 150, 24, ID_CFG_ALWAYS_TOP);
    make(L"BUTTON", L"Click-through", BS_AUTOCHECKBOX, 786, 204, 154, 24, ID_CFG_CLICK_THROUGH);
    make(L"BUTTON", L"Hover boost", BS_AUTOCHECKBOX, 956, 204, 160, 24, ID_CFG_HOVER_BOOST);
    make(L"BUTTON", L"Blur", BS_AUTOCHECKBOX, 786, 234, 150, 24, ID_CFG_BLUR);

    label(L"Background %", 786, 278, 120, 18, smallFont_);
    make(L"EDIT", L"18", WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER, 786, 298, 78, 28, ID_CFG_BG_OPACITY, WS_EX_CLIENTEDGE);
    label(L"Text %", 882, 278, 100, 18, smallFont_);
    make(L"EDIT", L"35", WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER, 882, 298, 78, 28, ID_CFG_TEXT_OPACITY, WS_EX_CLIENTEDGE);

    label(L"Timer position", 786, 346, 160, 18, smallFont_);
    HWND pos = make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 786, 366, 262, 210, ID_CFG_POSITION);
    const wchar_t* positions[] = {
        L"Left top", L"Left middle", L"Left bottom",
        L"Right top", L"Right middle", L"Right bottom",
        L"Top middle", L"Bottom middle", L"Manual / drag"
    };
    for (auto* p : positions) SendMessageW(pos, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(p));

    label(L"Monitor", 786, 410, 80, 18, smallFont_);
    make(L"EDIT", L"0", WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER, 786, 430, 62, 28, ID_CFG_MONITOR, WS_EX_CLIENTEDGE);
    label(L"Manual X", 864, 410, 90, 18, smallFont_);
    make(L"EDIT", L"80", WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER, 864, 430, 72, 28, ID_CFG_MANUAL_X, WS_EX_CLIENTEDGE);
    label(L"Manual Y", 952, 410, 90, 18, smallFont_);
    make(L"EDIT", L"80", WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER, 952, 430, 72, 28, ID_CFG_MANUAL_Y, WS_EX_CLIENTEDGE);
    label(L"In manual mode, drag using the overlay left handle.", 786, 464, 312, 18, smallFont_);

    label(L"Global hotkeys", 786, 500, 200, 24);
    label(L"Play/Pause", 786, 532, 96, 18, smallFont_);
    make(L"EDIT", L"Ctrl+Alt+P", WS_BORDER | ES_AUTOHSCROLL, 890, 528, 158, 26, ID_CFG_HK_PLAY, WS_EX_CLIENTEDGE);
    label(L"Finish", 786, 562, 96, 18, smallFont_);
    make(L"EDIT", L"Ctrl+Alt+F", WS_BORDER | ES_AUTOHSCROLL, 890, 558, 158, 26, ID_CFG_HK_FINISH, WS_EX_CLIENTEDGE);
    label(L"Show/hide", 786, 592, 104, 18, smallFont_);
    make(L"EDIT", L"Ctrl+Alt+H", WS_BORDER | ES_AUTOHSCROLL, 890, 588, 158, 26, ID_CFG_HK_TOGGLE, WS_EX_CLIENTEDGE);
    label(L"Open panel", 786, 622, 96, 18, smallFont_);
    make(L"EDIT", L"Ctrl+Alt+O", WS_BORDER | ES_AUTOHSCROLL, 890, 618, 158, 26, ID_CFG_HK_OPEN, WS_EX_CLIENTEDGE);
    label(L"Emergency", 786, 652, 96, 18, smallFont_);
    make(L"EDIT", L"Ctrl+Alt+E", WS_BORDER | ES_AUTOHSCROLL, 890, 648, 158, 26, ID_CFG_HK_EMERGENCY, WS_EX_CLIENTEDGE);

    make(L"BUTTON", L"Apply", BS_DEFPUSHBUTTON, 786, 686, 132, 34, ID_CFG_APPLY);
    make(L"BUTTON", L"Help", BS_PUSHBUTTON, 928, 686, 86, 34, ID_SETTINGS);

    syncSettingsToControls();
}

void MainWindow::layoutControls(int, int) {
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void MainWindow::paintBackground() {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd_, &ps);
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    FillRect(hdc, &rc, bgBrush_);

    HPEN border = CreatePen(PS_SOLID, 1, RGB(48, 48, 60));
    HGDIOBJ oldPen = SelectObject(hdc, border);
    HGDIOBJ oldBrush = SelectObject(hdc, panelBrush_);

    // Modern card layout: one wide workflow area and one settings sidebar.
    // Controls are positioned within these cards to avoid overlapping.
    RoundRect(hdc, 24, 96, 744, 674, 18, 18);
    RoundRect(hdc, 764, 96, 1138, 734, 18, 18);

    // Subtle inner section for the quick-create row.
    HBRUSH subPanel = CreateSolidBrush(RGB(30, 30, 38));
    HGDIOBJ oldBrush2 = SelectObject(hdc, subPanel);
    RoundRect(hdc, 34, 126, 728, 254, 14, 14);
    SelectObject(hdc, oldBrush2);
    DeleteObject(subPanel);

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(border);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, COLOR_ACCENT);
    HGDIOBJ oldFont = SelectObject(hdc, smallFont_);
    RECT badge{ 900, 24, 1138, 54 };
    DrawTextW(hdc, L"Overlay first · Win32 native", -1, &badge, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont);

    EndPaint(hwnd_, &ps);
}

void MainWindow::refreshSettingsControls() {
    syncSettingsToControls();
}

void MainWindow::syncSettingsToControls() {
    if (!hwnd_ || !app_) return;
    const auto& s = app_->settings();
    setCheck(hwnd_, ID_CFG_SHOW_OVERLAY, s.showOverlay);
    setCheck(hwnd_, ID_CFG_ALWAYS_TOP, s.alwaysOnTop);
    setCheck(hwnd_, ID_CFG_CLICK_THROUGH, s.clickThrough);
    setCheck(hwnd_, ID_CFG_HOVER_BOOST, s.hoverBoost);
    setCheck(hwnd_, ID_CFG_BLUR, s.blurEnabled);
    setText(child(hwnd_, ID_CFG_BG_OPACITY), std::to_wstring(clampInt(static_cast<int>(s.backgroundOpacity * 100.0 + 0.5), 1, 100)));
    setText(child(hwnd_, ID_CFG_TEXT_OPACITY), std::to_wstring(clampInt(static_cast<int>(s.textOpacity * 100.0 + 0.5), 1, 100)));
    SendMessageW(child(hwnd_, ID_CFG_POSITION), CB_SETCURSEL, positionIndexFromKey(s.overlayPosition), 0);
    setText(child(hwnd_, ID_CFG_MONITOR), std::to_wstring(s.monitorIndex));
    setText(child(hwnd_, ID_CFG_MANUAL_X), std::to_wstring(s.manualX));
    setText(child(hwnd_, ID_CFG_MANUAL_Y), std::to_wstring(s.manualY));
    setText(child(hwnd_, ID_CFG_HK_PLAY), s.hotkeyPlayPause);
    setText(child(hwnd_, ID_CFG_HK_FINISH), s.hotkeyFinish);
    setText(child(hwnd_, ID_CFG_HK_TOGGLE), s.hotkeyToggleOverlay);
    setText(child(hwnd_, ID_CFG_HK_OPEN), s.hotkeyOpenMain);
    setText(child(hwnd_, ID_CFG_HK_EMERGENCY), s.hotkeyEmergency);
}

void MainWindow::applySettingsFromControls() {
    auto& s = app_->settings();
    s.showOverlay = isChecked(hwnd_, ID_CFG_SHOW_OVERLAY);
    s.alwaysOnTop = isChecked(hwnd_, ID_CFG_ALWAYS_TOP);
    s.clickThrough = isChecked(hwnd_, ID_CFG_CLICK_THROUGH);
    s.hoverBoost = isChecked(hwnd_, ID_CFG_HOVER_BOOST);
    s.blurEnabled = isChecked(hwnd_, ID_CFG_BLUR);
    s.backgroundOpacity = clampInt(parseInt(child(hwnd_, ID_CFG_BG_OPACITY), 18), 1, 100) / 100.0;
    s.textOpacity = clampInt(parseInt(child(hwnd_, ID_CFG_TEXT_OPACITY), 35), 1, 100) / 100.0;

    const int posIndex = static_cast<int>(SendMessageW(child(hwnd_, ID_CFG_POSITION), CB_GETCURSEL, 0, 0));
    s.overlayPosition = positionKeyFromIndex(posIndex < 0 ? 3 : posIndex);
    s.monitorIndex = clampInt(parseInt(child(hwnd_, ID_CFG_MONITOR), 0), 0, 16);
    s.manualX = clampInt(parseInt(child(hwnd_, ID_CFG_MANUAL_X), 80), 0, 20000);
    s.manualY = clampInt(parseInt(child(hwnd_, ID_CFG_MANUAL_Y), 80), 0, 20000);

    s.hotkeyPlayPause = getText(child(hwnd_, ID_CFG_HK_PLAY));
    s.hotkeyFinish = getText(child(hwnd_, ID_CFG_HK_FINISH));
    s.hotkeyToggleOverlay = getText(child(hwnd_, ID_CFG_HK_TOGGLE));
    s.hotkeyOpenMain = getText(child(hwnd_, ID_CFG_HK_OPEN));
    s.hotkeyEmergency = getText(child(hwnd_, ID_CFG_HK_EMERGENCY));

    app_->applySettings();
    syncSettingsToControls();
    MessageBoxW(hwnd_, L"Settings applied. If a hotkey is already used by another app, Windows may refuse to register it.", L"YuTask", MB_OK | MB_ICONINFORMATION);
}

std::uint64_t MainWindow::selectedTaskId() const {
    HWND list = child(hwnd_, ID_TASK_LIST);
    const int sel = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (sel < 0) return 0;
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = sel;
    if (!ListView_GetItem(list, &item)) return 0;
    return static_cast<std::uint64_t>(item.lParam);
}

void MainWindow::addTaskFromControls() {
    const auto name = getText(child(hwnd_, ID_NAME));
    const auto timeText = getText(child(hwnd_, ID_TIME));
    const auto modeSel = static_cast<int>(SendMessageW(child(hwnd_, ID_MODE), CB_GETCURSEL, 0, 0));
    const auto mode = modeSel == 1 ? core::TaskMode::Countdown : core::TaskMode::Stopwatch;
    const auto seconds = parseTimeSeconds(timeText);
    const bool startNow = isChecked(hwnd_, ID_START_NOW);
    const bool scheduled = isChecked(hwnd_, ID_SCHEDULE);
    const auto scheduleMinutes = parseTimeSeconds(getText(child(hwnd_, ID_SCHEDULE_MIN))) / 60;

    if ((mode == core::TaskMode::Countdown || scheduled) && seconds <= 0) {
        MessageBoxW(hwnd_, L"Enter a time greater than zero for countdown or scheduled start.", L"Validation", MB_ICONWARNING);
        return;
    }
    if (seconds > 999LL * 3600LL) {
        if (MessageBoxW(hwnd_, L"This time value is very large. Continue?", L"Confirmation", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    }

    std::int64_t autoStartEpoch = 0;
    if (scheduled) {
        autoStartEpoch = core::now_epoch_seconds() + (scheduleMinutes <= 0 ? 50 : scheduleMinutes) * 60;
    }

    app_->createTask(name, mode, seconds, startNow && !scheduled, scheduled, autoStartEpoch);
    SetWindowTextW(child(hwnd_, ID_NAME), L"");
    refreshTasks();
}

void MainWindow::showHistory() {
    std::wstringstream ss;
    const auto& records = app_->historyManager().records();
    if (records.empty()) {
        ss << L"There is no history yet.";
    } else {
        for (const auto& r : records) {
            ss << r.taskName << L" | real: " << core::format_duration(r.realSeconds);
            if (r.exceededSeconds > 0) ss << L" | exceeded: +" << core::format_duration(r.exceededSeconds);
            ss << L"\n";
        }
    }
    MessageBoxW(hwnd_, ss.str().c_str(), L"History", MB_OK);
}

void MainWindow::showSettings() {
    MessageBoxW(hwnd_,
        L"Use the right sidebar to configure the overlay.\n\n"
        L"Opacity: enter values from 1 to 100.\n"
        L"Position: choose a fixed side or Manual / drag.\n"
        L"Hotkeys: use formats like Ctrl+Alt+P, Ctrl+Alt+Shift+P or Ctrl+Alt+F1.\n\n"
        L"Click Apply settings to save to settings.json.",
        L"YuTask settings", MB_OK | MB_ICONINFORMATION);
}

void MainWindow::updateButtonStates() {
    const bool hasSelection = selectedTaskId() != 0;
    const int ids[] = { ID_PLAY_PAUSE, ID_FINISH, ID_PIN, ID_DUPLICATE, ID_REOPEN, ID_DELETE };
    for (const int id : ids) EnableWindow(child(hwnd_, id), hasSelection);
}

} // namespace yutask::platform::windows
