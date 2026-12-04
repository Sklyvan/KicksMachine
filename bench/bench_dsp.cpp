// Wall-time benchmarks for DSP blocks and renderers. Budgets: BRIEF 9b.
// Own main(): exits nonzero when a gated benchmark (BM_KickVoiceWorstCase) is over its budget.
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Oversampler.h"
#include "dsp/Repitch.h"
#include "dsp/Reprocess.h"
#include "dsp/Shapers.h"
#include "engine/KickRenderer.h"
#include "engine/KickVoice.h"

#include <benchmark/benchmark.h>

#include "ThreadTime.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

static void BM_OscillatorSaw(benchmark::State& state) {
    km::dsp::Oscillator o;
    o.prepare(48000.0, 128);
    o.setWaveform(km::dsp::Waveform::Saw);
    std::vector<float> buf(128);
    for (auto _ : state) {
        o.process(55.0f, buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_OscillatorSaw);

static void BM_Adaa1Tanh(benchmark::State& state) {
    km::dsp::Adaa1<km::dsp::shape::Tanh> s;
    s.reset();
    std::vector<float> buf(128, 0.5f);
    for (auto _ : state) {
        s.process(buf.data(), buf.size(), 3.0f);
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_Adaa1Tanh);

static void BM_Adaa2Tanh(benchmark::State& state) {
    km::dsp::Adaa2<km::dsp::shape::Tanh> s;
    s.reset();
    std::vector<float> buf(128);
    for (std::size_t i = 0; i < buf.size(); ++i) buf[i] = 0.9f * static_cast<float>(i % 32) / 32.0f - 0.45f;
    for (auto _ : state) {
        s.process(buf.data(), buf.size(), 3.0f, 0.3f);
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_Adaa2Tanh);

// Oversampler round trip (up + down, nothing in between), 128 base-rate samples per iteration.
// Args: factor, filter (0 = live IIR, 1 = reference FIR).
static void BM_OversamplerRoundTrip(benchmark::State& state) {
    const auto filter = state.range(1) == 0 ? km::dsp::OversamplingFilter::LiveIir : km::dsp::OversamplingFilter::ReferenceFir;
    km::dsp::Oversampler os;
    os.prepare(48000.0, 128, static_cast<int>(state.range(0)), filter);
    std::vector<float> buf(128, 0.25f);
    for (auto _ : state) {
        auto hi = os.upsample(buf.data(), buf.size());
        benchmark::DoNotOptimize(hi.data());
        os.downsample(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_OversamplerRoundTrip)->Args({2, 0})->Args({4, 0})->Args({8, 0})->Args({4, 1})->Args({8, 1})->Args({16, 1});

// One tanh shaper inside a NonlinearStage, 128 base-rate samples per iteration.
// Live: IIR 4x + ADAA1. Live HQ: IIR 8x + ADAA1. Reference: FIR 8x + ADAA2.
static void BM_NonlinearStageTanh(benchmark::State& state) {
    const int mode = static_cast<int>(state.range(0));
    km::dsp::NonlinearStage<km::dsp::ShaperStage<km::dsp::shape::Tanh>> st;
    st.stage<0>().setDrive(4.0f);
    st.setAdaaOrder(mode == 2 ? km::dsp::AdaaOrder::Second : km::dsp::AdaaOrder::First);
    st.prepare(48000.0, 128, mode == 0 ? 4 : 8,
               mode == 2 ? km::dsp::OversamplingFilter::ReferenceFir : km::dsp::OversamplingFilter::LiveIir);
    std::vector<float> buf(128);
    for (auto _ : state) {
        for (std::size_t i = 0; i < buf.size(); ++i) buf[i] = 0.8f * static_cast<float>(i % 64) / 64.0f - 0.4f;
        st.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_NonlinearStageTanh)->Arg(0)->Arg(1)->Arg(2);

// Repitcher (P3-DSP-021): 128 output samples per iteration from a streamed sine source.
// Args: semitones, quality (1 = live 32 taps, 3 = reference 64 taps). Pitching up stretches the
// kernel by the ratio, so +24 st costs 4x the taps per output sample.
static void BM_Repitcher(benchmark::State& state) {
    const double ratio = std::exp2(static_cast<double>(state.range(0)) / 12.0);
    km::dsp::Repitcher rp;
    rp.setKernel(state.range(1) == 3 ? &km::dsp::SincKernel::reference() : &km::dsp::SincKernel::live());
    rp.start(ratio);
    float phase = 0.0f;
    auto src = [&phase](float* d, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) {
            d[i] = std::sin(phase);
            phase += 0.05f;
            if (phase > 6.2831853f) phase -= 6.2831853f;
        }
    };
    std::vector<float> buf(128);
    for (auto _ : state) {
        rp.process(src, buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_Repitcher)
    ->Args({-12, 1})->Args({7, 1})->Args({12, 1})->Args({24, 1})
    ->Args({-12, 3})->Args({7, 3})->Args({12, 3})->Args({24, 3});

// Reprocess passes (P3-DSP-020): tanh into hard clip, repeated N times inside one live
// NonlinearStage (IIR 4x, ADAA1), 128 base-rate samples per iteration. Arg: passes.
static void BM_ReprocessPasses(benchmark::State& state) {
    using Pass = km::dsp::SubChain<km::dsp::ShaperStage<km::dsp::shape::Tanh>, km::dsp::ShaperStage<km::dsp::shape::HardClip>>;
    km::dsp::NonlinearStage<km::dsp::Reprocess<Pass>> st;
    st.stage<0>().setPasses(static_cast<int>(state.range(0)));
    st.stage<0>().forEachPass([](Pass& p) { p.stage<0>().setDrive(2.0f); });
    st.prepare(48000.0, 128, km::dsp::RenderQuality::Live);
    std::vector<float> buf(128);
    for (auto _ : state) {
        for (std::size_t i = 0; i < buf.size(); ++i) buf[i] = 0.8f * static_cast<float>(i % 64) / 64.0f - 0.4f;
        st.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_ReprocessPasses)->Arg(1)->Arg(3)->Arg(5);

// One 2 s kick at 48 kHz rendered offline (background render budget: < 60 ms standard).
static void BM_RenderKick2s(benchmark::State& state) {
    km::engine::KickRenderer k;
    k.prepare(48000.0, 512);
    std::vector<float> buf(96000);
    for (auto _ : state) {
        k.noteOn(30);
        k.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
}
BENCHMARK(BM_RenderKick2s)->Unit(benchmark::kMillisecond);

// KickVoice with all six layers sounding (2 s holds, 5 ms declick). Args: sample rate, quality
// (1 = Live, 3 = Reference). BRIEF 9b: 20 instances in 64-sample blocks without dropouts.
namespace {
/// heavy: every tonal layer repitched (key track 1) and 4 punch retriggers at 1/16 (P3-DSP-021/022).
std::unique_ptr<km::engine::KickVoice> busyVoice(const benchmark::State& state, bool heavy = false) {
    using namespace km::engine;
    ParamValues v;
    for (auto l : {pid::Layer::Tok, pid::Layer::Tick, pid::Layer::Punch, pid::Layer::Tail, pid::Layer::Rumble,
                   pid::Layer::Noise}) {
        v.set(pid::layer(l, pid::LayerSlot::Enabled), 1.0f);
        v.set(pid::layer(l, pid::LayerSlot::AmpHold), 2000.0f);
        if (heavy && l != pid::Layer::Noise) {
            v.set(pid::layer(l, pid::LayerSlot::Repitch), 1.0f);
            v.set(pid::layer(l, pid::LayerSlot::KeyTrack), 1.0f);
        }
    }
    if (heavy) {
        v.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
        v.set(pid::retrig(pid::RetrigSlot::Count), 4.0f);
        v.set(pid::retrig(pid::RetrigSlot::OffsetBeats), 0.25f);
    }
    v.set(pid::kDeclickMs, 5.0f);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(static_cast<double>(state.range(0)), 512, static_cast<km::dsp::RenderQuality>(state.range(1)));
    voice->setParams(v);
    voice->noteOn(41, 100);
    return voice;
}
} // namespace

// Note-on over a sounding voice, then the 64-sample block that follows it (old and new core both
// render during the crossfade). Every iteration retriggers, so this is the worst block.
// Arg 3 (heavy, optional): all tonal layers repitched plus 4 punch retriggers (P3-DSP-021/022).
static void BM_KickVoiceRetriggerBlock64(benchmark::State& state) {
    auto voice = busyVoice(state, state.range(2) != 0);
    std::vector<float> buf(64);
    voice->process(buf.data(), buf.size());
    int note = 0;
    for (auto _ : state) {
        voice->noteOn(41 + (note++ % 12), 100);
        voice->process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
}
BENCHMARK(BM_KickVoiceRetriggerBlock64)
    ->Args({48000, 1, 0})->Args({48000, 3, 0})->Args({192000, 1, 0})->Args({192000, 3, 0})
    ->Args({48000, 1, 1})->Args({48000, 3, 1})->Args({192000, 1, 1})->Args({192000, 3, 1})
    ->Unit(benchmark::kMicrosecond);

// A steady 64-sample block of a sounding voice (no note-on), for comparison.
static void BM_KickVoiceBlock64(benchmark::State& state) {
    auto voice = busyVoice(state, state.range(2) != 0);
    std::vector<float> buf(64);
    std::size_t done = 0;
    const auto limit = static_cast<std::size_t>(1.5 * static_cast<double>(state.range(0)));
    for (auto _ : state) {
        voice->process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
        done += buf.size();
        if (done >= limit) {
            state.PauseTiming();
            voice->noteOn(41, 100);
            voice->process(buf.data(), buf.size()); // finish the crossfade outside the timing
            for (int i = 0; i < 20; ++i) voice->process(buf.data(), buf.size());
            done = 0;
            state.ResumeTiming();
        }
    }
}
BENCHMARK(BM_KickVoiceBlock64)
    ->Args({48000, 1, 0})->Args({48000, 3, 0})->Args({192000, 1, 0})->Args({192000, 3, 0})
    ->Args({48000, 1, 1})->Args({48000, 3, 1})->Args({192000, 1, 1})->Args({192000, 3, 1})
    ->Unit(benchmark::kMicrosecond);
// Worst case of P3-DSP-021/022 (PR #9 review): five tonal layers repitched +24 semitones (key track
// 1, fixed note 41, played on note 65; live varispeeds +12 of them, D-083) and 8 punch retriggers,
// every layer held, so up to 13 repitched instances overlap, plus a second core during the 5 ms
// crossfade after each note-on. Args: sample rate, quality, host block size, note-on interval in
// ms, retrigger offset in 1/32 beats, amp hold in ms (every layer), tempo in 1/10 BPM, amp decay
// in ms (every layer; 0: the defaults), and the minimum peak load the configuration must reach in
// repitch base samples per output sample (0: no check; see below).
// - Offset 1 (1/32 beat, 12.5 ms), hold 2000 ms: the hits share one render (D-084). Interval 53 ms
//   is the review probe (a note-on every 2560 samples at 48 kHz, about 4 hits sounding); 300 ms lets
//   all 8 hits sound for the last 200 ms of each interval (full overlap).
// - Hits beyond the shared-hit history (KickVoice::kHitHistory, 1.36 s at 48 kHz) render
//   themselves (PR #9 re-review, D-110). Offset 16 (1/2 beat, 200 ms), hold 4000 ms, interval
//   2400 ms: the klaplong spacing of D-081, the hits span 1.4 s, so the 8th hit renders itself
//   (before D-110 every hit did). Offset 32 (1 beat, 400 ms), interval 3600 ms: hits 2 to 4 replay
//   the first, hits 5 to 8 render themselves, all overlapping (10 rendered instances).
// - No hit can share: offset 32 (1 beat) at 43.9 BPM puts hit 2 at 65604 samples after hit 1 at
//   48 kHz, past the 65504-sample limit, so all 8 hits render themselves. Hold 4000 ms and decay
//   8000 ms (the maxima) on every layer keep the 5 layers sounding until hit 8 has started (8 beats,
//   10.9 s after the note), so all 13 repitched streams render together, each pulling 2 base samples per
//   output sample (+12 st): 26 at the peak. Interval 12000 ms (PR #9 re-review, D-110, D-112).
//   The setup checks that peak (base samples pulled per output over 4096-sample windows of the
//   warm-up) and fails the run if the configuration is lighter, so the gate cannot lose load.
// Metric (BRIEF 9b): thread time per host block (note-on included), p99, as a share of the block
// period. Counters: p50_pct, p99_pct, max_pct, p99_us, period_us. Manual time is the per-block
// thread time. A fixed 20000 blocks per run (no short probe runs, so the gates see full runs).
// Gates (D-083): p99 below 5% of a core for live at 48 kHz (BRIEF 9b live renderer per instance)
// and below 50% of the block period at 192 kHz (dropout headroom). A failed gate reports its p50 /
// p99 / max in the error text, because an errored run drops its counters, and makes km_bench exit
// nonzero (main below; SkipWithError alone does not change the exit status), unless
// KM_BENCH_REPORT_ONLY=1 (bench.yml off the reference machine, D-140): then it reports and exits 0.
namespace worst {
std::atomic<int> overBudget{0};
std::atomic<int> configErrors{0}; ///< a gated configuration lost its load: always fails

/// KM_BENCH_REPORT_ONLY=1: report over-budget runs but exit 0 (D-140).
bool reportOnly() {
#ifdef _MSC_VER
    char* value = nullptr;
    std::size_t len = 0;
    const bool on = _dupenv_s(&value, &len, "KM_BENCH_REPORT_ONLY") == 0 && value != nullptr && std::strcmp(value, "1") == 0;
    std::free(value);
    return on;
#else
    const char* value = std::getenv("KM_BENCH_REPORT_ONLY");
    return value != nullptr && std::strcmp(value, "1") == 0;
#endif
}
} // namespace worst

static void BM_KickVoiceWorstCase(benchmark::State& state) {
    using namespace km::engine;
    const double sr = static_cast<double>(state.range(0));
    const auto quality = static_cast<km::dsp::RenderQuality>(state.range(1));
    const auto block = static_cast<std::size_t>(state.range(2));
    const auto interval = static_cast<std::size_t>(std::lround(1e-3 * static_cast<double>(state.range(3)) * sr));
    const auto offsetBeats = static_cast<float>(state.range(4)) / 32.0f;
    const auto holdMs = static_cast<float>(state.range(5));
    const double bpm = 0.1 * static_cast<double>(state.range(6));
    const auto decayMs = static_cast<float>(state.range(7));
    const double minPeakLoad = static_cast<double>(state.range(8));
    const auto blocksPerNote = std::max<std::size_t>(1, (interval + block / 2) / block);
    ParamValues p;
    for (auto l : {pid::Layer::Tok, pid::Layer::Tick, pid::Layer::Punch, pid::Layer::Tail, pid::Layer::Rumble,
                   pid::Layer::Noise}) {
        p.set(pid::layer(l, pid::LayerSlot::Enabled), 1.0f);
        p.set(pid::layer(l, pid::LayerSlot::AmpHold), holdMs);
        if (l == pid::Layer::Noise) continue;
        p.set(pid::layer(l, pid::LayerSlot::Repitch), 1.0f);
        p.set(pid::layer(l, pid::LayerSlot::KeyTrack), 1.0f);
        p.set(pid::layer(l, pid::LayerSlot::FixedNote), 41.0f);
    }
    p.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
    p.set(pid::retrig(pid::RetrigSlot::Count), 8.0f);
    p.set(pid::retrig(pid::RetrigSlot::OffsetBeats), offsetBeats);
    if (decayMs > 0.0f) {
        for (auto l : {pid::Layer::Tok, pid::Layer::Tick, pid::Layer::Punch, pid::Layer::Tail, pid::Layer::Rumble,
                       pid::Layer::Noise})
            p.set(pid::layer(l, pid::LayerSlot::AmpDecay), decayMs);
    }
    p.set(pid::kDeclickMs, 5.0f);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512, quality);
    voice->setParams(p);
    voice->setTempo(bpm);
    std::vector<float> buf(block);
    // Two note intervals of warm-up so the measured blocks start in the repeating pattern. Also the
    // peak load: repitch base samples pulled per output sample over 4096-sample windows (a window
    // restarts at each note-on, where the counter moves to the other core).
    double peakLoad = 0.0;
    std::int64_t windowBase = 0;
    std::size_t windowLen = 0;
    for (std::size_t b = 0; b < 2 * blocksPerNote; ++b) {
        if (b % blocksPerNote == 0) {
            voice->noteOn(65, 100);
            windowBase = voice->repitchBaseSamplesRendered();
            windowLen = 0;
        }
        voice->process(buf.data(), block);
        windowLen += block;
        if (windowLen >= 4096) {
            const std::int64_t base = voice->repitchBaseSamplesRendered();
            peakLoad = std::max(peakLoad, static_cast<double>(base - windowBase) / static_cast<double>(windowLen));
            windowBase = base;
            windowLen = 0;
        }
    }
    state.counters["peak_base_per_out"] = peakLoad;
    if (minPeakLoad > 0.0 && peakLoad < minPeakLoad - 0.05) {
        char msg[160];
        std::snprintf(msg, sizeof msg, "configuration lighter than intended: peak %.2f base samples per output, expected %.0f",
                      peakLoad, minPeakLoad);
        state.SkipWithError(msg);
        worst::configErrors.fetch_add(1);
        return;
    }
    const double periodUs = static_cast<double>(block) / sr * 1e6;
    std::vector<double> us;
    us.reserve(1u << 20);
    (void)km::bench::ticksPerMicrosecond(); // calibrate outside the timed region
    std::size_t b = 0;
    for (auto _ : state) {
        const auto t0 = km::bench::threadTicks();
        if (b == 0) voice->noteOn(65, 100);
        voice->process(buf.data(), block);
        const auto t1 = km::bench::threadTicks();
        benchmark::DoNotOptimize(buf.data());
        const double t = km::bench::ticksToMicroseconds(t0, t1);
        state.SetIterationTime(t * 1e-6);
        if (us.size() < us.capacity()) us.push_back(t);
        if (++b == blocksPerNote) b = 0;
    }
    const double p99 = km::bench::percentile(us, 99.0);
    const double p50Pct = 100.0 * km::bench::percentile(us, 50.0) / periodUs;
    const double p99Pct = 100.0 * p99 / periodUs;
    const double maxPct = 100.0 * km::bench::percentile(us, 100.0) / periodUs;
    state.counters["p50_pct"] = p50Pct;
    state.counters["p99_pct"] = p99Pct;
    state.counters["max_pct"] = maxPct;
    state.counters["p99_us"] = p99;
    state.counters["period_us"] = periodUs;
    if (quality == km::dsp::RenderQuality::Reference) return; // offline quality, no real-time budget
    const double gatePct = sr == 48000.0 ? 5.0 : sr == 192000.0 ? 50.0 : 0.0;
    if (gatePct > 0.0 && us.size() >= 1000 && p99Pct > gatePct) {
        char msg[160];
        std::snprintf(msg, sizeof msg, "live worst case over budget: p99 %.2f%% (gate %.0f%%), p50 %.2f%%, max %.2f%% of the block period",
                      p99Pct, gatePct, p50Pct, maxPct);
        state.SkipWithError(msg);
        worst::overBudget.fetch_add(1);
    }
}
BENCHMARK(BM_KickVoiceWorstCase)
    ->ArgsProduct({{48000, 192000}, {1}, {64, 128}, {53, 300}, {1}, {2000}, {1500}, {0}, {0}})
    ->Args({48000, 3, 64, 300, 1, 2000, 1500, 0, 0})->Args({192000, 3, 64, 300, 1, 2000, 1500, 0, 0})
    // Hits beyond the shared-hit history render themselves (D-110): 1/2 beat and 1 beat apart.
    ->ArgsProduct({{48000}, {1}, {64, 128}, {2400}, {16}, {4000}, {1500}, {0}, {0}})
    ->ArgsProduct({{48000}, {1}, {64, 128}, {3600}, {32}, {4000}, {1500}, {0}, {0}})
    ->Args({192000, 1, 64, 2400, 16, 4000, 1500, 0, 0})->Args({192000, 1, 64, 3600, 32, 4000, 1500, 0, 0})
    // No hit can share: 1 beat at 43.9 BPM, maximum hold and decay on every layer, 13 streams
    // (26 base samples per output) at the peak (D-110, D-112).
    ->ArgsProduct({{48000}, {1}, {64, 128}, {12000}, {32}, {4000}, {439}, {8000}, {26}})
    ->Iterations(20000)->UseManualTime()->Unit(benchmark::kMicrosecond);

int main(int argc, char** argv) {
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) return 1;
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    if (const int n = worst::configErrors.load(); n > 0) {
        std::fprintf(stderr, "km_bench: %d BM_KickVoiceWorstCase configuration(s) lighter than intended\n", n);
        return 1; // a broken gate, not a budget verdict: fails also with KM_BENCH_REPORT_ONLY=1
    }
    if (const int n = worst::overBudget.load(); n > 0) {
        // Off the reference machine (i5-12400F) the gates are report only (bench.yml, D-140).
        const bool report = worst::reportOnly();
        std::fprintf(stderr, "km_bench: %d BM_KickVoiceWorstCase run(s) over the live budget (D-083)%s\n", n,
                     report ? "; KM_BENCH_REPORT_ONLY=1, exit 0" : "");
        return report ? 0 : 1;
    }
    return 0;
}
