#pragma once
// Per-thread CPU time for per-block measurements (BRIEF 9b: thread time, p99 per block, never the
// mean). Windows: QueryThreadCycleTime, converted to microseconds with a cycle rate calibrated once
// against QueryPerformanceCounter on a busy spin. Elsewhere: CLOCK_THREAD_CPUTIME_ID.
// Bench-only helper; not used on the audio thread.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <time.h>
#endif

namespace km::bench {

#if defined(_WIN32)
inline std::uint64_t threadTicks() noexcept {
    ULONG64 c = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    return static_cast<std::uint64_t>(c);
}

/// Thread cycles per microsecond. The thread cycle counter runs at the invariant TSC rate on current
/// x86 CPUs; a busy spin of 50 ms against the performance counter gives that rate. Preemption only
/// lowers the ratio, so the largest of three tries is kept.
inline double ticksPerMicrosecond() noexcept {
    static const double rate = [] {
        LARGE_INTEGER f{}, a{}, b{};
        QueryPerformanceFrequency(&f);
        double best = 0.0;
        for (int t = 0; t < 3; ++t) {
            QueryPerformanceCounter(&a);
            const auto c0 = threadTicks();
            do QueryPerformanceCounter(&b);
            while (static_cast<double>(b.QuadPart - a.QuadPart) < 0.05 * static_cast<double>(f.QuadPart));
            const auto c1 = threadTicks();
            const double us = 1e6 * static_cast<double>(b.QuadPart - a.QuadPart) / static_cast<double>(f.QuadPart);
            best = std::max(best, static_cast<double>(c1 - c0) / us);
        }
        return best;
    }();
    return rate;
}
#else
inline std::uint64_t threadTicks() noexcept {
    timespec ts{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<std::uint64_t>(ts.tv_sec) * 1000000000ull + static_cast<std::uint64_t>(ts.tv_nsec);
}
inline double ticksPerMicrosecond() noexcept { return 1000.0; }
#endif

/// Thread time between two threadTicks() readings, in microseconds.
inline double ticksToMicroseconds(std::uint64_t t0, std::uint64_t t1) noexcept {
    return static_cast<double>(t1 - t0) / ticksPerMicrosecond();
}

/// Nearest-rank percentile (p in 0..100) of the samples; sorts a copy.
inline double percentile(std::vector<double> v, double p) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const auto rank = static_cast<std::size_t>(
        std::clamp(std::ceil(p / 100.0 * static_cast<double>(v.size())), 1.0, static_cast<double>(v.size())));
    return v[rank - 1];
}

} // namespace km::bench
