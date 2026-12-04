#pragma once
// NonlinearStage: runs a chain of memoryless shapers, and any linear blocks between them, inside
// ONE oversampling up/down pair (BRIEF 6.2 grouping rule; skill adaa-and-oversampling-rules).
// Used by: every layer's clip/drive chain in both renderers.
//
// Stages are processed in order at the oversampled rate. A stage needs reset() and
// process(float*, std::size_t); optionally prepare(double highRate, int highMaxBlock) (called
// with the oversampled rate and block), setOrder(AdaaOrder) with orderLocked() and
// delayHalfSamples() (its delay in half samples at the high rate, so the reference FIR round trip
// stays a whole number of samples). Configure the ADAA order before prepare(): it sets the
// declared inner delay. For liveQuality() a non-shaper stage declares its peak gain with
// peakGain() or `static constexpr bool kPeakGainAtMostUnity = true`.
//
// Renderer settings (BRIEF 6.4): live = IIR 4x + ADAA1 (HQ: IIR 8x + ADAA1), reference = FIR 8x + ADAA2.
// Shapers inside feedback loops must not use this ADAA path (oversampling only): set that stage to
// AdaaOrder::None. The quality presets of prepare() leave a stage at None alone; the explicit
// group-wide setAdaaOrder() changes it. A stage locked with lockOrder() keeps its order under
// both; only the stage's own setOrder() changes it.

#include "dsp/Denormals.h"
#include "dsp/Oversampler.h"
#include "dsp/Realtime.h"
#include "dsp/Shapers.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <tuple>

namespace km::dsp {

enum class AdaaOrder { None = 0, First = 1, Second = 2 };

/// Anti-aliasing quality per renderer (BRIEF 6.2 and 6.4). ADAA2 appears only in Reference.
enum class RenderQuality { Eco, Live, LiveHq, Reference };

struct QualitySettings {
    int factor;
    OversamplingFilter filter;
    AdaaOrder order;
};

constexpr QualitySettings qualitySettings(RenderQuality q) noexcept {
    switch (q) {
    case RenderQuality::Eco: return {2, OversamplingFilter::LiveIir, AdaaOrder::First};
    case RenderQuality::Live: return {4, OversamplingFilter::LiveIir, AdaaOrder::First};
    case RenderQuality::LiveHq: return {8, OversamplingFilter::LiveIir, AdaaOrder::First};
    case RenderQuality::Reference: return {8, OversamplingFilter::ReferenceFir, AdaaOrder::Second};
    }
    return {4, OversamplingFilter::LiveIir, AdaaOrder::First};
}

// D-018, D-089: the live renderer runs a shaper group in RenderQuality::LiveHq (IIR 8x) when a
// shaper's effective level (input level x |drive| x slope) exceeds that shape's
// kLiveHqSwitchLevel: +3 dB (kLiveHqGainThreshold, Shapers.h) for the smooth curves, 1.0 for
// HardClip. Parameters are clamped upstream; a NaN level or gain still picks LiveHq (fail safe).

/// Slope of shape Fn at the origin (Fn::kSmallSignalGain, required by the Shape concept).
template <Shape Fn>
constexpr double smallSignalGain() noexcept {
    return Fn::kSmallSignalGain;
}

/// Live quality for an effective level (input level x |drive| x slope) against a switch level
/// (D-089). Live only when level <= switchLevel; NaN gives LiveHq.
constexpr RenderQuality liveQualityForGain(double effectiveGain, double switchLevel = kLiveHqGainThreshold) noexcept {
    return effectiveGain <= switchLevel ? RenderQuality::Live : RenderQuality::LiveHq;
}

/// Live quality for one shaper Fn at pre-gain `drive` on a full-scale input (D-018, D-089):
/// HardClip at unity runs at 4x and at any higher drive at 8x; Overdrive at unity (+12 dB) at 8x.
template <Shape Fn>
constexpr RenderQuality liveQualityFor(float drive) noexcept {
    const double d = static_cast<double>(drive);
    return liveQualityForGain((d < 0.0 ? -d : d) * smallSignalGain<Fn>(), Fn::kLiveHqSwitchLevel);
}

/// One memoryless shaper with drive (pre-gain), output gain and a selectable ADAA order.
template <typename Fn>
class ShaperStage {
    static_assert(Shape<Fn>, "a ShaperStage shape needs f, F, F2, kSmallSignalGain (slope at the origin) and "
                             "peak(a); see Shapers.h");

public:
    /// Explicit per-stage order; always applies, even to a locked stage.
    void setOrder(AdaaOrder order) noexcept { order_ = order; }
    AdaaOrder order() const noexcept { return order_; }
    /// Keeps the current order under the group-wide setAdaaOrder() and the quality presets.
    void lockOrder(bool locked = true) noexcept { locked_ = locked; }
    /// True when locked with lockOrder().
    bool orderLocked() const noexcept { return locked_; }
    /// True when the quality presets leave the order alone: locked, or at AdaaOrder::None (a
    /// shaper inside a feedback loop).
    bool presetsKeepOrder() const noexcept { return locked_ || order_ == AdaaOrder::None; }
    void setDrive(float drive) noexcept { drive_ = drive; }
    void setOutputGain(float gain) noexcept { gain_ = gain; }
    float drive() const noexcept { return drive_; }
    float outputGain() const noexcept { return gain_; }
    /// |drive| times the shape's slope at the origin, for a full-scale input (D-018, D-089).
    double smallSignalGain() const noexcept { return magnitude(drive_) * Fn::kSmallSignalGain; }
    /// The shape's 8x switch level (D-089): LiveHq when input level x smallSignalGain() exceeds it.
    static constexpr double liveHqSwitchLevel() noexcept { return Fn::kLiveHqSwitchLevel; }
    /// Peak of the output for inputs of peak `inputPeak`: |output gain| x peak of f over
    /// |x| <= inputPeak |drive|.
    double outputPeak(double inputPeak) const noexcept {
        return magnitude(gain_) * Fn::peak(inputPeak * magnitude(drive_));
    }

    /// Block interface (P1-DSP-001): no buffers, so prepare() only resets.
    void prepare(double sampleRate, int maxBlock) noexcept {
        adaa1_.prepare(sampleRate, maxBlock);
        adaa2_.prepare(sampleRate, maxBlock);
    }

    void reset() noexcept {
        adaa1_.reset();
        adaa2_.reset();
    }

    /// Delay in half samples at the rate the stage runs at: ADAA1 adds 1/2, ADAA2 adds 1.
    int delayHalfSamples() const noexcept { return static_cast<int>(order_); }

    void process(float* data, std::size_t n) noexcept {
        switch (order_) {
        case AdaaOrder::None: processNaive<Fn>(data, n, drive_, gain_); break;
        case AdaaOrder::First: adaa1_.process(data, n, drive_, gain_); break;
        case AdaaOrder::Second: adaa2_.process(data, n, drive_, gain_); break;
        }
    }

private:
    static double magnitude(float v) noexcept {
        const double d = static_cast<double>(v);
        return d < 0.0 ? -d : d;
    }

    Adaa1<Fn> adaa1_;
    Adaa2<Fn> adaa2_;
    AdaaOrder order_ = AdaaOrder::First;
    bool locked_ = false;
    float drive_ = 1.0f;
    float gain_ = 1.0f;
};

template <typename... Stages>
class NonlinearStage {
    static_assert(sizeof...(Stages) > 0, "NonlinearStage needs at least one stage");

public:
    /// Sets the ADAA order of every stage that has one, except stages locked with lockOrder().
    /// Explicit: it also moves stages at AdaaOrder::None. Call before prepare().
    void setAdaaOrder(AdaaOrder order) noexcept {
        forEach([order](auto& s) {
            if constexpr (requires { s.setOrder(order); }) {
                bool keep = false;
                if constexpr (requires { s.orderLocked(); }) keep = s.orderLocked();
                if (!keep) s.setOrder(order);
            }
        });
    }

    /// Allocates; call off the audio thread.
    void prepare(double sampleRate, int maxBlock, int factor, OversamplingFilter filter) {
        int halves = 0;
        forEach([&halves](auto& s) {
            if constexpr (requires { s.delayHalfSamples(); }) halves += s.delayHalfSamples();
        });
        oddHalf_ = halves % 2;
        maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
        os_.prepare(sampleRate, static_cast<int>(maxBlock_), factor, filter, halves / 2);
        const double highRate = sampleRate * os_.factor();
        const int highBlock = static_cast<int>(maxBlock_) * os_.factor();
        forEach([highRate, highBlock](auto& s) {
            if constexpr (requires { s.prepare(highRate, highBlock); }) s.prepare(highRate, highBlock);
        });
        reset();
    }

    /// Applies a renderer quality: the preset's ADAA order on every shaper except those at
    /// AdaaOrder::None or locked (presetsKeepOrder()), then factor and filter family.
    /// prepare(sampleRate, maxBlock) alone selects RenderQuality::Live, the BRIEF 6.2 default
    /// (D-026): reference renderers must pass RenderQuality::Reference explicitly.
    void prepare(double sampleRate, int maxBlock, RenderQuality quality = RenderQuality::Live) {
        const QualitySettings q = qualitySettings(quality);
        forEach([order = q.order](auto& s) {
            if constexpr (requires { s.setOrder(order); }) {
                bool keep = false;
                if constexpr (requires { s.presetsKeepOrder(); }) keep = s.presetsKeepOrder();
                if (!keep) s.setOrder(order);
            }
        });
        prepare(sampleRate, maxBlock, q.factor, q.filter);
    }

    void reset() noexcept {
        os_.reset();
        forEach([](auto& s) { s.reset(); });
    }

    /// Live quality for this group (D-018, D-089): carries the input level (inputPeak, default 1 =
    /// 0 dBFS) through the stages in order. Each shaper sees eff = level x |drive| x slope and asks
    /// for LiveHq when eff exceeds its shape's kLiveHqSwitchLevel; then level =
    /// shaper.outputPeak(level). A linear stage multiplies the level by its peakGain(), or declares
    /// kPeakGainAtMostUnity. A NaN anywhere gives LiveHq (parameters are clamped upstream; this is
    /// the fail-safe). Pass the result to prepare(); allocation-free.
    RenderQuality liveQuality(double inputPeak = 1.0) const noexcept {
        double level = inputPeak < 0.0 ? -inputPeak : inputPeak;
        bool hq = !(level == level); // NaN input: fail safe
        std::apply([&level, &hq](const Stages&... s) { (visitLevel(s, level, hq), ...); }, stages_);
        return hq ? RenderQuality::LiveHq : RenderQuality::Live;
    }

    /// In place, any n (chunked internally by maxBlock).
    void process(float* data, std::size_t n) noexcept KM_REALTIME {
        const ScopedNoDenormals noDenormals;
        os_.process(data, n, [this](std::span<float> hi) noexcept {
            forEach([hi](auto& s) { s.process(hi.data(), hi.size()); });
        });
    }

    template <std::size_t I>
    auto& stage() noexcept {
        return std::get<I>(stages_);
    }

    /// Whole base-rate samples to trim or report. Exact for the reference FIR with ADAA2/None stages.
    int latencySamples() const noexcept {
        return oddHalf_ ? static_cast<int>(std::lround(latencyExact())) : os_.latencySamples();
    }
    /// Round-trip latency in base-rate samples, including the ADAA delays.
    double latencyExact() const noexcept { return os_.latencyExact() + 0.5 * oddHalf_ / os_.factor(); }

    const Oversampler& oversampler() const noexcept { return os_; }

private:
    /// One step of liveQuality(): shapers record level x small-signal gain and pass their output
    /// peak on; linear stages scale the level by their peak gain.
    template <typename S>
    static void visitLevel(const S& s, double& level, bool& hq) noexcept {
        if constexpr (requires(const S& t) {
                          t.smallSignalGain();
                          t.outputPeak(1.0);
                          t.liveHqSwitchLevel();
                      }) {
            if (liveQualityForGain(level * s.smallSignalGain(), s.liveHqSwitchLevel()) == RenderQuality::LiveHq)
                hq = true;
            level = s.outputPeak(level);
        } else if constexpr (requires(const S& t) { t.peakGain(); }) {
            level *= s.peakGain();
        } else {
            static_assert(requires { requires S::kPeakGainAtMostUnity; },
                          "liveQuality(): a non-shaper stage needs peakGain() or "
                          "static constexpr bool kPeakGainAtMostUnity = true");
        }
    }

    template <typename F>
    void forEach(F&& f) {
        std::apply([&f](auto&... s) { (f(s), ...); }, stages_);
    }

    std::tuple<Stages...> stages_{};
    Oversampler os_;
    std::size_t maxBlock_ = 1;
    int oddHalf_ = 0;
};

} // namespace km::dsp
