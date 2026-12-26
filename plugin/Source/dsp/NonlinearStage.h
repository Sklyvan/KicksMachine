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
/// reference FIR 8x when both are monotone saturators and every shaper's slope-weighted argument,
/// judged at full scale or above, stays within a measured limit well below 16; anything else with
/// two outside, and three or more, is rejected (D-139 amended by D-165, D-190 and D-210 to D-213:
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
    [[nodiscard]] bool atRest() const noexcept { return x1_ == 0.0 && y1_ == 0.0; }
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

/// The filter of HighRateDcBlocker with one number of state, for the shapers that need one only with a
/// bias (D-646): y = x - s, s += (1 - r) y. `share` is 1 - r, the same for every pass of a group.
/// On an input of exactly 0 a state under kSilent becomes 0, so the layer sleeps about half a second after its
/// signal; the last step is under -200 dBFS. Without this the state stops at the smallest normal numbers.
struct BiasDcBlocker {
    static constexpr double kSilent = 1e-10;
    double s = 0.0;
    static double shareFor(double sampleRate) noexcept { return -std::expm1(-2.0 * std::numbers::pi * 7.0 / sampleRate); }
    void process(float* data, std::size_t n, double share) noexcept KM_REALTIME {
        double state = s;
        for (std::size_t i = 0; i < n; ++i) {
            const double y = data[i] - state;
            state += share * y;
            if (data[i] == 0.0f && std::abs(state) < kSilent) [[unlikely]] state = 0.0; // per sample: any block size
            data[i] = static_cast<float>(y);
        }
        s = state;
    }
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
/// The drive is a plain pre-gain into the shaper: the ADAA state holds the driven input and the
/// output gain does not depend on it, so it can move per sample (glideDrive, DECISIONS D-130).
template <typename Fn>
class ShaperStage {
    static_assert(Shape<Fn>, "a ShaperStage shape needs f, F, F2, kSmallSignalGain (slope at the origin) and "
                             "peak(a); see Shapers.h");

public:
    static constexpr bool kAsymmetric = shaperIsAsymmetric<Fn>();
    static constexpr bool kStaircase = shaperIsStaircase<Fn>(); ///< D-190 (a staircase is never a saturator)
    static constexpr bool kMonotoneSaturator = shaperIsMonotoneSaturator<Fn>(); ///< D-211 layout rule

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
    /// Sets the drive at once (a step). Cancels a running glide.
    void setDrive(float drive) noexcept {
        drive_ = target_ = drive;
        lin_ = s1_ = s2_ = drive;
        linLeft_ = 0;
        gliding_ = false;
    }
    float drive() const noexcept { return static_cast<float>(effectiveDrive<Fn>(drive_)); } ///< effective drive
    float nominalDrive() const noexcept { return drive_; } ///< as set (the D-019 thresholds read it)
    /// Shape of glideDrive(), in samples at the rate the stage runs at: a linear ramp over
    /// `rampSamples`, then two one-poles in series with coefficient `smoothCoeff` (0 < k <= 1; 1
    /// turns them off). The one-poles round the ramp's corners: a linear drive ramp alone has a
    /// slope step at each end, which a loud input turns into an audible tick (D-130).
    void setDriveGlide(int rampSamples, double smoothCoeff) noexcept {
        glideSamples_ = std::max(rampSamples, 0);
        k_ = std::clamp(smoothCoeff, 1e-9, 1.0);
    }
    /// Moves the drive to `drive` along the glide, per sample, from wherever it is (a new target
    /// during a glide restarts the linear part from its current value; the one-poles carry on, so
    /// the drive stays smooth). Lands exactly on `drive`, then the fixed-drive kernel runs again.
    /// Returns at once for the current target, so a per-block setter call costs nothing. With no
    /// glide configured it steps like setDrive().
    void glideDrive(float drive) noexcept {
        if (!std::isfinite(drive) || drive == target_) return;
        if (glideSamples_ == 0) {
            setDrive(drive);
            return;
        }
        if (!gliding_) lin_ = s1_ = s2_ = drive_;
        target_ = drive;
        linStep_ = (static_cast<double>(target_) - lin_) / static_cast<double>(glideSamples_);
        linLeft_ = glideSamples_;
        gliding_ = true;
    }
    float driveTarget() const noexcept { return target_; } ///< nominal, like nominalDrive()
    bool driveGliding() const noexcept { return gliding_; }
    void setOutputGain(float gain) noexcept { gain_ = gain; }
    float outputGain() const noexcept { return gain_; }
    /// Slope of the current shaper at the origin (its current parameters, D-122).
    double shaperSlope() const noexcept { return km::dsp::smallSignalGain(fn_); }
    /// The current shape has a corner, a step in its slope (shaperHasCorner(), D-213).
    bool hasCorner() const noexcept { return km::dsp::shaperHasCorner(fn_); }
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
    /// outputPeak() of processBiased(). The blocker's impulse response sums to 0 or more and its negative
    /// part to -1 at most, so its output stays within the span of its input, here at most
    /// 2 peak(argument + |bias|), wherever in that span the resting value lies.
    double biasedOutputPeak(double inputPeak, double bias) const noexcept {
        return 2.0 * magnitude(gain_) * fn_.peak(inputPeak * magnitude(effectiveDrive<Fn>(drive_)) + magnitude(bias));
    }
    /// The bias in units of the input: what it adds to an input peak in the arguments above. A drive of 0
    /// gives infinity, which the callers judge as not finite.
    double biasAtInput(double bias) const noexcept { return magnitude(bias) / magnitude(effectiveDrive<Fn>(drive_)); }
    /// Factor this stage puts on the composite small-signal gain for inputs of peak `inputPeak`
    /// (output gain excluded): |effective drive| x the STEEPEST slope the argument can reach
    /// (D-123, D-210). A shape whose steepest point is not the origin declares maxSlopeWithin(a),
    /// the steepest |slope| over |x| <= a: the drawn curve (a dead zone or a flat centre) and the
    /// inflator (curve -50 %: 1 at the origin, about 1.30 at |x| = 0.37). Every other smooth shape
    /// is steepest at the origin (tanh, atan, algebraic, cubic, half-sine, overdrive, diode) or has
    /// slope 1 wherever it is not flat (hard clip, the folders' edges), so smallSignalGain() is its
    /// steepest slope too. The factor is never below smallSignalGain(). One shape has no finite
    /// steepest slope: the bitcrusher's staircase, which reports its chord slope 1 here for the
    /// live policy and is excluded from multi-shaper groups by the layout rule instead (D-211).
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

    /// Clears the shaper state and lands the drive on its target.
    void reset() noexcept {
        adaa1_.reset();
        adaa2_.reset();
        drive_ = target_;
        lin_ = s1_ = s2_ = target_;
        linLeft_ = 0;
        gliding_ = false;
        if constexpr (kAsymmetric) dc_.reset();
    }

    /// Zeros in give zeros out and change nothing. Second-order ADAA (offline only) never says so.
    [[nodiscard]] bool atRest() const noexcept KM_REALTIME {
        if (gliding_ || order_ == AdaaOrder::Second || fn_.f(0.0) != 0.0) return false;
        if (order_ == AdaaOrder::First && !adaa1_.atRest()) return false;
        if constexpr (kAsymmetric) return dc_.atRest();
        else return true;
    }

    /// The shape around a working point other than 0 (P4-ENG-003, D-646): the output is
    /// gain x (f(drive x + bias) - f(bias)) through `dc`, so a resting input gives 0 and there is no step at
    /// the start of a note. An asymmetric shape runs its own blocker and leaves `dc` alone. Begin with
    /// resetBiased(bias). The drive must not glide. `bias` is an argument of the shape: 1 is where the hard clip
    /// ends and the folders turn. The stage does not store it, so a stage without bias costs nothing.
    void resetBiased(double bias) noexcept KM_REALTIME {
        reset();
        adaa1_.reset(bias);
        adaa2_.reset(bias);
    }
    [[nodiscard]] bool atRestBiased(double bias, const BiasDcBlocker& dc) const noexcept KM_REALTIME {
        if (gliding_ || order_ == AdaaOrder::Second) return false;
        if (order_ == AdaaOrder::First && !adaa1_.atRest(bias)) return false;
        if constexpr (kAsymmetric) return dc_.atRest();
        else return dc.s == 0.0;
    }
    void processBiased(float* data, std::size_t n, double bias, BiasDcBlocker& dc, double share) noexcept KM_REALTIME {
        const ScopedNoDenormals noDenormals;
        assert(!gliding_); // the bias closes with the drive (D-646): a gliding drive would need a gliding bias
        const AtBias around{bias, fn_.f(bias)};
        switch (order_) {
        case AdaaOrder::None: processNaiveWith(fn_, data, n, drive_, gain_, around); break;
        case AdaaOrder::First: adaa1_.process(data, n, drive_, gain_, around); break;
        case AdaaOrder::Second: adaa2_.process(data, n, drive_, gain_, around); break;
        }
        if constexpr (kAsymmetric) dc_.process(data, n);
        else dc.process(data, n, share);
    }

    /// Delay in half samples at the rate the stage runs at: ADAA1 adds 1/2, ADAA2 adds 1.
    int delayHalfSamples() const noexcept { return static_cast<int>(order_); }

    void process(float* data, std::size_t n) noexcept KM_REALTIME {
        const ScopedNoDenormals noDenormals; // D-154 (nested inside NonlinearStage: a register read)
        float* const block = data; // the DC blocker below runs over the whole block, glided samples too
        const std::size_t blockSize = n;
        if (gliding_) { // glide samples first, then the fixed-drive kernel below (unchanged)
            std::size_t m = 0;
            switch (order_) {
            case AdaaOrder::None: m = processGlide(data, n, [this](double x) { return fn_.f(x); }); break;
            case AdaaOrder::First: m = processGlide(data, n, [this](double x) { return adaa1_.tick(x); }); break;
            case AdaaOrder::Second: m = processGlide(data, n, [this](double x) { return adaa2_.tick(x); }); break;
            }
            data += m;
            n -= m;
        }
        switch (order_) {
        case AdaaOrder::None: processNaiveWith(fn_, data, n, drive_, gain_); break;
        case AdaaOrder::First: adaa1_.process(data, n, drive_, gain_); break;
        case AdaaOrder::Second: adaa2_.process(data, n, drive_, gain_); break;
        }
        if constexpr (kAsymmetric) {
            if (dcActive_) dc_.process(block, blockSize);
        }
    }

private:
    /// Next glide value; ends the glide on the sample it lands on the target.
    double nextDrive() noexcept {
        const double target = target_;
        if (linLeft_ > 0) lin_ = --linLeft_ == 0 ? target : lin_ + linStep_;
        if (k_ >= 1.0) {
            s1_ = s2_ = lin_;
        } else {
            s1_ += k_ * (lin_ - s1_);
            s2_ += k_ * (s1_ - s2_);
        }
        const double eps = 1e-6 * std::max(1.0, std::abs(target)); // double state: no stall above it
        if (linLeft_ == 0 && std::abs(s1_ - target) <= eps && std::abs(s2_ - target) <= eps) {
            lin_ = s1_ = s2_ = target;
            drive_ = target_;
            gliding_ = false;
            return target;
        }
        drive_ = static_cast<float>(s2_);
        return s2_;
    }

    template <typename Tick>
    std::size_t processGlide(float* data, std::size_t n, Tick&& tick) noexcept {
        std::size_t i = 0;
        for (; i < n && gliding_; ++i) {
            const double d = effectiveDrive<Fn>(nextDrive());
            data[i] = static_cast<float>(tick(static_cast<double>(data[i]) * d) * gain_);
        }
        return i;
    }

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
    float drive_ = 1.0f; ///< nominal; the latest glide value while gliding
    float target_ = 1.0f; ///< nominal glide target
    float gain_ = 1.0f;
    double lin_ = 1.0, linStep_ = 0.0, s1_ = 1.0, s2_ = 1.0, k_ = 1.0;
    int glideSamples_ = 0, linLeft_ = 0;
    bool gliding_ = false;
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

/// A stage holding a monotone saturator (kMonotoneSaturator, D-211): the only shapers that may be
/// outside their linear range together in one group. Any other shaper stage (a folder, a
/// staircase, DrawnShaperStage, a stage type that does not say) is not.
template <typename S>
constexpr bool stageIsMonotoneSaturator() noexcept {
    if constexpr (requires { S::kMonotoneSaturator; }) return S::kMonotoneSaturator;
    else return false;
}

/// D-139 (orchestrator decision, PR #7 round 5), amended by D-165 (round 6): a group with at most
/// this many shapers outside their exactly linear range follows the single-shaper policy (D-019,
/// D-121, D-124, D-126) at any drive. With more, the two thresholds below apply, so above drive 16
/// such a group is always rejected (static_assert below).
inline constexpr int kMaxShapersOutsideLinearAbove16 = 1;

/// D-190 (orchestrator decision, PR #7 round 8; amends D-139 and D-165), tightened by D-210 to
/// D-213 (round 9): both hard rules hold at once for a group with two or more shapers outside
/// their exactly linear range. Every layout checkLayout() accepts passes the -80 dBFS kick-band
/// gate with at least 3 dB of margin at the factor the policy picks (rule 8), AND its reference
/// render stays within the 120 ms shaper share of BRIEF 9b (rule 6, BM_WorstCaseKick2s: four
/// groups, thread CPU, best of 11).
///  - The variable is the LARGEST SLOPE-WEIGHTED ARGUMENT of the stage walk. Each shaper's
///    argument is |effective drive| x the steepest slope it can reach x max(1, peak level reaching
///    it) (D-210 a): every stage is judged at full scale or above. The walk carries the true peak
///    (it decides which shapers leave their linear range), but a level below 1 never lowers an
///    argument, so a first shaper that attenuates cannot raise the second one's allowance. D-190
///    multiplied by the level itself: behind a wavefolder (peak 1 - h/2) the second shaper's drive
///    could rise by 1 / peak while its argument still read 3.25, and [wavefolder softness 0.25 at
///    3.25, the same at 3.714] was accepted at -76.8 dBFS (PR #7 round 8). The steepest slope is
///    ShaperStage::compositeGain() (D-123, D-210): an overdrive (slope 4) at drive 2 counts 8, a
///    tanh at drive 2 counts 2, an inflator at curve -50 % counts 1.30 per unit of drive.
///  - Two shapers outside: accepted only when BOTH are monotone saturators (kMonotoneSaturator,
///    D-211: hard clip, tanh, cubic, overdrive, atan, algebraic, the waveshaper curves, diode,
///    half-sine, inflator) and the largest argument is at or under
///    kMultiShaperRejectAboveArgument; then FIR 8x. A folder (sine fold, wavefolder), a staircase
///    (bitcrusher) or a drawn curve (DrawnShaperStage) outside its linear range next to any other
///    shaper outside its own is rejected at any argument (kMaxUnpairableOutsideLinear = 0):
///    for those the slope does not bound the harmonics (the fold count, the step count and the
///    kink count do), and accepted layouts read -31 to -82 dBFS (D-210 b, D-211). Alone, each of
///    them keeps the single-shaper policy.
///  - Both must also run second-order ADAA in the reference render (D-212): a saturator whose
///    order the presets leave alone below Second (lockOrder() at First or None, or requested
///    None) is not pairable either. [atan at 3.25, hard clip at 3.25] reads -94.5 dBFS with both
///    at ADAA2, -78.1 with the hard clip locked at First and -53.3 with it at None.
///  - At most one of the two may have a CORNER in its shape (shaperHasCorner(), D-213: the hard
///    clip, the waveshaper's hard-clip curve, the inflator below 100 % effect). A second corner
///    shape just past its corner cuts the first one's flat top again: [hard clip at 3.25, hard
///    clip at 1.035] reads -82.0 dBFS, inside the gate but past the margin, with both arguments
///    within the limit; the reading is worst in a narrow band (1.005 to 1.1) that no argument
///    limit removes.
///  - The 16x tier of D-165 stays dropped: at 16x every such layout measured is over the share
///    (148 to 209 ms per 2 s kick on the four-group gate), so kMultiShaper16xAboveArgument equals
///    the reject limit and an accepted layout never runs 16x. A rejected layout still gets the
///    fail-safe 16x from the policy (multiShaperReferenceFactor()).
///  - Three or more outside: rejected at any argument. At FIR 8x three such shapers are already
///    over the share ([tanh d] x3 153 to 163 ms, [diode 0.5 d, tanh d, hard clip d] 162 ms), and
///    four only more so.
/// The limit is checked by the committed grid (test_aliasing_multi_shaper_grid.cpp, label
/// aliasing): every ordered pair of the saturators and their parameter variants with each stage at
/// its OWN limit (the first stage at its last accepted drive, then the second bisected with the
/// first fixed), the same at fractions of each limit, the second or the first stage a few percent
/// past its corner or knee, and every folder, staircase, drawn-curve and corner-pair pairing as a
/// rejection pin. Bisection is on float bit patterns, so the float cast of a limit cannot hide an
/// ungated point. Worst accepted reading on record: -90.6 dBFS ([inflator at curve -50 % at its
/// limit, hard clip 3.5 % past its corner], D-213). Splitting such a group into two oversampling
/// pairs is worse (about -40 dBFS) and is never an option.
inline constexpr double kMultiShaperRejectAboveArgument = 3.25;
inline constexpr double kMultiShaper16xAboveArgument = kMultiShaperRejectAboveArgument; // no 16x tier (D-190)
/// Three or more shapers outside their linear range: rejected at any argument (D-190, cost).
inline constexpr int kMaxShapersOutsideLinear = 2;
/// D-211 to D-213 (was kMaxStaircasesOutsideLinear = 1, D-190): in a group with two shapers
/// outside their linear range, at most this many of them may be unpairable: anything other than
/// a monotone saturator that runs second-order ADAA in the reference render, or the second
/// shape with a corner.
inline constexpr int kMaxUnpairableOutsideLinear = 0;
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
/// (D-165, D-190, D-211 to D-213) for its largest slope-weighted argument: FIR 8x for a layout
/// checkLayout() accepts, else the fail-safe 16x (three or more, an unpairable shaper among them,
/// above the limit, NaN). `unpairable`: how many of the shapers outside are not monotone
/// saturators, are held below second-order ADAA, or are a second shape with a corner.
constexpr int multiShaperReferenceFactor(int outside, double maxArgument, int unpairable = 0) noexcept {
    // Explicit NaN test (x != x, constexpr-safe): MSVC's constant evaluation does not give the
    // IEEE false for an ordered comparison with NaN (PR #7 round 7, C2338 at the NaN pin).
    if (maxArgument != maxArgument) return 16;
    if (unpairable > kMaxUnpairableOutsideLinear) return 16; // rejected (D-211 to D-213): fail safe
    return maxArgument <= multiShaperLimits(outside).sixteenXAbove ? 8 : 16;
}

/// Why a group layout is or is not supported (D-139, D-165).
enum class GroupLayoutReason {
    Supported,                  ///< at most one shaper outside its linear range, or two monotone saturators
                                ///< at ADAA2 with every argument within the limit
    SeveralNonlinearAboveLimit, ///< two shapers outside their linear range and the largest argument above
                                ///< the limit, or one of them unpairable (not a monotone saturator, D-211;
                                ///< held below ADAA2, D-212; a second corner shape, D-213); three or
                                ///< more: always (D-190)
    NonFinite,                  ///< a NaN or infinite level, gain or argument (fail safe)
};

/// Result of the layout rule: the reason plus the walk's inputs, for the engine's log.
struct GroupLayoutCheck {
    GroupLayoutReason reason;
    int shapersOutsideLinearRange; ///< shapers whose argument can leave their exactly linear range
    bool above16;                  ///< some shaper's nominal argument (level reaching it x |drive|) above 16;
                                   ///< groupLayoutSupported() alone reads it from maxArgument
    double maxArgument;            ///< the largest slope-weighted shaper argument of the walk, each shaper
                                   ///< judged at full scale or above (D-190, D-210)
    int unpairableOutsideLinearRange = 0; ///< of those outside, how many are not monotone saturators
                                          ///< (D-211), are held below second-order ADAA (D-212) or
                                          ///< are a second shape with a corner (D-213)
    constexpr bool supported() const noexcept { return reason == GroupLayoutReason::Supported; }
};

/// The layout rule (D-139, D-165, D-190, D-210 to D-213) from the stage walk's results
/// (NonlinearStage::checkLayout() computes them): rejected when two shapers are outside their
/// linear range and the largest slope-weighted argument is above kMultiShaperRejectAboveArgument
/// or one of the two is unpairable (not a monotone saturator: a folder, a staircase, a drawn
/// curve; or held below second-order ADAA; or both have a corner in their shape), when three or
/// more are outside at any argument, or when anything is not finite.
/// The engine (P3-ENG-AA01) must call checkLayout() for every group it builds, with every stage
/// at the top of its drive range and the input peak at the oversampled rate. A layout that is not
/// supported is rejected, or its drives are capped and checkLayout() is called again: the cap is
/// a remedy only when that re-check passes (the argument depends on the level reaching each
/// shaper, so no fixed drive cap is safe on its own). It never splits a group into two
/// oversampling pairs.
constexpr GroupLayoutCheck groupLayoutSupported(double maxArgument, int shapersOutsideLinearRange, bool nonFinite,
                                                int unpairableOutsideLinearRange = 0) noexcept {
    const double m = maxArgument < 0.0 ? -maxArgument : maxArgument;
    // m != m: explicit NaN test, also under MSVC constant evaluation (see multiShaperReferenceFactor()).
    const bool bad = nonFinite || m != m || !(m <= std::numeric_limits<double>::max());
    GroupLayoutReason r = GroupLayoutReason::Supported;
    if (bad) r = GroupLayoutReason::NonFinite;
    else if (shapersOutsideLinearRange > kMaxShapersOutsideLinearAbove16 &&
             (m > multiShaperLimits(shapersOutsideLinearRange).rejectAbove ||
              unpairableOutsideLinearRange > kMaxUnpairableOutsideLinear))
        r = GroupLayoutReason::SeveralNonlinearAboveLimit;
    return {r, shapersOutsideLinearRange, bad || m > kSixteenXAboveDrive, m, unpairableOutsideLinearRange};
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
    /// (two pairable monotone saturators, largest slope-weighted argument at or under the limit,
    /// D-165, D-190, D-210 to D-213), else the fail-safe 16x. Linear stages do not count.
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
    ///  - Reference, two or more shapers outside their linear range (D-165, D-190, D-210 to
    ///    D-213): FIR 8x for two monotone saturators at ADAA2, at most one with a corner, up to
    ///    kMultiShaperRejectAboveArgument on the largest slope-weighted argument (each shaper
    ///    judged at full scale or above); above it, for three or more and when one of the two is
    ///    unpairable (a folder, a staircase, a drawn curve, a stage held below ADAA2, a second
    ///    corner shape) checkLayout() rejects the layout and this picks the fail-safe 16x (there
    ///    is no accepted 16x tier). A clipper that CAN clip counts: fed an already broadband
    ///    signal it aliases (measured: [diode 0.5 at drive 16, unity hard clip] at FIR 8x reads
    ///    -73.9 dBFS in the kick band).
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
                s.factor = multiShaperReferenceFactor(w.outside, w.maxArg, w.unpairable);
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
    /// groupLayoutSupported(). With two shapers outside their linear range both must be monotone
    /// saturators at ADAA2, at most one of them with a corner in its shape, and the largest
    /// slope-weighted argument, each judged at full scale or above, must stay at or under
    /// kMultiShaperRejectAboveArgument; three or more are rejected (D-190, D-210 to D-213).
    /// Control side: const, noexcept, allocation-free, never on the audio path.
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
        GroupLayoutCheck r = groupLayoutSupported(w.maxArg, w.outside, w.nonFinite, w.unpairable);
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
    /// largest slope-weighted argument (D-165, D-190, D-210) and the count of shapers outside their
    /// linear range that are unpairable (D-211 to D-213).
    struct StageWalk {
        ChainLevel c;
        bool groupFir8x;   // the D-126 opt-in of the group
        bool over16;       // some shaper's argument above 16
        int outside;       // shapers outside their exactly linear range (D-139)
        bool needs16;      // some shaper outside its linear range that does not keep FIR 8x
        bool overDrive3dB; // some shaper's argument above +3 dB (D-018)
        bool nonFinite;    // a NaN or infinite argument, level or gain: 16x whatever the opt-ins
        double maxArg;     // the largest slope-weighted shaper argument (weightedArgument(), D-190, D-210)
        int unpairable;    // shapers outside their linear range that may not share the group
                           // (countUnpairable(), D-211 to D-213)
        int corners;       // pairable shapers outside their linear range whose shape has a corner
    };
    StageWalk walkStages(double inputPeak) const noexcept {
        const double in = magnitude(inputPeak);
        StageWalk w{{in, in, false}, groupFir8x_, false, 0, false, false, false, 0.0, 0, 0};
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
    /// The level a shaper is judged at (D-210 a): the peak reaching it, but never below full scale,
    /// so attenuation upstream earns no allowance. NaN stays NaN (fail safe).
    static double judgedLevel(double level) noexcept { return level < 1.0 ? 1.0 : level; }
    /// Slope-weighted argument of a shaper for inputs of peak `level` (D-190, D-210): the judged
    /// level (max(1, level)) x the stage's composite factor at that level, |effective drive| x the
    /// steepest slope the shape can reach over that argument (compositeGain(), D-123). Overdrive
    /// (slope 4) at drive 2 counts 8, a tanh at drive 2 counts 2, whatever precedes them.
    template <typename S>
    static double weightedArgument(const S& s, double level) noexcept {
        const double lv = judgedLevel(level);
        if constexpr (requires(const S& t) { t.compositeGain(1.0); }) return lv * s.compositeGain(lv);
        else return lv * s.smallSignalGain();
    }
    /// A shaper that may be outside its linear range next to another one (D-211, D-212): a monotone
    /// saturator that runs second-order ADAA in the reference render. The presets set Second on
    /// every stage but one that keeps its own order (presetsKeepOrder(): locked, or at None), so
    /// such a stage is pairable only when the order it keeps is Second.
    template <typename S>
    static bool pairable(const S& s) noexcept {
        if (!stageIsMonotoneSaturator<S>()) return false;
        if constexpr (requires(const S& t) { t.presetsKeepOrder(); t.requestedOrder(); })
            return !(s.presetsKeepOrder() && s.requestedOrder() != AdaaOrder::Second);
        else return true;
    }
    /// Counts a shaper outside its linear range that may not share the group with another one
    /// (D-211 to D-213): one that is not pairable(), and every pairable one with a corner in its
    /// shape after the first (two corner shapes cut the same corner twice, D-213).
    template <typename S>
    static void countUnpairable(const S& s, int& unpairable, int& corners) noexcept {
        if (!pairable(s)) {
            ++unpairable;
            return;
        }
        bool corner = false;
        if constexpr (requires(const S& t) { t.hasCorner(); }) corner = s.hasCorner();
        if (corner && ++corners > 1) ++unpairable;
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
            if (!linear) countUnpairable(s, w.unpairable, w.corners);
            if (!(arg <= kLiveHqAboveDrive)) w.overDrive3dB = true;
        }
        visitLevel(s, w.c);
    }

    /// qualitySettingsFor()'s reference walk: every shaper at nominal drive `drive`, the level
    /// carried as in carriedHqAt(), the D-139 count, the largest slope-weighted argument and the
    /// count of unpairable shapers outside their linear range (D-165, D-190, D-210 to D-213).
    struct DriveWalk {
        ChainLevel c;
        int outside;
        bool needs16;
        double maxArg; // slope-weighted, judged at full scale or above (D-190, D-210)
        int unpairable; // as StageWalk
        int corners;    // as StageWalk
    };
    DriveWalk driveWalkAt(double drive) const noexcept {
        DriveWalk w{{1.0, 1.0, false}, 0, false, 0.0, 0, 0};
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
               multiShaperReferenceFactor(w.outside, w.maxArg, w.unpairable) == 16;
    }
    template <typename S>
    static void visitLinearAt(const S& s, double drive, bool groupFir8x, DriveWalk& w) noexcept {
        if constexpr (isShaperStage<S>()) {
            bool linear = false;
            if constexpr (requires(const S& t) { t.linearOverAt(1.0, 1.0); }) linear = s.linearOverAt(w.c.level, drive);
            else if constexpr (requires(const S& t) { t.linearOver(1.0); }) linear = s.linearOver(w.c.level);
            // Slope-weighted argument at nominal drive `drive` (D-190); a stage without the *At()
            // members counts its current drive, as the rest of this walk does.
            const double lv = judgedLevel(w.c.level); // D-210 a
            double weighted = weightedArgument(s, w.c.level);
            if constexpr (requires(const S& t) { t.compositeGainAt(1.0, 1.0); }) weighted = lv * s.compositeGainAt(lv, drive);
            else if constexpr (requires(const S& t) { t.smallSignalGainAt(1.0); }) weighted = lv * s.smallSignalGainAt(drive);
            noteArgument(weighted, w.maxArg);
            bool argOver = false;
            if constexpr (requires(const S& t) { t.argumentOverAt(1.0, 1.0); }) argOver = s.argumentOverAt(w.c.level, drive);
            else if constexpr (requires(const S& t) { t.argumentOver(1.0); }) argOver = s.argumentOver(w.c.level);
            countOutsideLinear(s, linear, argOver, groupFir8x, w.outside, w.needs16);
            if (!linear) countUnpairable(s, w.unpairable, w.corners);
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
