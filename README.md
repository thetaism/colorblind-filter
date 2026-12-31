# Color Filters for Windows 10

A lightweight, zero-dependency native Win32 C++ utility that brings Windows 11-style colorblind filters with **Intensity** and **Color Boost** sliders to Windows 10.

## Features

- **System-wide colorblind filters** via the Windows Magnification API (`MagSetFullscreenColorEffect`):
  - **Deuteranopia** (Red-green, green weak)
  - **Protanopia** (Red-green, red weak)
  - **Tritanopia** (Blue-yellow)
- **Intensity slider (0%–100%)**: Scales the daltonization correction strength smoothly from unmodified (`0%`) to full remapping (`100%`). Default: `100%`.
- **Color Boost slider (0%–100%)**: Amplifies channel separation along the visible opponent axis and applies a Rec.709 luminance-preserving saturation boost (up to `1.35×`). When `Intensity = 0%`, Color Boost acts as a pure vibrancy lift without hue shift. Default: `50%`.
- **Neutral-gray preservation**: Every `(filter, intensity, color boost)` combination preserves pure white, pure black, and neutral grays without introducing color tints.
- **Live color preview strip**: Updates instantaneously via DWM as you drag the sliders.
- **System tray icon**: Double-click to open settings, right-click to toggle or switch filter modes, clean restore to unmodified colors on exit.
- **Global toggle hotkey**: Defaults to `Win + Ctrl + C` (matching Windows 11), with `Ctrl + Alt + C` and `Win + Alt + C` fallbacks if Windows 10 reserves `Win + Ctrl + C`.
- **Persistence & autostart**: Saves settings under `HKCU\Software\Win10ColorFilters` and optionally registers `HKCU\Software\Microsoft\Windows\CurrentVersion\Run\Win10ColorFilters` with `--tray`.
- **Windows 10 conflict detection**: Detects if Windows 10's built-in Color Filters (`HKCU\Software\Microsoft\ColorFiltering\Active`) are enabled and provides a warning banner with a one-click fix button.
- **Session/display resilience**: Re-applies the active filter automatically after display changes, sleep/resume, and lock/unlock; re-creates the tray icon if `explorer.exe` restarts.
- **Light & Dark mode support**: Automatically follows Windows 10 app theme preference (`AppsUseLightTheme`).

## Building on Windows 10

> Note: No external frameworks or `.ico` binary assets are required; the app generates its tray/window icon procedurally and loads `Magnification.dll`, `dwmapi.dll`, and `wtsapi32.dll` dynamically at runtime.

### Option A: One-click script (`build.bat`)

Run from either a **Developer Command Prompt for VS** (MSVC) or a shell with **MinGW-w64 (`g++` + `windres`)** on `PATH`:

```bat
build.bat
```

This compiles `build\Win10ColorFilters.exe` and runs `build\test_color_math.exe`.

### Option B: CMake

```bat
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Running Unit Tests on macOS / Linux

The color math module (`src/color_math.h` / `src/color_math.cpp`) is pure standard C++17 with no Windows dependencies:

```bash
clang++ -std=c++17 -Wall -Wextra -Wpedantic -O2 src/color_math.cpp tests/test_color_math.cpp -o /tmp/test_color_math && /tmp/test_color_math
```

## How the Math Works

Microsoft does not publish the exact proprietary matrices used by Windows 11's Intensity and Color Boost sliders. This project uses a well-grounded linear-algebra pipeline designed specifically for the single 5×5 matrix constraint of `MagSetFullscreenColorEffect`:

1. **Simulation (`S`)**: Uses Machado, Oliveira, and Fernandes (2009) severity-`1.0` dichromacy simulation matrices for Deuteranopia, Protanopia, and Tritanopia.
2. **Daltonization (`D`)**: Computes lost contrast error `E = I - S` and redistributes it into visible channels via deficiency-specific redistribution matrices `R`, yielding `D = I + R · (I - S)`.
3. **Intensity & Color Boost composition**:
   - `daltonStrength = t · (1 + 0.60 · b)` where `t = intensity / 100`, `b = colorBoost / 100`
   - `saturation = 1 + 0.35 · b`
   - `M = Sat(saturation) · (I + daltonStrength · (D - I))`
4. **Row-vector transpose**: `MAGCOLOREFFECT` transforms row vectors (`[R, G, B, A, 1] · M`), so the upper-left 3×3 block of `M` is transposed before uploading to Windows.

## Important Windows 10 Notes

- **Built-in Color Filters conflict**: Both Windows 10's built-in Color Filters and `MagSetFullscreenColorEffect` share the same DWM fullscreen color transform slot (last-write-wins). Turn off Windows' built-in filter in **Settings → Ease of Access → Color filters** so they do not override each other.
- **Exclusive fullscreen games**: Because `MagSetFullscreenColorEffect` operates at the Desktop Window Manager (DWM) compositor level, it applies across desktop apps, videos, and **borderless fullscreen** games. Legacy exclusive fullscreen games that bypass DWM may not reflect the filter.
- **Screenshots / screen sharing**: Just like Windows 11's native filters, `MagSetFullscreenColorEffect` modifies the final display output, so standard screenshots/recordings remain unaltered for other viewers.
- **Color space note**: `MagSetFullscreenColorEffect` applies a single affine 5×5 matrix in compositor space (no per-pixel sRGB gamma decode/encode). This enables zero-latency, zero-CPU-overhead filtering across the whole desktop.
- **Clean exit**: Always exit via the tray menu (**Exit**) or close the app with minimize-to-tray disabled so it resets the screen effect to the identity matrix cleanly.
