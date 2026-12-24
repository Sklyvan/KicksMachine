// BM_HostSim/<mode>/<preset>/<block>: the host simulator (HostSimulator.h, P4-PRF-001) for every bundled
// preset. One iteration is one block, so the time column is a mean; the figures that count are the
// counters, p99_us first. Nothing here has a limit (P4-PRF-002 to 004 bring them, on the reference machine).

#include "HostSimulator.h"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {
int problems = 0;

/// An aggregate file drops errored repetitions, so the exit status has to tell (main in bench_dsp.cpp).
void fail(benchmark::State& state, const std::string& problem) {
    ++problems;
    state.SkipWithError(problem);
}
} // namespace

namespace km::bench {
/// Runs that did not measure their mode. Not a budget verdict: km_bench fails on it everywhere.
int hostSimProblems() noexcept { return problems; }
} // namespace km::bench

namespace {

using km::bench::HostMode;
using km::bench::HostSimulator;
using km::bench::percentile;

constexpr int kPhrases = 6; // 36 s, 114 notes

void hostSim(benchmark::State& state, std::string_view preset, HostMode mode, std::size_t block) {
    const auto sim = std::make_unique<HostSimulator>(preset, mode, block);
    if (const std::string problem = sim->problem(); !problem.empty()) return fail(state, problem);
    const double timer = km::bench::timerCostUs();
    std::vector<double> times, noteTimes;
    times.reserve(HostSimulator::blocksFor(kPhrases, block));
    for (auto _ : state) {
        const HostSimulator::Block b = sim->step();
        state.SetIterationTime(b.us * 1e-6);
        if (b.sounding || mode == HostMode::Idle) times.push_back(b.us);
        if (b.noteOn) noteTimes.push_back(b.us);
    }
    if (const std::string problem = sim->problem(); !problem.empty()) return fail(state, problem);

    const double period = 1e6 * static_cast<double>(block) / HostSimulator::kSampleRate;
    const double p99 = percentile(times, 99.0);
    state.counters["p50_us"] = percentile(times, 50.0);
    state.counters["p99_us"] = p99;
    state.counters["max_us"] = percentile(times, 100.0);
    state.counters["p99_pct"] = 100.0 * p99 / period;
    state.counters["blocks"] = static_cast<double>(times.size());
    state.counters["period_us"] = period;
    state.counters["timer_us"] = timer;
    state.counters["ticks_per_us"] = km::bench::ticksPerMicrosecond(); // the clock's calibration
    if (mode != HostMode::Idle) {
        const double noteP99 = percentile(noteTimes, 99.0);
        state.counters["note_p99_us"] = noteP99;
        state.counters["note_p99_pct"] = 100.0 * noteP99 / period;
        state.counters["note_blocks"] = static_cast<double>(noteTimes.size());
    }
}

[[maybe_unused]] const bool registered = [] {
    for (const HostMode mode : {HostMode::Live, HostMode::Cached, HostMode::Idle})
        for (const auto& preset : km::engine::bundledPresets())
            for (const std::size_t block : {std::size_t{128}, std::size_t{64}}) {
                const std::string name = "BM_HostSim/" + std::string(km::bench::modeName(mode)) + "/" +
                                         std::string(preset.id) + "/" + std::to_string(block);
                benchmark::RegisterBenchmark(name, hostSim, preset.id, mode, block)
                    ->Iterations(static_cast<benchmark::IterationCount>(HostSimulator::blocksFor(kPhrases, block)))
                    ->UseManualTime()
                    ->ComputeStatistics("max", [](const std::vector<double>& v) { return *std::max_element(v.begin(), v.end()); })
                    ->Unit(benchmark::kMicrosecond);
            }
    return true;
}();

} // namespace
