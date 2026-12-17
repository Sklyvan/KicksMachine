#pragma once
// ResonatorBank: up to 32 TPT band-pass resonators tuned to note harmonics or to a scale over the
// note, run in parallel 8 wide. BRIEF 6.1, DECISIONS D-055. Used by: color, tonal.
// Damping is a ring time (T60) shared by all resonators, so Q grows with frequency; each band-pass
// has unity gain at its centre, then a tilt in dB per octave. The SIMD paths match the scalar
// reference bit for bit on x64.
// Whole-bank tuning (D-059, D-176): the centres are pre-compensated so the peaks of the whole
// bank's response sit on the tuned frequencies (bounded solve: each peak bracketed in its window
// half-way to the neighbours, damped rounds, at most 80). Cost for 32 resonators: 0.1 to 0.9 ms
// for typical settings; the slowest settings found by a search of the setting space converge
// slowly near spacing 0.45 to 0.55 bandwidths and take 3.3 ms at 48 kHz and 4.0 ms at 192 kHz
// (D-176 amended, BM_ResonatorBankRetune cases 7 to 9); the construction bounds it at about 80
// rounds of 32 bracketed searches. It resolves every peak when neighbours are at least 0.6
// bandwidths apart (bandwidth ln(1000) / (pi T60) Hz), the tilt is within +-6 dB/oct and the
// lowest Q is at least 1.4, or, without tilt, whenever neighbours are at least 0.75 bandwidths
// apart. Outside that a peak can merge into a neighbour's, or float rounding of the coefficients
// can move it by more than 1 cent, and peaksResolved() says so. Non-finite parameter values are
// ignored (D-058).
//
// Threads (D-176): the solve never runs on the audio thread. design() and updateCoefficients()
// are the non-real-time path (prepare() calls the latter). On the audio thread, the setters only
// record the settings, and reset() and process() apply either a design that matches the current
// settings and sample rate, published by one non-real-time thread with publishDesign() (wait-free
// triple buffer), or else the plain tuning (each centre on its target, no compensation: one tan,
// pow and exp2 per resonator). A stale design (other settings or sample rate) is never applied.
// Until a solved design arrives the bank plays the plain tuning: correct for one resonator, but
// for a full bank near the slow settings the composite peaks sit 10 to 40 cents off and a few
// merge into a neighbour; that lasts as long as the producer takes (one solve plus scheduling).

#include "dsp/ParamRamp.h"
#include "dsp/SimdKernels.h"
#include "dsp/TripleBuffer.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::dsp {

enum class ResonatorTuning { Harmonic, Scale };

/// Scales for ResonatorTuning::Scale: resonator i sits on degree i mod size, octave i / size.
enum class ResonatorScale { Chromatic, Major, NaturalMinor, HarmonicMinor, Phrygian, MinorPentatonic, MajorPentatonic, WholeTone };

/// Everything the coefficients depend on, apart from the sample rate.
struct ResonatorSettings {
    float noteHz = 55.0f;
    float decay = 0.5f; // T60, seconds
    float tilt = 0.0f;  // dB per octave
    int count = 16;
    ResonatorTuning tuning = ResonatorTuning::Harmonic;
    ResonatorScale scale = ResonatorScale::NaturalMinor;
    friend bool operator==(const ResonatorSettings&, const ResonatorSettings&) = default;
};

/// Coefficients for one setting at one sample rate (plain data, trivially copyable).
struct ResonatorDesign {
    static constexpr std::size_t kMax = simd::SvfBank::kMax;
    ResonatorSettings settings{};
    double sampleRate = 0.0;     // 0: empty
    bool compensated = false;    // the whole-bank solve ran
    bool resolved = true;        // every whole-bank peak of the float coefficients within 1 cent (known only when compensated)
    double peakErrorCents = 0.0; // worst whole-bank peak error of the float coefficients (infinite: a peak merged, or no solve)
    std::size_t padded = 0;
    float a1[kMax]{}, a2[kMax]{}, a3[kMax]{}, gain[kMax]{};
};

class ResonatorBank {
public:
    static constexpr int kMaxResonators = 32;
    static constexpr float kMinDecay = 0.005f; // seconds (T60)
    static constexpr float kMaxDecay = 20.0f;
    static constexpr float kMaxTilt = 24.0f; // dB per octave, either way

    void prepare(double sampleRate, int maxBlock) noexcept; // non-real-time: runs the solve
    void reset() noexcept;                                  // real-time: no solve

    // Real-time: record the setting; reset() or process() applies it (D-176).
    void setNoteHz(float f0) noexcept;
    void setCount(int n) noexcept; // 1 to kMaxResonators
    void setTuning(ResonatorTuning t) noexcept;
    void setScale(ResonatorScale s) noexcept;
    void setDecay(float t60Seconds) noexcept;
    void setTilt(float dbPerOctave) noexcept; // gain of resonator i: (f_i / f_0)^(tilt / 6.02), +-kMaxTilt
    void setMix(float wet) noexcept;          // 0 dry to 1 wet, ramped over 32 samples
    void setSimdPath(simd::Path p) noexcept;
    simd::Path simdPath() const noexcept { return path_; }

    /// The current settings. Thread: the thread that calls the setters, reset() and process()
    /// (the audio thread), or any thread while that one is not running. A producer thread must
    /// not read it while audio runs (the setters write it unsynchronised): it keeps its own copy
    /// of the settings it designs for, and the exact-match rule rejects a design that went stale.
    const ResonatorSettings& settings() const noexcept { return settings_; }
    int count() const noexcept { return settings_.count; }
    /// Tuned frequency of resonator i (before the 0.45 fs mute), from the current settings.
    double resonatorHz(int i) const noexcept;
    /// True when every peak of the whole bank sits within 1 cent of its tuned frequency, for the
    /// design last applied (false for the plain tuning of more than one resonator: not checked).
    /// Decided on the coefficients as applied, after rounding to float (D-176 amended): the solve
    /// converges in double, and near spacing 0.5 bandwidths the rounding alone can move a peak by
    /// more than 1 cent, so a converged solve can still be reported unresolved.
    bool peaksResolved() const noexcept { return resolved_; }
    /// Worst whole-bank peak error in cents of the applied float coefficients, measured by one
    /// more peak search on their exact transfer function after the solve (infinite if a peak has
    /// no maximum of its own, or if the plain tuning is applied).
    double peakErrorCents() const noexcept { return peakErrorCents_; }
    /// True when the applied coefficients come from the whole-bank solve for the current settings.
    bool compensated() const noexcept { return compensated_; }

    /// Non-real-time: coefficients for `s` at `sampleRate`, with the whole-bank solve when
    /// `compensate`, else the plain tuning. No allocation. Solve cost for 32 resonators: 0.1 to
    /// 0.9 ms for typical settings, 3.3 ms (48 kHz) and 4.0 ms (192 kHz) for the slowest settings
    /// found (see the header comment and D-176 amended).
    static void design(const ResonatorSettings& s, double sampleRate, ResonatorDesign& out, bool compensate = true) noexcept;
    /// Number of compensated designs computed so far in this process (all instances).
    static std::uint64_t solveCount() noexcept;

    /// Non-real-time: solve for the current settings and apply the result now (D-176).
    /// Thread: like prepare(), only while the audio thread is not running this bank (it reads the
    /// settings and writes the coefficients that process() reads, without synchronisation). For
    /// offline renders and setup; a live change goes through design() and publishDesign().
    void updateCoefficients() noexcept;
    /// One non-real-time producer thread: hands a design to the audio thread (wait-free). It is
    /// applied at the next reset() or process() if its settings and sample rate are current.
    void publishDesign(const ResonatorDesign& d) noexcept;

    void process(float* data, std::size_t n) noexcept; // in place, any n

private:
    void applyPending() noexcept;
    void apply(const ResonatorDesign& d) noexcept;

    double sr_ = 48000.0;
    std::size_t maxBlock_ = 0;
    ResonatorSettings settings_{};
    bool dirty_ = true; // settings changed since the applied design
    bool resolved_ = true;
    bool compensated_ = false;
    double peakErrorCents_ = 0.0;
    bool pathSet_ = false;
    simd::Path path_ = simd::Path::Scalar;
    ParamRamp mix_{1.0f};
    simd::SvfBank bank_{};
    ResonatorDesign scratch_{};                // plain designs on the audio thread, solves in updateCoefficients()
    TripleBuffer<ResonatorDesign> published_{}; // designs from the non-real-time thread
    std::vector<float> acc_;                    // maxBlock * 8 partial sums, allocated in prepare
};

} // namespace km::dsp
