#include "dsp/Oscillator.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <catch2/catch_approx.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <limits>
#include <numbers>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {
std::vector<float> render(Waveform w, float hz, double sr, std::size_t n, double startPhase = 0.0) {
    Oscillator o;
    o.prepare(sr, 512);
    o.setWaveform(w);
    o.setStartPhase(startPhase);
    o.noteOn();
    std::vector<float> out(n);
    o.process(hz, out.data(), n);
    return out;
}
} // namespace

TEST_CASE("oscillator output is finite, bounded and DC free", "[osc]") {
    const auto w = GENERATE(Waveform::Sine, Waveform::Triangle, Waveform::Saw, Waveform::Square);
    const auto x = render(w, 110.0f, 48000.0, 48000);
    CHECK(km::test::allFinite(x));
    CHECK(km::test::peakAbs(x) <= 1.2f);
    CHECK(std::abs(km::test::mean(x)) < 0.01);
}

TEST_CASE("oscillator phase reset gives identical output on every note-on", "[osc][determinism]") {
    Oscillator o;
    o.prepare(48000.0, 512);
    o.setWaveform(Waveform::Saw);
    o.setStartPhase(0.3);
    std::vector<float> a(4096), b(4096);
    o.noteOn();
    o.process(55.0f, a.data(), a.size());
    o.process(77.0f, b.data(), b.size()); // advance to an arbitrary phase
    o.noteOn();
    o.process(55.0f, b.data(), b.size());
    CHECK(a == b);
}

TEST_CASE("band-limited saw and square alias far less than naive", "[osc][aliasing]") {
    // 2637 Hz at 48 kHz: naive saw aliasing is about -12 dB; PolyBLEP brings it below -25 dB.
    const auto saw = render(Waveform::Saw, 2637.0f, 48000.0, 16384);
    const auto sq = render(Waveform::Square, 2637.0f, 48000.0, 16384);
    const auto tri = render(Waveform::Triangle, 2637.0f, 48000.0, 16384);
    CHECK(km::test::aliasingDb(saw, 2637.0, 48000.0) < -25.0);
    CHECK(km::test::aliasingDb(sq, 2637.0, 48000.0) < -25.0);
    CHECK(km::test::aliasingDb(tri, 2637.0, 48000.0) < -45.0);
}

TEST_CASE("sine with start phase 0.25 starts at its peak", "[osc]") {
    const auto x = render(Waveform::Sine, 50.0f, 48000.0, 4, 0.25);
    CHECK(x[0] > 0.9999f);
}

TEST_CASE("non-finite frequency holds the phase instead of poisoning it", "[osc][robustness]") {
    // std::clamp passes NaN through, so a single NaN frequency used to leave the phase NaN for good.
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    for (const Waveform w : {Waveform::Sine, Waveform::Triangle, Waveform::Saw, Waveform::Square}) {
        Oscillator o;
        o.prepare(48000.0, 64);
        o.setWaveform(w);
        o.setStartPhase(0.1);
        o.noteOn();
        std::vector<float> f(64, 100.0f), out(64);
        f[3] = nan;
        f[4] = -nan;
        f[5] = -inf;
        o.process(f.data(), out.data(), out.size());
        CHECK(km::test::allFinite(out));
        CHECK(std::isfinite(o.phase()));
        // NaN and -inf give dt = 0 (phase held): 61 steps of 100 Hz from 0.1.
        CHECK(o.phase() == Approx(0.1 + 61.0 * 100.0 / 48000.0).margin(1e-12));

        o.process(nan, out.data(), out.size()); // constant-frequency overload
        CHECK(km::test::allFinite(out));
        CHECK(o.phase() == Approx(0.1 + 61.0 * 100.0 / 48000.0).margin(1e-12));

        o.process(inf, out.data(), out.size()); // +inf clamps to Nyquist, as before
        CHECK(km::test::allFinite(out));
        CHECK(std::isfinite(o.phase()));
    }
}

// ---------------------------------------------------------------------------------------------
// P1-DSP-004 band-limited oscillators (contract docs/contracts/P1-DSP-004.md, DECISIONS D-195).
// Aliasing is measured as in D-017: coherent sampling (fundamental on an odd bin of a 16384-point
// frame, rectangular window), every non-harmonic bin from 1 Hz to 20 kHz (or Nyquist) counted,
// sine-referenced, in dBFS. Tag [sweep] puts these tests in the ctest label "aliasing".
namespace {

constexpr std::size_t kAliasFrame = 16384;
constexpr std::size_t kAliasSettle = 8192;
constexpr double kGateDbfs = -60.0;
constexpr Waveform kBandLimited[] = {Waveform::Saw, Waveform::Square, Waveform::Triangle};
constexpr Waveform kAllWaves[] = {Waveform::Sine, Waveform::Triangle, Waveform::Saw, Waveform::Square};

const char* waveName(Waveform w) {
    switch (w) {
        case Waveform::Sine: return "sine";
        case Waveform::Triangle: return "triangle";
        case Waveform::Saw: return "saw";
        case Waveform::Square: return "square";
    }
    return "?";
}

/// Odd analysis bin closest to hz (aliases of an odd bin never land on harmonic bins, D-017).
std::size_t oddBin(double hz, double sr) {
    auto b = static_cast<std::size_t>(std::lround(hz * static_cast<double>(kAliasFrame) / sr));
    if (b % 2 == 0) ++b;
    return b;
}

/// Aliased energy (dBFS) of waveform w at the coherent frequency of `bin`, after kAliasSettle samples.
double oscAliasedDbfs(Waveform w, double sr, std::size_t bin, double startPhase = 0.0) {
    const double hz = static_cast<double>(bin) * sr / static_cast<double>(kAliasFrame);
    const auto x = render(w, static_cast<float>(hz), sr, kAliasSettle + kAliasFrame, startPhase);
    return km::test::aliasedEnergyDbfs(x.data() + kAliasSettle, kAliasFrame, bin, sr, std::min(20000.0, 0.5 * sr));
}

/// Kick-like pitch sweep: exponential from fHi to fLo over sweepSec, then held at fLo.
std::vector<float> kickSweep(double sr, std::size_t n, double fHi = 5000.0, double fLo = 40.0,
                             double sweepSec = 0.03) {
    std::vector<float> f(n);
    const double ns = sweepSec * sr;
    for (std::size_t i = 0; i < n; ++i) {
        const double u = std::min(static_cast<double>(i) / ns, 1.0);
        f[i] = static_cast<float>(fLo * std::pow(fHi / fLo, 1.0 - u));
    }
    return f;
}

std::vector<float> renderFreqs(Waveform w, const std::vector<float>& f, double sr, double startPhase,
                               std::size_t block) {
    Oscillator o;
    o.prepare(sr, static_cast<int>(block));
    o.setWaveform(w);
    o.setStartPhase(startPhase);
    o.noteOn();
    std::vector<float> out(f.size());
    for (std::size_t i = 0; i < f.size(); i += block)
        o.process(f.data() + i, out.data() + i, std::min(block, f.size() - i));
    return out;
}

/// Additive band-limited reference on the oscillator's phase law (phase in cycles, advanced by
/// f / fs per sample in double, wrapped to [0, 1)). Harmonics have their ideal Fourier amplitudes
/// up to 14 kHz and a raised-cosine taper to 0 at 18 kHz; the comparison band stops at 12 kHz.
std::vector<double> additiveReference(Waveform w, const std::vector<float>& f, double sr, double startPhase) {
    std::vector<double> y(f.size());
    double p = startPhase - std::floor(startPhase);
    const double invSr = 1.0 / sr;
    constexpr double pi = std::numbers::pi;
    for (std::size_t n = 0; n < f.size(); ++n) {
        const double fn = static_cast<double>(f[n]);
        const double theta = 2.0 * pi * p;
        const double c2 = 2.0 * std::cos(theta);
        double sPrev = 0.0, s = std::sin(theta); // sin(k theta) by the Chebyshev recurrence
        double acc = 0.0;
        for (int k = 1; k * fn < 18000.0; ++k) {
            const double fk = k * fn;
            const double g = fk <= 14000.0 ? 1.0 : 0.5 * (1.0 + std::cos(pi * (fk - 14000.0) / 4000.0));
            switch (w) {
                case Waveform::Saw: acc -= (2.0 / pi) * g * s / k; break;
                case Waveform::Square:
                    if (k % 2 == 1) acc += (4.0 / pi) * g * s / k;
                    break;
                case Waveform::Triangle:
                    if (k % 2 == 1)
                        acc += ((k / 2) % 2 == 0 ? 1.0 : -1.0) * (8.0 / (pi * pi)) * g * s / (static_cast<double>(k) * k);
                    break;
                case Waveform::Sine:
                    if (k == 1) acc += s;
                    break;
            }
            const double sNext = c2 * s - sPrev;
            sPrev = s;
            s = sNext;
        }
        y[n] = acc;
        const double dt = fn * invSr >= 0.0 ? std::min(fn * invSr, 0.5) : 0.0;
        p = p + dt;
        p -= std::floor(p);
    }
    return y;
}

/// Worst per-frame in-band level (dBFS, sine referenced) of osc - ref: 1024-point Blackman-Harris
/// frames with hop 512, bins from 20 Hz to 12 kHz.
double worstFrameErrorDbfs(const std::vector<float>& osc, const std::vector<double>& ref, double sr,
                           std::size_t* worstFrameStart = nullptr) {
    constexpr std::size_t kN = 1024;
    std::vector<double> win(kN);
    double sumW2 = 0.0;
    for (std::size_t i = 0; i < kN; ++i) {
        const double t = 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(kN);
        win[i] = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t);
        sumW2 += win[i] * win[i];
    }
    const auto lo = static_cast<std::size_t>(std::ceil(20.0 * kN / sr));
    const auto hi = static_cast<std::size_t>(12000.0 * kN / sr);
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
            if (worstFrameStart) *worstFrameStart = start;
        }
    }
    return worst;
}

} // namespace

TEST_CASE("P1-DSP-004 acceptance: saw, square and triangle at 5 kHz / 48 kHz alias below -60 dBFS",
          "[osc][aliasing][sweep][p1-dsp-004]") {
    constexpr double sr = 48000.0;
    const std::size_t bin = oddBin(5000.0, sr); // 1707: 5000.98 Hz
    for (const Waveform w : kBandLimited) {
        for (const double phase : {0.0, 0.3}) {
            const double db = oscAliasedDbfs(w, sr, bin, phase);
            std::printf("P1-DSP-004 %s %.2f Hz / 48 kHz, start phase %.1f: aliased %.1f dBFS (gate -60)\n",
                        waveName(w), static_cast<double>(bin) * sr / static_cast<double>(kAliasFrame), phase, db);
            INFO(waveName(w) << " start phase " << phase << ": " << db << " dBFS");
            CHECK(db < kGateDbfs);
        }
    }
}

TEST_CASE("band-limited oscillator aliasing stays below -60 dBFS across rates and frequencies",
          "[osc][aliasing][sweep][p1-dsp-004]") {
    const double rates[] = {44100.0, 48000.0, 88200.0, 96000.0, 192000.0};
    const double freqs[] = {55.0, 220.0, 1000.0, 2500.0, 5000.0, 8000.0, 12000.0, 16000.0};
    for (const Waveform w : kBandLimited) {
        for (const double sr : rates) {
            double worst = -400.0, worstHz = 0.0;
            for (const double hz : freqs) {
                if (hz > 0.4 * sr) continue;
                const double db = oscAliasedDbfs(w, sr, oddBin(hz, sr));
                INFO(waveName(w) << " " << hz << " Hz at " << sr << " Hz: " << db << " dBFS");
                CHECK(db < kGateDbfs);
                if (db > worst) {
                    worst = db;
                    worstHz = hz;
                }
            }
            std::printf("P1-DSP-004 %s at %.1f kHz: worst aliased %.1f dBFS at %.0f Hz (gate -60)\n", waveName(w),
                        sr / 1000.0, worst, worstHz);
        }
    }
}

TEST_CASE("kick pitch sweep matches the additive band-limited reference with no aliasing burst",
          "[osc][aliasing][sweep][p1-dsp-004]") {
    // 5 kHz to 40 Hz in 30 ms (exponential, as fast as a kick's pitch drop gets), then 40 Hz held.
    // Any aliasing burst, zipper or misplaced step shows up as in-band error against the reference.
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        const auto f = kickSweep(sr, static_cast<std::size_t>(0.3 * sr));
        for (const Waveform w : kBandLimited) {
            for (const double phase : {0.0, 0.3}) {
                const auto osc = renderFreqs(w, f, sr, phase, f.size());
                const auto ref = additiveReference(w, f, sr, phase);
                std::size_t at = 0;
                const double db = worstFrameErrorDbfs(osc, ref, sr, &at);
                std::printf("P1-DSP-004 sweep %s at %.1f kHz, start phase %.1f: worst in-band error %.1f dBFS at "
                            "%.1f ms (gate -60)\n",
                            waveName(w), sr / 1000.0, phase, db, 1000.0 * static_cast<double>(at) / sr);
                INFO(waveName(w) << " at " << sr << " Hz, start phase " << phase << ": " << db << " dBFS");
                CHECK(db < kGateDbfs);
            }
        }
    }
}

TEST_CASE("oscillator sweep output is block-size independent", "[osc][p1-dsp-004]") {
    for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        const auto f = kickSweep(sr, 8192);
        for (const Waveform w : kAllWaves) {
            const auto whole = renderFreqs(w, f, sr, 0.3, f.size());
            for (const std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{64}, std::size_t{1031}}) {
                INFO(waveName(w) << " at " << sr << " Hz, block " << block);
                CHECK(renderFreqs(w, f, sr, 0.3, block) == whole);
            }
        }
    }
}

TEST_CASE("every waveform restarts bit-identically on note-on, also during a sweep",
          "[osc][determinism][p1-dsp-004]") {
    const auto f = kickSweep(48000.0, 4096);
    for (const Waveform w : kAllWaves) {
        Oscillator o;
        o.prepare(48000.0, 4096);
        o.setWaveform(w);
        o.setStartPhase(0.3);
        std::vector<float> a(4096), b(4096);
        o.noteOn();
        o.process(f.data(), a.data(), a.size());
        o.process(3333.0f, b.data(), 1000); // advance to an arbitrary phase
        o.noteOn();
        o.process(f.data(), b.data(), b.size());
        INFO(waveName(w));
        CHECK(a == b);
    }
}

TEST_CASE("band-limited waveforms stay finite and bounded for extreme frequencies", "[osc][robustness][p1-dsp-004]") {
    // Bound: a band-limited square above fs / 6 keeps only its fundamental, a sine of amplitude
    // 4 / pi (1.2732); every other case peaks lower (Gibbs: 1.18 for the saw and square). 1e-3
    // covers the kernel's passband ripple.
    const float bound = static_cast<float>(4.0 / std::numbers::pi + 1e-3);
    const float freqs[] = {0.0f, 1e-30f, 1e-40f, 1e-3f, 20.0f, 5000.0f, 15000.0f, 23999.0f, 24000.0f, 1e6f, -1e6f};
    for (const Waveform w : kAllWaves) {
        for (const float hz : freqs) {
            const auto x = render(w, hz, 48000.0, 4096, 0.3);
            INFO(waveName(w) << " at " << hz << " Hz");
            CHECK(km::test::allFinite(x));
            CHECK(km::test::peakAbs(x) <= bound);
        }
    }
    // A sweep across the whole range: 20 Hz up to 24 kHz and back down.
    std::vector<float> f(48000);
    for (std::size_t i = 0; i < f.size(); ++i) {
        const double u = std::abs(2.0 * static_cast<double>(i) / static_cast<double>(f.size()) - 1.0);
        f[i] = static_cast<float>(20.0 * std::pow(1200.0, 1.0 - u));
    }
    for (const Waveform w : kAllWaves) {
        const auto x = renderFreqs(w, f, 48000.0, 0.0, 512);
        INFO(waveName(w) << " full-range sweep");
        CHECK(km::test::allFinite(x));
        CHECK(km::test::peakAbs(x) <= bound);
    }
}
