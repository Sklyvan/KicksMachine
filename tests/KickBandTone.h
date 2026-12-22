#pragma once
// The coherent test tone of the kick-band aliasing sweeps (D-017), the settle run before the
// analysed frame and the per-tone worker threads (D-215). Shared by test_aliasing_kick_band.cpp
// and test_aliasing_multi_shaper_grid.cpp.
//
// Settle. A tone is rendered as `settle` samples followed by the analysed frame. Every group ran
// 32768 settle samples before D-215. A group whose stages are all ShaperStages with an odd shape,
// prepared with the reference FIR, holds only FIR half-bands and ADAA shapers: a finite memory
// (the FIR round trip plus two samples of ADAA, far under 4096 base-rate samples). renderTone()
// keeps the tone's phase at 0 at the frame start, so the frame's input samples do not depend on
// the settle either, and the output frame is the same to the bit for every settle at or above
// that memory. Such a group runs 4096 settle samples. Every other group keeps 32768: an
// asymmetric shaper (diode, drawn curve) is followed by a DC blocker and the live path uses IIR
// half-bands, both with an infinite memory.
//
// Threads. Every tone starts from reset(), so a tone's frame does not depend on the tones before
// it or on which copy of a prepared group rendered it. aliasedPerTone() renders the tones of one
// sweep on worker threads, each with its own copy of the group, and returns the readings in tone
// order; the caller checks them on its own thread (Catch2 is not touched on a worker).
//
// "multi-shaper grid: the analysed frame does not depend on the settle length (D-215)" compares
// the two settles, and a group against its copy, bit for bit.
#include "dsp/NonlinearStage.h"
#include "TestUtils.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <thread>
#include <type_traits>
#include <vector>

namespace km::test {

inline constexpr std::size_t kSettleFiniteMemory = 4096; ///< keeps the frame on a 4096 block boundary
inline constexpr std::size_t kSettleLong = 32768;        ///< every group before D-215

namespace detail {
template <typename S>
struct OddShaperStage : std::false_type {};
template <typename Fn>
struct OddShaperStage<km::dsp::ShaperStage<Fn>> : std::bool_constant<!km::dsp::ShaperStage<Fn>::kAsymmetric> {};
template <typename G>
struct OnlyOddShapers : std::false_type {};
template <typename... S>
struct OnlyOddShapers<km::dsp::NonlinearStage<S...>> : std::bool_constant<(OddShaperStage<S>::value && ...)> {};
} // namespace detail

/// True when every stage of the group type G is a ShaperStage with an odd shape (no DC blocker,
/// no other stage type). Anything else counts as a stage with memory.
template <typename G>
constexpr bool onlyOddShapers() noexcept {
    return detail::OnlyOddShapers<G>::value;
}

/// Settle samples before the analysed frame for the prepared group g (D-215).
template <typename G>
std::size_t settleFor(const G& g) noexcept {
    const bool finiteMemory = onlyOddShapers<G>() && g.oversampler().filter() == km::dsp::OversamplingFilter::ReferenceFir;
    return finiteMemory ? kSettleFiniteMemory : kSettleLong;
}

/// Renders a full-scale sine on analysis bin `bin` of a `frame`-sample frame through g after
/// reset(), in blocks of `block`: `settle` samples, then the analysed frame at x.data() + settle.
/// The tone is periodic in `frame` and its phase is 0 at the frame start whatever the settle.
/// With settle a multiple of `frame` this is the tone every sweep used before D-215.
/// g: anything with reset() and process(float*, std::size_t).
template <typename G>
void renderTone(G& g, std::size_t bin, std::size_t frame, std::size_t settle, std::size_t block, std::vector<float>& x) {
    x.resize(settle + frame);
    const std::size_t phase0 = (frame - settle % frame) % frame;
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                           static_cast<double>((i + phase0) % frame) / static_cast<double>(frame)));
    g.reset();
    for (std::size_t i = 0; i < x.size(); i += block) g.process(x.data() + i, std::min(block, x.size() - i));
}

/// The one worker pool of the sweeps and grids. Runs jobs 0 to n - 1, each exactly once, on worker
/// threads: every thread calls makeWorker() once (the state that thread alone owns) and passes the
/// job indices it draws to the result. Jobs write only their own slot; they must not touch Catch2.
/// "sweep worker pool: ..." (unit/test_worker_pool.cpp, [threads]) keeps it under TSan (D-320).
template <typename MakeWorker>
void onWorkersWithState(std::size_t n, MakeWorker makeWorker) {
    std::atomic<std::size_t> next{0};
    const std::size_t threads =
        std::min<std::size_t>(std::max(1u, std::min(std::thread::hardware_concurrency(), 16u)), n);
    std::vector<std::thread> pool;
    for (std::size_t t = 0; t < threads; ++t)
        pool.emplace_back([&] {
            auto work = makeWorker();
            for (std::size_t j; (j = next.fetch_add(1)) < n;) work(j);
        });
    for (auto& t : pool) t.join();
}

/// Runs fn(0) to fn(n - 1) on worker threads. fn is shared by the threads and must not touch Catch2.
template <typename Fn>
void onWorkers(std::size_t n, Fn fn) {
    onWorkersWithState(n, [&fn] { return [&fn](std::size_t j) { fn(j); }; });
}

/// Aliased energy in dBFS (aliasedEnergyDbfs, D-017) of every tone of `bins` through the prepared
/// g, in the order of `bins`: per tone `settle` samples, then the analysed `frame`.
/// A g that can be copied is only read: each worker thread renders its tones through its own
/// copy. A g that cannot be copied (a drawn-curve stage has one consumer) renders the tones one
/// after another on the calling thread, as every sweep did before D-215. No Catch2 inside.
template <typename G>
std::vector<double> aliasedPerTone(G& g, const std::vector<std::size_t>& bins, std::size_t frame, std::size_t settle,
                                   std::size_t block, double sr) {
    std::vector<double> dbfs(bins.size(), 0.0);
    if constexpr (std::is_copy_constructible_v<G>) {
        const G& prepared = g;
        onWorkersWithState(bins.size(), [&] {
            return [&, own = std::make_unique<G>(prepared), x = std::vector<float>{}](std::size_t j) mutable {
                renderTone(*own, bins[j], frame, settle, block, x);
                dbfs[j] = aliasedEnergyDbfs(x.data() + settle, frame, bins[j], sr);
            };
        });
    } else {
        std::vector<float> x;
        for (std::size_t j = 0; j < bins.size(); ++j) {
            renderTone(g, bins[j], frame, settle, block, x);
            dbfs[j] = aliasedEnergyDbfs(x.data() + settle, frame, bins[j], sr);
        }
    }
    return dbfs;
}

/// The same with the settle settleFor() picks for the prepared group g.
template <typename G>
std::vector<double> aliasedPerTone(G& g, const std::vector<std::size_t>& bins, std::size_t frame, std::size_t block,
                                   double sr) {
    return aliasedPerTone(g, bins, frame, settleFor(g), block, sr);
}

} // namespace km::test
