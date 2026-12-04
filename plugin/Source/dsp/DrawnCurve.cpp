#include "dsp/DrawnCurve.h"

#include "dsp/Envelope.h"

#include <algorithm>
#include <cmath>

namespace km::dsp {

void CurveTable::buildIdentity() noexcept {
    for (std::size_t i = 0; i <= kIntervals; ++i) n_[i].f = -1.0 + static_cast<double>(i) * kStep;
    integrate();
}

double CurveTable::snapX(float x) noexcept {
    return -1.0 + std::round((static_cast<double>(x) + 1.0) / kStep) * kStep;
}

void CurveTable::build(std::span<const CurvePoint> pts) noexcept {
    // Breakpoints snap to the node grid so every slope break of the drawn curve is a node of the
    // piecewise-linear table (otherwise the table would round each kink off by up to h * jump / 4).
    const double first = snapX(pts.front().x), last = snapX(pts.back().x);
    std::size_t j = 0; // segment index, advances monotonically with x
    for (std::size_t i = 0; i <= kIntervals; ++i) {
        const double x = -1.0 + static_cast<double>(i) * kStep;
        double y;
        if (x <= first) {
            y = pts.front().y;
        } else if (x >= last) {
            y = pts.back().y;
        } else {
            while (j + 1 < pts.size() && x > snapX(pts[j + 1].x)) ++j;
            const CurvePoint& a = pts[j];
            const CurvePoint& b = pts[j + 1];
            const double xa = snapX(a.x);
            const double w = snapX(b.x) - xa;
            y = w > 0.0 ? a.y + (static_cast<double>(b.y) - a.y) * Envelope::shape((x - xa) / w, a.tension) : b.y;
        }
        n_[i].f = y;
    }
    integrate();
}

void CurveTable::integrate() noexcept {
    // Exact integrals of the piecewise-linear function, accumulated from x = -1 (F = F2 = 0 there).
    const double h = kStep;
    double F = 0.0, F2 = 0.0;
    for (std::size_t i = 0; i < kIntervals; ++i) {
        Node& n = n_[i];
        n.m = (n_[i + 1].f - n.f) / h;
        n.F = F;
        n.F2 = F2;
        F2 += h * (F + h * (0.5 * n.f + n.m * h / 6.0));
        F += h * (n.f + 0.5 * n.m * h);
    }
    n_[kIntervals].m = 0.0; // flat continuation beyond +1
    // Running maximum of |f| over the nodes, outwards from the origin (CurveTable::peak()).
    constexpr std::size_t mid = kIntervals / 2;
    double run = 0.0;
    for (std::size_t k = 0; k <= mid; ++k) {
        run = std::max({run, std::abs(n_[mid - k].f), std::abs(n_[mid + k].f)});
        peakWithin_[k] = run;
    }
    // Running maximum of |slope| over the intervals, outwards from the origin (maxSlopeWithin()).
    double steep = 0.0;
    for (std::size_t k = 0; k < mid; ++k) {
        steep = std::max({steep, std::abs(n_[mid - 1 - k].m), std::abs(n_[mid + k].m)});
        slopeWithin_[k] = steep;
    }
    n_[kIntervals].F = F;
    n_[kIntervals].F2 = F2;
    // Largest slope break inside the drawn range (the joins to the flat extensions beyond +-1 are a
    // clipper knee, covered by the drive policy, D-018).
    double worst = 0.0;
    for (std::size_t i = 1; i < kIntervals; ++i) worst = std::max(worst, std::abs(n_[i].m - n_[i - 1].m));
    maxBreak_ = worst;
}

DrawnCurve::DrawnCurve() : tables_(std::make_unique<CurveTable[]>(3)) {}

bool DrawnCurve::valid(std::span<const CurvePoint> pts) noexcept {
    if (pts.size() < kMinPoints || pts.size() > kMaxPoints) return false;
    float prevX = -1.0f;
    for (const CurvePoint& p : pts) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.tension)) return false;
        if (p.x < -1.0f || p.x > 1.0f || p.x < prevX) return false;
        if (std::abs(p.y) > 4.0f) return false;
        prevX = p.x;
    }
    return true;
}

bool DrawnCurve::setPoints(std::span<const CurvePoint> pts) noexcept {
    if (!valid(pts)) return false;
    tables_[back_].build(pts);
    rebuilds_.fetch_add(1, std::memory_order_relaxed);
    back_ = shared_.exchange(back_ | kFresh, std::memory_order_acq_rel) & kIndexMask;
    return true;
}

} // namespace km::dsp
