// The two stages of the true-peak limiter as separate objects (docs/contracts/limiter-per-note.md,
// D-452): acceptance row 1, the stage part of row 6, and row 4's grid over the note streams.
//
// Pinned here: TruePeakLimiter::processSmoothingOnly(float*, std::size_t) noexcept,
// TruePeakLimiter::smoothingLatencySamples() const noexcept, processVerificationOnly as it is, and
// that TruePeakLimiter and TruePeakMeter can still be copied (the row 4 grid copies their state).

#include "LimiterSplitStages.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <numbers>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace km::engine;
using namespace km::test;
using namespace km::test::split;
using km::dsp::TruePeakLimiter;
using km::dsp::TruePeakMeter;

namespace {

static_assert(noexcept(std::declval<TruePeakLimiter&>().processSmoothingOnly(static_cast<float*>(nullptr), std::size_t{})));
static_assert(noexcept(std::declval<const TruePeakLimiter&>().smoothingLatencySamples()));

struct Signal {
    std::string name;
    std::vector<float> x;
};

std::vector<Signal> signalsAt(double sr) {
    std::vector<Signal> all;
    const auto n = static_cast<std::size_t>(sr / 4.0);
    std::mt19937 rng(20261223);
    for (const float amp : {0.5f, 1.2f, 4.0f}) {
        std::vector<float> x(n);
        for (auto& v : x) v = amp * (static_cast<float>(rng() % 2000001) / 1.0e6f - 1.0f);
        all.push_back({"noise " + std::to_string(amp), x});
    }
    // Non-finite input counts as 0 in both.
    std::vector<float> holes = all[2].x;
    for (std::size_t i = 37; i < holes.size(); i += 997)
        holes[i] = i % 2 ? std::numeric_limits<float>::quiet_NaN() : std::numeric_limits<float>::infinity();
    all.push_back({"noise with non-finite samples", std::move(holes)});
    for (const double hz : {55.0, 997.0, 0.45 * sr}) {
        std::vector<float> x(n);
        for (std::size_t i = 0; i < n; ++i)
            x[i] = 2.0f * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr));
        all.push_back({"tone " + std::to_string(hz), std::move(x)});
    }
    for (const char* name : {"euphoric_01", "frenchcore_01", "gabber_01", "raw_01", "uptempo_01", "zaag_01",
                             "heavy_drive_chain", "eq_stack_extreme"}) {
        const Timbre t = timbreOf(effectiveOf({name}), 29, 127, static_cast<std::int64_t>(n), sr);
        all.push_back({name, t.samples});
        std::vector<float> hot = t.samples;
        for (auto& v : hot) v *= 4.0f;
        all.push_back({std::string(name) + " x 4", std::move(hot)});
    }
    return all;
}

/// Bit for bit, NaN payloads included.
std::int64_t differingBits(const std::vector<float>& a, const std::vector<float>& b) {
    if (a.size() != b.size()) return -1;
    std::int64_t n = 0;
    for (std::size_t i = 0; i < a.size(); ++i) n += std::memcmp(&a[i], &b[i], sizeof(float)) != 0 ? 1 : 0;
    return n;
}

} // namespace

// ---- Row 1 ----

TEST_CASE("two stages in two objects equal one limiter", "[limiter-split][dsp]") {
    std::int64_t secondStageWorked = 0;
    for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (auto& signal : signalsAt(sr)) {
            TruePeakLimiter one;
            one.prepare(sr, 512);
            std::vector<float> x = signal.x;
            x.resize(x.size() + static_cast<std::size_t>(one.latencySamples()) + 64, 0.0f);
            std::vector<float> want = x;
            one.process(want.data(), want.size());
            for (const auto& [first, second] : {std::pair<std::size_t, std::size_t>{1, 1},
                                                {7, 7},
                                                {64, 64},
                                                {333, 333},
                                                {7, 333}}) {
                INFO(signal.name << " at " << sr << " Hz, chunks " << first << " then " << second);
                const auto stage1 = smoothingStage(x, sr, first);
                const auto got = verificationStage(stage1, sr, second);
                CHECK(differingBits(got, want) == 0);
                if (first == 64) {
                    const auto delay = static_cast<std::size_t>(one.verificationLatencySamples());
                    for (std::size_t i = delay; i < got.size(); ++i)
                        secondStageWorked += sameSample(got[i], stage1[i - delay]) ? 0 : 1;
                }
            }
        }
    }
    CHECK(secondStageWorked > 0); // self-check: the equality covers a verification stage that acts
}

TEST_CASE("a reused smoothing stage is as new after reset", "[limiter-split][dsp]") {
    // The engine reuses three of them; a note must not hear the one before it.
    auto signals = signalsAt(kSr);
    TruePeakLimiter limiter;
    limiter.prepare(kSr, 512);
    for (std::size_t i = 0; i < signals.size(); ++i) {
        std::vector<float> loud = signals[(i + 5) % signals.size()].x;
        limiter.reset();
        limiter.processSmoothingOnly(loud.data(), loud.size() / 3); // cut off in the middle
        limiter.reset();
        std::vector<float> got = signals[i].x;
        limiter.processSmoothingOnly(got.data(), got.size());
        INFO(signals[i].name);
        CHECK(differingBits(got, smoothingStage(signals[i].x)) == 0);
    }
}

// ---- Row 6, the stages' shares ----

TEST_CASE("the smoothing stage holds its share of the latency", "[limiter-split][dsp]") {
    struct Rate {
        double sr;
        int smoothing, total;
    };
    for (const Rate r : {Rate{44100.0, 34, 73}, Rate{48000.0, 36, 75}, Rate{96000.0, 53, 92}, Rate{192000.0, 86, 125}}) {
        INFO(r.sr << " Hz");
        TruePeakLimiter limiter;
        limiter.prepare(r.sr, 512);
        CHECK(limiter.smoothingLatencySamples() == r.smoothing);
        CHECK(limiter.latencySamples() == r.total);
        CHECK(limiter.smoothingLatencySamples() + limiter.verificationLatencySamples() == limiter.latencySamples());
        // Quiet input comes out bit for bit, exactly that much later.
        std::mt19937 rng(7);
        std::vector<float> x(2000);
        for (auto& v : x) v = 0.2f * (static_cast<float>(rng() % 2000001) / 1.0e6f - 1.0f);
        const auto y = smoothingStage(x, r.sr, 61);
        std::int64_t wrong = 0;
        for (std::size_t i = 0; i < y.size(); ++i) {
            const float want = i < static_cast<std::size_t>(r.smoothing) ? 0.0f : x[i - static_cast<std::size_t>(r.smoothing)];
            wrong += sameSample(y[i], want) ? 0 : 1;
        }
        CHECK(wrong == 0);
    }
}

// ---- Row 4 over the note streams ----

namespace {

struct Peaks {
    double out = -1000.0;    ///< after the stage on the sum
    double sum = -1000.0;    ///< the mix in front of it
    std::int64_t cases = 0;
    std::int64_t nonFinite = 0;
    std::string where;
    void add(double o, double s, const std::string& tag) {
        ++cases;
        if (!(o <= out)) {
            out = o;
            where = tag;
        }
        if (!(s <= sum)) sum = s;
    }
};

/// A note alone, followed by the stage on the sum and the meter, advanced on demand: a second note is
/// mixed into a copy, so that every case starts at the first note's onset without running it again.
class Prefix {
public:
    explicit Prefix(const std::vector<float>& first) : first_(first) {
        stage_.prepare(kSr, 512);
        sumMeter_.prepare(kSr, 512);
        outMeter_.prepare(kSr, 512);
    }

    /// The first note up to `entry`, then both with the declick weights for `tail` samples more.
    /// `entry` must not go down from call to call.
    void overlap(const std::vector<float>& second, std::int64_t offset, std::size_t fade, std::size_t tail, Peaks& into,
                 const std::string& tag) {
        const auto entry = static_cast<std::size_t>(offset + kEntry);
        while (done_ < entry) {
            const std::size_t n = std::min<std::size_t>(512, entry - done_);
            std::copy_n(first_.data() + done_, n, buffer_.data());
            run(sumMeter_, stage_, outMeter_, n, into);
            done_ += n;
        }
        TruePeakLimiter stage = stage_;
        TruePeakMeter sumMeter = sumMeter_, outMeter = outMeter_;
        const float inv = 1.0f / static_cast<float>(fade + 1);
        for (std::size_t at = 0; at < fade + tail; at += 512) {
            const std::size_t n = std::min<std::size_t>(512, fade + tail - at);
            for (std::size_t i = 0; i < n; ++i) {
                const std::size_t k = at + i, m = entry + k;
                const float in = k < fade ? static_cast<float>(k + 1) * inv : 1.0f;
                const float out = k < fade ? 1.0f - static_cast<float>(k + 1) * inv : 0.0f;
                const std::size_t j = m - static_cast<std::size_t>(offset);
                const float a = m < first_.size() ? first_[m] : 0.0f;
                const float b = j < second.size() ? second[j] : 0.0f;
                buffer_[i] = a * out + b * in;
            }
            run(sumMeter, stage, outMeter, n, into);
        }
        into.add(outMeter.peakDb(), sumMeter.peakDb(), tag);
    }

private:
    void run(TruePeakMeter& sumMeter, TruePeakLimiter& stage, TruePeakMeter& outMeter, std::size_t n, Peaks& into) {
        sumMeter.process(buffer_.data(), n);
        stage.processVerificationOnly(buffer_.data(), n);
        for (std::size_t i = 0; i < n; ++i) into.nonFinite += std::isfinite(buffer_[i]) ? 0 : 1;
        outMeter.process(buffer_.data(), n);
    }
    const std::vector<float>& first_;
    TruePeakLimiter stage_;
    TruePeakMeter sumMeter_, outMeter_;
    std::array<float, 512> buffer_{};
    std::size_t done_ = 0;
};

/// Two notes, every offset step `step` up to 250 ms or the kick's end, at the given fades.
void pairGrid(const char* preset, std::int64_t step, Peaks& into) {
    for (const float master : {0.0f, 12.0f}) {
        const ParamValues v = effectiveOf({preset, master});
        const std::int64_t len = kickLength(v), len36 = kickLength(v, 36);
        const std::int64_t n = std::max(len, len36) + 512;
        const auto f1 = noteStream(v, 29, 127, n), c2 = noteStream(v, 36, 127, n), soft = noteStream(v, 29, 64, n);
        struct Pair {
            const char* name;
            const std::vector<float>&first, &second;
        };
        const Pair pairs[] = {{"F1 F1", f1, f1}, {"F1 C2", f1, c2}, {"C2 F1", c2, f1}, {"127 64", f1, soft}, {"64 127", soft, f1}};
        for (const Pair& p : pairs) {
            std::int64_t parity = 0;
            for (const float ms : {2.0f, 3.0f, 4.0f, 5.0f}) {
                Prefix prefix(p.first);
                // Odd and even offsets take turns between the fades.
                for (std::int64_t d = 1 + (parity++ % 2); d < std::min<std::int64_t>(len, 12000); d += step)
                    prefix.overlap(p.second, d, declickSamples(ms), 200, into,
                                   std::string(preset) + " " + p.name + " master " + std::to_string(master) + " fade " +
                                       std::to_string(ms) + " offset " + std::to_string(d));
            }
        }
    }
}

/// Five notes inside one fade: F1, then C2, F1, a +12 dB F1 and C2 at d, d + e1, d + e1 + e2 and
/// d + e1 + e2 + e3. `master` is that of the other four.
void burstGrid(const char* preset, float master, std::int64_t spacingStep, Peaks& into) {
    const ParamValues v = effectiveOf({preset, master}), hot = effectiveOf({preset, 12.0f});
    constexpr std::int64_t kTail = 600;
    const std::int64_t n = 4801 + 4 * 240 + kTail;
    const auto f1 = noteStream(v, 29, 127, n), c2 = noteStream(v, 36, 127, n), loud = noteStream(hot, 29, 127, n);
    for (const float ms : {2.0f, 3.0f, 4.0f, 5.0f}) {
        const auto fade = declickSamples(ms);
        for (const std::int64_t d : {301, 1507, 4801})
            for (std::int64_t e = 1; e < static_cast<std::int64_t>(fade); e += spacingStep)
                for (const auto& [e1, e2, e3] : {std::array<std::int64_t, 3>{e, e, e}, {1, e, 2}, {e, 1, 40}}) {
                    const std::int64_t at[] = {0, d, d + e1, d + e1 + e2, d + e1 + e2 + e3};
                    const std::vector<float>* stream[] = {&f1, &c2, &f1, &loud, &c2};
                    std::vector<Layered> notes;
                    for (int i = 0; i < 5; ++i) notes.push_back({at[i], at[i] + kEntry, fade, *stream[i]});
                    auto x = mixNotes(notes, at[4] + static_cast<std::int64_t>(fade) + kTail);
                    const double sum = truePeakDb(x);
                    x = verificationStage(std::move(x));
                    for (const float s : x) into.nonFinite += std::isfinite(s) ? 0 : 1;
                    into.add(truePeakDb(x), sum,
                             std::string(preset) + " master " + std::to_string(master) + " burst at " + std::to_string(d) +
                                 " spacing " + std::to_string(e));
                }
    }
}

} // namespace

TEST_CASE("overlapping limited kicks stay under the ceiling: stage streams", "[limiter-split][dsp]") {
    Peaks p;
    for (const char* preset : kLimitedPresets) {
        pairGrid(preset, 439, p);
        for (const float master : {0.0f, 12.0f}) burstGrid(preset, master, 137, p);
    }
    INFO(p.cases << " cases, worst " << p.out << " dBTP (" << p.sum << " before the stage on the sum) at " << p.where);
    CHECK(p.nonFinite == 0);
    CHECK(p.out <= kBoundDb);

    // Self-check: the grid can see an overshoot, and the stage on the sum is what removes it here.
    Peaks extreme;
    pairGrid("eq_stack_extreme", 997, extreme);
    INFO("extreme state: " << extreme.sum << " dBTP before the stage on the sum, " << extreme.out << " after");
    CHECK(extreme.sum > 0.0);
    CHECK(extreme.nonFinite == 0);
    CHECK(extreme.out <= kBoundDb);
}

TEST_CASE("overlapping limited kicks stay under the ceiling: the copied prefix is a fresh run",
          "[limiter-split][dsp]") {
    // Self-check of the grid's shortcut, in the state where the stage on the sum has work.
    const ParamValues v = effectiveOf({"eq_stack_extreme", 12.0f});
    const auto a = noteStream(v, 29, 127, 12000), b = noteStream(v, 36, 127, 12000);
    Prefix shared(a);
    for (const std::int64_t d : {1, 2, 97, 4801}) {
        Peaks viaCopy, fresh;
        shared.overlap(b, d, 240, 200, viaCopy, "copy");
        const std::int64_t total = d + kEntry + 440;
        std::vector<Layered> notes{{0, kEntry, 240, a}, {d, d + kEntry, 240, b}};
        const auto x = verificationStage(mixNotes(notes, total));
        CHECK(std::abs(viaCopy.out - truePeakDb(x)) < 1e-9);
    }
}

TEST_CASE("overlapping limited kicks stay under the ceiling: every offset", "[limiter-split][dsp][slow]") {
    Peaks p;
    for (const char* preset : kLimitedPresets) {
        pairGrid(preset, 2, p);
        for (const float master : {0.0f, 12.0f}) burstGrid(preset, master, 2, p);
    }
    INFO(p.cases << " cases, worst " << p.out << " dBTP (" << p.sum << " before the stage on the sum) at " << p.where);
    CHECK(p.cases > 500000);
    CHECK(p.nonFinite == 0);
    CHECK(p.out <= kBoundDb);
}
