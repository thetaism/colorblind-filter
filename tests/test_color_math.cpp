#include "../src/color_math.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

bool ApproxEqual(float a, float b, float eps = 1e-4f) {
    return std::fabs(a - b) <= eps;
}

float ColorDistance(float r1, float g1, float b1, float r2, float g2, float b2) {
    const float dr = r1 - r2;
    const float dg = g1 - g2;
    const float db = b1 - b2;
    return std::sqrt(dr * dr + dg * dg + db * db);
}

struct ColorPair {
    const char* name;
    float r1, g1, b1;
    float r2, g2, b2;
};

void TestIdentity() {
    for (int m = 0; m < 4; ++m) {
        const auto mode = static_cast<cb::FilterMode>(m);
        for (int t = 0; t < 3; ++t) {
            const auto type = static_cast<cb::FilterType>(t);
            const auto mat = cb::ComputeFilterMatrix5x5(type, 0, 0, mode);
            for (int r = 0; r < 5; ++r) {
                for (int c = 0; c < 5; ++c) {
                    const float expected = (r == c) ? 1.0f : 0.0f;
                    assert(ApproxEqual(mat.transform[r][c], expected, 1e-6f));
                }
            }
        }
    }
    std::printf("[PASS] Identity at intensity=0, colorBoost=0 across all modes\n");
}

void TestGrayPreservation() {
    const float grays[] = {0.0f, 0.15f, 0.5f, 0.85f, 1.0f};
    for (int t = 0; t < 3; ++t) {
        const auto type = static_cast<cb::FilterType>(t);
        for (int inten = 0; inten <= 100; inten += 25) {
            for (int boost = 0; boost <= 100; boost += 25) {
                const auto mat = cb::ComputeFilterMatrix5x5(type, inten, boost, cb::FilterMode::Standard);
                for (int c = 0; c < 3; ++c) {
                    const float colSum = mat.transform[0][c] + mat.transform[1][c] + mat.transform[2][c];
                    assert(ApproxEqual(colSum, 1.0f, 1e-4f));
                }
                for (float g : grays) {
                    float or_ = 0.0f, og = 0.0f, ob = 0.0f;
                    cb::ApplyMatrix5x5(mat, g, g, g, or_, og, ob, false);
                    assert(ApproxEqual(or_, g, 1e-4f));
                    assert(ApproxEqual(og, g, 1e-4f));
                    assert(ApproxEqual(ob, g, 1e-4f));
                }
                assert(ApproxEqual(mat.transform[4][0], 0.0f, 1e-6f));
                assert(ApproxEqual(mat.transform[4][1], 0.0f, 1e-6f));
                assert(ApproxEqual(mat.transform[4][2], 0.0f, 1e-6f));
                assert(ApproxEqual(mat.transform[3][3], 1.0f, 1e-6f));
                assert(ApproxEqual(mat.transform[4][4], 1.0f, 1e-6f));
            }
        }
    }
    std::printf("[PASS] Standard neutral gray, white, black, and alpha preservation\n");
}

void TestStandardBugFixNoCrushedPrimaries() {
    float r, g, b;
    // Tritanopia: red, green, and cyan must remain full-brightness (regression for Machado+Fidaner bug).
    const auto trit = cb::ComputeFilterMatrix5x5(cb::FilterType::Tritanopia, 100, 0, cb::FilterMode::Standard);
    cb::ApplyMatrix5x5(trit, 1.0f, 0.0f, 0.0f, r, g, b);
    assert(r > 0.99f && g < 0.01f && b < 0.01f);
    cb::ApplyMatrix5x5(trit, 0.0f, 1.0f, 0.0f, r, g, b);
    assert(r < 0.01f && g > 0.99f && b < 0.01f);
    // Yellow must NOT collapse into dark green (previously r=85/255, g=168/255).
    cb::ApplyMatrix5x5(trit, 1.0f, 1.0f, 0.0f, r, g, b);
    assert(r > 0.35f && g > 0.99f);

    // Protanopia: green and blue must remain full-brightness (previously green dropped to 122/255).
    const auto prot = cb::ComputeFilterMatrix5x5(cb::FilterType::Protanopia, 100, 0, cb::FilterMode::Standard);
    cb::ApplyMatrix5x5(prot, 0.0f, 1.0f, 0.0f, r, g, b);
    assert(r < 0.01f && g > 0.99f && b < 0.01f);
    cb::ApplyMatrix5x5(prot, 0.0f, 0.0f, 1.0f, r, g, b);
    assert(r < 0.01f && g < 0.01f && b > 0.99f);

    // Deuteranopia: green and yellow must remain bright.
    const auto deut = cb::ComputeFilterMatrix5x5(cb::FilterType::Deuteranopia, 100, 0, cb::FilterMode::Standard);
    cb::ApplyMatrix5x5(deut, 0.0f, 1.0f, 0.0f, r, g, b);
    assert(g > 0.99f);
    cb::ApplyMatrix5x5(deut, 1.0f, 1.0f, 0.0f, r, g, b);
    assert(r > 0.99f && g > 0.99f);

    std::printf("[PASS] Standard bug-fix preserves primary brightness (no crushed R/G/Y)\n");
}

void TestTransposeMatchesColumnConvention() {
    for (int m = 0; m < 4; ++m) {
        const auto mode = static_cast<cb::FilterMode>(m);
        for (int t = 0; t < 3; ++t) {
            const auto type = static_cast<cb::FilterType>(t);
            const auto m3 = cb::ComputeFilterMatrix3x3(type, 73, 61, mode);
            const auto m5 = cb::ComputeFilterMatrix5x5(type, 73, 61, mode);
            float r3 = 0, g3 = 0, b3 = 0;
            float r5 = 0, g5 = 0, b5 = 0;
            cb::ApplyMatrix3x3(m3, 0.82f, 0.31f, 0.47f, r3, g3, b3, false);
            cb::ApplyMatrix5x5(m5, 0.82f, 0.31f, 0.47f, r5, g5, b5, false);
            assert(ApproxEqual(r3, r5, 1e-6f));
            assert(ApproxEqual(g3, g5, 1e-6f));
            assert(ApproxEqual(b3, b5, 1e-6f));
        }
    }
    std::printf("[PASS] Row-vector MAGCOLOREFFECT matches transposed column-vector math\n");
}

// Reference implementation copied directly from G-dH/gnome-colorblind-filters/shaders.js.
void GnomeShaderReference(int mode, float strength, float cr, float cg, float cb_,
                          float& outR, float& outG, float& outB) {
    const float L = 17.8824f * cr + 43.5161f * cg + 4.11935f * cb_;
    const float M = 3.45565f * cr + 27.1554f * cg + 3.86714f * cb_;
    const float S = 0.0299566f * cr + 0.184309f * cg + 1.46709f * cb_;

    float l = 0, m = 0, s = 0;
    if (mode == 0 || mode == 1 || mode == 5) {
        l = 2.02344f * M - 2.52581f * S;
        m = M;
        s = S;
    } else if (mode == 2 || mode == 3 || mode == 6) {
        l = L;
        m = 0.494207f * L + 1.24827f * S;
        s = S;
    } else {
        l = L;
        m = M;
        s = -0.012491378299329402f * L + 0.07203451899279534f * M;
    }

    float er =  0.0809444479f * l - 0.130504409f * m + 0.116721066f * s;
    float eg = -0.0102485335f * l + 0.0540193266f * m - 0.113614708f * s;
    float eb = -0.000365296938f * l - 0.00412161469f * m + 0.693511405f * s;

    if (mode > 4) {
        const float cLight = 0.299f * cr + 0.587f * cg + 0.114f * cb_;
        const float eLight = 0.299f * er + 0.587f * eg + 0.114f * eb;
        const float diff = eLight - cLight;
        if (mode == 5) {
            er += 2.0f * diff;
            eg += 2.0f * diff;
        } else if (mode == 6) {
            er += 0.7f * diff;
            eg += 0.7f * diff;
        }
        outR = er * strength + cr * (1.0f - strength);
        outG = eg * strength + cg * (1.0f - strength);
        outB = eb * strength + cb_ * (1.0f - strength);
        return;
    }

    er = cr - (er * strength + cr * (1.0f - strength));
    eg = cg - (eg * strength + cg * (1.0f - strength));
    eb = cb_ - (eb * strength + cb_ * (1.0f - strength));

    float dr = 0, dg = 0, db = 0;
    if (mode == 0) {
        dr = 0.56667f * er + 0.43333f * eg;
        dg = 0.55833f * er + 0.44267f * eg;
        db = 0.24167f * eg + 0.75833f * eb;
    } else if (mode == 1) {
        dr = 2.56667f * er + 0.43333f * eg;
        dg = 1.55833f * er + 0.44267f * eg;
        db = 0.24167f * eg + 0.75833f * eb;
    } else if (mode == 2) {
        dr = 0.8f * er;
        dg = 0.0f;
        db = -0.2f * er + 0.8f * eg + 0.8f * eb;
    } else if (mode == 3) {
        dr = -1.5f * er + 1.5f * eg;
        dg = -1.5f * er + 1.5f * eg;
        db = 1.5f * er;
    } else if (mode == 4) {
        dr = 0.3f * er + 0.5f * eg + 0.4f * eb;
        dg = 0.5f * er + 0.7f * eg + 0.3f * eb;
        db = eb;
    }

    outR = cr + dr;
    outG = cg + dg;
    outB = cb_ + db;
}

void TestExactGnomeShaderParity() {
    struct Mapping {
        cb::FilterMode fm;
        cb::FilterType ft;
        int shaderMode;
    };
    const Mapping mappings[] = {
        {cb::FilterMode::GnomeCorrection,   cb::FilterType::Protanopia,   0},
        {cb::FilterMode::GnomeHighContrast, cb::FilterType::Protanopia,   1},
        {cb::FilterMode::GnomeCorrection,   cb::FilterType::Deuteranopia, 2},
        {cb::FilterMode::GnomeHighContrast, cb::FilterType::Deuteranopia, 3},
        {cb::FilterMode::GnomeCorrection,   cb::FilterType::Tritanopia,   4},
        {cb::FilterMode::GnomeHighContrast, cb::FilterType::Tritanopia,   4},
        {cb::FilterMode::GnomeSimulation,   cb::FilterType::Protanopia,   5},
        {cb::FilterMode::GnomeSimulation,   cb::FilterType::Deuteranopia, 6},
        {cb::FilterMode::GnomeSimulation,   cb::FilterType::Tritanopia,   7},
    };
    const float samples[][3] = {
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f},
        {0.0f, 0.0f, 1.0f},
        {0.92f, 0.76f, 0.18f},
        {0.31f, 0.64f, 0.87f},
        {0.50f, 0.50f, 0.50f},
    };
    const int strengths[] = {0, 35, 70, 100};

    for (const auto& mp : mappings) {
        for (int pct : strengths) {
            const auto mat = cb::ComputeFilterMatrix5x5(mp.ft, pct, 0, mp.fm);
            for (const auto& rgb : samples) {
                float er = 0, eg = 0, eb = 0;
                float ar = 0, ag = 0, ab = 0;
                GnomeShaderReference(mp.shaderMode, pct / 100.0f, rgb[0], rgb[1], rgb[2], er, eg, eb);
                cb::ApplyMatrix5x5(mat, rgb[0], rgb[1], rgb[2], ar, ag, ab, false);
                assert(ApproxEqual(ar, er, 1e-4f));
                assert(ApproxEqual(ag, eg, 1e-4f));
                assert(ApproxEqual(ab, eb, 1e-4f));
            }
        }
    }
    std::printf("[PASS] Exact parity with G-dH/gnome-colorblind-filters shaders.js (modes 0..7)\n");
}

void TestZeroIntensityWithBoostHasNoHueShift() {
    const auto d = cb::ComputeFilterMatrix5x5(cb::FilterType::Deuteranopia, 0, 100);
    const auto p = cb::ComputeFilterMatrix5x5(cb::FilterType::Protanopia, 0, 100);
    const auto tr = cb::ComputeFilterMatrix5x5(cb::FilterType::Tritanopia, 0, 100);
    for (int r = 0; r < 5; ++r) {
        for (int c = 0; c < 5; ++c) {
            assert(ApproxEqual(d.transform[r][c], p.transform[r][c], 1e-6f));
            assert(ApproxEqual(d.transform[r][c], tr.transform[r][c], 1e-6f));
        }
    }
    std::printf("[PASS] Intensity=0 isolates Color Boost as pure saturation lift\n");
}

void TestClampingAndFiniteValues() {
    assert(cb::ClampPercent(-50) == 0);
    assert(cb::ClampPercent(150) == 100);
    assert(cb::ClampPercent(42) == 42);
    const auto mNeg = cb::ComputeFilterMatrix5x5(cb::FilterType::Protanopia, -20, -10);
    const auto mZero = cb::ComputeFilterMatrix5x5(cb::FilterType::Protanopia, 0, 0);
    for (int r = 0; r < 5; ++r) {
        for (int c = 0; c < 5; ++c) {
            assert(std::isfinite(mNeg.transform[r][c]));
            assert(ApproxEqual(mNeg.transform[r][c], mZero.transform[r][c], 1e-6f));
        }
    }
    std::printf("[PASS] Input clamping and finiteness\n");
}

float AvgSimulatedDistance(cb::FilterType type, int intensity, int boost,
                           const std::vector<ColorPair>& pairs) {
    const auto sim = cb::SimulationMatrix3x3(type);
    const auto filt = cb::ComputeFilterMatrix5x5(type, intensity, boost, cb::FilterMode::Standard);
    float total = 0.0f;
    for (const auto& p : pairs) {
        float fr1, fg1, fb1, fr2, fg2, fb2;
        cb::ApplyMatrix5x5(filt, p.r1, p.g1, p.b1, fr1, fg1, fb1, true);
        cb::ApplyMatrix5x5(filt, p.r2, p.g2, p.b2, fr2, fg2, fb2, true);
        float pr1, pg1, pb1, pr2, pg2, pb2;
        cb::ApplyMatrix3x3(sim, fr1, fg1, fb1, pr1, pg1, pb1, true);
        cb::ApplyMatrix3x3(sim, fr2, fg2, fb2, pr2, pg2, pb2, true);
        total += ColorDistance(pr1, pg1, pb1, pr2, pg2, pb2);
    }
    return total / static_cast<float>(pairs.size());
}

void TestConfusionPairSeparationImproves() {
    const std::vector<ColorPair> deutPairs = {
        {"Red vs Green",     0.80f, 0.20f, 0.20f, 0.25f, 0.60f, 0.20f},
        {"Brown vs Olive",   0.55f, 0.30f, 0.10f, 0.35f, 0.42f, 0.10f},
        {"Orange vs YelGrn", 0.90f, 0.45f, 0.15f, 0.55f, 0.68f, 0.15f},
        {"Pink vs Gray",     0.85f, 0.65f, 0.70f, 0.70f, 0.70f, 0.70f},
    };
    const std::vector<ColorPair> protPairs = {
        {"Red vs DkGreen",   0.75f, 0.15f, 0.15f, 0.15f, 0.35f, 0.15f},
        {"Red vs Olive",     0.80f, 0.25f, 0.10f, 0.35f, 0.40f, 0.10f},
        {"Pink vs CyanGray", 0.85f, 0.65f, 0.75f, 0.60f, 0.72f, 0.75f},
        {"Purple vs Blue",   0.65f, 0.20f, 0.85f, 0.15f, 0.30f, 0.85f},
    };
    const std::vector<ColorPair> tritPairs = {
        {"Blue vs Teal",     0.15f, 0.45f, 0.85f, 0.15f, 0.60f, 0.55f},
        {"Yellow vs Pink",   0.95f, 0.90f, 0.35f, 0.95f, 0.75f, 0.75f},
        {"Green vs Cyan",    0.20f, 0.75f, 0.35f, 0.20f, 0.70f, 0.75f},
        {"Purple vs DkRed",  0.55f, 0.20f, 0.65f, 0.55f, 0.25f, 0.25f},
    };

    const struct {
        cb::FilterType type;
        const std::vector<ColorPair>* pairs;
    } cases[] = {
        {cb::FilterType::Deuteranopia, &deutPairs},
        {cb::FilterType::Protanopia,   &protPairs},
        {cb::FilterType::Tritanopia,   &tritPairs},
    };

    for (const auto& c : cases) {
        const float d0 = AvgSimulatedDistance(c.type, 0, 0, *c.pairs);
        const float d50 = AvgSimulatedDistance(c.type, 50, 0, *c.pairs);
        const float d100 = AvgSimulatedDistance(c.type, 100, 0, *c.pairs);
        const float d100b50 = AvgSimulatedDistance(c.type, 100, 50, *c.pairs);
        const float d100b100 = AvgSimulatedDistance(c.type, 100, 100, *c.pairs);

        std::printf("[INFO] %s avg simulated dist: off=%.4f int50=%.4f int100=%.4f +boost50=%.4f +boost100=%.4f\n",
                    cb::FilterTypeName(c.type), d0, d50, d100, d100b50, d100b100);

        assert(d50 > d0);
        assert(d100 > d50);
        assert(d100b50 > d100);
        assert(d100b100 > d100b50);
    }
    std::printf("[PASS] Dichromat confusion-pair separation increases monotonically\n");
}

} // namespace

int main() {
    TestIdentity();
    TestGrayPreservation();
    TestStandardBugFixNoCrushedPrimaries();
    TestTransposeMatchesColumnConvention();
    TestExactGnomeShaderParity();
    TestZeroIntensityWithBoostHasNoHueShift();
    TestClampingAndFiniteValues();
    TestConfusionPairSeparationImproves();
    std::printf("\nAll color math tests passed!\n");
    return 0;
}
