// NonlinearStage: a chain of memoryless shapers (and linear blocks) inside ONE up/down pair.
// BRIEF 6.2 grouping rule. A bare Oversampler needs the caller's FTZ/DAZ (ScopedNoDenormals);
// NonlinearStage sets them itself.
#include "dsp/DcBlocker.h"
#include "dsp/Denormals.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <numbers>
#include <type_traits>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {

constexpr double kSr = 48000.0;

/// Linear block that records the rate it was prepared at (runs between shapers at the high rate).
struct RecordingGain {
    double preparedRate = 0.0;
    int preparedBlock = 0;
    float gain = 0.5f;
    void prepare(double sr, int maxBlock) noexcept {
        preparedRate = sr;
        preparedBlock = maxBlock;
    }
    void reset() noexcept {}
    void process(float* d, std::size_t n) noexcept {
        for (std::size_t i = 0; i < n; ++i) d[i] *= gain;
    }
    /// Peak (L-infinity) gain, for NonlinearStage::liveQuality() (D-089).
    double peakGain() const noexcept { return std::abs(static_cast<double>(gain)); }
};

/// Shapes missing one member of km::dsp::Shape (negative cases).
struct NoSlope {
    static double f(double x) noexcept { return x; }
    static double F(double x) noexcept { return 0.5 * x * x; }
    static double F2(double x) noexcept { return x * x * x / 6.0; }
    static double peak(double a) noexcept { return a; }
};
struct NoSwitchLevel {
    [[maybe_unused]] static constexpr double kSmallSignalGain = 1.0;
    static double f(double x) noexcept { return x; }
    static double F(double x) noexcept { return 0.5 * x * x; }
    static double F2(double x) noexcept { return x * x * x / 6.0; }
    static double peak(double a) noexcept { return a; }
};
struct NoPeak {
    [[maybe_unused]] static constexpr double kLiveHqSwitchLevel = 1.0;
    [[maybe_unused]] static constexpr double kSmallSignalGain = 1.0;
    static double f(double x) noexcept { return x; }
    static double F(double x) noexcept { return 0.5 * x * x; }
    static double F2(double x) noexcept { return x * x * x / 6.0; }
};

/// A linear stage that declares itself at most unity peak gain instead of a peakGain() hook.
struct UnityProbe {
    static constexpr bool kPeakGainAtMostUnity = true;
    void reset() noexcept {}
    void process(float*, std::size_t) noexcept {}
};

std::vector<float> testSignal(std::size_t n) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = static_cast<float>(0.8 * std::sin(0.013 * double(i)) + 0.3 * std::sin(0.41 * double(i)));
    return x;
}

/// Clears FTZ and DAZ for its scope (x86 MXCSR; no-op elsewhere, where they are off by default),
/// so a block under test cannot lean on a guard held by its caller.
class ScopedDenormalsAllowed {
public:
    ScopedDenormalsAllowed() noexcept {
#if KM_HAS_SSE_CSR
        previous_ = _mm_getcsr();
        _mm_setcsr(previous_ & ~0x8040u);
#endif
    }
    ~ScopedDenormalsAllowed() noexcept {
#if KM_HAS_SSE_CSR
        _mm_setcsr(previous_);
#endif
    }
    ScopedDenormalsAllowed(const ScopedDenormalsAllowed&) = delete;
    ScopedDenormalsAllowed& operator=(const ScopedDenormalsAllowed&) = delete;

private:
    [[maybe_unused]] unsigned int previous_ = 0; // unused where the guard is a no-op
};

template <typename Stage>
std::vector<float> runBlocks(Stage& st, std::vector<float> x, std::size_t block) {
    for (std::size_t i = 0; i < x.size(); i += block) st.process(x.data() + i, std::min(block, x.size() - i));
    return x;
}

} // namespace

TEST_CASE("NonlinearStage runs the whole chain inside one up/down pair", "[nonlinear-stage]") {
    const ScopedNoDenormals ftz; // for the bare Oversampler below
    for (auto filter : {OversamplingFilter::ReferenceFir, OversamplingFilter::LiveIir}) {
        NonlinearStage<ShaperStage<shape::Tanh>, RecordingGain, ShaperStage<shape::HardClip>> chain;
        chain.stage<0>().setDrive(3.0f);
        chain.stage<2>().setDrive(2.0f);
        chain.stage<2>().setOutputGain(0.9f);
        chain.setAdaaOrder(AdaaOrder::Second);
        chain.prepare(kSr, 256, 4, filter);
        CHECK(chain.stage<1>().preparedRate == kSr * 4);
        CHECK(chain.stage<1>().preparedBlock == 256 * 4);
        // ADAA2 only with the reference FIR; the live IIR caps both shapers at ADAA1 (P1-DSP-013).
        const AdaaOrder runs = filter == OversamplingFilter::ReferenceFir ? AdaaOrder::Second : AdaaOrder::First;
        CHECK(chain.stage<0>().order() == runs);
        CHECK(chain.stage<2>().order() == runs);

        // Same thing by hand: one oversampler, three blocks at the high rate.
        Oversampler os;
        // Inner delay in whole top-rate samples: each shaper delays by order half samples (ADAA1
        // half a sample, ADAA2 one), so two ADAA2 stages give two samples and two ADAA1 stages one.
        constexpr int kShapers = 2;
        const int innerDelayTopRate = kShapers * static_cast<int>(runs) / 2;
        os.prepare(kSr, 256, 4, filter, innerDelayTopRate);
        ShaperStage<shape::Tanh> a;
        a.setDrive(3.0f);
        a.setOrder(runs);
        RecordingGain g;
        ShaperStage<shape::HardClip> b;
        b.setDrive(2.0f);
        b.setOutputGain(0.9f);
        b.setOrder(runs);
        a.reset();
        b.reset();

        const auto x = testSignal(1024);
        auto expected = x;
        for (std::size_t i = 0; i < x.size(); i += 256) {
            auto hi = os.upsample(expected.data() + i, 256);
            a.process(hi.data(), hi.size());
            g.process(hi.data(), hi.size());
            b.process(hi.data(), hi.size());
            os.downsample(expected.data() + i, 256);
        }
        CHECK(runBlocks(chain, x, 256) == expected);
        CHECK(chain.latencySamples() == os.latencySamples());
    }
}

TEST_CASE("a three-stage chain uses exactly one up/down pair per block", "[nonlinear-stage]") {
    NonlinearStage<ShaperStage<shape::Tanh>, RecordingGain, ShaperStage<shape::Cubic>> chain;
    chain.prepare(kSr, 128, RenderQuality::Live);
    auto x = testSignal(1280);
    chain.process(x.data(), x.size()); // 10 blocks of maxBlock
    CHECK(chain.oversampler().upsampleCalls() == 10);
    CHECK(chain.oversampler().downsampleCalls() == 10);
}

TEST_CASE("grouped chain matches a per-stage oversampled chain within -80 dB RMS", "[nonlinear-stage]") {
    // Kick-like low-frequency content through smooth shapers: grouping must not change the sound,
    // only save conversions. Each chain's integer latency is trimmed before comparing.
    const std::size_t len = 16384;
    std::vector<float> x(len);
    for (std::size_t i = 0; i < len; ++i)
        x[i] = static_cast<float>(0.7 * std::sin(2.0 * 3.141592653589793 * 55.0 * double(i) / kSr) +
                                  0.25 * std::sin(2.0 * 3.141592653589793 * 170.0 * double(i) / kSr));
    const auto q = RenderQuality::Reference;

    NonlinearStage<ShaperStage<shape::Tanh>, RecordingGain, ShaperStage<shape::SineFold>> grouped;
    grouped.stage<0>().setDrive(2.0f);
    grouped.stage<2>().setDrive(1.5f);
    grouped.prepare(kSr, 512, q);
    const auto yg = runBlocks(grouped, x, 512);

    NonlinearStage<ShaperStage<shape::Tanh>> s1;
    NonlinearStage<RecordingGain> s2;
    NonlinearStage<ShaperStage<shape::SineFold>> s3;
    s1.stage<0>().setDrive(2.0f);
    s3.stage<0>().setDrive(1.5f);
    s1.prepare(kSr, 512, q);
    s2.prepare(kSr, 512, q);
    s3.prepare(kSr, 512, q);
    const auto yp = runBlocks(s3, runBlocks(s2, runBlocks(s1, x, 512), 512), 512);

    const auto lg = static_cast<std::size_t>(grouped.latencySamples());
    const auto lp = static_cast<std::size_t>(s1.latencySamples() + s2.latencySamples() + s3.latencySamples());
    double diff = 0.0, ref = 0.0;
    for (std::size_t n = 2048; n + std::max(lg, lp) < len; ++n) {
        const double a = yg[n + lg], b = yp[n + lp];
        diff += (a - b) * (a - b);
        ref += b * b;
    }
    const double db = 10.0 * std::log10(diff / ref);
    INFO("grouped vs per-stage RMS difference " << db << " dB");
    CHECK(db < -80.0);
}

namespace {

/// Grouped (A then B inside one up/down pair) against per-stage (one pair per shaper) at
/// reference quality: RMS difference in dB of the per-stage output, after trimming each chain's
/// latency and skipping the first 2048 samples (D-147).
template <typename A, typename B>
double groupedVsPerStageDb(const std::vector<float>& x, double sr, std::size_t block, float drive) {
    const auto q = RenderQuality::Reference;
    NonlinearStage<ShaperStage<A>, ShaperStage<B>> grouped;
    grouped.template stage<0>().setDrive(drive);
    grouped.template stage<1>().setDrive(drive);
    grouped.prepare(sr, 512, q);
    const auto yg = runBlocks(grouped, x, block);
    NonlinearStage<ShaperStage<A>> s1;
    NonlinearStage<ShaperStage<B>> s2;
    s1.template stage<0>().setDrive(drive);
    s2.template stage<0>().setDrive(drive);
    s1.prepare(sr, 512, q);
    s2.prepare(sr, 512, q);
    const auto yp = runBlocks(s2, runBlocks(s1, x, block), block);
    const auto lg = static_cast<std::size_t>(grouped.latencySamples());
    const auto lp = static_cast<std::size_t>(s1.latencySamples() + s2.latencySamples());
    double diff = 0.0, ref = 0.0;
    for (std::size_t n = 2048; n + std::max(lg, lp) < x.size(); ++n) {
        const double a = yg[n + lg], b = yp[n + lp];
        diff += (a - b) * (a - b);
        ref += b * b;
    }
    return 10.0 * std::log10(diff / ref);
}

/// Two tones (f1 at a1, f2 at a2).
std::vector<float> twoTones(double f1, double a1, double f2, double a2, double sr, std::size_t len) {
    std::vector<float> x(len);
    for (std::size_t i = 0; i < len; ++i) {
        const double t = static_cast<double>(i) / sr;
        x[i] = static_cast<float>(a1 * std::sin(2.0 * std::numbers::pi * f1 * t) +
                                  a2 * std::sin(2.0 * std::numbers::pi * f2 * t));
    }
    return x;
}

/// Exponential pitch sweep from `from` to `to` Hz over len samples (a kick's falling pitch).
std::vector<float> pitchSweep(double from, double to, double amp, double sr, std::size_t len) {
    std::vector<float> x(len);
    double phase = 0.0;
    for (std::size_t i = 0; i < len; ++i) {
        const double f = from * std::pow(to / from, static_cast<double>(i) / static_cast<double>(len));
        phase += 2.0 * std::numbers::pi * f / sr;
        x[i] = static_cast<float>(amp * std::sin(phase));
    }
    return x;
}

/// Calls fn.template operator()<A, B>(names) for all 25 ordered pairs of the five shapes.
template <typename Fn>
void forEachShapePair(Fn&& fn) {
    auto row = [&]<typename A>(const char* na) {
        fn.template operator()<A, shape::HardClip>(na, "HardClip");
        fn.template operator()<A, shape::Tanh>(na, "Tanh");
        fn.template operator()<A, shape::Cubic>(na, "Cubic");
        fn.template operator()<A, shape::SineFold>(na, "SineFold");
        fn.template operator()<A, shape::Overdrive>(na, "Overdrive");
    };
    row.template operator()<shape::HardClip>("HardClip");
    row.template operator()<shape::Tanh>("Tanh");
    row.template operator()<shape::Cubic>("Cubic");
    row.template operator()<shape::SineFold>("SineFold");
    row.template operator()<shape::Overdrive>("Overdrive");
}

} // namespace

TEST_CASE("grouped matches per-stage within -80 dB RMS for tonal content up to F_max", "[nonlinear-stage][sweep]") {
    // P1-DSP-017 AT2, scoped by D-025 (reference quality) and D-147: grouping is an equivalence
    // only while the chain's products stay inside the protected passband, where both chains keep
    // them. Measured over all 25 ordered shape pairs (both stages at the same drive), 44.1, 48 and
    // 96 kHz, block sizes 1 and 37, two tones (F, 0.618 F) and a falling sweep (F to F / 4): every
    // case stays below -80 dB when drive <= 4 and F <= 220 Hz / drive. From the candidate bounds
    // 55, 110, 220 and 440 Hz that gives F_max = 55 Hz at drive 4, 110 Hz at drive 2 and 220 Hz
    // at drive 1. No bound holds up to drive 16: at 55 Hz, HardClip into SineFold reads -72.7 dB
    // at drive 8 and -45.8 dB at drive 16 (D-147). Gated here: every pair at each (F_max, drive)
    // at 48 kHz, block 37; the two worst pairs of the measurement at every rate and block size.
    // In the aliasing label (tag [sweep]) for its runtime.
    struct Bound {
        double fMax;
        float drive;
    };
    constexpr Bound kClass[] = {{55.0, 4.0f}, {110.0, 2.0f}, {220.0, 1.0f}};
    constexpr std::size_t kLen = 16384;
    double worst = -400.0;
    auto both = [&]<typename A, typename B>(const char* na, const char* nb, const Bound& c, double sr,
                                            std::size_t block) {
        const double tones = groupedVsPerStageDb<A, B>(twoTones(c.fMax, 0.7, 0.618 * c.fMax, 0.25, sr, kLen), sr,
                                                       block, c.drive);
        const double sweep =
            groupedVsPerStageDb<A, B>(pitchSweep(c.fMax, c.fMax / 4.0, 0.9, sr, kLen), sr, block, c.drive);
        INFO(na << " -> " << nb << ", F " << c.fMax << " Hz, drive " << c.drive << ", " << sr << " Hz, block "
                << block << ": two tones " << tones << " dB, sweep " << sweep << " dB");
        CHECK(tones < -80.0);
        CHECK(sweep < -80.0);
        worst = std::max({worst, tones, sweep});
    };
    for (const Bound& c : kClass) {
        forEachShapePair([&]<typename A, typename B>(const char* na, const char* nb) {
            both.template operator()<A, B>(na, nb, c, 48000.0, 37);
        });
        for (double sr : {44100.0, 48000.0, 96000.0}) {
            for (std::size_t block : {std::size_t{1}, std::size_t{37}}) {
                both.template operator()<shape::HardClip, shape::SineFold>("HardClip", "SineFold", c, sr, block);
                both.template operator()<shape::Overdrive, shape::Overdrive>("Overdrive", "Overdrive", c, sr, block);
            }
        }
    }
    std::printf("AT2 class (drive <= 4, F <= 220 Hz / drive): worst grouped vs per-stage %.1f dB\n", worst);

    // Printed only (D-147): outside the class the chains differ by design. The per-stage chain
    // low-passes at the base-rate Nyquist between the shapers; the grouped chain keeps the
    // products above 20 kHz for the next shaper (the more correct result).
    const double hf1 = groupedVsPerStageDb<shape::Tanh, shape::Tanh>(twoTones(3000.0, 0.5, 7000.0, 0.5, 48000.0, kLen),
                                                                     48000.0, 37, 4.0f);
    const double hf2 = groupedVsPerStageDb<shape::Tanh, shape::Tanh>(pitchSweep(3000.0, 50.0, 0.9, 48000.0, kLen),
                                                                     48000.0, 37, 4.0f);
    const double hf3 = groupedVsPerStageDb<shape::Tanh, shape::Tanh>(pitchSweep(1000.0, 50.0, 0.9, 48000.0, kLen),
                                                                     48000.0, 37, 4.0f);
    const double hd = groupedVsPerStageDb<shape::HardClip, shape::SineFold>(
        twoTones(55.0, 0.7, 0.618 * 55.0, 0.25, 48000.0, kLen), 48000.0, 37, 16.0f);
    std::printf("outside the class at 48 kHz: Tanh -> Tanh drive 4, 3 + 7 kHz %.1f dB, sweep 3 kHz to 50 Hz %.1f dB, "
                "sweep 1 kHz to 50 Hz %.1f dB; HardClip -> SineFold drive 16 at 55 Hz %.1f dB\n",
                hf1, hf2, hf3, hd);
}

TEST_CASE("render quality maps to the BRIEF settings and live never uses ADAA2", "[nonlinear-stage]") {
    for (auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
        const auto s = qualitySettings(q);
        CHECK(s.order == AdaaOrder::First);
        CHECK(s.filter == OversamplingFilter::LiveIir);
    }
    CHECK(qualitySettings(RenderQuality::Eco).factor == 2);
    CHECK(qualitySettings(RenderQuality::Live).factor == 4);
    CHECK(qualitySettings(RenderQuality::LiveHq).factor == 8);
    const auto r = qualitySettings(RenderQuality::Reference);
    CHECK(r.factor == 8);
    CHECK(r.filter == OversamplingFilter::ReferenceFir);
    CHECK(r.order == AdaaOrder::Second);

    NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> live;
    live.prepare(kSr, 64, RenderQuality::Live);
    CHECK(live.stage<0>().order() == AdaaOrder::First);
    CHECK(live.stage<1>().order() == AdaaOrder::First);
    CHECK(live.oversampler().factor() == 4);
    CHECK(live.oversampler().filter() == OversamplingFilter::LiveIir);
}

TEST_CASE("NonlinearStage latency includes the ADAA delay and stays exact for the reference", "[nonlinear-stage]") {
    // Reference: FIR 8x and two ADAA2 shapers (one top-rate sample each): still a whole number.
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Cubic>> ref;
    ref.setAdaaOrder(AdaaOrder::Second);
    ref.prepare(kSr, 512, 8, OversamplingFilter::ReferenceFir);
    CHECK(ref.latencyExact() == static_cast<double>(ref.latencySamples()));

    // At tiny level the chain is linear (tanh(x) ~ x, cubic ~ 1.5x) and ADAA2 of a linear map is
    // a symmetric 3-tap average, so the impulse must land exactly on the reported latency.
    std::vector<float> x(512, 0.0f);
    x[20] = 1e-4f;
    const auto y = runBlocks(ref, x, 512);
    const auto L = static_cast<std::size_t>(ref.latencySamples());
    const auto peak = static_cast<std::size_t>(std::max_element(y.begin(), y.end()) - y.begin());
    CHECK(peak == 20 + L);
    for (std::size_t j = 1; j < 30; ++j) CHECK(y[20 + L + j] == Approx(y[20 + L - j]).margin(1e-6 * y[peak]));

    // Live: IIR 4x with ADAA1 (half a top-rate sample each).
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> live;
    live.setAdaaOrder(AdaaOrder::First);
    live.prepare(kSr, 512, 4, OversamplingFilter::LiveIir);
    Oversampler bare;
    bare.prepare(kSr, 512, 4, OversamplingFilter::LiveIir);
    CHECK(live.latencyExact() == Approx(bare.latencyExact() + 2 * 0.5 / 4.0));
    CHECK(live.latencySamples() == static_cast<int>(std::lround(live.latencyExact())));
}

TEST_CASE("NonlinearStage output is independent of block size", "[nonlinear-stage]") {
    const auto x = testSignal(4133);
    for (auto filter : {OversamplingFilter::ReferenceFir, OversamplingFilter::LiveIir}) {
        for (auto order : {AdaaOrder::None, AdaaOrder::First, AdaaOrder::Second}) {
            auto make = [&] {
                NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::SineFold>> st;
                st.stage<0>().setDrive(4.0f);
                st.setAdaaOrder(order);
                st.prepare(kSr, 1031, 4, filter);
                return st;
            };
            auto ref = make();
            // The order that runs: the live IIR caps Second at First (P1-DSP-013).
            const AdaaOrder runs =
                filter == OversamplingFilter::LiveIir && order == AdaaOrder::Second ? AdaaOrder::First : order;
            CHECK(ref.stage<0>().order() == runs);
            CHECK(ref.stage<1>().order() == runs);
            const auto yRef = runBlocks(ref, x, 1031);
            CHECK(km::test::allFinite(yRef));
            for (std::size_t block : {1u, 17u, 64u}) {
                auto st = make();
                CHECK(runBlocks(st, x, block) == yRef);
            }
            ref.reset();
            CHECK(runBlocks(ref, x, 1031) == yRef);
        }
    }
}

TEST_CASE("NonlinearStage accepts blocks larger than maxBlock and extreme input", "[nonlinear-stage]") {
    const ScopedNoDenormals ftz; // for the bare Oversampler below
    NonlinearStage<ShaperStage<shape::HardClip>> st;
    st.stage<0>().setDrive(10.0f);
    st.setAdaaOrder(AdaaOrder::Second);
    st.prepare(kSr, 32, 8, OversamplingFilter::ReferenceFir);
    std::vector<float> x(1000, 0.0f);
    x[0] = 1e6f;
    x[1] = -1e6f;
    x[2] = 1e-30f;
    x[3] = -1e-38f;
    st.process(x.data(), x.size()); // 1000 > maxBlock 32: processed in chunks
    CHECK(km::test::allFinite(x));

    // The clipper output is within [-1, 1], so the result is bounded by the L1 norm of the
    // decimation path's top-rate impulse response: one output sample sums over every top-rate
    // input position, i.e. over all 8 phases.
    double l1 = 0.0;
    for (std::size_t phase = 0; phase < 8; ++phase) {
        Oversampler os;
        os.prepare(kSr, 32, 8, OversamplingFilter::ReferenceFir, 1);
        std::vector<float> zeros(32, 0.0f), y(32);
        double sum = 0.0;
        for (int block = 0; block < 4; ++block) {
            auto hi = os.upsample(zeros.data(), 32);
            if (block == 0) hi[phase] = 1.0f;
            os.downsample(y.data(), 32);
            for (float v : y) sum += std::abs(v);
        }
        l1 += sum;
    }
    INFO("peak " << km::test::peakAbs(x) << ", L1 bound " << l1);
    CHECK(km::test::peakAbs(x) <= l1 + 1e-4);
}

// D-130: a drive glide moves the pre-gain per sample (linear part, then two one-poles), lands
// exactly on the target and then runs the fixed-drive kernel, so the output after the glide equals
// a stage that was set to the target directly (the ADAA state holds the last driven inputs, which
// are the same).
TEST_CASE("ShaperStage drive glide is smooth, block-split safe and lands on the fixed-drive kernel", "[nonlinear-stage]") {
    constexpr int kRamp = 100;
    for (double k : {1.0, 0.05}) {
        for (AdaaOrder order : {AdaaOrder::None, AdaaOrder::First, AdaaOrder::Second}) {
            INFO("order " << static_cast<int>(order) << " smoothing coefficient " << k);
            std::vector<float> x(1200);
            for (std::size_t i = 0; i < x.size(); ++i) x[i] = 0.6f * std::sin(0.037f * static_cast<float>(i));
            const auto make = [&](float drive) {
                ShaperStage<shape::Tanh> s;
                s.setOrder(order);
                s.setDriveGlide(kRamp, k);
                s.setDrive(drive);
                s.reset();
                return s;
            };

            // Glide from 2 to 6, one sample per call, recording the drive and where it lands.
            auto single = make(2.0f);
            single.glideDrive(6.0f);
            CHECK(single.driveGliding());
            CHECK(single.driveTarget() == 6.0f);
            auto a = x;
            std::size_t landed = 0;
            float prev = 2.0f, maxStep = 0.0f;
            bool monotonic = true;
            for (std::size_t i = 0; i < a.size(); ++i) {
                single.process(a.data() + i, 1);
                const float d = single.drive();
                monotonic = monotonic && d >= prev && d <= 6.0f;
                maxStep = std::max(maxStep, d - prev);
                prev = d;
                if (landed == 0 && !single.driveGliding()) landed = i + 1;
            }
            CHECK(monotonic);
            CHECK(maxStep <= 4.0f / kRamp * 1.0001f); // never faster than the linear part
            CHECK(single.drive() == 6.0f);
            REQUIRE(landed >= static_cast<std::size_t>(kRamp));
            CHECK(landed < x.size() - 10);

            // The same glide in uneven blocks and in one call.
            auto uneven = make(2.0f);
            uneven.glideDrive(6.0f);
            auto b = x;
            for (std::size_t i = 0, n = 7; i < b.size(); i += n, n = n * 3 % 61 + 1)
                uneven.process(b.data() + i, std::min(n, b.size() - i));
            CHECK(a == b);
            auto whole = make(2.0f);
            whole.glideDrive(6.0f);
            auto c = x;
            whole.process(c.data(), c.size());
            CHECK(a == c);

            // After the glide (plus the ADAA memory) the output is bit for bit a stage held at 6.
            auto fixed = make(6.0f);
            auto f = x;
            fixed.process(f.data(), f.size());
            bool same = true;
            for (std::size_t i = landed + 2; i < x.size(); ++i) same = same && a[i] == f[i];
            CHECK(same);

            // A new target mid-glide continues from the current value: no jump in the drive.
            auto re = make(2.0f);
            re.glideDrive(6.0f);
            auto r = x;
            re.process(r.data(), 40);
            const float before = re.drive();
            re.glideDrive(3.0f);
            re.process(r.data() + 40, 1);
            CHECK(std::abs(re.drive() - before) <= 4.0f / kRamp * 1.0001f);

            // Re-targeting to the current target does nothing; reset() lands a running glide.
            single.glideDrive(6.0f);
            CHECK_FALSE(single.driveGliding());
            single.glideDrive(1.0f);
            single.reset();
            CHECK_FALSE(single.driveGliding());
            CHECK(single.drive() == 1.0f);
        }
    }

    // With the one-poles off the glide is linear: drive(k) = 2 + 4 (k + 1) / kRamp.
    ShaperStage<shape::Tanh> naive;
    naive.setOrder(AdaaOrder::None);
    naive.setDriveGlide(kRamp, 1.0);
    naive.setDrive(2.0f);
    naive.glideDrive(6.0f);
    std::vector<float> small(kRamp, 0.01f);
    naive.process(small.data(), small.size());
    CHECK_FALSE(naive.driveGliding());
    for (int k = 0; k < kRamp; ++k) {
        const double d = 2.0 + 4.0 * (k + 1) / kRamp;
        CHECK(small[static_cast<std::size_t>(k)] == Approx(std::tanh(0.01 * d)).epsilon(1e-5));
    }

    // No glide configured: glideDrive() steps like setDrive().
    ShaperStage<shape::Tanh> step;
    step.glideDrive(3.0f);
    CHECK_FALSE(step.driveGliding());
    CHECK(step.drive() == 3.0f);
}

TEST_CASE("NonlinearStage tails after a burst reach exact zero without the caller's FTZ/DAZ", "[nonlinear-stage][denormal]") {
    // The stage holds ScopedNoDenormals itself (the half-band IIRs are feedback paths). Without it
    // a tanh group's tail sits near 1e-45 for good and costs 4x to 8x the CPU (PR #3 review).
    const ScopedDenormalsAllowed allow;
    const std::size_t block = 128, burst = 12000, silence = 96000; // 0.25 s of 60 Hz, then 2 s
    for (auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
        INFO("quality " << static_cast<int>(q));
        NonlinearStage<ShaperStage<shape::Tanh>> st;
        st.prepare(kSr, static_cast<int>(block), q);
        std::vector<float> x(burst + silence, 0.0f);
        for (std::size_t i = 0; i < burst; ++i) x[i] = static_cast<float>(0.8 * std::sin(2.0 * 3.141592653589793 * 60.0 * double(i) / kSr));
        const auto y = runBlocks(st, x, block);
        std::size_t subnormal = 0, lastNonZero = 0;
        for (std::size_t i = 0; i < y.size(); ++i) {
            if (std::fpclassify(y[i]) == FP_SUBNORMAL) ++subnormal;
            if (y[i] != 0.0f) lastNonZero = i;
        }
        INFO("last non-zero output sample " << lastNonZero << " of " << y.size());
        CHECK(km::test::allFinite(y));
        CHECK(subnormal == 0);
        CHECK(lastNonZero + 48000 < y.size()); // exact zeros for (at least) the last second
#if KM_HAS_SSE_CSR
        CHECK((_mm_getcsr() & 0x8040u) == 0u); // the stage restored the caller's mode
#endif
    }
}

TEST_CASE("two-argument prepare uses the BRIEF 6.2 defaults and resets every block", "[nonlinear-stage][block-interface]") {
    // P1-DSP-001 (D-026): prepare(sampleRate, maxBlock) is valid on every block. NonlinearStage
    // defaults to RenderQuality::Live; the shaper blocks reset.
    NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> chain;
    chain.prepare(kSr, 64);
    CHECK(chain.stage<0>().order() == AdaaOrder::First);
    CHECK(chain.stage<1>().order() == AdaaOrder::First);
    CHECK(chain.oversampler().factor() == 4);
    CHECK(chain.oversampler().filter() == OversamplingFilter::LiveIir);

    // Same output as the explicit Live quality.
    NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> explicitLive;
    explicitLive.prepare(kSr, 64, RenderQuality::Live);
    const auto x = testSignal(500);
    CHECK(runBlocks(chain, x, 64) == runBlocks(explicitLive, x, 64));

    // prepare() on a shaper block clears its state, exactly like reset().
    Adaa1<shape::Tanh> a1, a1Fresh;
    Adaa2<shape::Tanh> a2, a2Fresh;
    ShaperStage<shape::Cubic> st, stFresh;
    std::vector<float> junk = testSignal(37);
    a1.process(junk.data(), junk.size());
    a2.process(junk.data(), junk.size());
    st.process(junk.data(), junk.size());
    a1.prepare(kSr, 64);
    a2.prepare(kSr, 64);
    st.prepare(kSr, 64);
    a1Fresh.reset();
    a2Fresh.reset();
    stFresh.reset();
    auto ya = x, yb = x;
    a1.process(ya.data(), ya.size());
    a1Fresh.process(yb.data(), yb.size());
    CHECK(ya == yb);
    ya = x;
    yb = x;
    a2.process(ya.data(), ya.size());
    a2Fresh.process(yb.data(), yb.size());
    CHECK(ya == yb);
    ya = x;
    yb = x;
    st.process(ya.data(), ya.size());
    stFresh.process(yb.data(), yb.size());
    CHECK(ya == yb);
}

TEST_CASE("a stage set to AdaaOrder::None keeps it under every render quality", "[nonlinear-stage][adaa-lock]") {
    // Shapers inside feedback loops must not use ADAA (BRIEF 6.2): a quality preset must never turn
    // it back on. Two-argument prepare() applies RenderQuality::Live. An explicit group-wide
    // setAdaaOrder() still applies to every stage that is not locked with lockOrder().
    {
        NonlinearStage<ShaperStage<shape::Tanh>> fb;
        fb.setAdaaOrder(AdaaOrder::None);
        CHECK(fb.stage<0>().presetsKeepOrder());
        CHECK_FALSE(fb.stage<0>().orderLocked());
        fb.prepare(kSr, 64);
        CHECK(fb.stage<0>().order() == AdaaOrder::None);
        for (auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
            fb.prepare(kSr, 64, q);
            CHECK(fb.stage<0>().order() == AdaaOrder::None);
            CHECK(fb.oversampler().factor() == qualitySettings(q).factor); // factor and filter still apply
        }
        // Same output as the naive shaper at the same oversampling (no ADAA delay sneaks in).
        NonlinearStage<ShaperStage<shape::Tanh>> naive;
        naive.setAdaaOrder(AdaaOrder::None);
        naive.prepare(kSr, 64, 8, OversamplingFilter::ReferenceFir);
        fb.prepare(kSr, 64, RenderQuality::Reference);
        const auto x = testSignal(500);
        CHECK(runBlocks(fb, x, 64) == runBlocks(naive, x, 64));
        CHECK(fb.latencySamples() == naive.latencySamples());
    }
    // In a group only the None stage keeps its order; the others follow the quality.
    {
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> group;
        group.stage<1>().setOrder(AdaaOrder::None);
        group.prepare(kSr, 64, RenderQuality::Reference);
        CHECK(group.stage<0>().order() == AdaaOrder::Second);
        CHECK(group.stage<1>().order() == AdaaOrder::None);
        group.prepare(kSr, 64);
        CHECK(group.stage<0>().order() == AdaaOrder::First);
        CHECK(group.stage<1>().order() == AdaaOrder::None);
    }
    // An explicit lock keeps any order; unlocking hands the stage back to the presets.
    {
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> group;
        group.stage<0>().setOrder(AdaaOrder::First);
        group.stage<0>().lockOrder();
        CHECK(group.stage<0>().orderLocked());
        CHECK_FALSE(group.stage<1>().orderLocked());
        group.prepare(kSr, 64, RenderQuality::Reference);
        CHECK(group.stage<0>().order() == AdaaOrder::First);
        CHECK(group.stage<1>().order() == AdaaOrder::Second);
        group.setAdaaOrder(AdaaOrder::None); // a group-wide explicit order skips locked stages
        CHECK(group.stage<0>().order() == AdaaOrder::First);
        CHECK(group.stage<1>().order() == AdaaOrder::None);
        group.stage<0>().lockOrder(false);
        group.prepare(kSr, 64, RenderQuality::Reference);
        CHECK(group.stage<0>().order() == AdaaOrder::Second);
        CHECK(group.stage<1>().order() == AdaaOrder::None); // presets keep a None stage at None
        // An explicit group-wide order moves a None stage that is not locked.
        group.setAdaaOrder(AdaaOrder::First);
        CHECK(group.stage<0>().order() == AdaaOrder::First);
        CHECK(group.stage<1>().order() == AdaaOrder::First);
        CHECK_FALSE(group.stage<1>().presetsKeepOrder());
        group.prepare(kSr, 64, RenderQuality::Reference);
        CHECK(group.stage<1>().order() == AdaaOrder::Second);
    }
    // setAdaaOrder(None) then setAdaaOrder(First) gives First; a lockOrder()'d None stage stays None.
    {
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> group;
        group.setAdaaOrder(AdaaOrder::None);
        group.setAdaaOrder(AdaaOrder::First);
        CHECK(group.stage<0>().order() == AdaaOrder::First);
        CHECK(group.stage<1>().order() == AdaaOrder::First);
        group.stage<1>().setOrder(AdaaOrder::None);
        group.stage<1>().lockOrder();
        group.setAdaaOrder(AdaaOrder::Second);
        CHECK(group.stage<0>().order() == AdaaOrder::Second);
        CHECK(group.stage<1>().order() == AdaaOrder::None);
        group.prepare(kSr, 64);
        CHECK(group.stage<0>().order() == AdaaOrder::First);
        CHECK(group.stage<1>().order() == AdaaOrder::None);
    }
}

namespace {

/// A wrapper stage that forwards the ADAA order protocol (setOrder(), order(), limitOrder() with
/// the group's key, and the lock) to the shaper it wraps: NonlinearStage must keep ADAA2 out of a
/// live IIR path for it exactly as for a bare ShaperStage.
struct PlainOrderStage {
    ShaperStage<shape::Tanh> inner;
    void setOrder(AdaaOrder o) noexcept { inner.setOrder(o); }
    AdaaOrder order() const noexcept { return inner.order(); }
    void limitOrder(const OrderCapKey& key, AdaaOrder highest) noexcept { inner.limitOrder(key, highest); }
    void lockOrder(bool locked = true) noexcept { inner.lockOrder(locked); }
    bool orderLocked() const noexcept { return inner.orderLocked(); }
    bool presetsKeepOrder() const noexcept { return inner.presetsKeepOrder(); }
    int delayHalfSamples() const noexcept { return inner.delayHalfSamples(); }
    void prepare(double sr, int maxBlock) noexcept { inner.prepare(sr, maxBlock); }
    void reset() noexcept { inner.reset(); }
    void process(float* d, std::size_t n) noexcept { inner.process(d, n); }
};

} // namespace

TEST_CASE("a stage locked at AdaaOrder::Second runs ADAA1 under Eco, Live and LiveHq", "[nonlinear-stage][adaa-lock]") {
    // P1-DSP-013 AT2: selecting a live quality never runs the ADAA2 path. A lock keeps a preset's
    // lower order (None, First); it never puts ADAA2 into a live path and never upgrades a stage
    // (D-089, lock semantics). The same holds for the four-argument prepare() with the live IIR.
    const auto x = testSignal(777);
    constexpr float kDrive = 3.0f;
    // The group must run, and report, exactly what an unlocked ADAA1 stage at the same factor does.
    auto expectAdaa1 = [&](auto& group, int factor, const char* what) {
        INFO(what << ", IIR " << factor << "x");
        CHECK(group.template stage<0>().order() == AdaaOrder::First);
        NonlinearStage<ShaperStage<shape::Tanh>> first;
        first.stage<0>().setDrive(kDrive);
        first.stage<0>().setOrder(AdaaOrder::First);
        first.prepare(kSr, 64, factor, OversamplingFilter::LiveIir);
        CHECK(runBlocks(group, x, 64) == runBlocks(first, x, 64));
        // Latency: the IIR round trip plus ADAA1's half top-rate sample, not ADAA2's whole one.
        Oversampler bare;
        bare.prepare(kSr, 64, factor, OversamplingFilter::LiveIir);
        const double f = static_cast<double>(factor);
        CHECK(group.latencyExact() == first.latencyExact());
        CHECK(group.latencySamples() == first.latencySamples());
        CHECK(group.latencyExact() == Approx(bare.latencyExact() + 0.5 / f).epsilon(1e-12));
        CHECK(group.latencyExact() != Approx(bare.latencyExact() + 1.0 / f).epsilon(1e-12));
    };

    // The evaluator's case: a locked ADAA2 stage, then a live quality.
    for (auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
        NonlinearStage<ShaperStage<shape::Tanh>> group;
        group.stage<0>().setDrive(kDrive);
        group.stage<0>().setOrder(AdaaOrder::Second);
        group.stage<0>().lockOrder();
        group.prepare(kSr, 64, q);
        CHECK(group.stage<0>().orderLocked()); // the lock survives; only the live cap applies
        expectAdaa1(group, qualitySettings(q).factor, "locked Second, quality preset");
    }
    // Four-argument prepare() with the live IIR filter: Second runs First, locked or not.
    for (int factor : {2, 4, 8}) {
        for (bool locked : {false, true}) {
            NonlinearStage<ShaperStage<shape::Tanh>> group;
            group.stage<0>().setDrive(kDrive);
            group.setAdaaOrder(AdaaOrder::Second);
            group.stage<0>().lockOrder(locked);
            group.prepare(kSr, 64, factor, OversamplingFilter::LiveIir);
            expectAdaa1(group, factor, locked ? "locked Second, 4-arg IIR" : "Second, 4-arg IIR");
        }
    }
    // A wrapper stage that forwards the protocol is held to the same rule.
    {
        NonlinearStage<PlainOrderStage> group;
        group.stage<0>().inner.setDrive(kDrive);
        group.setAdaaOrder(AdaaOrder::Second);
        group.prepare(kSr, 64, RenderQuality::Live);
        expectAdaa1(group, 4, "wrapper stage, Live");
    }
    // Wrapper stage: an order set after a live prepare, group-wide or on the stage, stays First
    // and the declared latency stays that of ADAA1 (PR #3 review round 8).
    for (int how = 0; how < 2; ++how) {
        NonlinearStage<PlainOrderStage> group;
        group.stage<0>().inner.setDrive(kDrive);
        group.prepare(kSr, 64, RenderQuality::Live);
        const double latency = group.latencyExact();
        const int latencySamples = group.latencySamples();
        if (how == 0)
            group.setAdaaOrder(AdaaOrder::Second);
        else
            group.stage<0>().setOrder(AdaaOrder::Second);
        CHECK(group.latencyExact() == latency);
        CHECK(group.latencySamples() == latencySamples);
        expectAdaa1(group, 4, how == 0 ? "wrapper stage, setAdaaOrder after Live" : "wrapper stage, setOrder after Live");
    }
    // Wrapper stage locked at Second (presetsKeepOrder()) under Eco, Live and LiveHq runs First.
    for (auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
        NonlinearStage<PlainOrderStage> group;
        group.stage<0>().inner.setDrive(kDrive);
        group.stage<0>().setOrder(AdaaOrder::Second);
        group.stage<0>().lockOrder();
        CHECK(group.stage<0>().presetsKeepOrder());
        group.prepare(kSr, 64, q);
        expectAdaa1(group, qualitySettings(q).factor, "wrapper stage locked at Second, quality preset");
    }
    // The reference keeps ADAA2: a locked Second stage runs Second again once the group is
    // prepared for Reference or with the reference FIR.
    {
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> group;
        group.stage<0>().setOrder(AdaaOrder::Second);
        group.stage<0>().lockOrder();
        group.prepare(kSr, 64, RenderQuality::Live);
        CHECK(group.stage<0>().order() == AdaaOrder::First);
        CHECK(group.stage<1>().order() == AdaaOrder::First);
        // requestedOrder() is what the preset asked for, kept under the live cap.
        CHECK(group.stage<0>().requestedOrder() == AdaaOrder::Second);
        CHECK(group.stage<1>().requestedOrder() == AdaaOrder::First);
        group.prepare(kSr, 64, RenderQuality::Reference);
        CHECK(group.stage<0>().requestedOrder() == AdaaOrder::Second);
        CHECK(group.stage<0>().order() == AdaaOrder::Second);
        CHECK(group.stage<1>().order() == AdaaOrder::Second);
        CHECK(group.latencyExact() == static_cast<double>(group.latencySamples()));
        group.prepare(kSr, 64, RenderQuality::LiveHq);
        CHECK(group.stage<0>().order() == AdaaOrder::First);
        group.prepare(kSr, 64, 8, OversamplingFilter::ReferenceFir);
        CHECK(group.stage<0>().order() == AdaaOrder::Second);
        CHECK(group.stage<1>().order() == AdaaOrder::First); // the 4-arg form applies no preset
        // An order set after a live prepare is capped too, so the declared latency stays true.
        group.prepare(kSr, 64, RenderQuality::Live);
        group.stage<1>().setOrder(AdaaOrder::Second);
        CHECK(group.stage<1>().order() == AdaaOrder::First);
    }
    // A lock never upgrades: None stays None and First stays First under every quality.
    for (auto lockedOrder : {AdaaOrder::None, AdaaOrder::First}) {
        for (auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
            NonlinearStage<ShaperStage<shape::Tanh>> group;
            group.stage<0>().setOrder(lockedOrder);
            group.stage<0>().lockOrder();
            group.prepare(kSr, 64, q);
            CHECK(group.stage<0>().order() == lockedOrder);
        }
    }
}

namespace {

/// Stages that break the ADAA order protocol (negative cases for StageOrderProtocol).
struct SetOrderOnly {
    void setOrder(AdaaOrder) noexcept {}
    void reset() noexcept {}
    void process(float*, std::size_t) noexcept {}
};
struct NoLimitOrder {
    AdaaOrder o = AdaaOrder::First;
    void setOrder(AdaaOrder x) noexcept { o = x; }
    AdaaOrder order() const noexcept { return o; }
    void reset() noexcept {}
    void process(float*, std::size_t) noexcept {}
};
struct NoOrderQuery {
    void setOrder(AdaaOrder) noexcept {}
    void limitOrder(const OrderCapKey&, AdaaOrder) noexcept {}
    bool presetsKeepOrder() const noexcept { return true; }
    void reset() noexcept {}
    void process(float*, std::size_t) noexcept {}
};

} // namespace

TEST_CASE("every stage with an ADAA order takes the group's cap, enforced at compile time", "[nonlinear-stage][adaa-lock]") {
    // PR #3 review round 8: a stage with setOrder() must also have order() and limitOrder(), or a
    // NonlinearStage holding it does not compile (static_assert on StageOrderProtocol). Stages
    // without an ADAA order (linear blocks) are unaffected.
    STATIC_REQUIRE(StageOrderProtocol<ShaperStage<shape::Tanh>>);
    STATIC_REQUIRE(StageOrderProtocol<ShaperStage<shape::HardClip>>);
    STATIC_REQUIRE(StageOrderProtocol<PlainOrderStage>);
    STATIC_REQUIRE(StageOrderProtocol<RecordingGain>);
    STATIC_REQUIRE(StageOrderProtocol<UnityProbe>);
    STATIC_REQUIRE_FALSE(StageOrderProtocol<SetOrderOnly>);
    STATIC_REQUIRE_FALSE(StageOrderProtocol<NoLimitOrder>);
    STATIC_REQUIRE_FALSE(StageOrderProtocol<NoOrderQuery>);
    // Only NonlinearStage can make the key limitOrder() needs: nobody else can raise a cap.
    STATIC_REQUIRE_FALSE(std::is_default_constructible_v<OrderCapKey>);
    STATIC_REQUIRE_FALSE(std::is_copy_constructible_v<OrderCapKey>);
    STATIC_REQUIRE_FALSE(std::is_move_constructible_v<OrderCapKey>);
}

TEST_CASE("a value-initialised RenderQuality is Live", "[nonlinear-stage][quality-rule]") {
    // A defaulted field must never select eco or the reference by accident (PR #3 review round 8).
    STATIC_REQUIRE(RenderQuality{} == RenderQuality::Live);
    STATIC_REQUIRE(static_cast<int>(RenderQuality::Live) == 0);
    STATIC_REQUIRE(static_cast<int>(RenderQuality::Eco) == 1);
    STATIC_REQUIRE(static_cast<int>(RenderQuality::LiveHq) == 2);
    STATIC_REQUIRE(static_cast<int>(RenderQuality::Reference) == 3);
    const QualitySettings s = qualitySettings(RenderQuality{});
    CHECK(s.factor == 4);
    CHECK(s.filter == OversamplingFilter::LiveIir);
    CHECK(s.order == AdaaOrder::First);
}

TEST_CASE("the live policy selects Live or LiveHq and never Eco", "[nonlinear-stage][quality-rule]") {
    // D-151: eco (IIR 2x) is only ever the user's explicit choice; the -60 dBFS live gate covers
    // the qualities the policy returns.
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    for (double g : {0.0, 1e-30, 0.5, 1.0, kLiveHqGainThreshold, 1.5, 4.0, 1e6, inf, nan}) {
        for (double level : {1.0, kLiveHqGainThreshold}) {
            const RenderQuality q = liveQualityForGain(g, level);
            CHECK((q == RenderQuality::Live || q == RenderQuality::LiveHq));
        }
    }
    NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Overdrive>> group;
    for (float drive : {0.0f, 0.1f, 0.353f, 1.0f, 4.0f, 16.0f}) {
        group.stage<0>().setDrive(drive);
        group.stage<1>().setDrive(drive);
        for (double peak : {0.0, 0.5, 1.0, 1.161, 4.0, nan}) {
            const RenderQuality q = group.liveQuality(peak);
            CHECK((q == RenderQuality::Live || q == RenderQuality::LiveHq));
        }
    }
}

TEST_CASE("live quality counts each shaper's small-signal gain toward the D-018 +3 dB switch", "[nonlinear-stage][quality-rule]") {
    // D-018: live shaper groups driven above +3 dB run in LiveHq (IIR 8x + ADAA1). D-089: the drive
    // that counts is the pre-gain times the shaper's own small-signal gain (slope at the origin),
    // so Overdrive (slope 4) at unity drive is a +12 dB group.
    CHECK(kLiveHqGainThreshold == Approx(std::pow(10.0, 3.0 / 20.0)).epsilon(1e-15));
    CHECK(smallSignalGain<shape::HardClip>() == 1.0);
    CHECK(smallSignalGain<shape::Tanh>() == 1.0);
    CHECK(smallSignalGain<shape::SineFold>() == 1.0);
    CHECK(smallSignalGain<shape::Cubic>() == 1.5);
    CHECK(smallSignalGain<shape::Overdrive>() == 4.0);
    // The constants are the slopes at the origin.
    auto slope = [](auto shaper) {
        using Fn = decltype(shaper);
        return (Fn::f(1e-7) - Fn::f(-1e-7)) / 2e-7;
    };
    CHECK(slope(shape::HardClip{}) == Approx(smallSignalGain<shape::HardClip>()).epsilon(1e-6));
    CHECK(slope(shape::Tanh{}) == Approx(smallSignalGain<shape::Tanh>()).epsilon(1e-6));
    CHECK(slope(shape::SineFold{}) == Approx(smallSignalGain<shape::SineFold>()).epsilon(1e-6));
    CHECK(slope(shape::Cubic{}) == Approx(smallSignalGain<shape::Cubic>()).epsilon(1e-6));
    CHECK(slope(shape::Overdrive{}) == Approx(smallSignalGain<shape::Overdrive>()).epsilon(1e-6));

    // Switch levels (D-089, amended in round 5): HardClip at level 1, where it starts clipping
    // (clipping by 0 to +3 dB read -56.7 to -59.3 dBFS at 4x); every other shape at +3 dB.
    CHECK(shape::HardClip::kLiveHqSwitchLevel == 1.0);
    CHECK(shape::Tanh::kLiveHqSwitchLevel == kLiveHqGainThreshold);
    CHECK(shape::Cubic::kLiveHqSwitchLevel == kLiveHqGainThreshold);
    CHECK(shape::SineFold::kLiveHqSwitchLevel == kLiveHqGainThreshold);
    CHECK(shape::Overdrive::kLiveHqSwitchLevel == kLiveHqGainThreshold);
    CHECK(liveQualityFor<shape::HardClip>(1.0f) == RenderQuality::Live);
    CHECK(liveQualityFor<shape::HardClip>(std::nextafter(1.0f, 2.0f)) == RenderQuality::LiveHq);
    CHECK(liveQualityFor<shape::HardClip>(1.1f) == RenderQuality::LiveHq);
    CHECK(liveQualityFor<shape::HardClip>(1.41f) == RenderQuality::LiveHq);
    CHECK(liveQualityFor<shape::Tanh>(1.41f) == RenderQuality::Live);   // +2.98 dB
    CHECK(liveQualityFor<shape::Tanh>(1.42f) == RenderQuality::LiveHq); // +3.05 dB
    CHECK(liveQualityFor<shape::Tanh>(4.0f) == RenderQuality::LiveHq);
    CHECK(liveQualityFor<shape::Tanh>(-4.0f) == RenderQuality::LiveHq); // an inverting drive counts by magnitude
    CHECK(liveQualityFor<shape::Overdrive>(1.0f) == RenderQuality::LiveHq); // +12.04 dB
    CHECK(liveQualityFor<shape::Overdrive>(0.35f) == RenderQuality::Live);  // +2.92 dB
    CHECK(liveQualityFor<shape::Overdrive>(0.36f) == RenderQuality::LiveHq);
    CHECK(liveQualityFor<shape::Cubic>(1.0f) == RenderQuality::LiveHq); // +3.52 dB
    CHECK(liveQualityFor<shape::Cubic>(0.94f) == RenderQuality::Live);

    // A group runs at the quality its most driven stage needs, at the level that reaches it: the
    // input peak (0 dBFS) carried through every stage (D-089, amended in PR #3 review round 4).
    // Here the RecordingGain halves the level before the overdrive.
    NonlinearStage<ShaperStage<shape::HardClip>, RecordingGain, ShaperStage<shape::Overdrive>> group;
    group.stage<0>().setDrive(1.0f);
    group.stage<2>().setDrive(0.3f); // alone 1.2 (+1.6 dB); in the group 0.5 x 1.2 = 0.6
    CHECK(group.stage<2>().smallSignalGain() == Approx(1.2).epsilon(1e-6));
    CHECK(group.liveQuality() == RenderQuality::Live);
    group.stage<2>().setDrive(0.7f); // alone 2.8 (LiveHq); in the group 1.4 (+2.92 dB)
    CHECK(liveQualityFor<shape::Overdrive>(0.7f) == RenderQuality::LiveHq);
    CHECK(group.liveQuality() == RenderQuality::Live);
    group.stage<2>().setDrive(1.0f); // in the group 2.0 (+6 dB)
    CHECK(group.liveQuality() == RenderQuality::LiveHq);
    group.prepare(kSr, 64, group.liveQuality());
    CHECK(group.oversampler().factor() == 8);
    CHECK(group.oversampler().filter() == OversamplingFilter::LiveIir);
    group.stage<0>().setDrive(2.0f);
    group.stage<2>().setDrive(0.25f);
    CHECK(group.liveQuality() == RenderQuality::LiveHq); // the hard clip at +6 dB
}

TEST_CASE("live quality carries the signal level through the chain", "[nonlinear-stage][quality-rule]") {
    // PR #3 review round 4: the per-stage maximum ignored gain between stages. Both cascades below
    // returned Live and measured -53.7 and -61.0 dBFS on the D-017 sweep at IIR 4x.
    {
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Overdrive>> chain;
        chain.stage<0>().setOutputGain(4.0f);
        chain.stage<1>().setDrive(0.35f); // alone +2.92 dB; after the x4 clipper 5.6 (+15 dB)
        CHECK(chain.stage<0>().outputGain() == 4.0f);
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    }
    {
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> chain;
        chain.stage<0>().setOutputGain(4.0f);
        CHECK(chain.liveQuality() == RenderQuality::LiveHq); // tanh sees 4 (+12 dB)
        chain.stage<0>().setOutputGain(-4.0f);
        CHECK(chain.liveQuality() == RenderQuality::LiveHq); // output gain counts by magnitude
        chain.stage<0>().setOutputGain(0.25f);
        chain.stage<1>().setDrive(4.0f); // alone +12 dB, after the 0.25 output 1.0
        CHECK(chain.liveQuality() == RenderQuality::Live);
        chain.stage<0>().setDrive(0.5f);   // the clipper passes 0.5 x 0.25 = 0.125
        chain.stage<1>().setDrive(11.0f);  // 1.375, +2.77 dB
        CHECK(chain.liveQuality() == RenderQuality::Live);
        chain.stage<1>().setDrive(11.4f);  // 1.425
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    }
    // Saturation bounds the level: a tanh driven to 100 outputs at most 1 times its output gain.
    // The hard clipper after it switches at level 1 (round 5).
    {
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> chain;
        chain.stage<0>().setDrive(0.01f);
        chain.stage<0>().setOutputGain(100.0f); // passes 100 x tanh(0.01) = 0.99997
        CHECK(chain.liveQuality() == RenderQuality::Live);
        chain.stage<0>().setOutputGain(101.0f); // 1.00997
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
        CHECK(chain.stage<0>().outputPeak(1.0) == Approx(101.0 * std::tanh(0.01)).epsilon(1e-6));
        chain.stage<0>().setDrive(100.0f);
        chain.stage<0>().setOutputGain(1.4f);
        CHECK(chain.stage<0>().outputPeak(1.0) == Approx(1.4).epsilon(1e-6));
    }
    // Linear stages count through peakGain() or declare at most unity peak gain.
    {
        NonlinearStage<ShaperStage<shape::HardClip>, RecordingGain, UnityProbe, ShaperStage<shape::Tanh>> chain;
        chain.stage<1>().gain = 3.0f;
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
        chain.stage<1>().gain = 1.4f;
        CHECK(chain.liveQuality() == RenderQuality::Live);
    }
    {
        // DcBlocker: the L1 norm of its impulse response is exactly 2 (a step of 2 passes whole).
        DcBlocker dc;
        CHECK(dc.peakGain() == 2.0);
        dc.prepare(kSr * 4, 4096);
        std::vector<float> h(200000, 0.0f);
        h[0] = 1.0f;
        dc.process(h.data(), h.size());
        double l1 = 0.0;
        for (float v : h) l1 += std::abs(static_cast<double>(v));
        CHECK(l1 <= 2.0 + 1e-4);
        CHECK(l1 > 1.9);
        NonlinearStage<ShaperStage<shape::HardClip>, DcBlocker, ShaperStage<shape::Tanh>> chain;
        chain.stage<2>().setDrive(0.7f); // 2 x 0.7 = 1.4
        CHECK(chain.liveQuality() == RenderQuality::Live);
        chain.stage<2>().setDrive(0.75f); // 1.5
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    }
}

TEST_CASE("live quality takes the input peak and fails safe on NaN", "[nonlinear-stage][quality-rule]") {
    NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> chain;
    CHECK(chain.liveQuality() == RenderQuality::Live);    // input peak 1: the hard clipper sees 0.76
    CHECK(chain.liveQuality(1.0) == RenderQuality::Live);
    CHECK(chain.liveQuality(1.4) == RenderQuality::Live);  // tanh 1.4 (+2.92 dB), clipper 0.885
    CHECK(chain.liveQuality(1.42) == RenderQuality::LiveHq); // tanh above +3 dB
    chain.stage<0>().setOutputGain(1.2f);
    CHECK(chain.liveQuality(1.0) == RenderQuality::Live);    // clipper 0.914
    CHECK(chain.liveQuality(1.2) == RenderQuality::LiveHq);  // clipper 1.2 tanh(1.2) = 1.0004
    CHECK(chain.liveQuality(0.5) == RenderQuality::Live);
    // Parameters are clamped upstream; a NaN that slips through picks the safe quality (8x).
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(chain.liveQuality(std::numeric_limits<double>::quiet_NaN()) == RenderQuality::LiveHq);
    chain.stage<1>().setDrive(nan);
    CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    chain.stage<1>().setDrive(1.0f);
    chain.stage<0>().setOutputGain(nan);
    CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    CHECK(liveQualityFor<shape::Tanh>(nan) == RenderQuality::LiveHq);
    CHECK(liveQualityFor<shape::HardClip>(nan) == RenderQuality::LiveHq);
    // PR #3 review round 6: a NaN (or infinite) gain on the last stage has no later shaper to
    // compare it against; it still picks LiveHq (D-089).
    {
        NonlinearStage<ShaperStage<shape::Tanh>> single;
        CHECK(single.liveQuality() == RenderQuality::Live);
        single.stage<0>().setOutputGain(nan);
        CHECK(single.liveQuality() == RenderQuality::LiveHq);
        single.stage<0>().setOutputGain(std::numeric_limits<float>::infinity());
        CHECK(single.liveQuality() == RenderQuality::LiveHq);
        single.stage<0>().setOutputGain(1.0f);
        CHECK(single.liveQuality() == RenderQuality::Live);
    }
    {
        NonlinearStage<ShaperStage<shape::Tanh>, RecordingGain> trailing;
        trailing.stage<1>().gain = 1.0f;
        CHECK(trailing.liveQuality() == RenderQuality::Live);
        trailing.stage<1>().gain = nan;
        CHECK(trailing.liveQuality() == RenderQuality::LiveHq);
    }
}

TEST_CASE("live quality counts the composite small-signal gain along the chain", "[nonlinear-stage][quality-rule]") {
    // PR #3 review round 6 (D-089 amendment): each smooth shaper below +3 dB at the peak level
    // that reaches it still left chains at -53 to -59 dBFS at IIR 4x. The rule also carries the
    // composite small-signal gain, the product of |drive| x slope x |output gain| along the
    // chain with no saturation credit, and runs at IIR 8x when it exceeds +3 dB at any shaper's
    // argument. These seven chains returned Live before.
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Tanh>> chain;
        chain.stage<0>().setDrive(0.353f);
        chain.stage<1>().setDrive(1.865f); // peak level: 1.865 x 0.756 = 1.41; composite 1.412 x 1.865 = 2.63
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
        chain.stage<1>().setDrive(1.0f);
        chain.stage<0>().setOutputGain(1.865f);
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    }
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Overdrive>> chain;
        chain.stage<0>().setDrive(0.353f);
        chain.stage<1>().setDrive(0.466f);
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    }
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Tanh>> chain;
        const float d1 = static_cast<float>(1.19 / shape::Overdrive::kSmallSignalGain);
        chain.stage<0>().setDrive(d1);
        chain.stage<1>().setDrive(static_cast<float>(1.411 / shape::Overdrive::peak(static_cast<double>(d1))));
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    }
    {
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>,
                       ShaperStage<shape::Tanh>>
            chain;
        chain.stage<0>().setDrive(1.41f);
        chain.stage<0>().setOutputGain(1.59f);
        chain.stage<1>().setOutputGain(1.59f);
        chain.stage<2>().setOutputGain(1.59f);
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
        // Four tanh at 1.0897 each: composite 1.0897^4 = 1.410 (+2.98 dB) stays Live; 1.0905 each
        // reaches 1.414 (+3.01 dB).
        chain.stage<0>().setOutputGain(1.0f);
        chain.stage<1>().setOutputGain(1.0f);
        chain.stage<2>().setOutputGain(1.0f);
        chain.stage<0>().setDrive(1.0897f);
        chain.stage<1>().setDrive(1.0897f);
        chain.stage<2>().setDrive(1.0897f);
        chain.stage<3>().setDrive(1.0897f);
        CHECK(chain.liveQuality() == RenderQuality::Live);
        chain.stage<3>().setDrive(1.0905f);
        chain.stage<2>().setDrive(1.0905f);
        chain.stage<1>().setDrive(1.0905f);
        chain.stage<0>().setDrive(1.0905f);
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    }
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Overdrive>, ShaperStage<shape::Overdrive>,
                       ShaperStage<shape::Overdrive>>
            chain;
        chain.stage<0>().setDrive(0.353f);
        chain.stage<1>().setDrive(0.25f);
        chain.stage<2>().setDrive(0.25f);
        chain.stage<3>().setDrive(0.25f);
        chain.stage<0>().setOutputGain(1.86f);
        chain.stage<1>().setOutputGain(1.86f);
        chain.stage<2>().setOutputGain(1.86f);
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    }
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::SineFold>, ShaperStage<shape::Cubic>,
                       ShaperStage<shape::Tanh>>
            chain;
        chain.stage<0>().setDrive(0.353f);
        chain.stage<0>().setOutputGain(1.86f);
        chain.stage<1>().setOutputGain(1.43f);
        chain.stage<2>().setDrive(0.667f);
        chain.stage<2>().setOutputGain(1.41f);
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    }
    {
        // Two tanh: composite d0 x d1 against +3 dB, and it scales with the input peak.
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>> chain;
        chain.stage<0>().setDrive(1.18f);
        chain.stage<1>().setDrive(1.19f); // 1.404
        CHECK(chain.liveQuality() == RenderQuality::Live);
        CHECK(chain.liveQuality(1.005) == RenderQuality::Live);   // 1.411
        CHECK(chain.liveQuality(1.01) == RenderQuality::LiveHq);  // 1.418
        chain.stage<0>().setDrive(1.19f);                          // 1.416
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
        CHECK(chain.liveQuality(0.99) == RenderQuality::Live); // 1.402
        chain.stage<0>().setDrive(-1.19f);                       // by magnitude
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    }
    {
        // A hard clipper below level 1 passes its input unchanged and adds no saturation credit:
        // the composite gain through it counts for the tanh after it.
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> chain;
        chain.stage<0>().setDrive(1.2f);
        chain.stage<2>().setDrive(1.2f); // peak level 0.834 x 1.2 = 1.0; composite 1.44
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
        chain.stage<2>().setDrive(1.17f); // composite 1.404
        CHECK(chain.liveQuality() == RenderQuality::Live);
        // The hard clipper obeys the composite rule at +3 dB too, and keeps its own level-1 switch.
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> clip;
        clip.stage<0>().setDrive(1.4f);
        CHECK(clip.liveQuality() == RenderQuality::Live); // composite 1.4, peak 0.885
        clip.stage<0>().setOutputGain(1.02f);
        CHECK(clip.liveQuality() == RenderQuality::LiveHq); // composite 1.428
        clip.stage<0>().setDrive(0.5f);
        clip.stage<0>().setOutputGain(2.2f);
        CHECK(clip.liveQuality() == RenderQuality::LiveHq); // composite 1.1, but peak 2.2 x 0.462 = 1.017 clips
    }
    {
        // A linear stage without smallSignalGain() counts with its peakGain() (an upper bound on
        // its gain at every frequency).
        NonlinearStage<ShaperStage<shape::Tanh>, RecordingGain, ShaperStage<shape::Tanh>> chain;
        chain.stage<0>().setDrive(1.2f);
        chain.stage<1>().gain = 1.2f; // peak level 1.2 x 0.834 = 1.0; composite 1.44
        CHECK(chain.liveQuality() == RenderQuality::LiveHq);
        chain.stage<1>().gain = 1.1f; // composite 1.32
        CHECK(chain.liveQuality() == RenderQuality::Live);
    }
}

TEST_CASE("DcBlocker small-signal gain is its largest gain over frequency", "[nonlinear-stage][quality-rule]") {
    // H(z) = (1 - z^-1) / (1 - r z^-1) peaks at Nyquist: 2 / (1 + r). liveQuality() multiplies the
    // composite small-signal gain by it (D-089 amendment); the peak level still uses peakGain() = 2.
    for (double sr : {44100.0, 48000.0, 192000.0, 768000.0}) {
        DcBlocker dc;
        dc.prepare(sr, 64);
        const double r = std::exp(-2.0 * std::numbers::pi * 7.0 / sr);
        INFO("sample rate " << sr);
        // nyquistGain() is the exact 2 / (1 + r) of the prepared state; smallSignalGain() is the
        // constant bound liveQuality() uses (PR #3 review round 7), never below it.
        CHECK(dc.nyquistGain() == Approx(2.0 / (1.0 + r)).epsilon(1e-6));
        CHECK(dc.nyquistGain() >= 1.0);
        CHECK(dc.smallSignalGain() >= dc.nyquistGain());
        CHECK(dc.smallSignalGain() >= 1.0);
        CHECK(dc.smallSignalGain() < 1.001);
        // |H| on a frequency grid (double precision) never exceeds the bound and meets it at Nyquist.
        double maxMag = 0.0;
        for (int k = 0; k <= 4096; ++k) {
            const double w = std::numbers::pi * k / 4096.0;
            const double nr = 1.0 - std::cos(w), ni = std::sin(w);         // 1 - e^{-jw}
            const double dr = 1.0 - r * std::cos(w), di = r * std::sin(w); // 1 - r e^{-jw}
            maxMag = std::max(maxMag, std::sqrt((nr * nr + ni * ni) / (dr * dr + di * di)));
        }
        CHECK(maxMag == Approx(2.0 / (1.0 + r)).epsilon(1e-12));
        CHECK(maxMag <= dc.smallSignalGain() + 1e-6);
        CHECK(maxMag <= dc.nyquistGain() + 1e-6);
        // The float recursion at Nyquist (alternating +-1) settles within float rounding of the
        // exact gain: per-step rounding of about 6e-8 adds up over 1 / (1 - r) samples (up to
        // 1.2e-4 at 192 kHz), far below what the +3 dB switch resolves.
        std::vector<float> x(400000);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = (i % 2 == 0) ? 1.0f : -1.0f;
        dc.process(x.data(), x.size());
        CHECK(std::abs(std::abs(static_cast<double>(x.back())) - dc.nyquistGain()) < 2e-4);
        CHECK(std::abs(static_cast<double>(x.back())) <= dc.smallSignalGain() + 2e-4);
    }
}

TEST_CASE("DcBlocker small-signal gain bound does not depend on prepare state", "[nonlinear-stage][quality-rule]") {
    // PR #3 review round 7: liveQuality() read 1.0005 unprepared, 1.00011 at 4x and 1.00006 at 8x,
    // so a group's quality depended on the rate its blocker was last prepared at. The bound is now
    // one constant, at least 2 / (1 + r) for every supported rate (>= kMinSampleRate) and cutoff
    // (<= kMaxCutoffHz), with r rounded to float as prepare() stores it, and the unprepared state.
    DcBlocker unprepared;
    const double bound = unprepared.smallSignalGain();
    CHECK(bound == DcBlocker::kSmallSignalGainBound);
    CHECK(bound >= unprepared.nyquistGain());
    CHECK(bound < 1.001);
    double worst = unprepared.nyquistGain();
    for (double sr : {DcBlocker::kMinSampleRate, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0, 384000.0, 768000.0,
                      1536000.0, 3072000.0}) {
        for (double cutoff : {1.0, 5.0, 7.0, DcBlocker::kMaxCutoffHz}) {
            DcBlocker dc;
            dc.prepare(sr, 64, cutoff);
            INFO("sample rate " << sr << ", cutoff " << cutoff);
            CHECK(dc.smallSignalGain() == bound); // the same constant in every state
            const float r = static_cast<float>(std::exp(-2.0 * std::numbers::pi * cutoff / sr));
            const double exact = 2.0 / (1.0 + static_cast<double>(r));
            CHECK(dc.nyquistGain() == exact);
            CHECK(bound >= exact);
            worst = std::max(worst, exact);
        }
    }
    // The bound is tight to within 1e-4 of the worst supported case (10 Hz at 44.1 kHz).
    CHECK(bound - worst < 1e-4);
}

TEST_CASE("every shape declares its slope and an exact output peak", "[nonlinear-stage][quality-rule]") {
    // ShaperStage requires km::dsp::Shape: f, F, F2, kSmallSignalGain and peak(a), the largest
    // |f(x)| for |x| <= a, which NonlinearStage::liveQuality() uses to carry the level.
    static_assert(Shape<shape::HardClip> && Shape<shape::Tanh> && Shape<shape::Cubic> && Shape<shape::SineFold> &&
                  Shape<shape::Overdrive>);
    static_assert(!Shape<NoSlope>);
    static_assert(!Shape<NoPeak>);
    static_assert(!Shape<NoSwitchLevel>);

    auto check = [](auto shaper, const char* name) {
        using Fn = decltype(shaper);
        for (double a : {0.0, 0.05, 0.25, 0.5, 1.0, 1.2, 1.5707963267948966, 2.0, 4.0, 100.0}) {
            double gridMax = 0.0;
            for (int i = -20000; i <= 20000; ++i) gridMax = std::max(gridMax, std::abs(Fn::f(a * i / 20000.0)));
            INFO(name << ", a = " << a << ": peak " << Fn::peak(a) << ", grid max " << gridMax);
            CHECK(Fn::peak(a) >= gridMax);
            // The grid misses the true maximum by at most the slope bound times the spacing.
            CHECK(Fn::peak(a) <= gridMax + Fn::kSmallSignalGain * a / 20000.0 + 1e-15);
        }
    };
    check(shape::HardClip{}, "HardClip");
    check(shape::Tanh{}, "Tanh");
    check(shape::Cubic{}, "Cubic");
    check(shape::SineFold{}, "SineFold");
    check(shape::Overdrive{}, "Overdrive");
}

// An asymmetric shaper's DC blocker runs over the whole block, glided samples included (PR #8
// review round 1): the glide used to advance past its samples before the blocker, so the diode's
// offset passed through during every drive change (mean -0.083 and a step of 0.128 against 0.0105).
TEST_CASE("ShaperStage drive glide of an asymmetric shaper keeps the DC blocker on the glided samples", "[nonlinear-stage][dc]") {
    constexpr double kRate = 192000.0;
    constexpr std::size_t kPeriod = 960; // 200 Hz
    for (AdaaOrder order : {AdaaOrder::None, AdaaOrder::First}) {
        INFO("order " << static_cast<int>(order));
        ShaperStage<shape::Diode> s;
        s.prepare(kRate, 512);
        s.setOrder(order);
        s.setDriveGlide(1920, 1.0); // 10 ms linear ramp, no one-poles
        s.setDrive(2.0f);
        s.reset();
        const std::size_t total = 60 * kPeriod;
        std::vector<float> y(total);
        for (std::size_t i = 0; i < total; ++i) y[i] = static_cast<float>(0.8 * std::sin(2.0 * std::numbers::pi * 200.0 * static_cast<double>(i) / kRate));
        const std::size_t glideAt = 40 * kPeriod; // the blocker has settled by then
        for (std::size_t i = 0; i < total; i += 512) {
            if (i <= glideAt && glideAt < i + 512) s.glideDrive(2.2f);
            s.process(y.data() + i, std::min<std::size_t>(512, total - i));
        }
        // Mean of every period after the glide starts, and the largest sample step over the run.
        double worstMean = 0.0, maxStep = 0.0;
        for (std::size_t p = 40; p + 1 <= 59; ++p) {
            double sum = 0.0;
            for (std::size_t i = p * kPeriod; i < (p + 1) * kPeriod; ++i) sum += y[i];
            worstMean = std::max(worstMean, std::abs(sum / static_cast<double>(kPeriod)));
        }
        for (std::size_t i = 30 * kPeriod + 1; i < total; ++i) maxStep = std::max(maxStep, static_cast<double>(std::abs(y[i] - y[i - 1])));
        INFO("worst period mean " << worstMean << ", largest step " << maxStep);
        CHECK(worstMean < 0.02);
        CHECK(maxStep < 0.03);
    }
}
