#pragma once
// Black-box probes of KickVoice for the bus band-limiter and the full-chain aliasing gates
// (P3-DSP-026, P3-ENG-AA01). Only the public engine interface is used, so the probes hold
// whatever the implementation inside the voice looks like.
//
// Frequencies: a layer is put on any frequency through fixedNote + octave + fine with key tracking
// off (fine is quantised to its display resolution; probeHz() returns the frequency that runs).
// Spectra: Kaiser window (beta 20, sidelobes far below the float noise floor), so non-harmonic
// energy of a periodic signal can be read without coherent sampling.
#include "TestUtils.h"
#include "dsp/NonlinearStage.h"
#include "engine/KeyTracking.h"
#include "engine/KickVoice.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <memory>
#include <numbers>
#include <vector>

namespace km::test::probe {

using km::dsp::RenderQuality;
namespace pid = km::engine::pid;
using km::engine::KickVoice;
using km::engine::ParamValues;
using pid::Layer;
using pid::LayerSlot;

inline constexpr std::array<Layer, 6> kAllLayers{Layer::Tok,  Layer::Tick,   Layer::Punch,
                                                 Layer::Tail, Layer::Rumble, Layer::Noise};

inline const char* qualityName(RenderQuality q) {
    switch (q) {
    case RenderQuality::Eco: return "Eco";
    case RenderQuality::LiveHq: return "LiveHq";
    case RenderQuality::Reference: return "Reference";
    default: return "Live";
    }
}

inline void setClip(ParamValues& v, bool on, float driveDb, float ceilingDb = 0.0f) {
    v.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), on ? 1.0f : 0.0f);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), driveDb);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling), ceilingDb);
}

/// Every layer and the retrigger off, an 8 s kick, the bus clipper on at 0 dB drive and ceiling.
inline ParamValues silentPatch() {
    ParamValues v;
    for (const Layer l : kAllLayers) v.set(pid::layer(l, LayerSlot::Enabled), 0.0f);
    v.set(pid::retrig(pid::RetrigSlot::Enabled), 0.0f);
    v.set(pid::kVoiceLengthSec, 8.0f);
    setClip(v, true, 0.0f);
    return v;
}

/// A held oscillator layer on `hz` (no pitch envelope, no key tracking).
inline void setHeld(ParamValues& v, Layer l, double hz, int waveform, float levelDb, float startPhase = 0.0f) {
    const double semis = 69.0 + 12.0 * std::log2(hz / 440.0);
    int note = static_cast<int>(std::floor(semis + 0.5));
    int octave = 0;
    while (note > 127) {
        note -= 12;
        ++octave;
    }
    const double cents = (semis - note - 12.0 * octave) * 100.0;
    v.set(pid::layer(l, LayerSlot::Enabled), 1.0f);
    v.set(pid::layer(l, LayerSlot::Waveform), static_cast<float>(waveform));
    v.set(pid::layer(l, LayerSlot::Level), levelDb);
    v.set(pid::layer(l, LayerSlot::StartPhase), startPhase);
    v.set(pid::layer(l, LayerSlot::FixedNote), static_cast<float>(note));
    v.set(pid::layer(l, LayerSlot::Octave), static_cast<float>(octave));
    v.set(pid::layer(l, LayerSlot::Coarse), 0.0f);
    v.set(pid::layer(l, LayerSlot::Fine), static_cast<float>(cents));
    v.set(pid::layer(l, LayerSlot::KeyTrack), 0.0f);
    v.set(pid::layer(l, LayerSlot::PitchStart), 0.0f);
    v.set(pid::layer(l, LayerSlot::AmpAttack), 0.0f);
    v.set(pid::layer(l, LayerSlot::AmpHold), 4000.0f);
    v.set(pid::layer(l, LayerSlot::AmpDecay), 8000.0f);
    v.set(pid::layer(l, LayerSlot::Repitch), 0.0f);
}

/// The held noise layer, wide open (20 Hz to 20 kHz one-poles, content up to Nyquist).
inline void setNoise(ParamValues& v, float levelDb) {
    v.set(pid::layer(Layer::Noise, LayerSlot::Enabled), 1.0f);
    v.set(pid::layer(Layer::Noise, LayerSlot::Level), levelDb);
    v.set(pid::layer(Layer::Noise, LayerSlot::AmpAttack), 0.0f);
    v.set(pid::layer(Layer::Noise, LayerSlot::AmpHold), 4000.0f);
    v.set(pid::layer(Layer::Noise, LayerSlot::AmpDecay), 8000.0f);
    v.set(pid::layer(Layer::Noise, LayerSlot::NoiseLowCut), 20.0f);
    v.set(pid::layer(Layer::Noise, LayerSlot::NoiseHighCut), 20000.0f);
}

/// The frequency a held layer set with setHeld() really runs at.
inline double probeHz(const ParamValues& v, Layer l) { return km::engine::layerHz(v.quantised(), l, 60); }

inline std::unique_ptr<KickVoice> makeVoice(const ParamValues& v, double sr, RenderQuality q) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 4096, q);
    voice->setParams(v);
    return voice;
}

inline std::vector<float> render(const ParamValues& v, double sr, RenderQuality q, std::size_t n, int note = 60) {
    auto voice = makeVoice(v, sr, q);
    voice->noteOn(note, 127);
    std::vector<float> x(n);
    voice->processTimbre(x.data(), x.size());
    return x;
}

/// The bus clipper alone (a tanh in its own oversampling pair), as the voice runs it, no band-limit.
inline void bareClipper(std::vector<float>& x, double sr, RenderQuality q, double driveDb) {
    km::dsp::NonlinearStage<km::dsp::ShaperStage<km::dsp::shape::Tanh>> stage;
    stage.stage<0>().setDrive(static_cast<float>(std::pow(10.0, driveDb / 20.0)));
    stage.prepare(sr, 4096, q);
    stage.process(x.data(), x.size());
}

// ---- Spectra ----

inline double besselI0(double x) {
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 64; ++k) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}

inline std::vector<double> kaiser(std::size_t n, double beta = 20.0) {
    std::vector<double> w(n);
    const double norm = besselI0(beta);
    for (std::size_t i = 0; i < n; ++i) {
        const double r = 2.0 * static_cast<double>(i) / static_cast<double>(n - 1) - 1.0;
        w[i] = besselI0(beta * std::sqrt(std::max(0.0, 1.0 - r * r))) / norm;
    }
    return w;
}

/// Power per bin (|X|^2) of w.size() samples from x. Power-of-two length.
inline std::vector<double> windowedPower(const float* x, const std::vector<double>& w) {
    std::vector<std::complex<double>> a(w.size());
    for (std::size_t i = 0; i < w.size(); ++i) a[i] = x[i] * w[i];
    km::test::fftInPlace(a);
    std::vector<double> p(w.size() / 2 + 1);
    for (std::size_t i = 0; i < p.size(); ++i) p[i] = std::norm(a[i]);
    return p;
}

struct NonHarmonic {
    double worstDbfs = -400.0;  ///< largest single non-harmonic component (sine referenced)
    double worstHz = 0.0;
    double energyDbfs = -400.0; ///< all non-harmonic bins together (sine referenced)
};

/// Everything of a signal periodic in f0 that is not on a harmonic of f0, up to maxHz.
inline NonHarmonic nonHarmonic(const float* x, const std::vector<double>& w, double f0, double sr,
                               double maxHz = 20000.0) {
    constexpr long kGuard = 10; // main lobe of Kaiser beta 20 is 6.4 bins either side
    const auto p = windowedPower(x, w);
    const double binHz = sr / static_cast<double>(w.size());
    std::vector<bool> harmonic(p.size(), false);
    for (int k = 0; k * f0 < sr / 2 + binHz * kGuard; ++k) {
        const long c = std::lround(k * f0 / binHz);
        for (long b = c - kGuard; b <= c + kGuard; ++b)
            if (b >= 0 && b < static_cast<long>(p.size())) harmonic[static_cast<std::size_t>(b)] = true;
    }
    double sw = 0.0, sw2 = 0.0;
    for (const double v : w) {
        sw += v;
        sw2 += v * v;
    }
    double worst = 0.0, energy = 0.0;
    std::size_t worstBin = 0;
    const auto top = std::min(p.size() - 1, static_cast<std::size_t>(maxHz / binHz));
    for (std::size_t b = 1; b <= top; ++b) {
        if (harmonic[b]) continue;
        energy += p[b];
        if (p[b] > worst) {
            worst = p[b];
            worstBin = b;
        }
    }
    NonHarmonic r;
    r.worstDbfs = 10.0 * std::log10(worst * 4.0 / (sw * sw) + 1e-40);
    r.worstHz = static_cast<double>(worstBin) * binHz;
    r.energyDbfs = 10.0 * std::log10(energy * 4.0 / (static_cast<double>(w.size()) * sw2) + 1e-40);
    return r;
}

/// Hann-windowed DFT of n samples at exactly `hz`, scaled so a sine of amplitude A has modulus A.
inline std::complex<double> dftAt(const float* x, std::size_t n, double hz, double sr) {
    double re = 0.0, im = 0.0, ws = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double h = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n));
        const double ph = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr;
        re += h * x[i] * std::cos(ph);
        im -= h * x[i] * std::sin(ph);
        ws += h;
    }
    return std::complex<double>(re, im) * (2.0 / ws);
}

inline double toneDbfs(const float* x, std::size_t n, double hz, double sr) {
    return 20.0 * std::log10(std::abs(dftAt(x, n, hz, sr)) + 1e-30);
}

/// Averaged power spectrum (Kaiser frames of `frame` samples, hop frame / 4) from x[skip..].
inline std::vector<double> averagePower(const std::vector<float>& x, std::size_t skip, std::size_t frame) {
    const auto w = kaiser(frame);
    std::vector<double> sum(frame / 2 + 1, 0.0);
    for (std::size_t at = skip; at + frame <= x.size(); at += frame / 4) {
        const auto p = windowedPower(x.data() + at, w);
        for (std::size_t i = 0; i < p.size(); ++i) sum[i] += p[i];
    }
    return sum;
}

/// Attenuation in dB of a 0.4375 fs tone (21 kHz at 48 kHz) through the clipper path at low level,
/// against the same render with the bus clipper off. About 0 means no band-limit in that path.
inline double stopbandAttenuationDb(double sr, RenderQuality q) {
    ParamValues v = silentPatch();
    setHeld(v, Layer::Tail, 0.4375 * sr, 0, -40.0f);
    const double hz = probeHz(v, Layer::Tail);
    const auto on = render(v, sr, q, 32768);
    setClip(v, false, 0.0f);
    const auto off = render(v, sr, q, 32768);
    return toneDbfs(off.data() + 8192, 16384, hz, sr) - toneDbfs(on.data() + 8192, 16384, hz, sr);
}

} // namespace km::test::probe
