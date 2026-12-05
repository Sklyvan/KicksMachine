#pragma once
// NonlinearStage: runs a chain of memoryless shapers, and any linear blocks between them, inside
// ONE oversampling up/down pair (BRIEF 6.2 grouping rule; skill adaa-and-oversampling-rules).
// Used by: every layer's clip/drive chain in both renderers.
//
// Stages are processed in order at the oversampled rate. A stage needs reset() and
// process(float*, std::size_t); optionally prepare(double highRate, int highMaxBlock) (called
// with the oversampled rate and block) and delayHalfSamples() (its delay in half samples at the
// high rate, so the reference FIR round trip stays a whole number of samples). A stage with an
// ADAA order has setOrder(AdaaOrder) and must also have order() (the order it runs) and
// limitOrder(const OrderCapKey&, AdaaOrder) (the group's cap); optionally orderLocked() and
// presetsKeepOrder(). NonlinearStage static_asserts this (StageOrderProtocol). Configure the
// ADAA order before prepare(): it sets the declared inner delay. For liveQuality() a non-shaper
// stage declares its peak gain with
// peakGain() or `static constexpr bool kPeakGainAtMostUnity = true`, and optionally its
// small-signal gain (largest |H| over frequency) with smallSignalGain().
//
// Renderer settings (BRIEF 6.4): live = IIR 4x + ADAA1 (HQ: IIR 8x + ADAA1), reference = FIR 8x + ADAA2.
// Shapers inside feedback loops must not use this ADAA path (oversampling only): set that stage to
// AdaaOrder::None. The quality presets of prepare() leave a stage at None alone; the explicit
// group-wide setAdaaOrder() changes it. A stage locked with lockOrder() keeps its order under
// both; only the stage's own setOrder() changes it.
// ADAA2 never runs on a live path (BRIEF 6.2, P1-DSP-013, D-089 lock semantics): every prepare()
// with the live IIR filter (Eco, Live, LiveHq, or the four-argument form) caps each stage at
// AdaaOrder::First, locked or not. The cap only lowers: a lock keeps a lower order (None, First)
// and never upgrades a stage; a stage locked at Second runs Second again in a reference group.

#include "dsp/Denormals.h"
#include "dsp/Oversampler.h"
#include "dsp/Realtime.h"
#include "dsp/Shapers.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <limits>
#include <span>
#include <tuple>
#include <type_traits>

namespace km::dsp {

enum class AdaaOrder { None = 0, First = 1, Second = 2 };

/// Anti-aliasing quality per renderer (BRIEF 6.2 and 6.4). ADAA2 appears only in Reference.
/// Live is the zero value, so a value-initialised or defaulted quality is never Eco (D-151).
enum class RenderQuality { Live = 0, Eco = 1, LiveHq = 2, Reference = 3 };
static_assert(RenderQuality{} == RenderQuality::Live, "a defaulted RenderQuality must be Live");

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

// D-018, D-089: the live renderer runs a shaper group in RenderQuality::LiveHq (IIR 8x) when, at
// any shaper, either
//  - the effective level (peak level reaching it x |drive| x slope) exceeds that shape's
//    kLiveHqSwitchLevel: +3 dB (kLiveHqGainThreshold, Shapers.h) for the smooth curves, 1.0 for
//    HardClip; or
//  - the composite small-signal gain reaching its argument (input peak x the product of
//    |drive| x slope x |output gain| of every earlier shaper and the small-signal gain of every
//    linear stage, x its own |drive| x slope; no saturation credit) exceeds +3 dB.
// Parameters are clamped upstream; a NaN level or gain still picks LiveHq (fail safe).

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

template <typename... Stages>
class NonlinearStage;

/// Passkey for limitOrder(): only NonlinearStage can make one, so only a group sets a stage's
/// order cap and nothing else can raise it (PR #3 review round 8). Not copyable or movable; a
/// wrapper stage forwards the reference it is given.
class OrderCapKey {
    template <typename... Stages>
    friend class NonlinearStage;
    constexpr OrderCapKey() noexcept = default;

public:
    OrderCapKey(const OrderCapKey&) = delete;
    OrderCapKey& operator=(const OrderCapKey&) = delete;
};

/// A stage has an ADAA order when it has setOrder(AdaaOrder).
template <typename S>
concept HasAdaaOrder = requires(S& s, AdaaOrder o) { s.setOrder(o); };

/// The ADAA order protocol (D-089): a stage with an ADAA order also reports the order it runs
/// (order()) and takes the group's cap (limitOrder()). Stages without an order pass trivially.
/// NonlinearStage static_asserts it for every stage, so the live cap covers every ordered stage.
template <typename S>
concept StageOrderProtocol = !HasAdaaOrder<S> || requires(S& s, const S& c, const OrderCapKey& k, AdaaOrder o) {
    s.limitOrder(k, o);
    { c.order() } -> std::same_as<AdaaOrder>;
};

/// One memoryless shaper with drive (pre-gain), output gain and a selectable ADAA order.
template <typename Fn>
class ShaperStage {
    static_assert(Shape<Fn>, "a ShaperStage shape needs f, F, F2, kSmallSignalGain (slope at the origin) and "
                             "peak(a); see Shapers.h");

public:
    /// Explicit per-stage order; always applies, even to a locked stage, within the cap of the
    /// group's last prepare() (limitOrder()): asked for Second in a live IIR group, it runs First.
    void setOrder(AdaaOrder order) noexcept {
        requested_ = order;
        order_ = capped(requested_, highest_);
    }
    /// The order process() runs: the requested order, capped by limitOrder().
    AdaaOrder order() const noexcept { return order_; }
    /// The order asked for (setOrder(), the quality presets or setAdaaOrder()), before the cap.
    /// Persist this, not order(): a stage locked at Second reports Second here under Live.
    AdaaOrder requestedOrder() const noexcept { return requested_; }
    /// Highest order the stage may run. NonlinearStage::prepare() sets it from the filter family:
    /// First for the live IIR (Eco, Live, LiveHq), Second for the reference FIR. It only lowers
    /// the order and keeps the requested one, so a stage locked at Second runs Second again once
    /// its group is prepared for the reference. Only a NonlinearStage can make the key.
    void limitOrder(const OrderCapKey&, AdaaOrder highest) noexcept {
        highest_ = highest;
        order_ = capped(requested_, highest_);
    }
    /// Keeps the requested order under the group-wide setAdaaOrder() and the quality presets.
    /// The lock keeps a lower order than the preset's (None for a shaper inside a feedback loop,
    /// First in a reference group); it never upgrades a stage and never puts ADAA2 into a live
    /// path, where limitOrder() still caps a locked Second at First (P1-DSP-013, D-089).
    void lockOrder(bool locked = true) noexcept { locked_ = locked; }
    /// True when locked with lockOrder().
    bool orderLocked() const noexcept { return locked_; }
    /// True when the quality presets leave the order alone: locked, or at AdaaOrder::None (a
    /// shaper inside a feedback loop).
    bool presetsKeepOrder() const noexcept { return locked_ || requested_ == AdaaOrder::None; }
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
        const ScopedNoDenormals noDenormals; // D-154 (nested inside NonlinearStage: a register read)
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
    static constexpr AdaaOrder capped(AdaaOrder order, AdaaOrder highest) noexcept {
        return order < highest ? order : highest;
    }

    Adaa1<Fn> adaa1_;
    Adaa2<Fn> adaa2_;
    AdaaOrder requested_ = AdaaOrder::First; // set by setOrder(), the presets and setAdaaOrder()
    AdaaOrder highest_ = AdaaOrder::Second;  // set by limitOrder() from the group's filter family
    AdaaOrder order_ = AdaaOrder::First;     // what process() runs: requested_ capped by highest_
    bool locked_ = false;
    float drive_ = 1.0f;
    float gain_ = 1.0f;
};

template <typename... Stages>
class NonlinearStage {
    static_assert(sizeof...(Stages) > 0, "NonlinearStage needs at least one stage");
    static_assert((StageOrderProtocol<Stages> && ...),
                  "a stage with setOrder(AdaaOrder) also needs order() and "
                  "limitOrder(const OrderCapKey&, AdaaOrder), so the live cap reaches it (D-089)");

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

    /// Allocates; call off the audio thread. With the live IIR filter every stage with an ADAA
    /// order runs at most AdaaOrder::First, locked or not (BRIEF 6.2: ADAA2 only in the
    /// reference); the reference FIR allows Second. Every such stage takes the cap through
    /// limitOrder() (StageOrderProtocol, checked at compile time) and keeps its requested order
    /// for a later reference prepare.
    void prepare(double sampleRate, int maxBlock, int factor, OversamplingFilter filter) {
        const AdaaOrder highest = filter == OversamplingFilter::ReferenceFir ? AdaaOrder::Second : AdaaOrder::First;
        const OrderCapKey key{};
        forEach([&key, highest](auto& s) {
            if constexpr (HasAdaaOrder<std::remove_cvref_t<decltype(s)>>) {
                s.limitOrder(key, highest);
                assert(s.order() <= highest && "NonlinearStage: ADAA2 on a live IIR path (P1-DSP-013)");
            }
        });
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
    /// AdaaOrder::None or locked (presetsKeepOrder()), then factor and filter family. Every
    /// quality but Reference uses the live IIR, so a stage locked at Second runs First there
    /// (see the four-argument prepare()); a lock never upgrades a stage.
    /// prepare(sampleRate, maxBlock) alone selects RenderQuality::Live, the BRIEF 6.2 default
    /// (D-026): reference renderers must pass RenderQuality::Reference explicitly.
    void prepare(double sampleRate, int maxBlock, RenderQuality quality = RenderQuality::Live) {
        const QualitySettings q = qualitySettings(quality);
        assert((quality == RenderQuality::Reference) == (q.filter == OversamplingFilter::ReferenceFir) &&
               "NonlinearStage: only Reference may use the reference FIR and ADAA2");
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

    /// Live quality for this group (D-018, D-089), carried through the stages in order from the
    /// input peak (inputPeak, default 1 = 0 dBFS). Two quantities travel along the chain:
    ///  - level, the peak level: each shaper sees level x |drive| x slope and asks for LiveHq above
    ///    its shape's kLiveHqSwitchLevel (HardClip: 1, where it starts clipping); then level =
    ///    shaper.outputPeak(level), which credits saturation. A linear stage multiplies it by its
    ///    peakGain() (or declares kPeakGainAtMostUnity).
    ///  - composite, the small-signal gain with no saturation credit: each shaper sees
    ///    composite x |drive| x slope and asks for LiveHq above +3 dB (kLiveHqGainThreshold, for
    ///    every shape, HardClip included); then composite x= |drive| x slope x |output gain|. A
    ///    linear stage multiplies it by its smallSignalGain() (a bound on the largest |H| over
    ///    frequency; the DcBlocker gives the constant 1.0008, at least 2 / (1 + r) at every
    ///    supported rate) or, without one, by its peakGain(), an upper bound on it.
    /// Smooth shapers chained each just under +3 dB in peak level read -53 to -59 dBFS at IIR 4x
    /// (PR #3 review round 6); the composite gain catches them.
    ///
    /// inputPeak is the peak at the oversampled rate, where the shapers run: the live IIR
    /// upsampler overshoots a full-scale input (1.161 for the 4x IIR at a 0 dBFS sine onset), so a
    /// caller that knows its base-rate peak passes that peak times the overshoot. The default 1
    /// matches the D-017 sweep, which gates the overshoot as measured.
    ///
    /// A NaN or infinite level or gain anywhere, the last stage's output gain included, gives
    /// LiveHq (parameters are clamped upstream; this is the fail-safe). Pass the result to
    /// prepare(); allocation-free. Switching quality re-prepares the group, which allocates:
    /// hysteresis, the off-thread re-prepare and a constant reported latency across the switch
    /// belong to P3-ENG-AA01.
    RenderQuality liveQuality(double inputPeak = 1.0) const noexcept {
        const double in = inputPeak < 0.0 ? -inputPeak : inputPeak;
        ChainLevel c{in, in, false};
        std::apply([&c](const Stages&... s) { (visitLevel(s, c), ...); }, stages_);
        // NaN fails every comparison; +inf fails the upper bound. This also covers a gain on the
        // last stage, which no later shaper compares.
        constexpr double kMax = std::numeric_limits<double>::max();
        if (!(c.level <= kMax) || !(c.composite <= kMax)) c.hq = true;
        return c.hq ? RenderQuality::LiveHq : RenderQuality::Live;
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
    /// What liveQuality() carries from stage to stage.
    struct ChainLevel {
        double level;     // peak level, saturation credited
        double composite; // small-signal gain from the input, no saturation credit
        bool hq;
    };

    static double magnitude(double v) noexcept { return v < 0.0 ? -v : v; }

    /// One step of liveQuality(): a shaper checks both its peak-level switch and the composite
    /// switch, then passes its output peak and composite gain on; a linear stage scales the level
    /// by its peak gain and the composite by its small-signal gain.
    template <typename S>
    static void visitLevel(const S& s, ChainLevel& c) noexcept {
        if constexpr (requires(const S& t) {
                          t.smallSignalGain();
                          t.outputGain();
                          t.outputPeak(1.0);
                          t.liveHqSwitchLevel();
                      }) {
            const double g = s.smallSignalGain(); // |drive| x slope
            if (liveQualityForGain(c.level * g, s.liveHqSwitchLevel()) == RenderQuality::LiveHq) c.hq = true;
            if (liveQualityForGain(c.composite * g, kLiveHqGainThreshold) == RenderQuality::LiveHq) c.hq = true;
            c.level = s.outputPeak(c.level);
            c.composite *= g * magnitude(static_cast<double>(s.outputGain()));
        } else {
            if constexpr (requires(const S& t) { t.peakGain(); }) {
                c.level *= s.peakGain();
            } else {
                static_assert(requires { requires S::kPeakGainAtMostUnity; },
                              "liveQuality(): a non-shaper stage needs peakGain() or "
                              "static constexpr bool kPeakGainAtMostUnity = true");
            }
            if constexpr (requires(const S& t) { t.smallSignalGain(); }) {
                c.composite *= s.smallSignalGain();
            } else if constexpr (requires(const S& t) { t.peakGain(); }) {
                c.composite *= s.peakGain();
            }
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
