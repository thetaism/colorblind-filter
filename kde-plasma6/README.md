# Win11 Color Filters for KDE Plasma 6

Native KWin Wayland/X11 desktop effect plugin + System Settings configuration module (`KCModule`) sharing the exact same color math engine (`../src/color_math.cpp`) as the Windows 10 app.

Targets the latest **KDE Plasma 6** releases (`v6.8.x` stable using `GLShader`, and automatically switches to `FragmentShaderInfo` when built against Plasma `6.9` / `master`).

## Features

- **Same four filter modes** as the Windows 10 app:
  - **Standard (Daltonize)** (fixed non-crushing LMS-based Deuteranopia / Protanopia / Tritanopia)
  - **GNOME: Correction (G-dH)**
  - **GNOME: High Contrast (G-dH)**
  - **GNOME: Simulation (G-dH)**
- **Intensity** and **Color Boost** sliders (`0%–100%`) with a live 10-swatch preview strip and Reset button inside System Settings
- **Color space toggle:** Default **linear light** preserves HDR headroom; check **Apply in gamma-encoded sRGB space** (and set Color Boost to `0%`) for exact visual parity with `G-dH/gnome-colorblind-filters`
- **HDR & color-management aware** GLSL shader (`colormanagement.glsl` + `saturation.glsl`, scale-invariant linear 3×3 matrix)
- **Global shortcut:** `Meta + Ctrl + C` toggles the filter on/off live (customizable in **System Settings → Keyboard → Shortcuts → KWin**)
- Saves settings in `~/.config/kwinrc` under `[Effect-win11colorfilters]`

## Dependencies

- **Arch / CachyOS:**
  ```bash
  sudo pacman -S cmake extra-cmake-modules ninja qt6-base kwin kconfig kcoreaddons kglobalaccel ki18n kcmutils kwindowsystem
  ```
- **Fedora:**
  ```bash
  sudo dnf install cmake extra-cmake-modules ninja-build qt6-qtbase-devel kwin-devel kf6-kconfig-devel kf6-kcoreaddons-devel kf6-kglobalaccel-devel kf6-ki18n-devel kf6-kcmutils-devel kf6-kwindowsystem-devel
  ```
- **Debian / Ubuntu (Plasma 6):**
  ```bash
  sudo apt install cmake extra-cmake-modules ninja-build qt6-base-dev kwin-dev libkf6config-dev libkf6coreaddons-dev libkf6globalaccel-dev libkf6i18n-dev libkf6kcmutils-dev libkf6windowsystem-dev
  ```

## Build & Install

```bash
cd kde-plasma6
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

Then:
1. Log out and log back in (or run `qdbus6 org.kde.KWin /KWin reconfigure` — note KWin on Wayland usually needs a re-login to discover a newly installed C++ effect plugin).
2. Open **System Settings → Window Management → Desktop Effects → Accessibility**.
3. Disable KDE's built-in **Colorblindness Correction** (in Accessibility settings) if active so they don't stack.
4. Enable **Win11 Color Filters** and click its **Configure** icon to choose your mode, filter type, **Intensity**, and **Color boost**.
5. Press **`Meta + Ctrl + C`** anytime to toggle the filter on/off.

## Uninstall

```bash
sudo rm -f /usr/lib/qt6/plugins/kwin/effects/plugins/win11colorfilters.so \
           /usr/lib/qt6/plugins/kwin/effects/configs/kcm_win11colorfilters.so
```
*(Plugin dir may be `/usr/lib64/qt6/plugins/...` or `/usr/lib/x86_64-linux-gnu/qt6/plugins/...` depending on your distro.)*
