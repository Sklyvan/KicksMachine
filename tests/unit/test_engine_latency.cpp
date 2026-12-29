// One latency for the host (docs/contracts/P5-PLG-003.md rows 1 to 5, D-488): it depends on the sample
// rate only, and a kick starts exactly that many samples after its note-on, in Eco, Live and LiveHq, live
// or stored.

#include "CacheHost.h"
#include "CaseParts.h"
#include "EngineHost.h"
#include "PresetCorpus.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <memory>
#include <numbers>
#include <random>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test;
using km::dsp::RenderQuality;

namespace {

constexpr std::array kModes{RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq};
constexpr float kOnset = 1e-6f;

int limiterLatency(double sr) {
    km::dsp::TruePeakLimiter limiter;
    limiter.prepare(sr, 512);
    return limiter.latencySamples();
}

Preset withMaster(Preset p, float db) {
    p.values.set(pid::kMasterGain, db);
    return p;
}

/// The voice without the facade, in the mode under test.
std::vector<float> voiceAlone(const Preset& p, RenderQuality mode, double sr, int note = 29) {
    ParamValues effective;
    KickEngine::playedValues(p.macros, p.values, effective);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512, mode);
    voice->setParams(effective);
    voice->setTempo(150.0);
    voice->noteOn(note, 127);
    std::vector<float> v(static_cast<std::size_t>(voice->lengthSamples()), 0.0f);
    voice->process(v.data(), v.size());
    return v;
}

struct Hit {
    std::vector<float> out;
    double gainReductionDb = 0.0;
};

/// One note at sample n0 of a stream cut in blocks of `block`, up to `length` samples after the onset.
Hit facade(const Preset& p, RenderQuality mode, double sr, std::int64_t n0, int block, std::int64_t length, int note = 29) {
    EngineHost host{EngineHost::Unprepared{}};
    REQUIRE(host.engine->prepare(sr, block, mode));
    host.load(p);
    Hit h;
    h.out = host.render(n0 + host.engine->latencySamples() + length, {{n0, 0x90, static_cast<std::uint8_t>(note), 127}},
                        Chunking::of(static_cast<std::size_t>(block)));
    h.gainReductionDb = host.engine->maxGainReductionDb();
    return h;
}

std::int64_t firstAbove(const std::vector<float>& x, float level) {
    const auto it = std::find_if(x.begin(), x.end(), [level](float v) { return !(std::abs(v) <= level); });
    return it - x.begin();
}

/// Zeros up to n0 + L, then the voice: bit for bit when nothing limits it, otherwise from its first sample
/// that is not zero. Returns what is wrong, or nothing.
std::string misaligned(const Hit& h, const std::vector<float>& v, std::int64_t start, bool audible, bool& exact) {
    if (!audible) {
        if (!isSilent(h.out) || !isSilent(v)) return "a silent preset is heard";
        return "";
    }
    if (isSilent(v)) return "the voice is silent";
    if (firstAbove(h.out, 0.0f) < start) return "sound before the reported latency";
    const std::vector<float> kick(h.out.begin() + start, h.out.end());
    exact = h.gainReductionDb == 0.0;
    if (exact) {
        for (std::size_t i = 0; i < kick.size(); ++i)
            if (!(kick[i] == v[i])) return "sample " + std::to_string(i) + " is not the voice's";
        if (firstAbove(kick, kOnset) != firstAbove(v, kOnset)) return "the onset is elsewhere";
    } else if (firstAbove(kick, 0.0f) != firstAbove(v, 0.0f)) {
        return "the limited kick starts elsewhere";
    }
    return "";
}

} // namespace

TEST_CASE("one latency per sample rate, whatever the mode and the sound", "[p5-plg-003][engine]") {
    for (const double sr : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        const int expected = limiterLatency(sr);
        REQUIRE(expected > 0);
        if (sr == 48000.0) REQUIRE(expected == 75);
        for (const RenderQuality mode : kModes) {
            for (const int maxBlock : {1, 64, 4096}) {
                EngineHost host{EngineHost::Unprepared{}};
                REQUIRE(host.engine->prepare(sr, maxBlock, mode));
                REQUIRE(host.engine->latencySamples() == expected);
                REQUIRE(host.engine->prepare(sr, maxBlock, mode));
                REQUIRE(host.engine->latencySamples() == expected);
            }
            EngineHost host{EngineHost::Unprepared{}};
            REQUIRE(host.engine->prepare(sr, 64, mode));
            for (const CorpusEntry& entry : corpus()) {
                host.load(entry.preset);
                (void)host.block(64, {noteAt(0)});
                REQUIRE(host.engine->latencySamples() == expected);
            }
            host.setInternal("busClip.enabled", 1.0f);
            std::mt19937 random(7);
            std::uniform_real_distribution<float> unit(0.0f, 1.0f);
            for (int i = 0; i < 1000; ++i) {
                for (std::size_t k = 0; k < hostParams().size(); ++k) host.values[k] = hostFromNormalised(hostParams()[k], unit(random));
                host.set("busClip.drive", i % 2 == 0 ? 0.0f : 12.0f); // both sides of the +3 dB switch
                host.bpm = 60.0 + i % 180;
                (void)host.block(8, {noteAt(i % 8, 24 + i % 30, 1 + i % 127)});
                REQUIRE(host.engine->latencySamples() == expected);
            }
        }
    }
}

TEST_CASE("the facade refuses the reference quality", "[p5-plg-003][engine]") {
    EngineHost host(48000.0, 64);
    CHECK_FALSE(host.engine->prepare(48000.0, 64, RenderQuality::Reference));
    CHECK(host.engine->latencySamples() == 0);
    CHECK(isSilent(host.block(64, {noteAt(0)})));
}

namespace {

void checkOnset(const Part& part) {
    constexpr std::array<std::int64_t, 7> positions{0, 1, 31, 32, 33, 127, 1000};
    constexpr std::array<int, 5> blocks{1, 64, 128, 333, 2048};
    int exact = 0, limited = 0, silent = 0, fixtures = 0, combination = 0, ran = 0;
    int mine = 0; // entries of this part: half of an odd number is not a whole one
    for (std::size_t i = 0; i < corpus().size(); ++i) mine += part.has(i) ? 1 : 0;
    for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (const RenderQuality mode : kModes) {
            std::size_t index = 0;
            for (const CorpusEntry& entry : corpus()) {
                // Counted for the other part as well, so that an entry keeps its position and block.
                const int turn = combination++;
                if (!part.has(index++)) continue;
                ++ran;
                const Preset p = withMaster(entry.preset, -12.0f);
                std::vector<float> v = voiceAlone(p, mode, sr);
                // The whole kick at 48 kHz, its first 100 ms at the other rates.
                const auto whole = static_cast<std::int64_t>(v.size());
                const auto length = sr == 48000.0 ? whole : std::min(whole, static_cast<std::int64_t>(0.1 * sr));
                v.resize(static_cast<std::size_t>(length));
                // Every position with every block size once, spread over the entries.
                const std::int64_t n0 = positions[static_cast<std::size_t>(turn) % positions.size()];
                const int block = blocks[static_cast<std::size_t>(turn) % blocks.size()];
                const Hit h = facade(p, mode, sr, n0, block, length);
                bool same = false;
                INFO(entry.name << " at " << sr << " Hz, mode " << static_cast<int>(mode) << ", note at " << n0 << ", blocks of " << block);
                REQUIRE(misaligned(h, v, n0 + limiterLatency(sr), !entry.silentByDesign(), same) == "");
                if (entry.silentByDesign()) ++silent;
                else ++(same ? exact : limited);
                fixtures += same && entry.fixture ? 1 : 0;
            }
        }
    }
    INFO(exact << " compared bit for bit, " << limited << " by their first sample, " << silent << " silent; " << fixtures << " exact ones are fixtures");
    CHECK(combination >= 35 * 4);
    CHECK(ran == mine * 4 * static_cast<int>(kModes.size()));
    CHECK(mine >= static_cast<int>(corpus().size() / part.count));
    // As measured, 153 in all; the bundled presets may change, the fixtures do not and stay in their part.
    constexpr std::array<int, 2> kExactFixtures{72, 81};
    REQUIRE(part.count == kExactFixtures.size());
    CHECK(fixtures >= kExactFixtures[part.index]);
}

} // namespace

TEST_CASE("the onset is at note-on plus the reported latency, part 1 of 2", "[p5-plg-003][engine]") { checkOnset(thisPart()); }
TEST_CASE("the onset is at note-on plus the reported latency, part 2 of 2", "[p5-plg-003][engine]") { checkOnset(thisPart()); }

TEST_CASE("the tail phase does not depend on the mode or the drive", "[p5-plg-003][engine]") {
    const auto entry = std::find_if(corpus().begin(), corpus().end(), [](const auto& e) { return e.name == "layer_tail_sine_beats"; });
    REQUIRE(entry != corpus().end());
    constexpr double sr = 48000.0;
    for (const int note : {29, 33, 36}) {
        const double f = 440.0 * std::exp2((note - 69) / 12.0);
        double low = 1e9, high = -1e9;
        for (const RenderQuality mode : kModes) {
            for (const float drive : {0.0f, 12.0f}) {
                Preset p = withMaster(entry->preset, -12.0f);
                p.values.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 1.0f);
                p.values.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), drive);
                const auto h = facade(p, mode, sr, 100, 128, 36000, note);
                const auto start = static_cast<std::size_t>(100 + limiterLatency(sr));
                const auto from = static_cast<std::size_t>(0.25 * sr);
                const auto count = static_cast<std::size_t>(std::floor(0.4 * f) / f * sr); // whole periods
                std::complex<double> sum = 0.0;
                double power = 0.0;
                for (std::size_t i = 0; i < count; ++i) {
                    // Hann: the leakage of the period that is not whole in samples stays out of the figure
                    const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(count));
                    const double x = static_cast<double>(h.out.at(start + from + i));
                    sum += w * x * std::polar(1.0, -2.0 * std::numbers::pi * f / sr * static_cast<double>(from + i));
                    power += x * x;
                }
                REQUIRE(power > 1.0);
                double zero = -std::arg(sum) / (2.0 * std::numbers::pi * f / sr); // samples after n0 + L
                const double period = sr / f;
                if (low < 1e8) zero += std::round((low - zero) / period) * period;
                low = std::min(low, zero);
                high = std::max(high, zero);
            }
        }
        INFO("note " << note << ": zero phase between " << low << " and " << high << " samples");
        CHECK(high - low < 0.05);
    }
}

TEST_CASE("the limiter delays, it does not shift", "[p5-plg-003][engine]") {
    int heard = 0;
    for (const CorpusEntry& entry : corpus()) {
        if (entry.fixture && entry.name != "heavy_drive_chain") continue;
        const Preset p = withMaster(entry.preset, 12.0f);
        for (const RenderQuality mode : kModes) {
            INFO(entry.name << ", mode " << static_cast<int>(mode));
            const std::vector<float> v = voiceAlone(p, mode, 48000.0);
            constexpr std::int64_t kSpan = 40;
            const auto length = static_cast<std::int64_t>(v.size());
            const Hit h = facade(p, mode, 48000.0, 0, 128, length);
            REQUIRE(h.gainReductionDb > 0.0);
            std::int64_t best = -1000;
            double bestSum = 0.0;
            for (std::int64_t lag = 75 - kSpan; lag <= 75 + kSpan; ++lag) {
                double sum = 0.0;
                for (std::int64_t i = 0; i < length - kSpan; ++i)
                    sum += static_cast<double>(v[static_cast<std::size_t>(i)]) * static_cast<double>(h.out[static_cast<std::size_t>(i + lag)]);
                if (sum > bestSum) { bestSum = sum; best = lag; }
            }
            CHECK(best == 75);
            ++heard;
        }
    }
    CHECK(heard >= 7 * 3);
}

TEST_CASE("live and cached hits share one onset", "[p5-plg-003][engine]") {
    for (const RenderQuality mode : kModes) {
        for (const char* name : {"zaag_01", "layer_tail_sine_beats"}) {
            INFO(name << ", mode " << static_cast<int>(mode));
            const auto entry = std::find_if(corpus().begin(), corpus().end(), [&](const auto& e) { return e.name == name; });
            REQUIRE(entry != corpus().end());
            cached::ManualExecutor executor;
            EngineHost host(EngineHost::Unprepared{}, &executor);
            REQUIRE(host.engine->prepare(48000.0, 128, mode));
            host.load(entry->preset);
            const std::vector<float> v = voiceAlone(entry->preset, mode, 48000.0);
            const auto length = static_cast<std::int64_t>(v.size());
            const std::int64_t span = (length / 128 + 20) * 128;
            const auto live = host.render(span, {{500, 0x90, 29, 127}});
            REQUIRE(host.engine->cacheHits() == 0u);
            REQUIRE(executor.serve());
            const auto stored = host.render(span, {{500, 0x90, 29, 127}});
            REQUIRE(host.engine->cacheHits() == 1u);
            CHECK(firstAbove(live, 0.0f) >= 575);
            CHECK(firstAbove(stored, 0.0f) >= 575);
            CHECK(firstAbove(live, kOnset) == 575 + firstAbove(v, kOnset));
            CHECK(firstAbove(stored, kOnset) == 575 + firstAbove(v, kOnset));
        }
    }
}
