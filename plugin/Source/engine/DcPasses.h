#pragma once
// DcPasses: step 4b of the reference renderer (D-265), the DC passes after the true-peak limiter,
// as a function of the limiter step so a test can drive every branch (review round 2 of PR #40,
// finding B: no legal render reaches the undo branch). ReferenceRenderer calls it with its real
// limiter; the bits and the cost are those of the loop it replaces.
//
// Only when the limiter reduced gain and the D-260 reading (dsp::WindowedDc) of the limited kick
// is at least kTarget: remove that reading with the window-shaped correction, run the limiter step
// again, and keep the pass only when it lowers the reading. A pass that does not is undone: the
// kick before it is restored bit for bit and the passes end. At most kMaxPasses.
// Offline only. Allocation: none when `kept` has capacity for n samples.

#include "dsp/WindowedDc.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace km::engine::dcpass {

inline constexpr int kMaxPasses = 3;
inline constexpr double kTarget = 2.5e-4; ///< 4 times under the P1-ENG-008 1e-3 rule

struct Result {
    std::size_t start = 0;    ///< where the delivered kick now starts in the buffer
    int passes = 0;           ///< passes kept
    double reductionDb = 0.0; ///< largest limiter reduction over the kept passes and the first one
};

/// w: the buffer; the limited kick is w[start, start + n), with the limiter's input continuing to
/// the buffer's end. limitFrom(s) resets the limiter, runs it in place over w[s, end) and returns
/// its maxGainReductionDb(); its output for w[s + i] lands at w[s + latency + i]. `kept` is the undo
/// copy (needs capacity n to stay allocation free).
template <class LimitFrom>
Result run(float* w, std::size_t start, std::size_t n, std::size_t latency, double sr, double endFadeSamples,
           double firstReductionDb, std::vector<float>& kept, LimitFrom&& limitFrom) {
    Result r{start, 0, firstReductionDb};
    if (!(firstReductionDb > 0.0)) return r;
    double dc = dsp::WindowedDc::read(w + r.start, n, sr);
    for (int pass = 0; pass < kMaxPasses && std::abs(dc) >= kTarget; ++pass) {
        kept.assign(w + r.start, w + r.start + n);
        dsp::WindowedDc::remove(w + r.start, n, sr, endFadeSamples, dc);
        const double reduction = limitFrom(r.start);
        const double next = dsp::WindowedDc::read(w + r.start + latency, n, sr);
        if (!(std::abs(next) < std::abs(dc))) { // not lowered: keep the kick before this pass
            std::copy(kept.begin(), kept.end(), w + r.start);
            break;
        }
        r.reductionDb = std::max(r.reductionDb, reduction);
        r.start += latency;
        dc = next;
        ++r.passes;
    }
    return r;
}

} // namespace km::engine::dcpass
