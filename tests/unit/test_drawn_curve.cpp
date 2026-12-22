// P3-DSP-005: drawn waveshaper curve model. Curve points become a LUT with exact antiderivative
// tables (LUT-integrated ADAA, BRIEF 6.2), rebuilt off the audio thread and handed to the audio
// thread through a lock-free triple buffer: the audio thread only swaps an index.
#include "dsp/DrawnCurve.h"
#include "dsp/Envelope.h"
#include "dsp/NonlinearStage.h"
#include "AllocCounter.h"
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <limits>
#include <memory>
#include <numbers>
#include <thread>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {

const std::array<CurvePoint, 2> kIdentity{{{-1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}}};

/// Independent evaluation of a drawn curve: segments shaped with Envelope::shape, held flat outside.
double refCurve(const std::vector<CurvePoint>& p, double x) {
    if (x <= p.front().x) return p.front().y;
    if (x >= p.back().x) return p.back().y;
    for (std::size_t j = 0; j + 1 < p.size(); ++j) {
        if (x <= p[j + 1].x) {
            const double w = p[j + 1].x - p[j].x;
            if (w <= 0.0) return p[j + 1].y;
            return p[j].y + (p[j + 1].y - p[j].y) * Envelope::shape((x - p[j].x) / w, p[j].tension);
        }
    }
    return p.back().y;
}

double integrate(const CurveTable& t, double a, double b, bool second, int n = 20000) {
    const double h = (b - a) / n;
    double s = 0.0;
    for (int i = 0; i < n; ++i) s += second ? t.F(a + (i + 0.5) * h) : t.f(a + (i + 0.5) * h);
    return s * h;
}

} // namespace

TEST_CASE("identity drawn curve passes the signal within 1e-6", "[drawn-curve][p3]") {
    DrawnCurve curve;
    REQUIRE(curve.setPoints(kIdentity));
    const CurveTable& t = curve.acquire();
    double worstF = 0.0, worstAnti = 0.0;
    for (double x = -1.0; x <= 1.0; x += 0.000731) {
        worstF = std::max(worstF, std::abs(t.f(x) - x));
        worstAnti = std::max(worstAnti, std::abs((t.F(x) - t.F(0.0)) - 0.5 * x * x));
    }
    CHECK(worstF < 1e-6);
    CHECK(worstAnti < 1e-9);

    // Through a ShaperStage without ADAA the samples come back unchanged; with ADAA1 the output is
    // the exact interval mean (x[n] + x[n-1]) / 2, the same as for the analytic identity.
    DrawnShaperStage st;
    st.setSource(&curve);
    st.setOrder(AdaaOrder::None);
    st.reset();
    std::vector<float> x(4096), y(4096);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(0.97 * std::sin(0.0123 * static_cast<double>(i)));
    y = x;
    st.process(y.data(), y.size());
    double worst = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) worst = std::max(worst, static_cast<double>(std::abs(y[i] - x[i])));
    CHECK(worst < 1e-6);

    st.setOrder(AdaaOrder::First);
    st.reset();
    y = x;
    st.process(y.data(), y.size());
    worst = 0.0;
    for (std::size_t i = 1; i < x.size(); ++i)
        worst = std::max(worst, std::abs(static_cast<double>(y[i]) - 0.5 * (static_cast<double>(x[i]) + x[i - 1])));
    CHECK(worst < 1e-6);
}

TEST_CASE("drawn curve LUT follows the drawn points", "[drawn-curve][p3]") {
    // Points on the table grid (multiples of 2/4096): off-grid points snap to it (checked below).
    const std::vector<CurvePoint> pts{{-0.875f, -0.8f, 0.3f}, {-0.25f, -0.5f, -0.2f}, {0.0f, 0.05f, 0.5f},
                                      {0.375f, 0.7f, -0.4f}, {1.0f, 0.9f, 0.0f}};
    DrawnCurve curve;
    REQUIRE(curve.setPoints(pts));
    const CurveTable& t = curve.acquire();
    double worst = 0.0;
    for (double x = -3.0; x <= 3.0; x += 0.00057) worst = std::max(worst, std::abs(t.f(x) - refCurve(pts, x)));
    INFO("max |lut - curve| = " << worst);
    CHECK(worst < 1e-4);
    // Breakpoints are hit exactly enough and the ends hold flat beyond the drawn range.
    for (const auto& p : pts) CHECK(t.f(p.x) == Approx(p.y).margin(1e-4));
    CHECK(t.f(-5.0) == Approx(-0.8).margin(1e-9));
    CHECK(t.f(7.0) == Approx(0.9).margin(1e-9));

    // An off-grid breakpoint snaps to the nearest node: its value is exact there.
    const std::array<CurvePoint, 3> off{{{-1.0f, -1.0f, 0.0f}, {0.4001f, 0.9f, 0.0f}, {1.0f, 1.0f, 0.0f}}};
    REQUIRE(curve.setPoints(off));
    const CurveTable& t2 = curve.acquire();
    const double xs = CurveTable::snapX(0.4001f);
    CHECK(std::abs(xs - 0.4001) <= 0.5 * CurveTable::kStep);
    CHECK(t2.f(xs) == Approx(0.9).margin(1e-12));
}

TEST_CASE("drawn curve antiderivative tables are exact integrals", "[drawn-curve][p3][adaa]") {
    const std::vector<CurvePoint> pts{{-1.0f, -0.6f, 0.8f}, {0.0f, 0.1f, -0.8f}, {1.0f, 1.0f, 0.0f}};
    DrawnCurve curve;
    REQUIRE(curve.setPoints(pts));
    const CurveTable& t = curve.acquire();
    double worstF = 0.0, worstF2 = 0.0;
    for (double a = -2.5; a < 2.5; a += 0.0731) {
        const double b = a + 0.0731;
        worstF = std::max(worstF, std::abs((t.F(b) - t.F(a)) - integrate(t, a, b, false)));
        worstF2 = std::max(worstF2, std::abs((t.F2(b) - t.F2(a)) - integrate(t, a, b, true)));
    }
    INFO("F error " << worstF << ", F2 error " << worstF2);
    CHECK(worstF < 1e-9);
    CHECK(worstF2 < 1e-9);
    // Continuity at the table ends and at interior nodes.
    for (double x0 : {-1.0, -0.5, 0.0, 0.25, 1.0}) {
        CHECK(std::abs(t.F(x0 + 1e-12) - t.F(x0 - 1e-12)) < 1e-10);
        CHECK(std::abs(t.F2(x0 + 1e-12) - t.F2(x0 - 1e-12)) < 1e-10);
    }
}

TEST_CASE("drawn curve rejects invalid point sets and keeps the previous curve", "[drawn-curve][p3]") {
    DrawnCurve curve;
    REQUIRE(curve.setPoints(kIdentity));
    const std::array<CurvePoint, 1> one{{{0.0f, 0.0f, 0.0f}}};
    const std::array<CurvePoint, 3> unsorted{{{-1.0f, 0.0f, 0.0f}, {0.5f, 0.2f, 0.0f}, {0.2f, 0.3f, 0.0f}}};
    const std::array<CurvePoint, 2> outside{{{-1.5f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f}}};
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const std::array<CurvePoint, 2> notFinite{{{-1.0f, nan, 0.0f}, {1.0f, 1.0f, 0.0f}}};
    std::vector<CurvePoint> tooMany(DrawnCurve::kMaxPoints + 1);
    for (std::size_t i = 0; i < tooMany.size(); ++i) {
        const float x = -1.0f + 2.0f * static_cast<float>(i) / static_cast<float>(tooMany.size() - 1);
        tooMany[i] = {x, x, 0.0f};
    }
    CHECK_FALSE(curve.setPoints(one));
    CHECK_FALSE(curve.setPoints(unsorted));
    CHECK_FALSE(curve.setPoints(outside));
    CHECK_FALSE(curve.setPoints(notFinite));
    CHECK_FALSE(curve.setPoints(tooMany));
    CHECK(curve.acquire().f(0.5) == Approx(0.5).margin(1e-9));
}

TEST_CASE("drawn curve rebuild runs on the worker thread; the audio thread only swaps", "[drawn-curve][p3][rt][threads]") {
    // A worker publishes 300 curves y = c x (c = 0.1 .. 1). The audio thread processes blocks through
    // a DrawnShaperStage and inspects every table it acquires: each one must be internally
    // consistent (never torn by a concurrent rebuild), versions must only move forward, and the
    // audio thread must not allocate.
    DrawnCurve curve;
    auto scale = [](int k) { return 0.1 + 0.9 * k / 299.0; };
    auto pointsFor = [&](int k) {
        const auto c = static_cast<float>(scale(k));
        return std::array<CurvePoint, 3>{{{-1.0f, -c, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, c, 0.0f}}};
    };
    REQUIRE(curve.setPoints(pointsFor(0)));
    const auto rebuildsBefore = curve.rebuildCount();

    NonlinearStage<DrawnShaperStage> chain;
    chain.stage<0>().setSource(&curve);
    chain.prepare(48000.0, 64, RenderQuality::Live);
    std::vector<float> buf(64);

    std::atomic<bool> done{false};
    std::thread worker([&] {
        for (int k = 1; k < 300; ++k) {
            (void)curve.setPoints(pointsFor(k));
            std::this_thread::yield();
        }
        done.store(true);
    });

    long torn = 0, backwards = 0, blocks = 0;
    double lastScale = 0.0;
    const long allocsBefore = km::test::audioThreadAllocations();
    {
        km::test::AudioThreadScope audio;
        auto inspect = [&]() noexcept KM_REALTIME {
            const CurveTable& t = curve.acquire();
            const double c = t.f(1.0);
            if (std::abs(t.f(0.5) - 0.5 * c) > 1e-9 || std::abs(t.f(-0.25) + 0.25 * c) > 1e-9 ||
                std::abs(t.f(-1.0) + c) > 1e-9)
                ++torn;
            if (c < lastScale - 1e-12) ++backwards;
            lastScale = c;
        };
        // The audio side is a real-time function: in the RTSan build (KM_REALTIME is
        // [[clang::nonblocking]]) any allocation, lock or blocking call on this path aborts the test,
        // while the worker rebuilds tables concurrently.
        auto audioLoop = [&]() noexcept KM_REALTIME {
            while (!done.load()) {
                for (std::size_t i = 0; i < buf.size(); ++i)
                    buf[i] = 0.5f * std::sin(0.05f * static_cast<float>(blocks * 64 + static_cast<long>(i)));
                chain.process(buf.data(), buf.size());
                inspect();
                ++blocks;
            }
            chain.process(buf.data(), buf.size());
            inspect();
        };
        audioLoop();
    }
    const long audioAllocs = km::test::audioThreadAllocations() - allocsBefore;
    worker.join();

    CHECK(torn == 0);
    CHECK(backwards == 0);
    CHECK(blocks > 0);
    CHECK(curve.rebuildCount() - rebuildsBefore == 299); // every rebuild happened in setPoints (worker)
    CHECK(lastScale == Approx(1.0).margin(1e-6));       // the audio thread ends on the newest curve
    CHECK(km::test::allFinite(buf));
    if (!km::test::allocCounterActive())
        SKIP("allocation counter compiled out (sanitizer build: ASan, TSan or RTSan intercept allocation); RTSan covers this path");
    CHECK(audioAllocs == 0);
}

TEST_CASE("drawn curve has a single consumer: a second stage on the same curve is detected", "[drawn-curve][p3][rt]") {
#if !defined(NDEBUG)
    SKIP("a second consumer asserts in debug builds; this test checks the release-build counter");
#else
    DrawnCurve curve, other;
    std::vector<float> buf(64, 0.25f);
    NonlinearStage<DrawnShaperStage> a, b;
    a.stage<0>().setSource(&curve);
    a.prepare(48000.0, 64, RenderQuality::Live);
    a.process(buf.data(), buf.size());
    a.process(buf.data(), buf.size());
    (void)curve.acquire(); // unchecked call (no consumer): tests and single-threaded tools
    CHECK(curve.consumerConflicts() == 0);

    b.stage<0>().setSource(&curve); // a second consumer of the same curve
    b.prepare(48000.0, 64, RenderQuality::Live);
    b.process(buf.data(), buf.size());
    CHECK(curve.consumerConflicts() >= 1);

    // Handing the curve over: the first stage moves to another source and releases this one.
    const auto conflicts = curve.consumerConflicts();
    a.stage<0>().setSource(&other);
    b.stage<0>().setSource(&curve);
    b.process(buf.data(), buf.size());
    a.process(buf.data(), buf.size());
    CHECK(curve.consumerConflicts() == conflicts);
    CHECK(other.consumerConflicts() == 0);

    // A destroyed stage releases its curve: sequential stages on one curve are fine.
    DrawnCurve seq;
    for (int i = 0; i < 3; ++i) {
        NonlinearStage<DrawnShaperStage> s;
        s.stage<0>().setSource(&seq);
        s.prepare(48000.0, 64, RenderQuality::Live);
        s.process(buf.data(), buf.size());
    }
    CHECK(seq.consumerConflicts() == 0);
#endif
}

TEST_CASE("a drawn curve destroyed before its stage detaches the stage (no dangling source)", "[drawn-curve][p3][rt]") {
    // PR #7 review round 2: ~DrawnShaperStage used to call source_->releaseConsumer(this) on a curve
    // that might already be gone. The curve now tracks the stages attached to it and detaches them
    // when it dies; the stage falls back to the identity curve. ASan and UBSan jobs run this test.
    std::vector<float> buf(64);
    const auto fill = [&] {
        for (std::size_t i = 0; i < buf.size(); ++i) buf[i] = 0.5f * static_cast<float>(std::sin(0.1 * static_cast<double>(i)));
    };
    const std::array<CurvePoint, 2> half{{{-1.0f, -0.5f, 0.0f}, {1.0f, 0.5f, 0.0f}}};
    {
        auto stage = std::make_unique<NonlinearStage<DrawnShaperStage>>();
        {
            DrawnCurve curve;
            REQUIRE(curve.setPoints(half));
            stage->stage<0>().setSource(&curve);
            CHECK(stage->stage<0>().hasSource());
            stage->prepare(48000.0, 64, RenderQuality::Live);
            fill();
            stage->process(buf.data(), buf.size());
        } // the curve dies first
        CHECK_FALSE(stage->stage<0>().hasSource());
        fill();
        stage->process(buf.data(), buf.size()); // no access to the dead curve
        CHECK(km::test::allFinite(buf));
        stage->reset();
        stage.reset(); // ~DrawnShaperStage must not touch the dead curve either
    }
    {
        // Moving a stage to another curve detaches it from the first: destroying the first curve
        // later leaves the stage on the second one.
        DrawnCurve keep;
        NonlinearStage<DrawnShaperStage> stage;
        {
            DrawnCurve gone;
            stage.stage<0>().setSource(&gone);
            stage.stage<0>().setSource(&keep);
        }
        CHECK(stage.stage<0>().hasSource());
        stage.prepare(48000.0, 64, RenderQuality::Live);
        fill();
        stage.process(buf.data(), buf.size());
        CHECK(km::test::allFinite(buf));
        CHECK(keep.consumerConflicts() == 0);
    }
    {
        // setSource(nullptr) detaches too; the curve can then die without touching the stage.
        NonlinearStage<DrawnShaperStage> stage;
        auto curve = std::make_unique<DrawnCurve>();
        stage.stage<0>().setSource(curve.get());
        stage.stage<0>().setSource(nullptr);
        curve.reset();
        CHECK_FALSE(stage.stage<0>().hasSource());
    }
}

TEST_CASE("drawn curve source swap keeps ADAA consistent and output finite", "[drawn-curve][p3][adaa]") {
    DrawnCurve a, b;
    const std::array<CurvePoint, 3> soft{{{-1.0f, -0.8f, 0.4f}, {0.0f, 0.0f, -0.4f}, {1.0f, 0.8f, 0.0f}}};
    REQUIRE(a.setPoints(kIdentity));
    REQUIRE(b.setPoints(soft));
    NonlinearStage<DrawnShaperStage> chain;
    chain.stage<0>().setSource(&a);
    chain.stage<0>().setDrive(3.0f);
    for (auto q : {RenderQuality::Live, RenderQuality::Reference}) {
        chain.prepare(48000.0, 128, q);
        std::vector<float> x(48000);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * 50.0 * static_cast<double>(i) / 48000.0));
        for (std::size_t i = 0; i < x.size(); i += 128) {
            if (i == 24000) (void)a.setPoints(soft); // curve change mid-stream
            chain.process(x.data() + i, 128);
        }
        CHECK(km::test::allFinite(x));
        CHECK(km::test::peakAbs(x) < 1.3f);
        CHECK(std::abs(km::test::mean(x, 24000)) < 1e-3); // DC blocker after the (possibly asymmetric) curve
    }
}

TEST_CASE("a drawn stage locked at AdaaOrder::Second runs ADAA1 live and ADAA2 again for the reference", "[drawn-curve][p3][adaa-lock]") {
    // P1-DSP-013 AT2 (main ac4a260) for the drawn stage: the live IIR caps it at First, locked or
    // not, and limitOrder() keeps the requested order, so a stage locked at Second runs Second
    // again once its group is prepared for the reference (D-129).
    DrawnCurve c;
    const std::array<CurvePoint, 3> soft{{{-1.0f, -0.8f, 0.4f}, {0.0f, 0.0f, -0.4f}, {1.0f, 0.8f, 0.0f}}};
    REQUIRE(c.setPoints(soft));
    NonlinearStage<DrawnShaperStage> group;
    auto& s = group.stage<0>();
    s.setSource(&c);
    s.setDrive(3.0f);
    s.setOrder(AdaaOrder::Second);
    s.lockOrder();
    for (auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
        group.prepare(48000.0, 64, q);
        CHECK(s.order() == AdaaOrder::First);
        CHECK(s.orderLocked());
    }
    group.prepare(48000.0, 64, RenderQuality::Reference);
    CHECK(s.order() == AdaaOrder::Second);
    // The four-argument form with the live IIR, then the reference FIR.
    group.prepare(48000.0, 64, 8, OversamplingFilter::LiveIir);
    CHECK(s.order() == AdaaOrder::First);
    group.prepare(48000.0, 64, 8, OversamplingFilter::ReferenceFir);
    CHECK(s.order() == AdaaOrder::Second);
    // The cap only lowers, and keeps the request, reached through prepare(): only NonlinearStage
    // can make the OrderCapKey limitOrder() takes (PR #15). Under the live IIR the stage runs First
    // and still reports the Second it asked for; a request of None stays None under the reference
    // cap; the request of Second runs Second again under the reference FIR.
    group.prepare(48000.0, 64, RenderQuality::Live);
    CHECK(s.order() == AdaaOrder::First);
    CHECK(s.requestedOrder() == AdaaOrder::Second);
    s.setOrder(AdaaOrder::None);
    group.prepare(48000.0, 64, RenderQuality::Reference);
    CHECK(s.order() == AdaaOrder::None);
    s.setOrder(AdaaOrder::Second);
    group.prepare(48000.0, 64, RenderQuality::Reference);
    CHECK(s.order() == AdaaOrder::Second);
}
