// LiveFormant, the zero-latency approximation with tracked moving resonances
// (P3-DSP-013, docs/contracts/P3-DSP-013.md, D-503 to D-507). Its target is the
// FormantShifter output (P3-DSP-012). Signals, the band-envelope distance and
// the block helpers are in tests/FormantFixtures.h. The thresholds below are
// frozen (rule 8).
//
// Rows that a pass-through meets by itself also require that the block really
// processed the signal.

#include "BenchGate.h"
#include "FormantFixtures.h"
#include "ThreadCpuTime.h"
#include "dsp/FormantShifter.h"
#include "dsp/LiveFormant.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

using namespace km::test;
using namespace km::test::formant;
using km::dsp::FormantShifter;
using km::dsp::LiveFormant;

namespace {

// Frozen spectral-envelope tolerance (D-503, D-505): changing it or the metric
// is a rule 8 violation.
constexpr double kFrozenEnvelopeDistanceDb = 4.0;
constexpr double kDryDistanceAtLeastDb = 2.0; // dry against the reference at +3 st
constexpr int kAdversarialCloserAtLeast = 20; // of 26 cells (D-507)
constexpr double kAdversarialHarmDb = 2.0;
constexpr double kP99BudgetUs = 26.67, kWorstBudgetUs = 53.3;
constexpr double kTrackerToleranceSt = 2.0;
constexpr float kPeakGain = 4.0f, kPeakGainExtreme = 8.0f;
constexpr float kSilentBelow = 1e-8f;
constexpr double kDcError = 1e-3, kDcDrift = 1e-4;
constexpr float kClickRatio = 1.5f, kConvergeError = 1e-3f;
constexpr double kConvergeSeconds = 0.5;
constexpr double kSameEnvelopeDb = 0.5;
constexpr double kLoneLineDb = -2.5; // -3.8 to -6.5 measured, -1.4 to +1.3 without the RMS bound

constexpr double kSr = 48000.0;
constexpr double kRates[] = {44100.0, 48000.0, 96000.0, 192000.0};

std::unique_ptr<LiveFormant> make(double sr, float shift, float mix = 1.0f, int maxBlock = 128) {
    return makeBlock<LiveFormant>(sr, shift, mix, maxBlock);
}

std::vector<float> live(double sr, float shift, const std::vector<float>& x, float mix = 1.0f) {
    auto f = make(sr, shift, mix);
    return processChunked(*f, x, 128);
}

bool processed(const std::vector<float>& x, const std::vector<float>& y) { return changeDb(x, y) > kProcessedChangeDb; }

/// Non-vacuity guard: any working shifter changes a vowel a lot. Flat noise and a kick have no
/// formants to track and may come out nearly unchanged, so the guard never uses them.
bool processesVowel(double sr, float shift) {
    const auto x = a110(sr, samples(0.3, sr)).render();
    return processed(x, live(sr, shift, x));
}

/// The reference shifter's output with its latency removed.
std::vector<float> reference(const std::vector<float>& x, double sr, float shift) {
    auto f = makeBlock<FormantShifter>(sr, shift);
    const auto latency = static_cast<std::size_t>(std::max(0, f->latency()));
    auto y = x;
    y.resize(x.size() + latency, 0.0f);
    y = processChunked(*f, std::move(y), 512);
    return {y.begin() + static_cast<std::ptrdiff_t>(latency), y.end()};
}

struct Signal {
    std::string name;
    Fixture fixture;
};

/// The five frozen signals of the contract, 2 s at 48 kHz.
std::vector<Signal> frozenSignals() {
    const std::size_t n = samples(2.0, kSr);
    return {{"a_110", a110(kSr, n)},
            {"i_150", i150(kSr, n)},
            {"punch_55", punch55(kSr, n)},
            {"pulse_80", pulse80(kSr, n)},
            {"noise_900_2400", noise900x2400(kSr, n)}};
}

/// Determinism signal: kicks and a vowel saw, with shift and mix changes at
/// fixed samples.
struct Automated {
    std::vector<float> x;
    std::vector<Change> changes;
};

Automated automated(double sr) {
    const std::size_t n = samples(0.6, sr);
    Automated a{kickLoop(sr, n), {}};
    const auto saw = a110(sr, n).render();
    for (std::size_t i = 0; i < n; ++i) a.x[i] = 0.5f * a.x[i] + 0.5f * saw[i];
    a.changes = {{samples(0.21, sr) + 37, -7.0f, 1.0f}, {samples(0.40, sr) + 1, -7.0f, 0.5f}, {samples(0.50, sr), 12.0f, 0.5f}};
    return a;
}

/// p99 and maximum of the thread CPU time of 4000 blocks of 128 samples, in
/// microseconds.
struct Timing {
    double p99, worst;
};

Timing timeBlocks(const std::vector<float>& x, bool shiftEveryBlock) {
    constexpr std::size_t kBlocks = 4000, kBlock = 128;
    Timing best{1e30, 1e30};
    std::vector<double> us(kBlocks);
    std::vector<float> buffer(kBlock);
    for (int rep = 0; rep < 5; ++rep) {
        auto f = make(kSr, 3.0f);
        for (std::size_t b = 0; b < kBlocks; ++b) {
            const std::size_t from = (b * kBlock) % (x.size() - kBlock);
            std::copy(x.begin() + static_cast<std::ptrdiff_t>(from), x.begin() + static_cast<std::ptrdiff_t>(from + kBlock),
                      buffer.begin());
            const double t0 = km::bench::threadCpuMs();
            if (shiftEveryBlock) f->setShift(b % 2 == 0 ? 3.0f : -4.0f);
            f->process(buffer.data(), kBlock);
            us[b] = (km::bench::threadCpuMs() - t0) * 1e3;
        }
        std::sort(us.begin(), us.end());
        best.p99 = std::min(best.p99, us[kBlocks * 99 / 100 - 1]);
        best.worst = std::min(best.worst, us.back());
    }
    return best;
}

} // namespace

// ---- metric self-check (independent of the blocks under test) ----

TEST_CASE("Formant fixtures: the band-envelope distance", "[formant][live]") {
    for (const auto& s : frozenSignals()) {
        const auto x = s.fixture.render();
        auto quiet = x;
        for (float& v : quiet) v *= 0.1f;
        const double self = bandEnvelopeDistanceDb(x, x, kSr), scaled = bandEnvelopeDistanceDb(quiet, x, kSr);
        // The ideal shifter for a fixture (same source, bells moved) stands in for
        // the reference, so this case does not depend on either block.
        const auto ideal = s.fixture.render(3.0);
        const double dry = bandEnvelopeDistanceDb(x, ideal, kSr);
        INFO(s.name << ": self " << self << " dB, x0.1 " << scaled << " dB, dry against the ideal +3 st " << dry << " dB");
        CHECK(self == 0.0);
        CHECK(scaled <= 1e-6);
        CHECK(dry >= kDryDistanceAtLeastDb);
    }
}

// ---- the frozen gate ----

TEST_CASE("LiveFormant: envelope distance to the reference below the frozen "
          "tolerance",
          "[formant][live]") {
    for (const auto& s : frozenSignals()) {
        const auto x = s.fixture.render();
        for (const float st : {3.0f, -4.0f}) {
            const auto ref = reference(x, kSr, st);
            const auto y = live(kSr, st, x);
            REQUIRE(allFinite(y));
            const double got = bandEnvelopeDistanceDb(y, ref, kSr), dry = bandEnvelopeDistanceDb(x, ref, kSr);
            INFO(s.name << " shift " << st << ": live " << got << " dB, dry " << dry << " dB");
            CHECK(got < kFrozenEnvelopeDistanceDb);
            CHECK(got < dry);
            if (st == 3.0f) CHECK(dry >= kDryDistanceAtLeastDb); // the gate is not trivially met
        }
    }
}

TEST_CASE("LiveFormant: larger shifts and a kick stay closer to the reference "
          "than dry",
          "[formant][live]") {
    auto signals = std::vector<std::pair<std::string, std::vector<float>>>{};
    for (const auto& s : frozenSignals()) signals.emplace_back(s.name, s.fixture.render());
    // Retriggered every 0.4 s: a single burst would leave only its 50 Hz tail
    // after 0.25 s.
    signals.emplace_back("kick_like", kickLoop(kSr, samples(2.0, kSr)));

    int cells = 0, closer = 0;
    for (const auto& [name, x] : signals) {
        std::vector<float> shifts{-12.0f, -7.0f, 7.0f, 12.0f};
        if (name == "kick_like") shifts.insert(shifts.end(), {3.0f, -4.0f});
        for (const float st : shifts) {
            const auto ref = reference(x, kSr, st);
            const auto y = live(kSr, st, x);
            REQUIRE(allFinite(y));
            const double got = bandEnvelopeDistanceDb(y, ref, kSr), dry = bandEnvelopeDistanceDb(x, ref, kSr);
            INFO(name << " shift " << st << ": live " << got << " dB, dry " << dry << " dB");
            CHECK(got <= dry + kAdversarialHarmDb);
            ++cells;
            if (got < dry) ++closer;
        }
    }
    REQUIRE(cells == 26);
    INFO(closer << " of " << cells << " cells closer than dry");
    CHECK(closer >= kAdversarialCloserAtLeast);
}

// ---- budget ----

TEST_CASE("LiveFormant: p99 per 128-sample block under 1% of a core", "[formant][live][perf]") {
    const auto vowelSaw = a110(kSr, samples(2.0, kSr)).render();
    const auto kicks = kickLoop(kSr, samples(2.0, kSr));
    CHECK(processed(vowelSaw, live(kSr, 3.0f, vowelSaw)));
#if defined(NDEBUG)
    const bool hardGate = allocCounterActive(); // sanitizer builds run several times slower
#else
    const bool hardGate = false;
#endif
    // The raw worst block holds whatever the scheduler did, so it gates only on the reference machine;
    // KM_BENCH_REPORT_ONLY=1 marks the others, as for km_bench (D-140, D-509). p99 gates everywhere,
    // and so does the worst block without interruptions, in "no block index costs more than 1%".
    const bool gateRawWorst = hardGate && !km::bench::reportOnly(envValue("KM_BENCH_REPORT_ONLY").c_str());
    struct Mode {
        const char* name;
        const std::vector<float>* x;
        bool shiftEveryBlock;
    };
    for (const Mode m : {Mode{"steady a_110", &vowelSaw, false}, Mode{"kick retriggered", &kicks, false},
                         Mode{"shift every block", &vowelSaw, true}}) {
        const Timing t = timeBlocks(*m.x, m.shiftEveryBlock);
        INFO(m.name << ": p99 " << t.p99 << " us, worst " << t.worst << " us");
        if (hardGate) {
            CHECK(t.p99 < kP99BudgetUs);
            if (gateRawWorst) CHECK(t.worst <= kWorstBudgetUs);
            else
                WARN("not the reference machine, report only: " << m.name << " raw worst block " << t.worst << " us (limit "
                                                                << kWorstBudgetUs << " us)");
        } else {
            WARN("debug or instrumented build, report only: " << m.name << " p99 " << t.p99 << " us, worst " << t.worst
                                                              << " us");
        }
    }
}

// ---- latency, bypass, determinism ----

TEST_CASE("LiveFormant: zero latency, mix 0 and settled shift 0 leave the "
          "input untouched",
          "[formant][live]") {
    for (const double sr : kRates) {
        INFO("sr " << sr);
        CHECK(make(sr, 0.0f)->latency() == 0);
        CHECK(make(sr, 7.0f)->latency() == 0);
        auto x = noise(samples(0.6, sr), 0.7f, 21u);
        for (std::size_t i = 5; i < x.size(); i += 97) x[i] = -0.0f;
        for (std::size_t i = 11; i < x.size(); i += 1009) x[i] = 1e-41f;
        struct Setting {
            float shift, mix;
        };
        for (const Setting s : {Setting{7.0f, 0.0f}, Setting{0.0f, 1.0f}, Setting{0.0f, 0.5f}, Setting{-0.0f, 1.0f}}) {
            for (const std::vector<std::size_t>& blocks : {std::vector<std::size_t>{64}, {1, 511, 2000}}) {
                auto f = make(sr, s.shift, s.mix);
                const auto y = runAutomated(*f, x, blocks);
                INFO("shift " << s.shift << " mix " << s.mix << " block " << blocks.front());
                CHECK(firstBitDifference(y, x) == -1);
            }
        }
        const auto v = a110(sr, samples(0.6, sr)).render();
        for (const Change back : {Change{samples(0.2, sr), 0.0f, 1.0f}, Change{samples(0.2, sr), 7.0f, 0.0f}}) {
            auto f = make(sr, 7.0f);
            const auto y = runAutomated(*f, v, {64}, {back});
            const auto from = static_cast<std::ptrdiff_t>(back.at + samples(0.25, sr));
            INFO("back to shift " << back.shift << " mix " << back.mix);
            CHECK(firstBitDifference({y.begin() + from, y.end()}, {v.begin() + from, v.end()}) == -1);
            const std::vector<float> head(y.begin(), y.begin() + static_cast<std::ptrdiff_t>(back.at));
            CHECK(processed(v, head));
        }
    }
}

TEST_CASE("LiveFormant: bit-identical across instances, reset and block sizes", "[formant][live]") {
    for (const double sr : kRates) {
        INFO("sr " << sr);
        const auto a = automated(sr);
        auto first = make(sr, 5.0f);
        const auto ref = runAutomated(*first, a.x, {128}, a.changes);
        CHECK(processed(a.x, ref));
        auto second = make(sr, 5.0f);
        CHECK(firstBitDifference(ref, runAutomated(*second, a.x, {128}, a.changes)) == -1);
        first->setShift(5.0f);
        first->setMix(1.0f);
        first->reset();
        CHECK(firstBitDifference(ref, runAutomated(*first, a.x, {128}, a.changes)) == -1);
        for (const std::vector<std::size_t>& blocks :
             {std::vector<std::size_t>{1}, {17}, {64}, {1031}, {1, 0, 63, 511, 512, 513, 2048, 7}}) {
            auto f = make(sr, 5.0f);
            INFO("block " << blocks.front() << " (" << blocks.size() << " sizes)");
            CHECK(firstBitDifference(ref, runAutomated(*f, a.x, blocks, a.changes)) == -1);
        }
    }
}

TEST_CASE("LiveFormant: output does not depend on heap contents", "[formant][live]") {
    if (!heapFillActive())
        WARN("heap fill is compiled out in this build (sanitizer): only the repeat "
             "run is checked");
    for (const double sr : {48000.0, 192000.0}) {
        const auto a = automated(sr);
        auto clean = make(sr, 5.0f);
        const auto ref = runAutomated(*clean, a.x, {64}, a.changes);
        CHECK(processed(a.x, ref));
        for (const std::uint8_t byte : {std::uint8_t{0xFF}, std::uint8_t{0x5A}}) {
            std::vector<float> y;
            {
                const HeapFillScope fill(byte);
                auto f = make(sr, 5.0f);
                y = runAutomated(*f, a.x, {64}, a.changes);
            }
            INFO("sr " << sr << " fill " << static_cast<int>(byte));
            CHECK(firstBitDifference(ref, y) == -1);
        }
    }
}

// ---- tracker ----

TEST_CASE("LiveFormant: tracked formants describe the input", "[formant][live]") {
    struct Want {
        const char* name;
        Fixture fixture;
        double f1, f2;
    };
    const std::size_t n = samples(1.0, kSr);
    for (const Want& w :
         {Want{"a_110", a110(kSr, n), 700.0, 1220.0}, Want{"noise_900_2400", noise900x2400(kSr, n), 900.0, 2400.0}}) {
        const auto x = w.fixture.render();
        auto f = make(kSr, 3.0f);
        std::size_t done = 0;
        for (const double seconds : {0.3, 0.6, 1.0}) {
            auto part = std::vector<float>(x.begin() + static_cast<std::ptrdiff_t>(done),
                                           x.begin() + static_cast<std::ptrdiff_t>(samples(seconds, kSr)));
            done = samples(seconds, kSr);
            (void)processChunked(*f, std::move(part), 128);
            const int count = f->formantCount();
            INFO(w.name << " after " << seconds << " s: " << count << " formants " << f->formantHz(0) << ", " << f->formantHz(1)
                        << ", " << f->formantHz(2));
            REQUIRE(count >= 2);
            REQUIRE(count <= 3);
            bool found1 = false, found2 = false;
            for (int i = 0; i < count; ++i) {
                const double hz = f->formantHz(i);
                REQUIRE(hz > 0.0);
                if (i > 0) CHECK(f->formantHz(i) > f->formantHz(i - 1));
                found1 = found1 || std::abs(semitonesBetween(hz, w.f1)) <= kTrackerToleranceSt;
                found2 = found2 || std::abs(semitonesBetween(hz, w.f2)) <= kTrackerToleranceSt;
            }
            CHECK(found1);
            CHECK(found2);
            CHECK(f->formantHz(-1) == 0.0f);
            CHECK(f->formantHz(3) == 0.0f);
            if (count == 2) CHECK(f->formantHz(2) == 0.0f);
        }
    }
    auto silent = make(kSr, 3.0f);
    CHECK(silent->formantCount() == 0);
    (void)processChunked(*silent, std::vector<float>(samples(0.5, kSr), 0.0f), 128);
    CHECK(silent->formantCount() == 0);
    CHECK(silent->formantHz(-1) == 0.0f);
    CHECK(silent->formantHz(0) == 0.0f);
    CHECK(silent->formantHz(3) == 0.0f);
}

// ---- time behaviour ----

TEST_CASE("LiveFormant: kick-like input stays finite and bounded", "[formant][live]") {
    for (const double sr : kRates) {
        const auto x = kickAt(sr, samples(kKickBurstSeconds + 0.25, sr));
        const float in = peakAbs(x);
        for (const float st : {-24.0f, -12.0f, -3.0f, 3.0f, 7.0f, 12.0f, 24.0f}) {
            const auto y = live(sr, st, x);
            INFO("sr " << sr << " shift " << st << ": peak " << peakAbs(y) << " for input " << in);
            REQUIRE(allFinite(y));
            CHECK(peakAbs(y) <= (std::abs(st) <= 12.0f ? kPeakGain : kPeakGainExtreme) * in);
            CHECK(processesVowel(sr, st));
        }
    }
}

TEST_CASE("LiveFormant: 60 dB level steps stay bounded", "[formant][live]") {
    const std::size_t segment = samples(0.25, kSr);
    const auto x = levelSteps(a110(kSr, 8 * segment).render(), segment);
    const float loud = peakIn(x, segment, 2 * segment), quiet = peakIn(x, 2 * segment, 3 * segment);
    // The contract names no shift. Downward shifts stop at -7 st (see
    // test_formant_shifter.cpp).
    for (const float st : {-7.0f, 3.0f, 12.0f}) {
        const auto y = live(kSr, st, x);
        INFO("shift " << st);
        REQUIRE(allFinite(y));
        CHECK(peakAbs(y) <= kPeakGain * loud);
        for (std::size_t k = 2; k < 8; k += 2) {
            const float after = peakIn(y, k * segment + samples(0.05, kSr), (k + 1) * segment);
            INFO("step down at segment " << k << ": " << after << " for quiet input " << quiet);
            CHECK(after <= kPeakGain * quiet);
        }
        CHECK(processed(x, y));
    }
}

namespace {

void tenSecondTail(double sr) {
    const std::size_t head = samples(1.0, sr);
    for (const bool kick : {false, true}) {
        auto x = kick ? kickAt(sr, head) : a110(sr, head).render();
        x.resize(head + samples(10.0, sr), 0.0f);
        const CallerDenormalsOn on;
        const auto y = live(sr, 12.0f, x);
        INFO("sr " << sr << (kick ? " kick_like" : " a_110"));
        CHECK(allFinite(y));
        CHECK_FALSE(anySubnormal(y));
        CHECK(peakIn(y, y.size() - 4800, y.size()) < kSilentBelow);
        if (!kick) CHECK(processed(x, y));
    }
}

} // namespace

TEST_CASE("LiveFormant: 10 s tail, no subnormals, ends silent", "[formant][live]") { tenSecondTail(48000.0); }

TEST_CASE("LiveFormant: 10 s tail at 96 and 192 kHz, no subnormals, ends silent", "[formant][live][slow]") {
    tenSecondTail(96000.0);
    tenSecondTail(192000.0);
}

TEST_CASE("LiveFormant: unity gain at DC, no drift over 10 s", "[formant][live]") {
    const std::size_t n = samples(10.0, kSr), second = samples(1.0, kSr);
    const std::vector<float> flat(n, 0.5f);
    auto mixed = noise900x2400(kSr, n).render();
    for (float& v : mixed) v += 0.5f;
    for (const float st : {-12.0f, 3.0f, 12.0f}) {
        const auto y = live(kSr, st, flat);
        INFO("shift " << st);
        CHECK(allFinite(y));
        std::vector<double> means;
        for (std::size_t s = 2; s < 10; ++s) {
            double m = 0.0;
            for (std::size_t i = s * second; i < (s + 1) * second; ++i) m += y[i];
            means.push_back(m / static_cast<double>(second));
        }
        const auto [lo, hi] = std::minmax_element(means.begin(), means.end());
        INFO("last second mean " << means.back() << ", one-second means from " << *lo << " to " << *hi);
        CHECK(std::abs(means.back() - 0.5) <= kDcError);
        CHECK(*hi - *lo <= kDcDrift);

        const auto z = live(kSr, st, mixed);
        CHECK(allFinite(z));
        CHECK(peakAbs(z) <= kPeakGain * peakAbs(mixed));
        CHECK(processed(mixed, z));
    }
}

// ---- parameters and input ----

TEST_CASE("LiveFormant: shift and mix steps do not click", "[formant][live]") {
    const auto x = softA55(kSr, samples(1.3, kSr)).render();
    struct Step {
        Change from, to;
    };
    for (const Step s : {Step{{0, 0.0f, 1.0f}, {0, 7.0f, 1.0f}}, Step{{0, 7.0f, 1.0f}, {0, -12.0f, 1.0f}},
                         Step{{0, 7.0f, 0.0f}, {0, 7.0f, 1.0f}}, Step{{0, 7.0f, 1.0f}, {0, 7.0f, 0.0f}},
                         Step{{0, 7.0f, 1.0f}, {0, 0.0f, 1.0f}}}) {
        const auto g = glide<LiveFormant>(kSr, x, s.from, s.to, kConvergeSeconds);
        INFO("shift " << s.from.shift << " to " << s.to.shift << ", mix " << s.from.mix << " to " << s.to.mix << ": step "
                      << g.step << " settled " << g.settled << " error " << g.error << " change " << g.change);
        REQUIRE(g.change > 0.01f);
        CHECK(g.step <= kClickRatio * g.settled);
        CHECK(g.error <= kConvergeError);
    }
}

TEST_CASE("LiveFormant: non-finite and out-of-range parameters", "[formant][live]") {
    const auto x = a110(kSr, samples(0.3, kSr)).render();
    const auto output = [&](float shift, float mix) { return live(kSr, shift, x, mix); };
    const auto ref = output(3.0f, 0.8f);
    auto bad = make(kSr, 3.0f, 0.8f);
    for (const float v : {kNaN, kInf, -kInf}) {
        bad->setShift(v);
        bad->setMix(v);
    }
    bad->reset();
    auto y = x;
    for (std::size_t i = 0; i < y.size(); i += 128) {
        for (const float v : {kNaN, kInf, -kInf}) {
            bad->setShift(v);
            bad->setMix(v);
        }
        bad->process(y.data() + i, std::min<std::size_t>(128, y.size() - i));
    }
    CHECK(firstBitDifference(ref, y) == -1);
    CHECK(firstBitDifference(output(100.0f, 1.0f), output(24.0f, 1.0f)) == -1);
    CHECK(firstBitDifference(output(-100.0f, 1.0f), output(-24.0f, 1.0f)) == -1);
    CHECK(firstBitDifference(output(3.0f, 7.0f), output(3.0f, 1.0f)) == -1);
    CHECK(firstBitDifference(output(3.0f, -2.0f), output(3.0f, 0.0f)) == -1);
    CHECK(processed(x, output(24.0f, 1.0f)));
}

TEST_CASE("LiveFormant: non-finite and extreme input does not latch", "[formant][live]") {
    const auto poisoned = poisonedNoise(8192);
    auto zeroed = poisoned;
    for (const std::size_t i : {std::size_t{100}, std::size_t{200}, std::size_t{300}}) zeroed[i] = 0.0f;
    for (const float mix : {1.0f, 0.5f}) {
        const auto a = live(kSr, 3.0f, poisoned, mix);
        const auto b = live(kSr, 3.0f, zeroed, mix);
        INFO("mix " << mix);
        CHECK(allFinite(a));
        CHECK(firstBitDifference(a, b) == -1);
        CHECK(processesVowel(kSr, 3.0f));
    }
    for (const float amplitude : {1e6f, 1e-30f, 1e-40f}) {
        const auto x = noise(8192, amplitude, 31u);
        for (const float st : {-12.0f, 3.0f}) {
            const auto y = live(kSr, st, x);
            INFO("amplitude " << amplitude << " shift " << st << ": peak " << peakAbs(y));
            CHECK(allFinite(y));
            if (amplitude > 1.0f)
                CHECK(peakAbs(y) <= 4e6f);
            else
                CHECK_FALSE(anySubnormal(y));
        }
    }
}

TEST_CASE("LiveFormant: no allocation after prepare", "[formant][live][rt]") {
    if (!allocCounterActive()) SKIP("the allocation counter is compiled out (sanitizer build)");
    constexpr int kMaxBlock = 128;
    const auto x = a110(kSr, 4 * kMaxBlock).render();
    auto f = make(kSr, 3.0f, 1.0f, kMaxBlock);
    auto buffer = x;
    int count = 0;
    float hz = 0.0f;
    const long before = audioThreadAllocations();
    {
        const AudioThreadScope audio;
        f->reset();
        for (int pass = 0; pass < 24; ++pass) {
            f->setShift(pass % 3 == 0 ? 0.0f : static_cast<float>(pass % 9 - 4) * 6.0f);
            f->setMix(pass % 4 == 0 ? 0.0f : 0.75f);
            for (const std::size_t n :
                 {std::size_t{0}, std::size_t{1}, std::size_t{64}, std::size_t{kMaxBlock}, std::size_t{4 * kMaxBlock}}) {
                std::copy(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(n), buffer.begin());
                f->process(buffer.data(), n);
                count += f->formantCount();
                hz += f->formantHz(0);
            }
        }
        f->reset();
    }
    CHECK(audioThreadAllocations() == before);
    INFO("diagnostics read: " << count << ", " << hz);
    const auto y = a110(kSr, samples(0.2, kSr)).render();
    CHECK(processed(y, live(kSr, 7.0f, y)));
}

// ---- output gain on unformanted and fast changing input (added after review round 1) ----

namespace {

constexpr float kGainShifts[] = {-24.0f, -12.0f, -7.0f, -5.0f, -3.0f, 3.0f, 7.0f, 12.0f, 24.0f};

/// The largest output peak over input peak of a group of cells, apart for -12..+12 st and +-24 st.
struct WorstGain {
    struct Side {
        double gain = 0.0;
        std::string cell = "none";
        int cells = 0, over = 0;
    } inner, extreme;

    /// `from`: first output sample that counts.
    void add(double sr, float shift, const std::vector<float>& x, const std::string& name, std::size_t from = 0) {
        const auto y = live(sr, shift, x);
        const bool wide = std::abs(shift) > 12.0f;
        Side& s = wide ? extreme : inner;
        const double g = allFinite(y) ? static_cast<double>(peakIn(y, from, y.size())) / peakAbs(x) : 1e30;
        ++s.cells;
        if (g > (wide ? kPeakGainExtreme : kPeakGain)) ++s.over;
        if (g > s.gain) {
            s.gain = g;
            s.cell = name + ", shift " + std::to_string(static_cast<int>(shift)) + ", " + std::to_string(static_cast<int>(sr)) + " Hz";
        }
    }

    void check(const char* group) const {
        {
            INFO(group << ", -12 to +12 st: " << inner.over << " of " << inner.cells << " cells over " << kPeakGain << "x; worst "
                       << inner.gain << "x in " << inner.cell);
            CHECK(inner.gain <= kPeakGain);
        }
        if (extreme.cells > 0) {
            INFO(group << ", +-24 st: " << extreme.over << " of " << extreme.cells << " cells over " << kPeakGainExtreme
                       << "x; worst " << extreme.gain << "x in " << extreme.cell);
            CHECK(extreme.gain <= kPeakGainExtreme);
        }
    }
};

std::string sweepName(const SweepCell& c) {
    return std::to_string(static_cast<int>(c.f0)) + " to " + std::to_string(static_cast<int>(c.f1)) + " Hz in " +
           std::to_string(c.seconds) + " s, drive " + std::to_string(c.drive) + ", tau " + std::to_string(c.tau);
}

/// For each block index the minimum over 5 runs (interrupts and cache misses drop out, the work of
/// that block stays), then the maximum over the indexes, in microseconds of thread CPU time.
double costliestBlockUs(const std::vector<float>& x, bool shiftEveryBlock) {
    constexpr std::size_t kBlocks = 4000, kBlock = 128;
    std::vector<double> us(kBlocks, 1e30);
    std::vector<float> buffer(kBlock);
    for (int rep = 0; rep < 5; ++rep) {
        auto f = make(kSr, 3.0f);
        for (std::size_t b = 0; b < kBlocks; ++b) {
            const std::size_t from = (b * kBlock) % (x.size() - kBlock);
            std::copy(x.begin() + static_cast<std::ptrdiff_t>(from), x.begin() + static_cast<std::ptrdiff_t>(from + kBlock),
                      buffer.begin());
            const double t0 = km::bench::threadCpuMs();
            if (shiftEveryBlock) f->setShift(b % 2 == 0 ? 3.0f : -4.0f);
            f->process(buffer.data(), kBlock);
            us[b] = std::min(us[b], (km::bench::threadCpuMs() - t0) * 1e3);
        }
    }
    return *std::max_element(us.begin(), us.end());
}

} // namespace

TEST_CASE("LiveFormant: random kicks stay bounded", "[formant][live]") {
    WorstGain named, random;
    // The review's cells. 400 to 50 Hz at -7 st, and 1021 to 78 Hz at -5 st (decay 0.08 s).
    const SweepCell kick{400.0, 50.0, 0.2, 4.0, 0.08}, fast{1021.0, 78.0, 0.299, 6.2, 0.08};
    for (const double sr : {44100.0, 48000.0, 96000.0}) named.add(sr, -7.0f, drivenSweep(kick, sr), sweepName(kick));
    named.add(kSr, -5.0f, drivenSweep(fast, kSr), sweepName(fast));
    for (const SweepCell& c : randomSweeps(160, 2024u)) {
        const auto x = drivenSweep(c, kSr);
        for (const float st : kGainShifts) random.add(kSr, st, x, sweepName(c));
    }
    named.check("review cells");
    random.check("160 seeded sweeps");

    // Non-vacuity on the same class of signal with something to shift: a lone sweep has no formant and
    // an ideal block leaves it alone, so the retriggered kick goes through bells at 500 and 1500 Hz.
    const auto raw = kickLoop(kSr, samples(2.0, kSr));
    const auto formed = makeFixture(std::vector<double>(raw.begin(), raw.end()), twoBells(500.0, 1500.0), kSr).render();
    int closer = 0;
    for (const float st : {-12.0f, -7.0f, -3.0f, 3.0f, 7.0f, 12.0f}) {
        const auto ref = reference(formed, kSr, st);
        const auto y = live(kSr, st, formed);
        const double got = bandEnvelopeDistanceDb(y, ref, kSr), dry = bandEnvelopeDistanceDb(formed, ref, kSr);
        INFO("kick with bells, shift " << st << ": live " << got << " dB, dry " << dry << " dB");
        CHECK(processed(formed, y));
        if (got < dry) ++closer;
    }
    INFO("closer than dry in " << closer << " of 6 shifts");
    CHECK(closer >= 5);
}

TEST_CASE("LiveFormant: tones with harmonics and a little noise stay bounded", "[formant][live]") {
    WorstGain named, grid;
    // The review's cells.
    named.add(kSr, -12.0f, noisyTone(96.0, 4, true, -35.0, kSr, samples(2.0, kSr), 7u), "96 Hz, 4 harmonics, -35 dB");
    named.add(kSr, -24.0f, noisyTone(151.0, 4, true, -35.0, kSr, samples(2.0, kSr), 11u), "151 Hz, 4 harmonics, -35 dB");
    for (const double f0 : {60.0, 96.0, 151.0, 230.0, 400.0}) {
        for (int harmonics = 1; harmonics <= 6; ++harmonics) {
            for (const double db : {-50.0, -35.0, -20.0}) {
                for (const bool equal : {true, false}) {
                    if (harmonics == 1 && !equal) continue; // the same signal
                    const auto x = noisyTone(f0, harmonics, equal, db, kSr, samples(0.5, kSr), 11u);
                    const std::string name = std::to_string(static_cast<int>(f0)) + " Hz, " + std::to_string(harmonics) +
                                             (equal ? " equal" : " 1/k") + " harmonics, noise " +
                                             std::to_string(static_cast<int>(db)) + " dB";
                    for (const float st : kGainShifts) grid.add(kSr, st, x, name);
                }
            }
        }
    }
    named.check("review cells");
    grid.check("harmonics and noise grid");
    CHECK(processesVowel(kSr, -3.0f));
    CHECK(processesVowel(kSr, 3.0f));
}

TEST_CASE("LiveFormant: a tone after formant noise stays bounded", "[formant][live]") {
    struct Case {
        const char* name;
        std::vector<Bell> bells;
    };
    const std::size_t head = samples(0.3, kSr), n = head + samples(0.3, kSr);
    WorstGain worst;
    for (const Case& c : {Case{"bell 500", oneBell(500.0)}, Case{"bell 1000", oneBell(1000.0)}, Case{"bell 1500", oneBell(1500.0)},
                          Case{"bells 500 1500", twoBells(500.0, 1500.0)}, Case{"bells 900 2400", twoBells(900.0, 2400.0)},
                          Case{"vowel a", vowelA()}}) {
        const auto noisePart = makeFixture(noiseSource(head, 3u), c.bells, kSr).render();
        const float level = peakAbs(noisePart);
        for (const float st : kGainShifts) {
            for (const Bell& b : c.bells) {
                const double hz = b.hz * ratio(st);
                auto x = noisePart;
                x.resize(n, 0.0f);
                for (std::size_t i = head; i < n; ++i)
                    x[i] = level * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i - head) / kSr));
                worst.add(kSr, st, x, std::string(c.name) + ", sine at " + std::to_string(static_cast<int>(hz)) + " Hz", head);
            }
        }
    }
    worst.check("sine at the shifted formant");
    CHECK(processesVowel(kSr, -3.0f));
    CHECK(processesVowel(kSr, 3.0f));
}

TEST_CASE("LiveFormant: no block index costs more than 1% of a core", "[formant][live][perf]") {
    const auto vowelSaw = a110(kSr, samples(2.0, kSr)).render();
    const auto kicks = kickLoop(kSr, samples(2.0, kSr));
    CHECK(processesVowel(kSr, 3.0f));
#if defined(NDEBUG)
    const bool hardGate = allocCounterActive(); // sanitizer builds run several times slower
#else
    const bool hardGate = false;
#endif
    struct Mode {
        const char* name;
        const std::vector<float>* x;
        bool shiftEveryBlock;
    };
    for (const Mode m : {Mode{"steady a_110", &vowelSaw, false}, Mode{"kick retriggered", &kicks, false},
                         Mode{"shift every block", &vowelSaw, true}}) {
        const double us = costliestBlockUs(*m.x, m.shiftEveryBlock);
        INFO(m.name << ": costliest block index " << us << " us");
        if (hardGate) {
            CHECK(us < kP99BudgetUs);
        } else {
            WARN("debug or instrumented build, report only: " << m.name << " costliest block index " << us << " us");
        }
    }
}

// ---- gaps the evaluation found ----

TEST_CASE("LiveFormant: huge input samples do not latch", "[formant][live]") {
    // A float above 2^126 has no normal reciprocal: a level taken as 1 / peak flushes to 0.
    const double sr = 48000.0;
    const std::size_t at = samples(0.1, sr) + 7, again = samples(2.0, sr);
    const auto x = sawVowelA(110.0, sr, samples(2.5, sr)).render();
    for (const float mix : {1.0f, 0.5f}) {
        const auto clean = processChunked(*make(sr, 3.0f, mix), x, 128);
        CHECK(changeDb(x, clean, static_cast<std::size_t>(make(sr, 3.0f)->latency())) > kProcessedChangeDb);
        for (const Garbage& g : kGarbage) {
            const auto y = processChunked(*make(sr, 3.0f, mix), withGarbage(x, g, at), 128);
            float error = 0.0f;
            for (std::size_t i = again; i < y.size(); ++i) error = worse(error, std::abs(y[i] - clean[i]));
            INFO(g.name << ", mix " << mix << ": error " << error << " from 1.9 s after it");
            CHECK(allFinite(y));
            CHECK(error <= kConvergeError);
        }
    }
    // Input above 1e12 counts as 0, so 1e12 is the entry that shakes the tracks. They come back in
    // other slots, and the gain bounds depend on the order (D-509): at +3 st that hardly shows in the
    // samples above, at other shifts the samples differ and the envelope is what has to come back.
    for (const float st : {-12.0f, -4.0f, 7.0f}) {
        const auto clean = live(sr, st, x), y = live(sr, st, withGarbage(x, kGarbage[0], at));
        const auto tail = static_cast<std::ptrdiff_t>(samples(1.0, sr));
        const double db = bandEnvelopeDistanceDb({y.begin() + tail, y.end()}, {clean.begin() + tail, clean.end()}, sr);
        INFO("1e12 at shift " << st << ": envelope " << db << " dB from the clean one, "
                              << bandEnvelopeDistanceDb(x, clean, sr) << " dB for dry");
        CHECK(allFinite(y));
        CHECK(db <= kSameEnvelopeDb);
    }
    // The bypass copies every finite input, also this one.
    auto top = x;
    for (std::size_t i = at; i < top.size(); i += 997) top[i] = i % 2 == 0 ? std::numeric_limits<float>::max() : -1e38f;
    for (const Change s : {Change{0, 7.0f, 0.0f}, Change{0, 0.0f, 1.0f}}) {
        auto f = make(sr, s.shift, s.mix);
        const auto latency = static_cast<std::ptrdiff_t>(f->latency());
        const auto y = processChunked(*f, top, 128);
        CHECK(firstBitDifference({y.begin() + latency, y.end()}, {top.begin(), top.end() - latency}) == -1);
    }
}

TEST_CASE("LiveFormant: non-finite input around the bypass", "[formant][live]") {
    const double sr = 48000.0;
    const std::size_t c = samples(0.3, sr) + 11;
    const auto x = sawVowelA(110.0, sr, samples(0.8, sr)).render();
    const auto poison = poisonAt(x, {c - 2400, c - 700, c - 330, c - 12, c - 1, c, c + 1, c + 13, c + 321, c + 600});
    // Into the bypass by shift and by mix, and out of it.
    for (const auto& [from, to] : {std::pair{Change{0, 0.0f, 1.0f}, Change{c, 7.0f, 1.0f}}, {Change{0, 7.0f, 0.0f}, Change{c, 7.0f, 1.0f}},
                                   {Change{0, 7.0f, 1.0f}, Change{c, 0.0f, 1.0f}}, {Change{0, 7.0f, 1.0f}, Change{c, 7.0f, 0.0f}}}) {
        INFO("shift " << from.shift << " to " << to.shift << ", mix " << from.mix << " to " << to.mix);
        const auto a = runAutomated(*make(sr, from.shift, from.mix), poison.bad, {64}, {to});
        const auto b = runAutomated(*make(sr, from.shift, from.mix), poison.zeroed, {64}, {to});
        // The bypass copies its input as it is: it ends with the first tick (12 samples) after c.
        const bool leaves = from.shift == 0.0f || from.mix == 0.0f;
        const auto first = static_cast<std::ptrdiff_t>(leaves ? c + 12 : 0);
        CHECK(allFinite({a.begin() + first, a.end()}));
        CHECK(firstBitDifference({a.begin() + first, a.end()}, {b.begin() + first, b.end()}) == -1);
    }
}

TEST_CASE("LiveFormant: reset and prepare forget everything", "[formant][live]") {
    // The lengths end inside a hop, a tick and every ring buffer, and the rates change their sizes.
    const auto forget = [](double rate, std::size_t length, double sr, bool prepareAgain) {
        const auto x = automated(sr);
        auto f = make(rate, -5.0f);
        (void)processChunked(*f, noise(length, 0.7f, 3u), 128);
        if (prepareAgain) f->prepare(sr, 128);
        f->setShift(5.0f);
        f->reset();
        return firstBitDifference(runAutomated(*make(sr, 5.0f), x.x, {128}, x.changes), runAutomated(*f, x.x, {128}, x.changes));
    };
    for (const std::size_t length : {std::size_t{1}, std::size_t{37}, std::size_t{7020}, std::size_t{12345}}) {
        INFO("after " << length << " samples");
        CHECK(forget(48000.0, length, 48000.0, false) == -1);
        CHECK(forget(192000.0, length, 44100.0, true) == -1);
        CHECK(forget(44100.0, length, 192000.0, true) == -1);
    }
}

TEST_CASE("LiveFormant: no allocation on the way into and out of the bypass", "[formant][live][rt]") {
    if (!allocCounterActive()) SKIP("the allocation counter is compiled out (sanitizer build)");
    const double sr = 48000.0;
    const auto x = sawVowelA(110.0, sr, samples(0.3, sr)).render();
    auto f = make(sr, 3.0f, 1.0f, 128);
    const auto latency = static_cast<std::size_t>(f->latency());
    // Each setting is held until it has settled: the output proves that the block got there.
    for (const Change s : {Change{0, 0.0f, 1.0f}, Change{0, 5.0f, 1.0f}, Change{0, 5.0f, 0.0f}, Change{0, 5.0f, 1.0f}}) {
        auto y = x;
        const long before = audioThreadAllocations();
        {
            const AudioThreadScope audio;
            f->setShift(s.shift);
            f->setMix(s.mix);
            for (std::size_t i = 0; i < y.size(); i += 128) f->process(y.data() + i, std::min<std::size_t>(128, y.size() - i));
        }
        INFO("to shift " << s.shift << ", mix " << s.mix);
        CHECK(audioThreadAllocations() == before);
        const auto tail = static_cast<std::ptrdiff_t>(samples(0.05, sr)), delay = static_cast<std::ptrdiff_t>(latency);
        const bool bypassed = firstBitDifference({y.end() - tail, y.end()}, {x.end() - tail - delay, x.end() - delay}) == -1;
        CHECK(bypassed == (s.shift == 0.0f || s.mix == 0.0f));
    }
}

TEST_CASE("LiveFormant: the shifted path is not late", "[formant][live]") {
    for (const float st : {-7.0f, 3.0f, 7.0f}) {
        INFO("shift " << st);
        // Before the first formant is found nothing is taken out or put back: the input, bit for bit.
        const auto onset = noise(samples(0.01, kSr), 0.5f, 5u);
        CHECK(firstBitDifference(onset, live(kSr, st, onset)) == -1);
        // With formants moving, the noise between them still lines up with the input.
        const auto x = whisperA(kSr, samples(1.0, kSr)).render();
        const auto y = live(kSr, st, x);
        CHECK(processed(x, y));
        const auto match = [&](int lag) {
            double sum = 0.0;
            for (std::size_t i = samples(0.2, kSr); i + 8 < x.size(); ++i)
                sum += static_cast<double>(x[i]) * y[static_cast<std::size_t>(static_cast<std::ptrdiff_t>(i) + lag)];
            return sum;
        };
        for (const int lag : {-3, -2, -1, 1, 2, 3}) {
            INFO("lag " << lag << ": " << match(lag) << " against " << match(0));
            CHECK(match(lag) < 0.5 * match(0));
        }
    }
}

TEST_CASE("LiveFormant: a new shift is glided to", "[formant][live]") {
    // 1 ms after the change the output is still nearer the old setting than the new one is.
    const std::size_t c = samples(0.6, kSr), end = c + samples(0.001, kSr), n = samples(0.7, kSr);
    for (const auto& x : {softA55(kSr, n).render(), a110(kSr, n).render()}) {
        for (const auto& [from, to] : {std::pair{0.0f, 7.0f}, {7.0f, -12.0f}, {-12.0f, 12.0f}, {7.0f, 0.0f}}) {
            const auto y = runAutomated(*make(kSr, from), x, {64}, {{c, to, 1.0f}});
            const auto before = live(kSr, from, x), after = live(kSr, to, x);
            double moved = 0.0, way = 0.0;
            for (std::size_t i = c; i < end; ++i) {
                moved += std::pow(static_cast<double>(y[i]) - before[i], 2.0);
                way += std::pow(static_cast<double>(after[i]) - before[i], 2.0);
            }
            INFO("shift " << from << " to " << to << ": " << std::sqrt(moved / way) << " of the way");
            REQUIRE(way > 0.0);
            CHECK(std::sqrt(moved / way) < 0.5);
        }
    }
}

TEST_CASE("LiveFormant: as close to the reference at the other rates", "[formant][live]") {
    for (const double sr : {44100.0, 96000.0, 192000.0}) {
        const std::size_t n = samples(1.5, sr);
        for (const auto& s : {Signal{"a_110", a110(sr, n)}, Signal{"i_150", i150(sr, n)}, Signal{"punch_55", punch55(sr, n)},
                              Signal{"pulse_80", pulse80(sr, n)}, Signal{"noise_900_2400", noise900x2400(sr, n)}}) {
            const auto x = s.fixture.render();
            for (const float st : {3.0f, -4.0f}) {
                const auto ref = reference(x, sr, st);
                const auto y = live(sr, st, x);
                REQUIRE(allFinite(y));
                const double got = bandEnvelopeDistanceDb(y, ref, sr), dry = bandEnvelopeDistanceDb(x, ref, sr);
                INFO(s.name << " at " << sr << " Hz, shift " << st << ": live " << got << " dB, dry " << dry << " dB");
                CHECK(got < kFrozenEnvelopeDistanceDb);
                CHECK(got < dry);
            }
        }
    }
}

// Each of the three gain bounds of D-504 on a signal where it acts alone: without it the row fails.

TEST_CASE("LiveFormant: the peak bound stops a tone that jumps to the moved formant", "[formant][live]") {
    // 700 and 1400 Hz in turns of 0.1 s with a little noise: the restore bell meets a tone the cancel
    // bell no longer takes out. 1.9x with the bound, 4.4x without.
    const std::size_t n = samples(0.6, kSr), turn = samples(0.1, kSr);
    const auto hiss = noiseSource(n, 4u);
    std::vector<float> x(n);
    double phase = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        phase += 2.0 * std::numbers::pi * ((i / turn) % 2 == 0 ? 700.0 : 1400.0) / kSr;
        x[i] = static_cast<float>(0.4 * std::sin(phase) + 0.02 * hiss[i]);
    }
    const auto y = live(kSr, 12.0f, x);
    INFO("peak " << peakAbs(y) << " for input " << peakAbs(x));
    CHECK(peakAbs(y) <= kPeakGain * peakAbs(x));
    CHECK(processed(x, y));
}

TEST_CASE("LiveFormant: the RMS bound holds a line at the moved formant down", "[formant][live]") {
    // Sparse pulses through a formant: high peaks, little power. A steady line where that formant
    // moves to may come back with the power of what was taken out, not with its peaks.
    for (const double rate : {40.0, 60.0, 80.0}) {
        for (const float st : {7.0f, 12.0f}) {
            const std::size_t n = samples(1.5, kSr), period = samples(1.0 / rate, kSr);
            const double hz = 1500.0 * ratio(st);
            std::vector<double> pulses(n, 0.0);
            for (std::size_t i = 0; i < n; i += period) pulses[i] = 1.0;
            auto x = makeFixture(std::move(pulses), {{1500.0, 24.0, 6.0}}, kSr).render();
            for (std::size_t i = 0; i < n; ++i)
                x[i] += static_cast<float>(0.05 * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / kSr));
            const auto y = live(kSr, st, x);
            const std::size_t from = samples(0.5, kSr), count = period * (40000 / period);
            const double db = 20.0 * std::log10(toneMagnitude(y, from, count, hz, kSr) / toneMagnitude(x, from, count, hz, kSr));
            INFO(rate << " Hz pulses, shift " << st << ": the line at " << hz << " Hz changes by " << db << " dB");
            CHECK(db <= kLoneLineDb);
            CHECK(processed(x, y));
        }
    }
}

TEST_CASE("LiveFormant: no bell takes out more than 24 dB", "[formant][live]") {
    for (const double hz : {700.0, 1500.0}) {
        for (const double gainDb : {40.0, 50.0}) {
            const auto x = makeFixture(noiseSource(samples(4.5, kSr), 3u), {{hz, gainDb, 10.0}}, kSr).render();
            const auto dry = noiseSpectrum(x, samples(0.2, kSr), kSr);
            for (const float st : {-7.0f, 7.0f}) {
                const auto y = live(kSr, st, x);
                const auto wet = noiseSpectrum(y, samples(0.2, kSr), kSr);
                const double db = wet.levelDb(hz, 0.05) - dry.levelDb(hz, 0.05);
                INFO(gainDb << " dB formant at " << hz << " Hz, shift " << st << ": " << db << " dB there");
                CHECK(db >= -24.0);
                CHECK(db <= -10.0); // and it does take the formant out
            }
        }
    }
}
