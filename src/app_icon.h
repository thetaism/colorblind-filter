#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace cb {

// Generates a crisp procedural HICON (concentric color wheel / eye ring) without requiring
// external binary .ico files. Caller owns the returned HICON and must call DestroyIcon().
HICON CreateAppIcon(int size, bool active);

} // namespace cb
#endif // _WIN32
