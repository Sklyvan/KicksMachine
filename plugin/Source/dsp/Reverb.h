#pragma once
// Reverb: the reverb module with a type switch, FDN (default) or Dattorro plate (feature
// P3-DSP-017). BRIEF 6.1, DECISIONS D-074. Used by: GatedReverb and the layer graph.
//
// Only the active engine runs. A type change crossfades over kDefaultCrossfadeMs: the new engine
// starts from a clean state with its input faded in, the old engine keeps its input and its
// output fades out (raised-cosine curves), then it is reset and stops. No step or kink reaches
// the output, so the switch never clicks. A switch requested during a fade starts when that fade
// ends. Common setters reach both engines; the decay range is the one both engines share.

#include "dsp/FdnReverb.h"
#include "dsp/ParamRamp.h"
#include "dsp/PlateReverb.h"
#include "dsp/Realtime.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::dsp {

enum class ReverbType : std::uint8_t { Fdn = 0, Plate = 1 };

class Reverb {
public:
    static constexpr float kDefaultCrossfadeMs = 20.0f;
    static constexpr float kMaxCrossfadeMs = 1000.0f; // setCrossfadeMs() clamps to 0 to this
    /// One decay range for both engines, so a type switch never changes the decay: the larger
    /// minimum (the plate's 0.55 s) and the smaller maximum (D-073).
    static constexpr float kMinDecay = FdnCore::kMinDecay > PlateReverb::kMinDecay ? FdnCore::kMinDecay : PlateReverb::kMinDecay;
    static constexpr float kMaxDecay = FdnCore::kMaxDecay < PlateReverb::kMaxDecay ? FdnCore::kMaxDecay : PlateReverb::kMaxDecay;

    /// Allocates both engines; call off the audio thread.
    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;

    /// Starts a crossfade to t. During a running crossfade the request waits until that fade
    /// ends (only the latest request is kept), so no engine is ever cut off mid-fade.
    void setType(ReverbType t) noexcept;
    /// The engine running or being faded in.
    ReverbType type() const noexcept { return type_; }
    /// The latest setType() value (differs from type() while a switch waits).
    ReverbType requestedType() const noexcept { return requested_; }
    bool crossfading() const noexcept { return fadeLeft_ > 0; }
    void setCrossfadeMs(float ms) noexcept; // 0 switches at once (tests); default 20 ms

    void setDecay(float t60Seconds) noexcept;
    void setHfDamping(float ratio) noexcept;
    void setDampingFrequency(float hz) noexcept;
    void setModulation(float depthMs, float rateHz) noexcept;
    void setPreDelayMs(float ms) noexcept;
    void setMix(float wet) noexcept;

    FdnReverb& fdn() noexcept { return fdn_; }
    PlateReverb& plate() noexcept { return plate_; }

    /// In place, mono, any n.
    void process(float* data, std::size_t n) noexcept KM_REALTIME;

private:
    void runEngine(ReverbType t, float* data, std::size_t n) noexcept;
    void resetEngine(ReverbType t) noexcept;
    void startSwitch() noexcept; // begins the fade from type_ to requested_ (no fade running)

    FdnReverb fdn_;
    PlateReverb plate_;
    ReverbType type_ = ReverbType::Fdn;
    ReverbType requested_ = ReverbType::Fdn;
    ReverbType old_ = ReverbType::Fdn;
    double sr_ = 48000.0;
    float crossfadeMs_ = kDefaultCrossfadeMs;
    std::size_t maxBlock_ = 1;
    std::size_t fadeLen_ = 0, fadeLeft_ = 0;
    double fadeC_ = 1.0, fadeS_ = 0.0, fadeRotC_ = 1.0, fadeRotS_ = 0.0; // cos of the fade phase
    ParamRamp mix_{1.0f};
    std::vector<float> dry_, oldWet_;
};

} // namespace km::dsp
