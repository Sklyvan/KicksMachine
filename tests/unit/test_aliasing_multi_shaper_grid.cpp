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
#include "dsp/DrawnCurve.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384;
constexpr std::size_t kSettle = 32768;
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
struct Curves {
    std::array<std::unique_ptr<DrawnCurve>, 4> c;
    DrawnCurve* at(int i) {
        auto& p = c[static_cast<std::size_t>(i)];
        if (!p) {
            p = std::make_unique<DrawnCurve>();
            const CurvePoint pts[] = {{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}};
            p->setPoints(pts);
        }
        return p.get();
    }
};

// ---- Stage specifications: a stage type and its shaper setup ----
#define KM_GRID_SPEC(NAME, FN, BODY)                                                                                   \
    struct NAME {                                                                                                      \
        using Stage = ShaperStage<FN>;                                                                                 \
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
#undef KM_GRID_SPEC
struct DR {
    using Stage = DrawnShaperStage;
    static void set(Stage& s, Curves& c, int i) { s.setSource(c.at(i)); }
};

/// One measured point.
struct Point {
    std::string family;
    float drive = 0.0f;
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
        std::vector<float> x(kSettle + kFrame);
        for (std::size_t bin : kickBandBins()) {
            for (std::size_t i = 0; i < x.size(); ++i)
                x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                                   static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
            g->reset();
            for (std::size_t i = 0; i < x.size(); i += kBlock) g->process(x.data() + i, std::min(kBlock, x.size() - i));
            const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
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
