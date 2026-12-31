#pragma once

#include "color_math.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace cb {

// Thin wrapper around Windows Magnification API (Magnification.dll).
// Loads functions dynamically via LoadLibraryW/GetProcAddress so the project builds cleanly
// on both MSVC and MinGW-w64 without import-library quirks.
class MagnifierController {
public:
    MagnifierController() = default;
    ~MagnifierController();

    MagnifierController(const MagnifierController&) = delete;
    MagnifierController& operator=(const MagnifierController&) = delete;

    // Initializes Magnification.dll and MagInitialize().
    bool Initialize();

    // Resets screen effect to identity and shuts down Magnification API.
    void Shutdown();

    bool IsInitialized() const { return initialized_; }

    // Applies the given 5x5 row-vector color matrix system-wide.
    bool ApplyMatrix(const ColorMatrix5x5& matrix);

    // Resets the system-wide color effect back to identity (unfiltered).
    bool Reset();

    // Human-readable last error description (empty if OK).
    const wchar_t* LastError() const { return lastError_; }

    // Returns true if Windows 10's built-in Color Filters are currently active
    // (HKCU\Software\Microsoft\ColorFiltering\Active == 1).
    static bool IsSystemColorFilterActive();

    // Attempts to disable Windows 10's built-in Color Filters in the registry.
    // Note: Windows may require toggling Win+Ctrl+C or opening Settings to refresh DWM immediately.
    static bool DisableSystemColorFilterInRegistry();

private:
    using FnMagInitialize                 = BOOL(WINAPI*)();
    using FnMagUninitialize               = BOOL(WINAPI*)();
    using FnMagSetFullscreenColorEffect   = BOOL(WINAPI*)(void* pEffect);

    HMODULE module_                       = nullptr;
    FnMagInitialize fnInit_               = nullptr;
    FnMagUninitialize fnUninit_           = nullptr;
    FnMagSetFullscreenColorEffect fnSet_  = nullptr;
    bool initialized_                     = false;
    bool effectApplied_                   = false;
    wchar_t lastError_[256]{};

    void SetError(const wchar_t* msg);
};

} // namespace cb
#endif // _WIN32
