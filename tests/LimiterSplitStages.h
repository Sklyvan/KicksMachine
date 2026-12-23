#pragma once
// The oracle of the limiter split (docs/contracts/limiter-per-note.md, rules 1 and 2), built from
// KickVoice::processTimbre and the two real stages of dsp::TruePeakLimiter in separate objects:
//
//   note:   timbre x max(gain, 1) -> its own smoothing stage, reset at the note-on -> x min(gain, 1)
//   sum:    the notes enter smoothingLatencySamples() after their note-on with the declick weights
//           (LimiterSplit.h), then one verification stage that starts at the first note-on.
//
// It needs TruePeakLimiter::processSmoothingOnly and smoothingLatencySamples.

#include "LimiterSplit.h"

namespace km::test::split {

/// The smoothing stage alone on a fresh limiter, in chunks of `chunk`. Same length as the input; the
/// output trails it by smoothingLatencySamples().
inline std::vector<float> smoothingStage(std::vector<float> x, double sr = kSr, std::size_t chunk = 512) {
    km::dsp::TruePeakLimiter limiter;
    limiter.prepare(sr, 512);
    for (std::size_t i = 0; i < x.size(); i += chunk) limiter.processSmoothingOnly(x.data() + i, std::min(chunk, x.size() - i));
    return x;
}

/// The verification stage alone, likewise; the output trails by verificationLatencySamples().
inline std::vector<float> verificationStage(std::vector<float> x, double sr = kSr, std::size_t chunk = 512) {
    km::dsp::TruePeakLimiter limiter;
    limiter.prepare(sr, 512);
    for (std::size_t i = 0; i < x.size(); i += chunk)
        limiter.processVerificationOnly(x.data() + i, std::min(chunk, x.size() - i));
    return x;
}

inline std::int64_t smoothingLatency(double sr) {
    km::dsp::TruePeakLimiter limiter;
    limiter.prepare(sr, 512);
    return limiter.smoothingLatencySamples();
}

/// `n` samples of one note's stream before the mix; index 0 is the note-on sample.
inline std::vector<float> noteStream(const km::engine::ParamValues& effective, int note, int velocity, std::int64_t n,
                                     double sr = kSr, double bpm = 150.0) {
    Timbre t = timbreOf(effective, note, velocity, n, sr, bpm);
    const km::dsp::ScopedNoDenormals noDenormals;
    const float up = std::max(t.gain, 1.0f), down = std::min(t.gain, 1.0f);
    for (auto& v : t.samples) v *= up;
    auto out = smoothingStage(std::move(t.samples), sr);
    for (auto& v : out) v *= down;
    return out;
}

struct OracleNote {
    std::int64_t at = 0;
    int note = 29;
    int velocity = 127;
    km::engine::ParamValues effective; ///< as of this note-on
};

/// The engine's output over [0, total) for notes that all come before the engine goes idle.
inline std::vector<float> splitOracle(const std::vector<OracleNote>& notes, std::int64_t total, double sr = kSr,
                                      double bpm = 150.0) {
    std::vector<float> out(static_cast<std::size_t>(total), 0.0f);
    if (notes.empty()) return out;
    std::vector<Layered> layered;
    for (const auto& n : notes)
        layered.push_back({n.at, n.at + smoothingLatency(sr),
                           declickSamples(n.effective.get(km::engine::pid::kDeclickMs), sr),
                           noteStream(n.effective, n.note, n.velocity, total - n.at, sr, bpm)});
    const auto mix = mixNotes(layered, total);
    const auto first = static_cast<std::ptrdiff_t>(notes.front().at);
    const auto sum = verificationStage(std::vector<float>(mix.begin() + first, mix.end()), sr);
    std::copy(sum.begin(), sum.end(), out.begin() + first);
    return out;
}

} // namespace km::test::split
