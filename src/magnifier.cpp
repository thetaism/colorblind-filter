#include "magnifier.h"

#ifdef _WIN32

#include <cwchar>

namespace cb {

namespace {

constexpr const wchar_t* kSystemColorFilteringKey = L"Software\\Microsoft\\ColorFiltering";

// Local layout-identical copy of Win32 MAGCOLOREFFECT (5x5 float array).
struct LocalMagColorEffect {
    float transform[5][5];
};

LocalMagColorEffect ToMagEffect(const ColorMatrix5x5& src) {
    LocalMagColorEffect dst{};
    for (int r = 0; r < 5; ++r) {
        for (int c = 0; c < 5; ++c) {
            dst.transform[r][c] = src.transform[r][c];
        }
    }
    return dst;
}

} // namespace

MagnifierController::~MagnifierController() {
    Shutdown();
}

void MagnifierController::SetError(const wchar_t* msg) {
    if (!msg) {
        lastError_[0] = L'\0';
        return;
    }
    wcsncpy_s(lastError_, msg, _TRUNCATE);
}

bool MagnifierController::Initialize() {
    if (initialized_) {
        return true;
    }
    SetError(L"");

    module_ = LoadLibraryW(L"Magnification.dll");
    if (!module_) {
        SetError(L"Failed to load Magnification.dll. This requires Windows 8/10/11.");
        return false;
    }

    fnInit_   = reinterpret_cast<FnMagInitialize>(GetProcAddress(module_, "MagInitialize"));
    fnUninit_ = reinterpret_cast<FnMagUninitialize>(GetProcAddress(module_, "MagUninitialize"));
    fnSet_    = reinterpret_cast<FnMagSetFullscreenColorEffect>(
        GetProcAddress(module_, "MagSetFullscreenColorEffect"));

    if (!fnInit_ || !fnUninit_ || !fnSet_) {
        SetError(L"Magnification.dll is missing required fullscreen color effect exports.");
        FreeLibrary(module_);
        module_ = nullptr;
        return false;
    }

    if (!fnInit_()) {
        SetError(L"MagInitialize() failed.");
        FreeLibrary(module_);
        module_ = nullptr;
        fnInit_ = nullptr;
        fnUninit_ = nullptr;
        fnSet_ = nullptr;
        return false;
    }

    initialized_ = true;
    return true;
}

void MagnifierController::Shutdown() {
    if (initialized_) {
        if (effectApplied_ && fnSet_) {
            LocalMagColorEffect identity = ToMagEffect(IdentityMatrix5x5());
            fnSet_(&identity);
            effectApplied_ = false;
        }
        if (fnUninit_) {
            fnUninit_();
        }
        initialized_ = false;
    }
    if (module_) {
        FreeLibrary(module_);
        module_ = nullptr;
    }
    fnInit_ = nullptr;
    fnUninit_ = nullptr;
    fnSet_ = nullptr;
}

bool MagnifierController::ApplyMatrix(const ColorMatrix5x5& matrix) {
    if (!initialized_ && !Initialize()) {
        return false;
    }
    LocalMagColorEffect effect = ToMagEffect(matrix);
    if (!fnSet_(&effect)) {
        SetError(L"MagSetFullscreenColorEffect() failed. DWM composition may be unavailable.");
        return false;
    }
    effectApplied_ = true;
    SetError(L"");
    return true;
}

bool MagnifierController::Reset() {
    if (!initialized_) {
        return true;
    }
    LocalMagColorEffect identity = ToMagEffect(IdentityMatrix5x5());
    const bool ok = fnSet_(&identity) != FALSE;
    if (ok) {
        effectApplied_ = false;
        SetError(L"");
    } else {
        SetError(L"Failed to reset screen color effect.");
    }
    return ok;
}

bool MagnifierController::IsSystemColorFilterActive() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kSystemColorFilteringKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    DWORD active = 0;
    DWORD type = 0;
    DWORD size = sizeof(active);
    const LONG status = RegQueryValueExW(hKey, L"Active", nullptr, &type,
                                         reinterpret_cast<LPBYTE>(&active), &size);
    RegCloseKey(hKey);
    return (status == ERROR_SUCCESS && type == REG_DWORD && active == 1);
}

bool MagnifierController::DisableSystemColorFilterInRegistry() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kSystemColorFilteringKey, 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    DWORD zero = 0;
    const LONG status = RegSetValueExW(hKey, L"Active", 0, REG_DWORD,
                                       reinterpret_cast<const BYTE*>(&zero), sizeof(zero));
    RegCloseKey(hKey);
    return status == ERROR_SUCCESS;
}

} // namespace cb
#endif // _WIN32
