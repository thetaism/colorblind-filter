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
    for (int t = 0; t < 3; ++t) {
        const auto type = static_cast<cb::FilterType>(t);
        const auto mat = cb::ComputeFilterMatrix5x5(type, 0, 0);
        for (int r = 0; r < 5; ++r) {
            for (int c = 0; c < 5; ++c) {
                const float expected = (r == c) ? 1.0f : 0.0f;
                assert(ApproxEqual(mat.transform[r][c], expected, 1e-6f));
            }
        }
    }
    std::printf("[PASS] Identity at intensity=0, colorBoost=0\n");
}

void TestGrayPreservation() {
    const float grays[] = {0.0f, 0.15f, 0.5f, 0.85f, 1.0f};
    for (int t = 0; t < 3; ++t) {
        const auto type = static_cast<cb::FilterType>(t);
        for (int inten = 0; inten <= 100; inten += 25) {
            for (int boost = 0; boost <= 100; boost += 25) {
                const auto mat = cb::ComputeFilterMatrix5x5(type, inten, boost);
                // Column sums of upper-left 3x3 must be 1.0 for MAGCOLOREFFECT row-vector layout.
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
                // Translation row must stay zero for RGB and alpha must stay identity.
                assert(ApproxEqual(mat.transform[4][0], 0.0f, 1e-6f));
                assert(ApproxEqual(mat.transform[4][1], 0.0f, 1e-6f));
                assert(ApproxEqual(mat.transform[4][2], 0.0f, 1e-6f));
                assert(ApproxEqual(mat.transform[3][3], 1.0f, 1e-6f));
                assert(ApproxEqual(mat.transform[4][4], 1.0f, 1e-6f));
            }
        }
    }
    std::printf("[PASS] Neutral gray, white, black, and alpha preservation\n");
}

void TestTransposeMatchesColumnConvention() {
    for (int t = 0; t < 3; ++t) {
        const auto type = static_cast<cb::FilterType>(t);
        const auto m3 = cb::ComputeFilterMatrix3x3(type, 73, 61);
        const auto m5 = cb::ComputeFilterMatrix5x5(type, 73, 61);
        float r3 = 0, g3 = 0, b3 = 0;
        float r5 = 0, g5 = 0, b5 = 0;
        cb::ApplyMatrix3x3(m3, 0.82f, 0.31f, 0.47f, r3, g3, b3, false);
        cb::ApplyMatrix5x5(m5, 0.82f, 0.31f, 0.47f, r5, g5, b5, false);
        assert(ApproxEqual(r3, r5, 1e-6f));
        assert(ApproxEqual(g3, g5, 1e-6f));
        assert(ApproxEqual(b3, b5, 1e-6f));
    }
    std::printf("[PASS] Row-vector MAGCOLOREFFECT matches transposed column-vector math\n");
}

void TestZeroIntensityWithBoostHasNoHueShift() {
    // At intensity=0 and boost=100, all three filter types must behave identically
    // (pure saturation boost, no CVD-specific shift).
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
    const auto filt = cb::ComputeFilterMatrix5x5(type, intensity, boost);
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
    TestTransposeMatchesColumnConvention();
    TestZeroIntensityWithBoostHasNoHueShift();
    TestClampingAndFiniteValues();
    TestConfusionPairSeparationImproves();
    std::printf("\nAll color math tests passed!\n");
    return 0;
}
