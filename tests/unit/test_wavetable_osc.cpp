// P1-DSP-005 mip-mapped wavetable oscillator (contract docs/contracts/P1-DSP-005.md, DECISIONS
// D-200 to D-203). Tables are synthetic: built in the test from closed-form harmonic amplitudes or
// sampled closed-form single cycles (rule 1: no library audio).
// Aliasing is measured as in D-017: coherent sampling (fundamental on an odd bin of a 16384-point
// frame, rectangular window), every non-harmonic bin from 1 Hz to 20 kHz (or Nyquist) counted,
// sine referenced, in dBFS. Tag [sweep] puts those tests in the ctest label "aliasing".
#include "dsp/Wavetable.h"
#include "dsp/WavetableOscillator.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <limits>
#include <numbers>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr std::size_t kAliasFrame = 16384;
constexpr std::size_t kAliasSettle = 8192;
constexpr double kGateDbfs = -70.0;

// ---- synthetic tables ------------------------------------------------------------------------

/// Saw 2t - 1 on [0, 1): -(2 / pi) sum sin(2 pi k t) / k (in phase with Oscillator's saw).
Wavetable sawTable(std::size_t harmonics = Wavetable::kMaxHarmonics) {
    std::vector<double> s(harmonics), c(harmonics, 0.0);
    for (std::size_t k = 1; k <= harmonics; ++k) s[k - 1] = -(2.0 / kPi) / static_cast<double>(k);
    Wavetable t;
    REQUIRE(t.buildFromHarmonics(s, c, 1));
    return t;
}

/// Square, +1 on [0, 0.5): (4 / pi) sum over odd k of sin(2 pi k t) / k.
void appendSquare(std::vector<double>& s, std::vector<double>& c, std::size_t harmonics) {
    for (std::size_t k = 1; k <= harmonics; ++k) {
        s.push_back(k % 2 == 1 ? (4.0 / kPi) / static_cast<double>(k) : 0.0);
        c.push_back(0.0);
    }
}

Wavetable squareTable() {
    std::vector<double> s, c;
    appendSquare(s, c, Wavetable::kMaxHarmonics);
    Wavetable t;
    REQUIRE(t.buildFromHarmonics(s, c, 1));
    return t;
}

/// Two frames: saw at position 0, square at position 1.
Wavetable sawToSquareTable() {
    const std::size_t k = Wavetable::kMaxHarmonics;
    std::vector<double> s, c;
    for (std::size_t i = 1; i <= k; ++i) {
        s.push_back(-(2.0 / kPi) / static_cast<double>(i));
        c.push_back(0.0);
    }
    appendSquare(s, c, k);
    Wavetable t;
    REQUIRE(t.buildFromHarmonics(s, c, 2));
    return t;
}

/// The "smooth table" of the acceptance text: 8 frames morphing from a sine (u = 0) to
/// 0.7 sin(th) + 0.35 sin(2 th + 0.3) + 0.15 cos(3 th) (u = 1), linearly in u = frame / 7.
constexpr std::size_t kSmoothFrames = 8;
Wavetable smoothTable() {
    constexpr std::size_t kH = 3;
    std::vector<double> s(kSmoothFrames * kH, 0.0), c(kSmoothFrames * kH, 0.0);
    for (std::size_t f = 0; f < kSmoothFrames; ++f) {
        const double u = static_cast<double>(f) / static_cast<double>(kSmoothFrames - 1);
        s[f * kH + 0] = (1.0 - u) + u * 0.7;
        s[f * kH + 1] = u * 0.35 * std::cos(0.3);
        c[f * kH + 1] = u * 0.35 * std::sin(0.3);
        c[f * kH + 2] = u * 0.15;
    }
    Wavetable t;
    REQUIRE(t.buildFromHarmonics(s, c, kSmoothFrames));
    return t;
}

// ---- rendering helpers -------------------------------------------------------------------------

/// Constant frequency (double, exact coherent frequency), constant position.
std::vector<float> renderConst(const Wavetable& t, double sr, double hz, std::size_t n, double startPhase = 0.0,
                               float position = 0.0f) {
    WavetableOscillator o;
    o.prepare(sr, 512);
    o.setTable(&t);
    o.setStartPhase(startPhase);
    o.setPosition(position);
    o.noteOn();
    std::vector<float> out(n);
    o.process(hz, out.data(), n);
    return out;
}

/// Odd analysis bin closest to hz (aliases of an odd bin never land on harmonic bins, D-017).
std::size_t oddBin(double hz, double sr) {
    auto b = static_cast<std::size_t>(std::lround(hz * static_cast<double>(kAliasFrame) / sr));
    if (b % 2 == 0) ++b;
    return b;
}

double coherentHz(std::size_t bin, double sr) { return static_cast<double>(bin) * sr / static_cast<double>(kAliasFrame); }

double aliasedDbfs(const Wavetable& t, double sr, std::size_t bin, double startPhase = 0.0, float position = 0.0f) {
    const auto x = renderConst(t, sr, coherentHz(bin, sr), kAliasSettle + kAliasFrame, startPhase, position);
    return km::test::aliasedEnergyDbfs(x.data() + kAliasSettle, kAliasFrame, bin, sr, std::min(20000.0, 0.5 * sr));
}

/// Tones a 1/perOctave octave apart from 100 Hz up to 10 kHz, plus 10 kHz itself.
std::vector<double> sweepTones(int perOctave) {
    std::vector<double> f;
    for (int i = 0;; ++i) {
        const double hz = 100.0 * std::pow(2.0, static_cast<double>(i) / perOctave);
        if (hz >= 10000.0) break;
        f.push_back(hz);
    }
    f.push_back(10000.0);
    return f;
}

double maxStep(const std::vector<float>& y) {
    double m = 0.0;
    for (std::size_t i = 1; i < y.size(); ++i) m = std::max(m, std::abs(static_cast<double>(y[i]) - y[i - 1]));
    return m;
}

/// Additive saw on the oscillator's phase law (phase in cycles, advanced by f / fs per sample in
/// double, wrapped to [0, 1)): ideal harmonics at unit gain up to fullHz, raised-cosine taper to 0
/// over the next 600 Hz.
std::vector<double> additiveSaw(const std::vector<float>& f, double sr, double fullHz) {
    std::vector<double> y(f.size());
    const double topHz = fullHz + 600.0;
    double p = 0.0;
    for (std::size_t n = 0; n < f.size(); ++n) {
        const double fn = static_cast<double>(f[n]);
        const double theta = 2.0 * kPi * p;
        const double c2 = 2.0 * std::cos(theta);
        double sPrev = 0.0, s = std::sin(theta); // sin(k theta) by the Chebyshev recurrence
        double acc = 0.0;
        for (int k = 1; k * fn < topHz; ++k) {
            const double fk = k * fn;
            const double g = fk <= fullHz ? 1.0 : 0.5 * (1.0 + std::cos(kPi * (fk - fullHz) / 600.0));
            acc -= (2.0 / kPi) * g * s / k;
            const double sNext = c2 * s - sPrev;
            sPrev = s;
            s = sNext;
        }
        y[n] = acc;
        p += std::min(fn / sr, 0.5);
        p -= std::floor(p);
    }
    return y;
}

/// Worst per-frame level (dBFS, sine referenced) of osc - ref: 1024-point Blackman-Harris frames,
/// hop 512, bins from 20 Hz to bandTopHz.
double worstFrameErrorDbfs(const std::vector<float>& osc, const std::vector<double>& ref, double sr, double bandTopHz,
                           std::size_t* worstAt) {
    constexpr std::size_t kN = 1024;
    std::vector<double> win(kN);
    double sumW2 = 0.0;
    for (std::size_t i = 0; i < kN; ++i) {
        const double t = 2.0 * kPi * static_cast<double>(i) / static_cast<double>(kN);
        win[i] = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t);
        sumW2 += win[i] * win[i];
    }
    const auto lo = static_cast<std::size_t>(std::ceil(20.0 * kN / sr));
    const auto hi = static_cast<std::size_t>(bandTopHz * kN / sr);
    double worst = -400.0;
    std::vector<std::complex<double>> a(kN);
    for (std::size_t start = 0; start + kN <= osc.size(); start += kN / 2) {
        for (std::size_t i = 0; i < kN; ++i) a[i] = (static_cast<double>(osc[start + i]) - ref[start + i]) * win[i];
        km::test::fftInPlace(a);
        double e = 0.0;
        for (std::size_t k = lo; k <= hi; ++k) e += std::norm(a[k]);
        const double dbfs = 10.0 * std::log10(std::max(4.0 * e / (static_cast<double>(kN) * sumW2), 1e-30));
        if (dbfs > worst) {
            worst = dbfs;
            *worstAt = start;
        }
    }
    return worst;
}

/// Kick-like pitch curve: exponential from 5 kHz to 40 Hz in 30 ms, then 40 Hz.
std::vector<float> kickSweep(double sr, std::size_t n) {
    std::vector<float> f(n);
    const double ns = 0.03 * sr;
    for (std::size_t i = 0; i < n; ++i) {
        const double u = std::min(static_cast<double>(i) / ns, 1.0);
        f[i] = static_cast<float>(40.0 * std::pow(5000.0 / 40.0, 1.0 - u));
    }
    return f;
}

} // namespace

// ---- acceptance: aliasing ----------------------------------------------------------------------

TEST_CASE("P1-DSP-005 acceptance: wavetable saw stepped sweep 100 Hz to 10 kHz aliases below -70 dBFS",
          "[wavetable][aliasing][sweep][p1-dsp-005]") {
    constexpr double sr = 48000.0;
    const Wavetable saw = sawTable();
    const auto tones = sweepTones(12);
    REQUIRE(tones.size() == 81);
    for (const double phase : {0.0, 0.3}) {
        double worst = -400.0, worstHz = 0.0;
        for (const double hz : tones) {
            const std::size_t bin = oddBin(hz, sr);
            const double db = aliasedDbfs(saw, sr, bin, phase);
            INFO("saw " << coherentHz(bin, sr) << " Hz, start phase " << phase << ": " << db << " dBFS");
            CHECK(db < kGateDbfs);
            if (db > worst) {
                worst = db;
                worstHz = coherentHz(bin, sr);
            }
        }
        std::printf("P1-DSP-005 wavetable saw 100 Hz to 10 kHz at 48 kHz, start phase %.1f: worst aliased %.1f dBFS "
                    "at %.1f Hz (gate -70)\n",
                    phase, worst, worstHz);
    }
}

TEST_CASE("P1-DSP-005 acceptance: continuous wavetable saw sweep 100 Hz to 10 kHz matches the additive reference",
          "[wavetable][aliasing][sweep][p1-dsp-005]") {
    // Exponential sweep in 2 s, per-sample frequency. Every in-band deviation from the ideal
    // band-limited saw (aliases, zipper at mip changes, passband error) counts.
    struct Case {
        double sr, fullHz, bandTopHz;
    };
    const Wavetable saw = sawTable();
    for (const Case c : {Case{44100.0, 16800.0, 14000.0}, Case{48000.0, 19500.0, 16000.0},
                         Case{96000.0, 19500.0, 16000.0}}) {
        const auto n = static_cast<std::size_t>(2.0 * c.sr);
        std::vector<float> f(n);
        for (std::size_t i = 0; i < n; ++i)
            f[i] = static_cast<float>(100.0 * std::exp(std::log(100.0) * static_cast<double>(i) / static_cast<double>(n - 1)));
        WavetableOscillator o;
        o.prepare(c.sr, 512);
        o.setTable(&saw);
        o.noteOn();
        std::vector<float> y(n);
        o.process(f.data(), y.data(), n);
        const auto ref = additiveSaw(f, c.sr, c.fullHz);
        std::size_t at = 0;
        const double db = worstFrameErrorDbfs(y, ref, c.sr, c.bandTopHz, &at);
        std::printf("P1-DSP-005 continuous saw sweep at %.1f kHz: worst in-band error %.1f dBFS at %.0f Hz (gate -70)\n",
                    c.sr / 1000.0, db, static_cast<double>(f[std::min(at + 512, n - 1)]));
        INFO(c.sr << " Hz: " << db << " dBFS");
        CHECK(db < kGateDbfs);
    }
}

TEST_CASE("wavetable aliasing stays below -70 dBFS across rates, tables and positions",
          "[wavetable][aliasing][sweep][p1-dsp-005]") {
    const Wavetable saw = sawTable();
    const Wavetable square = squareTable();
    const Wavetable morph = sawToSquareTable();
    struct Case {
        const char* name;
        const Wavetable* table;
        double sr;
        float position;
    };
    const Case cases[] = {{"saw", &saw, 44100.0, 0.0f},          {"saw", &saw, 88200.0, 0.0f},
                          {"saw", &saw, 96000.0, 0.0f},          {"saw", &saw, 192000.0, 0.0f},
                          {"square", &square, 48000.0, 0.0f},    {"saw-to-square", &morph, 48000.0, 0.5f},
                          {"saw-to-square", &morph, 44100.0, 0.5f}};
    const auto tones = sweepTones(6);
    for (const Case& c : cases) {
        double worst = -400.0, worstHz = 0.0;
        for (const double hz : tones) {
            const std::size_t bin = oddBin(hz, c.sr);
            const double db = aliasedDbfs(*c.table, c.sr, bin, 0.0, c.position);
            INFO(c.name << " at position " << c.position << ", " << coherentHz(bin, c.sr) << " Hz / " << c.sr
                        << " Hz: " << db << " dBFS");
            CHECK(db < kGateDbfs);
            if (db > worst) {
                worst = db;
                worstHz = coherentHz(bin, c.sr);
            }
        }
        std::printf("P1-DSP-005 %s at position %.1f, %.1f kHz: worst aliased %.1f dBFS at %.1f Hz (gate -70)\n", c.name,
                    static_cast<double>(c.position), c.sr / 1000.0, worst, worstHz);
    }
}

// ---- acceptance: click-free position sweep ------------------------------------------------------

TEST_CASE("P1-DSP-005 acceptance: table position 0 to 1 sweep is click-free", "[wavetable][p1-dsp-005]") {
    const Wavetable t = smoothTable();
    for (const double sr : {44100.0, 48000.0}) {
        for (const float hz : {55.0f, 110.0f}) {
            const auto n = static_cast<std::size_t>(0.2 * sr);
            const auto n0 = static_cast<std::size_t>(0.02 * sr);
            const std::vector<float> f(n, hz);
            auto fresh = [&](WavetableOscillator& o) {
                o.prepare(sr, 512);
                o.setTable(&t);
                o.setPosition(0.0f);
                o.noteOn();
            };
            // Per-sample position ramps 0 to 1 (automation-lane form, unsmoothed).
            for (const double rampSec : {0.05, 0.005}) {
                const double len = rampSec * sr;
                std::vector<float> pos(n);
                for (std::size_t i = 0; i < n; ++i)
                    pos[i] = static_cast<float>(std::clamp((static_cast<double>(i) - static_cast<double>(n0)) / len, 0.0, 1.0));
                WavetableOscillator o;
                fresh(o);
                std::vector<float> y(n);
                o.process(f.data(), pos.data(), y.data(), n);
                const double step = maxStep(y);
                std::printf("P1-DSP-005 position ramp %.0f ms, %.0f Hz at %.1f kHz: max step %.4f (gate 0.05)\n",
                            rampSec * 1000.0, static_cast<double>(hz), sr / 1000.0, step);
                INFO("ramp " << rampSec << " s, " << hz << " Hz at " << sr << ": " << step);
                CHECK(step < 0.05);
                CHECK(km::test::allFinite(y));
            }
            // setPosition(1) from 0 in one call: the slew makes it click-free.
            {
                WavetableOscillator o;
                fresh(o);
                std::vector<float> y(n);
                o.process(f.data(), y.data(), n0);
                o.setPosition(1.0f);
                o.process(f.data() + n0, y.data() + n0, n - n0);
                const double step = maxStep(y);
                std::printf("P1-DSP-005 setPosition jump 0 to 1, %.0f Hz at %.1f kHz: max step %.4f (gate 0.05)\n",
                            static_cast<double>(hz), sr / 1000.0, step);
                INFO("setPosition jump, " << hz << " Hz at " << sr << ": " << step);
                CHECK(step < 0.05);
            }
            // setPosition stepped every 64 samples along 0 to 1 over 100 ms (block-rate automation).
            {
                WavetableOscillator o;
                fresh(o);
                std::vector<float> y(n);
                for (std::size_t i = 0; i < n; i += 64) {
                    o.setPosition(static_cast<float>(std::min(1.0, static_cast<double>(i) / (0.1 * sr))));
                    o.process(f.data() + i, y.data() + i, std::min<std::size_t>(64, n - i));
                }
                const double step = maxStep(y);
                std::printf("P1-DSP-005 setPosition per 64 samples, %.0f Hz at %.1f kHz: max step %.4f (gate 0.05)\n",
                            static_cast<double>(hz), sr / 1000.0, step);
                INFO("block-rate setPosition, " << hz << " Hz at " << sr << ": " << step);
                CHECK(step < 0.05);
            }
            // Control: an unsmoothed one-sample jump 0 to 1 does step by more than 0.05, so the
            // measurement can see a click in this table.
            {
                std::vector<float> pos(n, 0.0f);
                std::fill(pos.begin() + static_cast<std::ptrdiff_t>(n0), pos.end(), 1.0f);
                WavetableOscillator o;
                fresh(o);
                std::vector<float> y(n);
                o.process(f.data(), pos.data(), y.data(), n);
                INFO("control jump, " << hz << " Hz at " << sr << ": " << maxStep(y));
                CHECK(maxStep(y) > 0.05);
            }
        }
    }
}

// ---- supporting: passband and closed forms -----------------------------------------------------

TEST_CASE("wavetable passband has unit gain below fPass", "[wavetable][p1-dsp-005]") {
    const Wavetable saw = sawTable();
    struct Case {
        double sr, edgeHz;
    };
    for (const Case c : {Case{44100.0, 16500.0}, Case{48000.0, 19000.0}, Case{96000.0, 30000.0}}) {
        const std::size_t bin = oddBin(1000.0, c.sr);
        const double hz = coherentHz(bin, c.sr);
        const auto x = renderConst(saw, c.sr, hz, kAliasSettle + kAliasFrame);
        const auto p = km::test::coherentPowerDbfsLinear(x.data() + kAliasSettle, kAliasFrame);
        double worst = 0.0;
        int checked = 0;
        for (int k = 1; k * hz < c.edgeHz; ++k) {
            const double amp = std::sqrt(p[static_cast<std::size_t>(k) * bin]);
            const double errDb = 20.0 * std::log10(amp / ((2.0 / kPi) / k));
            INFO("harmonic " << k << " at " << k * hz << " Hz / " << c.sr << ": " << errDb << " dB");
            CHECK(std::abs(errDb) < 0.01);
            worst = std::max(worst, std::abs(errDb));
            ++checked;
        }
        CHECK(checked >= 16);
        std::printf("P1-DSP-005 passband at %.1f kHz: %d harmonics below %.1f kHz, worst gain error %.5f dB\n",
                    c.sr / 1000.0, checked, c.edgeHz / 1000.0, worst);
    }
}

TEST_CASE("single-frame sine table reproduces the closed-form sine", "[wavetable][p1-dsp-005]") {
    Wavetable t;
    REQUIRE(t.buildFromHarmonics(std::vector<double>{1.0}, std::vector<double>{0.0}, 1));
    for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (const double hz : {55.0, 440.0, 3000.0, 12000.0}) {
            const auto y = renderConst(t, sr, hz, 4096, 0.25);
            double p = 0.25, err = 0.0;
            for (const float v : y) {
                err = std::max(err, std::abs(static_cast<double>(v) - std::sin(2.0 * kPi * p)));
                p += hz / sr;
                p -= std::floor(p);
            }
            INFO(hz << " Hz at " << sr << ": max error " << err);
            CHECK(err < 2e-5);
        }
    }
}

TEST_CASE("table position blends adjacent frames linearly", "[wavetable][p1-dsp-005]") {
    // Frames: sin(th), 0.5 sin(2 th), 0.25 cos(3 th).
    const std::vector<double> s = {1.0, 0.0, 0.0, 0.0, 0.5, 0.0, 0.0, 0.0, 0.0};
    const std::vector<double> c = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.25};
    Wavetable t;
    REQUIRE(t.buildFromHarmonics(s, c, 3));
    REQUIRE(t.frameCount() == 3);
    constexpr double sr = 48000.0, hz = 220.0;
    for (const float pos : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const double fpos = static_cast<double>(pos) * 2.0;
        const double w0 = std::max(0.0, 1.0 - fpos), w2 = std::max(0.0, fpos - 1.0), w1 = 1.0 - w0 - w2;
        for (const int form : {0, 1}) {
            std::vector<float> y(2048);
            WavetableOscillator o;
            o.prepare(sr, 512);
            o.setTable(&t);
            o.setPosition(pos);
            o.noteOn();
            if (form == 0) {
                o.process(hz, y.data(), y.size());
            } else {
                const std::vector<float> f(y.size(), static_cast<float>(hz)), pp(y.size(), pos);
                o.process(f.data(), pp.data(), y.data(), y.size());
            }
            double p = 0.0, err = 0.0;
            for (const float v : y) {
                const double th = 2.0 * kPi * p;
                const double ref = w0 * std::sin(th) + w1 * 0.5 * std::sin(2.0 * th) + w2 * 0.25 * std::cos(3.0 * th);
                err = std::max(err, std::abs(static_cast<double>(v) - ref));
                p += static_cast<double>(static_cast<float>(hz)) / sr;
                p -= std::floor(p);
            }
            INFO("position " << pos << ", form " << form << ": max error " << err);
            CHECK(err < 2e-5);
        }
    }
}

// ---- supporting: builder -----------------------------------------------------------------------

TEST_CASE("frames built from samples lose their DC and match the harmonic build", "[wavetable][p1-dsp-005]") {
    constexpr std::size_t kLen = 2048;
    std::vector<float> frame(kLen);
    for (std::size_t i = 0; i < kLen; ++i) {
        const double th = 2.0 * kPi * static_cast<double>(i) / kLen;
        frame[i] = static_cast<float>(0.5 + std::sin(th) + 0.3 * std::cos(5.0 * th));
    }
    Wavetable fromFrames, fromHarmonics;
    REQUIRE(fromFrames.buildFromFrames(frame, kLen));
    REQUIRE(fromHarmonics.buildFromHarmonics(std::vector<double>{1.0, 0.0, 0.0, 0.0, 0.0},
                                             std::vector<double>{0.0, 0.0, 0.0, 0.0, 0.3}, 1));
    for (const double hz : {55.0, 440.0, 2000.0}) {
        const auto a = renderConst(fromFrames, 48000.0, hz, 48000);
        const auto b = renderConst(fromHarmonics, 48000.0, hz, 48000);
        double diff = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i) diff = std::max(diff, std::abs(static_cast<double>(a[i]) - b[i]));
        INFO(hz << " Hz: max difference " << diff << ", mean " << km::test::mean(a));
        CHECK(diff < 1e-5);
        CHECK(std::abs(km::test::mean(a)) < 1e-3);
    }
}

TEST_CASE("wavetable builder rejects invalid input and stays within its memory budget", "[wavetable][p1-dsp-005]") {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    Wavetable t;
    auto expectRejected = [&](bool ok) {
        CHECK_FALSE(ok);
        CHECK(t.empty());
        CHECK(t.levelCount() == 0);
        CHECK(t.frameCount() == 0);
    };
    // Valid first, so each rejection is also seen to clear a built table.
    auto rebuild = [&] { REQUIRE(t.buildFromHarmonics(std::vector<double>{1.0}, std::vector<double>{0.0}, 1)); };

    rebuild();
    expectRejected(t.buildFromHarmonics(std::vector<double>{1.0}, std::vector<double>{0.0}, 0));
    rebuild();
    expectRejected(t.buildFromHarmonics(std::vector<double>(65, 1.0), std::vector<double>(65, 0.0), 65));
    rebuild();
    expectRejected(t.buildFromHarmonics(std::vector<double>{1.0, 1.0}, std::vector<double>{0.0}, 1));
    rebuild();
    expectRejected(t.buildFromHarmonics(std::vector<double>{1.0, 1.0, 1.0}, std::vector<double>{0.0, 0.0, 0.0}, 2));
    rebuild();
    expectRejected(t.buildFromHarmonics(std::vector<double>{}, std::vector<double>{}, 1));
    rebuild();
    expectRejected(t.buildFromHarmonics(std::vector<double>{nan}, std::vector<double>{0.0}, 1));
    rebuild();
    expectRejected(t.buildFromFrames(std::vector<float>(6, 0.5f), 3));
    rebuild();
    expectRejected(t.buildFromFrames(std::vector<float>(12, 0.5f), 6));
    rebuild();
    expectRejected(t.buildFromFrames(std::vector<float>(2, 0.5f), 2));
    rebuild();
    expectRejected(t.buildFromFrames(std::vector<float>(16384, 0.5f), 16384));
    rebuild();
    expectRejected(t.buildFromFrames(std::vector<float>(24, 0.5f), 16));
    rebuild();
    expectRejected(t.buildFromFrames(std::vector<float>{}, 16));
    rebuild();
    expectRejected(t.buildFromFrames(std::vector<float>(65 * 16, 0.5f), 16));
    rebuild();
    std::vector<float> withNan(16, 0.5f);
    withNan[3] = std::numeric_limits<float>::quiet_NaN();
    expectRejected(t.buildFromFrames(withNan, 16));

    // Harmonics above kMaxHarmonics are dropped, not rejected.
    REQUIRE(t.buildFromHarmonics(std::vector<double>(2000, 0.001), std::vector<double>(2000, 0.0), 1));
    CHECK(t.levelCount() == Wavetable::kLevelCount);
    CHECK(Wavetable::kLevelCount == 36);
    CHECK(t.level(0).harmonics == 1024);
    CHECK(t.level(0).length == 4096);
    CHECK(t.level(34).harmonics == 1);
    CHECK(t.level(34).length == 32);
    CHECK(t.level(35).harmonics == 0);
    for (std::size_t j = 0; j + 1 < Wavetable::kLevelCount; ++j) {
        INFO("level " << j);
        const auto& l = t.level(j);
        CHECK(l.length >= 4 * static_cast<std::size_t>(l.harmonics));
        CHECK((l.length & (l.length - 1)) == 0);
        CHECK(l.stride == l.length + Wavetable::kGuardBefore + Wavetable::kGuardAfter);
    }

    // A full 64-frame, 1024-harmonic table: BRIEF 9b memory (64 MB per instance incl. 32 MB cache).
    std::vector<double> s(64 * 1024), c(64 * 1024, 0.0);
    for (std::size_t i = 0; i < s.size(); ++i) s[i] = 1.0 / static_cast<double>(1 + i % 1024);
    REQUIRE(t.buildFromHarmonics(s, c, 64));
    std::printf("P1-DSP-005 64-frame table: %.2f MB\n", static_cast<double>(t.memoryBytes()) / (1024.0 * 1024.0));
    CHECK(t.memoryBytes() > 0);
    CHECK(t.memoryBytes() <= 9u * 1024u * 1024u);
}

// ---- supporting: determinism, block size, robustness -------------------------------------------

TEST_CASE("wavetable oscillator restarts bit-identically on note-on", "[wavetable][determinism][p1-dsp-005]") {
    const Wavetable t = sawToSquareTable();
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        const auto f = kickSweep(sr, 4096);
        WavetableOscillator o;
        o.prepare(sr, 512);
        o.setTable(&t);
        o.setStartPhase(0.3);
        auto hit = [&] {
            o.setPosition(0.4f);
            o.noteOn();
            o.setPosition(0.8f); // a position ramp inside the note
            std::vector<float> y(f.size());
            o.process(f.data(), y.data(), y.size());
            return y;
        };
        const auto a = hit();
        // Arbitrary advance with other frequencies and positions.
        std::vector<float> junk(1234);
        o.setPosition(0.05f);
        o.process(777.7, junk.data(), junk.size());
        const std::vector<float> f2(333, 3210.0f), p2(333, 0.9f);
        o.process(f2.data(), p2.data(), junk.data(), f2.size());
        const auto b = hit();
        INFO(sr);
        CHECK(a == b);
    }
}

TEST_CASE("wavetable oscillator output is block-size independent", "[wavetable][p1-dsp-005]") {
    const Wavetable t = sawToSquareTable();
    for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        const auto f = kickSweep(sr, 8192);
        std::vector<float> pos(f.size());
        for (std::size_t i = 0; i < pos.size(); ++i) pos[i] = 0.5f + 0.5f * static_cast<float>(std::sin(0.001 * static_cast<double>(i)));
        for (const int form : {0, 1, 2}) {
            auto run = [&](std::size_t block) {
                WavetableOscillator o;
                o.prepare(sr, static_cast<int>(block));
                o.setTable(&t);
                o.setStartPhase(0.3);
                o.setPosition(0.2f);
                o.noteOn();
                o.setPosition(0.9f);
                std::vector<float> y(f.size());
                for (std::size_t i = 0; i < f.size(); i += block) {
                    const std::size_t m = std::min(block, f.size() - i);
                    if (form == 0) o.process(f.data() + i, y.data() + i, m);
                    if (form == 1) o.process(1234.5, y.data() + i, m);
                    if (form == 2) o.process(f.data() + i, pos.data() + i, y.data() + i, m);
                }
                return y;
            };
            const auto whole = run(f.size());
            for (const std::size_t block : {1u, 17u, 64u, 1031u}) {
                INFO("form " << form << ", block " << block << " at " << sr);
                CHECK(run(block) == whole);
            }
        }
    }
}

TEST_CASE("wavetable oscillator stays finite and bounded for extreme inputs", "[wavetable][robustness][p1-dsp-005]") {
    const Wavetable saw = sawTable();
    const Wavetable morph = sawToSquareTable();
    const float inf = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float freqs[] = {0.0f, 1e-30f, 1e-40f, 1e-3f, 20.0f, 5000.0f, 24000.0f, 1e6f, -1e6f, nan, inf, -inf};
    const float positions[] = {0.0f, 0.5f, 1.0f, nan, -1.0f, 2.0f, inf, -inf};
    for (const double sr : {44100.0, 48000.0, 192000.0}) {
        for (const Wavetable* t : {&saw, &morph}) {
            for (const float hz : freqs) {
                for (const float pos : positions) {
                    const std::vector<float> f(2048, hz), p(2048, pos);
                    std::vector<float> a(2048), b(2048);
                    WavetableOscillator o;
                    o.prepare(sr, 512);
                    o.setTable(t);
                    o.setPosition(pos);
                    o.noteOn();
                    o.process(f.data(), a.data(), a.size());
                    o.process(f.data(), p.data(), b.data(), b.size());
                    // D-228 (approved 2026-12-17): where the table plays a pure square (positions 1, 2 and
                    // inf of the saw-to-square table) the bound is the band-limited square's 4 / pi + 1e-3.
                    const bool pureSquare = t == &morph && pos >= 1.0f;
                    const float bound = pureSquare ? static_cast<float>(4.0 / std::numbers::pi + 1e-3) : 1.2f;
                    INFO(hz << " Hz, position " << pos << " at " << sr << ", bound " << bound);
                    CHECK(km::test::allFinite(a));
                    CHECK(km::test::allFinite(b));
                    CHECK(km::test::peakAbs(a) <= bound);
                    CHECK(km::test::peakAbs(b) <= bound);
                }
            }
        }
    }

    SECTION("NaN frequency holds the phase") {
        WavetableOscillator o;
        o.prepare(48000.0, 512);
        o.setTable(&saw);
        o.noteOn();
        std::vector<float> y(100);
        o.process(440.0, y.data(), y.size());
        const double before = o.phase();
        const std::vector<float> f(64, nan);
        o.process(f.data(), y.data(), f.size());
        CHECK(o.phase() == before);
        CHECK(km::test::allFinite(y));
    }

    SECTION("no table or an empty table renders silence") {
        const Wavetable empty;
        for (const Wavetable* t : {static_cast<const Wavetable*>(nullptr), &empty}) {
            WavetableOscillator o;
            o.prepare(48000.0, 512);
            o.setTable(t);
            o.noteOn();
            std::vector<float> y(256, 1.0f);
            o.process(440.0, y.data(), y.size());
            CHECK(km::test::peakAbs(y) == 0.0f);
        }
    }
}

TEST_CASE("wavetable saw stays bounded and DC free over 10 s", "[wavetable][p1-dsp-005]") {
    const Wavetable saw = sawTable();
    constexpr double sr = 48000.0;
    WavetableOscillator o;
    o.prepare(sr, 512);
    o.setTable(&saw);
    o.noteOn();
    std::vector<float> y(static_cast<std::size_t>(10.0 * sr));
    for (std::size_t i = 0; i < y.size(); i += 512) o.process(55.0, y.data() + i, std::min<std::size_t>(512, y.size() - i));
    CHECK(km::test::allFinite(y));
    CHECK(km::test::peakAbs(y) <= 1.2f);
    CHECK(std::abs(km::test::mean(y)) < 1e-3);
}
