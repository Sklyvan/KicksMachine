// Wall-time benchmarks for the dynamics and bus blocks (P3-DSP-018, 019). Budgets: BRIEF 9b.
// 48 kHz, 128-sample blocks; one iteration processes one block (2.67 ms of audio).
#include "dsp/MultibandDynamics.h"
#include "dsp/StereoBus.h"
#include "dsp/TransientShaper.h"

#include <benchmark/benchmark.h>

#include <cmath>
#include <cstddef>
#include <vector>

namespace {

constexpr std::size_t kBlock = 128;

std::vector<float> signal(unsigned seed) {
    std::vector<float> x(kBlock);
    unsigned s = seed;
    for (std::size_t i = 0; i < kBlock; ++i) {
        s = s * 1664525u + 1013904223u;
        x[i] = 0.3f * static_cast<float>(std::sin(0.01 * static_cast<double>(i))) + 0.1f * (static_cast<float>(s >> 8) / 8388608.0f - 1.0f);
    }
    return x;
}

} // namespace

// Arg: channels (1 = mono, 2 = stereo linked).
static void BM_MultibandDynamics(benchmark::State& state) {
    km::dsp::MultibandDynamics d;
    d.prepare(48000.0, static_cast<int>(kBlock));
    const auto src = signal(1u);
    std::vector<float> l = src, r = signal(2u);
    const bool stereo = state.range(0) == 2;
    for (auto _ : state) {
        d.process(l.data(), stereo ? r.data() : nullptr, kBlock);
        benchmark::DoNotOptimize(l.data());
        l = src;
    }
    state.SetItemsProcessed(state.iterations() * static_cast<long long>(kBlock));
}
BENCHMARK(BM_MultibandDynamics)->Arg(1)->Arg(2);

static void BM_TransientShaper(benchmark::State& state) {
    km::dsp::TransientShaper t;
    t.prepare(48000.0, static_cast<int>(kBlock));
    t.setAttack(0.8f);
    t.setSustain(-0.5f);
    const auto src = signal(3u);
    std::vector<float> l = src, r = signal(4u);
    const bool stereo = state.range(0) == 2;
    for (auto _ : state) {
        t.process(l.data(), stereo ? r.data() : nullptr, kBlock);
        benchmark::DoNotOptimize(l.data());
        l = src;
    }
    state.SetItemsProcessed(state.iterations() * static_cast<long long>(kBlock));
}
BENCHMARK(BM_TransientShaper)->Arg(1)->Arg(2);

static void BM_MonoBelowCrossover(benchmark::State& state) {
    km::dsp::MonoBelowCrossover m;
    m.prepare(48000.0, static_cast<int>(kBlock));
    const auto srcL = signal(5u), srcR = signal(6u);
    std::vector<float> l = srcL, r = srcR;
    for (auto _ : state) {
        m.process(l.data(), r.data(), kBlock);
        benchmark::DoNotOptimize(l.data());
        l = srcL;
        r = srcR;
    }
    state.SetItemsProcessed(state.iterations() * static_cast<long long>(kBlock));
}
BENCHMARK(BM_MonoBelowCrossover);

static void BM_StereoWidener(benchmark::State& state) {
    km::dsp::StereoWidener w;
    w.prepare(48000.0, static_cast<int>(kBlock));
    w.setWidth(1.6f);
    w.setSpread(0.5f);
    w.reset();
    const auto srcL = signal(7u), srcR = signal(8u);
    std::vector<float> l = srcL, r = srcR;
    for (auto _ : state) {
        w.process(l.data(), r.data(), kBlock);
        benchmark::DoNotOptimize(l.data());
        l = srcL;
        r = srcR;
    }
    state.SetItemsProcessed(state.iterations() * static_cast<long long>(kBlock));
}
BENCHMARK(BM_StereoWidener);
