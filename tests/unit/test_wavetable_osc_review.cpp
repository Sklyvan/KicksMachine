// P1-DSP-005 review-fix acceptance tests (PR 22 review, DECISIONS D-228). Written before the fixes
// (D-226 process), adversarial rather than shaped like the design:
//   1. kick-sweep gate against a reference that does NOT gate harmonics by instantaneous frequency
//      (continuous-time waveform synthesised at 8x on the oscillator's own phase law, fixed
//      40 to 60 kHz taper), 1024-sample worst frame; faster sweeps are report-only (D-228);
//   2. output peak bounds from a dense frequency scan and the robustness rows at start phase 0.25:
//      square <= 4 / pi + 1e-3 (D-197), saw <= 1.2;
//   3. unit gain of harmonics 2 to 4 below fPass at 44.1 and 48 kHz (contract band limit);
//   4. prepare() with a non-finite, zero or negative sample rate, then process().
// Tables are synthetic closed forms (rule 1). The existing test file is untouched.
#include "dsp/Oscillator.h"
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
#include <string>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kSquareBound = 4.0 / kPi + 1e-3; // D-197, D-228
constexpr double kSawBound = 1.2;                 // D-228

enum class Wave { Saw, Square };

double harmonicAmp(Wave w, std::size_t k) {
    if (w == Wave::Saw) return -(2.0 / kPi) / static_cast<double>(k);
    return k % 2 == 1 ? (4.0 / kPi) / static_cast<double>(k) : 0.0;
}

Wavetable makeTable(Wave w) {
    std::vector<double> s(Wavetable::kMaxHarmonics), c(Wavetable::kMaxHarmonics, 0.0);
    for (std::size_t k = 1; k <= s.size(); ++k) s[k - 1] = harmonicAmp(w, k);
    Wavetable t;
    REQUIRE(t.buildFromHarmonics(s, c, 1));
    return t;
}

/// Saw at position 0, square at position 1.
Wavetable makeMorphTable() {
    std::vector<double> s, c;
    for (const Wave w : {Wave::Saw, Wave::Square})
        for (std::size_t k = 1; k <= Wavetable::kMaxHarmonics; ++k) {
            s.push_back(harmonicAmp(w, k));
            c.push_back(0.0);
        }
    Wavetable t;
    REQUIRE(t.buildFromHarmonics(s, c, 2));
    return t;
}

// ---- 1. kick sweeps against a continuous-time reference ----------------------------------------

struct Sweep {
    double f0, f1, seconds;
};

/// Phase in cycles at time t of an exponential sweep f0 to f1 over `seconds`, then held at f1.
double phiOf(const Sweep& s, double t) {
    const double l = std::log(s.f0 / s.f1);
    const double a = s.f0 * s.seconds / l;
    if (t <= s.seconds) return a * (1.0 - std::exp(-l * t / s.seconds));
    return a * (1.0 - std::exp(-l)) + s.f1 * (t - s.seconds);
}

double instFreq(const Sweep& s, double t) {
    return t <= s.seconds ? s.f0 * std::exp(-std::log(s.f0 / s.f1) * t / s.seconds) : s.f1;
}

/// 2 ms fade in, 10 ms fade out: keeps the circular DFT of the record free of edge splatter.
double fadeAt(double t, double total) {
    constexpr double tin = 0.002, tout = 0.010;
    if (t < tin) return 0.5 * (1.0 - std::cos(kPi * t / tin));
    if (t > total - tout) return 0.5 * (1.0 - std::cos(kPi * (total - t) / tout));
    return 1.0;
}

/// Fixed (time-invariant) reference filter: unit gain to `full`, raised-cosine taper to `top`.
double fixedTaper(double f, double full, double top) {
    if (f <= full) return 1.0;
    if (f >= top) return 0.0;
    return 0.5 * (1.0 + std::cos(kPi * (f - full) / (top - full)));
}

struct SweepError {
    double worst1024Dbfs = -400.0; ///< worst 1024-sample frame, sine referenced
    double worst256Dbfs = -400.0;
    double atMs = 0.0;
    double atHz = 0.0;
};

/// Renders the sweep through `render(f, y)` (per-sample frequency in, samples out) and returns the
/// in-band (20 Hz to bandTop) error against the continuous-time waveform on the same phase law.
///
/// The per-sample frequency is chosen so that the phase the oscillator accumulates equals the
/// analytic phase at every sample (to float precision of the frequency; the reference follows the
/// accumulated phase exactly). The reference is the ideal waveform synthesised at 8x the rate
/// with every harmonic at unit gain to 40 kHz and a fixed taper to 60 kHz: it does not gate or fade
/// harmonics by the instantaneous frequency, so it shares no band-limiting artifact with the
/// oscillator (the reviewer's finding: the existing additive reference does).
template <class Render>
SweepError sweepError(Wave wave, double sr, const Sweep& sw, double bandTopHz, Render&& render, double addTone = 0.0) {
    const std::size_t n = sr > 60000.0 ? 16384 : 8192;
    constexpr std::size_t m = 8;
    const double total = static_cast<double>(n) / sr;
    std::vector<float> f(n);
    std::vector<double> p(n + 1, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        f[i] = static_cast<float>((phiOf(sw, static_cast<double>(i + 1) / sr) - phiOf(sw, static_cast<double>(i) / sr)) * sr);
        p[i + 1] = p[i] + std::min(static_cast<double>(f[i]) / sr, 0.5);
    }
    std::vector<float> y(n);
    render(f, y);
    if (addTone != 0.0) // detection control: a known in-band error added to the oscillator output
        for (std::size_t i = 0; i < n; ++i) y[i] += static_cast<float>(addTone * std::sin(2.0 * kPi * 7000.0 * static_cast<double>(i) / sr));

    const std::size_t nm = n * m;
    std::vector<std::complex<double>> a(nm);
    for (std::size_t j = 0; j < nm; ++j) {
        const std::size_t i = j / m;
        const double fr = static_cast<double>(j % m) / static_cast<double>(m);
        const double t = static_cast<double>(j) / (sr * static_cast<double>(m));
        const double d0 = p[i] - phiOf(sw, static_cast<double>(i) / sr);
        const double d1 = p[i + 1] - phiOf(sw, static_cast<double>(i + 1) / sr);
        const double ph = phiOf(sw, t) + d0 + fr * (d1 - d0);
        const double fi = instFreq(sw, t);
        const std::complex<double> z1 = std::polar(1.0, 2.0 * kPi * (ph - std::floor(ph)));
        std::complex<double> z = z1;
        double acc = 0.0;
        for (std::size_t k = 1; k <= 4096 && static_cast<double>(k) * fi < 60000.0; ++k) {
            acc += fixedTaper(static_cast<double>(k) * fi, 40000.0, 60000.0) * harmonicAmp(wave, k) * z.imag();
            z *= z1;
        }
        a[j] = acc * fadeAt(t, total);
    }
    km::test::fftInPlace(a);
    std::vector<std::complex<double>> b(n);
    for (std::size_t i = 0; i < n; ++i) b[i] = static_cast<double>(y[i]) * fadeAt(static_cast<double>(i) / sr, total);
    km::test::fftInPlace(b);

    const auto lo = static_cast<std::size_t>(std::ceil(20.0 * static_cast<double>(n) / sr));
    const auto hi = static_cast<std::size_t>(bandTopHz * static_cast<double>(n) / sr);
    std::vector<std::complex<double>> spec(n, 0.0);
    for (std::size_t bin = lo; bin <= hi; ++bin) {
        const std::complex<double> e = b[bin] - a[bin] / static_cast<double>(m);
        spec[bin] = std::conj(e);
        spec[n - bin] = e;
    }
    km::test::fftInPlace(spec);
    std::vector<double> e(n);
    for (std::size_t i = 0; i < n; ++i) e[i] = spec[i].real() / static_cast<double>(n);

    SweepError r;
    auto frames = [&](std::size_t w, std::size_t hop, double& worst, bool locate) {
        for (std::size_t s0 = 0; s0 + w <= n; s0 += hop) {
            double acc = 0.0;
            for (std::size_t i = 0; i < w; ++i) acc += e[s0 + i] * e[s0 + i];
            const double db = 10.0 * std::log10(std::max(2.0 * acc / static_cast<double>(w), 1e-30));
            if (db > worst) {
                worst = db;
                if (locate) {
                    const std::size_t mid = s0 + w / 2;
                    r.atMs = 1000.0 * static_cast<double>(mid) / sr;
                    r.atHz = instFreq(sw, static_cast<double>(mid) / sr);
                }
            }
        }
    };
    frames(1024, 64, r.worst1024Dbfs, true);
    frames(256, 32, r.worst256Dbfs, false);
    return r;
}

double bandTopFor(double sr) { return sr < 46000.0 ? 14000.0 : 16000.0; }

SweepError wavetableSweep(const Wavetable& t, Wave wave, double sr, const Sweep& sw, double addTone = 0.0) {
    return sweepError(
        wave, sr, sw, bandTopFor(sr),
        [&](const std::vector<float>& f, std::vector<float>& y) {
            WavetableOscillator o;
            o.prepare(sr, 512);
            o.setTable(&t);
            o.noteOn();
            o.process(f.data(), y.data(), y.size());
        },
        addTone);
}

SweepError blepSweep(Wave wave, double sr, const Sweep& sw) {
    return sweepError(wave, sr, sw, bandTopFor(sr), [&](const std::vector<float>& f, std::vector<float>& y) {
        Oscillator o;
        o.prepare(sr, 512);
        o.setWaveform(wave == Wave::Saw ? Waveform::Saw : Waveform::Square);
        o.noteOn();
        o.process(f.data(), y.data(), y.size());
    });
}

const char* waveName(Wave w) { return w == Wave::Saw ? "saw" : "square"; }

} // namespace

TEST_CASE("P1-DSP-005 review: kick sweep 5 kHz to 40 Hz in 30 ms stays below -70 dBFS against a fixed-filter reference",
          "[wavetable][aliasing][sweep][p1-dsp-005][pr22]") {
    // D-197 kick sweep, gate -70 dBFS (the feature's acceptance figure) on the worst 1024-sample frame.
    const Wavetable saw = makeTable(Wave::Saw);
    const Wavetable square = makeTable(Wave::Square);
    const Sweep kick{5000.0, 40.0, 0.030};
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const Wave w : {Wave::Saw, Wave::Square}) {
            const auto r = wavetableSweep(w == Wave::Saw ? saw : square, w, sr, kick);
            std::printf("P1-DSP-005 kick sweep 5 kHz to 40 Hz in 30 ms, %s at %.1f kHz: worst frame %.1f dBFS (1024), "
                        "%.1f (256) at %.1f ms (f0 %.0f Hz), gate -70\n",
                        waveName(w), sr / 1000.0, r.worst1024Dbfs, r.worst256Dbfs, r.atMs, r.atHz);
            INFO(waveName(w) << " at " << sr << " Hz: " << r.worst1024Dbfs << " dBFS at " << r.atMs << " ms (f0 " << r.atHz << " Hz)");
            CHECK(r.worst1024Dbfs < -70.0);
        }
    }
}

TEST_CASE("P1-DSP-005 review: the kick sweep reference can see an error and the merged BLEP oscillator clears it",
          "[wavetable][aliasing][sweep][p1-dsp-005][pr22]") {
    // Controls for the gate above. (a) A -60 dBFS tone at 7 kHz added to the output must read about
    // -60 dBFS, so the metric is not blind. (b) The merged BLEP oscillator through the same pipeline
    // must read well below the gate (the reviewer measured -88 to -107), so the reference's own
    // floor is not what the gate is measuring.
    const Wavetable saw = makeTable(Wave::Saw);
    const Sweep kick{5000.0, 40.0, 0.030};
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        const auto seen = wavetableSweep(saw, Wave::Saw, sr, kick, 1e-3);
        INFO("added -60 dBFS tone at " << sr << " Hz read " << seen.worst1024Dbfs);
        CHECK(seen.worst1024Dbfs > -62.0);
        CHECK(seen.worst1024Dbfs < -58.0);
        for (const Wave w : {Wave::Saw, Wave::Square}) {
            const auto r = blepSweep(w, sr, kick);
            std::printf("P1-DSP-005 control, merged BLEP %s kick sweep 30 ms at %.1f kHz: worst frame %.1f dBFS (1024)\n",
                        waveName(w), sr / 1000.0, r.worst1024Dbfs);
            INFO("BLEP " << waveName(w) << " at " << sr << " Hz: " << r.worst1024Dbfs);
            CHECK(r.worst1024Dbfs < -80.0);
        }
    }
}

TEST_CASE("P1-DSP-005 review: faster kick sweeps (report only, D-228)", "[wavetable][aliasing][sweep][p1-dsp-005][pr22]") {
    // Neither the contract nor BRIEF sets a gate for sweeps faster than the D-197 kick, so these
    // print their numbers and gate nothing (D-228). The reviewer measured -62 to -68 dBFS at 44.1 and
    // 48 kHz for the first two rows with the D-200 chain; the numbers go to the log for the record.
    const Wavetable saw = makeTable(Wave::Saw);
    const Wavetable square = makeTable(Wave::Square);
    const Sweep sweeps[] = {{10000.0, 45.0, 0.020}, {12000.0, 50.0, 0.010}};
    for (const Sweep& sw : sweeps) {
        for (const double sr : {44100.0, 48000.0, 96000.0}) {
            for (const Wave w : {Wave::Saw, Wave::Square}) {
                const auto r = wavetableSweep(w == Wave::Saw ? saw : square, w, sr, sw);
                std::printf("P1-DSP-005 REPORT-ONLY sweep %.0f Hz to %.0f Hz in %.0f ms, %s at %.1f kHz: worst frame %.1f dBFS (1024), "
                            "%.1f (256) at %.1f ms (f0 %.0f Hz)\n",
                            sw.f0, sw.f1, sw.seconds * 1000.0, waveName(w), sr / 1000.0, r.worst1024Dbfs, r.worst256Dbfs, r.atMs,
                            r.atHz);
                CHECK(std::isfinite(r.worst1024Dbfs));
            }
        }
    }
}

// ---- 2. output peak bounds ------------------------------------------------------------------------

namespace {

double peakConst(const Wavetable& t, double sr, double hz, double startPhase, float position = 0.0f) {
    const double cycle = std::isfinite(hz) && hz > 0.0 ? sr / std::min(hz, 0.5 * sr) : 4.0;
    const auto n = static_cast<std::size_t>(std::clamp(1.05 * std::max(cycle, 4.0), 1024.0, 16384.0));
    WavetableOscillator o;
    o.prepare(sr, 512);
    o.setTable(&t);
    o.setStartPhase(startPhase);
    o.setPosition(position);
    o.noteOn();
    std::vector<float> y(n);
    o.process(hz, y.data(), n);
    REQUIRE(km::test::allFinite(y));
    return km::test::peakAbs(y);
}

double peakPerSample(const Wavetable& t, double sr, double hz, double startPhase, float position = 0.0f) {
    const double cycle = std::isfinite(hz) && hz > 0.0 ? sr / std::min(hz, 0.5 * sr) : 4.0;
    const auto n = static_cast<std::size_t>(std::clamp(1.05 * std::max(cycle, 4.0), 1024.0, 16384.0));
    WavetableOscillator o;
    o.prepare(sr, 512);
    o.setTable(&t);
    o.setStartPhase(startPhase);
    o.setPosition(position);
    o.noteOn();
    std::vector<float> y(n);
    const std::vector<float> f(n, static_cast<float>(hz));
    o.process(f.data(), y.data(), n);
    REQUIRE(km::test::allFinite(y));
    return km::test::peakAbs(y);
}

} // namespace

TEST_CASE("P1-DSP-005 review: dense frequency scan keeps saw <= 1.2 and square <= 4/pi + 1e-3",
          "[wavetable][robustness][slow][p1-dsp-005][pr22]") {
    // 20 Hz to Nyquist, 2001 log-spaced points, plus points above Nyquist, start phases 0, 0.1, 0.25
    // and 0.4, both the constant-frequency and the per-sample forms. A band-limited square has the
    // fundamental alone above fStop / 3, a sine of 4 / pi (D-197), so 1.2 is not a bound for squares
    // (D-228); the saw never exceeds 1.178.
    const Wavetable saw = makeTable(Wave::Saw);
    const Wavetable square = makeTable(Wave::Square);
    constexpr int kPoints = 2001;
    double squareWorstEver = 0.0;
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        std::vector<double> freqs;
        for (int i = 0; i < kPoints; ++i) freqs.push_back(20.0 * std::pow(0.5 * sr / 20.0, static_cast<double>(i) / (kPoints - 1)));
        for (const double extra : {0.5001, 0.55, 0.75, 1.0, 2.0}) freqs.push_back(extra * sr);
        for (const Wave w : {Wave::Saw, Wave::Square}) {
            const Wavetable& t = w == Wave::Saw ? saw : square;
            const double bound = w == Wave::Saw ? kSawBound : kSquareBound;
            for (const double phase : {0.0, 0.1, 0.25, 0.4}) {
                for (const int form : {0, 1}) {
                    double worst = 0.0, worstHz = 0.0;
                    for (const double hz : freqs) {
                        const double p = form == 0 ? peakConst(t, sr, hz, phase) : peakPerSample(t, sr, hz, phase);
                        if (p > worst) {
                            worst = p;
                            worstHz = hz;
                        }
                    }
                    if (w == Wave::Square) squareWorstEver = std::max(squareWorstEver, worst);
                    INFO(waveName(w) << " at " << sr << " Hz, start phase " << phase << ", form " << form << ": worst " << worst
                                     << " at " << worstHz << " Hz (bound " << bound << ")");
                    CHECK(worst <= bound);
                    if (phase == 0.25 && form == 0)
                        std::printf("P1-DSP-005 peak scan %s at %.1f kHz, start phase 0.25: worst %.5f at %.1f Hz (bound %.5f)\n",
                                    waveName(w), sr / 1000.0, worst, worstHz, bound);
                }
            }
        }
    }
    // Why the bound had to be corrected (D-228): a square really does exceed 1.2.
    CHECK(squareWorstEver > 1.2);
}

TEST_CASE("P1-DSP-005 review: extreme frequencies at start phase 0.25 respect the true peak bounds",
          "[wavetable][robustness][p1-dsp-005][pr22]") {
    // The existing robustness rows leave the start phase at 0, where a Nyquist-rate fundamental is
    // sampled at its zero crossings (peak 0.00000). At 0.25 the same rows read 4 / pi for a square.
    const Wavetable saw = makeTable(Wave::Saw);
    const Wavetable square = makeTable(Wave::Square);
    const Wavetable morph = makeMorphTable();
    const double inf = std::numeric_limits<double>::infinity();
    struct Row {
        const char* name;
        const Wavetable* table;
        float position;
        double bound;
    };
    const Row rows[] = {{"saw", &saw, 0.0f, kSawBound},
                        {"square", &square, 0.0f, kSquareBound},
                        {"saw-to-square at 0", &morph, 0.0f, kSawBound},
                        {"saw-to-square at 0.5", &morph, 0.5f, kSquareBound},
                        {"saw-to-square at 1", &morph, 1.0f, kSquareBound},
                        {"saw-to-square at 2 (clamped)", &morph, 2.0f, kSquareBound}};
    for (const double sr : {44100.0, 48000.0, 192000.0}) {
        for (const Row& row : rows) {
            for (const double hz : {5000.0, 7000.0, 8000.0, 12000.0, 22050.0, 24000.0, 1e6, inf}) {
                for (const double phase : {0.0, 0.1, 0.25, 0.5, 0.75}) {
                    const double a = peakConst(*row.table, sr, hz, phase, row.position);
                    const double b = peakPerSample(*row.table, sr, hz, phase, row.position);
                    INFO(row.name << ", " << hz << " Hz at " << sr << ", start phase " << phase << ": " << a << " (double), " << b
                                  << " (per sample), bound " << row.bound);
                    CHECK(a <= row.bound);
                    CHECK(b <= row.bound);
                }
            }
        }
    }
    // The three rows the review names, printed for the record.
    for (const double sr : {44100.0, 48000.0}) {
        for (const double hz : {24000.0, 1e6, inf})
            std::printf("P1-DSP-005 saw-to-square at 1, %.1f kHz, %g Hz, start phase 0.25: peak %.5f (bound %.5f)\n", sr / 1000.0, hz,
                        peakPerSample(morph, sr, hz, 0.25, 1.0f), kSquareBound);
    }
}

// ---- 3. passband of harmonics 2 to 4 ------------------------------------------------------------------

TEST_CASE("P1-DSP-005 review: harmonics 2 to 4 keep unit gain up to fPass at 44.1 and 48 kHz",
          "[wavetable][p1-dsp-005][pr22]") {
    // Contract band limit: every harmonic below fPass = fStop / sqrt(2) (17.0 kHz at 44.1 kHz,
    // 19.8 kHz at 48 kHz) has unit gain, tolerance 0.01 dB as in the existing passband test. That test
    // only runs a saw near 1 kHz, where harmonics 2 to 4 sit at 2 to 4 kHz. Here a harmonic h = 2, 3, 4
    // walks from 0.45 to 0.99 fPass (fundamental f0 = target / h on an odd coherent bin) and every
    // harmonic of that saw below 0.995 fPass is checked. The reviewer measured -2.06 dB (h3, 16.5 kHz,
    // 44.1 kHz) and -2.52 dB (h4, 19.6 kHz, 48 kHz) with the D-200 chain.
    constexpr std::size_t kFrame = 16384, kSettle = 8192;
    const Wavetable saw = makeTable(Wave::Saw);
    for (const double sr : {44100.0, 48000.0}) {
        const double fPass = WavetableOscillator::stopFrequencyFor(sr) / std::sqrt(2.0);
        const double edge = 0.995 * fPass;
        double worst = 0.0, worstHz = 0.0;
        int checked = 0;
        for (const int h : {2, 3, 4}) {
            for (int step = 0; step <= 12; ++step) {
                const double target = fPass * (0.45 + 0.54 * static_cast<double>(step) / 12.0);
                auto bin = static_cast<std::size_t>(std::lround(target / h * static_cast<double>(kFrame) / sr));
                if (bin % 2 == 0) ++bin;
                const double hz = static_cast<double>(bin) * sr / static_cast<double>(kFrame);
                WavetableOscillator o;
                o.prepare(sr, 512);
                o.setTable(&saw);
                o.noteOn();
                std::vector<float> x(kSettle + kFrame);
                o.process(hz, x.data(), x.size());
                const auto p = km::test::coherentPowerDbfsLinear(x.data() + kSettle, kFrame);
                for (int k = 1; k * hz < edge; ++k) {
                    const double amp = std::sqrt(p[static_cast<std::size_t>(k) * bin]);
                    const double errDb = 20.0 * std::log10(amp / ((2.0 / kPi) / k));
                    INFO("f0 " << hz << " Hz at " << sr << ": harmonic " << k << " at " << k * hz << " Hz (" << k * hz / fPass
                               << " fPass): " << errDb << " dB");
                    CHECK(std::abs(errDb) < 0.01);
                    ++checked;
                    if (std::abs(errDb) > std::abs(worst)) {
                        worst = errDb;
                        worstHz = k * hz;
                    }
                }
            }
        }
        std::printf("P1-DSP-005 passband harmonics 2 to 4 at %.1f kHz (fPass %.0f Hz): %d harmonics checked, worst %+.3f dB at %.0f Hz\n",
                    sr / 1000.0, fPass, checked, worst, worstHz);
        CHECK(checked > 100);
    }
}

// ---- 4. prepare() with an unusable sample rate -------------------------------------------------------

namespace {

/// prepare(badRate) then process in every form: no crash, no hang (bounded work), finite output
/// (silence or a fallback rate are both fine), and a later valid prepare() behaves like a fresh block.
void exerciseBadRate(double badRate) {
    const Wavetable saw = makeTable(Wave::Saw);
    const double inf = std::numeric_limits<double>::infinity();
    const float finf = std::numeric_limits<float>::infinity();
    const float fnan = std::numeric_limits<float>::quiet_NaN();

    WavetableOscillator o;
    o.prepare(badRate, 512);
    o.setTable(&saw);
    o.setStartPhase(0.25);
    o.noteOn();
    CHECK(std::isfinite(o.stopFrequency()));
    CHECK(std::isfinite(o.phase()));

    for (const double hz : {0.0, 20.0, 440.0, 5000.0, 19000.0, 24000.0, 1e6, inf, -440.0}) {
        std::vector<float> y(2048, 7.0f);
        o.process(hz, y.data(), y.size());
        INFO("process(double) " << hz << " Hz after prepare(" << badRate << ")");
        CHECK(km::test::allFinite(y));
        CHECK(km::test::peakAbs(y) <= static_cast<float>(kSawBound));
    }
    for (const float hz : {0.0f, 440.0f, 5000.0f, 19000.0f, 24000.0f, 1e6f, finf, fnan}) {
        std::vector<float> y(2048, 7.0f), z(2048, 7.0f);
        const std::vector<float> f(y.size(), hz), p(y.size(), 0.5f);
        o.process(f.data(), y.data(), y.size());
        o.process(f.data(), p.data(), z.data(), z.size());
        INFO("per-sample " << hz << " Hz after prepare(" << badRate << ")");
        CHECK(km::test::allFinite(y));
        CHECK(km::test::allFinite(z));
        CHECK(km::test::peakAbs(y) <= static_cast<float>(kSawBound));
        CHECK(km::test::peakAbs(z) <= static_cast<float>(kSawBound));
    }
    CHECK(std::isfinite(o.phase()));

    // A valid prepare() afterwards must not inherit anything from the bad one.
    o.prepare(48000.0, 512);
    o.setPosition(0.0f);
    o.noteOn();
    std::vector<float> a(4096), b(4096);
    o.process(1234.5, a.data(), a.size());
    WavetableOscillator fresh;
    fresh.prepare(48000.0, 512);
    fresh.setTable(&saw);
    fresh.setStartPhase(0.25);
    fresh.noteOn();
    fresh.process(1234.5, b.data(), b.size());
    CHECK(a == b);
}

} // namespace

TEST_CASE("P1-DSP-005 review: prepare(+inf) then process stays finite", "[wavetable][robustness][p1-dsp-005][pr22]") {
    exerciseBadRate(std::numeric_limits<double>::infinity());
}

TEST_CASE("P1-DSP-005 review: prepare(-inf) then process stays finite", "[wavetable][robustness][p1-dsp-005][pr22]") {
    exerciseBadRate(-std::numeric_limits<double>::infinity());
}

TEST_CASE("P1-DSP-005 review: prepare(NaN) then process stays finite", "[wavetable][robustness][p1-dsp-005][pr22]") {
    exerciseBadRate(std::numeric_limits<double>::quiet_NaN());
}

TEST_CASE("P1-DSP-005 review: prepare(0) then process stays finite", "[wavetable][robustness][p1-dsp-005][pr22]") {
    exerciseBadRate(0.0);
}

TEST_CASE("P1-DSP-005 review: prepare(negative) then process stays finite", "[wavetable][robustness][p1-dsp-005][pr22]") {
    exerciseBadRate(-48000.0);
}

TEST_CASE("P1-DSP-005 review: prepare(1e300) then process stays finite", "[wavetable][robustness][p1-dsp-005][pr22]") {
    exerciseBadRate(1e300);
}

TEST_CASE("P1-DSP-005 review: prepare(1e-300) then process stays finite", "[wavetable][robustness][p1-dsp-005][pr22]") {
    exerciseBadRate(1e-300);
}

// Passes the finite check in prepare() but still gives a NaN increment: only the bound on the level walk ends it.
TEST_CASE("P1-DSP-005 review: prepare(subnormal) then process stays finite", "[wavetable][robustness][p1-dsp-005][pr22]") {
    exerciseBadRate(std::numeric_limits<double>::denorm_min());
}
