// D-190 grid: every layout NonlinearStage::checkLayout() accepts with several shapers outside
// their exactly linear range passes the -80 dBFS kick-band gate at the factor the policy picks,
// with at least 3 dB of margin (-83 dBFS), and every layout past the limits is rejected.
//
// Families (every shaper set to the sweep drive d unless a fixed drive is named):
//  - every ShaperStage shape (the 13 of Shapers.h and Waveshapers.h) and DrawnShaperStage, each
//    into a hard clip, into a tanh and into itself, plus parameter variants (diode asymmetry 1,
//    inflator curve -50 % and +50 %, wavefolder softness 0.25 and 1, waveshaper cubic, tanh and
//    hard-clip curves, bitcrusher 16 bit);
//  - the reverse order, a hard clip or a tanh into each shape;
//  - the overdrive pairs (slope 4 at the origin), the fixed second stages of the bench gate;
//  - clipper-interleaved three- and four-shaper families.
// For each family the last accepted float drive d* is found by bisection on checkLayout() (the
// layout check is monotone in d for every family here); the next float up must be rejected, or
// the family is accepted at every drive up to kTop. Measured points: d*, 0.75 d*, 0.5 d* and
// 0.25 d*, each prepared with qualitySettingsForStages(Reference): 48 kick-band tones (20 Hz to
// 5 kHz, D-017 coherent method, as test_aliasing_kick_band.cpp), every tone below -80 dBFS and
// the worst below -83 dBFS. A family rejected at every drive is checked for its reason only.
// Points are measured on worker threads (the shared Catch2 state is touched only on the calling
// thread, after the join), so the grid fits the CI time limits under the sanitizers too.
// D-215 (KickBandTone.h): a group of odd shapes at the reference FIR runs 4096 settle samples
// before the analysed frame (32768 before round 9). Such a group has a finite memory, so the
// frame is the same to the bit; "the analysed frame does not depend on the settle length" below
// proves it against the earlier length, for this file and for test_aliasing_kick_band.cpp. A
// group with a DC blocker (a diode or a drawn curve) keeps 32768.
//
// D-210 and D-211 (PR #7 round 9) add, below the families above:
//  - OWN LIMITS: every ordered pair of the monotone saturators (hard clip, tanh, cubic, overdrive,
//    atan, algebraic, diode 0.5 and 1, half-sine, inflator +50 and -50) with one drive PER STAGE,
//    each stage at its own limit: the first stage at the last drive some two-shaper layout still
//    accepts, then the second stage bisected with the first fixed. One float up on either stage
//    must be rejected. The equal-drive families above never put the second stage at its limit
//    behind a first stage that lowers the level (PR #7 round 8). Plus the same corners at
//    fractions of each stage's limit for the pairs that read worst in the scratch scans;
//  - the reverse order of every parameter variant;
//  - REJECTION PINS: a folder (sine fold, wavefolder at softness 0.25, 0.5, 1), a staircase
//    (bitcrusher at 2, 4, 8, 16 bit) or a drawn curve (the bench curve, a dead zone, the round-8
//    zigzags, triangle fold, fold and ramp staircase) next to any other shaper outside its linear
//    range, in both orders, over a ladder of independent drives, and the round-8 review's
//    accepted misses at their exact drives: every such layout is rejected. Alone, each of them is
//    accepted (the single-shaper policy).
// D-213 (round 9, found by the scratch scans before the push): two shapes with a CORNER (hard
// clip, waveshaper hard-clip curve, inflator below 100 % effect) both outside their linear range
// read up to -82.0 dBFS when the second one sits just past its corner ([hard clip at 3.25, hard
// clip at 1.035]), inside the gate but past the margin:
//  - REJECTION PINS for every ordered pair of corner shapes over the drive ladder, and for the
//    exact layouts the scans found;
//  - KNEES: the accepted pairs with the second stage a few percent past its knee (a hard clip
//    behind smooth and flat-topped first stages; a cubic, a half-sine or an inflator at 100 %
//    effect behind a hard clip), and with the first stage a few percent past its own.
#include "dsp/DcBlocker.h"
#include "dsp/DrawnCurve.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"
#include "KickBandTone.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384;
// The settle run before the analysed frame: km::test::settleFor() (KickBandTone.h, D-215).
using km::test::kSettleFiniteMemory;
using km::test::kSettleLong;
using km::test::onWorkers; // runs fn(0) to fn(n - 1) on worker threads; fn must not touch Catch2
constexpr std::size_t kBlock = 4096;
constexpr double kReferenceLimit = -80.0;
constexpr double kMarginLimit = -83.0; // D-190: 3 dB of margin under the gate
constexpr float kTop = 64.0f;          // the bisection's upper end (+36 dB)
constexpr float kBottom = 1.0e-3f;     // and lower end

std::vector<std::size_t> kickBandBins() {
    std::vector<std::size_t> bins;
    const double binHz = kSr / static_cast<double>(kFrame);
    for (int i = 0; i <= 47; ++i) {
        auto b = static_cast<std::size_t>(20.0 * std::pow(2.0, i / 6.0) / binHz);
        if (b % 2 == 0) --b;
        if (bins.empty() || bins.back() != b) bins.push_back(b);
    }
    return bins;
}

/// Drawn curves for the DrawnShaperStage families: one per stage (a DrawnCurve has a single
/// consumer). The bench gate's curve (BM_WorstCaseKick2s): asymmetric, flat end at +1.
/// Curve kinds beyond the bench curve (D-210 b): the curves of the PR #7 round-8 review, which
/// drawn next to another shaper read -31 to -69 dBFS while the D-190 rule accepted them, and two
/// monotone ones. All pass DrawnCurve::setPoints().
enum CurveKind : int {
    kBenchCurve = 0, ///< the bench gate's 3-point curve (asymmetric, curved segments)
    kZigzag1,        ///< 33 points, slope +-1, 32 slope reversals
    kZigzag3,        ///< the same at slope +-3
    kDeadZone,       ///< flat centre, slope 2 outside: monotone, two inner kinks
    kRampStaircase,  ///< 63 points, flat and slope-4 segments alternating: monotone, 61 kinks
    kTriangleFold,   ///< 13 points, slope +-3, 12 slope reversals
    kFold,           ///< 5 points, slopes -4, 2, 2, -4: not monotone
};
std::vector<CurvePoint> curvePoints(int kind) {
    std::vector<CurvePoint> p;
    switch (kind) {
    case kZigzag1:
        for (int i = 0; i <= 32; ++i)
            p.push_back({-1.0f + static_cast<float>(i) / 16.0f, (i % 2 ? 1.0f : -1.0f) / 32.0f, 0.0f});
        return p;
    case kZigzag3:
        for (int i = 0; i <= 32; ++i)
            p.push_back({-1.0f + static_cast<float>(i) / 16.0f, (i % 2 ? 3.0f : -3.0f) / 32.0f, 0.0f});
        return p;
    case kDeadZone: return {{-1.0f, -1.0f, 0.0f}, {-0.5f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f}};
    case kRampStaircase: {
        float y = -1.0f;
        for (int i = 0; i <= 62; ++i) {
            p.push_back({-1.0f + static_cast<float>(i) / 31.0f, y, 0.0f});
            if (i % 2 == 1) y += 4.0f / 31.0f;
        }
        return p;
    }
    case kTriangleFold:
        for (int i = 0; i <= 12; ++i) p.push_back({-1.0f + static_cast<float>(i) / 6.0f, i % 2 ? 0.25f : -0.25f, 0.0f});
        return p;
    case kFold:
        return {{-1.0f, 1.0f, 0.0f}, {-0.5f, -1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.5f, 1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}};
    default: return {{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}};
    }
}
struct Curves {
    std::array<std::unique_ptr<DrawnCurve>, 4> c;
    DrawnCurve* at(int i, int kind = kBenchCurve) {
        auto& p = c[static_cast<std::size_t>(i)];
        if (!p) {
            p = std::make_unique<DrawnCurve>();
            const std::vector<CurvePoint> pts = curvePoints(kind);
            valid = p->setPoints(pts) && valid;
        }
        return p.get();
    }
    bool valid = true; ///< every curve built so far passed setPoints()
};

// ---- Stage specifications: a stage type and its shaper setup ----
#define KM_GRID_SPEC(NAME, FN, BODY)                                                                                   \
    struct NAME {                                                                                                      \
        using Stage = ShaperStage<FN>;                                                                                 \
        static std::string id() { return #NAME; }                                                                      \
        static void set(Stage& s, Curves&, int) {                                                                      \
            FN f;                                                                                                      \
            BODY;                                                                                                      \
            s.setShaper(f);                                                                                            \
        }                                                                                                              \
    };
KM_GRID_SPEC(HC, shape::HardClip, (void)f)
KM_GRID_SPEC(TH, shape::Tanh, (void)f)
KM_GRID_SPEC(CU, shape::Cubic, (void)f)
KM_GRID_SPEC(SF, shape::SineFold, (void)f)
KM_GRID_SPEC(OD, shape::Overdrive, (void)f)
KM_GRID_SPEC(AT, shape::Atan, (void)f)
KM_GRID_SPEC(AL, shape::Algebraic, (void)f)
KM_GRID_SPEC(WSA, shape::Waveshaper, f.setCurve(shape::Waveshaper::Curve::Atan))
KM_GRID_SPEC(WSC, shape::Waveshaper, f.setCurve(shape::Waveshaper::Curve::Cubic))
KM_GRID_SPEC(WST, shape::Waveshaper, f.setCurve(shape::Waveshaper::Curve::Tanh))
KM_GRID_SPEC(WSH, shape::Waveshaper, f.setCurve(shape::Waveshaper::Curve::HardClip))
KM_GRID_SPEC(D5, shape::Diode, f.setAsymmetry(0.5))
KM_GRID_SPEC(D1, shape::Diode, f.setAsymmetry(1.0))
KM_GRID_SPEC(HS, shape::HalfSine, (void)f)
KM_GRID_SPEC(INF, shape::Inflator, (void)f)
KM_GRID_SPEC(INFP, shape::Inflator, f.setCurve(0.5))
KM_GRID_SPEC(INFM, shape::Inflator, f.setCurve(-0.5))
KM_GRID_SPEC(WF, shape::Wavefolder, (void)f)
KM_GRID_SPEC(WF1, shape::Wavefolder, f.setSoftness(1.0))
KM_GRID_SPEC(WF0, shape::Wavefolder, f.setSoftness(0.25))
KM_GRID_SPEC(BC, shape::Bitcrusher, f.setCharacter(0.0))
KM_GRID_SPEC(BC16, shape::Bitcrusher, f.setCharacter(1.0))
// D-210, D-211 (round 9): more parameter extremes. Depths under 8 bit are reachable through
// setBits() only (BLOCKERS P3-DSP-004).
KM_GRID_SPEC(INFPH, shape::Inflator, (f.setCurve(0.5), f.setEffect(0.5)))
KM_GRID_SPEC(INFMH, shape::Inflator, (f.setCurve(-0.5), f.setEffect(0.5)))
KM_GRID_SPEC(INFMQ, shape::Inflator, (f.setCurve(-0.5), f.setEffect(0.25)))
KM_GRID_SPEC(WSL, shape::Waveshaper, f.setCurve(shape::Waveshaper::Curve::Algebraic))
KM_GRID_SPEC(BC4, shape::Bitcrusher, f.setBits(4.0))
KM_GRID_SPEC(BC2, shape::Bitcrusher, f.setBits(2.0))
// D-213: the inflator at 0 % effect is a plain hard clip.
KM_GRID_SPEC(INF0, shape::Inflator, f.setEffect(0.0))
#undef KM_GRID_SPEC
struct DR {
    using Stage = DrawnShaperStage;
    static std::string id() { return "DR"; }
    static void set(Stage& s, Curves& c, int i) { s.setSource(c.at(i)); }
};
/// The other drawn curves of the rejection pins (Curves::at(i, kind)).
template <int Kind>
struct DRK {
    using Stage = DrawnShaperStage;
    static std::string id() {
        static constexpr const char* names[] = {"DR",          "DR zigzag 1",      "DR zigzag 3", "DR dead zone",
                                                "DR ramp staircase", "DR triangle fold", "DR fold"};
        return names[Kind];
    }
    static void set(Stage& s, Curves& c, int i) { s.setSource(c.at(i, Kind)); }
};

/// One measured point.
struct Point {
    std::string family;
    float drive = 0.0f;
    float drive2 = 0.0f; ///< the second stage's own drive (pair families, D-210 c)
    bool supported = false;
    GroupLayoutReason reason = GroupLayoutReason::Supported;
    int outside = 0;
    double maxArgument = 0.0;
    int policyFactor = 0;
    int preparedFactor = 0;
    bool referenceFir = false;
    double worstDb = -400.0;
    double worstHz = 0.0;
    int tonesOverGate = 0;
};

/// A family: name, drive of each stage (negative: the sweep drive) and two operations at a drive.
struct Family {
    std::string name;
    std::function<GroupLayoutCheck(float)> check;
    std::function<Point(float)> measure;
};

template <typename... Sp, typename G, std::size_t... I>
void setAll(G& g, float d, Curves& c, const std::array<float, sizeof...(Sp)>& fixed, std::index_sequence<I...>) {
    ((Sp::set(g.template stage<I>(), c, static_cast<int>(I)), g.template stage<I>().setDrive(fixed[I] < 0.0f ? d : fixed[I])),
     ...);
}

template <typename... Sp>
Family fam(std::string name, std::array<float, sizeof...(Sp)> fixed) {
    using G = NonlinearStage<typename Sp::Stage...>;
    auto build = [fixed](G& g, float d, Curves& c) { setAll<Sp...>(g, d, c, fixed, std::index_sequence_for<Sp...>{}); };
    Family f;
    f.name = name;
    f.check = [build](float d) {
        Curves c;
        auto g = std::make_unique<G>();
        build(*g, d, c);
        return g->checkLayout();
    };
    f.measure = [build, name](float d) {
        Curves c;
        auto g = std::make_unique<G>();
        build(*g, d, c);
        Point p;
        p.family = name;
        p.drive = d;
        const GroupLayoutCheck lc = g->checkLayout();
        p.supported = lc.supported();
        p.reason = lc.reason;
        p.outside = lc.shapersOutsideLinearRange;
        p.maxArgument = lc.maxArgument;
        const QualitySettings s = g->qualitySettingsForStages(RenderQuality::Reference);
        p.policyFactor = s.factor;
        g->prepare(kSr, static_cast<int>(kBlock), s);
        p.preparedFactor = g->oversampler().factor();
        p.referenceFir = g->oversampler().filter() == OversamplingFilter::ReferenceFir;
        const std::size_t settle = km::test::settleFor(*g);
        std::vector<float> x;
        for (std::size_t bin : kickBandBins()) {
            km::test::renderTone(*g, bin, kFrame, settle, kBlock, x);
            const double a = km::test::aliasedEnergyDbfs(x.data() + settle, kFrame, bin, kSr);
            if (!(a < kReferenceLimit)) ++p.tonesOverGate;
            if (a > p.worstDb) {
                p.worstDb = a;
                p.worstHz = static_cast<double>(bin) * kSr / static_cast<double>(kFrame);
            }
        }
        return p;
    };
    return f;
}
template <typename... Sp>
Family all(std::string name) {
    std::array<float, sizeof...(Sp)> f;
    f.fill(-1.0f);
    return fam<Sp...>(std::move(name), f);
}

/// Next float up or down for positive values (bit pattern order).
float stepUp(float v) { return std::nextafter(v, std::numeric_limits<float>::infinity()); }

/// Largest float drive in [kBottom, kTop] that checkLayout() accepts, by bisection on the float
/// bit patterns (monotone for positive floats). 0 when kBottom is rejected; kTop when kTop is
/// accepted.
float lastAccepted(const Family& f) {
    if (!f.check(kBottom).supported()) return 0.0f;
    if (f.check(kTop).supported()) return kTop;
    std::uint32_t lo = std::bit_cast<std::uint32_t>(kBottom), hi = std::bit_cast<std::uint32_t>(kTop);
    while (hi - lo > 1) {
        const std::uint32_t mid = lo + (hi - lo) / 2;
        if (f.check(std::bit_cast<float>(mid)).supported()) lo = mid;
        else hi = mid;
    }
    return std::bit_cast<float>(lo);
}

/// Runs the grid for `families`: bisects, measures the points on worker threads, then checks.
void runGrid(const char* title, const std::vector<Family>& families) {
    struct Job {
        std::size_t family;
        float drive;
    };
    std::vector<float> last(families.size());
    std::vector<Job> jobs;
    for (std::size_t i = 0; i < families.size(); ++i) {
        last[i] = lastAccepted(families[i]);
        // Rejected everywhere, or at most one shaper outside up to kTop (the single-shaper policy,
        // gated by test_aliasing_kick_band.cpp): nothing for this grid to measure.
        if (last[i] <= 0.0f || last[i] >= kTop) continue;
        for (float frac : {1.0f, 0.75f, 0.5f, 0.25f}) jobs.push_back({i, frac == 1.0f ? last[i] : last[i] * frac});
    }
    std::vector<Point> points(jobs.size());
    std::atomic<std::size_t> next{0};
    const unsigned n = std::max(1u, std::min(std::thread::hardware_concurrency(), 16u));
    {
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < n; ++t)
            pool.emplace_back([&] {
                for (std::size_t j; (j = next.fetch_add(1)) < jobs.size();)
                    points[j] = families[jobs[j].family].measure(jobs[j].drive);
            });
        for (auto& t : pool) t.join();
    }
    // Checks on this thread only.
    std::ostringstream summary;
    summary << title << " (D-190), family: last accepted drive d*, then per point drive (largest argument, outside, "
                        "factor) worst dBFS:";
    double worstAll = -400.0;
    std::string worstWhere;
    for (std::size_t i = 0; i < families.size(); ++i) {
        const Family& f = families[i];
        INFO(f.name << ": last accepted drive " << last[i]);
        if (last[i] <= 0.0f) {
            const GroupLayoutCheck lc = f.check(kBottom);
            CHECK(lc.reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
            CHECK(lc.shapersOutsideLinearRange > kMaxShapersOutsideLinearAbove16);
            summary << "\n  " << f.name << ": rejected at every drive (" << lc.shapersOutsideLinearRange << " outside)";
            continue;
        }
        if (last[i] >= kTop) {
            CHECK(f.check(kTop).shapersOutsideLinearRange <= kMaxShapersOutsideLinearAbove16);
            summary << "\n  " << f.name << ": at most one shaper outside up to drive " << kTop;
            continue;
        }
        summary << "\n  " << f.name << ": d* " << last[i];
        const GroupLayoutCheck up = f.check(stepUp(last[i]));
        CHECK_FALSE(up.supported());
        CHECK(up.reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    }
    for (const Point& p : points) {
        INFO(p.family << ", drive " << p.drive << ": largest argument " << p.maxArgument << ", " << p.outside
                      << " outside, factor " << p.policyFactor << ", worst " << p.worstDb << " dBFS at " << p.worstHz
                      << " Hz");
        CHECK(p.supported);
        CHECK(p.preparedFactor == p.policyFactor);
        CHECK(p.referenceFir);
        // D-190: no accepted group with two or more shapers outside their linear range runs 16x.
        if (p.outside > kMaxShapersOutsideLinearAbove16) CHECK(p.policyFactor == 8);
        CHECK(p.tonesOverGate == 0);
        // D-190 margin, for the multi-shaper rule; one shaper outside follows D-019 / D-121 (-80).
        if (p.outside > kMaxShapersOutsideLinearAbove16) CHECK(p.worstDb < kMarginLimit);
        if (p.outside > kMaxShapersOutsideLinearAbove16 && p.worstDb > worstAll) {
            worstAll = p.worstDb;
            worstWhere = p.family + " at drive " + std::to_string(p.drive);
        }
        summary << "\n    " << p.family << " " << p.drive << " (" << std::round(p.maxArgument * 100.0) / 100.0 << ", "
                << p.outside << ", " << p.policyFactor << "x) " << std::round(p.worstDb * 10.0) / 10.0;
    }
    summary << "\n  worst point with two or more outside: " << std::round(worstAll * 100.0) / 100.0 << " dBFS ("
            << worstWhere << ")";
    WARN(summary.str());
}

#define KM_TRIPLE(N, S)                                                                                                \
    all<S, HC>("[" N " d, hard clip d]"), all<S, TH>("[" N " d, tanh d]"), all<S, S>("[" N " d, " N " d]")
#define KM_REVERSE(N, S) all<HC, S>("[hard clip d, " N " d]"), all<TH, S>("[tanh d, " N " d]")

// ---- D-210, D-211 (PR #7 round 9): two stages, one drive per stage ----
// Family names use the specification names above: HC hard clip, TH tanh, CU cubic, SF sine fold,
// OD overdrive, AT atan, AL algebraic, WS* the waveshaper curves (A atan, C cubic, T tanh, H hard
// clip, L algebraic), D5 and D1 diode asymmetry 0.5 and 1, HS half-sine, INF inflator (P curve
// +50 %, M curve -50 %, a trailing H effect 0.5, Q effect 0.25), WF wavefolder (WF1 softness 1,
// WF0 softness 0.25), BC bitcrusher 8 bit (BC16, BC4, BC2: 16, 4 and 2 bit), DR the drawn curves.
template <typename... T>
struct TL {};

/// checkLayout() of the group [A at d0, B at d1].
template <typename A, typename B>
GroupLayoutCheck checkPair(float d0, float d1) {
    Curves c;
    auto g = std::make_unique<NonlinearStage<typename A::Stage, typename B::Stage>>();
    A::set(g->template stage<0>(), c, 0);
    B::set(g->template stage<1>(), c, 1);
    g->template stage<0>().setDrive(d0);
    g->template stage<1>().setDrive(d1);
    return g->checkLayout();
}
/// checkLayout() of [A at d] on its own (the single-shaper policy).
template <typename A>
GroupLayoutCheck checkAlone(float d) {
    Curves c;
    auto g = std::make_unique<NonlinearStage<typename A::Stage>>();
    A::set(g->template stage<0>(), c, 0);
    g->template stage<0>().setDrive(d);
    return g->checkLayout();
}

/// The peak leaving A at drive d for a full-scale input: the level that reaches a second stage.
template <typename A>
double levelBehind(float d) {
    Curves c;
    auto g = std::make_unique<NonlinearStage<typename A::Stage>>();
    A::set(g->template stage<0>(), c, 0);
    g->template stage<0>().setDrive(d);
    return g->template stage<0>().outputPeak(1.0);
}

/// A two-stage family with its own drive per stage.
struct PairFamily {
    std::string name;
    GroupLayoutCheck (*check)(float, float) = nullptr;
    double (*level)(float) = nullptr; ///< levelBehind() of the first stage (measured families)
    /// The same second stage behind a first stage whose output peak is exactly 1: a cubic at drive
    /// 2 (flat top at 1, no corner, argument 3; a hard clip would make a corner pair, D-213).
    GroupLayoutCheck (*behindFullScale)(float, float) = nullptr;
    std::function<Point(float, float)> measure; ///< empty for a rejection pin
};
template <bool Measured, typename A, typename B>
PairFamily pairOf() {
    PairFamily f;
    f.name = "[" + A::id() + ", " + B::id() + "]";
    f.check = &checkPair<A, B>;
    f.behindFullScale = &checkPair<CU, B>;
    if constexpr (Measured) {
        f.level = &levelBehind<A>;
        f.measure = [name = f.name](float d0, float d1) {
            Point p = fam<A, B>(name, {d0, d1}).measure(0.0f);
            p.drive = d0;
            p.drive2 = d1;
            return p;
        };
    }
    return f;
}
template <bool Measured, typename A, typename... B>
void addRow(std::vector<PairFamily>& v, TL<B...>) {
    (v.push_back(pairOf<Measured, A, B>()), ...);
}
/// Every ordered pair [A, B] of the two lists.
template <bool Measured, typename... A, typename Cols>
std::vector<PairFamily> matrix(TL<A...>, Cols cols) {
    std::vector<PairFamily> v;
    (addRow<Measured, A>(v, cols), ...);
    return v;
}
std::vector<PairFamily> operator+(std::vector<PairFamily> a, const std::vector<PairFamily>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

/// Largest float in [kBottom, kTop] for which `ok` holds, for a predicate that holds up to some
/// value and fails above it (bisection on the float bit patterns). 0 when it fails at kBottom,
/// kTop when it holds at kTop.
template <typename Pred>
float lastTrue(Pred ok) {
    if (!ok(kBottom)) return 0.0f;
    if (ok(kTop)) return kTop;
    std::uint32_t lo = std::bit_cast<std::uint32_t>(kBottom), hi = std::bit_cast<std::uint32_t>(kTop);
    while (hi - lo > 1) {
        const std::uint32_t mid = lo + (hi - lo) / 2;
        if (ok(std::bit_cast<float>(mid))) lo = mid;
        else hi = mid;
    }
    return std::bit_cast<float>(lo);
}

/// Each stage at its own limit (D-210 c). d0: the largest first-stage drive whose own argument is
/// still within the two-shaper limit (the second stage at kBottom adds nothing to the largest
/// argument). d1: with the first stage fixed there, the largest second-stage drive the layout
/// check accepts. d1BehindFullScale: the same search for [cubic at 2, B], where the level
/// reaching B is exactly 1.
struct OwnLimits {
    float d0 = 0.0f, d1 = 0.0f, d1BehindFullScale = 0.0f;
    bool found() const { return d0 > 0.0f && d0 < kTop && d1 > 0.0f && d1 < kTop; }
};
OwnLimits ownLimits(const PairFamily& f) {
    OwnLimits o;
    o.d0 = lastTrue([&](float d) { return f.check(d, kBottom).maxArgument <= kMultiShaperRejectAboveArgument; });
    if (o.d0 <= 0.0f || o.d0 >= kTop) return o;
    o.d1 = lastTrue([&](float d) { return f.check(o.d0, d).supported(); });
    o.d1BehindFullScale = lastTrue([&](float d) { return f.behindFullScale(2.0f, d).supported(); });
    return o;
}

/// A point of the own-limit grid as fractions of each stage's own limit.
struct Fraction {
    float f0, f1;
};

/// Checks measured points of pair families that the rule must accept with two shapers outside
/// their linear range: accepted at FIR 8x, every tone under -80 dBFS, the worst under -83 dBFS.
/// On the calling thread only.
void checkAcceptedPairs(const char* title, const std::vector<Point>& points) {
    std::ostringstream summary;
    summary << title << " (D-210), family at drives d0 and d1 (largest argument, outside, factor) worst dBFS:";
    double worstAll = -400.0;
    std::string worstWhere;
    for (const Point& p : points) {
        INFO(p.family << ", drives " << p.drive << " and " << p.drive2 << ": largest argument " << p.maxArgument << ", "
                      << p.outside << " outside, factor " << p.policyFactor << ", worst " << p.worstDb << " dBFS at "
                      << p.worstHz << " Hz");
        CHECK(p.supported);
        CHECK(p.outside == 2);
        CHECK(p.preparedFactor == p.policyFactor);
        CHECK(p.referenceFir);
        CHECK(p.policyFactor == 8);
        CHECK(p.tonesOverGate == 0);
        CHECK(p.worstDb < kMarginLimit);
        if (p.worstDb > worstAll) {
            worstAll = p.worstDb;
            worstWhere = p.family + " at drives " + std::to_string(p.drive) + " and " + std::to_string(p.drive2);
        }
        summary << "\n  " << p.family << " " << p.drive << ", " << p.drive2 << " ("
                << std::round(p.maxArgument * 100.0) / 100.0 << ", " << p.outside << ", " << p.policyFactor << "x) "
                << std::round(p.worstDb * 10.0) / 10.0;
    }
    summary << "\n  worst point: " << std::round(worstAll * 100.0) / 100.0 << " dBFS (" << worstWhere << "), "
            << points.size() << " points";
    WARN(summary.str());
}

/// The own-limit grid (D-210 c): for every family both limits are found, the corner is checked
/// (accepted with two shapers outside, one float up on either stage rejected) and the points
/// `fractions` (of each stage's limit; {1, 1} is the corner) are measured: every one accepted at
/// FIR 8x, every tone under -80 dBFS and the worst under -83 dBFS.
/// D-210 a: the second stage's limit behind any first stage is never above its limit behind a
/// first stage that leaves exactly full scale (a cubic at drive 2). An attenuating first stage earns
/// the second one nothing.
void runOwnLimits(const char* title, const std::vector<PairFamily>& families, const std::vector<Fraction>& fractions) {
    struct Job {
        std::size_t family;
        float d0, d1;
    };
    std::vector<OwnLimits> lim(families.size());
    std::vector<Job> jobs;
    for (std::size_t i = 0; i < families.size(); ++i) {
        lim[i] = ownLimits(families[i]);
        if (!lim[i].found()) continue; // a failure, reported below
        for (const Fraction& fr : fractions)
            jobs.push_back({i, fr.f0 == 1.0f ? lim[i].d0 : lim[i].d0 * fr.f0, fr.f1 == 1.0f ? lim[i].d1 : lim[i].d1 * fr.f1});
    }
    std::vector<Point> points(jobs.size());
    onWorkers(jobs.size(), [&](std::size_t j) { points[j] = families[jobs[j].family].measure(jobs[j].d0, jobs[j].d1); });
    // Checks on this thread only.
    for (std::size_t i = 0; i < families.size(); ++i) {
        const PairFamily& f = families[i];
        const OwnLimits& o = lim[i];
        INFO(f.name << ": own limits " << o.d0 << " and " << o.d1 << ", the second stage behind a full-scale cubic "
                    << o.d1BehindFullScale);
        CHECK(o.found());
        if (!o.found()) continue;
        const GroupLayoutCheck corner = f.check(o.d0, o.d1);
        CHECK(corner.supported());
        CHECK(corner.shapersOutsideLinearRange == 2);
        CHECK(corner.maxArgument <= kMultiShaperRejectAboveArgument);
        for (const GroupLayoutCheck& up : {f.check(stepUp(o.d0), o.d1), f.check(o.d0, stepUp(o.d1))}) {
            CHECK_FALSE(up.supported());
            CHECK(up.reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
        }
        CHECK(o.d1 <= o.d1BehindFullScale);
    }
    checkAcceptedPairs(title, points);
}

/// A knee point (D-213). t0: the first stage's drive, or 0 for its own limit (ownLimits().d0).
/// t1: the second stage's drive x the level reaching it, so 1.05 puts a hard clip, a cubic, a
/// half-sine or an inflator 5 % past the knee at its full-scale argument.
struct Knee {
    float t0, t1;
};

/// The knee grid (D-213): every point is accepted with two shapers outside their linear range and
/// reads under -83 dBFS, as the own-limit grid.
void runKnees(const char* title, const std::vector<PairFamily>& families, const std::vector<Knee>& knees) {
    struct Job {
        std::size_t family;
        float d0, d1;
    };
    std::vector<Job> jobs;
    for (std::size_t i = 0; i < families.size(); ++i) {
        const PairFamily& f = families[i];
        const float own =
            lastTrue([&](float d) { return f.check(d, kBottom).maxArgument <= kMultiShaperRejectAboveArgument; });
        INFO(f.name << ": the first stage's own limit " << own);
        CHECK(own > 0.0f);
        CHECK(own < kTop);
        if (!(own > 0.0f && own < kTop)) continue;
        for (const Knee& k : knees) {
            const float d0 = k.t0 > 0.0f ? k.t0 : own;
            jobs.push_back({i, d0, static_cast<float>(static_cast<double>(k.t1) / f.level(d0))});
        }
    }
    std::vector<Point> points(jobs.size());
    onWorkers(jobs.size(), [&](std::size_t j) { points[j] = families[jobs[j].family].measure(jobs[j].d0, jobs[j].d1); });
    checkAcceptedPairs(title, points);
}

/// The drive ladder of the rejection pins: every pair of these, one per stage. It holds the
/// round-8 review's drives and the limits of D-190.
constexpr float kLadder[] = {0.01f, 0.25f, 0.5f,   0.8125f, 1.0f,  1.5f,  2.0f,
                             3.25f, 3.714f, 4.334f, 6.5f,    16.0f, 52.0f, 64.0f};

/// Rejection pins (D-210 b, D-211, D-213): over the ladder, one drive per stage, every point of a family
/// with two shapers outside their linear range is rejected (SeveralNonlinearAboveLimit); with at
/// most one outside the single-shaper policy still accepts it. Layout checks only.
void runRejectionPins(const char* title, const std::vector<PairFamily>& families) {
    std::ostringstream summary;
    summary << title << " (D-211, D-213), ladder points with two shapers outside per family (all rejected):";
    int total = 0;
    for (const PairFamily& f : families) {
        int two = 0, acceptedTwo = 0, otherReason = 0, rejectedOne = 0;
        std::string firstAccepted = "none";
        for (float d0 : kLadder)
            for (float d1 : kLadder) {
                const GroupLayoutCheck lc = f.check(d0, d1);
                if (lc.shapersOutsideLinearRange >= 2) {
                    ++two;
                    if (lc.supported()) {
                        if (acceptedTwo++ == 0) firstAccepted = "drives " + std::to_string(d0) + " and " + std::to_string(d1);
                    } else if (lc.reason != GroupLayoutReason::SeveralNonlinearAboveLimit) {
                        ++otherReason;
                    }
                } else if (!lc.supported()) {
                    ++rejectedOne;
                }
            }
        INFO(f.name << ": " << two << " ladder points with two shapers outside, " << acceptedTwo
                    << " of them accepted (first: " << firstAccepted << ")");
        CHECK(two > 0); // the pin is not vacuous
        CHECK(acceptedTwo == 0);
        CHECK(otherReason == 0);
        CHECK(rejectedOne == 0);
        total += two;
        summary << "\n  " << f.name << ": " << two;
    }
    summary << "\n  " << families.size() << " families, " << total << " rejected points";
    WARN(summary.str());
}

/// Alone, a shaper keeps the single-shaper policy at every ladder drive (D-211).
template <typename... A>
void checkAloneAccepted(TL<A...>) {
    const auto one = [](const std::string& name, GroupLayoutCheck (*check)(float)) {
        for (float d : kLadder) {
            const GroupLayoutCheck lc = check(d);
            INFO(name << " alone at drive " << d);
            CHECK(lc.supported());
            CHECK(lc.shapersOutsideLinearRange <= kMaxShapersOutsideLinearAbove16);
        }
    };
    (one(A::id(), &checkAlone<A>), ...);
}

/// The monotone saturators of the own-limit matrix and the shapers the rejection pins cover.
using Saturators = TL<HC, TH, CU, OD, AT, AL, D5, D1, HS, INFP, INFM>;
using NonSaturators = TL<SF, WF, WF1, WF0, BC, BC16, BC4, BC2, DR, DRK<kZigzag1>, DRK<kZigzag3>, DRK<kDeadZone>,
                         DRK<kRampStaircase>, DRK<kTriangleFold>, DRK<kFold>>;

} // namespace

TEST_CASE("multi-shaper grid: every shape into a hard clip, a tanh and itself (D-190)", "[aliasing][sweep][kick-band]") {
    runGrid("pairs", {KM_TRIPLE("hard clip", HC), KM_TRIPLE("tanh", TH), KM_TRIPLE("cubic", CU),
                      KM_TRIPLE("sine fold", SF), KM_TRIPLE("overdrive", OD), KM_TRIPLE("atan", AT),
                      KM_TRIPLE("algebraic", AL), KM_TRIPLE("waveshaper atan", WSA), KM_TRIPLE("diode 0.5", D5),
                      KM_TRIPLE("half-sine", HS), KM_TRIPLE("inflator", INF), KM_TRIPLE("wavefolder", WF),
                      KM_TRIPLE("bitcrusher 8 bit", BC), KM_TRIPLE("drawn curve", DR)});
}

TEST_CASE("multi-shaper grid: parameter variants into a hard clip, a tanh and themselves (D-190)",
          "[aliasing][sweep][kick-band]") {
    runGrid("variants", {KM_TRIPLE("diode 1", D1), KM_TRIPLE("inflator +50", INFP), KM_TRIPLE("inflator -50", INFM),
                         KM_TRIPLE("wavefolder softness 1", WF1), KM_TRIPLE("wavefolder softness 0.25", WF0),
                         KM_TRIPLE("waveshaper cubic", WSC), KM_TRIPLE("waveshaper tanh", WST),
                         KM_TRIPLE("waveshaper hard clip", WSH), KM_TRIPLE("bitcrusher 16 bit", BC16),
                         all<BC, BC16>("[bitcrusher 8 bit d, bitcrusher 16 bit d]")});
}

TEST_CASE("multi-shaper grid: a hard clip or a tanh into every shape (D-190)", "[aliasing][sweep][kick-band]") {
    runGrid("reverse pairs", {KM_REVERSE("cubic", CU), KM_REVERSE("sine fold", SF), KM_REVERSE("overdrive", OD),
                              KM_REVERSE("atan", AT), KM_REVERSE("algebraic", AL), KM_REVERSE("waveshaper atan", WSA),
                              KM_REVERSE("diode 0.5", D5), KM_REVERSE("diode 1", D1), KM_REVERSE("half-sine", HS),
                              KM_REVERSE("inflator", INF), KM_REVERSE("inflator -50", INFM),
                              KM_REVERSE("wavefolder", WF), KM_REVERSE("bitcrusher 8 bit", BC),
                              KM_REVERSE("drawn curve", DR), all<HC, TH>("[hard clip d, tanh d]")});
}

TEST_CASE("multi-shaper grid: overdrive pairs and the bench gate's fixed second stages (D-190)",
          "[aliasing][sweep][kick-band]") {
    runGrid("overdrive and fixed stages",
            {all<TH, OD>("[tanh d, overdrive d]"), all<HC, OD>("[hard clip d, overdrive d]"),
             all<OD, D5>("[overdrive d, diode 0.5 d]"), fam<OD, HC>("[overdrive d, unity hard clip]", {-1.0f, 1.0f}),
             fam<OD, TH>("[overdrive d, unity tanh]", {-1.0f, 1.0f}),
             fam<D5, HC>("[diode 0.5 d, unity hard clip]", {-1.0f, 1.0f}),
             fam<D5, TH>("[diode 0.5 d, unity tanh]", {-1.0f, 1.0f}),
             fam<WSA, HC>("[waveshaper atan d, hard clip 2.0]", {-1.0f, 2.0f}),
             fam<D1, HC>("[diode 1 d, unity hard clip]", {-1.0f, 1.0f})});
}

TEST_CASE("multi-shaper grid: clipper-interleaved three- and four-shaper families (D-190)",
          "[aliasing][sweep][kick-band]") {
    runGrid("three and four shapers",
            {all<WSA, HC, HC>("[waveshaper atan d, hard clip d, hard clip d]"),
             all<INF, HC, TH>("[inflator d, hard clip d, tanh d]"), all<TH, TH, TH>("[tanh d] x3"),
             all<D5, TH, HC>("[diode 0.5 d, tanh d, hard clip d]"),
             all<WSA, HC, TH>("[waveshaper atan d, hard clip d, tanh d]"),
             all<OD, HC, TH>("[overdrive d, hard clip d, tanh d]"), all<SF, HC, TH>("[sine fold d, hard clip d, tanh d]"),
             all<HC, HC, HC>("[hard clip d] x3"), all<TH, HC, TH>("[tanh d, hard clip d, tanh d]"),
             all<DR, HC, TH>("[drawn curve d, hard clip d, tanh d]"), all<BC, HC, BC>("[bitcrusher d, hard clip d, bitcrusher d]"),
             all<WSA, HC, WSA, HC>("[waveshaper atan d, hard clip d, waveshaper atan d, hard clip d]"),
             all<TH, HC, TH, HC>("[tanh d, hard clip d, tanh d, hard clip d]"), all<HC, HC, HC, HC>("[hard clip d] x4"),
             all<TH, TH, TH, TH>("[tanh d] x4"), all<WSA, HC, TH, HC>("[waveshaper atan d, hard clip d, tanh d, hard clip d]"),
             all<OD, HC, OD, HC>("[overdrive d, hard clip d, overdrive d, hard clip d]"),
             all<D5, HC, D5, HC>("[diode 0.5 d, hard clip d, diode 0.5 d, hard clip d]")});
}

// ---- D-215: the settle length ----

/// Number of tones whose analysed frame differs in any bit between the short settle and the long
/// one every group had before round 9, for the prepared group g (odd shapes, reference FIR).
/// Every third tone of `bins` and the last one: a finite memory does not depend on the tone (the
/// worst reading of all 625 grid points was compared once, bit for bit, D-215). -1 when
/// settleFor() would not pick the short settle for g.
template <typename G>
int tonesDependingOnSettle(G& g, const std::vector<std::size_t>& bins) {
    static_assert(km::test::onlyOddShapers<G>(), "the proof is for groups of odd shapes");
    if (km::test::settleFor(g) != kSettleFiniteMemory) return -1;
    std::vector<float> now, before;
    int differing = 0;
    for (std::size_t k = 0; k < bins.size(); ++k) {
        if (k % 3 != 0 && k + 1 != bins.size()) continue;
        const std::size_t bin = bins[k];
        km::test::renderTone(g, bin, kFrame, kSettleFiniteMemory, kBlock, now);
        km::test::renderTone(g, bin, kFrame, kSettleLong, kBlock, before);
        if (std::memcmp(now.data() + kSettleFiniteMemory, before.data() + kSettleLong, kFrame * sizeof(float)) != 0)
            ++differing;
    }
    return differing;
}
/// The group [Sp...] at `drives`, prepared as the grid prepares it (the policy's reference
/// settings; a rejected layout gets the fail-safe 16x), over the kick-band tones.
template <typename... Sp>
int tonesDependingOnSettle(std::array<float, sizeof...(Sp)> drives) {
    using G = NonlinearStage<typename Sp::Stage...>;
    Curves c;
    auto g = std::make_unique<G>();
    setAll<Sp...>(*g, 0.0f, c, drives, std::index_sequence_for<Sp...>{});
    g->prepare(kSr, static_cast<int>(kBlock), g->qualitySettingsForStages(RenderQuality::Reference));
    return tonesDependingOnSettle(*g, kickBandBins());
}
/// One shaper prepared as the single-shaper sweeps of test_aliasing_kick_band.cpp prepare it:
/// the drive-only reference settings (FIR 16x above drive 16) when `shapeAware` is false, the
/// shape-aware ones (FIR 8x for the tanh family, D-121) otherwise; over the kick-band tones and
/// the 1 to 20 kHz tones of the D-121 ratchet.
template <typename Sp>
int singleDependingOnSettle(float drive, bool shapeAware) {
    using G = NonlinearStage<typename Sp::Stage>;
    Curves c;
    auto g = std::make_unique<G>();
    Sp::set(g->template stage<0>(), c, 0);
    g->template stage<0>().setDrive(drive);
    const double d = static_cast<double>(drive);
    if (shapeAware) g->prepare(kSr, static_cast<int>(kBlock), g->qualitySettingsFor(RenderQuality::Reference, d));
    else g->prepare(kSr, static_cast<int>(kBlock), RenderQuality::Reference, d);
    const int kick = tonesDependingOnSettle(*g, kickBandBins());
    const int wide = tonesDependingOnSettle(*g, km::test::sweepBins(kSr, kFrame));
    return kick < 0 || wide < 0 ? -1 : kick + wide;
}
/// Number of tones (every third kick-band tone and the last) whose reading from
/// km::test::aliasedPerTone(), which renders on worker threads through copies of g, differs in
/// any bit from the loop every sweep of test_aliasing_kick_band.cpp ran before D-215: the one
/// group g, tone after tone, on the calling thread. g is prepared; it renders the serial pass
/// first, so its copies start from a used group, as they do in a sweep.
template <typename G>
int tonesDependingOnWorkers(G& g) {
    static_assert(std::is_copy_constructible_v<G>, "a group that cannot be copied never leaves the calling thread");
    std::vector<std::size_t> bins;
    const std::vector<std::size_t> all = kickBandBins();
    for (std::size_t k = 0; k < all.size(); ++k)
        if (k % 3 == 0 || k + 1 == all.size()) bins.push_back(all[k]);
    const std::size_t settle = km::test::settleFor(g);
    std::vector<float> x;
    std::vector<double> serial(bins.size());
    for (std::size_t k = 0; k < bins.size(); ++k) {
        km::test::renderTone(g, bins[k], kFrame, settle, kBlock, x);
        serial[k] = km::test::aliasedEnergyDbfs(x.data() + settle, kFrame, bins[k], kSr);
    }
    const std::vector<double> workers = km::test::aliasedPerTone(g, bins, kFrame, kBlock, kSr);
    int differing = 0;
    for (std::size_t k = 0; k < bins.size(); ++k)
        if (std::memcmp(&serial[k], &workers[k], sizeof(double)) != 0) ++differing;
    return differing;
}

TEST_CASE("multi-shaper grid: the analysed frame does not depend on the settle length (D-215)",
          "[aliasing][sweep][kick-band]") {
    // A group with a diode, a drawn curve or any stage that is not a ShaperStage has (or may have)
    // an infinite memory and keeps the long settle; so does every group on the live IIR path.
    static_assert(!km::test::onlyOddShapers<NonlinearStage<D5::Stage, TH::Stage>>());
    static_assert(!km::test::onlyOddShapers<NonlinearStage<HC::Stage, D1::Stage>>());
    static_assert(!km::test::onlyOddShapers<NonlinearStage<DR::Stage>>());
    static_assert(!km::test::onlyOddShapers<NonlinearStage<TH::Stage, DRK<kZigzag3>::Stage>>());
    static_assert(!km::test::onlyOddShapers<NonlinearStage<TH::Stage, DcBlocker>>());
    static_assert(km::test::onlyOddShapers<NonlinearStage<TH::Stage, HC::Stage>>());
    {
        NonlinearStage<TH::Stage, HC::Stage> odd;
        odd.prepare(kSr, static_cast<int>(kBlock), RenderQuality::Reference, 4.0);
        CHECK(km::test::settleFor(odd) == kSettleFiniteMemory);
        odd.prepare(kSr, static_cast<int>(kBlock), RenderQuality::LiveHq, 4.0);
        CHECK(km::test::settleFor(odd) == kSettleLong);
        odd.prepare(kSr, static_cast<int>(kBlock), RenderQuality::Live, 4.0);
        CHECK(km::test::settleFor(odd) == kSettleLong);
        NonlinearStage<D5::Stage, HC::Stage> diode;
        diode.prepare(kSr, static_cast<int>(kBlock), RenderQuality::Reference, 4.0);
        CHECK(km::test::settleFor(diode) == kSettleLong);
    }
    // Every odd shape and both reference factors the grid prepares: saturator pairs at their
    // limits and at the worst knee, each remaining saturator, folders and staircases far above
    // the limit, three and four stages, and rejected layouts (fail-safe FIR 16x).
    const std::vector<std::pair<const char*, int (*)()>> cases = {
        {"[AT, HC] at 3.25 and 3.25", [] { return tonesDependingOnSettle<AT, HC>({3.25f, 3.25f}); }},
        {"[INFM, HC] at 2.5 and 1.035", [] { return tonesDependingOnSettle<INFM, HC>({2.5f, 1.035f}); }},
        {"[CU, HS] at 2 and 3.25", [] { return tonesDependingOnSettle<CU, HS>({2.0f, 3.25f}); }},
        {"[WST, WSA] at 3.25 and 3.25", [] { return tonesDependingOnSettle<WST, WSA>({3.25f, 3.25f}); }},
        {"[WSL, WSC] at 3.25 and 2", [] { return tonesDependingOnSettle<WSL, WSC>({3.25f, 2.0f}); }},
        {"[INFP, WSH] at 1.5 and 0.9", [] { return tonesDependingOnSettle<INFP, WSH>({1.5f, 0.9f}); }},
        {"[INF, INFMH] at 2 and 0.5", [] { return tonesDependingOnSettle<INF, INFMH>({2.0f, 0.5f}); }},
        {"[OD, AL] at 0.8 and 3.25", [] { return tonesDependingOnSettle<OD, AL>({0.8f, 3.25f}); }},
        {"[HC] at 16", [] { return tonesDependingOnSettle<HC>({16.0f}); }},
        {"[WF0] at 16", [] { return tonesDependingOnSettle<WF0>({16.0f}); }},
        {"[SF] at 8", [] { return tonesDependingOnSettle<SF>({8.0f}); }},
        {"[BC4] at 4", [] { return tonesDependingOnSettle<BC4>({4.0f}); }},
        {"[WF] at 3.25, [WF1] at 16", [] {
             return tonesDependingOnSettle<WF>({3.25f}) + tonesDependingOnSettle<WF1>({16.0f});
         }},
        {"[BC] at 16, [BC16] at 16, [BC2] at 2", [] {
             return tonesDependingOnSettle<BC>({16.0f}) + tonesDependingOnSettle<BC16>({16.0f}) +
                    tonesDependingOnSettle<BC2>({2.0f});
         }},
        {"[TH, HC, AT, HC] at 3, 0.2, 3 and 0.2", [] {
             return tonesDependingOnSettle<TH, HC, AT, HC>({3.0f, 0.2f, 3.0f, 0.2f});
         }},
        {"[TH, HC, TH] at 3, 0.25 and 3", [] { return tonesDependingOnSettle<TH, HC, TH>({3.0f, 0.25f, 3.0f}); }},
        {"[HC, HC] at 3.25 and 3.25, rejected", [] { return tonesDependingOnSettle<HC, HC>({3.25f, 3.25f}); }},
        {"[WF, BC] at 3.25 and 2, rejected", [] { return tonesDependingOnSettle<WF, BC>({3.25f, 2.0f}); }},
        {"[SF, WF0] at 3.25 and 3.25, rejected", [] { return tonesDependingOnSettle<SF, WF0>({3.25f, 3.25f}); }},
        {"[TH, TH, TH] at 3.25, rejected", [] { return tonesDependingOnSettle<TH, TH, TH>({3.25f, 3.25f, 3.25f}); }},
        // The single-shaper sweeps of test_aliasing_kick_band.cpp: drives up to +48 dB at the
        // drive-only reference settings (FIR 16x) and at the shape-aware ones (FIR 8x, D-121).
        {"[HC] at +48 dB, drive-only settings", [] { return singleDependingOnSettle<HC>(251.19f, false); }},
        {"[TH] at +36 dB, drive-only settings", [] { return singleDependingOnSettle<TH>(63.1f, false); }},
        {"[SF] at +24 dB, drive-only settings", [] { return singleDependingOnSettle<SF>(15.85f, false); }},
        {"[INFM] at +48 dB, drive-only settings", [] { return singleDependingOnSettle<INFM>(251.19f, false); }},
        {"[BC] at +12 dB, drive-only settings", [] { return singleDependingOnSettle<BC>(3.98f, false); }},
        {"[TH] at +48 dB, shape-aware settings", [] { return singleDependingOnSettle<TH>(251.19f, true); }},
        {"[WST] at 22.4, shape-aware settings", [] { return singleDependingOnSettle<WST>(22.4f, true); }},
    };
    std::vector<int> differing(cases.size(), -1);
    onWorkers(cases.size(), [&](std::size_t i) { differing[i] = cases[i].second(); });
    for (std::size_t i = 0; i < cases.size(); ++i) {
        INFO(cases[i].first << ": tones whose frame differs between a settle of " << kSettleFiniteMemory
                            << " and of " << kSettleLong << " samples (-1: settleFor() does not pick the short one)");
        CHECK(differing[i] == 0);
    }

    // The worker threads of the kick-band sweeps: readings through copies of a prepared group
    // equal the readings through the group itself, bit for bit. With a DC blocker (long settle),
    // on the live IIR path, on the reference FIR at 8x and 16x, and a staircase.
    static_assert(!std::is_copy_constructible_v<NonlinearStage<DR::Stage>>); // stays on the calling thread
    Curves c;
    {
        NonlinearStage<D5::Stage, HC::Stage> g;
        setAll<D5, HC>(g, 0.0f, c, {4.0f, 1.0f}, std::index_sequence_for<D5, HC>{});
        g.prepare(kSr, static_cast<int>(kBlock), g.qualitySettingsForStages(RenderQuality::Reference));
        CHECK(km::test::settleFor(g) == kSettleLong);
        CHECK(tonesDependingOnWorkers(g) == 0);
    }
    {
        NonlinearStage<TH::Stage, TH::Stage> g;
        setAll<TH, TH>(g, 0.0f, c, {3.25f, 3.25f}, std::index_sequence_for<TH, TH>{});
        g.prepare(kSr, static_cast<int>(kBlock), g.qualitySettingsForStages(RenderQuality::Reference));
        CHECK(km::test::settleFor(g) == kSettleFiniteMemory);
        CHECK(tonesDependingOnWorkers(g) == 0);
    }
    {
        NonlinearStage<HC::Stage> g;
        g.stage<0>().setDrive(63.1f);
        g.prepare(kSr, static_cast<int>(kBlock), RenderQuality::Live, 63.1);
        CHECK(g.oversampler().filter() == OversamplingFilter::LiveIir);
        CHECK(tonesDependingOnWorkers(g) == 0);
    }
    {
        NonlinearStage<BC::Stage> g;
        BC::set(g.stage<0>(), c, 0);
        g.stage<0>().setDrive(251.19f);
        g.prepare(kSr, static_cast<int>(kBlock), RenderQuality::Reference, 251.19);
        CHECK(g.oversampler().factor() == 16);
        CHECK(tonesDependingOnWorkers(g) == 0);
    }
}

// ---- D-210, D-211 (PR #7 round 9) ----

TEST_CASE("multi-shaper grid: the test curves are valid drawn curves (D-210)", "[aliasing][kick-band]") {
    for (int kind = kBenchCurve; kind <= kFold; ++kind) {
        INFO("curve kind " << kind);
        DrawnCurve c;
        const std::vector<CurvePoint> pts = curvePoints(kind);
        CHECK(c.setPoints(pts));
    }
}

TEST_CASE("multi-shaper grid: saturator pairs, each stage at its own limit, first half (D-210)",
          "[aliasing][sweep][kick-band]") {
    // [hard clip, hard clip] is a pair of corner shapes: a rejection pin below (D-213).
    runOwnLimits("own limits, first stage hard clip to algebraic",
                 matrix<true>(TL<HC>{}, TL<TH, CU, OD, AT, AL, D5, D1, HS, INFP, INFM>{}) +
                     matrix<true>(TL<TH, CU, OD, AT, AL>{}, Saturators{}),
                 {{1.0f, 1.0f}});
}

TEST_CASE("multi-shaper grid: saturator pairs, each stage at its own limit, second half (D-210)",
          "[aliasing][sweep][kick-band]") {
    runOwnLimits("own limits, first stage diode to inflator", matrix<true>(TL<D5, D1, HS, INFP, INFM>{}, Saturators{}),
                 {{1.0f, 1.0f}});
}

TEST_CASE("multi-shaper grid: saturator parameter variants in both orders at their own limits (D-210)",
          "[aliasing][sweep][kick-band]") {
    // The variants with a corner (the waveshaper's hard-clip curve, the inflator below 100 %
    // effect) pair with a tanh here; next to a hard clip they are rejection pins below (D-213).
    using Variants = TL<WSC, WST, WSH, WSL, INFPH, INFMH, INFMQ>;
    using Smooth = TL<WSC, WST, WSL>;
    runOwnLimits("variants, both orders",
                 matrix<true>(Variants{}, TL<TH>{}) + matrix<true>(TL<TH>{}, Variants{}) +
                     matrix<true>(Smooth{}, TL<HC>{}) + matrix<true>(TL<HC>{}, Smooth{}),
                 {{1.0f, 1.0f}});
}

TEST_CASE("multi-shaper grid: the worst saturator pairs at fractions of each stage's limit (D-210)",
          "[aliasing][sweep][kick-band]") {
    // The pairs that read worst in the scratch scans of round 9 (22 saturator setups squared at
    // arguments 1, 2, 2.75 and 3.25 per stage). The inflator is not monotone in its own argument:
    // behind a hard clip at 3.25 it reads worst near argument 2, which the 0.62 fraction covers.
    const std::vector<PairFamily> worst = {pairOf<true, AT, HC>(),    pairOf<true, AT, WSH>(), pairOf<true, AL, HC>(),
                                           pairOf<true, AT, INFMQ>(), pairOf<true, TH, HC>(),  pairOf<true, OD, HC>(),
                                           pairOf<true, INFM, HC>(),  pairOf<true, HC, INFM>()};
    runOwnLimits("fractions of the limits", worst, {{1.0f, 0.62f}, {0.85f, 1.0f}, {0.85f, 0.85f}});
}

TEST_CASE("multi-shaper grid: a folder, a staircase or a drawn curve next to a saturator is rejected (D-211)",
          "[aliasing][kick-band]") {
    using Partners = TL<HC, TH, OD, D5, INFM>;
    runRejectionPins("non-saturator and saturator, both orders",
                     matrix<false>(NonSaturators{}, Partners{}) + matrix<false>(Partners{}, NonSaturators{}));
}

TEST_CASE("multi-shaper grid: folders, staircases and drawn curves next to each other are rejected (D-211)",
          "[aliasing][kick-band]") {
    using Cross = TL<SF, WF0, BC, BC2, DR, DRK<kZigzag3>, DRK<kRampStaircase>>;
    runRejectionPins("non-saturator pairs",
                     matrix<false>(Cross{}, Cross{}) +
                         std::vector<PairFamily>{pairOf<false, WF, WF>(), pairOf<false, WF1, WF1>(),
                                                 pairOf<false, BC16, BC16>(), pairOf<false, BC4, BC4>(),
                                                 pairOf<false, BC, BC16>(), pairOf<false, BC16, BC>(),
                                                 pairOf<false, DRK<kZigzag1>, DRK<kZigzag1>>(),
                                                 pairOf<false, DRK<kDeadZone>, DRK<kDeadZone>>(),
                                                 pairOf<false, DRK<kTriangleFold>, DRK<kTriangleFold>>(),
                                                 pairOf<false, DRK<kFold>, DRK<kFold>>(),
                                                 pairOf<false, DRK<kTriangleFold>, WF0>(),
                                                 pairOf<false, WF0, DRK<kTriangleFold>>()});
}

TEST_CASE("multi-shaper grid: alone, a folder, a staircase or a drawn curve keeps the single-shaper policy (D-211)",
          "[aliasing][kick-band]") {
    checkAloneAccepted(NonSaturators{});
}

TEST_CASE("multi-shaper grid: the layouts the round-8 review found over the margin are rejected (D-210, D-211)",
          "[aliasing][kick-band]") {
    // Each of these was accepted by the D-190 rule (two outside, largest argument at or under 3.25,
    // FIR 8x). The readings are the review's, reproduced with the grid's method in round 9.
    struct Miss {
        const char* what;
        GroupLayoutCheck lc;
    };
    const Miss misses[] = {
        // The second stage at its own limit behind a first stage that lowers the level (D-210 a).
        {"[wavefolder softness 0.25 at 3.25, the same at 3.714]: -76.8 dBFS", checkPair<WF0, WF0>(3.25f, 3.714f)},
        {"[wavefolder softness 1 at 3.25, hard clip at 6.5]: -80.3 dBFS", checkPair<WF1, HC>(3.25f, 6.5f)},
        {"[wavefolder at 3.25, wavefolder at 4.334]: -83.9 dBFS", checkPair<WF, WF>(3.25f, 4.334f)},
        // Drawn curves: the slope bounds neither the folds nor the kinks (D-210 b).
        {"[zigzag slope 1 at 1.95, hard clip at 52]: -31.5 dBFS", checkPair<DRK<kZigzag1>, HC>(1.95f, 52.0f)},
        {"[zigzag slope 3 at 1.083, the same at 2.889]: -33.0 dBFS",
         checkPair<DRK<kZigzag3>, DRK<kZigzag3>>(1.083f, 2.889f)},
        {"[zigzag slope 1 at 3.25, tanh at 52]: -46.4 dBFS", checkPair<DRK<kZigzag1>, TH>(3.25f, 52.0f)},
        {"[triangle fold at 1.082, the same at 2.165]: -45.1 dBFS",
         checkPair<DRK<kTriangleFold>, DRK<kTriangleFold>>(1.082f, 2.165f)},
        {"[triangle fold at 1.082, wavefolder softness 0.25 at 6.65]: -53.9 dBFS",
         checkPair<DRK<kTriangleFold>, WF0>(1.082f, 6.65f)},
        {"[hard clip at 3.25, zigzag slope 3 at 0.867]: -65.8 dBFS", checkPair<HC, DRK<kZigzag3>>(3.25f, 0.867f)},
        {"[hard clip at 3.25, ramp staircase at 0.812]: -69.0 dBFS", checkPair<HC, DRK<kRampStaircase>>(3.25f, 0.812f)},
        {"[hard clip at 3.25, triangle fold at 0.866]: -69.0 dBFS", checkPair<HC, DRK<kTriangleFold>>(3.25f, 0.866f)},
        // The reverse order of the parameter variants (D-210 c).
        {"[hard clip at 3.25, wavefolder softness 0.25 at 3.25]: -82.3 dBFS", checkPair<HC, WF0>(3.25f, 3.25f)},
        {"[bitcrusher 8 bit at 3.25, wavefolder softness 0.25 at 3.25]: -82.3 dBFS", checkPair<BC, WF0>(3.25f, 3.25f)},
        {"[bitcrusher 16 bit at 3.25, wavefolder softness 0.25 at 3.25]: -82.3 dBFS", checkPair<BC16, WF0>(3.25f, 3.25f)},
    };
    for (const Miss& m : misses) {
        INFO(m.what);
        CHECK(m.lc.shapersOutsideLinearRange == 2);
        CHECK_FALSE(m.lc.supported());
        CHECK(m.lc.reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    }
}

// ---- D-213 (PR #7 round 9): at most one shape with a corner ----

TEST_CASE("multi-shaper grid: two shapes with a corner next to each other are rejected (D-213)",
          "[aliasing][kick-band]") {
    using Corners = TL<HC, WSH, INF0, INFPH, INFMH, INFMQ>;
    runRejectionPins("corner pairs", matrix<false>(Corners{}, Corners{}));
}

TEST_CASE("multi-shaper grid: the corner pairs the round-9 scans found over the margin are rejected (D-213)",
          "[aliasing][kick-band]") {
    // Each of these has two shapers outside their linear range, both monotone saturators at
    // second-order ADAA, and the largest argument at 3.25: the rule of D-210 to D-212 accepted
    // them. Readings: the round-9 scratch scans, the grid's method, FIR 8x.
    struct Miss {
        const char* what;
        GroupLayoutCheck lc;
    };
    const Miss misses[] = {
        {"[hard clip at 3.25, hard clip at 1.035]: -82.0 dBFS", checkPair<HC, HC>(3.25f, 1.035f)},
        {"[hard clip at 3.25, hard clip at 1.05]: -82.3 dBFS", checkPair<HC, HC>(3.25f, 1.05f)},
        {"[hard clip at 3.25, hard clip at 1.02]: -82.7 dBFS", checkPair<HC, HC>(3.25f, 1.02f)},
        {"[hard clip at 3.25, waveshaper hard clip at 1.05]: -82.3 dBFS", checkPair<HC, WSH>(3.25f, 1.05f)},
        {"[hard clip at 3.25, inflator at 0 % effect at 1.05]: -82.3 dBFS", checkPair<HC, INF0>(3.25f, 1.05f)},
        // Inside the margin, rejected with the class: a corner pair by its shape.
        {"[hard clip at 3.25, inflator -50 at 25 % effect at 1.05]: -84.5 dBFS", checkPair<HC, INFMQ>(3.25f, 1.05f)},
    };
    for (const Miss& m : misses) {
        INFO(m.what);
        CHECK(m.lc.shapersOutsideLinearRange == 2);
        CHECK_FALSE(m.lc.supported());
        CHECK(m.lc.reason == GroupLayoutReason::SeveralNonlinearAboveLimit);
    }
}

TEST_CASE("multi-shaper grid: a hard clip just past its corner behind a smooth or flat-topped stage (D-213)",
          "[aliasing][sweep][kick-band]") {
    // The first stage at its own limit, the hard clip (or the waveshaper's) 2, 3.5 and 7.5 % past the
    // level that reaches it: the band where two corner shapes read worst.
    runKnees("a hard clip past its corner",
             matrix<true>(TL<TH, AT, OD, D5, CU, HS, INFM>{}, TL<HC>{}) + std::vector<PairFamily>{pairOf<true, AL, WSH>()},
             {{0.0f, 1.02f}, {0.0f, 1.035f}, {0.0f, 1.075f}});
}

TEST_CASE("multi-shaper grid: a knee shape just past its knee behind a hard clip, and the reverse (D-213)",
          "[aliasing][sweep][kick-band]") {
    // A cubic, a half-sine and the inflator at 100 % effect meet their flat top with slope 0 (no
    // corner): 2, 3.5 and 7.5 % past the knee behind a hard clip at 3.25.
    runKnees("a knee shape past its knee behind a hard clip", matrix<true>(TL<HC>{}, TL<CU, HS, INFM, INFP>{}),
             {{0.0f, 1.02f}, {0.0f, 1.035f}, {0.0f, 1.075f}});
    // The first stage 5 % past its own corner or knee, the second stage at argument 3.25.
    runKnees("the first stage past its knee",
             {pairOf<true, HC, TH>(), pairOf<true, HC, AT>(), pairOf<true, CU, HC>(), pairOf<true, HS, HC>(),
              pairOf<true, CU, TH>()},
             {{1.05f, 3.25f}});
}
