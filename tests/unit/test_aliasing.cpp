// Aliasing gate (BRIEF 6.2, skill adaa-and-oversampling-rules): a 0 dBFS sine swept from 1 kHz
// to 20 kHz at 48 kHz through each memoryless shaper inside a NonlinearStage. Aliased
// (non-harmonic) energy in the audio band must stay below -80 dBFS with the reference settings
// (FIR 8x + ADAA2) and below -60 dBFS with the live settings (IIR 4x + ADAA1, IIR 8x where the
// D-018 rule selects live HQ; D-089 counts each shaper's small-signal gain toward that rule).
// Eco (IIR 2x + ADAA1, the user's CPU-for-quality choice) is outside the -60 dBFS gate and is
// printed and ratcheted at its measured values instead (D-151).
//
// Method (DECISIONS D-017): stepped sweep, 27 sixth-octave tones, each on an odd bin of a
// 16384-point frame (coherent sampling, rectangular window, no leakage), analysed after 8192
// samples of settling. Every bin up to 20 kHz that is not a harmonic bin counts as aliasing.
// "drive" is the shaper pre-gain: 1 is the literal 0 dBFS case, 4 (+12 dB) drives every shaper
// hard into its nonlinearity (at drive 1 the hard clipper barely touches its threshold).
#include "dsp/NonlinearStage.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <numbers>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384;
constexpr std::size_t kSettle = 8192;
constexpr std::size_t kBlock = 4096;

struct Settings {
    const char* name;
    int factor;
    OversamplingFilter filter;
    AdaaOrder order;
};
constexpr Settings kReference{"reference FIR 8x + ADAA2", 8, OversamplingFilter::ReferenceFir, AdaaOrder::Second};
constexpr Settings kLive{"live IIR 4x + ADAA1", 4, OversamplingFilter::LiveIir, AdaaOrder::First};
constexpr Settings kLiveHq{"live HQ IIR 8x + ADAA1", 8, OversamplingFilter::LiveIir, AdaaOrder::First};

/// Runs the sweep through a prepared chain and, if limitDbfs is finite, checks every tone; returns
/// the worst aliased energy in dBFS. perTone, if given, receives every tone's aliased energy.
template <typename Chain>
double sweepChain(Chain& chain, const char* shaperName, const char* settingsName, float drive,
                  double limitDbfs = HUGE_VAL, std::vector<double>* perTone = nullptr) {
    double worst = -400.0;
    std::vector<float> x(kSettle + kFrame);
    for (std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                               static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
        chain.reset();
        for (std::size_t i = 0; i < x.size(); i += kBlock) chain.process(x.data() + i, std::min(kBlock, x.size() - i));
        const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
        const double hz = static_cast<double>(bin) * kSr / static_cast<double>(kFrame);
        INFO(shaperName << ", " << settingsName << ", drive " << drive << ", tone " << hz << " Hz: "
                        << a << " dBFS aliased");
        if (std::isfinite(limitDbfs)) CHECK(a < limitDbfs);
        if (perTone) perTone->push_back(a);
        worst = std::max(worst, a);
    }
    return worst;
}

/// One shaper Fn at pre-gain `drive` in a NonlinearStage with settings s (see sweepChain).
template <typename Fn>
double sweep(const char* shaperName, const Settings& s, float drive, double limitDbfs = HUGE_VAL,
             std::vector<double>* perTone = nullptr) {
    NonlinearStage<ShaperStage<Fn>> chain;
    chain.template stage<0>().setDrive(drive);
    chain.setAdaaOrder(s.order);
    chain.prepare(kSr, static_cast<int>(kBlock), s.factor, s.filter);
    return sweepChain(chain, shaperName, s.name, drive, limitDbfs, perTone);
}

/// The live settings the renderer runs for a render quality (Live or LiveHq).
Settings liveSettings(RenderQuality q) {
    return q == RenderQuality::LiveHq ? kLiveHq : kLive;
}

template <typename Fn>
void gate(const char* shaperName) {
    const double refUnity = sweep<Fn>(shaperName, kReference, 1.0f, -80.0);
    const double refDriven = sweep<Fn>(shaperName, kReference, 4.0f, -80.0);
    // Live: the quality the D-018 rule picks at each drive, counting the shaper's own small-signal
    // gain (D-089). For the unit-slope shapers (HardClip, Tanh, SineFold) these are the D-017
    // settings: unity at IIR 4x, drive 4 at IIR 8x.
    const double liveUnity = sweep<Fn>(shaperName, liveSettings(liveQualityFor<Fn>(1.0f)), 1.0f, -60.0);
    const double liveDriven = sweep<Fn>(shaperName, liveSettings(liveQualityFor<Fn>(4.0f)), 4.0f, -60.0);
    // Live 4x at the highest drive the rule keeps at 4x: just below the shape's own switch level
    // (D-089, amended in PR #3 review round 5; no clamp to unity, where the hard clipper never
    // clips). HardClip switches at level 1, the others at +3 dB.
    float drive4x = std::nextafter(static_cast<float>(Fn::kLiveHqSwitchLevel / Fn::kSmallSignalGain), 0.0f);
    // Bounded: a rule that never returns Live fails here instead of spinning.
    for (int step = 0; step < 64 && liveQualityFor<Fn>(drive4x) != RenderQuality::Live; ++step)
        drive4x = std::nextafter(drive4x, 0.0f);
    REQUIRE(liveQualityFor<Fn>(drive4x) == RenderQuality::Live);
    REQUIRE(liveQualityFor<Fn>(std::nextafter(drive4x, 100.0f) * 1.001f) == RenderQuality::LiveHq);
    const double live4x = sweep<Fn>(shaperName, kLive, drive4x, -60.0);
    std::printf("%s: live IIR 4x at drive %.6f (top of its 4x range): %.1f dBFS\n", shaperName,
                static_cast<double>(drive4x), live4x);
    // Worst cases, visible with `km_tests "[sweep]" -s`.
    CHECK(refUnity < -80.0);
    CHECK(refDriven < -80.0);
    CHECK(liveUnity < -60.0);
    CHECK(liveDriven < -60.0);
    CHECK(live4x < -60.0);
}

} // namespace

TEST_CASE("aliasing sweep: hard clip", "[aliasing][sweep]") { gate<shape::HardClip>("HardClip"); }
TEST_CASE("aliasing sweep: tanh", "[aliasing][sweep]") { gate<shape::Tanh>("Tanh"); }
TEST_CASE("aliasing sweep: cubic", "[aliasing][sweep]") {
    gate<shape::Cubic>("Cubic");
    // Cubic's slope 1.5 (+3.5 dB) moves unity drive to IIR 8x under D-089; the D-017 check of the
    // live default IIR 4x at 0 dBFS and unity drive stays.
    CHECK(sweep<shape::Cubic>("Cubic", kLive, 1.0f, -60.0) < -60.0);
}
TEST_CASE("aliasing sweep: sine fold", "[aliasing][sweep]") { gate<shape::SineFold>("SineFold"); }
TEST_CASE("aliasing sweep: overdrive", "[aliasing][sweep]") { gate<shape::Overdrive>("Overdrive"); }

TEST_CASE("aliasing sweep: cascades at the quality liveQuality() returns", "[aliasing][sweep]") {
    // PR #3 review round 4: a group's live quality carries the level through the chain (D-089).
    // Both cascades returned Live under the per-stage maximum and failed the gate at IIR 4x
    // (-53.7 and -61.0 dBFS); at the returned quality they must stay below -60 dBFS. IIR 4x is
    // printed for comparison.
    auto run = [](auto& chain, const char* name) {
        const RenderQuality q = chain.liveQuality();
        REQUIRE(q == RenderQuality::LiveHq);
        const Settings s = liveSettings(q);
        chain.prepare(kSr, static_cast<int>(kBlock), q);
        const double atQuality = sweepChain(chain, name, s.name, 1.0f, -60.0);
        chain.prepare(kSr, static_cast<int>(kBlock), RenderQuality::Live);
        const double at4x = sweepChain(chain, name, kLive.name, 1.0f);
        std::printf("%s: %s %.1f dBFS (returned), %s %.1f dBFS\n", name, s.name, atQuality, kLive.name, at4x);
        CHECK(atQuality < -60.0);
    };
    {
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Overdrive>> chain;
        chain.stage<0>().setOutputGain(4.0f);
        chain.stage<1>().setDrive(0.35f);
        run(chain, "HardClip x4 -> Overdrive 0.35");
    }
    {
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> chain;
        chain.stage<0>().setOutputGain(4.0f);
        run(chain, "HardClip x4 -> Tanh 1");
    }
    // PR #3 review round 5: a hard clipper that clips by 0 to +3 dB stayed at 4x (-51.8 to
    // -59.9 dBFS). Alone, and behind shapers that leave the level just under +3 dB.
    for (float drive : {1.1f, 1.2f, 1.3f, 1.41f}) {
        NonlinearStage<ShaperStage<shape::HardClip>> chain;
        chain.stage<0>().setDrive(drive);
        char name[48];
        std::snprintf(name, sizeof name, "HardClip %.2f", static_cast<double>(drive));
        run(chain, name);
    }
    {
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> chain;
        chain.stage<0>().setOutputGain(1.85f); // level 1.85 tanh(1) = 1.409
        run(chain, "Tanh 1 x1.85 -> HardClip 1");
    }
    {
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> chain;
        chain.stage<0>().setDrive(1.41f);
        chain.stage<0>().setOutputGain(1.59f); // level 1.59 tanh(1.41) = 1.411
        run(chain, "Tanh 1.41 x1.59 -> HardClip 1");
    }
    {
        NonlinearStage<ShaperStage<shape::Cubic>, ShaperStage<shape::HardClip>, ShaperStage<shape::Overdrive>> chain;
        chain.stage<0>().setDrive(0.94f);
        chain.stage<1>().setDrive(1.41f);
        chain.stage<2>().setDrive(0.353f);
        run(chain, "Cubic 0.94 -> HardClip 1.41 -> Overdrive 0.353");
    }
    // PR #3 review round 6: smooth shapers each just under +3 dB at the level that reaches them
    // returned Live and missed at IIR 4x (in brackets). Their composite small-signal gain (product
    // of |drive| x slope x |output gain| along the chain, no saturation credit; D-089 amendment)
    // is above +3 dB, so they run at IIR 8x.
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Tanh>> chain;
        chain.stage<0>().setDrive(0.353f);
        chain.stage<1>().setDrive(1.865f);
        run(chain, "Overdrive 0.353 -> Tanh 1.865"); // -57.1
    }
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Tanh>> chain;
        chain.stage<0>().setDrive(0.353f);
        chain.stage<0>().setOutputGain(1.865f);
        run(chain, "Overdrive 0.353 x1.865 -> Tanh 1"); // -57.1
    }
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Overdrive>> chain;
        chain.stage<0>().setDrive(0.353f);
        chain.stage<1>().setDrive(0.466f);
        run(chain, "Overdrive 0.353 -> Overdrive 0.466"); // -58.4
    }
    {
        // Effective levels 1.19 and 1.411: the tanh drive divides by the overdrive's output peak.
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Tanh>> chain;
        const float d1 = static_cast<float>(1.19 / shape::Overdrive::kSmallSignalGain);
        chain.stage<0>().setDrive(d1);
        chain.stage<1>().setDrive(static_cast<float>(1.411 / shape::Overdrive::peak(static_cast<double>(d1))));
        run(chain, "Overdrive at 1.19 -> Tanh at 1.411"); // -59.2
    }
    {
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>,
                       ShaperStage<shape::Tanh>>
            chain;
        chain.stage<0>().setDrive(1.41f);
        chain.stage<0>().setOutputGain(1.59f);
        chain.stage<1>().setOutputGain(1.59f);
        chain.stage<2>().setOutputGain(1.59f);
        run(chain, "4 x Tanh, each at level 1.41"); // -56.2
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
        run(chain, "4 x Overdrive, each at effective level 1.41"); // -56.1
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
        run(chain, "Overdrive -> SineFold -> Cubic -> Tanh, each at about 1.41"); // -53.5
    }
}

namespace {

/// One of the five shapes, chosen at run time, for seeded random chains. Forwards the ShaperStage
/// interface that NonlinearStage and liveQuality() use.
struct AnyShaper {
    enum Kind { kHardClip, kTanh, kCubic, kSineFold, kOverdrive, kKinds };
    static constexpr const char* kNames[kKinds] = {"HardClip", "Tanh", "Cubic", "SineFold", "Overdrive"};
    static constexpr double kSlopes[kKinds] = {shape::HardClip::kSmallSignalGain, shape::Tanh::kSmallSignalGain,
                                               shape::Cubic::kSmallSignalGain, shape::SineFold::kSmallSignalGain,
                                               shape::Overdrive::kSmallSignalGain};

    int kind = kTanh;
    ShaperStage<shape::HardClip> hc;
    ShaperStage<shape::Tanh> th;
    ShaperStage<shape::Cubic> cu;
    ShaperStage<shape::SineFold> sf;
    ShaperStage<shape::Overdrive> od;

    template <typename Self, typename F>
    static decltype(auto) with(Self& self, F&& f) {
        switch (self.kind) {
        case kHardClip: return f(self.hc);
        case kTanh: return f(self.th);
        case kCubic: return f(self.cu);
        case kSineFold: return f(self.sf);
        default: return f(self.od);
        }
    }
    template <typename F>
    void all(F&& f) {
        f(hc), f(th), f(cu), f(sf), f(od);
    }

    void set(int k, float drive, float gain) {
        kind = k;
        all([&](auto& s) {
            s.setDrive(drive);
            s.setOutputGain(gain);
        });
    }
    void setOrder(AdaaOrder o) noexcept {
        all([o](auto& s) { s.setOrder(o); });
    }
    AdaaOrder order() const noexcept { return th.order(); }
    /// The group's order cap (StageOrderProtocol), forwarded to every alternative.
    void limitOrder(const OrderCapKey& key, AdaaOrder highest) noexcept {
        all([&key, highest](auto& s) { s.limitOrder(key, highest); });
    }
    int delayHalfSamples() const noexcept { return th.delayHalfSamples(); }
    void prepare(double sr, int maxBlock) noexcept {
        all([&](auto& s) { s.prepare(sr, maxBlock); });
    }
    void reset() noexcept {
        all([](auto& s) { s.reset(); });
    }
    void process(float* d, std::size_t n) noexcept {
        with(*this, [&](auto& s) { s.process(d, n); });
    }
    double smallSignalGain() const noexcept {
        return with(*this, [](const auto& s) { return s.smallSignalGain(); });
    }
    float outputGain() const noexcept {
        return with(*this, [](const auto& s) { return s.outputGain(); });
    }
    double outputPeak(double p) const noexcept {
        return with(*this, [p](const auto& s) { return s.outputPeak(p); });
    }
    double liveHqSwitchLevel() const noexcept {
        return with(*this, [](const auto& s) { return s.liveHqSwitchLevel(); });
    }
};

/// Deterministic uniform in [0, 1): raw std::mt19937 output (fully specified by the standard),
/// not a std:: distribution, so every compiler draws the same chains.
double uniform01(std::mt19937& rng) {
    return static_cast<double>(rng()) * (1.0 / 4294967296.0);
}

template <std::size_t N>
struct AnyChain;
template <>
struct AnyChain<2> {
    using type = NonlinearStage<AnyShaper, AnyShaper>;
};
template <>
struct AnyChain<3> {
    using type = NonlinearStage<AnyShaper, AnyShaper, AnyShaper>;
};
template <>
struct AnyChain<4> {
    using type = NonlinearStage<AnyShaper, AnyShaper, AnyShaper, AnyShaper>;
};

struct RandomChainStats {
    int live = 0, liveHq = 0;
    double worstLive = -400.0, worstLiveHq = -400.0;
};

/// Builds a random chain of N shapers on a 0 dBFS input: each stage gets a random shape and an
/// effective level (peak level reaching it x |drive| x slope) of -6 to +3 dB, and half the stages
/// normalise their output peak to 0.999. mode 1 rescales the first drive so the largest composite
/// small-signal gain sits just under +3 dB, mode 2 just over it, mode 0 leaves the chain as drawn.
/// Then sweeps it at the quality liveQuality() returns and checks -60 dBFS.
template <std::size_t N>
void randomChain(std::mt19937& rng, int index, int mode, RandomChainStats& stats) {
    std::array<AnyShaper, N> spec{};
    std::array<int, N> kinds{};
    std::array<float, N> drives{}, gains{};
    double level = 1.0;
    for (std::size_t i = 0; i < N; ++i) {
        kinds[i] = static_cast<int>(rng() % AnyShaper::kKinds);
        const double effDb = -6.0 + 9.0 * uniform01(rng);
        const double eff = std::pow(10.0, effDb / 20.0);
        drives[i] = static_cast<float>(eff / (level * AnyShaper::kSlopes[kinds[i]]));
        spec[i].set(kinds[i], drives[i], 1.0f);
        gains[i] = 1.0f;
        if (rng() % 2 == 1) gains[i] = static_cast<float>(0.999 / spec[i].outputPeak(level));
        spec[i].set(kinds[i], drives[i], gains[i]);
        level = spec[i].outputPeak(level);
    }
    // Composite small-signal gain reaching each shaper's argument, computed here independently
    // of liveQuality(); it scales linearly with the first drive.
    auto maxComposite = [&] {
        double c = 1.0, m = 0.0;
        for (std::size_t i = 0; i < N; ++i) {
            const double arg = c * std::abs(static_cast<double>(drives[i])) * AnyShaper::kSlopes[kinds[i]];
            m = std::max(m, arg);
            c = arg * std::abs(static_cast<double>(gains[i]));
        }
        return m;
    };
    if (mode != 0) {
        const double target = kLiveHqGainThreshold * (mode == 1 ? 0.999 : 1.001);
        drives[0] = static_cast<float>(static_cast<double>(drives[0]) * target / maxComposite());
    }
    const double composite = maxComposite();

    typename AnyChain<N>::type chain;
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        (chain.template stage<I>().set(kinds[I], drives[I], gains[I]), ...);
    }(std::make_index_sequence<N>{});

    std::string name = "random chain " + std::to_string(index) + ":";
    for (std::size_t i = 0; i < N; ++i) {
        char b[64];
        std::snprintf(b, sizeof b, "%s %s %.4f x%.4f", i ? " ->" : "", AnyShaper::kNames[kinds[i]],
                      static_cast<double>(drives[i]), static_cast<double>(gains[i]));
        name += b;
    }
    const RenderQuality q = chain.liveQuality();
    // The composite rule (D-089 amendment): above +3 dB anywhere in the chain means IIR 8x.
    if (composite > kLiveHqGainThreshold) {
        INFO(name << ", composite " << composite);
        REQUIRE(q == RenderQuality::LiveHq);
    }
    const Settings s = liveSettings(q);
    chain.prepare(kSr, static_cast<int>(kBlock), q);
    const double worst = sweepChain(chain, name.c_str(), s.name, 1.0f, -60.0);
    std::printf("%s (composite %.3f): %s %.1f dBFS\n", name.c_str(), composite, s.name, worst);
    if (q == RenderQuality::Live) {
        ++stats.live;
        stats.worstLive = std::max(stats.worstLive, worst);
    } else {
        ++stats.liveHq;
        stats.worstLiveHq = std::max(stats.worstLiveHq, worst);
    }
}

} // namespace

TEST_CASE("aliasing sweep: chains at the top of the composite rule's Live range", "[aliasing][sweep]") {
    // PR #3 review round 6 (D-089 amendment): chains the composite small-signal gain rule keeps at
    // Live, just under +3 dB, must read below -60 dBFS at IIR 4x; chains it sends to LiveHq below
    // -60 dBFS at IIR 8x.
    auto live4x = [](auto& chain, const char* name) {
        REQUIRE(chain.liveQuality() == RenderQuality::Live);
        chain.prepare(kSr, static_cast<int>(kBlock), RenderQuality::Live);
        const double worst = sweepChain(chain, name, kLive.name, 1.0f, -60.0);
        std::printf("%s: %s %.1f dBFS (kept at Live)\n", name, kLive.name, worst);
        CHECK(worst < -60.0);
    };
    // Deterministic list: composite small-signal gain 1.41 (+2.98 dB) at the last shaper.
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Tanh>> chain;
        chain.stage<0>().setDrive(0.25f);
        chain.stage<1>().setDrive(1.41f);
        live4x(chain, "Overdrive 0.25 -> Tanh 1.41");
    }
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Overdrive>> chain;
        chain.stage<0>().setDrive(0.25f);
        chain.stage<1>().setDrive(0.3525f);
        live4x(chain, "Overdrive 0.25 -> Overdrive 0.3525");
    }
    {
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>, ShaperStage<shape::Tanh>,
                       ShaperStage<shape::Tanh>>
            chain;
        chain.stage<0>().setDrive(1.0897f);
        chain.stage<1>().setDrive(1.0897f);
        chain.stage<2>().setDrive(1.0897f);
        chain.stage<3>().setDrive(1.0897f);
        live4x(chain, "4 x Tanh 1.0897");
    }
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Overdrive>, ShaperStage<shape::Overdrive>,
                       ShaperStage<shape::Overdrive>>
            chain;
        chain.stage<0>().setDrive(0.27243f);
        chain.stage<1>().setDrive(0.27243f);
        chain.stage<2>().setDrive(0.27243f);
        chain.stage<3>().setDrive(0.27243f);
        live4x(chain, "4 x Overdrive 0.27243");
    }
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::SineFold>, ShaperStage<shape::Cubic>,
                       ShaperStage<shape::Tanh>>
            chain;
        chain.stage<0>().setDrive(0.27243f);
        chain.stage<1>().setDrive(1.0897f);
        chain.stage<2>().setDrive(0.72647f);
        chain.stage<3>().setDrive(1.0897f);
        live4x(chain, "Overdrive 0.27243 -> SineFold 1.0897 -> Cubic 0.72647 -> Tanh 1.0897");
    }
    {
        NonlinearStage<ShaperStage<shape::Cubic>, ShaperStage<shape::SineFold>> chain;
        chain.stage<0>().setDrive(0.94f);
        live4x(chain, "Cubic 0.94 -> SineFold 1");
    }
    {
        // The hard clipper passes level 1 without clipping; the tanh after it sees composite 1.41.
        NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Tanh>> chain;
        chain.stage<1>().setDrive(1.41f);
        live4x(chain, "HardClip 1 -> Tanh 1.41");
    }
    {
        NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>> chain;
        chain.stage<0>().setDrive(1.41f);
        live4x(chain, "Tanh 1.41 -> HardClip 1");
    }
    // PR #3 review round 7: the worst Live chains of the reviewer's 1,785-chain probe, with a
    // make-up gain on the last stage that brings the output to full scale. The rule ignores a
    // finite last-stage output gain (no later shaper compares it, D-089); the margin was 0.9 and
    // 1.1 dB (-60.9 and -61.1 dBFS).
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Overdrive>, ShaperStage<shape::Cubic>,
                       ShaperStage<shape::Overdrive>>
            chain;
        chain.stage<0>().setDrive(0.3528f);
        chain.stage<1>().setDrive(0.25f);
        chain.stage<2>().setDrive(0.6667f);
        chain.stage<3>().setDrive(0.25f);
        chain.stage<3>().setOutputGain(2.507f);
        live4x(chain, "Overdrive 0.3528 -> Overdrive 0.25 -> Cubic 0.6667 -> Overdrive 0.25 x2.507");
    }
    {
        NonlinearStage<ShaperStage<shape::Overdrive>, ShaperStage<shape::Overdrive>> chain;
        chain.stage<0>().setDrive(0.3525f);
        chain.stage<1>().setDrive(0.2502f);
        chain.stage<1>().setOutputGain(1.8825f);
        live4x(chain, "Overdrive 0.3525 -> Overdrive 0.2502 x1.8825");
    }

    // Seeded random set over all five shapes: 2 to 4 stages, levels -6 to +3 dB; a quarter
    // rescaled just under the composite boundary and a quarter just over it.
    std::mt19937 rng(20261204u);
    RandomChainStats stats;
    constexpr int kChains = 48;
    for (int i = 0; i < kChains; ++i) {
        const int mode = i % 4 == 0 ? 1 : i % 4 == 2 ? 2 : 0;
        switch (2 + static_cast<int>(rng() % 3)) {
        case 2: randomChain<2>(rng, i, mode, stats); break;
        case 3: randomChain<3>(rng, i, mode, stats); break;
        default: randomChain<4>(rng, i, mode, stats); break;
        }
    }
    std::printf("random chains: %d at Live (worst %.1f dBFS at IIR 4x), %d at LiveHq (worst %.1f dBFS at IIR 8x)\n",
                stats.live, stats.worstLive, stats.liveHq, stats.worstLiveHq);
    CHECK(stats.live + stats.liveHq == kChains);
    CHECK(stats.live >= kChains / 4); // the gate must exercise the Live range, not only LiveHq
    CHECK(stats.worstLive < -60.0);
    CHECK(stats.worstLiveHq < -60.0);
}

TEST_CASE("aliasing harness detects a naive clipper and passes an ADAA2 + 4x clipper", "[aliasing][sweep]") {
    // Harness sanity: a hard clipper at +12 dB drive with neither oversampling nor ADAA aliases badly.
    const Settings naive{"naive 1x", 1, OversamplingFilter::ReferenceFir, AdaaOrder::None};
    const double naiveWorst = sweep<shape::HardClip>("HardClip", naive, 4.0f);
    CHECK(naiveWorst > -40.0);
    // ADAA2 + FIR 4x soft clipper at 0 dBFS (reference mode). At +12 dB drive 4x reaches only
    // -66 dBFS on the hard clipper, which is why the reference renderer runs at 8x (D-017).
    const Settings ref4x{"reference FIR 4x + ADAA2", 4, OversamplingFilter::ReferenceFir, AdaaOrder::Second};
    const double adaaWorst = sweep<shape::Tanh>("Tanh", ref4x, 1.0f, -80.0);
    CHECK(adaaWorst < -80.0);
}

TEST_CASE("ADAA1 improves the live sweep over the naive shaper", "[aliasing][sweep][adaa1]") {
    // P1-DSP-011, read per D-088 (approved by Joan, 2026-12-03): "ADAA1 aliasing at 1 to 20 kHz
    // 0 dBFS sweep is at least 20 dB below non-ADAA output". Same NonlinearStage and D-017 sweep,
    // drive 4 (+12 dB), the live default IIR 4x, AdaaOrder::First against AdaaOrder::None, worst
    // tone against worst tone. Gated for HardClip, Tanh, Cubic and Overdrive. Not at IIR 8x: there
    // the naive tanh below about 11 kHz already sits at the IIR 8x decimator leakage floor
    // (harmonics above 24 kHz through the 80 dB stage), so worst against worst measures the
    // filter, not ADAA1. Printed only: the sine fold, IIR 8x and the base rate.
    const Settings iir8None{"live IIR 8x, no ADAA", 8, OversamplingFilter::LiveIir, AdaaOrder::None};
    const Settings iir8First{"live IIR 8x + ADAA1", 8, OversamplingFilter::LiveIir, AdaaOrder::First};
    const Settings iir4None{"live IIR 4x, no ADAA", 4, OversamplingFilter::LiveIir, AdaaOrder::None};
    const Settings iir4First{"live IIR 4x + ADAA1", 4, OversamplingFilter::LiveIir, AdaaOrder::First};
    const Settings baseNone{"base rate, no ADAA", 1, OversamplingFilter::LiveIir, AdaaOrder::None};
    const Settings baseFirst{"base rate + ADAA1", 1, OversamplingFilter::LiveIir, AdaaOrder::First};
    constexpr float kDrive = 4.0f;

    auto improvement = [&](auto shaper, const char* name, const Settings& off, const Settings& on) {
        using Fn = decltype(shaper);
        std::vector<double> offTones, onTones;
        const double worstOff = sweep<Fn>(name, off, kDrive, HUGE_VAL, &offTones);
        const double worstOn = sweep<Fn>(name, on, kDrive, HUGE_VAL, &onTones);
        const auto bins = km::test::sweepBins(kSr, kFrame);
        std::printf("%s, %s against %s, drive %.0f: worst %.1f dBFS -> %.1f dBFS, improvement %.1f dB\n", name,
                    on.name, off.name, static_cast<double>(kDrive), worstOff, worstOn, worstOff - worstOn);
        for (std::size_t i = 0; i < onTones.size() && i < bins.size(); ++i)
            std::printf("    %8.1f Hz: %7.1f -> %7.1f dBFS (margin %5.1f dB)\n",
                        static_cast<double>(bins[i]) * kSr / static_cast<double>(kFrame), offTones[i], onTones[i],
                        offTones[i] - onTones[i]);
        return worstOff - worstOn;
    };

    // Gate (IIR 4x, D-088).
    const double hard = improvement(shape::HardClip{}, "HardClip", iir4None, iir4First);
    const double th = improvement(shape::Tanh{}, "Tanh", iir4None, iir4First);
    const double cubic = improvement(shape::Cubic{}, "Cubic", iir4None, iir4First);
    const double od = improvement(shape::Overdrive{}, "Overdrive", iir4None, iir4First);
    INFO("ADAA1 improvement at IIR 4x, drive 4: HardClip " << hard << " dB, Tanh " << th << " dB, Cubic " << cubic
                                                          << " dB, Overdrive " << od << " dB");
    CHECK(hard >= 20.0);
    CHECK(th >= 20.0);
    CHECK(cubic >= 20.0);
    CHECK(od >= 20.0);

    // Printed only (D-088): the sine fold at IIR 4x, and every shaper at IIR 8x and at the base rate.
    (void)improvement(shape::SineFold{}, "SineFold", iir4None, iir4First);
    for (const auto* pair : {&iir8None, &baseNone}) {
        const Settings& on = pair == &iir8None ? iir8First : baseFirst;
        (void)improvement(shape::HardClip{}, "HardClip", *pair, on);
        (void)improvement(shape::Tanh{}, "Tanh", *pair, on);
        (void)improvement(shape::Cubic{}, "Cubic", *pair, on);
        (void)improvement(shape::Overdrive{}, "Overdrive", *pair, on);
        (void)improvement(shape::SineFold{}, "SineFold", *pair, on);
    }
}

TEST_CASE("ADAA2 improves the reference sweep over ADAA1", "[aliasing][sweep][adaa2]") {
    // Feature P1-DSP-013: at least 6 dB better for the clipping shapers, measured at +12 dB drive
    // with the reference oversampler (at unity drive both are near the numerical floor).
    const Settings refAdaa1{"reference FIR 8x + ADAA1", 8, OversamplingFilter::ReferenceFir, AdaaOrder::First};
    auto improvement = [&](auto shaper, const char* name) {
        using Fn = decltype(shaper);
        const double a1 = sweep<Fn>(name, refAdaa1, 4.0f);
        const double a2 = sweep<Fn>(name, kReference, 4.0f);
        INFO(name << ": ADAA1 " << a1 << " dBFS, ADAA2 " << a2 << " dBFS");
        std::printf("%s, reference FIR 8x, drive 4: ADAA1 %.1f dBFS, ADAA2 %.1f dBFS, improvement %.1f dB\n", name, a1,
                    a2, a1 - a2);
        return a1 - a2;
    };
    CHECK(improvement(shape::HardClip{}, "HardClip") >= 6.0);
    CHECK(improvement(shape::Tanh{}, "Tanh") >= 6.0);
    CHECK(improvement(shape::Cubic{}, "Cubic") >= 6.0);
    CHECK(improvement(shape::Overdrive{}, "Overdrive") >= 6.0);
    // The sine fold is band-limited enough that both orders sit at the filter floor (about
    // -109 dBFS): ADAA2 must not be worse and both must stay far below the gate.
    const double f1 = sweep<shape::SineFold>("SineFold", refAdaa1, 4.0f);
    const double f2 = sweep<shape::SineFold>("SineFold", kReference, 4.0f);
    INFO("SineFold: ADAA1 " << f1 << " dBFS, ADAA2 " << f2 << " dBFS");
    CHECK(f2 <= f1 + 1.0);
    CHECK(f2 < -100.0);
}

namespace {

/// Highest drive the D-089 rule keeps at Live for one shaper Fn: just below its own switch level
/// (the same search as the live gate above).
template <typename Fn>
float topOfLiveDrive() {
    float d = std::nextafter(static_cast<float>(Fn::kLiveHqSwitchLevel / Fn::kSmallSignalGain), 0.0f);
    for (int step = 0; step < 64 && liveQualityFor<Fn>(d) != RenderQuality::Live; ++step) d = std::nextafter(d, 0.0f);
    return d;
}

} // namespace

TEST_CASE("aliasing sweep: eco quality is printed and ratcheted", "[aliasing][sweep][eco]") {
    // D-151: eco (IIR 2x + ADAA1) is the user's explicit CPU-for-quality trade (BRIEF: default 4x,
    // eco 2x, HQ 8x) and sits outside the -60 dBFS live gate, which covers the modes the live
    // policy selects (Live, LiveHq; liveQuality() never returns Eco). It is not ungated: every base
    // shaper runs the D-017 sweep at the drives the live gate uses (unity, drive 4, and the top of
    // its 4x range), and each worst tone is ratcheted at the value measured when D-151 was taken
    // plus at most 0.5 dB, so eco cannot get worse. Tighten a bound when eco improves.
    const Settings eco{"eco IIR 2x + ADAA1", 2, OversamplingFilter::LiveIir, AdaaOrder::First};
    const QualitySettings q = qualitySettings(RenderQuality::Eco);
    REQUIRE(q.factor == eco.factor);
    REQUIRE(q.filter == eco.filter);
    REQUIRE(q.order == eco.order);

    struct Bounds {
        double unity, driven, top; // worst-tone ratchets in dBFS
    };
    auto ratchet = [&](auto shaper, const char* name, Bounds b) {
        using Fn = decltype(shaper);
        const float top = topOfLiveDrive<Fn>();
        REQUIRE(liveQualityFor<Fn>(top) == RenderQuality::Live);
        const double unity = sweep<Fn>(name, eco, 1.0f);
        const double driven = sweep<Fn>(name, eco, 4.0f);
        const double atTop = sweep<Fn>(name, eco, top);
        std::printf("%s, %s: drive 1 %.3f dBFS (ratchet %.1f), drive 4 %.3f (ratchet %.1f), drive %.6f %.3f "
                    "(ratchet %.1f)\n",
                    name, eco.name, unity, b.unity, driven, b.driven, static_cast<double>(top), atTop, b.top);
        INFO(name << ", " << eco.name << ": drive 1 " << unity << ", drive 4 " << driven << ", top of 4x range "
                  << atTop << " dBFS");
        CHECK(unity < b.unity);
        CHECK(driven < b.driven);
        CHECK(atTop < b.top);
    };
    // Measured (D-151, identical on clang and MSVC), drive 1 / drive 4 / top of the 4x range, worst tone in dBFS:
    // HardClip -144.507 / -30.359 / -144.690 (drive just under 1: no clipping)
    // Tanh     -61.181 / -32.568 / -50.411
    // Cubic    -93.792 / -28.404 / -95.358
    // SineFold -80.278 / -25.820 / -65.650
    // Overdrive -35.616 / -27.202 / -48.814
    // Each bound is that value plus 0.5 dB, rounded down to 0.1 dB.
    ratchet(shape::HardClip{}, "HardClip", {-144.1, -29.9, -144.2});
    ratchet(shape::Tanh{}, "Tanh", {-60.7, -32.1, -50.0});
    ratchet(shape::Cubic{}, "Cubic", {-93.3, -28.0, -94.9});
    ratchet(shape::SineFold{}, "SineFold", {-79.8, -25.4, -65.2});
    ratchet(shape::Overdrive{}, "Overdrive", {-35.2, -26.8, -48.4});
}
