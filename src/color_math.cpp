#include "color_math.h"

namespace cb {

namespace {

constexpr Mat3 kIdentity3 = {{
    {1.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f},
    {0.0f, 0.0f, 1.0f},
}};

// Exact RGB <-> LMS matrices from G-dH/gnome-colorblind-filters/shaders.js.
constexpr Mat3 kRgbToLms = {{
    {17.8824f,    43.5161f,   4.11935f},
    { 3.45565f,   27.1554f,   3.86714f},
    { 0.0299566f,  0.184309f, 1.46709f},
}};

constexpr Mat3 kLmsToRgb = {{
    { 0.0809444479f,  -0.130504409f,   0.116721066f},
    {-0.0102485335f,   0.0540193266f, -0.113614708f},
    {-0.000365296938f,-0.00412161469f, 0.693511405f},
}};

Mat3 MatMul3(const Mat3& a, const Mat3& b) {
    Mat3 out{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            float sum = 0.0f;
            for (int k = 0; k < 3; ++k) {
                sum += a.m[i][k] * b.m[k][j];
            }
            out.m[i][j] = sum;
        }
    }
    return out;
}

Mat3 MatSub3(const Mat3& a, const Mat3& b) {
    Mat3 out{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            out.m[i][j] = a.m[i][j] - b.m[i][j];
        }
    }
    return out;
}

Mat3 MatAdd3(const Mat3& a, const Mat3& b) {
    Mat3 out{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            out.m[i][j] = a.m[i][j] + b.m[i][j];
        }
    }
    return out;
}

Mat3 MatScale3(float s, const Mat3& a) {
    Mat3 out{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            out.m[i][j] = s * a.m[i][j];
        }
    }
    return out;
}

Mat3 NormalizeRows3(const Mat3& a) {
    Mat3 out = a;
    for (int i = 0; i < 3; ++i) {
        const float sum = a.m[i][0] + a.m[i][1] + a.m[i][2];
        if (sum != 0.0f) {
            out.m[i][0] /= sum;
            out.m[i][1] /= sum;
            out.m[i][2] /= sum;
        }
    }
    return out;
}

// Rec.709 luminance-preserving saturation matrix (column-vector form).
// Preserves all neutral grays: sat * [g, g, g]^T = [g, g, g]^T.
Mat3 SaturationMatrix3x3(float saturation) {
    constexpr float kWr = 0.2126f;
    constexpr float kWg = 0.7152f;
    constexpr float kWb = 0.0722f;
    const float a = 1.0f - saturation;
    return {{
        {a * kWr + saturation, a * kWg,              a * kWb             },
        {a * kWr,              a * kWg + saturation, a * kWb             },
        {a * kWr,              a * kWg,              a * kWb + saturation},
    }};
}

// Fixed non-crushing redistribution matrices for Standard mode (paired with row-normalized
// LMS simulation so no primary channel overshoots > 1.0 or crushes red/green/yellow).
Mat3 StandardRedistributionMatrix3x3(FilterType type) {
    switch (type) {
        case FilterType::Deuteranopia:
            // Shifts green/red error gently into red and blue without darkening green.
            return {{
                {0.0f, 0.5f, 0.0f},
                {0.0f, 0.0f, 0.0f},
                {0.7f, 0.0f, 0.0f},
            }};
        case FilterType::Protanopia:
            // Shifts missing L-cone (red) error into blue, keeping green and yellow bright.
            return {{
                {0.0f, 0.0f, 0.0f},
                {0.0f, 0.0f, 0.0f},
                {0.7f, 0.0f, 0.0f},
            }};
        case FilterType::Tritanopia:
            // Shifts missing S-cone (blue-yellow) error into red, keeping red/green/cyan bright.
            return {{
                {0.0f, 0.0f, 0.7f},
                {0.0f, 0.0f, 0.0f},
                {0.0f, 0.0f, 0.0f},
            }};
    }
    return kIdentity3;
}

// Exact redistribution matrices from G-dH/gnome-colorblind-filters/shaders.js.
Mat3 GnomeCorrectionMatrix3x3(FilterType type, bool highContrast) {
    switch (type) {
        case FilterType::Protanopia:
            if (highContrast) {
                // COLORBLIND_MODE == 1
                return {{
                    {2.56667f, 0.43333f, 0.00000f},
                    {1.55833f, 0.44267f, 0.00000f},
                    {0.00000f, 0.24167f, 0.75833f},
                }};
            }
            // COLORBLIND_MODE == 0 (kwin effect values)
            return {{
                {0.56667f, 0.43333f, 0.00000f},
                {0.55833f, 0.44267f, 0.00000f},
                {0.00000f, 0.24167f, 0.75833f},
            }};
        case FilterType::Deuteranopia:
            if (highContrast) {
                // COLORBLIND_MODE == 3
                return {{
                    {-1.5f, 1.5f, 0.0f},
                    {-1.5f, 1.5f, 0.0f},
                    { 1.5f, 0.0f, 0.0f},
                }};
            }
            // COLORBLIND_MODE == 2 (Garfield2150 values)
            return {{
                { 0.8f, 0.0f, 0.0f},
                { 0.0f, 0.0f, 0.0f},
                {-0.2f, 0.8f, 0.8f},
            }};
        case FilterType::Tritanopia:
            // COLORBLIND_MODE == 4 (G-dH values; shared by Correction & High Contrast)
            return {{
                {0.3f, 0.5f, 0.4f},
                {0.5f, 0.7f, 0.3f},
                {0.0f, 0.0f, 1.0f},
            }};
    }
    return kIdentity3;
}

// Exact G-dH/gnome-colorblind-filters Simulation (modes 5, 6, 7), including lightness leveling:
//   lightness_diff = dot(S * c, w) - dot(c, w)
//   out.rg = (S * c).rg + k * lightness_diff
Mat3 GnomeSimulationMatrix3x3(FilterType type) {
    const Mat3 S = LmsSimulationMatrix3x3(type, false);
    float k = 0.0f;
    if (type == FilterType::Protanopia) {
        k = 2.0f; // COLORBLIND_MODE == 5
    } else if (type == FilterType::Deuteranopia) {
        k = 0.7f; // COLORBLIND_MODE == 6
    } else {
        return S; // COLORBLIND_MODE == 7
    }

    constexpr float kW[3] = {0.299f, 0.587f, 0.114f};
    const Mat3 K = {{
        {k * kW[0], k * kW[1], k * kW[2]},
        {k * kW[0], k * kW[1], k * kW[2]},
        {0.0f,      0.0f,      0.0f     },
    }};
    return MatAdd3(S, MatMul3(K, MatSub3(S, kIdentity3)));
}

} // namespace

int ClampPercent(int value) {
    if (value < 0) return 0;
    if (value > 100) return 100;
    return value;
}

float Clamp01(float value) {
    if (value < 0.0f) return 0.0f;
    if (value > 1.0f) return 1.0f;
    return value;
}

ColorMatrix5x5 IdentityMatrix5x5() {
    ColorMatrix5x5 mat{};
    for (int i = 0; i < 5; ++i) {
        mat.transform[i][i] = 1.0f;
    }
    return mat;
}

Mat3 SimulationMatrix3x3(FilterType type) {
    // Machado, Oliveira, and Fernandes (2009), severity = 1.0 (dichromacy).
    switch (type) {
        case FilterType::Deuteranopia:
            return {{
                { 0.367322f,  0.860646f, -0.227968f},
                { 0.280085f,  0.672501f,  0.047413f},
                {-0.011820f,  0.042940f,  0.968881f},
            }};
        case FilterType::Protanopia:
            return {{
                { 0.152286f,  1.052583f, -0.204868f},
                { 0.114503f,  0.786281f,  0.099216f},
                {-0.003882f, -0.048116f,  1.051998f},
            }};
        case FilterType::Tritanopia:
            return {{
                { 1.255528f, -0.076749f, -0.178779f},
                {-0.078411f,  0.930809f,  0.147602f},
                { 0.004733f,  0.691367f,  0.303900f},
            }};
    }
    return kIdentity3;
}

Mat3 LmsSimulationMatrix3x3(FilterType type, bool normalizeRows) {
    Mat3 lmsProj = kIdentity3;
    switch (type) {
        case FilterType::Protanopia:
            lmsProj = {{
                {0.0f, 2.02344f, -2.52581f},
                {0.0f, 1.0f,      0.0f    },
                {0.0f, 0.0f,      1.0f    },
            }};
            break;
        case FilterType::Deuteranopia:
            lmsProj = {{
                {1.0f,      0.0f, 0.0f    },
                {0.494207f, 0.0f, 1.24827f},
                {0.0f,      0.0f, 1.0f    },
            }};
            break;
        case FilterType::Tritanopia:
            // G-dH's tuned tritanopia LMS projection vector from gnome-colorblind-filters/shaders.js.
            lmsProj = {{
                { 1.0f,                  0.0f,                 0.0f},
                { 0.0f,                  1.0f,                 0.0f},
                {-0.012491378299329402f, 0.07203451899279534f, 0.0f},
            }};
            break;
    }
    const Mat3 S = MatMul3(kLmsToRgb, MatMul3(lmsProj, kRgbToLms));
    return normalizeRows ? NormalizeRows3(S) : S;
}

Mat3 DaltonizationMatrix3x3(FilterType type, FilterMode mode) {
    if (mode == FilterMode::GnomeSimulation) {
        return GnomeSimulationMatrix3x3(type);
    }

    const bool useStandard = (mode == FilterMode::Standard);
    const Mat3 S = LmsSimulationMatrix3x3(type, useStandard);
    const Mat3 E = MatSub3(kIdentity3, S);
    const Mat3 R = useStandard
        ? StandardRedistributionMatrix3x3(type)
        : GnomeCorrectionMatrix3x3(type, mode == FilterMode::GnomeHighContrast);
    return MatAdd3(kIdentity3, MatMul3(R, E));
}

Mat3 ComputeFilterMatrix3x3(FilterType type, int intensity, int colorBoost, FilterMode mode) {
    const float t = static_cast<float>(ClampPercent(intensity)) / 100.0f;
    const float b = static_cast<float>(ClampPercent(colorBoost)) / 100.0f;

    const Mat3 base = DaltonizationMatrix3x3(type, mode);
    const Mat3 delta = MatSub3(base, kIdentity3);

    // For Standard mode, Color Boost amplifies both the daltonization delta (scaled by t)
    // and Rec.709 saturation. For GNOME modes, keep Intensity = exact shaders.js STRENGTH
    // so Color Boost = 0% reproduces the extension bit-for-bit.
    const float strength = (mode == FilterMode::Standard) ? (t * (1.0f + 0.60f * b)) : t;
    const float saturation = 1.0f + 0.35f * b;

    const Mat3 M_filter = MatAdd3(kIdentity3, MatScale3(strength, delta));
    const Mat3 M_sat = SaturationMatrix3x3(saturation);
    return MatMul3(M_sat, M_filter);
}

ColorMatrix5x5 ComputeFilterMatrix5x5(FilterType type, int intensity, int colorBoost, FilterMode mode) {
    const Mat3 col = ComputeFilterMatrix3x3(type, intensity, colorBoost, mode);
    ColorMatrix5x5 out = IdentityMatrix5x5();

    // Transpose 3x3 column-vector matrix into MAGCOLOREFFECT row-vector layout:
    //   [R_out, G_out, B_out, A_out, 1] = [R_in, G_in, B_in, A_in, 1] * out
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            out.transform[r][c] = col.m[c][r];
        }
    }
    return out;
}

void ApplyMatrix3x3(const Mat3& mat, float r, float g, float b,
                    float& outR, float& outG, float& outB, bool clampOutput) {
    float nr = mat.m[0][0] * r + mat.m[0][1] * g + mat.m[0][2] * b;
    float ng = mat.m[1][0] * r + mat.m[1][1] * g + mat.m[1][2] * b;
    float nb = mat.m[2][0] * r + mat.m[2][1] * g + mat.m[2][2] * b;
    if (clampOutput) {
        nr = Clamp01(nr);
        ng = Clamp01(ng);
        nb = Clamp01(nb);
    }
    outR = nr;
    outG = ng;
    outB = nb;
}

void ApplyMatrix5x5(const ColorMatrix5x5& mat, float r, float g, float b,
                    float& outR, float& outG, float& outB, bool clampOutput) {
    const float v[5] = {r, g, b, 1.0f, 1.0f};
    float out[5]{};
    for (int c = 0; c < 5; ++c) {
        float sum = 0.0f;
        for (int k = 0; k < 5; ++k) {
            sum += v[k] * mat.transform[k][c];
        }
        out[c] = sum;
    }
    outR = clampOutput ? Clamp01(out[0]) : out[0];
    outG = clampOutput ? Clamp01(out[1]) : out[1];
    outB = clampOutput ? Clamp01(out[2]) : out[2];
}

const char* FilterTypeName(FilterType type) {
    switch (type) {
        case FilterType::Deuteranopia: return "Deuteranopia (Red-green, green weak)";
        case FilterType::Protanopia:   return "Protanopia (Red-green, red weak)";
        case FilterType::Tritanopia:   return "Tritanopia (Blue-yellow)";
    }
    return "Unknown";
}

const char* FilterModeName(FilterMode mode) {
    switch (mode) {
        case FilterMode::Standard:          return "Standard (Daltonize)";
        case FilterMode::GnomeCorrection:   return "GNOME: Correction (G-dH)";
        case FilterMode::GnomeHighContrast: return "GNOME: High Contrast (G-dH)";
        case FilterMode::GnomeSimulation:   return "GNOME: Simulation (G-dH)";
    }
    return "Standard (Daltonize)";
}

const char* HotkeyDisplayName(HotkeyChoice choice) {
    switch (choice) {
        case HotkeyChoice::WinCtrlC: return "Win + Ctrl + C";
        case HotkeyChoice::CtrlAltC: return "Ctrl + Alt + C";
        case HotkeyChoice::WinAltC:  return "Win + Alt + C";
    }
    return "Win + Ctrl + C";
}

} // namespace cb
