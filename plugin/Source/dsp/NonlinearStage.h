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
// A stage may declare `static constexpr bool kAsymmetric = true` (ShaperStage does for asymmetric
// shapers): that stage runs its own DC blocker at the high rate directly after the shaper, so DC
// is gone before any later stage of the group, e.g. a final clipper (BRIEF 6.1 and 6.3; D-047).
// process() sets FTZ/DAZ for its duration (ScopedNoDenormals): the half-band IIRs and the DC
// blockers are feedback paths with decaying tails.
//
// Renderer settings (BRIEF 6.4): live = IIR 4x + ADAA1 (HQ: IIR 8x + ADAA1), reference = FIR 8x + ADAA2.
// Drive-aware policy (DECISIONS D-018, D-019, D-089, D-122): qualitySettings(quality, maxDrive)
// raises the factor with the group's largest drive: live 4x up to +3 dB, 8x up to drive 16
// (+24.1 dB), 16x above; reference FIR 8x up to drive 16, FIR 16x above. The live 4x to 8x switch
// counts each shaper's slope at the origin as drive (D-089): liveQualityFor<Fn>(drive),
// ShaperStage::smallSignalGain(), NonlinearStage::liveQuality() and
// NonlinearStage::qualitySettingsFor(quality, maxDrive), which prepare(sampleRate, maxBlock,
// settings) applies. prepare(sampleRate, maxBlock, quality, maxDrive) is the drive-only D-019 part.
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
#include <numbers>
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

/// Drive thresholds of the drive-aware policy, as linear drive (the value given to setDrive()).
/// Above +3 dB the live renderer leaves 4x (D-018). Above drive 16 (+24.1 dB) every renderer runs
/// 16x (D-019): the kick-band gate needs it for live, and it buys the reference renderer about
/// 20 dB of margin in the 20 kHz band at extreme drive. The cost sits just above the threshold
/// (drive 16.01): BM_WorstCaseKick2s runs four reference groups of every shaper type and fails
/// above a 120 ms shaper share of the 150 ms budget per 2 s kick (D-022). The tanh family's
/// noisy flat tops broke it at 16x (up to 138 ms), so the shape-aware qualitySettingsFor keeps the
/// reference at FIR 8x when a tanh-family shaper is the only shaper of its group outside its
/// exactly linear range (D-121; 71 ms at worst). The per-stage qualitySettingsForStages (D-124)
/// exempts shapers that stay linear (a clipper behind a tanh), and a group can opt in (D-126, for a
/// shaper curved from the origin only). A group with two shapers outside their linear range runs
/// reference FIR 8x up to a measured slope-weighted argument well below 16 and is rejected above
/// it; three or more are always rejected (D-139 amended by D-165 and D-190:
/// kMultiShaperRejectAboveArgument, NonlinearStage::checkLayout()); the rejected layouts stay in
/// the gate on its known-over lists (bench/BenchGate.h). Gate method (D-125, D-166): thread CPU time, best of 11, re-measured
/// straight away and again, time-separated, at the end of the pass before a case counts as over.
inline constexpr double kLiveHqAboveDrive = kLiveHqGainThreshold; // 10^(3/20), as drive of a slope-1 shaper
inline constexpr double kSixteenXAboveDrive = 16.0;               // +24.08 dB

// D-018, D-089: the live renderer runs a shaper group in RenderQuality::LiveHq (IIR 8x) when, at
// any shaper, either
//  - the effective level (peak level reaching it x |drive| x slope) exceeds that shape's
//    kLiveHqSwitchLevel: +3 dB (kLiveHqGainThreshold, Shapers.h) for the smooth curves, 1.0 for
//    HardClip; or
//  - the composite small-signal gain reaching its argument (input peak x the product of
//    |drive| x slope x |output gain| of every earlier shaper and the small-signal gain of every
//    linear stage, x its own |drive| x slope; no saturation credit) exceeds +3 dB.
// Parameters are clamped upstream; a NaN level or gain still picks LiveHq (fail safe).

/// Slope of shape Fn at the origin (Fn::kSmallSignalGain, required by the Shape concept). For a
/// parameterised shape the constant is the largest slope over its parameter range (D-122).
template <Shape Fn>
constexpr double smallSignalGain() noexcept {
    return Fn::kSmallSignalGain;
}

/// Slope at the origin of one shaper instance: its smallSignalGain() member (the slope for the
/// current parameters) when it has one, else the type's constant (D-122).
template <Shape Fn>
double smallSignalGain(const Fn& fn) noexcept {
    if constexpr (requires(const Fn& f) { f.smallSignalGain(); }) return fn.smallSignalGain();
    else return smallSignalGain<Fn>();
}

/// 8x switch level of one shaper instance: its liveHqSwitchLevel() member (the level for the
/// current parameters) when it has one, else the type's constant (D-089, D-122).
template <Shape Fn>
double liveHqSwitchLevel(const Fn& fn) noexcept {
    if constexpr (requires(const Fn& f) { f.liveHqSwitchLevel(); }) return fn.liveHqSwitchLevel();
    else return Fn::kLiveHqSwitchLevel;
}

/// Largest |argument| up to which shape Fn is exactly linear (D-124): its linearUpTo() member, else
/// Fn::kLinearUpTo, else 0 (curved from the origin). HardClip: 1.
template <Shape Fn>
double linearUpTo(const Fn& fn) noexcept {
    if constexpr (requires(const Fn& f) { f.linearUpTo(); }) return fn.linearUpTo();
    else if constexpr (requires { Fn::kLinearUpTo; }) return Fn::kLinearUpTo;
    else return 0.0;
}

/// Live quality for an effective level (input level x |drive| x slope) against a switch level
/// (D-089). Live only when level <= switchLevel; NaN gives LiveHq.
constexpr RenderQuality liveQualityForGain(double effectiveGain, double switchLevel = kLiveHqGainThreshold) noexcept {
    return effectiveGain <= switchLevel ? RenderQuality::Live : RenderQuality::LiveHq;
}

/// Live quality for one shaper Fn at pre-gain `drive` on a full-scale input (D-018, D-089):
/// HardClip at unity runs at 4x and at any higher drive at 8x; Overdrive at unity (+12 dB) at 8x.
/// Parameterised shapes count their steepest setting and lowest switch level here;
/// ShaperStage::smallSignalGain() and liveHqSwitchLevel() count the current ones.
template <Shape Fn>
constexpr RenderQuality liveQualityFor(float drive) noexcept {
    const double d = static_cast<double>(drive);
    return liveQualityForGain((d < 0.0 ? -d : d) * smallSignalGain<Fn>(), Fn::kLiveHqSwitchLevel);
}

/// Drive-aware settings (DECISIONS D-019). `maxDrive` is the largest linear drive any shaper of the
/// group can get during the render (for an automated drive, the top of its range). Eco keeps 2x.
/// Live and LiveHq: 4x up to +3 dB (Live only), 8x up to drive 16, 16x above (cache-miss renders
/// only, BRIEF 9b). Reference: FIR 8x up to drive 16, FIR 16x above. ADAA order is unchanged.
constexpr QualitySettings qualitySettings(RenderQuality q, double maxDrive) noexcept {
    QualitySettings s = qualitySettings(q);
    if (q == RenderQuality::Eco) return s;
    const double d = maxDrive < 0.0 ? -maxDrive : maxDrive;
    if (d > kSixteenXAboveDrive) s.factor = 16;
    else if (q == RenderQuality::Live && d > kLiveHqAboveDrive) s.factor = 8;
    return s;
}

/// One-pole DC blocker (7 Hz) for the oversampled rate. Double state: at 8x to 16x the pole sits
/// within 1e-4 of 1, where float rounding noise would be amplified up to about -100 dBFS.
class HighRateDcBlocker {
public:
    void prepare(double sampleRate, double cutoffHz = 7.0) noexcept {
        r_ = std::exp(-2.0 * std::numbers::pi * cutoffHz / sampleRate);
        reset();
    }
    void reset() noexcept { x1_ = 0.0; y1_ = 0.0; }
    /// Peak (L-infinity) gain bound: the L1 norm of the impulse response, 2 for any cutoff (as
    /// DcBlocker::peakGain()). Used by NonlinearStage::liveQuality() (D-089).
    static constexpr double peakGain() noexcept { return 2.0; }
    void process(float* data, std::size_t n) noexcept KM_REALTIME {
        double x1 = x1_, y1 = y1_;
        for (std::size_t i = 0; i < n; ++i) {
            const double x = data[i];
            const double y = x - x1 + r_ * y1;
            x1 = x;
            y1 = y;
            data[i] = static_cast<float>(y);
        }
        x1_ = x1;
        y1_ = y1;
    }

private:
    double r_ = 1.0;
    double x1_ = 0.0, y1_ = 0.0;
};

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
/// An asymmetric shaper (Fn::kAsymmetric) is followed by a DC blocker at the stage's own rate,
/// active once prepare() has given it that rate (NonlinearStage does).
template <typename Fn>
class ShaperStage {
    static_assert(Shape<Fn>, "a ShaperStage shape needs f, F, F2, kSmallSignalGain (slope at the origin) and "
                             "peak(a); see Shapers.h");

public:
    static constexpr bool kAsymmetric = shaperIsAsymmetric<Fn>();
    static constexpr bool kStaircase = shaperIsStaircase<Fn>(); ///< D-190 layout rule

    /// Block interface (P1-DSP-001). `rate` is the rate the stage runs at (the oversampled rate
    /// inside NonlinearStage). No buffers: the ADAA members only reset, and an asymmetric shaper's
    /// DC blocker takes the rate. Real-time safe.
    void prepare(double rate, int maxBlock) noexcept {
        adaa1_.prepare(rate, maxBlock);
        adaa2_.prepare(rate, maxBlock);
        if constexpr (kAsymmetric) {
            dc_.prepare(rate);
            dcActive_ = true;
        }
    }

    /// Sets the shaper parameters (parameterised shapers); keeps the ADAA state consistent.
    /// Threading: audio thread, between process() calls (block rate, never concurrent with
    /// process()). The change is a step at the block boundary, so the engine must smooth parameter
    /// steps (e.g. a smoothed value applied per sub-block) before calling it. Drive and output gain
    /// follow the same rule.
    void setShaper(const Fn& fn) noexcept {
        fn_ = fn;
        adaa1_.setShaper(fn);
        adaa2_.setShaper(fn);
    }
    const Fn& shaper() const noexcept { return fn_; }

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
    /// Nominal drive (linear pre-gain). Folding shapers map it to a bounded effective drive
    /// (effectiveDrive<Fn>, D-019); every other shaper uses it as is. The mapping happens in the
    /// processing functions (Adaa1/Adaa2::process, processNaiveWith), so a shaper driven directly
    /// gets the same effective drive as one inside a stage; this stage forwards the nominal value.
    void setDrive(float drive) noexcept { drive_ = drive; }
    float drive() const noexcept { return static_cast<float>(effectiveDrive<Fn>(drive_)); } ///< effective drive
    float nominalDrive() const noexcept { return drive_; } ///< as set (the D-019 thresholds read it)
    void setOutputGain(float gain) noexcept { gain_ = gain; }
    float outputGain() const noexcept { return gain_; }
    /// Slope of the current shaper at the origin (its current parameters, D-122).
    double shaperSlope() const noexcept { return km::dsp::smallSignalGain(fn_); }
    /// |effective drive| times the shape's slope at the origin, for a full-scale input: the level
    /// D-018 compares with the switch level (D-089). Folding shapers count their bounded effective
    /// drive (D-019).
    double smallSignalGain() const noexcept { return smallSignalGainAt(drive_); }
    /// The current shape's 8x switch level (D-089): LiveHq when input level x smallSignalGain()
    /// exceeds it.
    double liveHqSwitchLevel() const noexcept { return km::dsp::liveHqSwitchLevel(fn_); }
    /// The current shape keeps reference FIR 8x above drive 16 (D-121).
    bool referenceFir8xAtHighDrive() const noexcept { return km::dsp::referenceFir8xAtHighDrive(fn_); }
    /// Peak of the output for inputs of peak `inputPeak`: |output gain| x peak of f over
    /// |x| <= inputPeak |effective drive|, times the DC blocker's peak gain (2) for an asymmetric
    /// shaper, whose blocker runs inside the stage.
    double outputPeak(double inputPeak) const noexcept { return outputPeakAt(inputPeak, drive_); }
    /// The same two at a given nominal drive instead of the current one (qualitySettingsFor()).
    double smallSignalGainAt(double drive) const noexcept {
        return magnitude(effectiveDrive<Fn>(drive)) * shaperSlope();
    }
    double outputPeakAt(double inputPeak, double drive) const noexcept {
        const double p = magnitude(gain_) * fn_.peak(inputPeak * magnitude(effectiveDrive<Fn>(drive)));
        if constexpr (kAsymmetric) return p * HighRateDcBlocker::peakGain();
        else return p;
    }
    /// Factor this stage puts on the composite small-signal gain for inputs of peak `inputPeak`
    /// (output gain excluded): |effective drive| x slope. A shape with maxSlopeWithin(a) counts the
    /// steepest slope over the argument range it can reach instead of the slope at the origin
    /// (D-123: a dead zone or a flat-centred drawn curve), so the factor is never below
    /// smallSignalGain(); every other shape gives smallSignalGain() exactly.
    double compositeGain(double inputPeak) const noexcept { return compositeGainAt(inputPeak, drive_); }
    double compositeGainAt(double inputPeak, double drive) const noexcept {
        const double d = magnitude(effectiveDrive<Fn>(drive));
        if constexpr (requires(const Fn& f) { f.maxSlopeWithin(1.0); })
            return d * fn_.maxSlopeWithin(magnitude(inputPeak) * d);
        else return d * shaperSlope();
    }
    /// True when the argument (inputPeak x |effective drive|) stays inside the shape's exactly linear
    /// range, linearUpTo() (HardClip: 1), so the stage adds no aliasing there (D-124). NaN: false.
    bool linearOver(double inputPeak) const noexcept { return linearOverAt(inputPeak, drive_); }
    /// The same at a given nominal drive instead of the current one (qualitySettingsFor()).
    bool linearOverAt(double inputPeak, double drive) const noexcept {
        const double arg = magnitude(inputPeak) * magnitude(effectiveDrive<Fn>(drive));
        return arg <= km::dsp::linearUpTo(fn_);
    }
    /// The current shape's exactly linear range, linearUpTo(): 1 for a clipper, 0 for a shape
    /// curved from the origin. The D-126 group opt-in stands in only where it is 0 (D-139).
    double linearRange() const noexcept { return km::dsp::linearUpTo(fn_); }
    /// Argument rule (D-123): true when the argument (inputPeak x |effective drive|) can pass the
    /// shape's argumentSwitchLevel() (the drawn curve's end corner at +-1), or is NaN. Shapes
    /// without one: always false.
    bool argumentOver(double inputPeak) const noexcept { return argumentOverAt(inputPeak, drive_); }
    bool argumentOverAt(double inputPeak, double drive) const noexcept {
        if constexpr (requires(const Fn& f) { f.argumentSwitchLevel(); }) {
            const double arg = magnitude(inputPeak) * magnitude(effectiveDrive<Fn>(drive));
            return !(arg <= fn_.argumentSwitchLevel());
        } else {
            return false;
        }
    }

    void reset() noexcept {
        adaa1_.reset();
        adaa2_.reset();
        if constexpr (kAsymmetric) dc_.reset();
    }

    /// Delay in half samples at the rate the stage runs at: ADAA1 adds 1/2, ADAA2 adds 1.
    int delayHalfSamples() const noexcept { return static_cast<int>(order_); }

    void process(float* data, std::size_t n) noexcept KM_REALTIME {
        const ScopedNoDenormals noDenormals; // D-154 (nested inside NonlinearStage: a register read)
        switch (order_) {
        case AdaaOrder::None: processNaiveWith(fn_, data, n, drive_, gain_); break;
        case AdaaOrder::First: adaa1_.process(data, n, drive_, gain_); break;
        case AdaaOrder::Second: adaa2_.process(data, n, drive_, gain_); break;
        }
        if constexpr (kAsymmetric) {
            if (dcActive_) dc_.process(data, n);
        }
    }

private:
    static double magnitude(double v) noexcept { return v < 0.0 ? -v : v; }
    static constexpr AdaaOrder capped(AdaaOrder order, AdaaOrder highest) noexcept {
        return order < highest ? order : highest;
    }

    struct NoDcBlocker {};
    using DcType = std::conditional_t<kAsymmetric, HighRateDcBlocker, NoDcBlocker>;

    Fn fn_{};
    [[no_unique_address]] DcType dc_{};
    bool dcActive_ = false;
    Adaa1<Fn> adaa1_;
    Adaa2<Fn> adaa2_;
    AdaaOrder requested_ = AdaaOrder::First; // set by setOrder(), the presets and setAdaaOrder()
    AdaaOrder highest_ = AdaaOrder::Second;  // set by limitOrder() from the group's filter family
    AdaaOrder order_ = AdaaOrder::First;     // what process() runs: requested_ capped by highest_
    bool locked_ = false;
    float drive_ = 1.0f; ///< nominal
    float gain_ = 1.0f;
};

template <typename S>
constexpr bool stageIsAsymmetric() noexcept {
    if constexpr (requires { S::kAsymmetric; }) return S::kAsymmetric;
    else return false;
}

/// A stage holding a staircase shaper (kStaircase, D-190).
template <typename S>
constexpr bool stageIsStaircase() noexcept {
    if constexpr (requires { S::kStaircase; }) return S::kStaircase;
    else return false;
}

/// D-139 (orchestrator decision, PR #7 round 5), amended by D-165 (round 6): a group with at most
/// this many shapers outside their exactly linear range follows the single-shaper policy (D-019,
/// D-121, D-124, D-126) at any drive. With more, the two thresholds below apply, so above drive 16
/// such a group is always rejected (static_assert below).
inline constexpr int kMaxShapersOutsideLinearAbove16 = 1;

/// D-190 (orchestrator decision, PR #7 round 8; amends D-139 and D-165): both hard rules hold at
/// once for a group with two or more shapers outside their exactly linear range. Every layout
/// checkLayout() accepts passes the -80 dBFS kick-band gate with at least 3 dB of margin at the
/// factor the policy picks (rule 8), AND its reference render stays within the 120 ms shaper share
/// of BRIEF 9b (rule 6, BM_WorstCaseKick2s: four groups, thread CPU, best of 11).
///  - The variable is the LARGEST SLOPE-WEIGHTED ARGUMENT of the stage walk: level reaching a
///    shaper x its composite factor (|effective drive| x the steepest slope it can reach,
///    ShaperStage::compositeGain(), D-123), so an overdrive (slope 4) at drive 2 counts 8 and a
///    tanh at drive 2 counts 2. The walk starts from inputPeak, the peak at the oversampled rate.
///    D-165 read the nominal drive and let [overdrive d, hard clip d] through at FIR 8x up to
///    drive 4.5 (-71.1 dBFS there; the overdrive's slope is the drive the nominal reading missed).
///  - Two shapers outside: FIR 8x up to kMultiShaperRejectAboveArgument, rejected above. The 16x
///    tier of D-165 is dropped: at 16x every such layout measured is over the share (148 to 209 ms
///    per 2 s kick on the four-group gate), so kMultiShaper16xAboveArgument equals the reject
///    limit and an accepted layout never runs 16x. A rejected layout still gets the fail-safe 16x
///    from the policy (multiShaperReferenceFactor()).
///  - Three or more outside: rejected at any argument. At FIR 8x three such shapers are already
///    over the share ([tanh d] x3 153 to 163 ms, [diode 0.5 d, tanh d, hard clip d] 162 ms), and
///    four only more so.
///  - At most one staircase shaper (kStaircase: the bitcrusher) outside its linear range per group:
///    [bitcrusher 8 d, bitcrusher 8 d] misses the gate at FIR 8x from drive 0.125 (-69.0 dBFS at
///    0.5) and at 16x, where every other pair passes with margin; its steps alias at any level.
///    A bitcrusher next to any other shape keeps the margin (worst -84.9 dBFS).
/// The limit is the highest argument at which every family of the committed grid keeps 3 dB of
/// margin at FIR 8x (test_aliasing_multi_shaper_grid.cpp, label aliasing: every shape and the
/// drawn curve into a hard clip, a tanh and itself, the reverse order, the parameter variants,
/// the overdrive pairs and clipper-interleaved three- and four-shaper families). The grid finds
/// each family's last accepted float drive by bisection and gates it, so the float cast of a limit
/// cannot hide an ungated point. Binding families (FIR 8x, 1/64 steps): [wavefolder soft 0.25 d,
/// wavefolder soft 0.25 d] leaves the 3 dB margin at 3.47 (-82.8 dBFS) and [hard clip d,
/// wavefolder d] comes closest under it (-84.3 at 3.31); at 3.25 the worst family reads -85.5.
/// Splitting such a group into two oversampling pairs is worse (about -40 dBFS) and is never an
/// option.
inline constexpr double kMultiShaperRejectAboveArgument = 3.25;
inline constexpr double kMultiShaper16xAboveArgument = kMultiShaperRejectAboveArgument; // no 16x tier (D-190)
/// Three or more shapers outside their linear range: rejected at any argument (D-190, cost).
inline constexpr int kMaxShapersOutsideLinear = 2;
/// D-190: at most this many staircase shapers (kStaircase) outside their linear range per group.
inline constexpr int kMaxStaircasesOutsideLinear = 1;
static_assert(kMultiShaper16xAboveArgument <= kMultiShaperRejectAboveArgument);
static_assert(kMultiShaperRejectAboveArgument < kSixteenXAboveDrive,
              "above drive 16 a group keeps at most one shaper outside its linear range (D-139)");

/// The largest float at or under `limit` (positive): the drive cap an engine sets with
/// setDrive(float) before it calls checkLayout() again (D-190). A plain cast can round up past the
/// double (3.4f > 3.4), so the result then steps one float toward zero. Control side.
inline float largestFloatAtMost(double limit) noexcept {
    float f = static_cast<float>(limit);
    if (static_cast<double>(f) > limit) f = std::nextafter(f, 0.0f);
    return f;
}

/// The limits for `outside` shapers outside their linear range (two or more; D-165, D-190).
struct MultiShaperLimits {
    double sixteenXAbove; ///< FIR 16x above this largest argument, FIR 8x at or under it
    double rejectAbove;   ///< checkLayout() rejects above this largest argument
};
constexpr MultiShaperLimits multiShaperLimits(int outside) noexcept {
    if (outside <= kMaxShapersOutsideLinear) return {kMultiShaper16xAboveArgument, kMultiShaperRejectAboveArgument};
    return {-1.0, -1.0}; // three or more: 16x (fail safe) and rejected at any argument
}

/// Reference factor of a group with `outside` (two or more) shapers outside their linear range
/// (D-165, D-190) for its largest slope-weighted argument: FIR 8x for a layout checkLayout()
/// accepts, else the fail-safe 16x (three or more, two staircases, above the limit, NaN).
constexpr int multiShaperReferenceFactor(int outside, double maxArgument, int staircases = 0) noexcept {
    // Explicit NaN test (x != x, constexpr-safe): MSVC's constant evaluation does not give the
    // IEEE false for an ordered comparison with NaN (PR #7 round 7, C2338 at the NaN pin).
    if (maxArgument != maxArgument) return 16;
    if (staircases > kMaxStaircasesOutsideLinear) return 16; // rejected (D-190): fail safe
    return maxArgument <= multiShaperLimits(outside).sixteenXAbove ? 8 : 16;
}

/// Why a group layout is or is not supported (D-139, D-165).
enum class GroupLayoutReason {
    Supported,                  ///< at most one shaper outside its linear range, or every argument within the limit
    SeveralNonlinearAboveLimit, ///< two shapers outside their linear range and the largest argument above
                                ///< the limit, or two staircases; three or more: always (D-190)
    NonFinite,                  ///< a NaN or infinite level, gain or argument (fail safe)
};

/// Result of the layout rule: the reason plus the walk's inputs, for the engine's log.
struct GroupLayoutCheck {
    GroupLayoutReason reason;
    int shapersOutsideLinearRange; ///< shapers whose argument can leave their exactly linear range
    bool above16;                  ///< some shaper's nominal argument (level reaching it x |drive|) above 16;
                                   ///< groupLayoutSupported() alone reads it from maxArgument
    double maxArgument;            ///< the largest slope-weighted shaper argument of the walk (D-190)
    constexpr bool supported() const noexcept { return reason == GroupLayoutReason::Supported; }
};

/// The layout rule (D-139, D-165, D-190) from the stage walk's results (NonlinearStage::checkLayout()
/// computes them): rejected when two shapers are outside their linear range and the largest
/// slope-weighted argument is above kMultiShaperRejectAboveArgument, when two of them are
/// staircases, when three or more are outside at any argument, or when anything is not finite.
/// The engine (P3-ENG-AA01) must call checkLayout() for every group it builds, with every stage
/// at the top of its drive range and the input peak at the oversampled rate. A layout that is not
/// supported is rejected, or its drives are capped and checkLayout() is called again: the cap is
/// a remedy only when that re-check passes (the argument depends on the level reaching each
/// shaper, so no fixed drive cap is safe on its own). It never splits a group into two
/// oversampling pairs.
constexpr GroupLayoutCheck groupLayoutSupported(double maxArgument, int shapersOutsideLinearRange, bool nonFinite,
                                                int staircasesOutsideLinearRange = 0) noexcept {
    const double m = maxArgument < 0.0 ? -maxArgument : maxArgument;
    // m != m: explicit NaN test, also under MSVC constant evaluation (see multiShaperReferenceFactor()).
    const bool bad = nonFinite || m != m || !(m <= std::numeric_limits<double>::max());
    GroupLayoutReason r = GroupLayoutReason::Supported;
    if (bad) r = GroupLayoutReason::NonFinite;
    else if (shapersOutsideLinearRange > kMaxShapersOutsideLinearAbove16 &&
             (m > multiShaperLimits(shapersOutsideLinearRange).rejectAbove ||
              staircasesOutsideLinearRange > kMaxStaircasesOutsideLinear))
        r = GroupLayoutReason::SeveralNonlinearAboveLimit;
    return {r, shapersOutsideLinearRange, bad || m > kSixteenXAboveDrive, m};
}

template <typename... Stages>
class NonlinearStage {
    static_assert(sizeof...(Stages) > 0, "NonlinearStage needs at least one stage");
    static_assert((StageOrderProtocol<Stages> && ...),
                  "a stage with setOrder(AdaaOrder) also needs order() and "
                  "limitOrder(const OrderCapKey&, AdaaOrder), so the live cap reaches it (D-089)");

public:
    /// True when any stage is asymmetric (each such stage blocks its own DC at the high rate).
    static constexpr bool kHasDcBlocker = (stageIsAsymmetric<Stages>() || ...);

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
        assert((quality == RenderQuality::Reference) == (qualitySettings(quality).filter == OversamplingFilter::ReferenceFir) &&
               "NonlinearStage: only Reference may use the reference FIR and ADAA2");
        apply(sampleRate, maxBlock, qualitySettings(quality));
    }

    /// Applies a renderer quality with the drive-aware factor (D-019); `maxDrive` is the largest
    /// linear drive any stage of the group gets during the render. Drive only (D-019): it does not
    /// count the shapers' slopes; prepare(sampleRate, maxBlock, qualitySettingsFor(quality,
    /// maxDrive)) applies the slope-aware policy (D-089, D-122).
    ///
    /// The factor changes ONLY here (prepare allocates, so never on the audio thread): a drive
    /// that moves across a threshold during playback keeps the factor chosen at prepare. The engine
    /// must therefore either prepare for the top of the drive range the render can reach (the
    /// drive knob's maximum or the automation range), or keep pre-prepared groups for each factor
    /// and swap them off the audio thread (P3-ENG-AA01 owns that choice). Note for the live
    /// renderer: the IIR round-trip latency depends on the factor (measured 3.11 samples at 4x,
    /// 4.24 at 8x, 5.36 at 16x at 48 kHz), so it shifts by about 1.1 samples across +3 dB and
    /// again across drive 16; a swap must re-align (or report) latency. The reference FIR is
    /// latency-matched across 8x and 16x (49 samples).
    void prepare(double sampleRate, int maxBlock, RenderQuality quality, double maxDrive) {
        assert((quality == RenderQuality::Reference) == (qualitySettings(quality).filter == OversamplingFilter::ReferenceFir) &&
               "NonlinearStage: only Reference may use the reference FIR and ADAA2");
        apply(sampleRate, maxBlock, qualitySettings(quality, maxDrive));
    }

    /// Applies explicit settings: the ADAA order on every shaper except those at AdaaOrder::None or
    /// locked (presetsKeepOrder(), as for the quality presets), then factor and filter.
    void prepare(double sampleRate, int maxBlock, const QualitySettings& settings) {
        apply(sampleRate, maxBlock, settings);
    }

    /// Drive-aware settings that count the shapers' slopes (D-089, D-122), allocation-free: those of
    /// qualitySettings(quality, maxDrive), except that Live runs 8x when |maxDrive| times any
    /// shaper's slope at the origin (current parameters) is above that shaper's switch level, or
    /// when the level carried through the group as in liveQuality(), with every shaper at maxDrive
    /// (current parameters and output gains), drives any shaper above its switch level. The 16x
    /// threshold stays on the drive itself (D-019). Pass the result to prepare(sampleRate,
    /// maxBlock, settings). Reference above drive 16: FIR 8x instead of 16x only when, with every
    /// shaper at maxDrive and the level carried through the group, at most one shaper leaves its
    /// exactly linear range (D-139) and that shaper keeps FIR 8x (the tanh family, D-121), or is
    /// curved from the origin in a group that is opted in (D-126). A clipper at maxDrive above 1
    /// leaves its linear range, so the opt-in never applies to a group with one. Reference with
    /// two or more shapers outside their linear range: FIR 8x only for a layout the rule accepts
    /// (two, largest slope-weighted argument at or under the limit, D-165, D-190), else the
    /// fail-safe 16x. Linear stages do not count.
    /// This form chooses a factor only; it never validates a layout. With it, call checkLayout()
    /// on the same group with every shaper's drive set to maxDrive (see checkLayout()).
    QualitySettings qualitySettingsFor(RenderQuality quality, double maxDrive) const noexcept {
        QualitySettings s = qualitySettings(quality, maxDrive);
        const double d = maxDrive < 0.0 ? -maxDrive : maxDrive;
        if (quality == RenderQuality::Live && s.factor == 4 && (anyStageOverAt(d) || carriedHqAt(d))) s.factor = 8;
        if (quality == RenderQuality::Reference) {
            const DriveWalk w = driveWalkAt(d);
            if (s.factor == 16 && referenceKeeps8x(w)) s.factor = 8;
            else if (s.factor == 8 && multiShaper16x(w)) s.factor = 16;
        }
        return s;
    }

    /// Group opt-in to reference FIR 8x above drive 16 (D-126; D-121 extended to one group layout,
    /// orchestrator decision PR #7 round 4): it stands in for a shaper's own D-121 opt-in, and only
    /// for a shaper curved from the origin (linearRange() 0) whose argument stays within its
    /// argumentOver() switch (PR #7 round 6: a drawn curve reports linearRange() 0, but driven past
    /// its end corner at +-1 it is a clipper). A shaper with a linear range (a clipper) that leaves
    /// it still forces 16x, and two shapers outside their linear range force 16x whatever the flag
    /// (PR #7 round 5, D-139, D-165). Applies in qualitySettingsFor() and
    /// qualitySettingsForStages(). Live qualities and the NaN fail-safe are unchanged. Set it ONLY
    /// for a layout that the kick-band gate and the 8x ratchet test cover
    /// (test_aliasing_kick_band.cpp); today [waveshaper atan, unity hard clip]. The engine sets it
    /// per layout (P3-ENG-AA01). Off by default; control side, before prepare.
    void setReferenceFir8xAtHighDrive(bool on) noexcept { groupFir8x_ = on; }
    bool referenceFir8xAtHighDrive() const noexcept { return groupFir8x_; }

    /// Per-stage settings (D-124), allocation-free: each shaper at its CURRENT drive, which the
    /// caller sets to the top of that stage's own range before calling. The level is carried
    /// through the group from `inputPeak` (default 1 = 0 dBFS, as liveQuality()) with exact peak(),
    /// output gains and linear peak gains, and each shaper's argument is the level reaching it x
    /// |nominal drive|. Then:
    ///  - Live and LiveHq: 16x when some shaper's argument is above 16 (D-019 per stage).
    ///  - Reference, at most one shaper outside its exactly linear range for the level reaching it
    ///    (linearUpTo(): a hard clip that cannot clip, |argument| <= 1, is a moving average under
    ///    ADAA2 and adds no aliasing): when some shaper's argument is above 16, FIR 8x only when
    ///    that shaper keeps FIR 8x (D-121), or is curved from the origin in a group that is opted
    ///    in (D-126); else 16x. Below that, FIR 8x.
    ///  - Reference, two or more shapers outside their linear range (D-165, D-190): FIR 8x for two
    ///    up to kMultiShaperRejectAboveArgument on the largest slope-weighted argument; above it,
    ///    for three or more and for two staircases checkLayout() rejects the layout and this picks
    ///    the fail-safe 16x (there is no accepted 16x tier). A clipper that CAN
    ///    clip counts: fed an already broadband signal it aliases (measured: [diode 0.5 at drive
    ///    16, unity hard clip] at FIR 8x reads -73.9 dBFS in the kick band).
    ///  - Live below that: 8x when liveQuality(inputPeak) picks LiveHq or some shaper's argument is
    ///    above +3 dB (D-018 per stage), else 4x. Eco: 2x.
    /// A NaN or infinite input peak, level, gain or argument picks 16x (fail safe). For a single
    /// shaper this is exactly qualitySettingsFor(quality, its drive) (tested).
    /// `inputPeak` is the peak at the OVERSAMPLED rate, where the shapers run (see liveQuality()):
    /// a base-rate full-scale signal can overshoot 1 between samples, and the thresholds are
    /// sharp. An input peak of 1.0007 turns [diode 0.5 at drive 16, unity hard clip] from an
    /// argument of 16 into 16.01; near a D-165 limit (multiShaperLimits()) a few parts in 10^4
    /// move a group across, so the engine
    /// passes the true (oversampled) peak, never the base-rate sample peak.
    QualitySettings qualitySettingsForStages(RenderQuality quality, double inputPeak = 1.0) const noexcept {
        QualitySettings s = qualitySettings(quality);
        if (quality == RenderQuality::Eco) return s;
        const StageWalk w = walkStages(inputPeak);
        if (quality == RenderQuality::Reference) {
            if (w.nonFinite) s.factor = 16;
            else if (w.outside > kMaxShapersOutsideLinearAbove16)
                s.factor = multiShaperReferenceFactor(w.outside, w.maxArg, w.staircases);
            else s.factor = (w.over16 && w.needs16) ? 16 : 8;
        } else if (w.over16) {
            s.factor = 16;
        } else if (quality == RenderQuality::Live) {
            s.factor = (w.c.hq || w.overDrive3dB) ? 8 : 4;
        }
        return s;
    }

    /// The layout rule for this group (D-139, D-165), allocation-free: the walk of
    /// qualitySettingsForStages() (every shaper at its CURRENT drive, set by the caller to the top
    /// of its range, from `inputPeak`, the peak at the oversampled rate) fed to
    /// groupLayoutSupported(). With two shapers outside their linear range the largest
    /// slope-weighted argument must stay at or under kMultiShaperRejectAboveArgument and at most one
    /// of them may be a staircase; three or more are rejected (D-190).
    ///
    /// Pairing (PR #7 round 6): checkLayout() and qualitySettingsForStages() read the SAME walk,
    /// so the engine calls them on the same configured group, in that order: validate, then take
    /// the factor. qualitySettingsFor(quality, maxDrive) is the single-knob form (every shaper at
    /// maxDrive, full-scale input) and never validates: [diode 0.5 at 10, diode 0.5 at 10] gets a
    /// factor from it (16x, D-165) although checkLayout() rejects it (the second diode's argument
    /// is about 20). An engine that uses qualitySettingsFor() sets every shaper's drive to maxDrive
    /// and calls checkLayout() on that group first.
    ///
    /// The engine (P3-ENG-AA01) rejects a group that is not supported, or caps its drives and
    /// calls checkLayout() again, keeping the cap only when the re-check passes. It never splits a
    /// group into two oversampling pairs.
    GroupLayoutCheck checkLayout(double inputPeak = 1.0) const noexcept {
        const StageWalk w = walkStages(inputPeak);
        GroupLayoutCheck r = groupLayoutSupported(w.maxArg, w.outside, w.nonFinite, w.staircases);
        r.above16 = w.over16 || w.nonFinite; // nominal, as D-139 defines it (the rule reads maxArg)
        return r;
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
    /// A shaper stage for the level walks: drive x slope, output gain, output peak and switch level.
    /// Linear stages (DcBlocker declares smallSignalGain() too) are not.
    template <typename S>
    static constexpr bool isShaperStage() noexcept {
        return requires(const S& t) {
            t.smallSignalGain();
            t.outputGain();
            t.outputPeak(1.0);
            t.liveHqSwitchLevel();
        };
    }

    template <typename S>
    static void visitLevel(const S& s, ChainLevel& c) noexcept {
        if constexpr (isShaperStage<S>()) {
            const double g = s.smallSignalGain(); // |drive| x slope
            double gc = g;                         // composite factor (D-123: steepest reachable slope)
            if constexpr (requires(const S& t) { t.compositeGain(1.0); }) gc = s.compositeGain(c.level);
            if constexpr (requires(const S& t) { t.argumentOver(1.0); }) {
                if (s.argumentOver(c.level)) c.hq = true;
            }
            if (liveQualityForGain(c.level * g, s.liveHqSwitchLevel()) == RenderQuality::LiveHq) c.hq = true;
            if (liveQualityForGain(c.composite * gc, kLiveHqGainThreshold) == RenderQuality::LiveHq) c.hq = true;
            c.level = s.outputPeak(c.level);
            c.composite *= gc * magnitude(static_cast<double>(s.outputGain()));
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
    /// liveQuality()'s walk (peak level and composite small-signal gain) with every shaper at
    /// nominal drive `drive` (full-scale input): true when any shaper's level exceeds its switch
    /// level or its composite gain exceeds +3 dB, or when a level or gain is not finite. Shapers
    /// without the *At() members count their current drive.
    bool carriedHqAt(double drive) const noexcept {
        ChainLevel c{1.0, 1.0, false};
        std::apply([&c, drive](const Stages&... s) { (visitLevelAt(s, drive, c), ...); }, stages_);
        constexpr double kMax = std::numeric_limits<double>::max();
        if (!(c.level <= kMax) || !(c.composite <= kMax)) c.hq = true;
        return c.hq;
    }
    template <typename S>
    static void visitLevelAt(const S& s, double drive, ChainLevel& c) noexcept {
        if constexpr (requires(const S& t) {
                          t.smallSignalGainAt(1.0);
                          t.outputPeakAt(1.0, 1.0);
                          t.outputGain();
                          t.liveHqSwitchLevel();
                      }) {
            const double g = s.smallSignalGainAt(drive); // |drive| x slope
            double gc = g;
            if constexpr (requires(const S& t) { t.compositeGainAt(1.0, 1.0); }) gc = s.compositeGainAt(c.level, drive);
            if constexpr (requires(const S& t) { t.argumentOverAt(1.0, 1.0); }) {
                if (s.argumentOverAt(c.level, drive)) c.hq = true;
            }
            if (liveQualityForGain(c.level * g, s.liveHqSwitchLevel()) == RenderQuality::LiveHq) c.hq = true;
            if (liveQualityForGain(c.composite * gc, kLiveHqGainThreshold) == RenderQuality::LiveHq) c.hq = true;
            c.level = s.outputPeakAt(c.level, drive);
            c.composite *= gc * magnitude(static_cast<double>(s.outputGain()));
        } else {
            visitLevel(s, c);
        }
    }
    /// The shape's exactly linear range for the opt-in rule: linearRange() when the stage has one,
    /// else 0 (curved from the origin).
    template <typename S>
    static double stageLinearRange(const S& s) noexcept {
        if constexpr (requires(const S& t) { t.linearRange(); }) return s.linearRange();
        else return 0.0;
    }
    /// Counts one shaper for the reference 8x rule above drive 16 (D-121, D-126, D-139): a shaper
    /// inside its exactly linear range adds nothing; one outside counts, and needs 16x unless it
    /// keeps FIR 8x on its own or the group opt-in stands in for it: curved from the origin
    /// (linearRange() 0) and its argument within its argumentOver() switch (`argOver` false;
    /// PR #7 round 6: a drawn curve past its end corner is a clipper).
    template <typename S>
    static void countOutsideLinear(const S& s, bool linear, bool argOver, bool groupFir8x, int& outside,
                                   bool& needs16) noexcept {
        if (linear) return;
        ++outside;
        bool keeps8x = false;
        if constexpr (requires(const S& t) { t.referenceFir8xAtHighDrive(); }) keeps8x = s.referenceFir8xAtHighDrive();
        if (groupFir8x && stageLinearRange(s) == 0.0 && !argOver) keeps8x = true;
        if (!keeps8x) needs16 = true;
    }

    /// What qualitySettingsForStages() and checkLayout() carry: the liveQuality() walk plus the
    /// per-stage D-019 and D-018 drive checks on each shaper's argument, the D-139 count, the
    /// largest slope-weighted argument (D-165, D-190) and the staircase count (D-190).
    struct StageWalk {
        ChainLevel c;
        bool groupFir8x;   // the D-126 opt-in of the group
        bool over16;       // some shaper's argument above 16
        int outside;       // shapers outside their exactly linear range (D-139)
        bool needs16;      // some shaper outside its linear range that does not keep FIR 8x
        bool overDrive3dB; // some shaper's argument above +3 dB (D-018)
        bool nonFinite;    // a NaN or infinite argument, level or gain: 16x whatever the opt-ins
        double maxArg;     // the largest slope-weighted shaper argument (weightedArgument(), D-190)
        int staircases;    // staircase shapers (kStaircase) outside their linear range (D-190)
    };
    StageWalk walkStages(double inputPeak) const noexcept {
        const double in = magnitude(inputPeak);
        StageWalk w{{in, in, false}, groupFir8x_, false, 0, false, false, false, 0.0, 0};
        std::apply([&w](const Stages&... st) { (visitStage(st, w), ...); }, stages_);
        constexpr double kMax = std::numeric_limits<double>::max();
        if (!(in <= kMax) || !(w.c.level <= kMax) || !(w.c.composite <= kMax)) w.nonFinite = true;
        if (w.nonFinite) {
            w.c.hq = true;
            w.over16 = true;
            w.maxArg = std::numeric_limits<double>::infinity();
        }
        return w;
    }
    /// Largest-argument update: NaN or infinity stays (fail safe).
    static void noteArgument(double arg, double& maxArg) noexcept {
        if (!(arg <= maxArg)) maxArg = arg != arg ? std::numeric_limits<double>::infinity() : arg;
    }
    /// Slope-weighted argument of a shaper for inputs of peak `level` (D-190): level x the stage's
    /// composite factor, |effective drive| x the steepest slope the shape can reach over that
    /// argument (compositeGain(), D-123; the slope at the origin for every shape without
    /// maxSlopeWithin()). Overdrive (slope 4) at drive 2 counts 8, a tanh at drive 2 counts 2.
    template <typename S>
    static double weightedArgument(const S& s, double level) noexcept {
        if constexpr (requires(const S& t) { t.compositeGain(1.0); }) return level * s.compositeGain(level);
        else return level * s.smallSignalGain();
    }
    template <typename S>
    static void visitStage(const S& s, StageWalk& w) noexcept {
        if constexpr (isShaperStage<S>()) {
            double drive = s.smallSignalGain(); // fallback: |effective drive| x slope
            if constexpr (requires(const S& t) { t.nominalDrive(); }) drive = magnitude(static_cast<double>(s.nominalDrive()));
            const double arg = w.c.level * drive; // nominal: the per-stage D-019 and D-018 checks
            if (!(arg <= std::numeric_limits<double>::max())) w.nonFinite = true;
            if (!(arg <= kSixteenXAboveDrive)) w.over16 = true;
            const double weighted = weightedArgument(s, w.c.level); // the D-190 layout rule
            if (!(weighted <= std::numeric_limits<double>::max())) w.nonFinite = true;
            noteArgument(weighted, w.maxArg);
            bool linear = false;
            if constexpr (requires(const S& t) { t.linearOver(1.0); }) linear = s.linearOver(w.c.level);
            bool argOver = false;
            if constexpr (requires(const S& t) { t.argumentOver(1.0); }) argOver = s.argumentOver(w.c.level);
            countOutsideLinear(s, linear, argOver, w.groupFir8x, w.outside, w.needs16);
            if (!linear && stageIsStaircase<S>()) ++w.staircases;
            if (!(arg <= kLiveHqAboveDrive)) w.overDrive3dB = true;
        }
        visitLevel(s, w.c);
    }

    /// qualitySettingsFor()'s reference walk: every shaper at nominal drive `drive`, the level
    /// carried as in carriedHqAt(), the D-139 count, the largest slope-weighted argument and the
    /// staircase count (D-165, D-190).
    struct DriveWalk {
        ChainLevel c;
        int outside;
        bool needs16;
        double maxArg; // slope-weighted (D-190)
        int staircases;
    };
    DriveWalk driveWalkAt(double drive) const noexcept {
        DriveWalk w{{1.0, 1.0, false}, 0, false, 0.0, 0};
        const bool groupFir8x = groupFir8x_;
        std::apply([&w, drive, groupFir8x](const Stages&... s) { (visitLinearAt(s, drive, groupFir8x, w), ...); },
                   stages_);
        constexpr double kMax = std::numeric_limits<double>::max();
        if (!(w.c.level <= kMax) || !(w.c.composite <= kMax)) w.maxArg = std::numeric_limits<double>::infinity();
        return w;
    }
    static bool walkFinite(const DriveWalk& w) noexcept { return w.maxArg <= std::numeric_limits<double>::max(); }
    /// Above drive 16: FIR 8x when at most one shaper leaves its exactly linear range and it keeps
    /// FIR 8x (D-121, D-126, D-139). Not finite: false.
    static bool referenceKeeps8x(const DriveWalk& w) noexcept {
        return walkFinite(w) && !w.needs16 && w.outside <= kMaxShapersOutsideLinearAbove16;
    }
    /// D-165, D-190: two or more shapers outside their linear range in a layout the rule rejects
    /// (multiShaperReferenceFactor() 16), or not finite.
    static bool multiShaper16x(const DriveWalk& w) noexcept {
        if (!walkFinite(w)) return true;
        return w.outside > kMaxShapersOutsideLinearAbove16 &&
               multiShaperReferenceFactor(w.outside, w.maxArg, w.staircases) == 16;
    }
    template <typename S>
    static void visitLinearAt(const S& s, double drive, bool groupFir8x, DriveWalk& w) noexcept {
        if constexpr (isShaperStage<S>()) {
            bool linear = false;
            if constexpr (requires(const S& t) { t.linearOverAt(1.0, 1.0); }) linear = s.linearOverAt(w.c.level, drive);
            else if constexpr (requires(const S& t) { t.linearOver(1.0); }) linear = s.linearOver(w.c.level);
            // Slope-weighted argument at nominal drive `drive` (D-190); a stage without the *At()
            // members counts its current drive, as the rest of this walk does.
            double weighted = weightedArgument(s, w.c.level);
            if constexpr (requires(const S& t) { t.compositeGainAt(1.0, 1.0); }) weighted = w.c.level * s.compositeGainAt(w.c.level, drive);
            else if constexpr (requires(const S& t) { t.smallSignalGainAt(1.0); }) weighted = w.c.level * s.smallSignalGainAt(drive);
            noteArgument(weighted, w.maxArg);
            bool argOver = false;
            if constexpr (requires(const S& t) { t.argumentOverAt(1.0, 1.0); }) argOver = s.argumentOverAt(w.c.level, drive);
            else if constexpr (requires(const S& t) { t.argumentOver(1.0); }) argOver = s.argumentOver(w.c.level);
            countOutsideLinear(s, linear, argOver, groupFir8x, w.outside, w.needs16);
            if (!linear && stageIsStaircase<S>()) ++w.staircases;
        }
        visitLevelAt(s, drive, w.c);
    }
    /// True when any shaper on its own (full-scale input) at nominal drive `drive` is above its
    /// switch level: the per-stage slope rule (D-089, D-122). Linear stages do not count.
    bool anyStageOverAt(double drive) const noexcept {
        bool hq = false;
        forEachConst([&hq, drive](const auto& s) {
            if constexpr (requires { s.smallSignalGainAt(1.0); s.liveHqSwitchLevel(); }) {
                if (liveQualityForGain(s.smallSignalGainAt(drive), s.liveHqSwitchLevel()) == RenderQuality::LiveHq)
                    hq = true;
            }
            if constexpr (requires { s.argumentOverAt(1.0, 1.0); }) {
                if (s.argumentOverAt(1.0, drive)) hq = true;
            }
        });
        return hq;
    }

    void apply(double sampleRate, int maxBlock, const QualitySettings& q) {
        forEach([order = q.order](auto& s) {
            if constexpr (requires { s.setOrder(order); }) {
                bool keep = false;
                if constexpr (requires { s.presetsKeepOrder(); }) keep = s.presetsKeepOrder();
                if (!keep) s.setOrder(order);
            }
        });
        prepare(sampleRate, maxBlock, q.factor, q.filter);
    }

    template <typename F>
    void forEach(F&& f) {
        std::apply([&f](auto&... s) { (f(s), ...); }, stages_);
    }
    template <typename F>
    void forEachConst(F&& f) const {
        std::apply([&f](const auto&... s) { (f(s), ...); }, stages_);
    }

    std::tuple<Stages...> stages_{};
    Oversampler os_;
    std::size_t maxBlock_ = 1;
    int oddHalf_ = 0;
    bool groupFir8x_ = false; ///< D-126 group opt-in
};

} // namespace km::dsp
