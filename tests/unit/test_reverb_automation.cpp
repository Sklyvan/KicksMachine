// Parameter automation without zipper noise in the reverbs (features P3-DSP-014, 015, 017;
// BRIEF 6.3; DECISIONS D-087). Every loop parameter of FdnReverb, PlateReverb and DistortedReverb
// is changed mid-tail with one setter call (a step, as a host or an automation lane delivers it
// per block) and compared against a ramped reference: the same change spread by the test over
// 10 ms, one setter call per sample. A click is broadband, so the measure is the peak of the output
// after a 4th-order Butterworth high-pass at 4 kHz while a 110 Hz sine (faded in, no onset click)
// keeps the tail going: the tail itself has nothing up there, so whatever the high-pass reads
// around the change is the change's own discontinuity.
//
// Bound: the stepped change may read at most 6 dB above the ramped reference, plus a -100 dBFS
// absolute floor (float rounding, and the corners of a linear ramp, which a 10 ms ramp driven per
// sample by the test rounds off more). Both are far below a click: an unsmoothed step reads -28 to
// -67 dBFS here. The loop shape is a choice with no ramp between values, so its reference is the larger
// high-pass peak of the two shapes held steady over the same window.
//
// Absolute cap (D-130): every stepped change must also read at most -70 dBFS after the high-pass,
// whatever its reference reads, so the bound does not rest on the implementation alone. The
// GatedReverb drive (the tanh after the gate, outside any loop) is checked the same way, for both
// reverb types, both directions, and small steps (2 to 2.2, 4 to 4.05) as well as large ones.
#include "dsp/DistortedReverb.h"
#include "dsp/FdnReverb.h"
#include "dsp/GatedReverb.h"
#include "dsp/PlateReverb.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kBlock = 64;
constexpr std::size_t kChange = 24000;        // 0.5 s into the tail, on a block boundary
constexpr std::size_t kRefRamp = 480;         // 10 ms ramped reference
constexpr std::size_t kTotal = kChange + 9600; // 0.2 s after the change
constexpr std::size_t kWindowStart = kChange - 256;
constexpr double kHighPassHz = 4000.0;
constexpr double kRatio = 2.0;  // +6 dB over the reference
constexpr double kFloor = 1e-5; // -100 dBFS
constexpr double kCap = 3.1622776601683794e-4; // -70 dBFS absolute cap on every stepped change

/// 4th-order Butterworth high-pass: two RBJ biquads (Q 0.5412 and 1.3066), double precision.
std::vector<double> highPass(const std::vector<float>& x, double fc) {
    std::vector<double> y(x.begin(), x.end());
    for (double q : {0.54119610014619701, 1.3065629648763764}) {
        const double w = 2.0 * std::numbers::pi * fc / kSr;
        const double alpha = std::sin(w) / (2.0 * q);
        const double c = std::cos(w);
        const double a0 = 1.0 + alpha;
        const double b0 = (1.0 + c) / 2.0 / a0, b1 = -(1.0 + c) / a0, b2 = (1.0 + c) / 2.0 / a0;
        const double a1 = -2.0 * c / a0, a2 = (1.0 - alpha) / a0;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (double& v : y) {
            const double o = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = v;
            y2 = y1;
            y1 = o;
            v = o;
        }
    }
    return y;
}

double hfPeak(const std::vector<float>& y) {
    const auto h = highPass(y, kHighPassHz);
    double p = 0.0;
    for (std::size_t i = kWindowStart; i < h.size(); ++i) p = std::max(p, std::abs(h[i]));
    return p;
}

/// 110 Hz sine at amplitude a, faded in over 50 ms (raised cosine) so the onset adds no click.
std::vector<float> excitation(float a) {
    std::vector<float> x(kTotal);
    const std::size_t fade = 2400;
    for (std::size_t i = 0; i < kTotal; ++i) {
        const double g = i < fade ? 0.5 - 0.5 * std::cos(std::numbers::pi * static_cast<double>(i) / fade) : 1.0;
        x[i] = static_cast<float>(a * g * std::sin(2.0 * std::numbers::pi * 110.0 * static_cast<double>(i) / kSr));
    }
    return x;
}

enum class Mode { HoldFrom, HoldTo, Step, Ramp };

/// Renders the excitation through a fresh reverb from `make`, with the parameter at `from` until
/// kChange, then: Step sets `to` once; Ramp sets from + (to - from) (k + 1) / kRefRamp before
/// each of the next kRefRamp samples (one sample per process call); HoldFrom and HoldTo keep one
/// value for the whole run.
template <class R>
std::vector<float> render(const std::function<void(R&)>& make, const std::function<void(R&, float)>& set, float from, float to,
                          Mode mode, float amplitude) {
    R r;
    make(r);
    set(r, mode == Mode::HoldTo ? to : from);
    r.reset();
    std::vector<float> y = excitation(amplitude);
    std::size_t i = 0;
    for (; i < kChange; i += kBlock) r.process(y.data() + i, kBlock);
    if (mode == Mode::Step) set(r, to);
    if (mode == Mode::Ramp) {
        for (std::size_t k = 0; k < kRefRamp; ++k, ++i) {
            set(r, from + (to - from) * static_cast<float>(k + 1) / static_cast<float>(kRefRamp));
            r.process(y.data() + i, 1);
        }
    }
    while (i < kTotal) {
        const std::size_t m = std::min(kBlock, kTotal - i);
        r.process(y.data() + i, m);
        i += m;
    }
    return y;
}

template <class R>
struct Case {
    std::string name;
    std::function<void(R&, float)> set;
    float from, to;
};

template <class R>
void checkSteps(const std::function<void(R&)>& make, const std::vector<Case<R>>& cases, float amplitude) {
    for (const auto& c : cases) {
        const double step = hfPeak(render<R>(make, c.set, c.from, c.to, Mode::Step, amplitude));
        const double ramp = hfPeak(render<R>(make, c.set, c.from, c.to, Mode::Ramp, amplitude));
        INFO(c.name << " " << c.from << " -> " << c.to << ": high-pass peak " << 20.0 * std::log10(std::max(step, 1e-12))
                    << " dBFS stepped, " << 20.0 * std::log10(std::max(ramp, 1e-12)) << " dBFS with the 10 ms ramp");
        CHECK(step <= kRatio * ramp + kFloor);
        CHECK(step <= kCap);
    }
}

void fdnBase(FdnReverb& r) {
    r.prepare(kSr, static_cast<int>(kBlock));
    r.setDecay(2.0f);
    r.setHfDamping(0.5f);
    r.setDampingFrequency(3000.0f);
    r.setModulation(0.0f, 0.7f);
    r.setMix(1.0f);
}

void plateBase(PlateReverb& r) {
    r.prepare(kSr, static_cast<int>(kBlock));
    r.setDecay(2.0f);
    r.setHfDamping(0.5f);
    r.setDampingFrequency(3000.0f);
    r.setModulation(0.0f, 1.0f);
    r.setMix(1.0f);
}

void distortedBase(DistortedReverb& r) {
    r.prepare(kSr, static_cast<int>(kBlock), RenderQuality::Live);
    r.setShape(LoopShape::Tanh);
    r.setDrive(4.0f);
    r.setDecay(2.0f);
    r.setHfDamping(0.5f);
    r.setDampingFrequency(3000.0f);
    r.setModulation(0.0f, 0.7f);
    r.setMix(1.0f);
}

template <ReverbType T>
void gatedBase(GatedReverb& r) {
    r.prepare(kSr, static_cast<int>(kBlock), RenderQuality::Live);
    r.reverb().setType(T);
    r.reverb().setDecay(2.0f);
    r.reverb().setHfDamping(0.5f);
    r.reverb().setDampingFrequency(3000.0f);
    r.setGateGain(1.0f);
    r.setOutputGain(1.0f);
}

std::vector<Case<GatedReverb>> gatedDriveCases() {
    using R = GatedReverb;
    const auto drive = [](R& r, float v) { r.setDrive(v); };
    return {
        {"drive", drive, 1.0f, 8.0f}, {"drive", drive, 8.0f, 1.0f}, {"drive", drive, 2.0f, 2.2f},
        {"drive", drive, 2.2f, 2.0f}, {"drive", drive, 4.0f, 4.05f}, {"drive", drive, 4.05f, 4.0f},
    };
}

} // namespace

TEST_CASE("FdnReverb: stepped loop parameters make no click (smoothed like a 10 ms ramp)", "[automation][fdn][reverb]") {
    using R = FdnReverb;
    const std::vector<Case<R>> cases = {
        {"decay", [](R& r, float v) { r.setDecay(v); }, 0.5f, 5.0f},
        {"decay", [](R& r, float v) { r.setDecay(v); }, 5.0f, 0.5f},
        {"HF damping", [](R& r, float v) { r.setHfDamping(v); }, 1.0f, 0.1f},
        {"damping frequency", [](R& r, float v) { r.setDampingFrequency(v); }, 1000.0f, 8000.0f},
        {"modulation depth", [](R& r, float v) { r.setModulation(v, 0.7f); }, 0.0f, FdnCore::kMaxModDepthMs},
    };
    checkSteps<R>(fdnBase, cases, 0.25f);
}

TEST_CASE("PlateReverb: stepped tank parameters make no click (smoothed like a 10 ms ramp)", "[automation][plate][reverb]") {
    using R = PlateReverb;
    const std::vector<Case<R>> cases = {
        {"decay", [](R& r, float v) { r.setDecay(v); }, 1.0f, 8.0f},
        {"decay", [](R& r, float v) { r.setDecay(v); }, 8.0f, 1.0f},
        {"HF damping", [](R& r, float v) { r.setHfDamping(v); }, 1.0f, 0.1f},
        {"damping frequency", [](R& r, float v) { r.setDampingFrequency(v); }, 1000.0f, 8000.0f},
        {"modulation depth", [](R& r, float v) { r.setModulation(v, 1.0f); }, 0.0f, PlateReverb::kMaxModDepthMs},
    };
    checkSteps<R>(plateBase, cases, 0.25f);
}

TEST_CASE("DistortedReverb: stepped drive and loop parameters make no click (smoothed like a 10 ms ramp)",
          "[automation][distorted][reverb]") {
    using R = DistortedReverb;
    const std::vector<Case<R>> cases = {
        {"drive", [](R& r, float v) { r.setDrive(v); }, 1.0f, 8.0f},
        {"drive", [](R& r, float v) { r.setDrive(v); }, 8.0f, 1.0f},
        {"decay", [](R& r, float v) { r.setDecay(v); }, 0.5f, 5.0f},
        {"HF damping", [](R& r, float v) { r.setHfDamping(v); }, 1.0f, 0.1f},
        {"damping frequency", [](R& r, float v) { r.setDampingFrequency(v); }, 1000.0f, 8000.0f},
        {"modulation depth", [](R& r, float v) { r.setModulation(v, 0.7f); }, 0.0f, FdnCore::kMaxModDepthMs},
    };
    checkSteps<R>(distortedBase, cases, 0.25f);
}

TEST_CASE("GatedReverb: a stepped drive makes no click (smoothed like a 10 ms ramp)", "[automation][gated][reverb]") {
    SECTION("FDN") { checkSteps<GatedReverb>(gatedBase<ReverbType::Fdn>, gatedDriveCases(), 0.25f); }
    SECTION("plate") { checkSteps<GatedReverb>(gatedBase<ReverbType::Plate>, gatedDriveCases(), 0.25f); }
}

TEST_CASE("DistortedReverb: a loop shape switch makes no click", "[automation][distorted][reverb]") {
    using R = DistortedReverb;
    const std::function<void(R&, float)> shape = [](R& r, float v) {
        r.setDrive(8.0f);
        r.setShape(v < 0.5f ? LoopShape::Tanh : LoopShape::HardClip);
    };
    for (const auto& [from, to] : {std::pair{0.0f, 1.0f}, std::pair{1.0f, 0.0f}}) {
        const double step = hfPeak(render<R>(distortedBase, shape, from, to, Mode::Step, 0.25f));
        const double steady = std::max(hfPeak(render<R>(distortedBase, shape, from, to, Mode::HoldFrom, 0.25f)),
                                       hfPeak(render<R>(distortedBase, shape, from, to, Mode::HoldTo, 0.25f)));
        INFO((from < 0.5f ? "Tanh -> HardClip" : "HardClip -> Tanh")
             << ": high-pass peak " << 20.0 * std::log10(std::max(step, 1e-12)) << " dBFS switched, "
             << 20.0 * std::log10(std::max(steady, 1e-12)) << " dBFS for the larger steady shape");
        CHECK(step <= kRatio * steady + kFloor);
        CHECK(step <= kCap);
    }
}

namespace {

/// Changes applied at fixed sample positions: decay, HF damping (restarting the running ramp),
/// modulation depth, drive, a shape switch and a second one inside that crossfade (deferred).
template <class R>
void automate(R& r, std::size_t at) {
    switch (at) {
    case 3000: r.setDecay(6.0f); break;
    case 3200: r.setHfDamping(0.2f); break;
    case 9000: r.setModulation(1.5f, 0.9f); break;
    case 15000:
        if constexpr (requires { r.setDrive(8.0f); }) r.setDrive(8.0f);
        break;
    case 15100:
        if constexpr (requires { r.setShape(LoopShape::HardClip); }) r.setShape(LoopShape::HardClip);
        break;
    case 15300:
        if constexpr (requires { r.setShape(LoopShape::Tanh); }) r.setShape(LoopShape::Tanh);
        break;
    default: break;
    }
}

constexpr std::size_t kChanges[] = {3000, 3200, 9000, 15000, 15100, 15300};
constexpr std::size_t kAutomatedLength = 24000;

/// Renders noise in blocks of `block`, split at every change point so each setter lands on the
/// same sample whatever the block size.
template <class R>
std::vector<float> automated(R& r, std::size_t block) {
    std::vector<float> y(kAutomatedLength);
    unsigned seed = 21u;
    for (auto& v : y) {
        seed = seed * 1664525u + 1013904223u;
        v = 0.3f * (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f);
    }
    std::size_t i = 0;
    while (i < y.size()) {
        automate(r, i);
        std::size_t end = std::min(y.size(), i + block);
        for (std::size_t c : kChanges)
            if (c > i && c < end) end = c;
        r.process(y.data() + i, end - i);
        i = end;
    }
    return y;
}

void makeDistorted(DistortedReverb& r, simd::Path p) {
    distortedBase(r);
    r.setSimdPath(p);
    r.reset();
}

void makeFdn(FdnReverb& r, simd::Path p, FdnMatrix m) {
    fdnBase(r);
    r.setMatrix(m);
    r.setSimdPath(p);
    r.reset();
}

} // namespace

TEST_CASE("Reverb ramps: scalar, baseline and AVX2 paths agree bit for bit through ramps and a shape crossfade",
          "[automation][simd][reverb]") {
    std::vector<float> refD, refH, refO;
    {
        DistortedReverb d;
        makeDistorted(d, simd::Path::Scalar);
        refD = automated(d, 64);
        FdnReverb h;
        makeFdn(h, simd::Path::Scalar, FdnMatrix::Hadamard);
        refH = automated(h, 64);
        FdnReverb o;
        makeFdn(o, simd::Path::Scalar, FdnMatrix::Householder);
        refO = automated(o, 64);
    }
    for (simd::Path p : {simd::Path::Baseline, simd::Path::Avx2}) {
        if (!simd::isAvailable(p)) continue;
        INFO("path " << static_cast<int>(p));
        DistortedReverb d;
        makeDistorted(d, p);
        CHECK(automated(d, 64) == refD);
        FdnReverb h;
        makeFdn(h, p, FdnMatrix::Hadamard);
        CHECK(automated(h, 64) == refH);
        FdnReverb o;
        makeFdn(o, p, FdnMatrix::Householder);
        CHECK(automated(o, 64) == refO);
    }
}

TEST_CASE("Reverb ramps: output with mid-run parameter changes does not depend on the block size", "[automation][reverb]") {
    DistortedReverb d0;
    makeDistorted(d0, simd::best());
    const auto refD = automated(d0, 64);
    FdnReverb f0;
    makeFdn(f0, simd::best(), FdnMatrix::Hadamard);
    const auto refF = automated(f0, 64);
    PlateReverb p0;
    plateBase(p0);
    p0.reset();
    const auto refP = automated(p0, 64);
    for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{1031}}) {
        INFO("block " << block);
        DistortedReverb d;
        makeDistorted(d, simd::best());
        CHECK(automated(d, block) == refD);
        FdnReverb f;
        makeFdn(f, simd::best(), FdnMatrix::Hadamard);
        CHECK(automated(f, block) == refF);
        PlateReverb p;
        plateBase(p);
        p.reset();
        CHECK(automated(p, block) == refP);
    }
}
