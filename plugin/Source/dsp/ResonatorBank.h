#pragma once
// ResonatorBank: up to 32 TPT band-pass resonators tuned to note harmonics or to a scale over the
// note, run in parallel 8 wide. BRIEF 6.1, DECISIONS D-055. Used by: color, tonal.
// Damping is a ring time (T60) shared by all resonators, so Q grows with frequency; each band-pass
// has unity gain at its centre, then a tilt in dB per octave. The SIMD paths match the scalar
// reference bit for bit on x64.
// Whole-bank tuning (D-059): on every settings change the centres are pre-compensated so the
// peaks of the whole bank's response sit on the tuned frequencies (bounded solve, at most 6
// rounds). It resolves every peak when neighbours are at least 0.75 bandwidths apart (bandwidth
// ln(1000) / (pi T60) Hz); closer than about 0.64 bandwidths they merge, and peaksResolved()
// says so. Non-finite parameter values are ignored (D-058).

#include "dsp/ParamRamp.h"
#include "dsp/SimdKernels.h"

#include <cstddef>
#include <vector>

namespace km::dsp {

enum class ResonatorTuning { Harmonic, Scale };

/// Scales for ResonatorTuning::Scale: resonator i sits on degree i mod size, octave i / size.
enum class ResonatorScale { Chromatic, Major, NaturalMinor, HarmonicMinor, Phrygian, MinorPentatonic, MajorPentatonic, WholeTone };

class ResonatorBank {
public:
    static constexpr int kMaxResonators = 32;
    static constexpr float kMinDecay = 0.005f; // seconds (T60)
    static constexpr float kMaxDecay = 20.0f;
    static constexpr float kMaxTilt = 24.0f; // dB per octave, either way

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    void setNoteHz(float f0) noexcept;
    void setCount(int n) noexcept; // 1 to kMaxResonators
    void setTuning(ResonatorTuning t) noexcept;
    void setScale(ResonatorScale s) noexcept;
    void setDecay(float t60Seconds) noexcept;
    void setTilt(float dbPerOctave) noexcept; // gain of resonator i: (f_i / f_0)^(tilt / 6.02), +-kMaxTilt
    void setMix(float wet) noexcept;          // 0 dry to 1 wet, ramped over 32 samples
    void setSimdPath(simd::Path p) noexcept;
    simd::Path simdPath() const noexcept { return path_; }

    int count() const noexcept { return count_; }
    /// Tuned frequency of resonator i (before the 0.45 fs mute), from the current settings.
    double resonatorHz(int i) const noexcept;
    /// True when every peak of the whole bank sits within 1 cent of its tuned frequency, for the
    /// settings last applied (by updateCoefficients(), reset() or process()).
    bool peaksResolved() const noexcept { return resolved_; }
    /// Worst whole-bank peak error in cents predicted by the solve (infinite if peaks merged).
    double peakErrorCents() const noexcept { return peakErrorCents_; }
    void updateCoefficients() noexcept; // applies changed settings (reset() and process() call it)

    void process(float* data, std::size_t n) noexcept; // in place, any n

private:
    double sr_ = 48000.0;
    std::size_t maxBlock_ = 0;
    float f0_ = 55.0f, decay_ = 0.5f, tilt_ = 0.0f;
    int count_ = 16;
    ResonatorTuning tuning_ = ResonatorTuning::Harmonic;
    ResonatorScale scale_ = ResonatorScale::NaturalMinor;
    bool dirty_ = true;
    bool resolved_ = true;
    double peakErrorCents_ = 0.0;
    bool pathSet_ = false;
    simd::Path path_ = simd::Path::Scalar;
    ParamRamp mix_{1.0f};
    simd::SvfBank bank_{};
    std::vector<float> acc_; // maxBlock * 8 partial sums, allocated in prepare
};

} // namespace km::dsp
