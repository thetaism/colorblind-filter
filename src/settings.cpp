#include "settings.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>

namespace cb {

namespace {

constexpr const wchar_t* kSettingsKey   = L"Software\\Win10ColorFilters";
constexpr const wchar_t* kRunKey        = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t* kRunValueName  = L"Win10ColorFilters";
constexpr const wchar_t* kThemeKey      = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";

DWORD ReadDword(HKEY hKey, const wchar_t* name, DWORD defaultValue) {
    DWORD value = defaultValue;
    DWORD type = 0;
    DWORD size = sizeof(value);
    if (RegQueryValueExW(hKey, name, nullptr, &type,
                         reinterpret_cast<LPBYTE>(&value), &size) != ERROR_SUCCESS ||
        type != REG_DWORD) {
        return defaultValue;
    }
    return value;
}

void WriteDword(HKEY hKey, const wchar_t* name, DWORD value) {
    RegSetValueExW(hKey, name, 0, REG_DWORD,
                   reinterpret_cast<const BYTE*>(&value), sizeof(value));
}

std::wstring GetCurrentExecutablePath() {
    wchar_t buffer[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        return L"";
    }
    return std::wstring(buffer, len);
}

} // namespace

FilterSettings LoadSettings() {
    FilterSettings s;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kSettingsKey, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        s.enabled        = ReadDword(hKey, L"Enabled", s.enabled ? 1 : 0) != 0;
        const DWORD fm   = ReadDword(hKey, L"FilterMode", static_cast<DWORD>(s.filterMode));
        if (fm <= 3) {
            s.filterMode = static_cast<FilterMode>(fm);
        }
        const DWORD ft   = ReadDword(hKey, L"FilterType", static_cast<DWORD>(s.filterType));
        if (ft <= 2) {
            s.filterType = static_cast<FilterType>(ft);
        }
        s.intensity      = ClampPercent(static_cast<int>(ReadDword(hKey, L"Intensity", static_cast<DWORD>(s.intensity))));
        s.colorBoost     = ClampPercent(static_cast<int>(ReadDword(hKey, L"ColorBoost", static_cast<DWORD>(s.colorBoost))));
        s.hotkeyEnabled  = ReadDword(hKey, L"HotkeyEnabled", s.hotkeyEnabled ? 1 : 0) != 0;
        const DWORD hk   = ReadDword(hKey, L"Hotkey", static_cast<DWORD>(s.hotkey));
        if (hk <= 2) {
            s.hotkey     = static_cast<HotkeyChoice>(hk);
        }
        s.minimizeToTray = ReadDword(hKey, L"MinimizeToTray", s.minimizeToTray ? 1 : 0) != 0;
        RegCloseKey(hKey);
    }
    s.startWithWindows = GetStartWithWindows();
    return s;
}

bool SaveSettings(const FilterSettings& s) {
    HKEY hKey = nullptr;
    DWORD disposition = 0;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kSettingsKey, 0, nullptr, 0,
                        KEY_SET_VALUE, nullptr, &hKey, &disposition) != ERROR_SUCCESS) {
        return false;
    }

    WriteDword(hKey, L"Enabled",        s.enabled ? 1 : 0);
    WriteDword(hKey, L"FilterMode",     static_cast<DWORD>(s.filterMode));
    WriteDword(hKey, L"FilterType",     static_cast<DWORD>(s.filterType));
    WriteDword(hKey, L"Intensity",      static_cast<DWORD>(ClampPercent(s.intensity)));
    WriteDword(hKey, L"ColorBoost",     static_cast<DWORD>(ClampPercent(s.colorBoost)));
    WriteDword(hKey, L"HotkeyEnabled",  s.hotkeyEnabled ? 1 : 0);
    WriteDword(hKey, L"Hotkey",         static_cast<DWORD>(s.hotkey));
    WriteDword(hKey, L"MinimizeToTray", s.minimizeToTray ? 1 : 0);
    RegCloseKey(hKey);

    SetStartWithWindows(s.startWithWindows);
    return true;
}

bool SetStartWithWindows(bool enabled) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS) {
        return false;
    }

    LONG status = ERROR_SUCCESS;
    if (enabled) {
        const std::wstring exePath = GetCurrentExecutablePath();
        if (exePath.empty()) {
            RegCloseKey(hKey);
            return false;
        }
        const std::wstring command = L"\"" + exePath + L"\" --tray";
        const DWORD bytes = static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t));
        status = RegSetValueExW(hKey, kRunValueName, 0, REG_SZ,
                                reinterpret_cast<const BYTE*>(command.c_str()), bytes);
    } else {
        status = RegDeleteValueW(hKey, kRunValueName);
        if (status == ERROR_FILE_NOT_FOUND) {
            status = ERROR_SUCCESS;
        }
    }

    RegCloseKey(hKey);
    return status == ERROR_SUCCESS;
}

bool GetStartWithWindows() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    DWORD size = 0;
    const LONG status = RegQueryValueExW(hKey, kRunValueName, nullptr, &type, nullptr, &size);
    RegCloseKey(hKey);
    return (status == ERROR_SUCCESS && type == REG_SZ && size > 0);
}

bool IsSystemLightTheme() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kThemeKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return true;
    }
    const DWORD light = ReadDword(hKey, L"AppsUseLightTheme", 1);
    RegCloseKey(hKey);
    return light != 0;
}

} // namespace cb
#endif // _WIN32
