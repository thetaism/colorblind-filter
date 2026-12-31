# Color Filters for Windows 10

This is a simple app I built to replicate the colorblind filters (with Intensity and Color Boost sliders) from Windows 11, since my eyes prefer the colors on my monitor when light Tritanopia is enabled.

It's a small native Win32 C++ utility that uses Windows' built-in Magnification API (`MagSetFullscreenColorEffect`) to apply Deuteranopia, Protanopia, or Tritanopia filters system-wide.

## Features

- **Deuteranopia**, **Protanopia**, and **Tritanopia** filters
- **Four filter modes**:
  - **Standard (Daltonize)** — LMS-based daltonization with Intensity and Color Boost sliders
  - **GNOME: Correction (G-dH)**, **High Contrast**, and **Simulation** — exact ports of the shaders from [G-dH/gnome-colorblind-filters](https://github.com/G-dH/gnome-colorblind-filters) (with Intensity mapped directly to `STRENGTH` and Color Boost = 0% matching the extension bit-for-bit)
- **Intensity** and **Color Boost** sliders (0%–100%)
- **System tray icon** and global toggle shortcut (`Win + Ctrl + C`, with `Ctrl + Alt + C` and `Win + Alt + C` fallbacks)
- **Live color preview** strip inside the window
- **Saves settings** automatically, with optional start with Windows (`--tray`)
- **Conflict warning** if Windows 10's built-in color filter is turned on
- Matches Windows 10 light and dark mode

## Building on Windows 10

Run `build.bat` from a **Developer Command Prompt for VS** (MSVC) or a shell with **MinGW-w64 (`g++` + `windres`)**:

```bat
build.bat
```

Or with CMake:

```bat
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Notes

- **KDE Plasma 6 version:** See [kde-plasma6/README.md](kde-plasma6/README.md) for the native KWin Wayland/X11 effect plugin and System Settings module sharing the exact same math engine.
- Turn off Windows 10's built-in **Settings → Ease of Access → Color filters** so it doesn't fight with this app over the same DWM color transform.
- Exit from the tray menu (**Exit**) to cleanly restore unmodified screen colors.
