#pragma once

#include "color_math.h"

#ifdef _WIN32
namespace cb {

// Loads persisted settings from HKCU\Software\Win10ColorFilters.
// Missing values keep sensible defaults.
FilterSettings LoadSettings();

// Persists settings to HKCU\Software\Win10ColorFilters and updates autostart registry value.
bool SaveSettings(const FilterSettings& settings);

// Adds or removes HKCU\Software\Microsoft\Windows\CurrentVersion\Run\Win10ColorFilters.
bool SetStartWithWindows(bool enabled);

// Reads whether Windows Run key currently enables autostart for this app.
bool GetStartWithWindows();

// Returns true if the current Windows 10 user theme uses light mode for apps.
bool IsSystemLightTheme();

} // namespace cb
#endif // _WIN32
