#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#include <cstdio>
#include <cwchar>
#include <string>

#include "app_icon.h"
#include "color_math.h"
#include "magnifier.h"
#include "settings.h"

namespace {

constexpr const wchar_t* kWindowClass  = L"Win10ColorFiltersWindowClass";
constexpr const wchar_t* kWindowTitle  = L"Color Filters for Windows 10";
constexpr const wchar_t* kMutexName    = L"Local\\Win10ColorFiltersSingleInstance";

constexpr UINT WM_APP_TRAY             = WM_APP + 1;
constexpr UINT WM_APP_SHOW_SETTINGS    = WM_APP + 2;

constexpr UINT kTrayIconId             = 1;
constexpr int  kHotkeyId               = 1001;

// Control IDs
enum ControlId : int {
    ID_CHK_ENABLE           = 101,
    ID_LBL_ENABLE           = 102,
    ID_COMBO_MODE           = 109,
    ID_RAD_DEUT             = 110,
    ID_LBL_DEUT             = 111,
    ID_RAD_PROT             = 112,
    ID_LBL_PROT             = 113,
    ID_RAD_TRIT             = 114,
    ID_LBL_TRIT             = 115,
    ID_SLIDER_INTENSITY     = 120,
    ID_LBL_INTENSITY_VAL    = 121,
    ID_SLIDER_BOOST         = 122,
    ID_LBL_BOOST_VAL        = 123,
    ID_BTN_RESET            = 124,
    ID_SWATCH_PREVIEW       = 125,
    ID_CHK_HOTKEY           = 130,
    ID_LBL_HOTKEY           = 131,
    ID_COMBO_HOTKEY         = 132,
    ID_LBL_HOTKEY_STATUS    = 133,
    ID_CHK_AUTOSTART        = 140,
    ID_LBL_AUTOSTART        = 141,
    ID_CHK_MINIMIZE_TRAY    = 142,
    ID_LBL_MINIMIZE_TRAY    = 143,
    ID_BTN_FIX_CONFLICT     = 150,
    ID_LBL_CONFLICT         = 151,
    ID_LBL_STATUS           = 152,
};

// Tray menu IDs
enum TrayMenuId : UINT {
    IDM_TRAY_TOGGLE         = 200,
    IDM_TRAY_DEUT           = 201,
    IDM_TRAY_PROT           = 202,
    IDM_TRAY_TRIT           = 203,
    IDM_TRAY_MODE_STANDARD  = 210,
    IDM_TRAY_MODE_GNOME_COR = 211,
    IDM_TRAY_MODE_GNOME_HC  = 212,
    IDM_TRAY_MODE_GNOME_SIM = 213,
    IDM_TRAY_SETTINGS       = 204,
    IDM_TRAY_EXIT           = 205,
};

struct ThemeColors {
    bool dark;
    COLORREF bg;
    COLORREF card;
    COLORREF border;
    COLORREF text;
    COLORREF muted;
    COLORREF accent;
    COLORREF warnBg;
    COLORREF warnText;
    COLORREF errText;
};

ThemeColors MakeTheme(bool light) {
    if (light) {
        return {
            false,
            RGB(243, 243, 243), // window bg
            RGB(255, 255, 255), // card bg
            RGB(224, 224, 224), // subtle border
            RGB(24, 24, 24),    // primary text
            RGB(96, 96, 96),    // muted text
            RGB(0, 103, 192),   // Windows accent blue
            RGB(255, 244, 206), // warning banner bg
            RGB(102, 71, 0),    // warning text
            RGB(196, 43, 28),   // error text
        };
    }
    return {
        true,
        RGB(32, 32, 32),    // window bg
        RGB(43, 43, 43),    // card bg
        RGB(62, 62, 62),    // subtle border
        RGB(245, 245, 245), // primary text
        RGB(182, 182, 182), // muted text
        RGB(96, 205, 255),  // dark mode accent cyan
        RGB(67, 53, 25),    // warning banner bg
        RGB(252, 225, 0),   // warning text
        RGB(255, 153, 164), // error text
    };
}

struct AppState {
    HINSTANCE hInstance           = nullptr;
    HWND hwnd                     = nullptr;
    cb::MagnifierController mag;
    cb::FilterSettings settings;
    ThemeColors theme             = MakeTheme(true);
    HBRUSH bgBrush                = nullptr;
    HBRUSH cardBrush              = nullptr;
    HBRUSH warnBrush              = nullptr;
    HFONT fontRegular             = nullptr;
    HFONT fontSemibold            = nullptr;
    HFONT fontTitle               = nullptr;
    HICON iconActive              = nullptr;
    HICON iconInactive            = nullptr;
    UINT dpi                      = 96;
    UINT msgTaskbarCreated        = 0;
    bool trayAdded                = false;
    bool hotkeyRegistered         = false;
    bool conflictDetected         = false;
    bool exiting                  = false;

    // Key child controls
    HWND chkEnable                = nullptr;
    HWND comboMode                = nullptr;
    HWND radDeut                  = nullptr;
    HWND radProt                  = nullptr;
    HWND radTrit                  = nullptr;
    HWND sliderIntensity          = nullptr;
    HWND lblIntensityVal          = nullptr;
    HWND sliderBoost              = nullptr;
    HWND lblBoostVal              = nullptr;
    HWND btnReset                 = nullptr;
    HWND swatchPreview            = nullptr;
    HWND chkHotkey                = nullptr;
    HWND comboHotkey              = nullptr;
    HWND lblHotkeyStatus          = nullptr;
    HWND chkAutostart             = nullptr;
    HWND chkMinimizeTray          = nullptr;
    HWND lblHint                  = nullptr;
    HWND lblConflict              = nullptr;
    HWND btnFixConflict           = nullptr;
    HWND lblStatus                = nullptr;
};

AppState g_app;

int S(int px) {
    return MulDiv(px, static_cast<int>(g_app.dpi), 96);
}

void TryEnableSystemDpiAwareness() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using FnSetCtx = BOOL(WINAPI*)(HANDLE);
        auto fn = reinterpret_cast<FnSetCtx>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        if (fn) {
            // DPI_AWARENESS_CONTEXT_SYSTEM_AWARE == (HANDLE)-2
            // Keeps controls aligned cleanly even when dragged across mixed-DPI monitors.
            if (fn(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-2)))) {
                return;
            }
        }
        using FnSetAware = BOOL(WINAPI*)();
        auto fnAware = reinterpret_cast<FnSetAware>(GetProcAddress(user32, "SetProcessDPIAware"));
        if (fnAware) {
            fnAware();
        }
    }
}

UINT QueryWindowDpi(HWND hwnd) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using FnGetDpiForWindow = UINT(WINAPI*)(HWND);
        auto fn = reinterpret_cast<FnGetDpiForWindow>(GetProcAddress(user32, "GetDpiForWindow"));
        if (fn) {
            UINT d = fn(hwnd);
            if (d > 0) return d;
        }
    }
    HDC hdc = GetDC(hwnd);
    UINT d = static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX));
    ReleaseDC(hwnd, hdc);
    return d > 0 ? d : 96;
}

void TrySetDarkTitleBar(HWND hwnd, bool dark) {
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    using FnDwmSetAttr = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    auto fn = reinterpret_cast<FnDwmSetAttr>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
    if (fn) {
        BOOL value = dark ? TRUE : FALSE;
        // 20 = Windows 10 2004+ / Windows 11; 19 = Windows 10 1809-1909
        if (FAILED(fn(hwnd, 20, &value, sizeof(value)))) {
            fn(hwnd, 19, &value, sizeof(value));
        }
    }
    FreeLibrary(dwm);
}

void TryRegisterSessionNotification(HWND hwnd) {
    HMODULE wts = LoadLibraryW(L"wtsapi32.dll");
    if (!wts) return;
    using FnReg = BOOL(WINAPI*)(HWND, DWORD);
    auto fn = reinterpret_cast<FnReg>(GetProcAddress(wts, "WTSRegisterSessionNotification"));
    if (fn) {
        fn(hwnd, 0 /* NOTIFY_FOR_THIS_SESSION */);
    }
    // Intentionally keep module loaded until process exit? Actually WTS stays resident.
}

void TryUnregisterSessionNotification(HWND hwnd) {
    HMODULE wts = GetModuleHandleW(L"wtsapi32.dll");
    if (!wts) return;
    using FnUnreg = BOOL(WINAPI*)(HWND);
    auto fn = reinterpret_cast<FnUnreg>(GetProcAddress(wts, "WTSUnRegisterSessionNotification"));
    if (fn) {
        fn(hwnd);
    }
}

void RefreshThemeResources() {
    if (g_app.bgBrush)   DeleteObject(g_app.bgBrush);
    if (g_app.cardBrush) DeleteObject(g_app.cardBrush);
    if (g_app.warnBrush) DeleteObject(g_app.warnBrush);

    g_app.theme     = MakeTheme(cb::IsSystemLightTheme());
    g_app.bgBrush   = CreateSolidBrush(g_app.theme.bg);
    g_app.cardBrush = CreateSolidBrush(g_app.theme.card);
    g_app.warnBrush = CreateSolidBrush(g_app.theme.warnBg);
}

HFONT CreateUiFont(int pointSize, int weight) {
    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(pointSize, static_cast<int>(g_app.dpi), 72);
    lf.lfWeight = weight;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy_s(lf.lfFaceName, L"Segoe UI", _TRUNCATE);
    return CreateFontIndirectW(&lf);
}

void RebuildFonts() {
    if (g_app.fontRegular)  DeleteObject(g_app.fontRegular);
    if (g_app.fontSemibold) DeleteObject(g_app.fontSemibold);
    if (g_app.fontTitle)    DeleteObject(g_app.fontTitle);

    g_app.fontRegular  = CreateUiFont(9, FW_NORMAL);
    g_app.fontSemibold = CreateUiFont(9, FW_SEMIBOLD);
    g_app.fontTitle    = CreateUiFont(15, FW_SEMIBOLD);
}

void UpdateTrayIcon() {
    if (!g_app.hwnd) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize           = sizeof(nid);
    nid.hWnd             = g_app.hwnd;
    nid.uID              = kTrayIconId;
    nid.uFlags           = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY;
    nid.hIcon            = g_app.settings.enabled ? g_app.iconActive : g_app.iconInactive;

    const wchar_t* typeName = L"Deuteranopia";
    switch (g_app.settings.filterType) {
        case cb::FilterType::Deuteranopia: typeName = L"Deuteranopia"; break;
        case cb::FilterType::Protanopia:   typeName = L"Protanopia"; break;
        case cb::FilterType::Tritanopia:   typeName = L"Tritanopia"; break;
    }

    const wchar_t* modeTag = L"Std";
    switch (g_app.settings.filterMode) {
        case cb::FilterMode::Standard:          modeTag = L"Std"; break;
        case cb::FilterMode::GnomeCorrection:   modeTag = L"GNOME"; break;
        case cb::FilterMode::GnomeHighContrast: modeTag = L"GNOME-HC"; break;
        case cb::FilterMode::GnomeSimulation:   modeTag = L"GNOME-Sim"; break;
    }

    if (g_app.settings.enabled) {
        swprintf_s(nid.szTip, L"Color Filters: ON (%s / %s, I:%d%% B:%d%%)",
                   typeName, modeTag, g_app.settings.intensity, g_app.settings.colorBoost);
    } else {
        swprintf_s(nid.szTip, L"Color Filters: OFF (%s / %s)", typeName, modeTag);
    }

    if (!g_app.trayAdded) {
        g_app.trayAdded = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
    } else {
        Shell_NotifyIconW(NIM_MODIFY, &nid);
    }
}

void RemoveTrayIcon() {
    if (!g_app.trayAdded || !g_app.hwnd) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd   = g_app.hwnd;
    nid.uID    = kTrayIconId;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    g_app.trayAdded = false;
}

void UpdateStatusLabel(const wchar_t* customError = nullptr) {
    if (!g_app.lblStatus) return;
    if (customError && customError[0] != L'\0') {
        SetWindowTextW(g_app.lblStatus, customError);
        return;
    }
    if (g_app.settings.enabled) {
        wchar_t buf[160]{};
        swprintf_s(buf, L"Active — Intensity %d%%, Color boost %d%%",
                   g_app.settings.intensity, g_app.settings.colorBoost);
        SetWindowTextW(g_app.lblStatus, buf);
    } else {
        SetWindowTextW(g_app.lblStatus, L"Off — screen colors are unmodified");
    }
}

void ApplyCurrentFilter() {
    if (g_app.settings.enabled) {
        const auto mat = cb::ComputeFilterMatrix5x5(
            g_app.settings.filterType,
            g_app.settings.intensity,
            g_app.settings.colorBoost,
            g_app.settings.filterMode);
        if (!g_app.mag.ApplyMatrix(mat)) {
            UpdateStatusLabel(g_app.mag.LastError());
        } else {
            UpdateStatusLabel();
        }
    } else {
        if (!g_app.mag.Reset()) {
            UpdateStatusLabel(g_app.mag.LastError());
        } else {
            UpdateStatusLabel();
        }
    }

    UpdateTrayIcon();
    if (g_app.hwnd) {
        const HICON mainIcon = g_app.settings.enabled ? g_app.iconActive : g_app.iconInactive;
        SendMessageW(g_app.hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(mainIcon));
        SendMessageW(g_app.hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(mainIcon));
    }
}

void UpdateHotkeyRegistration() {
    if (!g_app.hwnd) return;
    if (g_app.hotkeyRegistered) {
        UnregisterHotKey(g_app.hwnd, kHotkeyId);
        g_app.hotkeyRegistered = false;
    }

    if (!g_app.settings.hotkeyEnabled) {
        if (g_app.lblHotkeyStatus) {
            SetWindowTextW(g_app.lblHotkeyStatus, L"Global toggle shortcut disabled.");
        }
        return;
    }

    UINT mods = MOD_NOREPEAT;
    const wchar_t* label = L"Win + Ctrl + C";
    switch (g_app.settings.hotkey) {
        case cb::HotkeyChoice::WinCtrlC:
            mods |= MOD_WIN | MOD_CONTROL;
            label = L"Win + Ctrl + C";
            break;
        case cb::HotkeyChoice::CtrlAltC:
            mods |= MOD_CONTROL | MOD_ALT;
            label = L"Ctrl + Alt + C";
            break;
        case cb::HotkeyChoice::WinAltC:
            mods |= MOD_WIN | MOD_ALT;
            label = L"Win + Alt + C";
            break;
    }

    if (RegisterHotKey(g_app.hwnd, kHotkeyId, mods, 'C')) {
        g_app.hotkeyRegistered = true;
        if (g_app.lblHotkeyStatus) {
            wchar_t msg[128]{};
            swprintf_s(msg, L"Press %s anytime to toggle filters on/off.", label);
            SetWindowTextW(g_app.lblHotkeyStatus, msg);
        }
    } else {
        g_app.hotkeyRegistered = false;
        if (g_app.lblHotkeyStatus) {
            wchar_t msg[160]{};
            swprintf_s(msg, L"%s is already in use by Windows or another app. Pick another shortcut.", label);
            SetWindowTextW(g_app.lblHotkeyStatus, msg);
        }
    }
}

void RefreshConflictBanner() {
    g_app.conflictDetected = cb::MagnifierController::IsSystemColorFilterActive();
    if (g_app.lblConflict && g_app.btnFixConflict) {
        const int cmd = g_app.conflictDetected ? SW_SHOW : SW_HIDE;
        ShowWindow(g_app.lblConflict, cmd);
        ShowWindow(g_app.btnFixConflict, cmd);
    }
    if (g_app.lblHint) {
        ShowWindow(g_app.lblHint, g_app.conflictDetected ? SW_HIDE : SW_SHOW);
    }
    if (g_app.hwnd) {
        InvalidateRect(g_app.hwnd, nullptr, TRUE);
    }
}

void SyncControlsFromState() {
    if (!g_app.hwnd) return;
    SendMessageW(g_app.chkEnable, BM_SETCHECK, g_app.settings.enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_app.comboMode, CB_SETCURSEL, static_cast<WPARAM>(g_app.settings.filterMode), 0);
    SendMessageW(g_app.radDeut, BM_SETCHECK, g_app.settings.filterType == cb::FilterType::Deuteranopia ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_app.radProt, BM_SETCHECK, g_app.settings.filterType == cb::FilterType::Protanopia ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_app.radTrit, BM_SETCHECK, g_app.settings.filterType == cb::FilterType::Tritanopia ? BST_CHECKED : BST_UNCHECKED, 0);

    SendMessageW(g_app.sliderIntensity, TBM_SETPOS, TRUE, g_app.settings.intensity);
    SendMessageW(g_app.sliderBoost, TBM_SETPOS, TRUE, g_app.settings.colorBoost);

    wchar_t buf[32]{};
    swprintf_s(buf, L"%d%%", g_app.settings.intensity);
    SetWindowTextW(g_app.lblIntensityVal, buf);
    swprintf_s(buf, L"%d%%", g_app.settings.colorBoost);
    SetWindowTextW(g_app.lblBoostVal, buf);

    SendMessageW(g_app.chkHotkey, BM_SETCHECK, g_app.settings.hotkeyEnabled ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_app.comboHotkey, CB_SETCURSEL, static_cast<WPARAM>(g_app.settings.hotkey), 0);
    EnableWindow(g_app.comboHotkey, g_app.settings.hotkeyEnabled ? TRUE : FALSE);

    SendMessageW(g_app.chkAutostart, BM_SETCHECK, g_app.settings.startWithWindows ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_app.chkMinimizeTray, BM_SETCHECK, g_app.settings.minimizeToTray ? BST_CHECKED : BST_UNCHECKED, 0);

    UpdateStatusLabel();
}

void ToggleFilterEnabled() {
    g_app.settings.enabled = !g_app.settings.enabled;
    SyncControlsFromState();
    ApplyCurrentFilter();
    cb::SaveSettings(g_app.settings);
}

void SetFilterType(cb::FilterType type) {
    g_app.settings.filterType = type;
    SyncControlsFromState();
    ApplyCurrentFilter();
    cb::SaveSettings(g_app.settings);
}

void SetFilterMode(cb::FilterMode mode) {
    g_app.settings.filterMode = mode;
    SyncControlsFromState();
    ApplyCurrentFilter();
    cb::SaveSettings(g_app.settings);
}

void ShowSettingsWindow() {
    if (!g_app.hwnd) return;
    RefreshConflictBanner();
    SyncControlsFromState();
    ShowWindow(g_app.hwnd, SW_SHOW);
    ShowWindow(g_app.hwnd, SW_RESTORE);
    SetForegroundWindow(g_app.hwnd);
}

void ShowTrayContextMenu() {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    AppendMenuW(menu, MF_STRING | (g_app.settings.enabled ? MF_CHECKED : 0),
                IDM_TRAY_TOGGLE, g_app.settings.enabled ? L"Disable Color Filters" : L"Enable Color Filters");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (g_app.settings.filterType == cb::FilterType::Deuteranopia ? MF_CHECKED : 0),
                IDM_TRAY_DEUT, L"Deuteranopia (Red-green, green weak)");
    AppendMenuW(menu, MF_STRING | (g_app.settings.filterType == cb::FilterType::Protanopia ? MF_CHECKED : 0),
                IDM_TRAY_PROT, L"Protanopia (Red-green, red weak)");
    AppendMenuW(menu, MF_STRING | (g_app.settings.filterType == cb::FilterType::Tritanopia ? MF_CHECKED : 0),
                IDM_TRAY_TRIT, L"Tritanopia (Blue-yellow)");

    HMENU modeMenu = CreatePopupMenu();
    if (modeMenu) {
        AppendMenuW(modeMenu, MF_STRING | (g_app.settings.filterMode == cb::FilterMode::Standard ? MF_CHECKED : 0),
                    IDM_TRAY_MODE_STANDARD, L"Standard (Daltonize)");
        AppendMenuW(modeMenu, MF_STRING | (g_app.settings.filterMode == cb::FilterMode::GnomeCorrection ? MF_CHECKED : 0),
                    IDM_TRAY_MODE_GNOME_COR, L"GNOME: Correction (G-dH)");
        AppendMenuW(modeMenu, MF_STRING | (g_app.settings.filterMode == cb::FilterMode::GnomeHighContrast ? MF_CHECKED : 0),
                    IDM_TRAY_MODE_GNOME_HC, L"GNOME: High Contrast (G-dH)");
        AppendMenuW(modeMenu, MF_STRING | (g_app.settings.filterMode == cb::FilterMode::GnomeSimulation ? MF_CHECKED : 0),
                    IDM_TRAY_MODE_GNOME_SIM, L"GNOME: Simulation (G-dH)");
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(modeMenu), L"Filter Mode");
    }

    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_TRAY_SETTINGS, L"Settings...");
    AppendMenuW(menu, MF_STRING, IDM_TRAY_EXIT, L"Exit");
    SetMenuDefaultItem(menu, IDM_TRAY_SETTINGS, FALSE);

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(g_app.hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, g_app.hwnd, nullptr);
    PostMessageW(g_app.hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

HWND MakeLabel(HWND parent, const wchar_t* text, int id, int x, int y, int w, int h,
               HFONT font, DWORD extraStyle = 0) {
    HWND hw = CreateWindowExW(
        0, L"STATIC", text,
        WS_CHILD | WS_VISIBLE | SS_LEFT | extraStyle,
        S(x), S(y), S(w), S(h),
        parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        g_app.hInstance, nullptr);
    SendMessageW(hw, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return hw;
}

void DrawSwatchStrip(HDC hdc, const RECT& rc) {
    // Rich color test strip (live on-screen so DWM Magnification shows the exact filtered result).
    static const COLORREF kSwatches[] = {
        RGB(217, 56, 48),   // Red
        RGB(235, 118, 42),  // Orange
        RGB(236, 200, 52),  // Yellow
        RGB(118, 178, 56),  // Olive / Yellow-Green
        RGB(48, 168, 86),   // Green
        RGB(42, 168, 162),  // Teal
        RGB(44, 118, 224),  // Blue
        RGB(132, 74, 212),  // Purple
        RGB(218, 114, 164), // Pink
        RGB(136, 86, 44),   // Brown
    };
    constexpr int count = static_cast<int>(sizeof(kSwatches) / sizeof(kSwatches[0]));
    const int gap = S(4);
    const int totalW = rc.right - rc.left;
    const int swatchW = (totalW - gap * (count - 1)) / count;

    FillRect(hdc, &rc, g_app.cardBrush);

    for (int i = 0; i < count; ++i) {
        RECT r{};
        r.left   = rc.left + i * (swatchW + gap);
        r.top    = rc.top;
        r.right  = (i == count - 1) ? rc.right : (r.left + swatchW);
        r.bottom = rc.bottom;
        HBRUSH b = CreateSolidBrush(kSwatches[i]);
        FillRect(hdc, &r, b);
        DeleteObject(b);
    }
}

void PaintRoundedCard(HDC hdc, int x, int y, int w, int h, HBRUSH fill, COLORREF borderColor) {
    HPEN pen = CreatePen(PS_SOLID, 1, borderColor);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    HGDIOBJ oldBrush = SelectObject(hdc, fill);
    const int r = S(6);
    RoundRect(hdc, S(x), S(y), S(x + w), S(y + h), r, r);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

void CreateControls(HWND hwnd) {
    const int padX = 20;
    const int cardW = 420;

    // Header
    MakeLabel(hwnd, L"Color Filters", 0, padX, 14, 300, 30, g_app.fontTitle);
    g_app.lblStatus = MakeLabel(hwnd, L"Off — screen colors are unmodified", ID_LBL_STATUS,
                                padX, 44, cardW, 20, g_app.fontRegular);

    // Master Enable row (Card 1: y=72, h=46)
    g_app.chkEnable = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        S(padX + 14), S(85), S(20), S(20),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_CHK_ENABLE)), g_app.hInstance, nullptr);
    MakeLabel(hwnd, L"Turn on color filters", ID_LBL_ENABLE,
              padX + 38, 86, 260, 20, g_app.fontSemibold, SS_NOTIFY);

    // Subtle hint when no conflict; replaced by conflict banner when built-in filter is active.
    g_app.lblHint = MakeLabel(
        hwnd, L"Adjust how strongly colors are shifted and boosted across Windows 10.",
        0, padX + 4, 132, cardW - 8, 20, g_app.fontRegular);

    // Conflict Banner (hidden unless Windows 10 built-in filter is active)
    g_app.lblConflict = MakeLabel(
        hwnd, L"Windows built-in color filter is ON and may conflict.", ID_LBL_CONFLICT,
        padX + 12, 132, 272, 20, g_app.fontRegular);
    g_app.btnFixConflict = CreateWindowExW(
        0, L"BUTTON", L"Turn off built-in",
        WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON,
        S(padX + 292), S(128), S(116), S(26),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_BTN_FIX_CONFLICT)), g_app.hInstance, nullptr);
    SendMessageW(g_app.btnFixConflict, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontRegular), TRUE);

    // Filter Mode, Type & Sliders Card (Card 2: y=166, h=308)
    MakeLabel(hwnd, L"Filter mode", 0, padX + 14, 180, 90, 20, g_app.fontSemibold);
    g_app.comboMode = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
        S(padX + 106), S(176), S(296), S(140),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_COMBO_MODE)), g_app.hInstance, nullptr);
    SendMessageW(g_app.comboMode, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontRegular), TRUE);
    SendMessageW(g_app.comboMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Standard (Daltonize)"));
    SendMessageW(g_app.comboMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"GNOME: Correction (G-dH)"));
    SendMessageW(g_app.comboMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"GNOME: High Contrast (G-dH)"));
    SendMessageW(g_app.comboMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"GNOME: Simulation (G-dH)"));

    MakeLabel(hwnd, L"Color filter type", 0, padX + 14, 212, 220, 20, g_app.fontSemibold);

    g_app.radDeut = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_GROUP | BS_AUTORADIOBUTTON,
        S(padX + 16), S(236), S(20), S(20),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_RAD_DEUT)), g_app.hInstance, nullptr);
    MakeLabel(hwnd, L"Deuteranopia  (Red-green, green weak)", ID_LBL_DEUT,
              padX + 38, 237, 350, 20, g_app.fontRegular, SS_NOTIFY);

    g_app.radProt = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON,
        S(padX + 16), S(260), S(20), S(20),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_RAD_PROT)), g_app.hInstance, nullptr);
    MakeLabel(hwnd, L"Protanopia  (Red-green, red weak)", ID_LBL_PROT,
              padX + 38, 261, 350, 20, g_app.fontRegular, SS_NOTIFY);

    g_app.radTrit = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON,
        S(padX + 16), S(284), S(20), S(20),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_RAD_TRIT)), g_app.hInstance, nullptr);
    MakeLabel(hwnd, L"Tritanopia  (Blue-yellow)", ID_LBL_TRIT,
              padX + 38, 285, 350, 20, g_app.fontRegular, SS_NOTIFY);

    // Intensity slider
    MakeLabel(hwnd, L"Intensity", 0, padX + 14, 316, 180, 18, g_app.fontSemibold);
    g_app.lblIntensityVal = MakeLabel(hwnd, L"100%", ID_LBL_INTENSITY_VAL,
                                      padX + 346, 316, 56, 18, g_app.fontSemibold, SS_RIGHT);
    g_app.sliderIntensity = CreateWindowExW(
        0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_AUTOTICKS | TBS_HORZ | TBS_BOTTOM,
        S(padX + 12), S(336), S(392), S(28),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_SLIDER_INTENSITY)), g_app.hInstance, nullptr);
    SendMessageW(g_app.sliderIntensity, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(g_app.sliderIntensity, TBM_SETTICFREQ, 25, 0);
    SendMessageW(g_app.sliderIntensity, TBM_SETPAGESIZE, 0, 10);

    // Color boost slider
    MakeLabel(hwnd, L"Color boost", 0, padX + 14, 372, 180, 18, g_app.fontSemibold);
    g_app.lblBoostVal = MakeLabel(hwnd, L"50%", ID_LBL_BOOST_VAL,
                                  padX + 346, 372, 56, 18, g_app.fontSemibold, SS_RIGHT);
    g_app.sliderBoost = CreateWindowExW(
        0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_AUTOTICKS | TBS_HORZ | TBS_BOTTOM,
        S(padX + 12), S(392), S(392), S(28),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_SLIDER_BOOST)), g_app.hInstance, nullptr);
    SendMessageW(g_app.sliderBoost, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(g_app.sliderBoost, TBM_SETTICFREQ, 25, 0);
    SendMessageW(g_app.sliderBoost, TBM_SETPAGESIZE, 0, 10);

    // Live color swatch strip + Reset button
    MakeLabel(hwnd, L"Live color preview", 0, padX + 14, 427, 200, 16, g_app.fontRegular);
    g_app.swatchPreview = CreateWindowExW(
        0, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE | SS_OWNERDRAW,
        S(padX + 14), S(445), S(296), S(20),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_SWATCH_PREVIEW)), g_app.hInstance, nullptr);

    g_app.btnReset = CreateWindowExW(
        0, L"BUTTON", L"Reset",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        S(padX + 322), S(438), S(82), S(28),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_BTN_RESET)), g_app.hInstance, nullptr);
    SendMessageW(g_app.btnReset, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontRegular), TRUE);

    // Shortcut & Startup Card (Card 3: y=482, h=132)
    g_app.chkHotkey = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        S(padX + 14), S(496), S(20), S(20),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_CHK_HOTKEY)), g_app.hInstance, nullptr);
    MakeLabel(hwnd, L"Keyboard shortcut:", ID_LBL_HOTKEY,
              padX + 38, 497, 130, 20, g_app.fontSemibold, SS_NOTIFY);

    g_app.comboHotkey = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
        S(padX + 178), S(494), S(224), S(120),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_COMBO_HOTKEY)), g_app.hInstance, nullptr);
    SendMessageW(g_app.comboHotkey, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontRegular), TRUE);
    SendMessageW(g_app.comboHotkey, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Win + Ctrl + C  (Windows 11 default)"));
    SendMessageW(g_app.comboHotkey, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Ctrl + Alt + C"));
    SendMessageW(g_app.comboHotkey, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Win + Alt + C"));

    g_app.lblHotkeyStatus = MakeLabel(
        hwnd, L"", ID_LBL_HOTKEY_STATUS,
        padX + 38, 522, 368, 30, g_app.fontRegular);

    g_app.chkAutostart = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        S(padX + 14), S(556), S(20), S(20),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_CHK_AUTOSTART)), g_app.hInstance, nullptr);
    MakeLabel(hwnd, L"Start automatically with Windows (minimized to tray)", ID_LBL_AUTOSTART,
              padX + 38, 557, 366, 20, g_app.fontRegular, SS_NOTIFY);

    g_app.chkMinimizeTray = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        S(padX + 14), S(582), S(20), S(20),
        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_CHK_MINIMIZE_TRAY)), g_app.hInstance, nullptr);
    MakeLabel(hwnd, L"Minimize to system tray when closing window", ID_LBL_MINIMIZE_TRAY,
              padX + 38, 583, 366, 20, g_app.fontRegular, SS_NOTIFY);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == g_app.msgTaskbarCreated && g_app.msgTaskbarCreated != 0) {
        g_app.trayAdded = false;
        UpdateTrayIcon();
        return 0;
    }

    switch (msg) {
        case WM_CREATE:
            g_app.hwnd = hwnd;
            g_app.dpi = QueryWindowDpi(hwnd);
            RefreshThemeResources();
            RebuildFonts();
            TrySetDarkTitleBar(hwnd, g_app.theme.dark);
            CreateControls(hwnd);
            SyncControlsFromState();
            RefreshConflictBanner();
            UpdateHotkeyRegistration();
            TryRegisterSessionNotification(hwnd);
            ApplyCurrentFilter();
            return 0;

        case WM_ERASEBKGND: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, g_app.bgBrush);
            return 1;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            const int padX = 20;
            const int cardW = 420;
            PaintRoundedCard(hdc, padX, 72, cardW, 46, g_app.cardBrush, g_app.theme.border);
            if (g_app.conflictDetected) {
                PaintRoundedCard(hdc, padX, 123, cardW, 36, g_app.warnBrush, g_app.theme.warnText);
            }
            PaintRoundedCard(hdc, padX, 166, cardW, 308, g_app.cardBrush, g_app.theme.border);
            PaintRoundedCard(hdc, padX, 482, cardW, 132, g_app.cardBrush, g_app.theme.border);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<LPDRAWITEMSTRUCT>(lParam);
            if (dis && dis->CtlID == ID_SWATCH_PREVIEW) {
                DrawSwatchStrip(dis->hDC, dis->rcItem);
                return TRUE;
            }
            break;
        }

        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            HWND ctrl = reinterpret_cast<HWND>(lParam);
            const int id = GetDlgCtrlID(ctrl);

            if (id == ID_LBL_CONFLICT) {
                SetTextColor(hdc, g_app.theme.warnText);
                SetBkColor(hdc, g_app.theme.warnBg);
                return reinterpret_cast<LRESULT>(g_app.warnBrush);
            }
            if (id == ID_LBL_HOTKEY_STATUS && g_app.settings.hotkeyEnabled && !g_app.hotkeyRegistered) {
                SetTextColor(hdc, g_app.theme.errText);
                SetBkColor(hdc, g_app.theme.card);
                return reinterpret_cast<LRESULT>(g_app.cardBrush);
            }
            if (id == 0 && ctrl != g_app.lblStatus) {
                if (ctrl == g_app.lblHint) {
                    SetTextColor(hdc, g_app.theme.muted);
                    SetBkColor(hdc, g_app.theme.bg);
                    return reinterpret_cast<LRESULT>(g_app.bgBrush);
                }
                // Plain labels live either in the header or inside cards; use window bg for header.
                RECT rcCtrl{};
                GetWindowRect(ctrl, &rcCtrl);
                POINT pt{rcCtrl.left, rcCtrl.top};
                ScreenToClient(hwnd, &pt);
                if (pt.y < S(70)) {
                    SetTextColor(hdc, g_app.theme.text);
                    SetBkColor(hdc, g_app.theme.bg);
                    return reinterpret_cast<LRESULT>(g_app.bgBrush);
                }
            }
            if (id == ID_LBL_STATUS || id == ID_LBL_HOTKEY_STATUS) {
                const bool inHeader = (id == ID_LBL_STATUS);
                SetTextColor(hdc, g_app.theme.muted);
                SetBkColor(hdc, inHeader ? g_app.theme.bg : g_app.theme.card);
                return reinterpret_cast<LRESULT>(inHeader ? g_app.bgBrush : g_app.cardBrush);
            }

            SetTextColor(hdc, g_app.theme.text);
            SetBkColor(hdc, g_app.theme.card);
            return reinterpret_cast<LRESULT>(g_app.cardBrush);
        }

        case WM_CTLCOLORBTN: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkColor(hdc, g_app.theme.card);
            SetTextColor(hdc, g_app.theme.text);
            return reinterpret_cast<LRESULT>(g_app.cardBrush);
        }

        case WM_HSCROLL: {
            HWND slider = reinterpret_cast<HWND>(lParam);
            if (slider == g_app.sliderIntensity || slider == g_app.sliderBoost) {
                const int val = static_cast<int>(SendMessageW(slider, TBM_GETPOS, 0, 0));
                wchar_t buf[32]{};
                swprintf_s(buf, L"%d%%", val);
                if (slider == g_app.sliderIntensity) {
                    g_app.settings.intensity = cb::ClampPercent(val);
                    SetWindowTextW(g_app.lblIntensityVal, buf);
                } else {
                    g_app.settings.colorBoost = cb::ClampPercent(val);
                    SetWindowTextW(g_app.lblBoostVal, buf);
                }
                ApplyCurrentFilter();
                if (LOWORD(wParam) == TB_ENDTRACK) {
                    cb::SaveSettings(g_app.settings);
                }
                return 0;
            }
            break;
        }

        case WM_COMMAND: {
            const int id = LOWORD(wParam);
            const int code = HIWORD(wParam);

            switch (id) {
                case ID_LBL_ENABLE:
                    if (code == STN_CLICKED) ToggleFilterEnabled();
                    return 0;
                case ID_CHK_ENABLE:
                    g_app.settings.enabled = SendMessageW(g_app.chkEnable, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    ApplyCurrentFilter();
                    cb::SaveSettings(g_app.settings);
                    return 0;

                case ID_COMBO_MODE:
                    if (code == CBN_SELCHANGE) {
                        const int sel = static_cast<int>(SendMessageW(g_app.comboMode, CB_GETCURSEL, 0, 0));
                        if (sel >= 0 && sel <= 3) {
                            SetFilterMode(static_cast<cb::FilterMode>(sel));
                        }
                    }
                    return 0;

                case ID_LBL_DEUT:
                    if (code == STN_CLICKED) SetFilterType(cb::FilterType::Deuteranopia);
                    return 0;
                case ID_RAD_DEUT:
                    SetFilterType(cb::FilterType::Deuteranopia);
                    return 0;

                case ID_LBL_PROT:
                    if (code == STN_CLICKED) SetFilterType(cb::FilterType::Protanopia);
                    return 0;
                case ID_RAD_PROT:
                    SetFilterType(cb::FilterType::Protanopia);
                    return 0;

                case ID_LBL_TRIT:
                    if (code == STN_CLICKED) SetFilterType(cb::FilterType::Tritanopia);
                    return 0;
                case ID_RAD_TRIT:
                    SetFilterType(cb::FilterType::Tritanopia);
                    return 0;

                case ID_BTN_RESET:
                    g_app.settings.intensity = cb::kDefaultIntensity;
                    g_app.settings.colorBoost = cb::kDefaultColorBoost;
                    SyncControlsFromState();
                    ApplyCurrentFilter();
                    cb::SaveSettings(g_app.settings);
                    return 0;

                case ID_LBL_HOTKEY:
                    if (code == STN_CLICKED) {
                        g_app.settings.hotkeyEnabled = !g_app.settings.hotkeyEnabled;
                        SyncControlsFromState();
                        UpdateHotkeyRegistration();
                        cb::SaveSettings(g_app.settings);
                    }
                    return 0;
                case ID_CHK_HOTKEY:
                    g_app.settings.hotkeyEnabled = SendMessageW(g_app.chkHotkey, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    EnableWindow(g_app.comboHotkey, g_app.settings.hotkeyEnabled ? TRUE : FALSE);
                    UpdateHotkeyRegistration();
                    cb::SaveSettings(g_app.settings);
                    InvalidateRect(g_app.lblHotkeyStatus, nullptr, TRUE);
                    return 0;

                case ID_COMBO_HOTKEY:
                    if (code == CBN_SELCHANGE) {
                        const int sel = static_cast<int>(SendMessageW(g_app.comboHotkey, CB_GETCURSEL, 0, 0));
                        if (sel >= 0 && sel <= 2) {
                            g_app.settings.hotkey = static_cast<cb::HotkeyChoice>(sel);
                            UpdateHotkeyRegistration();
                            cb::SaveSettings(g_app.settings);
                            InvalidateRect(g_app.lblHotkeyStatus, nullptr, TRUE);
                        }
                    }
                    return 0;

                case ID_LBL_AUTOSTART:
                    if (code == STN_CLICKED) {
                        g_app.settings.startWithWindows = !g_app.settings.startWithWindows;
                        SyncControlsFromState();
                        cb::SaveSettings(g_app.settings);
                    }
                    return 0;
                case ID_CHK_AUTOSTART:
                    g_app.settings.startWithWindows = SendMessageW(g_app.chkAutostart, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    cb::SaveSettings(g_app.settings);
                    return 0;

                case ID_LBL_MINIMIZE_TRAY:
                    if (code == STN_CLICKED) {
                        g_app.settings.minimizeToTray = !g_app.settings.minimizeToTray;
                        SyncControlsFromState();
                        cb::SaveSettings(g_app.settings);
                    }
                    return 0;
                case ID_CHK_MINIMIZE_TRAY:
                    g_app.settings.minimizeToTray = SendMessageW(g_app.chkMinimizeTray, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    cb::SaveSettings(g_app.settings);
                    return 0;

                case ID_BTN_FIX_CONFLICT:
                    cb::MagnifierController::DisableSystemColorFilterInRegistry();
                    RefreshConflictBanner();
                    ApplyCurrentFilter();
                    MessageBoxW(
                        hwnd,
                        L"Windows' built-in color filter flag was set to Off.\n\n"
                        L"If colors still look double-filtered, open Settings > Ease of Access > "
                        L"Color filters and toggle it off once so DWM refreshes.",
                        L"Built-in Color Filter Disabled",
                        MB_OK | MB_ICONINFORMATION);
                    return 0;

                // Tray menu commands
                case IDM_TRAY_TOGGLE:
                    ToggleFilterEnabled();
                    return 0;
                case IDM_TRAY_DEUT:
                    SetFilterType(cb::FilterType::Deuteranopia);
                    return 0;
                case IDM_TRAY_PROT:
                    SetFilterType(cb::FilterType::Protanopia);
                    return 0;
                case IDM_TRAY_TRIT:
                    SetFilterType(cb::FilterType::Tritanopia);
                    return 0;
                case IDM_TRAY_MODE_STANDARD:
                    SetFilterMode(cb::FilterMode::Standard);
                    return 0;
                case IDM_TRAY_MODE_GNOME_COR:
                    SetFilterMode(cb::FilterMode::GnomeCorrection);
                    return 0;
                case IDM_TRAY_MODE_GNOME_HC:
                    SetFilterMode(cb::FilterMode::GnomeHighContrast);
                    return 0;
                case IDM_TRAY_MODE_GNOME_SIM:
                    SetFilterMode(cb::FilterMode::GnomeSimulation);
                    return 0;
                case IDM_TRAY_SETTINGS:
                    ShowSettingsWindow();
                    return 0;
                case IDM_TRAY_EXIT:
                    g_app.exiting = true;
                    DestroyWindow(hwnd);
                    return 0;
            }
            break;
        }

        case WM_HOTKEY:
            if (static_cast<int>(wParam) == kHotkeyId) {
                ToggleFilterEnabled();
                return 0;
            }
            break;

        case WM_APP_TRAY:
            if (lParam == WM_LBUTTONDBLCLK) {
                ShowSettingsWindow();
            } else if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
                ShowTrayContextMenu();
            }
            return 0;

        case WM_APP_SHOW_SETTINGS:
            ShowSettingsWindow();
            return 0;

        case WM_DISPLAYCHANGE:
            ApplyCurrentFilter();
            return 0;

        case WM_POWERBROADCAST:
            if (wParam == PBT_APMRESUMEAUTOMATIC || wParam == PBT_APMRESUMESUSPEND) {
                ApplyCurrentFilter();
            }
            return TRUE;

        case WM_WTSSESSION_CHANGE:
            // WTS_SESSION_UNLOCK (0x8) or WTS_CONSOLE_CONNECT (0x1)
            if (wParam == 0x8 || wParam == 0x1) {
                ApplyCurrentFilter();
            }
            return 0;

        case WM_SETTINGCHANGE: {
            const wchar_t* area = reinterpret_cast<const wchar_t*>(lParam);
            if (area && _wcsicmp(area, L"ImmersiveColorSet") == 0) {
                RefreshThemeResources();
                TrySetDarkTitleBar(hwnd, g_app.theme.dark);
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            return 0;
        }

        case WM_CLOSE:
            if (g_app.settings.minimizeToTray && !g_app.exiting) {
                ShowWindow(hwnd, SW_HIDE);
                return 0;
            }
            g_app.exiting = true;
            DestroyWindow(hwnd);
            return 0;

        case WM_ENDSESSION:
            if (wParam) {
                cb::SaveSettings(g_app.settings);
                g_app.mag.Shutdown();
                RemoveTrayIcon();
            }
            return 0;

        case WM_DESTROY:
            cb::SaveSettings(g_app.settings);
            if (g_app.hotkeyRegistered) {
                UnregisterHotKey(hwnd, kHotkeyId);
                g_app.hotkeyRegistered = false;
            }
            TryUnregisterSessionNotification(hwnd);
            RemoveTrayIcon();
            g_app.mag.Shutdown();
            if (g_app.bgBrush)      DeleteObject(g_app.bgBrush);
            if (g_app.cardBrush)    DeleteObject(g_app.cardBrush);
            if (g_app.warnBrush)    DeleteObject(g_app.warnBrush);
            if (g_app.fontRegular)  DeleteObject(g_app.fontRegular);
            if (g_app.fontSemibold) DeleteObject(g_app.fontSemibold);
            if (g_app.fontTitle)    DeleteObject(g_app.fontTitle);
            if (g_app.iconActive)   DestroyIcon(g_app.iconActive);
            if (g_app.iconInactive) DestroyIcon(g_app.iconInactive);
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool HasTrayFlag() {
    const wchar_t* cmd = GetCommandLineW();
    return cmd && (wcsstr(cmd, L"--tray") != nullptr);
}

} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    // Ensure only one instance manages the global DWM color effect.
    HANDLE mutex = CreateMutexW(nullptr, FALSE, kMutexName);
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(kWindowClass, nullptr);
        if (existing) {
            PostMessageW(existing, WM_APP_SHOW_SETTINGS, 0, 0);
        }
        CloseHandle(mutex);
        return 0;
    }

    TryEnableSystemDpiAwareness();

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC  = ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    g_app.hInstance         = hInstance;
    g_app.settings          = cb::LoadSettings();
    g_app.msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    g_app.iconActive        = cb::CreateAppIcon(32, true);
    g_app.iconInactive      = cb::CreateAppIcon(32, false);

    // Query system DPI before computing initial window size.
    {
        HDC hdc = GetDC(nullptr);
        const int sysDpi = GetDeviceCaps(hdc, LOGPIXELSX);
        ReleaseDC(nullptr, hdc);
        g_app.dpi = sysDpi > 0 ? static_cast<UINT>(sysDpi) : 96;
    }

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = WindowProc;
    wc.hInstance     = hInstance;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon         = g_app.settings.enabled ? g_app.iconActive : g_app.iconInactive;
    wc.hIconSm       = wc.hIcon;
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) {
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc{0, 0, S(460), S(634)};
    AdjustWindowRectEx(&rc, style, FALSE, 0);
    const int winW = rc.right - rc.left;
    const int winH = rc.bottom - rc.top;

    const int screenW = GetSystemMetrics(SM_CXSCREEN);
    const int screenH = GetSystemMetrics(SM_CYSCREEN);
    const int posX = (screenW - winW) / 2;
    const int posY = (screenH - winH) / 2;

    HWND hwnd = CreateWindowExW(
        0, kWindowClass, kWindowTitle, style,
        posX, posY, winW, winH,
        nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) {
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    if (!HasTrayFlag()) {
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
    }

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (mutex) CloseHandle(mutex);
    return static_cast<int>(msg.wParam);
}
