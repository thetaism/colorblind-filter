#include "color_math.h"

namespace cb {

namespace {

constexpr Mat3 kIdentity3 = {{
    {1.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f},
    {0.0f, 0.0f, 1.0f},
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

// Error redistribution matrices tuned for Machado (2009) simulation error E = I - S.
// Shifts lost color-contrast along each deficiency's invisible axis into visible channels.
Mat3 RedistributionMatrix3x3(FilterType type) {
    switch (type) {
        case FilterType::Deuteranopia:
            // Shifts green/red confusion error primarily into blue and red for crisp separation.
            return {{
                {0.0f, 0.5f, 0.0f},
                {0.0f, 0.0f, 0.0f},
                {0.7f, 0.0f, 0.0f},
            }};
        case FilterType::Protanopia:
            // Shifts missing L-cone (red) error into green and blue channels.
            return {{
                {0.0f, 0.0f, 0.0f},
                {0.7f, 1.0f, 0.0f},
                {0.7f, 0.0f, 1.0f},
            }};
        case FilterType::Tritanopia:
            // Shifts missing S-cone (blue-yellow) error into red and green channels.
            return {{
                {1.0f, 0.0f, 0.7f},
                {0.0f, 1.0f, 0.7f},
                {0.0f, 0.0f, 0.0f},
            }};
    }
    return kIdentity3;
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

Mat3 DaltonizationMatrix3x3(FilterType type) {
    const Mat3 S = SimulationMatrix3x3(type);
    const Mat3 E = MatSub3(kIdentity3, S);
    const Mat3 R = RedistributionMatrix3x3(type);
    return MatAdd3(kIdentity3, MatMul3(R, E));
}

Mat3 ComputeFilterMatrix3x3(FilterType type, int intensity, int colorBoost) {
    const float t = static_cast<float>(ClampPercent(intensity)) / 100.0f;
    const float b = static_cast<float>(ClampPercent(colorBoost)) / 100.0f;

    // Color Boost amplifies BOTH:
    //   1. The daltonization delta (scaled by t so intensity=0 keeps zero hue shift), pushing
    //      separated colors further apart along the visible opponent axis.
    //   2. Overall Rec.709 saturation (1.0 -> 1.35) so boosted hues pop without washing out
    //      or collapsing the shifted blue/green/red separation.
    const float daltonStrength = t * (1.0f + 0.60f * b);
    const float saturation     = 1.0f + 0.35f * b;

    const Mat3 D = DaltonizationMatrix3x3(type);
    const Mat3 delta = MatSub3(D, kIdentity3);
    const Mat3 M_dalton = MatAdd3(kIdentity3, MatScale3(daltonStrength, delta));
    const Mat3 M_sat = SaturationMatrix3x3(saturation);

    return MatMul3(M_sat, M_dalton);
}

ColorMatrix5x5 ComputeFilterMatrix5x5(FilterType type, int intensity, int colorBoost) {
    const Mat3 col = ComputeFilterMatrix3x3(type, intensity, colorBoost);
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

const char* HotkeyDisplayName(HotkeyChoice choice) {
    switch (choice) {
        case HotkeyChoice::WinCtrlC: return "Win + Ctrl + C";
        case HotkeyChoice::CtrlAltC: return "Ctrl + Alt + C";
        case HotkeyChoice::WinAltC:  return "Win + Alt + C";
    }
    return "Win + Ctrl + C";
}

} // namespace cb
