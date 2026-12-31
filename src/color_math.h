#pragma once

#include <cstdint>

namespace cb {

enum class FilterType : int {
    Deuteranopia = 0, // Red-green (green weak / M-cone)
    Protanopia   = 1, // Red-green (red weak / L-cone)
    Tritanopia   = 2, // Blue-yellow (S-cone)
};

enum class FilterMode : int {
    Standard          = 0, // Fixed LMS-based Daltonization (non-crushing)
    GnomeCorrection   = 1, // Exact G-dH/gnome-colorblind-filters Correction (modes 0, 2, 4)
    GnomeHighContrast = 2, // Exact G-dH/gnome-colorblind-filters High Contrast (modes 1, 3, 4)
    GnomeSimulation   = 3, // Exact G-dH/gnome-colorblind-filters Simulation (modes 5, 6, 7)
};

enum class HotkeyChoice : int {
    WinCtrlC  = 0, // Matches Windows 11 built-in shortcut
    CtrlAltC  = 1, // Safe fallback if Windows 10 reserves Win+Ctrl+C
    WinAltC   = 2, // Alternative global toggle
};

struct FilterSettings {
    bool enabled            = false;
    FilterMode filterMode   = FilterMode::Standard;
    FilterType filterType   = FilterType::Deuteranopia;
    int intensity           = 100; // 0..100
    int colorBoost          = 50;  // 0..100
    bool hotkeyEnabled      = true;
    HotkeyChoice hotkey     = HotkeyChoice::WinCtrlC;
    bool startWithWindows   = false;
    bool minimizeToTray     = true;
};

// Matches Win32 MAGCOLOREFFECT memory layout:
// Row-major 5x5 matrix using ROW-VECTOR multiplication:
//   [R_out, G_out, B_out, A_out, 1] = [R_in, G_in, B_in, A_in, 1] * transform
// Rows represent input channels; columns represent output channels.
struct ColorMatrix5x5 {
    float transform[5][5];
};

// 3x3 matrix in standard math (column-vector) form: out = M * in.
struct Mat3 {
    float m[3][3];
};

constexpr int kDefaultIntensity  = 100;
constexpr int kDefaultColorBoost = 50;

int ClampPercent(int value);
float Clamp01(float value);

// Returns exact 5x5 identity matrix.
ColorMatrix5x5 IdentityMatrix5x5();

// Returns Machado et al. (2009) severity-1.0 dichromacy simulation matrix (column-vector form).
Mat3 SimulationMatrix3x3(FilterType type);

// Returns LMS-based dichromacy simulation matrix matching G-dH/gnome-colorblind-filters.
Mat3 LmsSimulationMatrix3x3(FilterType type, bool normalizeRows = false);

// Returns base daltonization correction matrix D = I + R * (I - S) (column-vector form).
Mat3 DaltonizationMatrix3x3(FilterType type, FilterMode mode = FilterMode::Standard);

// Computes composed 3x3 transform (column-vector form) for the given type, intensity (0..100),
// colorBoost (0..100), and filter mode.
// - Intensity=0, ColorBoost=0 yields exact Identity.
// - Standard mode preserves neutral grays (r=g=b) exactly.
Mat3 ComputeFilterMatrix3x3(FilterType type, int intensity, int colorBoost,
                            FilterMode mode = FilterMode::Standard);

// Computes the final MAGCOLOREFFECT-compatible 5x5 row-vector matrix (transposed from 3x3).
ColorMatrix5x5 ComputeFilterMatrix5x5(FilterType type, int intensity, int colorBoost,
                                      FilterMode mode = FilterMode::Standard);

// Helper to apply a row-vector 5x5 matrix to an RGB color (useful for tests/previews).
void ApplyMatrix5x5(const ColorMatrix5x5& mat, float r, float g, float b,
                    float& outR, float& outG, float& outB, bool clampOutput = true);

// Helper to apply a column-vector 3x3 matrix to an RGB color.
void ApplyMatrix3x3(const Mat3& mat, float r, float g, float b,
                    float& outR, float& outG, float& outB, bool clampOutput = true);

// Human-readable names (UTF-8).
const char* FilterTypeName(FilterType type);
const char* FilterModeName(FilterMode mode);
const char* HotkeyDisplayName(HotkeyChoice choice);

} // namespace cb
