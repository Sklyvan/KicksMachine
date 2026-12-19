// P1-ENG-008: render invariants (finite, bounded, no DC, silence after the kick).
// Contract docs/contracts/P1-ENG-008.md, definitions D-260 (RenderInvariants.h has the meters).
//
// Products: A = delivered kick (ReferenceRenderer, playback gain, ceiling -0.1 dBTP), B = cache product
// (no playback gain), and the live path (KickVoice::process at Eco, Live, LiveHq, no limiter).
// Notes: F1 = 29, A1 = 33, C2 = 36, G2 = 43 (C4 = 60). "The kick ends" at L = report.lengthSamples;
// the silence rule is measured on a 300 ms continuation of the bare voice, because the buffer itself
// ends at L. Thresholds are the acceptance numbers and are never loosened: a failing case is an engine
// defect to fix at its cause (the contract names asym_diode_dc, eq_stack_extreme, the reverbs).

#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"

#include "engine/Preset.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <numbers>
#include <random>
#include <string>
#include <vector>

using namespace km::test;
namespace inv = km::test::inv;

namespace {

constexpr std::array<int, 4> kNotes{29, 33, 36, 43};

struct Measured {
    bool ok = false;
    std::int64_t length = 0;
    bool finite = true;
    double peak = 0.0;
    double dc = 0.0;
    double endAbs = 0.0;
    double preFadeDb = inv::kFloorDb;
    inv::SilenceReading silence;
    std::vector<float> x;
};

/// Continuation of the bare Reference voice after the kick's end: [L, L + 300 ms).
std::vector<float> referenceContinuation(const ParamValues& v, int note, int velocity, double bpm, double sr, std::int64_t L) {
    auto voice = makeVoice(v, RenderQuality::Reference, note, velocity, bpm, sr);
    const auto total = static_cast<std::size_t>(L) + inv::continuationSamples(sr);
    std::vector<float> w(total, 0.0f);
    for (std::size_t i = 0; i < total; i += 512) voice->processTimbre(w.data() + i, std::min<std::size_t>(512, total - i));
    return std::vector<float>(w.begin() + L, w.end());
}

/// Product A or B of one request, with the meters of the contract. `continuation` adds the silence reading.
Measured measure(const ParamValues& v, int note, int velocity, double bpm, double sr, bool productA, bool continuation = true) {
    Measured m;
    const Delivered d = renderReference(v, note, velocity, bpm, sr, productA);
    m.ok = d.ok;
    if (!d.ok) return m;
    m.x = d.x;
    m.length = d.report.lengthSamples;
    m.finite = inv::allFinite(d.x);
    m.peak = inv::maxAbs(d.x);
    m.dc = inv::dcAfter100ms(d.x, sr);
    m.endAbs = inv::endSample(d.x);
    m.preFadeDb = inv::preFadeRmsDb(d.x, sr);
    if (continuation) m.silence = inv::silenceAfterEnd(referenceContinuation(v, note, velocity, bpm, sr, m.length), sr);
    return m;
}

std::string describe(const Measured& m) {
    char buf[256];
    std::snprintf(buf, sizeof buf, "L=%lld peak=%.6g dc=%.3g end=%.3g tailRms=%.1f dBFS tailPeak=%.1f dBFS", static_cast<long long>(m.length),
                  m.peak, m.dc, m.endAbs, m.silence.finalWindowRmsDb, m.silence.peakDb);
    return buf;
}

/// Non-silent entries must peak above `floor` (1e-3 at velocity 127; at velocity 1 the playback gain is
/// about -42 dB, so the floor there is 1e-6: still far above a muted buffer), silent ones are exactly zero.
void checkNonVacuous(const CorpusEntry& e, const Measured& m, double floor = 1e-3) {
    if (e.silentByDesign()) CHECK(m.peak == 0.0);
    else CHECK(m.peak > floor);
}

} // namespace

TEST_CASE("every corpus entry at F1 A1 C2 and G2 is finite below 1.0 and has no DC after 100 ms", "[p1-eng-008][fast][invariants]") {
    for (const auto& e : corpus()) {
        for (const int note : kNotes) {
            for (const bool productA : {true, false}) {
                if (!productA && note != 29 && note != 43) continue; // product B at F1 and G2
                const Measured m = measure(e.effective, note, 127, 150.0, 48000.0, productA, false);
                INFO("entry " << e.name << " note " << note << " product " << (productA ? "A" : "B") << ": " << describe(m));
                REQUIRE(m.ok);
                CHECK(m.finite);
                CHECK(m.peak < inv::kBoundedBelow);
                CHECK(m.dc < inv::kDcLimit);
                checkNonVacuous(e, m);
            }
        }
    }
}

TEST_CASE("the final 100 ms after the kick ends is below -90 dBFS RMS", "[p1-eng-008][fast][invariants]") {
    for (const auto& e : corpus()) {
        for (const int note : kNotes) {
            const Measured m = measure(e.effective, note, 127, 150.0, 48000.0, true);
            INFO("entry " << e.name << " note " << note << ": " << describe(m));
            REQUIRE(m.ok);
            CHECK(m.silence.finalWindowRmsDb < inv::kSilenceRmsDb);
            CHECK(m.silence.peakDb <= inv::kSilencePeakDb);
            CHECK(m.endAbs < inv::kEndSampleLimit); // no cut-off click: the voice fades into voice.length
            if (e.decaysEarly()) {
                INFO("100 ms before the end fade: " << m.preFadeDb << " dBFS");
                CHECK(m.preFadeDb < inv::kSilenceRmsDb); // these kicks genuinely die before the end
            }
        }
    }
}

TEST_CASE("the live voice path keeps the invariants", "[p1-eng-008][fast][invariants]") {
    const double sr = 48000.0;
    for (const auto& e : corpus()) {
        for (const auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
            for (const int note : {29, 36}) {
                INFO("entry " << e.name << " quality " << qualityName(q) << " note " << note);
                auto voice = makeVoice(e.effective, q, note, 127, 150.0, sr);
                const auto L = static_cast<std::size_t>(voice->lengthSamples());
                const std::size_t total = L + inv::continuationSamples(sr);
                std::vector<float> x(total, 0.0f);
                for (std::size_t i = 0; i < total; i += 512) voice->process(x.data() + i, std::min<std::size_t>(512, total - i));
                const std::vector<float> kick(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(L));
                const std::vector<float> tail(x.begin() + static_cast<std::ptrdiff_t>(L), x.end());
                const double peak = inv::maxAbs(kick);
                const double dc = inv::dcAfter100ms(kick, sr);
                const auto s = inv::silenceAfterEnd(tail, sr);
                INFO("L=" << L << " peak=" << peak << " dc=" << dc << " tailRms=" << s.finalWindowRmsDb << " tailPeak=" << s.peakDb);
                CHECK(inv::allFinite(x));
                CHECK(peak <= static_cast<double>(km::engine::kSafetyCeiling)); // runaway guard, legal settings may exceed 1.0
                // The DC assertion of this path moved, unchanged, to the P4-ENG-001 case in
                // test_live_voice_dc_p4.cpp ([!shouldfail], Joan approved 2026-12-19, D-265).
                CHECK(s.ok());
                if (e.silentByDesign()) CHECK(peak == 0.0);
                else CHECK(peak > 1e-3);
            }
        }
    }
}

TEST_CASE("other requests keep the invariants: velocity 1, tempo, rate", "[p1-eng-008][fast][invariants]") {
    auto checkAll = [](const CorpusEntry& e, int note, int velocity, double bpm, double sr, const char* what) {
        const Measured m = measure(e.effective, note, velocity, bpm, sr, true);
        INFO(what << " entry " << e.name << " note " << note << " vel " << velocity << " bpm " << bpm << " rate " << sr << ": " << describe(m));
        REQUIRE(m.ok);
        CHECK(m.finite);
        CHECK(m.peak < inv::kBoundedBelow);
        CHECK(m.dc < inv::kDcLimit);
        CHECK(m.silence.finalWindowRmsDb < inv::kSilenceRmsDb);
        CHECK(m.silence.peakDb <= inv::kSilencePeakDb);
        CHECK(m.endAbs < inv::kEndSampleLimit);
        checkNonVacuous(e, m, velocity == 1 ? 1e-6 : 1e-3);
    };
    for (const auto& e : corpus()) checkAll(e, 36, 1, 150.0, 48000.0, "velocity 1:");
    for (const char* name : {"layer_tail_sine_beats", "retrig_hits_repitch"}) {
        const CorpusEntry* e = findEntry(name);
        REQUIRE(e != nullptr);
        for (const double bpm : {60.0, 999.0}) checkAll(*e, 36, 127, bpm, 48000.0, "tempo:");
    }
    for (const char* name : {"all_layers_default", "heavy_drive_chain", "asym_diode_dc", "reverb_fdn_long", "eq_stack_extreme", "normalise_boost"}) {
        const CorpusEntry* e = findEntry(name);
        REQUIRE(e != nullptr);
        for (const double sr : {44100.0, 96000.0}) checkAll(*e, 36, 127, 150.0, sr, "rate:");
    }
}

// ------------------------------------------------------------------------------------------------ controls

namespace {

std::vector<float> noiseAtRms(std::size_t n, double rmsDb, std::uint32_t seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> u(-1.0, 1.0);
    std::vector<double> d(n);
    double s = 0.0;
    for (auto& v : d) {
        v = u(rng);
        s += v * v;
    }
    const double scale = std::pow(10.0, rmsDb / 20.0) / std::sqrt(s / static_cast<double>(n));
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = static_cast<float>(d[i] * scale);
    return x;
}

std::vector<float> sineBuffer(double hz, double amp, double phase, std::size_t n, double sr) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr + phase));
    return x;
}

} // namespace

TEST_CASE("the invariant meters can fail (controls on synthetic buffers)", "[p1-eng-008][fast][invariants]") {
    const double sr = 48000.0;
    const std::size_t n = 12000; // the shortest legal kick, 0.25 s

    SECTION("DC: a constant offset from 0.1 s is read, 9e-4 passes, 1.2e-3 and 2e-3 fail") {
        auto offsetBuffer = [&](float c) {
            std::vector<float> x(n, 0.0f);
            for (std::size_t i = inv::dcStartIndex(sr); i < n; ++i) x[i] = c;
            return x;
        };
        CHECK(inv::dcAfter100ms(offsetBuffer(2e-3f), sr) == Catch::Approx(2e-3).epsilon(1e-6));
        CHECK(!(inv::dcAfter100ms(offsetBuffer(2e-3f), sr) < inv::kDcLimit));
        CHECK(!(inv::dcAfter100ms(offsetBuffer(1.2e-3f), sr) < inv::kDcLimit));
        CHECK(inv::dcAfter100ms(offsetBuffer(9e-4f), sr) < inv::kDcLimit);
        // The first 100 ms do not count: an offset only there is not DC "after 100 ms".
        std::vector<float> early(n, 0.0f);
        for (std::size_t i = 0; i < inv::dcStartIndex(sr); ++i) early[i] = 0.5f;
        CHECK(inv::dcAfter100ms(early, sr) < 1e-9);
    }
    SECTION("DC: sub-bass is not read as DC (43.65 Hz below 1e-4, 32.7 Hz below 1e-3, any phase)") {
        for (const double phase : {0.0, 0.7, 1.9, 3.1, 4.4, 5.9}) {
            INFO("phase " << phase);
            CHECK(inv::dcAfter100ms(sineBuffer(43.65, 0.9, phase, n, sr), sr) < 1e-4);
            CHECK(inv::dcAfter100ms(sineBuffer(32.7, 0.9, phase, n, sr), sr) < 1e-3);
        }
        // And a plain mean would have been fooled: the same sine has a plain mean far above the limit.
        double plain = 0.0;
        const auto x = sineBuffer(43.65, 0.9, 0.0, n, sr);
        for (std::size_t i = inv::dcStartIndex(sr); i < n; ++i) plain += x[i];
        plain = std::abs(plain / static_cast<double>(n - inv::dcStartIndex(sr)));
        CHECK(plain > 1e-3);
    }
    SECTION("finite: a NaN or an infinity fails") {
        std::vector<float> x(n, 0.1f);
        CHECK(inv::allFinite(x));
        x[1000] = std::numeric_limits<float>::quiet_NaN();
        CHECK(!inv::allFinite(x));
        x[1000] = std::numeric_limits<float>::infinity();
        CHECK(!inv::allFinite(x));
    }
    SECTION("bounded: exactly 1.0 fails, 0.999 passes") {
        std::vector<float> x(n, 0.0f);
        x[500] = 1.0f;
        CHECK(!(inv::maxAbs(x) < inv::kBoundedBelow));
        x[500] = -1.0f;
        CHECK(!(inv::maxAbs(x) < inv::kBoundedBelow));
        x[500] = 0.999f;
        CHECK(inv::maxAbs(x) < inv::kBoundedBelow);
    }
    SECTION("silence: noise at -80 dBFS in the final window fails, -95 dBFS passes") {
        const std::size_t cont = inv::continuationSamples(sr), win = inv::finalWindowSamples(sr);
        REQUIRE(cont == 14400);
        REQUIRE(win == 4800);
        auto withNoise = [&](double db) {
            std::vector<float> tail(cont, 0.0f);
            const auto nz = noiseAtRms(win, db, 7);
            std::copy(nz.begin(), nz.end(), tail.end() - static_cast<std::ptrdiff_t>(win));
            return tail;
        };
        const auto loud = inv::silenceAfterEnd(withNoise(-80.0), sr);
        const auto quiet = inv::silenceAfterEnd(withNoise(-95.0), sr);
        CHECK(loud.finalWindowRmsDb == Catch::Approx(-80.0).margin(0.01));
        CHECK(quiet.finalWindowRmsDb == Catch::Approx(-95.0).margin(0.01));
        CHECK(!loud.ok());
        CHECK(quiet.ok());
        // The peak rule alone: a single -70 dBFS click early in the continuation fails it.
        std::vector<float> click(cont, 0.0f);
        click[100] = static_cast<float>(std::pow(10.0, -70.0 / 20.0));
        CHECK(!inv::silenceAfterEnd(click, sr).ok());
    }
    SECTION("end click: a last sample of 0.5 fails") {
        std::vector<float> x(n, 0.0f);
        x.back() = 0.5f;
        CHECK(!(inv::endSample(x) < inv::kEndSampleLimit));
        x.back() = 1e-4f;
        CHECK(inv::endSample(x) < inv::kEndSampleLimit);
    }
    SECTION("pre-fade window: a live 100 ms tail fails the decay rule") {
        std::vector<float> x(28800, 0.0f);
        const auto nz = noiseAtRms(4800, -60.0, 3);
        std::copy(nz.begin(), nz.end(), x.end() - 5040);
        CHECK(!(inv::preFadeRmsDb(x, sr) < inv::kSilenceRmsDb));
        std::vector<float> dead(28800, 0.0f);
        CHECK(inv::preFadeRmsDb(dead, sr) < inv::kSilenceRmsDb);
    }
    SECTION("an all-zero buffer passes every rule") {
        const std::vector<float> zeros(n, 0.0f);
        CHECK(inv::allFinite(zeros));
        CHECK(inv::maxAbs(zeros) < inv::kBoundedBelow);
        CHECK(inv::dcAfter100ms(zeros, sr) < inv::kDcLimit);
        CHECK(inv::silenceAfterEnd(std::vector<float>(inv::continuationSamples(sr), 0.0f), sr).ok());
        CHECK(inv::endSample(zeros) < inv::kEndSampleLimit);
        CHECK(inv::preFadeRmsDb(zeros, sr) < inv::kSilenceRmsDb);
    }
}

// ------------------------------------------------------------------------------------------------ fuzz

TEST_CASE("random whole-registry presets keep the invariants", "[p1-eng-008][fuzz]") {
    const std::uint32_t seed = [] {
        const char* s = std::getenv("KM_FUZZ_SEED");
        return s ? static_cast<std::uint32_t>(std::strtoul(s, nullptr, 10)) : 1u;
    }();
    INFO("seed " << seed << " (set KM_FUZZ_SEED to repeat)");
    std::printf("[p1-eng-008][fuzz] seed %u\n", seed);
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    const auto& reg = km::engine::ParamRegistry::instance();
    ReferenceRenderer rr;
    for (int iter = 0; iter < 24; ++iter) {
        ParamValues v;
        for (std::size_t i = 0; i < reg.size(); ++i) {
            const auto& s = reg[i];
            float x = s.min + unit(rng) * (s.max - s.min);
            if (s.type == km::engine::ParamType::Bool) x = unit(rng) < 0.35f ? 1.0f : 0.0f;
            v.setAt(i, x);
        }
        v.set(km::engine::pid::kVoiceLengthSec, 0.3f);
        const int note = kNotes[rng() % kNotes.size()];
        const Delivered d = renderReference(rr, v, note, 127, 150.0, 48000.0, true);
        REQUIRE(d.ok);
        const bool finite = inv::allFinite(d.x);
        const double peak = inv::maxAbs(d.x);
        const double dc = inv::dcAfter100ms(d.x, 48000.0);
        const auto s = inv::silenceAfterEnd(referenceContinuation(v, note, 127, 150.0, 48000.0, d.report.lengthSamples), 48000.0);
        const bool good = finite && peak < inv::kBoundedBelow && dc < inv::kDcLimit && s.ok();
        INFO("iteration " << iter << " note " << note << " finite " << finite << " peak " << peak << " dc " << dc << " tailRms "
                          << s.finalWindowRmsDb << " tailPeak " << s.peakDb);
        if (!good) {
            km::engine::Preset p;
            p.values = v;
            const auto path = std::filesystem::temp_directory_path() / ("km_fuzz_fail_seed" + std::to_string(seed) + "_iter" + std::to_string(iter) + ".json");
            km::engine::savePresetFile(path, p);
            std::printf("fuzz failure: seed %u iteration %d note %d preset written to %s\n", seed, iter, note, path.string().c_str());
        }
        CHECK(finite);
        CHECK(peak < inv::kBoundedBelow);
        CHECK(dc < inv::kDcLimit);
        CHECK(s.ok());
    }
}
