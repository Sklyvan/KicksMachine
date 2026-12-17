#pragma once
// Thread CPU time in milliseconds for the benchmark gates (skill benchmark-and-profile; DECISIONS
// D-125). Only the time the calling thread runs counts, so other load on the machine that
// preempts it does not inflate a reading (it can still slow the thread down through shared caches
// and clocks, which the gate's confirming re-measure covers). Bench and test code only, never the
// audio thread. Header only, so the unit tests check it without Google Benchmark.
//
// Windows: QueryThreadCycleTime (cycles the thread ran), converted with a rate calibrated once
// per process: the thread spins 5 ms of wall time five times and keeps the highest cycles per
// millisecond (a try the scheduler preempted reads low). Elsewhere: CLOCK_THREAD_CPUTIME_ID.

#include <algorithm>
#include <chrono>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <time.h>
#endif

namespace km::bench {

#if defined(_WIN32)
namespace detail {

inline double threadCycles() noexcept {
    ULONG64 c = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    return static_cast<double>(c);
}

inline double cyclesPerMs() noexcept {
    static const double rate = [] {
        using clock = std::chrono::steady_clock;
        double best = 0.0;
        for (int i = 0; i < 5; ++i) {
            const auto w0 = clock::now();
            const double c0 = threadCycles();
            while (clock::now() - w0 < std::chrono::milliseconds(5)) {
            }
            const double c1 = threadCycles();
            const double ms = std::chrono::duration<double, std::milli>(clock::now() - w0).count();
            if (ms > 0.0) best = std::max(best, (c1 - c0) / ms);
        }
        return best > 0.0 ? best : 1.0;
    }();
    return rate;
}

} // namespace detail
#endif

/// CPU time the calling thread has run, in milliseconds (an arbitrary origin; use differences).
inline double threadCpuMs() noexcept {
#if defined(_WIN32)
    return detail::threadCycles() / detail::cyclesPerMs();
#else
    timespec ts{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<double>(ts.tv_sec) * 1e3 + static_cast<double>(ts.tv_nsec) * 1e-6;
#endif
}

} // namespace km::bench
