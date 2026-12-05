#pragma once
// Drawn waveshaper curve (BRIEF 6.1 "waveshaper (selectable and drawn curves)", 6.2 "LUT-integrated
// ADAA"; feature P3-DSP-005). Used by: any layer's clip/drive chain with a user-drawn curve.
//
// Model: 2 to 64 points (x in [-1, 1], non-decreasing; y finite, |y| <= 4), each with the tension of
// the segment to the next point (Envelope::shape, the same curve family as envelopes and lanes).
// Outside the drawn range the end values hold flat.
//
// CurveTable: the curve sampled at 4097 nodes on [-1, 1] (breakpoints snapped to the node grid,
// 2/4096, so slope breaks are nodes) and treated as piecewise linear, plus the
// exact first and second antiderivatives of that piecewise-linear function at every node, so
// f, F and F2 are evaluated in closed form per interval (ADAA1 and ADAA2 consistent to rounding).
// Beyond +-1 the function is the constant end value and F, F2 continue as its exact integrals.
//
// Handoff (DECISIONS D-043): DrawnCurve owns three tables (allocated in its constructor, never on
// the audio thread). setPoints() runs on a worker or message thread (single producer): it builds
// the back table and publishes it with one atomic exchange. acquire() runs on the audio thread
// (single consumer): if a newer table was published it swaps indices with one atomic exchange,
// otherwise it only loads. Wait-free, no allocation, no lock; a table is never written while the
// audio thread can read it (classic triple buffer).
//
// Exactly ONE consumer per DrawnCurve: the triple buffer has one front slot, so two stages (or the
// live and the reference renderer) acquiring the same curve would swap each other's front table
// back to the producer while it is still being read. Each renderer therefore owns its own
// DrawnCurve for a given curve parameter (the reference renderer builds its own table from the
// same points; a rebuild is about 65 us). DrawnShaperStage passes itself as the consumer: the first
// consumer binds, a second one is counted in consumerConflicts() and asserts in debug builds.
// Calls without a consumer (tests, offline tools on one thread) are not checked.
//
// Lifetime: either side may die first. DrawnShaperStage::setSource attaches the stage to the curve
// (an intrusive list, no allocation); the stage's destructor and setSource detach it, and the
// curve's destructor detaches every stage still attached, which then runs the identity curve. Both
// happen on the control side while audio is stopped, like setSource itself.

#include "dsp/NonlinearStage.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>

namespace km::dsp {

class DrawnShaperStage;

struct CurvePoint {
    float x = 0.0f;       ///< input in [-1, 1]
    float y = 0.0f;       ///< output
    float tension = 0.0f; ///< shape of the segment from this point to the next (-1..1, 0 linear)
};

class CurveTable {
public:
    static constexpr std::size_t kIntervals = 4096;
    static constexpr double kStep = 2.0 / static_cast<double>(kIntervals); // exact power of two

    CurveTable() noexcept { buildIdentity(); }

    /// Builds from validated points (see DrawnCurve::valid). Not real-time: writes about 128 KB.
    /// Point x positions snap to the node grid (snapX) so slope breaks land on nodes.
    void build(std::span<const CurvePoint> pts) noexcept;
    void buildIdentity() noexcept;
    /// Nearest node position (multiple of kStep from -1).
    static double snapX(float x) noexcept;

    /// Largest slope change between neighbouring table intervals inside [-1, 1] (a kink measure; the
    /// knee into the flat extension beyond +-1 is not counted). Smooth curves
    /// stay near f'' * kStep; sharp corners read like their slope jump. Lets the live renderer
    /// policy pick the oversampling factor for a drawn curve (DECISIONS D-044).
    double maxSlopeBreak() const noexcept { return maxBreak_; }
    /// Slope at the origin: the steeper of the two intervals that meet at x = 0 (a node). The
    /// small-signal gain the live 8x switch counts (D-089, D-122).
    double slopeAtOrigin() const noexcept {
        constexpr std::size_t mid = kIntervals / 2;
        const double l = n_[mid - 1].m, r = n_[mid].m;
        return std::max(l < 0.0 ? -l : l, r < 0.0 ? -r : r);
    }

    /// Exact largest |f(x)| for |x| <= a: the table is piecewise linear between nodes, so the
    /// maximum sits at a node inside [-a, a] (peakWithin_, a running maximum outwards from the
    /// origin) or at +-a. Beyond +-1 the end values hold, so a >= 1 reads the whole table.
    double peak(double a) const noexcept {
        const double m = a < 0.0 ? -a : a;
        if (!(m < 1.0)) return peakWithin_.back();
        const auto k = static_cast<std::size_t>(m / kStep); // exact: kStep is a power of two
        const double l = f(-m), r = f(m);
        return std::max({peakWithin_[k], l < 0.0 ? -l : l, r < 0.0 ? -r : r});
    }
    /// Steepest |slope| over |x| <= a (D-123): every table interval that meets [-a, a], a running
    /// maximum outwards from the origin. Beyond +-1 the curve is flat, so a >= 1 (or NaN) reads the
    /// whole table. Never below slopeAtOrigin().
    double maxSlopeWithin(double a) const noexcept {
        const double m = a < 0.0 ? -a : a;
        if (!(m < 1.0)) return slopeWithin_.back();
        return slopeWithin_[static_cast<std::size_t>(m / kStep)]; // exact: kStep is a power of two
    }

    double f(double x) const noexcept {
        if (x > -1.0 && x < 1.0) {
            const Node& n = node(x);
            const double t = x - nodeX(&n);
            return n.f + n.m * t;
        }
        return x <= -1.0 ? n_.front().f : n_.back().f;
    }
    double F(double x) const noexcept {
        if (x > -1.0 && x < 1.0) {
            const Node& n = node(x);
            const double t = x - nodeX(&n);
            return n.F + t * (n.f + 0.5 * n.m * t);
        }
        const Node& e = x <= -1.0 ? n_.front() : n_.back();
        const double t = x <= -1.0 ? x + 1.0 : x - 1.0;
        return e.F + e.f * t;
    }
    double F2(double x) const noexcept {
        if (x > -1.0 && x < 1.0) {
            const Node& n = node(x);
            const double t = x - nodeX(&n);
            return n.F2 + t * (n.F + t * (0.5 * n.f + n.m * t / 6.0));
        }
        const Node& e = x <= -1.0 ? n_.front() : n_.back();
        const double t = x <= -1.0 ? x + 1.0 : x - 1.0;
        return e.F2 + t * (e.F + 0.5 * e.f * t);
    }

private:
    struct Node {
        double f, F, F2, m; ///< value, antiderivatives at the node, slope to the next node
    };

    const Node& node(double x) const noexcept {
        auto i = static_cast<std::size_t>((x + 1.0) * (0.5 * static_cast<double>(kIntervals)));
        if (i >= kIntervals) i = kIntervals - 1;
        return n_[i];
    }
    double nodeX(const Node* n) const noexcept { return -1.0 + static_cast<double>(n - n_.data()) * kStep; }
    void integrate() noexcept;

    std::array<Node, kIntervals + 1> n_{};
    /// peakWithin_[k]: largest |f| over the nodes within k intervals of the origin.
    std::array<double, kIntervals / 2 + 1> peakWithin_{};
    /// slopeWithin_[k]: largest |slope| over the intervals k or fewer intervals from the origin
    /// (intervals mid - 1 - k to mid + k).
    std::array<double, kIntervals / 2> slopeWithin_{};
    double maxBreak_ = 0.0;
};

/// Owner of the drawn curve and its lock-free handoff to the audio thread.
class DrawnCurve {
public:
    static constexpr std::size_t kMinPoints = 2;
    static constexpr std::size_t kMaxPoints = 64;

    DrawnCurve(); ///< allocates the three tables; starts with the identity curve
    /// Detaches every DrawnShaperStage still attached (control side, audio stopped).
    ~DrawnCurve();
    DrawnCurve(const DrawnCurve&) = delete;
    DrawnCurve& operator=(const DrawnCurve&) = delete;

    static bool valid(std::span<const CurvePoint> pts) noexcept;

    /// Worker or message thread only (single producer). Validates, rebuilds the back table and
    /// publishes it. Returns false and keeps the current curve when the points are invalid.
    bool setPoints(std::span<const CurvePoint> pts) noexcept;

    /// Audio thread only (single consumer). Returns the newest published table; wait-free.
    /// `consumer` identifies the caller (DrawnShaperStage passes `this`); see the header comment.
    const CurveTable& acquire(const void* consumer = nullptr) noexcept KM_REALTIME {
        if (consumer && consumer_.load(std::memory_order_relaxed) != consumer) bindConsumer(consumer);
        if (shared_.load(std::memory_order_acquire) & kFresh)
            front_ = shared_.exchange(front_, std::memory_order_acq_rel) & kIndexMask;
        return tables_[front_];
    }

    /// Control side: forget `consumer` so another one may bind (DrawnShaperStage::setSource).
    void releaseConsumer(const void* consumer) noexcept {
        const void* expected = consumer;
        consumer_.compare_exchange_strong(expected, nullptr, std::memory_order_relaxed);
    }
    /// Number of acquire() calls from a second consumer (always 0 in a correct engine).
    std::uint64_t consumerConflicts() const noexcept { return conflicts_.load(std::memory_order_relaxed); }

    /// Number of tables built by setPoints() (diagnostics and tests).
    std::uint64_t rebuildCount() const noexcept { return rebuilds_.load(std::memory_order_relaxed); }

private:
    friend class DrawnShaperStage;
    void attach(DrawnShaperStage* stage) noexcept;
    void detach(DrawnShaperStage* stage) noexcept;

    void bindConsumer(const void* consumer) noexcept KM_REALTIME {
        const void* expected = nullptr;
        if (consumer_.compare_exchange_strong(expected, consumer, std::memory_order_relaxed) || expected == consumer)
            return;
        conflicts_.fetch_add(1, std::memory_order_relaxed);
        assert(false && "DrawnCurve has a single consumer: give each renderer its own DrawnCurve");
    }

    static constexpr std::uint32_t kFresh = 4u;
    static constexpr std::uint32_t kIndexMask = 3u;
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

    std::unique_ptr<CurveTable[]> tables_;
    std::atomic<std::uint32_t> shared_{2u}; ///< index of the middle table, plus kFresh when unread
    std::uint32_t back_ = 1u;               ///< producer-owned
    std::uint32_t front_ = 0u;              ///< consumer-owned
    std::atomic<std::uint64_t> rebuilds_{0};
    std::atomic<const void*> consumer_{nullptr};
    std::atomic<std::uint64_t> conflicts_{0};
    DrawnShaperStage* stages_ = nullptr; ///< attached stages (control side only), intrusive list
};

namespace shape {

/// Piecewise-linear LUT shaper over a CurveTable (identity when no table is set).
/// Drawn curves may be asymmetric, so the group always gets a DC blocker.
struct LutCurve {
    static constexpr bool kAsymmetric = true;
    /// Bound over every drawable curve (|y| <= 4): a full-range step inside one table interval.
    static constexpr double kSmallSignalGain = 8.0 / CurveTable::kStep;
    /// Type-level switch level (liveQualityFor, with the type's slope bound above): HardClip's 1, so
    /// any driven drawn curve reads LiveHq there. The member gives the level of the current table.
    static constexpr double kLiveHqSwitchLevel = 1.0;
    const CurveTable* table = nullptr;

    /// Slope at the origin of the current table (identity: 1).
    double smallSignalGain() const noexcept { return table ? table->slopeAtOrigin() : 1.0; }
    /// 8x switch level of the current table: min(+3 dB, slope at the origin), the level at which the
    /// argument reaches the corner at +-1 (D-089). Kinks inside the table are D-044's concern.
    double liveHqSwitchLevel() const noexcept { return std::min(kLiveHqGainThreshold, smallSignalGain()); }
    /// Argument rule (D-123): the live renderer runs 8x once |argument| can pass 1, the corner into
    /// the flat ends, whatever the slope at the origin (a dead zone or a flat-centred curve has
    /// slope 0 there, so the level rule above cannot see it). The identity has no corner.
    double argumentSwitchLevel() const noexcept {
        return table ? 1.0 : std::numeric_limits<double>::infinity();
    }
    /// Steepest slope over |x| <= a (identity: 1): the composite small-signal gain counts it instead
    /// of the slope at the origin, so a flat centre does not zero it (D-123).
    double maxSlopeWithin(double a) const noexcept { return table ? table->maxSlopeWithin(a) : 1.0; }

    double f(double x) const noexcept { return table ? table->f(x) : x; }
    double F(double x) const noexcept { return table ? table->F(x) : 0.5 * x * x; }
    /// Exact largest |f(x)| for |x| <= a over the current table (identity: |a|).
    double peak(double a) const noexcept { return table ? table->peak(a) : (a < 0.0 ? -a : a); }
    double F2(double x) const noexcept { return table ? table->F2(x) : x * x * x / 6.0; }
};

} // namespace shape

/// NonlinearStage stage running a drawn curve with LUT-integrated ADAA. At the start of every
/// process() call it acquires the newest table from its DrawnCurve and, when it changed, swaps it
/// into the ADAA state (ShaperStage::setShaper keeps the state consistent).
class DrawnShaperStage {
public:
    static constexpr bool kAsymmetric = true;

    DrawnShaperStage() = default;
    /// Detaches from its curve, if that curve is still alive (a curve that died first has already
    /// detached this stage, so nothing dangles; see the header comment).
    ~DrawnShaperStage() { setSource(nullptr); }
    DrawnShaperStage(const DrawnShaperStage&) = delete; // a copy would be a second consumer
    DrawnShaperStage& operator=(const DrawnShaperStage&) = delete;

    /// Control side, while audio is stopped (before prepare or between renders). The stage becomes
    /// the single consumer of `source` (and detaches from its previous source). nullptr detaches:
    /// the stage then runs the identity curve.
    void setSource(DrawnCurve* source) noexcept {
        if (source_ != source) {
            if (source_) source_->detach(this);
            if (source) source->attach(this);
            source_ = source;
        }
        current_ = nullptr;
        stage_.setShaper(shape::LutCurve{});
        refresh();
    }
    /// True while attached to a live curve.
    bool hasSource() const noexcept { return source_ != nullptr; }
    /// Order API forwarded to the inner ShaperStage (P1-DSP-013, D-129): order() is the order
    /// process() runs, the requested one capped by limitOrder(), which NonlinearStage::prepare()
    /// sets from the filter family (First on the live IIR, Second on the reference FIR). The cap
    /// takes the group's OrderCapKey, forwarded as given (StageOrderProtocol, PR #15).
    void setOrder(AdaaOrder order) noexcept { stage_.setOrder(order); }
    AdaaOrder order() const noexcept { return stage_.order(); }
    AdaaOrder requestedOrder() const noexcept { return stage_.requestedOrder(); }
    void limitOrder(const OrderCapKey& key, AdaaOrder highest) noexcept { stage_.limitOrder(key, highest); }
    void lockOrder(bool locked = true) noexcept { stage_.lockOrder(locked); }
    bool orderLocked() const noexcept { return stage_.orderLocked(); }
    bool presetsKeepOrder() const noexcept { return stage_.presetsKeepOrder(); }
    void setDrive(float drive) noexcept { stage_.setDrive(drive); }
    float nominalDrive() const noexcept { return stage_.nominalDrive(); }
    /// Slope at the origin of the current table, and that times the drive (D-089, D-122). The live
    /// renderer still runs groups with kinked drawn curves in LiveHq (D-044, maxSlopeBreak()).
    double shaperSlope() const noexcept { return stage_.shaperSlope(); }
    double smallSignalGain() const noexcept { return stage_.smallSignalGain(); }
    double liveHqSwitchLevel() const noexcept { return stage_.liveHqSwitchLevel(); }
    void setOutputGain(float gain) noexcept { stage_.setOutputGain(gain); }
    float outputGain() const noexcept { return stage_.outputGain(); }
    /// Output peak bound for inputs of peak `inputPeak` over the table the stage holds (the newest
    /// one it acquired; setSource() and every process() call refresh it), DC blocker included.
    double outputPeak(double inputPeak) const noexcept { return stage_.outputPeak(inputPeak); }
    double smallSignalGainAt(double drive) const noexcept { return stage_.smallSignalGainAt(drive); }
    double outputPeakAt(double inputPeak, double drive) const noexcept { return stage_.outputPeakAt(inputPeak, drive); }
    /// Composite gain and argument rule of the current table (D-123), forwarded.
    double compositeGain(double inputPeak) const noexcept { return stage_.compositeGain(inputPeak); }
    double compositeGainAt(double inputPeak, double drive) const noexcept {
        return stage_.compositeGainAt(inputPeak, drive);
    }
    bool argumentOver(double inputPeak) const noexcept { return stage_.argumentOver(inputPeak); }
    bool linearOver(double inputPeak) const noexcept { return stage_.linearOver(inputPeak); }
    bool linearOverAt(double inputPeak, double drive) const noexcept { return stage_.linearOverAt(inputPeak, drive); }
    double linearRange() const noexcept { return stage_.linearRange(); }
    bool argumentOverAt(double inputPeak, double drive) const noexcept { return stage_.argumentOverAt(inputPeak, drive); }
    int delayHalfSamples() const noexcept { return stage_.delayHalfSamples(); }
    /// Rate the stage runs at: prepares the DC blocker that follows the (asymmetric) curve.
    void prepare(double rate, int maxBlock) noexcept { stage_.prepare(rate, maxBlock); }

    void reset() noexcept {
        refresh();
        stage_.reset();
    }

    void process(float* data, std::size_t n) noexcept KM_REALTIME {
        refresh();
        stage_.process(data, n);
    }

private:
    void refresh() noexcept KM_REALTIME {
        if (!source_) return;
        const CurveTable* t = &source_->acquire(this);
        if (t != current_) {
            current_ = t;
            stage_.setShaper(shape::LutCurve{t});
        }
    }

    friend class DrawnCurve;
    /// Called by ~DrawnCurve: forget the dying curve and its tables.
    void sourceDestroyed() noexcept {
        source_ = nullptr;
        current_ = nullptr;
        nextAttached_ = nullptr;
        stage_.setShaper(shape::LutCurve{});
    }

    ShaperStage<shape::LutCurve> stage_;
    DrawnCurve* source_ = nullptr;
    const CurveTable* current_ = nullptr;
    DrawnShaperStage* nextAttached_ = nullptr; ///< DrawnCurve's intrusive list of attached stages
};

inline void DrawnCurve::attach(DrawnShaperStage* stage) noexcept {
    stage->nextAttached_ = stages_;
    stages_ = stage;
}

inline void DrawnCurve::detach(DrawnShaperStage* stage) noexcept {
    for (DrawnShaperStage** p = &stages_; *p; p = &(*p)->nextAttached_) {
        if (*p == stage) {
            *p = stage->nextAttached_;
            stage->nextAttached_ = nullptr;
            break;
        }
    }
    releaseConsumer(stage);
}

inline DrawnCurve::~DrawnCurve() {
    while (stages_) {
        DrawnShaperStage* s = stages_;
        stages_ = s->nextAttached_;
        s->sourceDestroyed();
    }
}

} // namespace km::dsp
