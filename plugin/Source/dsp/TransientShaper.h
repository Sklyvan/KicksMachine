#pragma once
// TransientShaper: level-independent attack and sustain shaping (feature P3-DSP-019). BRIEF 6.1,
// DECISIONS D-103. Used by: the bus (raw and others).
//
// From the detector level L (PowerDetector, dB, linked over channels), three followers in dB:
//   E1 attack 0.5 ms, release 30 ms (fast)   E2 attack 25 ms, release 30 ms (slow attack)
//   E3 attack 0.5 ms, release 300 ms (slow release)
//   onset excess  A = max(0, E1 - E2)   (positive for ~25 ms after a level rise)
//   tail deficit  S = max(0, E3 - E1)   (positive while the level falls)
//   gain dB = attack * min(A, 12) + sustain * min(S, 12), attack and sustain in [-1, 1] (ramped).
// A steady signal gives A = S = 0 (gain exactly 1); so does attack = sustain = 0, which is an
// exact passthrough. Per sample: block-size independent. No lookahead, no latency.

#include "dsp/Crossover.h"
#include "dsp/ParamRamp.h"

#include <cstddef>

namespace km::dsp {

class TransientShaper {
public:
    static constexpr float kMaxGainDb = 12.0f; // per component
    static constexpr double kFastMs = 0.5, kSlowAttackMs = 25.0, kReleaseMs = 30.0, kSlowReleaseMs = 300.0;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    void setAttack(float amount) noexcept;  // -1 to 1, ramped
    void setSustain(float amount) noexcept; // -1 to 1, ramped

    /// In place; right == nullptr for mono. Linked: both channels get the same gain.
    void process(float* left, float* right, std::size_t n) noexcept;

    float gainDb() const noexcept { return gainDb_; }

private:
    PowerDetector det_;
    ParamRamp attack_{0.0f}, sustain_{0.0f};
    float cFast_ = 1.0f, cSlowAttack_ = 1.0f, cRelease_ = 1.0f, cSlowRelease_ = 1.0f;
    float e1_ = PowerDetector::kFloorDb, e2_ = PowerDetector::kFloorDb, e3_ = PowerDetector::kFloorDb;
    float gainDb_ = 0.0f;
};

} // namespace km::dsp
