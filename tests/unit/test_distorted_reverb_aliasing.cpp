// Aliasing of the in-loop distortion (feature P3-DSP-015, BRIEF 6.2): the D-017 stepped sweep
// (27 tones, 1 kHz to 20 kHz at 0 dBFS, coherent 16384-point frame, every non-harmonic bin up to
// 20 kHz counts) through DistortedReverb, for every render quality and both loop shapes, at loop
// drives 1 to 31.6 (+30 dB) and at decays of 1 s and the largest the parameter allows
// (FdnCore::kMaxDecay, 20 s), at 44.1 kHz and 48 kHz (D-086: at 44.1 kHz the oversampler's
// transition band starts at 18.4 kHz, inside the sweep), and for every feedback matrix the block
// lets a caller choose (D-085). Reference must stay below -80 dBFS, Live and LiveHq below -60 dBFS,
// with the loop oversampling that prepare() picks for the quality (DECISIONS D-076). Eco (2x) is
// measured and reported but not gated, as in D-017.
//
// Reverb settings are the worst case for a loop shaper: no high-frequency damping (the harmonics
// recirculate at full loop gain), no modulation (its sidebands are not aliasing), and the longest
// decay (the highest loop gain: a 1 s decay is not the worst case, D-076).
//
// Settling: a steady sine through the loop settles to an output that repeats every frame (the
// shapers have slope <= 1, so the loop is a contraction and the periodic state is unique). What is
// left of the onset decays at least as fast as the linear loop, by r = 10^(-3 F / (sr T60)) per
// frame of F samples. At a 20 s decay a fixed 2.7 s settle leaves it only 8 dB down, and the
// rectangular window would count it as aliasing. So every tone runs until the frame-to-frame
// change bounds the residual transient 20 dB below the gate (or below the measured value when
// ungated), up to 2.5 T60 of signal: with frames m apart and r^m <= 1/2, the residual in the
// analysed frame is at most r^m / (1 - r^m) times the change. The gate then applies to the
// measured aliasing plus that bound (amplitudes added), so a transient can never mask aliasing.
#include "dsp/DistortedReverb.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <numbers>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;                 // the harness sanity checks
constexpr double kRates[] = {44100.0, 48000.0}; // every gated case runs at both
constexpr std::size_t kFrame = 16384;
constexpr std::size_t kSettleFrames = 8; // 2^17 samples (2.7 s) before the first analysed frame
constexpr std::size_t kBlock = 4096;
constexpr double kTransientMarginDb = 20.0;
constexpr float kMaxDecay = FdnCore::kMaxDecay;

const char* matrixName(FdnMatrix m) { return m == FdnMatrix::Hadamard ? "Hadamard" : "Householder"; }

/// True when DistortedReverb lets a caller choose the loop matrix (D-085). Every matrix it accepts
/// is gated; without the setter the loop runs FdnCore's default, Hadamard.
template <class R>
constexpr bool kMatrixSelectableIn = requires(R& d) { d.setMatrix(FdnMatrix::Householder); };
constexpr bool kMatrixSelectable = kMatrixSelectableIn<DistortedReverb>;

std::vector<FdnMatrix> loopMatrices() {
    if constexpr (kMatrixSelectable) return {FdnMatrix::Hadamard, FdnMatrix::Householder};
    return {FdnMatrix::Hadamard};
}

template <class R>
void selectMatrix([[maybe_unused]] R& d, [[maybe_unused]] FdnMatrix m) {
    if constexpr (requires { d.setMatrix(m); }) d.setMatrix(m);
}

const char* shapeName(LoopShape s) {
    switch (s) {
    case LoopShape::HardClip: return "HardClip";
    case LoopShape::Linear: return "Linear";
    default: return "Tanh";
    }
}

double dbAdd(double aDb, double bDb) { return 20.0 * std::log10(std::pow(10.0, aDb / 20.0) + std::pow(10.0, bDb / 20.0)); }

struct Result {
    double worst = -400.0;      // measured aliasing, worst tone
    double worstBound = -400.0; // measured aliasing plus the residual transient bound, worst tone
    double worstTransient = -400.0;
    double longestSettleS = 0.0;
    bool converged = true;
};

/// One tone through the loop, settled as described at the top. Returns the measured aliasing and
/// the bound on the residual onset transient (dBFS), and whether the bound reached its target.
template <class Prepare>
void tone(double sr, FdnMatrix matrix, std::size_t bin, LoopShape shape, float drive, float decay, Prepare prepare, double limitDbfs,
          Result& res, double& aliased, double& transient, double& settleS) {
    DistortedReverb r;
    prepare(r, sr);
    selectMatrix(r, matrix);
    r.setShape(shape);
    r.setDrive(drive);
    r.setDecay(decay);
    r.setHfDamping(1.0f);
    r.setModulation(0.0f, 0.0f);
    r.setMix(1.0f);
    r.reset();

    // Per-frame decay of the linear loop and the frame lag m with r^m <= 1/2.
    const double rFrame = std::pow(10.0, -3.0 * static_cast<double>(kFrame) / (sr * static_cast<double>(decay)));
    std::size_t m = 1;
    double rm = rFrame;
    while (rm > 0.5) {
        rm *= rFrame;
        ++m;
    }
    const double gainDb = 20.0 * std::log10(rm / (1.0 - rm));
    const std::size_t maxFrames = kSettleFrames + 1 +
        static_cast<std::size_t>(std::ceil(2.5 * static_cast<double>(decay) * sr / static_cast<double>(kFrame)));

    std::vector<float> period(kFrame);
    for (std::size_t i = 0; i < kFrame; ++i)
        period[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) * static_cast<double>(i) /
                                                static_cast<double>(kFrame)));
    std::vector<float> y(maxFrames * kFrame);
    std::vector<float> diff(kFrame);
    aliased = 0.0;
    transient = 400.0;
    std::size_t k = 0;
    for (; k < maxFrames; ++k) {
        float* f = y.data() + k * kFrame;
        std::copy(period.begin(), period.end(), f);
        for (std::size_t i = 0; i < kFrame; i += kBlock) r.process(f + i, std::min(kBlock, kFrame - i));
        if (k < kSettleFrames || k < m) continue;
        const float* g = f - m * kFrame;
        for (std::size_t i = 0; i < kFrame; ++i) diff[i] = f[i] - g[i];
        aliased = km::test::aliasedEnergyDbfs(f, kFrame, bin, sr);
        transient = km::test::levelDbfs(diff.data(), kFrame) + gainDb;
        const double target = (std::isfinite(limitDbfs) ? limitDbfs : aliased) - kTransientMarginDb;
        if (transient < target) break;
    }
    if (k == maxFrames) {
        res.converged = false;
        k = maxFrames - 1;
    }
    settleS = static_cast<double>(k * kFrame) / sr;
}

template <class Prepare>
Result sweep(double sr, FdnMatrix matrix, LoopShape shape, float drive, float decay, Prepare prepare, const char* label,
             double limitDbfs = HUGE_VAL) {
    Result res;
    for (std::size_t bin : km::test::sweepBins(sr, kFrame)) {
        double a = 0.0;
        double t = 0.0;
        double settleS = 0.0;
        const bool before = res.converged;
        tone(sr, matrix, bin, shape, drive, decay, prepare, limitDbfs, res, a, t, settleS);
        const double bound = dbAdd(a, t);
        INFO(shapeName(shape) << ", " << matrixName(matrix) << ", " << label << ", " << sr << " Hz, drive " << drive << ", decay "
                              << decay << " s, tone " << static_cast<double>(bin) * sr / static_cast<double>(kFrame) << " Hz: " << a
                              << " dBFS aliased, residual transient below " << t << " dBFS after " << settleS << " s");
        if (std::isfinite(limitDbfs)) {
            CHECK(res.converged == before);
            CHECK(bound < limitDbfs);
        }
        res.worst = std::max(res.worst, a);
        res.worstBound = std::max(res.worstBound, bound);
        res.worstTransient = std::max(res.worstTransient, t);
        res.longestSettleS = std::max(res.longestSettleS, settleS);
    }
    return res;
}

void gate(RenderQuality q, const char* label, double limitDbfs, float decay, std::initializer_list<float> drives) {
    for (double sr : kRates) {
        for (FdnMatrix matrix : loopMatrices()) {
            for (LoopShape shape : {LoopShape::Tanh, LoopShape::HardClip}) {
                for (float drive : drives) {
                    int factor = 0;
                    const Result r = sweep(
                        sr, matrix, shape, drive, decay,
                        [&](DistortedReverb& d, double rate) {
                            d.prepare(rate, static_cast<int>(kBlock), q);
                            factor = d.oversamplingFactor();
                        },
                        label, limitDbfs);
                    WARN(shapeName(shape) << ", " << matrixName(matrix) << ", " << label << " (" << factor << "x), " << sr
                                          << " Hz, drive " << drive << ", decay " << decay << " s: worst " << r.worst
                                          << " dBFS, with the transient bound " << r.worstBound << " (residual transient below "
                                          << r.worstTransient << ", longest settle " << r.longestSettleS << " s)");
                    if (std::isfinite(limitDbfs)) {
                        CHECK(r.converged);
                        CHECK(r.worstBound < limitDbfs);
                    } else {
                        CHECK(std::isfinite(r.worst));
                    }
                }
            }
        }
    }
}

// Every drive the gates use: 0 dB, +3 dB (the D-018 boundary), +12 dB and the maximum.
constexpr float kPlus3Db = 1.41253754f;

} // namespace

TEST_CASE("DistortedReverb aliasing sweep: reference below -80 dBFS at a 1 s decay", "[aliasing][sweep][distorted]") {
    gate(RenderQuality::Reference, "reference", -80.0, 1.0f, {1.0f, 4.0f, DistortedReverb::kMaxDrive});
}

TEST_CASE("DistortedReverb aliasing sweep: reference below -80 dBFS at the maximum decay", "[aliasing][sweep][distorted]") {
    gate(RenderQuality::Reference, "reference", -80.0, kMaxDecay, {1.0f, 4.0f, DistortedReverb::kMaxDrive});
}

TEST_CASE("DistortedReverb aliasing sweep: live below -60 dBFS at a 1 s decay", "[aliasing][sweep][distorted]") {
    gate(RenderQuality::Live, "live", -60.0, 1.0f, {1.0f, kPlus3Db, 4.0f, DistortedReverb::kMaxDrive});
}

TEST_CASE("DistortedReverb aliasing sweep: live below -60 dBFS at the maximum decay", "[aliasing][sweep][distorted]") {
    gate(RenderQuality::Live, "live", -60.0, kMaxDecay, {1.0f, kPlus3Db, 4.0f, DistortedReverb::kMaxDrive});
}

TEST_CASE("DistortedReverb aliasing sweep: live HQ below -60 dBFS at a 1 s decay", "[aliasing][sweep][distorted]") {
    gate(RenderQuality::LiveHq, "live HQ", -60.0, 1.0f, {1.0f, kPlus3Db, 4.0f, DistortedReverb::kMaxDrive});
}

TEST_CASE("DistortedReverb aliasing sweep: live HQ below -60 dBFS at the maximum decay", "[aliasing][sweep][distorted]") {
    gate(RenderQuality::LiveHq, "live HQ", -60.0, kMaxDecay, {1.0f, kPlus3Db, 4.0f, DistortedReverb::kMaxDrive});
}

TEST_CASE("DistortedReverb aliasing sweep: eco measured at 1 s and the maximum decay (not gated: D-017)", "[aliasing][sweep][distorted]") {
    gate(RenderQuality::Eco, "eco", HUGE_VAL, 1.0f, {1.0f, DistortedReverb::kMaxDrive});
    gate(RenderQuality::Eco, "eco", HUGE_VAL, kMaxDecay, {1.0f, DistortedReverb::kMaxDrive});
}

TEST_CASE("DistortedReverb aliasing sweep: the metric sees the loop alias at too low a factor", "[aliasing][sweep][distorted]") {
    // Harness sanity: the loop at 4x and maximum drive (what Live ran before D-076).
    const Result r = sweep(kSr, FdnMatrix::Hadamard, LoopShape::HardClip, DistortedReverb::kMaxDrive, 1.0f,
                           [](DistortedReverb& d, double rate) { d.prepare(rate, static_cast<int>(kBlock), 4, OversamplingFilter::LiveIir); },
                           "forced 4x");
    INFO("HardClip, 4x, drive 31.6, decay 1 s: worst " << r.worst << " dBFS");
    CHECK(r.worst > -60.0);
}

TEST_CASE("DistortedReverb aliasing sweep: the settle leaves no transient in a linear loop at the maximum decay",
          "[aliasing][sweep][distorted]") {
    // Harness sanity: the linear loop makes no aliasing, so whatever the metric reads is the residual
    // onset transient plus rounding. A fixed 2.7 s settle reads the transient far above the live
    // gate (-20 dBFS measured); the convergence settle brings it 20 dB below that gate (-83 dBFS
    // measured, gated at -70 to leave room for other compilers). Run longer, the change between
    // frames stalls near -90 dBFS: a steady float rounding floor of the near-lossless 20 s loop.
    const auto live = [](DistortedReverb& d, double rate) { d.prepare(rate, static_cast<int>(kBlock), RenderQuality::Live); };
    const Result r = sweep(kSr, FdnMatrix::Hadamard, LoopShape::Linear, 1.0f, kMaxDecay, live, "linear loop", -60.0);
    WARN("Linear loop, live, decay 20 s: worst " << r.worst << " dBFS, residual transient below " << r.worstTransient
                                                 << ", longest settle " << r.longestSettleS << " s");
    CHECK(r.converged);
    CHECK(r.worst < -70.0);

    // The old fixed settle at the same decay: one tone, the first analysed frame.
    DistortedReverb d;
    live(d, kSr);
    d.setShape(LoopShape::Linear);
    d.setDecay(kMaxDecay);
    d.setHfDamping(1.0f);
    d.setModulation(0.0f, 0.0f);
    d.setMix(1.0f);
    d.reset();
    const std::size_t bin = km::test::sweepBins(kSr, kFrame).front();
    std::vector<float> x((kSettleFrames + 1) * kFrame);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) * static_cast<double>(i % kFrame) /
                                           static_cast<double>(kFrame)));
    for (std::size_t i = 0; i < x.size(); i += kBlock) d.process(x.data() + i, std::min(kBlock, x.size() - i));
    const double fixed = km::test::aliasedEnergyDbfs(x.data() + kSettleFrames * kFrame, kFrame, bin, kSr);
    WARN("Linear loop, live, decay 20 s, fixed 2.7 s settle: " << fixed << " dBFS non-harmonic");
    CHECK(fixed > -60.0);
}
