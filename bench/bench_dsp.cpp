// Wall-time benchmarks for DSP blocks and renderers. Budgets: BRIEF 9b.
// Own main(): exits nonzero when a gated benchmark (BM_WorstCaseKick2s, BM_KickVoiceWorstCase) is
// over its budget, unless KM_BENCH_REPORT_ONLY=1 (shared CI runners, D-140): then over-budget runs
// are printed and recorded with their timings, and the exit code is 0 (BenchGate.h).
#include "BenchGate.h"
#include "ThreadCpuTime.h"
#include "ThreadTime.h"
#include "dsp/AutomationLane.h"
#include "dsp/DcBlocker.h"
#include "dsp/Denormals.h"
#include "dsp/DrawnCurve.h"
#include "dsp/Envelope.h"
#include "dsp/FastMath.h"
#include "dsp/FormantShifter.h"
#include "dsp/Loudness.h"
#include "dsp/MovingBell.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Oversampler.h"
#include "dsp/ParametricEq.h"
#include "dsp/Repitch.h"
#include "dsp/Reprocess.h"
#include "dsp/Shapers.h"
#include "dsp/StereoWidth.h"
#include "dsp/TruePeak.h"
#include "dsp/WindowedDc.h"
#include "dsp/ZeroPhaseSubsonic.h"
#include "dsp/Waveshapers.h"
#include "engine/BundledPresets.h"
#include "engine/HostParams.h"
#include "engine/KickEngine.h"
#include "engine/KickRenderer.h"
#include "engine/KickVoice.h"
#include "engine/LevelLanes.h"
#include "engine/Macros.h"
#include "engine/Preset.h"
#include "engine/PresetLoader.h"
#include "engine/SessionController.h"
#include "engine/ReferenceRenderer.h"
#include "engine/RenderCache.h"
#include "engine/RenderHandoff.h"
#include "engine/RenderKey.h"
#include "engine/SpscQueue.h"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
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

// P1-DSP-004 (D-195): every waveform, 128-sample blocks at 48 kHz, constant frequency in Hz (arg).
// 55 Hz is the kick body; 5 kHz is the top of a pitch drop, where most samples carry residuals.
template <km::dsp::Waveform W>
static void BM_OscillatorWave(benchmark::State& state) {
    km::dsp::Oscillator o;
    o.prepare(48000.0, 128);
    o.setWaveform(W);
    std::vector<float> buf(128);
    const auto hz = static_cast<float>(state.range(0));
    for (auto _ : state) {
        o.process(hz, buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_OscillatorWave<km::dsp::Waveform::Sine>)->Name("BM_OscillatorSine")->Arg(55)->Arg(5000);
BENCHMARK(BM_OscillatorWave<km::dsp::Waveform::Triangle>)->Name("BM_OscillatorTriangle")->Arg(55)->Arg(5000);
BENCHMARK(BM_OscillatorWave<km::dsp::Waveform::Saw>)->Name("BM_OscillatorSawHz")->Arg(55)->Arg(5000);
BENCHMARK(BM_OscillatorWave<km::dsp::Waveform::Square>)->Name("BM_OscillatorSquare")->Arg(55)->Arg(5000);

// One 2 s kick pitch curve (5 kHz to 40 Hz in 30 ms, then 40 Hz) per waveform, per-sample
// frequency in 128-sample blocks: the oscillator's share of a background render.
template <km::dsp::Waveform W>
static void BM_OscillatorKickSweep2s(benchmark::State& state) {
    constexpr std::size_t n = 96000;
    std::vector<float> f(n), buf(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double u = std::min(static_cast<double>(i) / 1440.0, 1.0);
        f[i] = static_cast<float>(40.0 * std::pow(125.0, 1.0 - u));
    }
    km::dsp::Oscillator o;
    o.prepare(48000.0, 128);
    o.setWaveform(W);
    for (auto _ : state) {
        o.noteOn();
        for (std::size_t i = 0; i < n; i += 128) o.process(f.data() + i, buf.data() + i, 128);
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(n));
}
BENCHMARK(BM_OscillatorKickSweep2s<km::dsp::Waveform::Sine>)->Name("BM_OscillatorKickSweep2s/sine")->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_OscillatorKickSweep2s<km::dsp::Waveform::Triangle>)->Name("BM_OscillatorKickSweep2s/triangle")->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_OscillatorKickSweep2s<km::dsp::Waveform::Saw>)->Name("BM_OscillatorKickSweep2s/saw")->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_OscillatorKickSweep2s<km::dsp::Waveform::Square>)->Name("BM_OscillatorKickSweep2s/square")->Unit(benchmark::kMicrosecond);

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

// ADAA1 on a driven sine (P1-DSP-011): a 0 dBFS 997 Hz sine at 192 kHz (a 4x live high-rate
// block) copied in fresh every iteration, drive 4. Budget: 26 ns per sample (D-026).
template <typename Fn>
static void BM_Adaa1Sine(benchmark::State& state) {
    km::dsp::Adaa1<Fn> s;
    s.prepare(192000.0, 512);
    std::vector<float> src(512), buf(512);
    for (std::size_t i = 0; i < src.size(); ++i)
        src[i] = static_cast<float>(std::sin(2.0 * 3.141592653589793 * 997.0 * static_cast<double>(i) / 192000.0));
    for (auto _ : state) {
        buf = src;
        s.process(buf.data(), buf.size(), 4.0f);
        benchmark::DoNotOptimize(buf.data());
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * 512);
}
BENCHMARK(BM_Adaa1Sine<km::dsp::shape::HardClip>)->Name("BM_Adaa1HardClip");
BENCHMARK(BM_Adaa1Sine<km::dsp::shape::Tanh>)->Name("BM_Adaa1TanhSine");
BENCHMARK(BM_Adaa1Sine<km::dsp::shape::Cubic>)->Name("BM_Adaa1Cubic");
BENCHMARK(BM_Adaa1Sine<km::dsp::shape::Overdrive>)->Name("BM_Adaa1Overdrive");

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
    const km::dsp::ScopedNoDenormals noDenormals; // the Oversampler's precondition (Oversampler.h)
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

// Fast math against std:: (P1-DSP-003): 128 float samples per iteration, the input buffer is
// copied in fresh every iteration so each call sees the same spread of arguments.
namespace {
template <typename Fn>
void runUnary(benchmark::State& state, float lo, float hi, bool logSpaced, Fn fn) {
    std::vector<float> src(128), buf(128);
    for (std::size_t i = 0; i < src.size(); ++i) {
        const float t = static_cast<float>(i) / 127.0f;
        src[i] = logSpaced ? lo * std::pow(hi / lo, t) : lo + (hi - lo) * t;
    }
    for (auto _ : state) {
        buf = src;
        for (float& v : buf) v = fn(v);
        benchmark::DoNotOptimize(buf.data());
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
} // namespace

static void BM_FastTanh(benchmark::State& s) { runUnary(s, -5.0f, 5.0f, false, [](float x) { return km::dsp::fastmath::tanh(x); }); }
static void BM_StdTanh(benchmark::State& s) { runUnary(s, -5.0f, 5.0f, false, [](float x) { return std::tanh(x); }); }
static void BM_FastExp2(benchmark::State& s) { runUnary(s, -10.0f, 10.0f, false, [](float x) { return km::dsp::fastmath::exp2(x); }); }
static void BM_StdExp2(benchmark::State& s) { runUnary(s, -10.0f, 10.0f, false, [](float x) { return std::exp2(x); }); }
static void BM_FastLog2(benchmark::State& s) { runUnary(s, 1.0e-3f, 1.0e3f, true, [](float x) { return km::dsp::fastmath::log2(x); }); }
static void BM_StdLog2(benchmark::State& s) { runUnary(s, 1.0e-3f, 1.0e3f, true, [](float x) { return std::log2(x); }); }
// Block forms (xsimd, bit for bit the scalar results): what loops use. Same 128 inputs.
template <typename Fn>
void runBlock(benchmark::State& state, float lo, float hi, bool logSpaced, Fn fn) {
    std::vector<float> src(128), buf(128);
    for (std::size_t i = 0; i < src.size(); ++i) {
        const float t = static_cast<float>(i) / 127.0f;
        src[i] = logSpaced ? lo * std::pow(hi / lo, t) : lo + (hi - lo) * t;
    }
    for (auto _ : state) {
        buf = src;
        fn(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
static void BM_FastExp2Block(benchmark::State& s) {
    runBlock(s, -10.0f, 10.0f, false, [](float* d, std::size_t n) { km::dsp::fastmath::exp2(d, d, n); });
}
static void BM_FastLog2Block(benchmark::State& s) {
    runBlock(s, 1.0e-3f, 1.0e3f, true, [](float* d, std::size_t n) { km::dsp::fastmath::log2(d, d, n); });
}
BENCHMARK(BM_FastTanh);
BENCHMARK(BM_StdTanh);
BENCHMARK(BM_FastExp2);
BENCHMARK(BM_StdExp2);
BENCHMARK(BM_FastLog2);
BENCHMARK(BM_StdLog2);
BENCHMARK(BM_FastExp2Block);
BENCHMARK(BM_FastLog2Block);

// P1-DSP-002: a decaying feedback tail, 8 one-pole lines (pole 0.9999) for 4096 samples per
// iteration. Arg 0: normal signal (seed 1.0). Arg 1: 1e-38 tail (subnormal) under
// ScopedNoDenormals. Arg 2: the same tail without the guard (the cost the guard removes on x86).
static void BM_DenormalTail(benchmark::State& state) {
    const int mode = static_cast<int>(state.range(0));
    const float seed = mode == 0 ? 1.0f : 1.0e-38f;
    auto run = [&] {
        for (auto _ : state) {
            float y[8];
            for (int k = 0; k < 8; ++k) y[k] = seed * (1.0f + 0.01f * static_cast<float>(k));
            benchmark::DoNotOptimize(y);
            for (int i = 0; i < 4096; ++i)
                for (int k = 0; k < 8; ++k) y[k] = 0.9999f * y[k];
            benchmark::DoNotOptimize(y);
        }
    };
    if (mode == 2) {
        run();
    } else {
        const km::dsp::ScopedNoDenormals noDenormals;
        run();
    }
    state.SetItemsProcessed(state.iterations() * 4096 * 8);
}
BENCHMARK(BM_DenormalTail)->Arg(0)->Arg(1)->Arg(2);

// DcBlocker, 128 samples per call, no guard in the caller (the block holds it, D-154).
// Arg 0: LCG noise. Arg 1: one 1e-38 sample after reset, then silence (a subnormal tail).
static void BM_DcBlockerTail(benchmark::State& state) {
    km::dsp::DcBlocker dc;
    dc.prepare(48000.0, 128);
    std::vector<float> src(128, 0.0f), buf(128);
    std::uint32_t s = 1u;
    if (state.range(0) == 0) {
        for (float& v : src) {
            s = s * 1664525u + 1013904223u;
            v = static_cast<float>(static_cast<double>(s >> 8) / 16777216.0 - 0.5);
        }
    }
    std::size_t calls = 0;
    for (auto _ : state) {
        if (calls++ % 512 == 0) { // restart the tail every 64k samples, as a kick tail would
            dc.reset();
            if (state.range(0) == 1) src[0] = 1.0e-38f;
        } else if (state.range(0) == 1) {
            src[0] = 0.0f;
        }
        buf = src;
        dc.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_DcBlockerTail)->Arg(0)->Arg(1);

// Envelope, one curved segment (tension 0.8) at 48 kHz, 128 samples per call.
static void BM_EnvelopeCurved(benchmark::State& state) {
    km::dsp::Envelope e;
    e.prepare(48000.0, 128);
    e.setStart(36.0f);
    const km::dsp::EnvSegment seg{2.0, 0.0f, 0.8f};
    e.setSegments(&seg, 1);
    e.noteOn();
    std::vector<float> buf(128);
    for (auto _ : state) {
        if (e.finished()) e.noteOn(); // time the curved recursion, not the constant hold
        e.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_EnvelopeCurved);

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
// (kQLive, kQRef below). BRIEF 9b: 20 instances in 64-sample blocks without dropouts.
namespace {
/// Patch levels of the voice benchmarks. 1 (heavy): every tonal layer repitched (key track 1) and 4
/// punch retriggers at 1/4 beat (P3-DSP-021/022). 2 (gate patch): the patch of
/// BM_KickVoiceWorstCase, every tonal layer repitched from fixed note 41 and played on note 65
/// (+24 st, live varispeeds +12, D-083), 8 punch retriggers at 1/32 beat, 150 BPM (D-248).
int busyNote(int level, int k) { return level == 2 ? 65 : 41 + (k % 12); }

std::unique_ptr<km::engine::KickVoice> busyVoice(const benchmark::State& state, int level = 0) {
    const bool heavy = level != 0;
    using namespace km::engine;
    ParamValues v;
    for (auto l : {pid::Layer::Tok, pid::Layer::Tick, pid::Layer::Punch, pid::Layer::Tail, pid::Layer::Rumble,
                   pid::Layer::Noise}) {
        v.set(pid::layer(l, pid::LayerSlot::Enabled), 1.0f);
        v.set(pid::layer(l, pid::LayerSlot::AmpHold), 2000.0f);
        if (heavy && l != pid::Layer::Noise) {
            v.set(pid::layer(l, pid::LayerSlot::Repitch), 1.0f);
            v.set(pid::layer(l, pid::LayerSlot::KeyTrack), 1.0f);
            if (level == 2) v.set(pid::layer(l, pid::LayerSlot::FixedNote), 41.0f);
        }
    }
    if (heavy) {
        v.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
        v.set(pid::retrig(pid::RetrigSlot::Count), level == 2 ? 8.0f : 4.0f);
        v.set(pid::retrig(pid::RetrigSlot::OffsetBeats), level == 2 ? 1.0f / 32.0f : 0.25f);
    }
    v.set(pid::kDeclickMs, 5.0f);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(static_cast<double>(state.range(0)), 512, static_cast<km::dsp::RenderQuality>(state.range(1)));
    voice->setParams(v);
    voice->setTempo(150.0);
    voice->noteOn(busyNote(level, 0), 100);
    return voice;
}
} // namespace

// Quality arguments by name: RenderQuality's numeric values are not a stable interface (PR #15).
constexpr int kQLive = static_cast<int>(km::dsp::RenderQuality::Live);
constexpr int kQRef = static_cast<int>(km::dsp::RenderQuality::Reference);

// One retrigger over a settled voice (two cores), then the 64-sample block that follows it. The
// rest of the fade runs outside the timing, so every timed block has exactly the old and the new
// core rendering: the cost of an ordinary retrigger (D-235).
// Arg 2 (heavy, optional): all tonal layers repitched plus 4 punch retriggers (P3-DSP-021/022).
static void BM_KickVoiceRetriggerBlock64(benchmark::State& state) {
    auto voice = busyVoice(state, static_cast<int>(state.range(2)));
    std::vector<float> buf(64);
    voice->process(buf.data(), buf.size());
    const auto fadeBlocks = static_cast<int>(0.006 * static_cast<double>(state.range(0)) / 64.0) + 1; // 5 ms declick
    int note = 0;
    for (auto _ : state) {
        voice->noteOn(41 + (note++ % 12), 100);
        voice->process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
        state.PauseTiming();
        for (int i = 0; i < fadeBlocks; ++i) voice->process(buf.data(), buf.size()); // the fade ends
        state.ResumeTiming();
    }
}
BENCHMARK(BM_KickVoiceRetriggerBlock64)
    ->Args({48000, kQLive, 0})->Args({48000, kQRef, 0})->Args({192000, kQLive, 0})->Args({192000, kQRef, 0})
    ->Args({48000, kQLive, 1})->Args({48000, kQRef, 1})->Args({192000, kQLive, 1})->Args({192000, kQRef, 1})
    ->Unit(benchmark::kMicrosecond);

// A retrigger on every 64-sample block, the worst case: the fade of each note-on is still running
// when the next one arrives, so every core of the voice renders in every block (kNumCores = 3).
// Arg 2 (heavy): all tonal layers repitched plus 4 punch retriggers, so each note-on also misses
// the cache with the repitch and retrigger setup on every core (P3-DSP-021/022, D-248).
// Arg 2 = 2: the gate patch of BM_KickVoiceWorstCase, a note-on on every block (750 per second at
// 48 kHz). Reported, not gated: the 5% budget applies to musical use (D-248, BLOCKERS P4 note).
static void BM_KickVoiceRetriggerStorm64(benchmark::State& state) {
    const int level = static_cast<int>(state.range(2));
    auto voice = busyVoice(state, level);
    std::vector<float> buf(64);
    voice->process(buf.data(), buf.size());
    int note = 0;
    for (auto _ : state) {
        voice->noteOn(busyNote(level, note++), 100);
        voice->process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
}
BENCHMARK(BM_KickVoiceRetriggerStorm64)
    ->Args({48000, kQLive, 0})->Args({48000, kQRef, 0})->Args({192000, kQLive, 0})->Args({192000, kQRef, 0})
    ->Args({48000, kQLive, 1})->Args({48000, kQRef, 1})->Args({192000, kQLive, 1})->Args({192000, kQRef, 1})
    ->Args({48000, kQLive, 2})->Args({192000, kQLive, 2})
    ->Unit(benchmark::kMicrosecond);

// A steady 64-sample block of a sounding voice (no note-on), for comparison.
static void BM_KickVoiceBlock64(benchmark::State& state) {
    auto voice = busyVoice(state, static_cast<int>(state.range(2)));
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
    ->Args({48000, kQLive, 0})->Args({48000, kQRef, 0})->Args({192000, kQLive, 0})->Args({192000, kQRef, 0})
    ->Args({48000, kQLive, 1})->Args({48000, kQRef, 1})->Args({192000, kQLive, 1})->Args({192000, kQRef, 1})
    ->Unit(benchmark::kMicrosecond);

// Level lanes (P4-ENG-003, D-563): the voice above at 48 kHz, live, note 30, with 0, 1 or 6 lanes on layer
// levels that run for the whole measurement window. Arg: lanes. Time per block of 64 samples.
static void BM_KickVoiceLevelLanes(benchmark::State& state) {
    using namespace km::engine;
    const auto lanes = static_cast<std::uint32_t>(state.range(0));
    ParamValues v;
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l) {
        const auto layer = static_cast<pid::Layer>(l);
        v.set(pid::layer(layer, pid::LayerSlot::Enabled), 1.0f);
        v.set(pid::layer(layer, pid::LayerSlot::AmpHold), 2000.0f);
        if (l >= lanes) continue;
        v.set(pid::lane(l, pid::LaneSlot::Enabled), 1.0f);
        v.set(pid::lane(l, pid::LaneSlot::Target), static_cast<float>(pid::layer(layer, pid::LayerSlot::Level)));
        v.set(pid::lane(l, pid::LaneSlot::Depth), -0.2f);
        v.set(pid::lane(l, pid::LaneSlot::SyncMode), 0.0f);
        v.set(pid::lane(l, pid::LaneSlot::LengthMs), 2000.0f);
        v.set(pid::lanePoint(l, 1, 1), 1.0f);
        v.set(pid::lanePoint(l, 1, 2), 0.5f);
    }
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(48000.0, 64, km::dsp::RenderQuality::Live);
    voice->setParams(v);
    std::array<float, 64> block{};
    int blocks = 0;
    for (auto _ : state) {
        if (blocks-- == 0) {
            state.PauseTiming();
            voice->reset();
            voice->noteOn(30, 127);
            blocks = 1000; // 1.33 s, inside the lanes
            state.ResumeTiming();
        }
        voice->process(block.data(), block.size());
        benchmark::DoNotOptimize(block.data());
    }
    state.SetItemsProcessed(state.iterations() * 64);
}
BENCHMARK(BM_KickVoiceLevelLanes)->Arg(0)->Arg(1)->Arg(6);

// Bells with lanes (P4-ENG-003, D-696), 128 samples. Args: how many, 0 their frequency and 1 their gain moves, rate factor of the
// segment they sit in, 1 while the lanes run and 0 behind their end. Budget (BRIEF 9b): 8 running at most 16 us at 48 kHz.
static void BM_BellLanes(benchmark::State& state) {
    using namespace km::engine;
    const auto bells = static_cast<std::uint32_t>(state.range(0));
    const bool gain = state.range(1) == 1, runs = state.range(3) == 1;
    const auto factor = static_cast<std::size_t>(state.range(2));
    std::array<km::dsp::MovingBell, 8> bell;
    LevelLanes lanes;
    lanes.prepare(48000.0);
    ParamValues v;
    auto target = [&](std::uint32_t b) { return pid::bell(b, gain ? pid::BellSlot::Gain : pid::BellSlot::Freq); };
    for (std::uint32_t b = 0; b < bells; ++b) {
        v.set(pid::lane(b, pid::LaneSlot::Enabled), 1.0f);
        v.set(pid::lane(b, pid::LaneSlot::Target), static_cast<float>(target(b)));
        v.set(pid::lane(b, pid::LaneSlot::Depth), 0.2f);
        v.set(pid::lane(b, pid::LaneSlot::SyncMode), 0.0f);
        v.set(pid::lane(b, pid::LaneSlot::LengthMs), runs ? 2000.0f : 1.0f);
        for (std::uint32_t p = 0; p < 3; ++p) // moves on every sample up to its end
            for (std::uint32_t field = 0; field < 2; ++field) v.set(pid::lanePoint(b, p, field), 0.5f * static_cast<float>(p));
        v.set(pid::lane(b, pid::LaneSlot::PointCount), 3.0f);
    }
    auto begin = [&] {
        lanes.start(v, 150.0);
        for (std::uint32_t b = 0; b < bells; ++b) {
            lanes.use(target(b), 0.0);
            bell[b].start(48000.0 * static_cast<double>(factor), km::dsp::RbjType::Peak, 1.0);
        }
    };
    std::vector<float> x(32 * factor);
    std::array<float, 32> moving{}, fixed;
    fixed.fill(gain ? 10.0f : 6.0f);
    int blocks = 0;
    for (auto _ : state) {
        if (blocks-- == 0) {
            state.PauseTiming();
            begin();
            blocks = 600;
            state.ResumeTiming();
        }
        for (int part = 0; part < 4; ++part) {
            for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(i % 7) * 0.1f - 0.3f;
            for (std::uint32_t b = 0; b < bells; ++b) {
                lanes.values(target(b), moving.data(), 32);
                bell[b].process(x.data(), gain ? fixed.data() : moving.data(), gain ? moving.data() : fixed.data(), 32, factor);
            }
            benchmark::DoNotOptimize(x.data());
        }
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_BellLanes)
    ->Args({8, 0, 1, 1})->Args({8, 1, 1, 1})->Args({8, 0, 4, 1})->Args({8, 1, 4, 1})->Args({8, 0, 8, 1})->Args({8, 1, 8, 1})->Args({8, 0, 1, 0})
    ->Args({8, 0, 8, 0})
    ->Unit(benchmark::kMicrosecond);

// The engine facade as a host drives it (P5-PLG-001): host values copied and compared, voice, limiter.
// Arg: block size; budgets at 48 kHz: 133 us live and 1.33 us idle per 128 samples (BRIEF 9b).
namespace {
struct EngineRig {
    km::engine::KickEngine engine;
    std::array<float, km::engine::kMaxAutomatable> values{};
    std::vector<float> buf;

    /// Null when the fixture cannot be loaded; an empty name is the default kick.
    static std::unique_ptr<EngineRig> make(const char* fixture, std::size_t block) {
        auto rig = std::make_unique<EngineRig>();
        km::engine::Preset preset;
        if (*fixture != 0 &&
            !km::engine::loadPresetFile(std::string(KM_PRESET_FIXTURE_DIR) + "/" + fixture + ".json", preset).ok)
            return nullptr;
        const auto list = km::engine::hostParams();
        for (std::size_t i = 0; i < list.size(); ++i) rig->values[i] = preset.values.at(list[i].index);
        rig->engine.publish(km::engine::EngineSnapshot{preset.values, preset.macros, preset.curves});
        rig->engine.prepare(48000.0, 512);
        rig->buf.resize(block);
        return rig;
    }
    void block(bool note) {
        const km::engine::MidiEvent on{0, 0x90, 29, 100};
        engine.processBlock(buf.data(), buf.size(), values.data(), 150.0, &on, note ? 1 : 0);
        benchmark::DoNotOptimize(buf.data());
    }
};
} // namespace

static void BM_EngineLiveBlock(benchmark::State& state, const char* fixture) {
    const auto rig = EngineRig::make(fixture, static_cast<std::size_t>(state.range(0)));
    if (!rig) return state.SkipWithError("fixture not found");
    // The first 150 ms of the kick, again and again: every timed block sounds.
    const auto blocks = static_cast<int>(7200 / state.range(0));
    int i = 0;
    for (auto _ : state) {
        if (i++ % blocks == 0) {
            state.PauseTiming();
            rig->engine.reset();
            rig->block(true);
            state.ResumeTiming();
        }
        rig->block(false);
    }
}
BENCHMARK_CAPTURE(BM_EngineLiveBlock, default_kick, "")->Arg(64)->Arg(128)->Unit(benchmark::kMicrosecond);
BENCHMARK_CAPTURE(BM_EngineLiveBlock, heavy_drive_chain, "heavy_drive_chain")->Arg(64)->Arg(128)->Unit(benchmark::kMicrosecond);

static void BM_EngineIdleBlock(benchmark::State& state) {
    const auto rig = EngineRig::make("", 128);
    if (!rig) return state.SkipWithError("fixture not found");
    for (auto _ : state) rig->block(false);
}
BENCHMARK(BM_EngineIdleBlock);

// The same as the plugin runs it, through the preset loader (P5-PRE-001).
static void BM_LoaderIdleBlock(benchmark::State& state) {
    const auto rig = EngineRig::make("", 128);
    if (!rig) return state.SkipWithError("fixture not found");
    const auto loader = std::make_unique<km::engine::PresetLoader>(rig->engine);
    loader->load(km::engine::EngineSnapshot{}, rig->values.data());
    loader->hostValuesWritten();
    for (auto _ : state) {
        loader->beginBlock();
        loader->processBlock(rig->buf.data(), rig->buf.size(), rig->values.data(), 150.0, nullptr, 0);
        benchmark::DoNotOptimize(rig->buf.data());
    }
}
BENCHMARK(BM_LoaderIdleBlock);

// Saving and restoring the state of an instance with a bundled preset, off the audio thread (P5-PLG-004).
struct StateRig {
    StateRig() {
        for (std::size_t i = 0; i < values.size(); ++i)
            values[i] = km::engine::ParamRegistry::instance()[km::engine::hostParams()[i].index].def;
    }
    std::unique_ptr<km::engine::KickEngine> engine = std::make_unique<km::engine::KickEngine>();
    km::engine::PresetLoader loader{*engine};
    km::engine::PresetCatalog catalogue{km::engine::bundledPresets()};
    std::vector<float> values = std::vector<float>(km::engine::hostParams().size());
    km::engine::SessionController controller{
        loader, catalogue,
        {[this](float* v) { std::copy(values.begin(), values.end(), v); },
         [this](const float* v, km::engine::SessionController::Write) { std::copy_n(v, values.size(), values.begin()); }}};
};

static void BM_StateSave(benchmark::State& state) {
    StateRig rig;
    if (!rig.engine->prepare(48000.0, 128) || !rig.controller.loadPreset("raw_01")) return state.SkipWithError("no preset");
    for (auto _ : state) benchmark::DoNotOptimize(rig.controller.save());
}
BENCHMARK(BM_StateSave)->Unit(benchmark::kMillisecond);

static void BM_StateLoad(benchmark::State& state) {
    StateRig rig;
    if (!rig.engine->prepare(48000.0, 128) || !rig.controller.loadPreset("raw_01")) return state.SkipWithError("no preset");
    const std::string saved = rig.controller.save();
    for (auto _ : state)
        if (!rig.controller.restore(saved).ok) return state.SkipWithError("refused");
}
BENCHMARK(BM_StateLoad)->Unit(benchmark::kMillisecond);

// A note-on that also brings a changed parameter: one setParams, the voice's note-on and 128 samples.
static void BM_EngineNoteOnWithChange(benchmark::State& state) {
    const auto rig = EngineRig::make("", 128);
    if (!rig) return state.SkipWithError("fixture not found");
    int i = 0;
    for (auto _ : state) {
        state.PauseTiming();
        rig->engine.reset();
        rig->values[0] = static_cast<float>(-(i++ % 2)); // master.gain
        state.ResumeTiming();
        rig->block(true);
    }
}
BENCHMARK(BM_EngineNoteOnWithChange)->Unit(benchmark::kMicrosecond);

// Cached playback (P4-CCH-003). The executor of these benchmarks works on this thread, between the timed
// blocks, so nothing runs beside them. Budgets at 48 kHz: 8 us per 128 samples of a hit; on top of a live
// note-on the key at most 5 us, find 0.5 us and the job 10 us p99. Reported here, gated in P4-PRF-002.
namespace {
struct StepExecutor final : km::engine::RenderExecutor {
    km::engine::RenderClient* client = nullptr;
    bool start(km::engine::RenderClient& c) noexcept override {
        client = &c;
        return true;
    }
    void stop(km::engine::RenderClient& c) noexcept override { c.handoff().releaseAll(c.cache()); }
    void serve() {
        client->handoff().freeRetired();
        if (auto* entry = client->renderNext(); entry != nullptr && !client->handoff().tryDeliver(entry))
            km::engine::CachedRender::destroy(entry);
    }
};
struct CachedRig {
    StepExecutor executor;
    km::engine::KickEngine engine;
    std::array<float, km::engine::kMaxAutomatable> values{};
    std::array<float, 128> buf{}, right{};
    bool stereo = false;
    explicit CachedRig(bool cached = true) : engine(cached ? &executor : nullptr) {
        const auto& reg = km::engine::ParamRegistry::instance();
        const auto list = km::engine::hostParams();
        for (std::size_t i = 0; i < list.size(); ++i) values[i] = reg[list[i].index].def;
        engine.prepare(48000.0, 128);
    }
    /// Two channels from here on, with the widest side.
    void widen() {
        const auto& reg = km::engine::ParamRegistry::instance();
        km::engine::EngineSnapshot s;
        s.values.setAt(*reg.indexOf("widener.enabled"), 1.0f);
        s.values.setAt(*reg.indexOf("widener.width"), 2.0f);
        s.values.setAt(*reg.indexOf("widener.freq"), 900.0f);
        engine.publish(s);
        const auto list = km::engine::hostParams();
        for (std::size_t i = 0; i < list.size(); ++i) values[i] = s.values.at(list[i].index);
        stereo = true;
    }
    void block(int note = -1) {
        const km::engine::MidiEvent on{0, 0x90, static_cast<std::uint8_t>(note), 100};
        const auto out = stereo ? km::engine::AudioOut(buf.data(), right.data()) : km::engine::AudioOut(buf.data());
        engine.processBlock(out, buf.size(), values.data(), 150.0, &on, note >= 0 ? 1 : 0);
        benchmark::DoNotOptimize(buf.data());
    }
};
void reportP99(benchmark::State& state, std::vector<double>& times) {
    if (times.empty()) return;
    const auto p99 = times.begin() + static_cast<std::ptrdiff_t>(times.size() * 99 / 100);
    std::nth_element(times.begin(), p99, times.end());
    state.counters["p99_us"] = *p99 * 1e6;
}
} // namespace

// One 128-sample block in the first 150 ms of a hit; with argument 1 the block that starts it. 2 and 3: the
// same with two channels and the widest side.
static void BM_EngineCachedBlock(benchmark::State& state) {
    const auto rig = std::make_unique<CachedRig>();
    if (state.range(0) >= 2) rig->widen();
    rig->block(29);
    rig->executor.serve();
    std::vector<double> times;
    times.reserve(std::size_t{1} << 20);
    const bool noteOn = state.range(0) % 2 == 1;
    int i = 0;
    for (auto _ : state) {
        if (noteOn || i++ % 56 == 0) {
            rig->engine.reset();
            if (!noteOn) rig->block(29);
        }
        const double t0 = km::bench::threadCpuMs();
        rig->block(noteOn ? 29 : -1);
        const double seconds = 1e-3 * (km::bench::threadCpuMs() - t0);
        state.SetIterationTime(seconds);
        if (times.size() < times.capacity()) times.push_back(seconds);
    }
    if (rig->stereo && rig->buf == rig->right) state.SkipWithError("no side");
    if (rig->engine.cacheHits() == 0 || rig->engine.cacheMisses() != 1) state.SkipWithError("not a hit");
    reportP99(state, times);
}
BENCHMARK(BM_EngineCachedBlock)->Arg(0)->Arg(1)->Arg(2)->Arg(3)->UseManualTime()->Unit(benchmark::kMicrosecond);

// The block of a note that misses, another note each time; without a worker (0) and with one that never
// answers (1): the difference is key, lookup and job.
static void BM_EngineNoteOnMiss(benchmark::State& state) {
    const auto rig = std::make_unique<CachedRig>(state.range(0) == 1);
    std::vector<double> times;
    times.reserve(std::size_t{1} << 20);
    int i = 0;
    for (auto _ : state) {
        rig->engine.reset();
        const double t0 = km::bench::threadCpuMs();
        rig->block(24 + i++ % 2);
        const double seconds = 1e-3 * (km::bench::threadCpuMs() - t0);
        state.SetIterationTime(seconds);
        if (times.size() < times.capacity()) times.push_back(seconds);
    }
    if (state.range(0) == 1 && rig->engine.jobsPosted() != rig->engine.cacheMisses()) state.SkipWithError("a miss without a job");
    reportP99(state, times);
}
BENCHMARK(BM_EngineNoteOnMiss)->Arg(0)->Arg(1)->UseManualTime()->Unit(benchmark::kMicrosecond);

static void BM_EnginePrepare(benchmark::State& state) {
    const auto engine = std::make_unique<km::engine::KickEngine>(); // 0.9 MB: too close to a 1 MB stack
    for (auto _ : state) benchmark::DoNotOptimize(engine->prepare(static_cast<double>(state.range(0)), 512));
}
BENCHMARK(BM_EnginePrepare)->Arg(48000)->Arg(192000)->Unit(benchmark::kMillisecond);

// P5-PAR-004: the macro pass of one block in which a host value changed, at its largest: eight macros of
// eight curved targets each, all on different parameters. Budget 3 us.
static void BM_ApplyMacros(benchmark::State& state) {
    const auto& reg = km::engine::ParamRegistry::instance();
    km::engine::MacroSet set;
    std::size_t next = 0;
    for (std::size_t m = 0; m < km::engine::kMaxMacros; ++m) {
        km::engine::Macro macro{"bench"};
        while (macro.targetCount < km::engine::kMaxMacroTargets) {
            const auto& spec = reg[reg.automatable()[next++]];
            if (km::engine::isMacroParam(spec.id)) continue;
            macro.addTarget({spec.id, spec.min, spec.max, 0.5f});
        }
        set.add(macro);
    }
    km::engine::ParamValues base, effective;
    for (std::uint32_t m = 0; m < km::engine::kMaxMacros; ++m) base.set(km::engine::pid::macro(m), 0.3f);
    for (auto _ : state) {
        km::engine::applyMacros(set, base, effective);
        benchmark::DoNotOptimize(effective);
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_ApplyMacros);

// Worst case of P3-DSP-021/022 (PR #9 review): five tonal layers repitched +24 semitones (key track
// 1, fixed note 41, played on note 65; live varispeeds +12 of them, D-083) and 8 punch retriggers,
// every layer held, so up to 13 repitched instances overlap, plus a second core during the 5 ms
// crossfade after each note-on. Args: sample rate, quality, host block size, note-on interval in
// ms, retrigger offset in 1/32 beats, amp hold in ms (every layer), tempo in 1/10 BPM, amp decay
// in ms (every layer; 0: the defaults), the minimum peak load the configuration must reach in
// repitch base samples per output sample (0: no check; see below), and the burst: note-ons on that
// many consecutive blocks at the start of each interval (1: one note-on).
// - Bursts of 2 and 3 note-ons (200 ms interval, the 1/32-beat patch, DSP review 1 and 2 of the
//   port, D-248): two and three cores sound together with every repitched stream; gated at 5% like
//   the others. At 300 ms the three-core blocks were under 1% of all blocks and p99 missed them;
//   at 200 ms they reach the p99. A note-on on every block is BM_KickVoiceRetriggerStorm64 Arg 2,
//   reported, not gated.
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
namespace voiceworst {
std::atomic<int> overBudget{0};
std::atomic<int> configErrors{0}; ///< a gated configuration lost its load: always fails

} // namespace voiceworst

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
    const auto burst = static_cast<std::size_t>(state.range(9));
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
        if (b % blocksPerNote < burst) {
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
        voiceworst::configErrors.fetch_add(1);
        return;
    }
    const double periodUs = static_cast<double>(block) / sr * 1e6;
    std::vector<double> us;
    us.reserve(1u << 20);
    (void)km::bench::ticksPerMicrosecond(); // calibrate outside the timed region
    std::size_t b = 0;
    for (auto _ : state) {
        const auto t0 = km::bench::threadTicks();
        if (b < burst) voice->noteOn(65, 100);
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
        voiceworst::overBudget.fetch_add(1);
    }
}
BENCHMARK(BM_KickVoiceWorstCase)
    ->ArgsProduct({{48000, 192000}, {kQLive}, {64, 128}, {53, 300}, {1}, {2000}, {1500}, {0}, {0}, {1}})
    ->Args({48000, kQRef, 64, 300, 1, 2000, 1500, 0, 0, 1})->Args({192000, kQRef, 64, 300, 1, 2000, 1500, 0, 0, 1})
    // Hits beyond the shared-hit history render themselves (D-110): 1/2 beat and 1 beat apart.
    ->ArgsProduct({{48000}, {kQLive}, {64, 128}, {2400}, {16}, {4000}, {1500}, {0}, {0}, {1}})
    ->ArgsProduct({{48000}, {kQLive}, {64, 128}, {3600}, {32}, {4000}, {1500}, {0}, {0}, {1}})
    ->Args({192000, kQLive, 64, 2400, 16, 4000, 1500, 0, 0, 1})->Args({192000, kQLive, 64, 3600, 32, 4000, 1500, 0, 0, 1})
    // No hit can share: 1 beat at 43.9 BPM, maximum hold and decay on every layer, 13 streams
    // (26 base samples per output) at the peak (D-110, D-112).
    ->ArgsProduct({{48000}, {kQLive}, {64, 128}, {12000}, {32}, {4000}, {439}, {8000}, {26}, {1}})
    // Bursts of 2 and 3 note-ons on consecutive blocks every 200 ms, the 1/32-beat patch (D-248).
    ->ArgsProduct({{48000}, {kQLive}, {64, 128}, {200}, {1}, {2000}, {1500}, {0}, {0}, {2, 3}})
    ->Iterations(20000)->UseManualTime()->Unit(benchmark::kMicrosecond);

// The same kick with the band-limited saw (P1-DSP-004): the worst oscillator case for a render.
static void BM_RenderKick2sSaw(benchmark::State& state) {
    km::engine::KickRenderer k;
    k.prepare(48000.0, 512);
    km::engine::SimpleKickParams p;
    p.waveform = km::dsp::Waveform::Saw;
    k.setParams(p);
    std::vector<float> buf(96000);
    for (auto _ : state) {
        k.noteOn(30);
        k.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
}
BENCHMARK(BM_RenderKick2sSaw)->Unit(benchmark::kMillisecond);

// ---- P3 shapers (P3-DSP-004): one shaper in a NonlinearStage, 128 base-rate samples per iteration.
// Arg 0: live IIR 4x + ADAA1; 1: reference FIR 8x + ADAA2. Drive 4 (+12 dB).
template <typename Fn>
static void BM_P3Shaper(benchmark::State& state) {
    const bool ref = state.range(0) == 1;
    km::dsp::NonlinearStage<km::dsp::ShaperStage<Fn>> st;
    st.template stage<0>().setDrive(4.0f);
    st.prepare(48000.0, 128, ref ? km::dsp::RenderQuality::Reference : km::dsp::RenderQuality::Live);
    std::vector<float> buf(128);
    for (auto _ : state) {
        for (std::size_t i = 0; i < buf.size(); ++i) buf[i] = 0.8f * static_cast<float>(i % 64) / 64.0f - 0.4f;
        st.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK_TEMPLATE(BM_P3Shaper, km::dsp::shape::Diode)->Arg(0)->Arg(1);
BENCHMARK_TEMPLATE(BM_P3Shaper, km::dsp::shape::HalfSine)->Arg(0)->Arg(1);
BENCHMARK_TEMPLATE(BM_P3Shaper, km::dsp::shape::Inflator)->Arg(0)->Arg(1);
BENCHMARK_TEMPLATE(BM_P3Shaper, km::dsp::shape::Wavefolder)->Arg(0)->Arg(1);
BENCHMARK_TEMPLATE(BM_P3Shaper, km::dsp::shape::Bitcrusher)->Arg(0)->Arg(1);
BENCHMARK_TEMPLATE(BM_P3Shaper, km::dsp::shape::Waveshaper)->Arg(0)->Arg(1);

// ---- Worst realistic shaper chain per 2 s kick (D-019): four shaper groups, each in its own
// oversampling pair with the drive-aware policy, on a full-scale kick-like sweep (400 Hz to 50 Hz).
// Group 1 tanh, group 2 diode, group 3 wavefolder, group 4 inflator into the final hard clip.
// Arg 0: drive in dB of every group; Arg 1: 1 reference, 0 live. Budget (reference): 150 ms per kick.
static void BM_ShaperChainKick2s(benchmark::State& state) {
    using namespace km::dsp;
    const double drive = std::pow(10.0, static_cast<double>(state.range(0)) / 20.0);
    const RenderQuality q = state.range(1) == 1 ? RenderQuality::Reference : RenderQuality::Live;
    NonlinearStage<ShaperStage<shape::Tanh>> g1;
    NonlinearStage<ShaperStage<shape::Diode>> g2;
    NonlinearStage<ShaperStage<shape::Wavefolder>> g3;
    NonlinearStage<ShaperStage<shape::Inflator>, ShaperStage<shape::HardClip>> g4;
    g1.stage<0>().setDrive(static_cast<float>(drive));
    g2.stage<0>().setDrive(static_cast<float>(drive));
    g3.stage<0>().setDrive(static_cast<float>(drive));
    g4.stage<0>().setDrive(static_cast<float>(drive));
    g1.prepare(48000.0, 128, q, drive);
    g2.prepare(48000.0, 128, q, drive);
    g3.prepare(48000.0, 128, q, drive);
    g4.prepare(48000.0, 128, q, drive);
    std::vector<float> kick(96000), buf(96000);
    double phase = 0.0;
    for (std::size_t i = 0; i < kick.size(); ++i) {
        const double t = static_cast<double>(i) / 48000.0;
        phase += 2.0 * std::numbers::pi * (50.0 + 350.0 * std::exp(-t / 0.04)) / 48000.0;
        kick[i] = static_cast<float>(std::sin(phase));
    }
    for (auto _ : state) {
        buf = kick;
        for (std::size_t i = 0; i < buf.size(); i += 128) {
            g1.process(buf.data() + i, 128);
            g2.process(buf.data() + i, 128);
            g3.process(buf.data() + i, 128);
            g4.process(buf.data() + i, 128);
        }
        benchmark::DoNotOptimize(buf.data());
    }
    state.counters["factor"] = g1.oversampler().factor();
}
BENCHMARK(BM_ShaperChainKick2s)
    ->Args({12, 1})->Args({18, 1})->Args({24, 1})->Args({25, 1})->Args({30, 1})->Args({36, 1})->Args({48, 1})
    ->Args({0, 0})->Args({12, 0})->Args({24, 0})->Args({25, 0})->Args({36, 0})->Args({48, 0})
    ->Unit(benchmark::kMillisecond);

// Upper bound: four groups of the most expensive shaper under ADAA2 (diode: tanh antiderivatives
// on both halves), same input and policy. Arg 0: drive in dB. Reference only.
static void BM_DiodeChainKick2s(benchmark::State& state) {
    using namespace km::dsp;
    const double drive = std::pow(10.0, static_cast<double>(state.range(0)) / 20.0);
    std::array<NonlinearStage<ShaperStage<shape::Diode>>, 4> g;
    for (auto& s : g) {
        s.stage<0>().setDrive(static_cast<float>(drive));
        s.prepare(48000.0, 128, RenderQuality::Reference, drive);
    }
    std::vector<float> kick(96000), buf(96000);
    double phase = 0.0;
    for (std::size_t i = 0; i < kick.size(); ++i) {
        const double t = static_cast<double>(i) / 48000.0;
        phase += 2.0 * std::numbers::pi * (50.0 + 350.0 * std::exp(-t / 0.04)) / 48000.0;
        kick[i] = static_cast<float>(std::sin(phase));
    }
    for (auto _ : state) {
        buf = kick;
        for (std::size_t i = 0; i < buf.size(); i += 128)
            for (auto& s : g) s.process(buf.data() + i, 128);
        benchmark::DoNotOptimize(buf.data());
    }
    state.counters["factor"] = g[0].oversampler().factor();
}
BENCHMARK(BM_DiodeChainKick2s)->Arg(12)->Arg(18)->Arg(24)->Arg(25)->Arg(30)->Arg(36)->Arg(48)->Unit(benchmark::kMillisecond);

// ---- Reference budget gate for the shaper groups of one 2 s kick (BRIEF 9b; DECISIONS D-022).
// Every shaper type (each waveshaper curve separately, the diode at asymmetry 0.5 and 1, the drawn
// curve) runs as FOUR identical reference groups, each in its own oversampling pair prepared with
// the per-stage settings (NonlinearStage::qualitySettingsForStages, D-124: D-019 per stage with
// D-089, D-122 and D-121, so the tanh family runs reference FIR 8x above drive 16), on a kick-like
// 400 Hz to 50 Hz sweep in 128-sample blocks; the mixed chain of BM_ShaperChainKick2s is one more
// case, and three multi-shaper groups (diode 0.5, tanh or waveshaper atan at the case's drive into
// a unity hard clip, in one oversampling pair) three more (PR #7 review round 4; the atan group
// carries the D-126 group opt-in, as the engine would set it for that covered layout), and three
// more pairs from PR #7 round 5: [diode 0.5 at the case's drive, unity tanh], two diodes 0.5 and
// two tanh, both at the case's drive. D-139 rejects these four layouts above drive 16 (two
// shapers outside their linear range: [diode 0.5, hard clip] and the three pairs); their cases
// stay here on the known-over list (bench/BenchGate.h, kKnownOver): printed as KNOWN OVER, failing
// only above their bound. Arg 0: case (kWorstCases). Arg 1: drive (gateDrive()), 0 = 16.01 (just
// above the 16x threshold, most samples in the shapers' mid range), 1 = 32 (+30.1 dB, above every
// fast-path switch at 20). The multi-shaper cases (D-190: a group with two shapers outside their
// linear range runs reference FIR 8x up to kMultiShaperRejectAboveArgument on its largest
// slope-weighted argument and is rejected above; there is no 16x tier) also run at 2 = the last
// accepted float of that limit, 3 = just above it and 4 = drive 1.5, with two more layouts there,
// [waveshaper atan d, hard clip 2.0] and [waveshaper atan d, hard clip d]. An accepted case there
// must stay within the share (no list); a rejected one new at its drive is on
// kKnownOverRejectedPerDrive per name and drive (D-191), else on kKnownOver by name.
// Arg 2: input, 0 full scale with the groups in series (each fed the previous one's output, so
// saturated flat tops repeat), 1 -20 dBFS in series, 2 full scale with every group fed the
// input, 3 to 12 flat tops with a noise floor, every group fed the input (flatTopInput: the
// clipped output of an earlier group, plus a click or noise tail under it; the oversampled steps
// then sit near the 1e-5 relative ill-conditioning threshold of ADAA2).
// Arg 3: 1 reference (gated), 0 live (reported only).
// SETUP CHECK (D-168, D-191): before the pass km_bench checks that every case whose layout
// checkLayout() rejects is on kKnownOver or on kKnownOverRejectedPerDrive at its drive, that every
// kKnownOver name and every per-drive entry has such a rejected case, and every accepted-16x entry
// (none since D-190) an accepted one; a rejected case is decided only by those lists, an accepted
// one never.
// GATE (D-125, D-166): a reference case reads the thread CPU time of its fastest iteration
// (best_ms, ThreadCpuTime.h; time the thread spends preempted by other load does not count;
// best_wall_ms is the wall time, reported only). A reading over kShaperShareMs (or a listed
// case's bound) is re-measured straight away, up to kConfirmRounds more rounds of kIterations. A
// case still over is PENDING: after the whole pass it is re-measured in up to
// kDeferredConfirmRounds rounds separated by a growing back-off (10, 30, 90 s), and it fails,
// making km_bench exit nonzero, only when every one of those reads over too, so a load burst of
// several seconds cannot fail it. With KM_BENCH_REPORT_ONLY=1 nothing is re-measured (D-127:
// nothing is decided there); the case keeps its timing, is labelled "OVER BUDGET (unconfirmed,
// report only)" (or KNOWN OVER, likewise unconfirmed) and printed, and km_bench exits 0. The gate
// registers Repetitions(1), so --benchmark_repetitions (bench.yml: 5) does not multiply it; it is
// already a best of kIterations. Measure on an idle machine.
namespace worst {

constexpr double kKickBudgetMs = 150.0; // BRIEF 9b: background render of a 2 s kick, reference
constexpr double kShaperShareMs = 120.0; // share of it for four shaper groups (DECISIONS D-022)
constexpr int kIterations = 11;          // per round; best_ms is the fastest
constexpr int kConfirmRounds = 2;        // re-measure rounds before a reading over the share counts
std::atomic<int> overBudget{0};
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996) // getenv: read once during static initialisation, single thread
#endif
const bool kReportOnly = km::bench::reportOnly(std::getenv("KM_BENCH_REPORT_ONLY"));
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

using namespace km::dsp;

enum Case : int {
    kHardClip, kTanh, kCubic, kSineFold, kDiodeHalf, kDiodeFull, kHalfSine, kInflator, kWavefolder,
    kBitcrusher, kWsTanh, kWsAtan, kWsAlgebraic, kWsCubic, kWsHardClip, kDrawn, kDiodeHalfClip, kTanhClip,
    kWsAtanClip, kDiodeHalfTanh, kDiodeHalfDiodeHalf, kTanhTanh, kMixed,
    // D-165, D-190: only at the multi-shaper drives (gateDriveArgs()).
    kWsAtanClip2, kWsAtanClipD,
    // D-210 d (PR #7 round 9): accepted pairs of monotone saturators with each stage at its OWN
    // limit (prepareOwnLimits(), ownLimitCase()): the costliest of every pair family measured.
    kOwnTanhDiodeHalf, kOwnWsTanhWsTanh, kOwnDiodeHalfWsTanh, kOwnWsTanhDiodeHalf, kOwnDiodeQuarterDiodeQuarter,
    kOwnOverdriveDiodeHalf, kOwnAlgebraicDiodeHalf, kOwnAtanTanh, kOwnDiodeHalfTanh, kOwnWsAtanDiodeQuarter,
    // D-214: the three families that topped the single-thread screen of 27 accepted pairs; at the
    // limit only (ownLimitOnlyAtLimit()).
    kOwnInflatorMinusDiodeZero, kOwnInflatorPlusDiodeThreeQuarter, kOwnDiodeQuarterTanh,
    kCaseCount
};

const char* caseName(int c) {
    static constexpr const char* names[kCaseCount] = {
        "hard clip", "tanh", "cubic", "sine fold", "diode asym 0.5", "diode asym 1", "half-sine", "inflator",
        "wavefolder", "bitcrusher 8 bit", "waveshaper tanh", "waveshaper atan", "waveshaper algebraic",
        "waveshaper cubic", "waveshaper hard clip", "drawn curve", "[diode asym 0.5, hard clip]",
        "[tanh, hard clip]", "[waveshaper atan, hard clip]", "[diode asym 0.5, tanh unity]",
        "[diode asym 0.5, diode asym 0.5]", "[tanh, tanh]", "mixed chain", "[waveshaper atan, hard clip 2.0]",
        "[waveshaper atan, hard clip at drive]",
        "[tanh, diode asym 0.5] own limits", "[waveshaper tanh, waveshaper tanh] own limits",
        "[diode asym 0.5, waveshaper tanh] own limits", "[waveshaper tanh, diode asym 0.5] own limits",
        "[diode asym 0.25, diode asym 0.25] own limits", "[overdrive, diode asym 0.5] own limits",
        "[algebraic, diode asym 0.5] own limits", "[atan, tanh] own limits", "[diode asym 0.5, tanh] own limits",
        "[waveshaper atan, diode asym 0.25] own limits", "[inflator curve -25, diode asym 0] own limits",
        "[inflator curve +25, diode asym 0.75] own limits", "[diode asym 0.25, tanh] own limits"};
    return c >= 0 && c < kCaseCount ? names[c] : "?";
}

std::vector<float> kickInput(double amp) {
    std::vector<float> kick(96000);
    double phase = 0.0;
    for (std::size_t i = 0; i < kick.size(); ++i) {
        const double t = static_cast<double>(i) / 48000.0;
        phase += 2.0 * std::numbers::pi * (50.0 + 350.0 * std::exp(-t / 0.04)) / 48000.0;
        kick[i] = static_cast<float>(amp * std::sin(phase));
    }
    return kick;
}

// Flat-topped inputs: inputs 3 to 12. (input - 3) / 5 picks the top level (0: 1.0, 1: 0.2) and
// (input - 3) % 5 the noise floor (-100, -90, -80, -70, -60 dBFS peak). The sweep is driven 4x into
// a hard clip at the top level (flat for about 84% of each period), plus seeded noise,
// uniform in [-a, a] with a the noise floor.
constexpr int kFirstFlatInput = 3;
constexpr int kFlatInputCount = 10;
constexpr double kFlatTops[] = {1.0, 0.2};
constexpr int kNoiseDb[] = {-100, -90, -80, -70, -60};

std::vector<float> flatTopInput(int input) {
    const int k = input - kFirstFlatInput;
    const double top = kFlatTops[k / 5];
    const double a = std::pow(10.0, kNoiseDb[k % 5] / 20.0);
    std::vector<float> x = kickInput(1.0);
    std::uint32_t r = 0x2545F491u; // xorshift32, fixed seed: the same input on every run
    for (auto& v : x) {
        r ^= r << 13;
        r ^= r >> 17;
        r ^= r << 5;
        const double u = static_cast<double>(r) / 4294967296.0 * 2.0 - 1.0;
        v = static_cast<float>(top * std::clamp(4.0 * static_cast<double>(v), -1.0, 1.0) + a * u);
    }
    return x;
}

std::vector<float> gateInput(int input) {
    if (input >= kFirstFlatInput) return flatTopInput(input);
    return kickInput(input == 1 ? 0.1 : 1.0);
}

/// Every group fed the input (instead of the previous group's output).
bool eachFed(int input) { return input == 2 || input >= kFirstFlatInput; }

const char* inputName(int input) {
    static constexpr const char* names[] = {
        "full scale, series", "-20 dBFS, series", "full scale, each fed",
        "tops 1.0 + noise -100 dBFS, each fed", "tops 1.0 + noise -90 dBFS, each fed",
        "tops 1.0 + noise -80 dBFS, each fed", "tops 1.0 + noise -70 dBFS, each fed",
        "tops 1.0 + noise -60 dBFS, each fed", "tops 0.2 + noise -100 dBFS, each fed",
        "tops 0.2 + noise -90 dBFS, each fed", "tops 0.2 + noise -80 dBFS, each fed",
        "tops 0.2 + noise -70 dBFS, each fed", "tops 0.2 + noise -60 dBFS, each fed"};
    return input >= 0 && input < kFirstFlatInput + kFlatInputCount ? names[input] : "?";
}

/// Times one gate iteration: thread CPU ms (the gated reading) and wall ms (reported).
struct Timing {
    double best = 1e30;
    double bestWall = 1e30;
    template <typename Body>
    double once(Body&& body) {
        const double c0 = km::bench::threadCpuMs();
        const auto w0 = std::chrono::steady_clock::now();
        body();
        const double cpu = km::bench::threadCpuMs() - c0;
        bestWall = std::min(bestWall, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - w0).count());
        best = std::min(best, cpu);
        return cpu;
    }
};

/// One prepared gate case: its groups and input, owned; run() is one timed iteration. The
/// end-of-pass confirmation (D-166) prepares a pending case again and times run() again.
/// `supported`: checkLayout() of every group of the case (D-139, D-165; D-168 setup check).
struct Prepared {
    std::function<void()> run;
    int factor = 0;
    bool supported = true;
};

/// Four groups; `setup(group)` configures the stages of one group before its prepare.
template <typename Group, typename Setup>
Prepared prepareFour(Setup setup, RenderQuality q, int input) {
    auto g = std::make_shared<std::array<Group, 4>>();
    Prepared p;
    for (auto& s : *g) {
        setup(s);
        p.supported = p.supported && s.checkLayout().supported();
        s.prepare(48000.0, 128, s.qualitySettingsForStages(q)); // the renderers' per-stage settings
    }
    auto kick = std::make_shared<const std::vector<float>>(gateInput(input));
    auto buf = std::make_shared<std::vector<float>>(kick->size());
    p.factor = (*g)[0].oversampler().factor();
    p.run = [g, kick, buf, input] {
        std::vector<float>& b = *buf;
        const auto run = [&b](Group& group) {
            for (std::size_t i = 0; i < b.size(); i += 128) group.process(b.data() + i, 128);
        };
        if (eachFed(input)) {
            for (auto& s : *g) {
                std::copy(kick->begin(), kick->end(), b.begin());
                run(s);
            }
        } else {
            std::copy(kick->begin(), kick->end(), b.begin());
            for (auto& s : *g) run(s);
        }
        benchmark::DoNotOptimize(b.data());
    };
    return p;
}

template <typename Fn, typename Configure>
Prepared prepareShaper(Configure configure, double drive, RenderQuality q, int input) {
    return prepareFour<NonlinearStage<ShaperStage<Fn>>>(
        [&](auto& s) {
            Fn fn;
            configure(fn);
            s.template stage<0>().setShaper(fn);
            s.template stage<0>().setDrive(static_cast<float>(drive));
        },
        q, input);
}

/// A shaper at `drive` into a hard clip at `clipDrive` (unity by default), both in one
/// oversampling pair (one group). `groupFir8x`: the D-126 group opt-in, set only for layouts the
/// kick-band gate and the 8x ratchet cover (test_aliasing_kick_band.cpp), as the engine would.
template <typename Fn, typename Configure>
Prepared prepareIntoClip(Configure configure, double drive, RenderQuality q, int input, bool groupFir8x = false,
                         double clipDrive = 1.0) {
    return prepareFour<NonlinearStage<ShaperStage<Fn>, ShaperStage<shape::HardClip>>>(
        [&](auto& s) {
            Fn fn;
            configure(fn);
            s.template stage<0>().setShaper(fn);
            s.template stage<0>().setDrive(static_cast<float>(drive));
            s.template stage<1>().setDrive(static_cast<float>(clipDrive));
            s.setReferenceFir8xAtHighDrive(groupFir8x);
        },
        q, input);
}

/// Two shapers in one oversampling pair (one group), the first at `drive`, the second at `drive2`
/// (PR #7 round 5: layouts that D-139 rejects above drive 16, kept in the gate on its known-over
/// list; PR #7 round 6: the same layouts at reference 16x below 16, D-165).
template <typename Fn1, typename Fn2, typename Configure1, typename Configure2>
Prepared preparePair(Configure1 configure1, double drive, Configure2 configure2, double drive2, RenderQuality q,
                     int input) {
    return prepareFour<NonlinearStage<ShaperStage<Fn1>, ShaperStage<Fn2>>>(
        [&](auto& s) {
            Fn1 a;
            configure1(a);
            Fn2 b;
            configure2(b);
            s.template stage<0>().setShaper(a);
            s.template stage<1>().setShaper(b);
            s.template stage<0>().setDrive(static_cast<float>(drive));
            s.template stage<1>().setDrive(static_cast<float>(drive2));
        },
        q, input);
}

template <typename Fn>
Prepared preparePlain(double drive, RenderQuality q, int input) {
    return prepareShaper<Fn>([](Fn&) {}, drive, q, input);
}

// Shaper setups of the own-limit pairs (D-210 d): the shape and its parameters.
struct TanhSetup {
    using Fn = shape::Tanh;
    static void set(Fn&) {}
};
struct AtanSetup {
    using Fn = shape::Atan;
    static void set(Fn&) {}
};
struct AlgebraicSetup {
    using Fn = shape::Algebraic;
    static void set(Fn&) {}
};
struct OverdriveSetup {
    using Fn = shape::Overdrive;
    static void set(Fn&) {}
};
struct DiodeHalfSetup {
    using Fn = shape::Diode;
    static void set(Fn& d) { d.setAsymmetry(0.5); }
};
struct DiodeQuarterSetup {
    using Fn = shape::Diode;
    static void set(Fn& d) { d.setAsymmetry(0.25); }
};
struct DiodeZeroSetup {
    using Fn = shape::Diode;
    static void set(Fn& d) { d.setAsymmetry(0.0); }
};
struct DiodeThreeQuarterSetup {
    using Fn = shape::Diode;
    static void set(Fn& d) { d.setAsymmetry(0.75); }
};
struct InflatorMinusSetup {
    using Fn = shape::Inflator;
    static void set(Fn& f) { f.setCurve(-0.25); }
};
struct InflatorPlusSetup {
    using Fn = shape::Inflator;
    static void set(Fn& f) { f.setCurve(0.25); }
};
struct WsTanhSetup {
    using Fn = shape::Waveshaper;
    static void set(Fn& w) { w.setCurve(shape::Waveshaper::Curve::Tanh); }
};
struct WsAtanSetup {
    using Fn = shape::Waveshaper;
    static void set(Fn& w) { w.setCurve(shape::Waveshaper::Curve::Atan); }
};

/// Largest float drive in [1e-3, 64] for which `within` holds (it holds up to some drive and
/// fails above it): bisection on the float bit patterns, as the grid test. Control side.
template <typename Pred>
float lastDriveWithin(Pred within) {
    const float lo = 1.0e-3f, hi = 64.0f;
    if (!within(lo)) return lo;
    if (within(hi)) return hi;
    std::uint32_t a = std::bit_cast<std::uint32_t>(lo), b = std::bit_cast<std::uint32_t>(hi);
    while (b - a > 1) {
        const std::uint32_t m = a + (b - a) / 2;
        if (within(std::bit_cast<float>(m))) a = m;
        else b = m;
    }
    return std::bit_cast<float>(a);
}

/// Two saturators in one group, EACH AT ITS OWN LIMIT for `argument` (D-210 d; the gate's drive
/// value is read as the slope-weighted argument of both stages): the first stage at the largest
/// drive whose own argument stays at or under `argument`, then the second at the largest drive
/// that keeps the group's largest argument there, with the first fixed. checkLayout() supplies
/// the arguments, so the case follows the layout rule (each stage judged at full scale or above).
/// At the two-shaper limit (drive index 2) this is the corner the grid test measures.
template <typename A, typename B>
Prepared prepareOwnLimits(double argument, RenderQuality q, int input) {
    using G = NonlinearStage<ShaperStage<typename A::Fn>, ShaperStage<typename B::Fn>>;
    const auto configure = [](G& g, float d0, float d1) {
        typename A::Fn a;
        A::set(a);
        typename B::Fn b;
        B::set(b);
        g.template stage<0>().setShaper(a);
        g.template stage<1>().setShaper(b);
        g.template stage<0>().setDrive(d0);
        g.template stage<1>().setDrive(d1);
    };
    const auto probe = std::make_unique<G>();
    const float d0 = lastDriveWithin([&](float d) {
        configure(*probe, d, 1.0e-3f);
        return probe->checkLayout().maxArgument <= argument;
    });
    const float d1 = lastDriveWithin([&](float d) {
        configure(*probe, d0, d);
        return probe->checkLayout().maxArgument <= argument;
    });
    return prepareFour<G>([&](auto& s) { configure(s, d0, d1); }, q, input);
}

Prepared prepareWaveshaper(shape::Waveshaper::Curve curve, double drive, RenderQuality q, int input) {
    return prepareShaper<shape::Waveshaper>([curve](shape::Waveshaper& w) { w.setCurve(curve); }, drive, q, input);
}

/// The mixed chain of BM_ShaperChainKick2s: tanh, diode, wavefolder, inflator into hard clip.
Prepared prepareMixed(double drive, RenderQuality q, int input) {
    struct Groups {
        NonlinearStage<ShaperStage<shape::Tanh>> g1;
        NonlinearStage<ShaperStage<shape::Diode>> g2;
        NonlinearStage<ShaperStage<shape::Wavefolder>> g3;
        NonlinearStage<ShaperStage<shape::Inflator>, ShaperStage<shape::HardClip>> g4;
    };
    auto g = std::make_shared<Groups>();
    g->g1.stage<0>().setDrive(static_cast<float>(drive));
    g->g2.stage<0>().setDrive(static_cast<float>(drive));
    g->g3.stage<0>().setDrive(static_cast<float>(drive));
    g->g4.stage<0>().setDrive(static_cast<float>(drive));
    Prepared p;
    p.supported = g->g1.checkLayout().supported() && g->g2.checkLayout().supported() &&
                  g->g3.checkLayout().supported() && g->g4.checkLayout().supported();
    g->g1.prepare(48000.0, 128, g->g1.qualitySettingsForStages(q));
    g->g2.prepare(48000.0, 128, g->g2.qualitySettingsForStages(q));
    g->g3.prepare(48000.0, 128, g->g3.qualitySettingsForStages(q));
    g->g4.prepare(48000.0, 128, g->g4.qualitySettingsForStages(q));
    p.factor = g->g1.oversampler().factor();
    auto kick = std::make_shared<const std::vector<float>>(gateInput(input));
    auto buf = std::make_shared<std::vector<float>>(kick->size());
    p.run = [g, kick, buf, input] {
        std::vector<float>& b = *buf;
        const auto run = [&b](auto& group) {
            for (std::size_t i = 0; i < b.size(); i += 128) group.process(b.data() + i, 128);
        };
        const auto fresh = [&] { std::copy(kick->begin(), kick->end(), b.begin()); };
        fresh();
        run(g->g1);
        if (eachFed(input)) fresh();
        run(g->g2);
        if (eachFed(input)) fresh();
        run(g->g3);
        if (eachFed(input)) fresh();
        run(g->g4);
        benchmark::DoNotOptimize(b.data());
    };
    return p;
}

Prepared prepareCase(int c, double drive, RenderQuality q, int input) {
    using C = shape::Waveshaper::Curve;
    switch (c) {
    case kHardClip: return preparePlain<shape::HardClip>(drive, q, input);
    case kTanh: return preparePlain<shape::Tanh>(drive, q, input);
    case kCubic: return preparePlain<shape::Cubic>(drive, q, input);
    case kSineFold: return preparePlain<shape::SineFold>(drive, q, input);
    case kDiodeHalf: return prepareShaper<shape::Diode>([](shape::Diode& d) { d.setAsymmetry(0.5); }, drive, q, input);
    case kDiodeFull: return prepareShaper<shape::Diode>([](shape::Diode& d) { d.setAsymmetry(1.0); }, drive, q, input);
    case kHalfSine: return preparePlain<shape::HalfSine>(drive, q, input);
    case kInflator: return preparePlain<shape::Inflator>(drive, q, input);
    case kWavefolder: return preparePlain<shape::Wavefolder>(drive, q, input);
    case kBitcrusher:
        return prepareShaper<shape::Bitcrusher>([](shape::Bitcrusher& b) { b.setCharacter(0.0); }, drive, q, input);
    case kWsTanh: return prepareWaveshaper(C::Tanh, drive, q, input);
    case kWsAtan: return prepareWaveshaper(C::Atan, drive, q, input);
    case kWsAlgebraic: return prepareWaveshaper(C::Algebraic, drive, q, input);
    case kWsCubic: return prepareWaveshaper(C::Cubic, drive, q, input);
    case kWsHardClip: return prepareWaveshaper(C::HardClip, drive, q, input);
    case kDrawn: {
        // One curve per group: a DrawnCurve has a single consumer.
        static std::array<DrawnCurve, 4> curves;
        static bool ready = false;
        if (!ready) {
            const CurvePoint pts[] = {{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}};
            for (auto& cv : curves) cv.setPoints(pts);
            ready = true;
        }
        std::size_t next = 0;
        return prepareFour<NonlinearStage<DrawnShaperStage>>(
            [&](auto& s) {
                s.template stage<0>().setSource(&curves[next++ % curves.size()]);
                s.template stage<0>().setDrive(static_cast<float>(drive));
            },
            q, input);
    }
    case kDiodeHalfClip:
        return prepareIntoClip<shape::Diode>([](shape::Diode& d) { d.setAsymmetry(0.5); }, drive, q, input);
    case kTanhClip: return prepareIntoClip<shape::Tanh>([](shape::Tanh&) {}, drive, q, input);
    case kWsAtanClip:
        return prepareIntoClip<shape::Waveshaper>([](shape::Waveshaper& w) { w.setCurve(C::Atan); }, drive, q, input,
                                                  true); // D-126
    case kDiodeHalfTanh:
        return preparePair<shape::Diode, shape::Tanh>([](shape::Diode& d) { d.setAsymmetry(0.5); }, drive,
                                                      [](shape::Tanh&) {}, 1.0, q, input);
    case kDiodeHalfDiodeHalf:
        return preparePair<shape::Diode, shape::Diode>([](shape::Diode& d) { d.setAsymmetry(0.5); }, drive,
                                                       [](shape::Diode& d) { d.setAsymmetry(0.5); }, drive, q, input);
    case kTanhTanh:
        return preparePair<shape::Tanh, shape::Tanh>([](shape::Tanh&) {}, drive, [](shape::Tanh&) {}, drive, q, input);
    case kWsAtanClip2:
        return prepareIntoClip<shape::Waveshaper>([](shape::Waveshaper& w) { w.setCurve(C::Atan); }, drive, q, input,
                                                  false, 2.0);
    case kWsAtanClipD:
        return prepareIntoClip<shape::Waveshaper>([](shape::Waveshaper& w) { w.setCurve(C::Atan); }, drive, q, input,
                                                  false, drive);
    // D-210 d: `drive` is the slope-weighted argument of both stages (prepareOwnLimits()).
    case kOwnTanhDiodeHalf: return prepareOwnLimits<TanhSetup, DiodeHalfSetup>(drive, q, input);
    case kOwnWsTanhWsTanh: return prepareOwnLimits<WsTanhSetup, WsTanhSetup>(drive, q, input);
    case kOwnDiodeHalfWsTanh: return prepareOwnLimits<DiodeHalfSetup, WsTanhSetup>(drive, q, input);
    case kOwnWsTanhDiodeHalf: return prepareOwnLimits<WsTanhSetup, DiodeHalfSetup>(drive, q, input);
    case kOwnDiodeQuarterDiodeQuarter: return prepareOwnLimits<DiodeQuarterSetup, DiodeQuarterSetup>(drive, q, input);
    case kOwnOverdriveDiodeHalf: return prepareOwnLimits<OverdriveSetup, DiodeHalfSetup>(drive, q, input);
    case kOwnAlgebraicDiodeHalf: return prepareOwnLimits<AlgebraicSetup, DiodeHalfSetup>(drive, q, input);
    case kOwnAtanTanh: return prepareOwnLimits<AtanSetup, TanhSetup>(drive, q, input);
    case kOwnDiodeHalfTanh: return prepareOwnLimits<DiodeHalfSetup, TanhSetup>(drive, q, input);
    case kOwnWsAtanDiodeQuarter: return prepareOwnLimits<WsAtanSetup, DiodeQuarterSetup>(drive, q, input);
    case kOwnInflatorMinusDiodeZero: return prepareOwnLimits<InflatorMinusSetup, DiodeZeroSetup>(drive, q, input);
    case kOwnInflatorPlusDiodeThreeQuarter:
        return prepareOwnLimits<InflatorPlusSetup, DiodeThreeQuarterSetup>(drive, q, input);
    case kOwnDiodeQuarterTanh: return prepareOwnLimits<DiodeQuarterSetup, TanhSetup>(drive, q, input);
    default: return prepareMixed(drive, q, input);
    }
}

/// Drive of BM_WorstCaseKick2s Arg 1: 0 = 16.01 (just above the 16x threshold), 1 = 32, and for
/// the multi-shaper cases (D-190) 2 = the last accepted float of the two-shaper limit
/// (largestFloatAtMost(kMultiShaperRejectAboveArgument): the largest drive accepted at FIR 8x for
/// a group whose largest argument is its first shaper's drive), 3 = just above it (rejected, the
/// fail-safe 16x) and 4 = 1.5, a moderate drive where most multi-shaper layouts are accepted, so
/// the cost of an accepted layout is gated at two drives.
double gateDrive(int driveArg) {
    switch (driveArg) {
    case 0: return 16.01;
    case 1: return 32.0;
    case 2: return static_cast<double>(largestFloatAtMost(kMultiShaperRejectAboveArgument));
    case 3: return kMultiShaperRejectAboveArgument + 0.01;
    default: return 1.5;
    }
}

/// Cases that also run at drives 2, 3 and 4 (D-190): every group with two shapers outside their
/// linear range at those drives.
bool multiShaperCase(int c) {
    return c == kDiodeHalfClip || c == kDiodeHalfTanh || c == kDiodeHalfDiodeHalf || c == kTanhTanh ||
           c == kWsAtanClip2 || c == kWsAtanClipD;
}

/// Own-limit pairs (D-210 d): accepted layouts only, each stage at the largest drive whose
/// slope-weighted argument is the gate's drive value. They run at index 2 (both stages at the
/// two-shaper limit, the corner the grid measures) and index 4 (both at argument 1.5), never at a
/// rejected drive, so they need no known-over entry and are decided by the share alone.
bool ownLimitCase(int c) { return c >= kOwnTanhDiodeHalf && c < kCaseCount; }
/// The D-214 additions run at the limit only (index 2): every own-limit pair measured costs most
/// there or within its own run-to-run spread of it, and each drive index is 13 more gate cases.
bool ownLimitOnlyAtLimit(int c) { return c >= kOwnInflatorMinusDiodeZero && c < kCaseCount; }

/// Drive indices registered for a reference case.
std::vector<int> gateDriveArgs(int c) {
    std::vector<int> d;
    if (c <= kMixed) d = {0, 1};
    if (multiShaperCase(c)) {
        d.push_back(2);
        d.push_back(3);
        d.push_back(4);
    }
    if (ownLimitCase(c)) d = {2, 4};
    if (ownLimitOnlyAtLimit(c)) d = {2};
    return d;
}

/// A reference case still over its threshold after the immediate rounds (D-166).
struct Pending {
    int c;
    int driveArg;
    int input;
    const km::bench::KnownOver* known;
    std::string label;
};
std::vector<Pending> pending;           // filled by BM_WorstCaseKick2s, read by main()
std::vector<km::bench::PendingCase> pendingReadings;

/// Failure message of a confirmed over case.
std::string overMessage(const std::string& label, double best, const km::bench::KnownOver* known, bool reportOnly) {
    const std::string_view tag = km::bench::overLabel(reportOnly);
    char msg[400];
    if (known != nullptr) {
        std::snprintf(msg, sizeof msg, "%.*s: %s: best %.1f ms > %.1f ms bound of its known-over entry (%.*s)",
                      static_cast<int>(tag.size()), tag.data(), label.c_str(), best, known->boundMs(),
                      static_cast<int>(known->blockers.size()), known->blockers.data());
    } else {
        std::snprintf(msg, sizeof msg,
                      "%.*s: %s: best %.1f ms > %.0f ms shaper share of the %.0f ms reference budget per 2 s kick "
                      "(BRIEF 9b, D-022)",
                      static_cast<int>(tag.size()), tag.data(), label.c_str(), best, kShaperShareMs, kKickBudgetMs);
    }
    return msg;
}

/// Bench setup check (D-168, D-191), before the pass: for every registered reference case, a
/// layout that checkLayout() rejects must be on kKnownOver or kKnownOverRejectedPerDrive and have
/// no accepted-16x entry; every kKnownOver name and per-drive entry must have a rejected case and
/// every accepted-16x entry an accepted one.
/// Prints each inconsistency; returns their count.
int setupCheck() {
    int errors = 0;
    std::vector<bool> rejectedSeen(std::size(km::bench::kKnownOver), false);
    for (int c = 0; c < kCaseCount; ++c) {
        for (int d : gateDriveArgs(c)) {
            const bool supported = prepareCase(c, gateDrive(d), RenderQuality::Reference, 0).supported;
            if (!km::bench::listingConsistent(caseName(c), d, supported)) {
                std::fprintf(stderr, "km_bench setup check (D-168, D-191): %s at drive %.2f: checkLayout() %s it, but "
                             "the known-over lists disagree (a rejected case needs a kKnownOver or per-drive entry "
                             "and no accepted-16x entry; an accepted one no per-drive rejected entry)\n",
                             caseName(c), gateDrive(d), supported ? "accepts" : "rejects");
                ++errors;
            }
            if (!supported) {
                for (std::size_t k = 0; k < std::size(km::bench::kKnownOver); ++k)
                    if (km::bench::kKnownOver[k].caseName == caseName(c)) rejectedSeen[k] = true;
            }
        }
    }
    for (std::size_t k = 0; k < std::size(km::bench::kKnownOver); ++k) {
        if (!rejectedSeen[k]) {
            const auto& e = km::bench::kKnownOver[k];
            std::fprintf(stderr, "km_bench setup check (D-168): kKnownOver lists %.*s, but checkLayout() accepts it at "
                         "every registered drive\n", static_cast<int>(e.caseName.size()), e.caseName.data());
            ++errors;
        }
    }
    const auto registeredMulti = [](const km::bench::KnownOver& e, int& c) {
        c = 0;
        while (c < kCaseCount && caseName(c) != e.caseName) ++c;
        return c < kCaseCount && multiShaperCase(c) && (e.driveArg >= 2 && e.driveArg <= 4);
    };
    for (const auto& e : km::bench::kKnownOverAccepted16x) {
        int c = 0;
        if (!registeredMulti(e, c) || !prepareCase(c, gateDrive(e.driveArg), RenderQuality::Reference, 0).supported) {
            std::fprintf(stderr, "km_bench setup check (D-168): accepted-16x entry %.*s at drive index %d is not an "
                         "accepted registered case\n", static_cast<int>(e.caseName.size()), e.caseName.data(), e.driveArg);
            ++errors;
        }
    }
    // D-191: every per-drive rejected entry names a registered case that checkLayout() rejects there.
    for (const auto& e : km::bench::kKnownOverRejectedPerDrive) {
        int c = 0;
        if (!registeredMulti(e, c) || prepareCase(c, gateDrive(e.driveArg), RenderQuality::Reference, 0).supported) {
            std::fprintf(stderr, "km_bench setup check (D-191): per-drive rejected entry %.*s at drive index %d is not "
                         "a rejected registered case\n", static_cast<int>(e.caseName.size()), e.caseName.data(), e.driveArg);
            ++errors;
        }
    }
    return errors;
}

} // namespace worst

static void BM_WorstCaseKick2s(benchmark::State& state) {
    const int c = static_cast<int>(state.range(0));
    const int driveArg = static_cast<int>(state.range(1));
    const double drive = worst::gateDrive(driveArg);
    const int input = static_cast<int>(state.range(2));
    const bool ref = state.range(3) == 1;
    const auto q = ref ? km::dsp::RenderQuality::Reference : km::dsp::RenderQuality::Live;
    worst::Prepared p = worst::prepareCase(c, drive, q, input);
    // D-139, D-165, D-168, D-191: a case of a rejected layout is decided by its per-drive entry or
    // its kKnownOver entry, an accepted case only by the share (the accepted-16x list is empty
    // since D-190); a listed case is re-measured only above its bound and fails only above it.
    const km::bench::KnownOver* known = ref ? km::bench::knownOverFor(worst::caseName(c), driveArg, p.supported) : nullptr;
    const double confirm =
        ref ? km::bench::confirmThreshold(worst::kShaperShareMs, known) : std::numeric_limits<double>::infinity();
    worst::Timing t;
    for (auto _ : state) t.once(p.run);
    int rounds = 0;
    const int maxRounds = km::bench::confirmRounds(worst::kConfirmRounds, worst::kReportOnly); // D-127
    const double best = km::bench::confirmedBest(t.best, confirm, maxRounds, [&] {
        ++rounds;
        double round = 1e30;
        for (int i = 0; i < worst::kIterations; ++i) round = std::min(round, t.once(p.run));
        return round;
    });
    char label[180];
    std::snprintf(label, sizeof label, "%s x4, drive %.2f, %s, %s", worst::caseName(c), drive, worst::inputName(input),
                  ref ? "reference" : "live");
    state.counters["best_ms"] = best;
    state.counters["best_wall_ms"] = t.bestWall;
    state.counters["confirm_rounds"] = rounds;
    state.counters["factor"] = p.factor;
    state.counters["layout_supported"] = p.supported ? 1.0 : 0.0;
    state.counters["share_ms"] = ref ? worst::kShaperShareMs : 0.0;
    state.counters["bound_ms"] = known != nullptr ? known->boundMs() : 0.0;
    const km::bench::CaseVerdict v =
        ref ? km::bench::caseVerdict(best, worst::kShaperShareMs, known) : km::bench::CaseVerdict::Under;
    const bool reportOnly = worst::kReportOnly;
    if (v == km::bench::CaseVerdict::KnownOver) {
        // Printed every run; does not fail (D-139, D-165).
        const std::string_view tag = km::bench::knownOverLabel(reportOnly);
        std::fprintf(stderr, "%.*s: %s: best %.1f ms > %.0f ms share, bound %.1f ms (%.*s)\n",
                     static_cast<int>(tag.size()), tag.data(), label, best, worst::kShaperShareMs, known->boundMs(),
                     static_cast<int>(known->blockers.size()), known->blockers.data());
        char over[240];
        std::snprintf(over, sizeof over, "%.*s: %s", static_cast<int>(tag.size()), tag.data(), label);
        state.SetLabel(over);
        return;
    }
    if (km::bench::failsGate(v)) {
        const int deferred = km::bench::confirmRounds(km::bench::kDeferredConfirmRounds, reportOnly);
        if (deferred > 0) {
            // D-166: not failed yet; confirmed again, time-separated, at the end of the pass.
            worst::pending.push_back({c, driveArg, input, known, label});
            worst::pendingReadings.push_back({best, confirm, true});
            char over[240];
            std::snprintf(over, sizeof over, "PENDING (time-separated confirmation, D-166): %s", label);
            state.SetLabel(over);
            return;
        }
        // Report only: nothing is decided (D-127, D-140); printed and labelled unconfirmed.
        const std::string msg = worst::overMessage(label, best, known, reportOnly);
        std::fprintf(stderr, "%s\n", msg.c_str());
        worst::overBudget.fetch_add(1);
        const std::string_view tag = km::bench::overLabel(reportOnly);
        char over[240];
        std::snprintf(over, sizeof over, "%.*s: %s", static_cast<int>(tag.size()), tag.data(), label);
        state.SetLabel(over);
        return;
    }
    state.SetLabel(label);
}

/// Registers the gate cases: every reference case at drives 16.01 and 32 on every input, the
/// multi-shaper cases also at the two D-165 drives, and three live cases (reported only).
static void registerGateArgs(benchmark::Benchmark* b) {
    for (int c = 0; c < worst::kCaseCount; ++c)
        for (int d : worst::gateDriveArgs(c))
            for (int input = 0; input < worst::kFirstFlatInput + worst::kFlatInputCount; ++input) b->Args({c, d, input, 1});
    b->Args({worst::kDiodeHalf, 0, 2, 0})->Args({worst::kMixed, 0, 0, 0})->Args({worst::kTanh, 0, 2, 0});
}
BENCHMARK(BM_WorstCaseKick2s)
    ->Apply(registerGateArgs)
    ->Iterations(worst::kIterations)
    ->Repetitions(1) // overrides --benchmark_repetitions (D-125); best of kIterations already
    ->Unit(benchmark::kMillisecond);

// ---- Drawn curve (P3-DSP-005): LUT-integrated ADAA in a NonlinearStage, 128 base-rate samples.
// Arg 0: live IIR 4x + ADAA1; 1: live HQ IIR 8x + ADAA1 (D-044); 2: reference FIR 8x + ADAA2.
static void BM_DrawnCurveStage(benchmark::State& state) {
    static km::dsp::DrawnCurve curve;
    const km::dsp::CurvePoint pts[] = {{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}};
    curve.setPoints(pts);
    const auto q = state.range(0) == 0   ? km::dsp::RenderQuality::Live
                   : state.range(0) == 1 ? km::dsp::RenderQuality::LiveHq
                                         : km::dsp::RenderQuality::Reference;
    km::dsp::NonlinearStage<km::dsp::DrawnShaperStage> st;
    st.stage<0>().setSource(&curve);
    st.stage<0>().setDrive(4.0f);
    st.prepare(48000.0, 128, q);
    std::vector<float> buf(128);
    for (auto _ : state) {
        for (std::size_t i = 0; i < buf.size(); ++i) buf[i] = 0.8f * static_cast<float>(i % 64) / 64.0f - 0.4f;
        st.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_DrawnCurveStage)->Arg(0)->Arg(1)->Arg(2);

// Rebuilding the tables from points (worker thread cost of one curve edit).
static void BM_DrawnCurveRebuild(benchmark::State& state) {
    km::dsp::DrawnCurve curve;
    const km::dsp::CurvePoint pts[] = {{-1.0f, -1.0f, 0.2f}, {-0.4f, -0.45f, 0.0f}, {0.0f, 0.0f, -0.3f},
                                       {0.3f, 0.5f, 0.0f}, {1.0f, 0.8f, 0.6f}};
    for (auto _ : state) benchmark::DoNotOptimize(curve.setPoints(pts));
}
BENCHMARK(BM_DrawnCurveRebuild)->Unit(benchmark::kMicrosecond);

// ---- Automation lanes (P3-DSP-001/002): one 2 s kick at 48 kHz in 32-sample sub-blocks.
// Arg 1: lane active for the whole kick (per-sample values). Arg 0: lane inactive (disabled), the
// consumer reads value() once per sub-block. Arg 2: the same consumer loop with no lane at all
// (baseline). Lane cost = time - baseline; acceptance: inactive lane cost under 1% of active.
static void BM_AutomationLane(benchmark::State& state) {
    if (state.range(0) == 2) {
        const float v = 0.5f;
        for (auto _ : state) {
            float acc = 0.0f;
            for (int b = 0; b < 3000; ++b) {
                acc += v;
                benchmark::DoNotOptimize(acc);
            }
        }
        state.SetItemsProcessed(state.iterations() * 96000);
        return;
    }
    const bool active = state.range(0) == 1;
    const km::dsp::LaneBreakpoint bps[] = {{0.0f, 0.0f, 0.6f}, {0.1f, 1.0f, -0.5f}, {0.35f, 0.3f, 0.7f}, {0.7f, 0.8f, 0.0f},
                                           {1.0f, 0.5f, 0.0f}};
    km::dsp::AutomationLane lane;
    lane.prepare(48000.0, 32);
    lane.setBreakpoints(bps);
    lane.setLengthSeconds(2.0);
    lane.setEnabled(active);
    alignas(64) float buf[32];
    for (auto _ : state) {
        lane.noteOn();
        float acc = 0.0f;
        for (int b = 0; b < 3000; ++b) {
            if (lane.process(buf, 32)) acc += buf[31];
            else acc += lane.value();
            benchmark::DoNotOptimize(acc);
        }
    }
    state.SetItemsProcessed(state.iterations() * 96000);
}
BENCHMARK(BM_AutomationLane)->Arg(1)->Arg(0)->Arg(2)->Unit(benchmark::kMicrosecond);

// ---- Parametric EQ (P3-DSP-003), 128 samples per iteration at 48 kHz.
// Arg 0: 20 static RBJ bells. Arg 1: 20 automated SVF bells, unmodulated (per-block coefficients).
// Arg 2: one automated bell with per-sample frequency modulation (lane active).
static void BM_ParametricEq(benchmark::State& state) {
    const int mode = static_cast<int>(state.range(0));
    km::dsp::ParametricEq eq;
    eq.prepare(48000.0, 128);
    const std::size_t count = mode == 2 ? 1 : 20;
    for (std::size_t i = 0; i < count; ++i) {
        km::dsp::BellSettings b;
        b.enabled = true;
        b.automated = mode != 0;
        b.freqHz = 40.0f * static_cast<float>(i + 1);
        b.gainDb = (i % 2 == 0) ? 4.0f : -3.0f;
        b.q = 1.5f;
        eq.setBell(i, b);
    }
    std::vector<float> buf(128), freq(128);
    for (std::size_t i = 0; i < freq.size(); ++i) freq[i] = 200.0f + 5.0f * static_cast<float>(i);
    for (auto _ : state) {
        for (std::size_t i = 0; i < buf.size(); ++i) buf[i] = 0.8f * static_cast<float>(i % 64) / 64.0f - 0.4f;
        if (mode == 2) eq.setModulation(0, freq.data(), nullptr, nullptr);
        eq.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_ParametricEq)->Arg(0)->Arg(1)->Arg(2);

namespace worst {

/// Replaces each pending case's in-pass label in the --benchmark_out JSON with its final verdict
/// (D-166: the JSON is written during the pass, before the time-separated confirmation). Labels
/// hold no character that JSON escapes. Off the audio path: a file rewrite after the run.
void recordVerdicts(const std::string& path, const std::vector<std::pair<std::string, std::string>>& verdicts) {
    std::string text;
    {
        std::ifstream in(path, std::ios::binary);
        if (!in) return;
        std::ostringstream ss;
        ss << in.rdbuf();
        text = ss.str();
    }
    int replaced = 0;
    for (const auto& [from, to] : verdicts) {
        for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) {
            text.replace(at, from.size(), to);
            ++replaced;
        }
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
    std::fprintf(stderr, "km_bench: %d final verdict(s) recorded in %s (D-166)\n", replaced, path.c_str());
}

} // namespace worst

// ---------------------------------------------------------------------------------------------
// P3 SIMD layer and linear colour blocks (features P3-DSP-006 to 010, 023). 128 samples per
// iteration at 48 kHz: percent of one core = time / 2.667 ms (x4 when run inside a 4x
// oversampled group). Path argument: 0 scalar, 1 baseline (SSE2 / NEON), 2 AVX2.
// Kept as one self-contained section (own includes) to keep merges with other blocks simple.
#include "dsp/AllpassDisperser.h"
#include "dsp/CombFilter.h"
#include "dsp/Phaser.h"
#include "dsp/ResonatorBank.h"
#include "dsp/RingModulator.h"
#include "dsp/Simd.h"

#include <algorithm>
#include <chrono>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h> // QueryThreadCycleTime: per-block thread time (BRIEF 9b)
#else
#include <time.h> // clock_gettime(CLOCK_THREAD_CPUTIME_ID)
#endif

namespace {
bool selectPath(benchmark::State& state, km::dsp::simd::Path p) {
    if (km::dsp::simd::isAvailable(p)) return true;
    state.SkipWithError("SIMD path not available on this CPU or build");
    return false;
}
std::vector<float> benchNoise(std::size_t n) {
    std::vector<float> x(n);
    unsigned s = 1u;
    for (auto& v : x) {
        s = s * 1664525u + 1013904223u;
        v = static_cast<float>(s >> 8) / 8388608.0f - 1.0f;
    }
    return x;
}
} // namespace

// Arg: 0 static delay (Thiran), 1 modulated delay (Lagrange 3).
static void BM_CombFilter(benchmark::State& state) {
    km::dsp::CombFilter c;
    c.prepare(48000.0, 128);
    c.setNoteHz(55.0f);
    c.setFeedback(0.8f);
    c.setMix(1.0f);
    c.reset();
    const auto in = benchNoise(128);
    std::vector<float> buf(128), dl(128, static_cast<float>(c.delaySamples()));
    for (auto _ : state) {
        buf = in;
        if (state.range(0) == 0) c.process(buf.data(), buf.size());
        else c.processModulated(buf.data(), dl.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_CombFilter)->Arg(0)->Arg(1);

static void BM_RingModulator(benchmark::State& state) {
    km::dsp::RingModulator r;
    r.prepare(48000.0, 128);
    r.setNoteHz(55.0f);
    r.setRatio(2.0f);
    r.setMix(0.7f);
    r.reset();
    const auto in = benchNoise(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        r.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_RingModulator);

// Args: stages, path.
static void BM_AllpassDisperser(benchmark::State& state) {
    const auto path = static_cast<km::dsp::simd::Path>(state.range(1));
    if (!selectPath(state, path)) return;
    km::dsp::AllpassDisperser d;
    d.prepare(48000.0, 128);
    d.setStages(static_cast<int>(state.range(0)));
    d.setFrequency(300.0f);
    d.setPinch(4.0f);
    d.setSimdPath(path);
    d.reset(); // settings apply at note-on (D-058)
    const auto in = benchNoise(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        d.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_AllpassDisperser)->ArgsProduct({{8, 32, 128}, {0, 1, 2}});

// Arg: stages.
static void BM_Phaser(benchmark::State& state) {
    km::dsp::Phaser p;
    p.prepare(48000.0, 128);
    p.setStages(static_cast<int>(state.range(0)));
    p.setFrequency(600.0f);
    p.setResonance(0.9f);
    p.setMix(0.5f);
    p.reset();
    const auto in = benchNoise(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        p.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_Phaser)->Arg(6)->Arg(12)->Arg(16);

// P3-DSP-013 live formant approximation (D-505). Arg 0: 0 = steady vowel saw (110 Hz, formants at
// 700, 1220 and 2600 Hz) at +3 st, 1 = kick retriggered every 0.4 s (the cheapest path: mostly one
// envelope peak, or silence, so the bell fit is small), 2 = the vowel saw with a shift change on every
// block, 3 = noise with formants at 350, 800, 1700 and 3000 Hz (four peaks to fit in every frame, the
// most expensive path). Arg 1: sample rate; the budget of 1 percent of one core holds at
// 48 kHz, higher rates are reported only (within_budget is not set). Thread CPU time per
// 128-sample block, 4000 blocks per iteration. Own includes, one self-contained section.
#include "dsp/LiveFormant.h"
#include "dsp/RbjBiquad.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

std::vector<float> liveFormantInput(int mode, double sr) {
    const bool kick = mode == 1, hiss = mode == 3;
    unsigned seed = 9u;
    const auto n = static_cast<std::size_t>(2.0 * sr), period = static_cast<std::size_t>(0.4 * sr);
    std::vector<double> x(n, 0.0);
    double phase = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        if (kick) {
            const double t = static_cast<double>(i % period) / sr;
            if (i % period == 0) phase = std::numbers::pi / 2.0;
            const double level = t < 0.35 ? (std::exp(-t / 0.08) - std::exp(-0.35 / 0.08)) / (1.0 - std::exp(-0.35 / 0.08)) : 0.0;
            x[i] = 0.8 * level * std::tanh(4.0 * std::sin(phase));
            phase += 2.0 * std::numbers::pi * 200.0 * std::pow(0.25, std::min(t / 0.2, 1.0)) / sr;
        } else if (hiss) {
            seed = seed * 1664525u + 1013904223u;
            x[i] = static_cast<double>(seed >> 8) / 8388608.0 - 1.0;
        } else {
            for (int k = 1; k * 110.0 < 12000.0; ++k)
                x[i] += std::sin(2.0 * std::numbers::pi * std::fmod(110.0 * k * static_cast<double>(i) / sr, 1.0)) / k;
        }
    }
    if (!kick) {
        using Bells = std::vector<std::pair<double, double>>;
        for (const auto& [hz, gainDb] : hiss ? Bells{{350.0, 18.0}, {800.0, 18.0}, {1700.0, 16.0}, {3000.0, 16.0}}
                                             : Bells{{700.0, 18.0}, {1220.0, 14.0}, {2600.0, 10.0}}) {
            const auto c = km::dsp::rbjCoefs(km::dsp::RbjType::Peak, sr, hz, gainDb, 6.0);
            double s1 = 0.0, s2 = 0.0;
            for (double& v : x) {
                const double y = c.b0 * v + s1;
                s1 = c.b1 * v - c.a1 * y + s2;
                s2 = c.b2 * v - c.a2 * y;
                v = y;
            }
        }
    }
    double peak = 0.0;
    for (const double v : x) peak = std::max(peak, std::abs(v));
    std::vector<float> out(n);
    for (std::size_t i = 0; i < n; ++i) out[i] = static_cast<float>(0.5 * x[i] / peak);
    return out;
}

} // namespace

static void BM_LiveFormant(benchmark::State& state) {
    constexpr double kBudgetUs = 26.67; // 1% of one core at 48 kHz / 128
    constexpr std::size_t kBlocks = 4000, kBlock = 128;
    const auto mode = state.range(0);
    const auto sr = static_cast<double>(state.range(1));
    const auto in = liveFormantInput(static_cast<int>(mode), sr);
    std::vector<float> buf(kBlock);
    std::vector<double> us;
    us.reserve(kBlocks * 8);
    for (auto _ : state) {
        km::dsp::LiveFormant f;
        f.prepare(sr, static_cast<int>(kBlock));
        f.setShift(3.0f);
        f.reset();
        for (std::size_t b = 0; b < kBlocks; ++b) {
            const std::size_t from = (b * kBlock) % (in.size() - kBlock);
            std::copy_n(in.data() + from, kBlock, buf.data());
            const double t0 = km::bench::threadCpuMs();
            if (mode == 2) f.setShift(b % 2 == 0 ? 3.0f : -4.0f);
            f.process(buf.data(), kBlock);
            us.push_back((km::bench::threadCpuMs() - t0) * 1e3);
            benchmark::DoNotOptimize(buf.data());
        }
        state.counters["heap_bytes"] = static_cast<double>(f.heapBytes());
    }
    std::sort(us.begin(), us.end());
    const auto at = [&](double q) { return us[static_cast<std::size_t>(q * static_cast<double>(us.size() - 1))]; };
    state.counters["p50_us"] = at(0.50);
    state.counters["p99_us"] = at(0.99);
    state.counters["max_us"] = us.back();
    if (sr == 48000.0) {
        state.counters["budget_us"] = kBudgetUs;
        state.counters["within_budget"] = at(0.99) < kBudgetUs ? 1.0 : 0.0;
    }
    state.SetItemsProcessed(static_cast<int64_t>(us.size() * kBlock));
}
BENCHMARK(BM_LiveFormant)
    ->ArgsProduct({{0, 1, 2, 3}, {48000}})
    ->Args({0, 96000})
    ->Args({0, 192000})
    ->Iterations(2)
    ->Unit(benchmark::kMillisecond);

// Args: resonators, path.
static void BM_ResonatorBank(benchmark::State& state) {
    const auto path = static_cast<km::dsp::simd::Path>(state.range(1));
    if (!selectPath(state, path)) return;
    km::dsp::ResonatorBank b;
    b.prepare(48000.0, 128);
    b.setNoteHz(55.0f);
    b.setCount(static_cast<int>(state.range(0)));
    b.setDecay(1.0f);
    b.setMix(1.0f);
    b.setSimdPath(path);
    b.reset();
    const auto in = benchNoise(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        b.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_ResonatorBank)->ArgsProduct({{16, 32}, {0, 1, 2}});

// Whole-bank tuning solve on a settings change (D-059, D-176), 32 resonators at 48 kHz (case 9 at
// 192 kHz), off the audio thread. Arg: 0 harmonics of F1 at T60 1 s, 1 chromatic from F1 at T60
// 1 s (dense),
// 2 chromatic from F1 at T60 0.25 s (merged peaks: the solve gives up after 16 rounds without
// gain), 3 chromatic from C3 at T60 0.212 s (spacing 0.75), 4 minor pentatonic from C1 at T60
// 0.3 s (spacing 0.65, the evaluator's case), 5 harmonics of F1 at T60 0.05 s and +6 dB/oct
// (lowest Q 0.99: not resolvable, runs until it gives up), 6 natural minor from F1 at T60 0.5 s
// and -6 dB/oct (spacing 0.66 with tilt). The slowest resolvable settings found by a search of
// the setting space (D-176 amended; slow convergence near spacing 0.45 to 0.55 bandwidths, 30 to
// 75 rounds): 7 phrygian from 24.15 Hz at T60 0.829 s (spacing 0.54, the PR #6 review case),
// 8 chromatic from 429.9 Hz at T60 0.0401 s and -0.29 dB/oct (spacing 0.47, the slowest found at
// 48 kHz), 9 chromatic from 92.70 Hz at T60 0.175 s and +1.51 dB/oct at 192 kHz (spacing 0.44,
// the slowest found at any rate).
static void BM_ResonatorBankRetune(benchmark::State& state) {
    using km::dsp::ResonatorScale;
    using km::dsp::ResonatorTuning;
    struct Case {
        ResonatorTuning tuning;
        ResonatorScale scale;
        float decay, base, tilt;
        double sampleRate = 48000.0;
    };
    const Case cases[] = {
        {ResonatorTuning::Harmonic, ResonatorScale::Chromatic, 1.0f, 43.65f, 0.0f},
        {ResonatorTuning::Scale, ResonatorScale::Chromatic, 1.0f, 43.65f, 0.0f},
        {ResonatorTuning::Scale, ResonatorScale::Chromatic, 0.25f, 43.65f, 0.0f},
        {ResonatorTuning::Scale, ResonatorScale::Chromatic, 0.212f, 130.81f, 0.0f},
        {ResonatorTuning::Scale, ResonatorScale::MinorPentatonic, 0.3f, 32.70f, 0.0f},
        {ResonatorTuning::Harmonic, ResonatorScale::Chromatic, 0.05f, 43.65f, 6.0f},
        {ResonatorTuning::Scale, ResonatorScale::NaturalMinor, 0.5f, 43.65f, -6.0f},
        {ResonatorTuning::Scale, ResonatorScale::Phrygian, 0.829f, 24.15f, 0.0f},
        {ResonatorTuning::Scale, ResonatorScale::Chromatic, 0.040136f, 429.904f, -0.293f},
        {ResonatorTuning::Scale, ResonatorScale::Chromatic, 0.17533f, 92.6993f, 1.51f, 192000.0},
    };
    const Case& c = cases[state.range(0)];
    km::dsp::ResonatorBank b;
    b.prepare(c.sampleRate, 128);
    b.setCount(32);
    b.setTuning(c.tuning);
    b.setScale(c.scale);
    b.setDecay(c.decay);
    b.setTilt(c.tilt);
    float note = c.base;
    for (auto _ : state) {
        note = note == c.base ? c.base + 0.01f : c.base; // a real change every time
        b.setNoteHz(note);
        b.updateCoefficients();
        benchmark::DoNotOptimize(b.peaksResolved());
    }
}
BENCHMARK(BM_ResonatorBankRetune)->DenseRange(0, 9)->Unit(benchmark::kMicrosecond);

// Audio-thread cost of the resonator bank per 128-sample block at 48 kHz, 32 resonators, as BRIEF
// 9b measures it: thread CPU time per block, p99 (not the mean), against an explicit budget.
// Budget (P3-DSP-010 contract, D-176): p99 <= 13.3 us per block on the baseline path, 0.5% of one
// core, a tenth of the live renderer's 5%. Arg 0 (mode): 0 steady, 1 a settings change in every
// block (the plain tuning is applied on the audio thread, no solve), 2 a published design picked
// up in every block (the solve ran off the audio thread, untimed). Arg 1: path.
namespace {
#if defined(_WIN32)
double threadTimeNs() {
    // QueryThreadCycleTime counts reference cycles; calibrated once against steady_clock.
    static const double nsPerCycle = [] {
        ULONG64 c0 = 0, c1 = 0;
        const auto t0 = std::chrono::steady_clock::now();
        QueryThreadCycleTime(GetCurrentThread(), &c0);
        volatile double sink = 0.0;
        while (std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(50)) sink = sink + 1.0;
        QueryThreadCycleTime(GetCurrentThread(), &c1);
        const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count();
        return ns / static_cast<double>(c1 - c0);
    }();
    ULONG64 c = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    return static_cast<double>(c) * nsPerCycle;
}
#else
double threadTimeNs() {
    timespec ts{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<double>(ts.tv_sec) * 1e9 + static_cast<double>(ts.tv_nsec);
}
#endif
} // namespace

static void BM_ResonatorBankAudioPath(benchmark::State& state) {
    constexpr double kBudgetUs = 13.3; // 0.5% of one core at 48 kHz / 128
    constexpr int kBlocks = 4000;
    const int mode = static_cast<int>(state.range(0));
    const auto path = static_cast<km::dsp::simd::Path>(state.range(1));
    if (!selectPath(state, path)) return;
    km::dsp::ResonatorBank b;
    b.prepare(48000.0, 128);
    b.setCount(32);
    b.setDecay(1.0f);
    b.setMix(1.0f);
    b.setSimdPath(path);
    b.setNoteHz(43.65f);
    b.updateCoefficients();
    b.reset();
    // Designs for the two notes the modes alternate between, solved once, off the timed region.
    auto designs = std::make_unique<km::dsp::ResonatorDesign[]>(2);
    km::dsp::ResonatorSettings s = b.settings();
    for (int k = 0; k < 2; ++k) {
        s.noteHz = k == 0 ? 43.65f : 43.66f;
        km::dsp::ResonatorBank::design(s, 48000.0, designs[k]);
    }
    const auto in = benchNoise(128);
    std::vector<float> buf(128);
    std::vector<double> times;
    times.reserve(static_cast<std::size_t>(kBlocks) * 8);
    for (auto _ : state) {
        for (int i = 0; i < kBlocks; ++i) {
            const int k = i & 1;
            if (mode == 2) b.publishDesign(designs[k]); // the producer's side, untimed
            buf = in;
            const double t0 = threadTimeNs();
            if (mode != 0) b.setNoteHz(k == 0 ? 43.65f : 43.66f);
            b.process(buf.data(), buf.size());
            times.push_back(threadTimeNs() - t0);
            benchmark::DoNotOptimize(buf.data());
        }
    }
    std::sort(times.begin(), times.end());
    const auto at = [&](double q) { return times[static_cast<std::size_t>(q * static_cast<double>(times.size() - 1))] / 1000.0; };
    state.counters["p50_us"] = at(0.50);
    state.counters["p99_us"] = at(0.99);
    state.counters["max_us"] = times.back() / 1000.0;
    state.counters["budget_us"] = kBudgetUs;
    state.counters["within_budget"] = at(0.99) <= kBudgetUs ? 1.0 : 0.0;
    state.SetItemsProcessed(static_cast<int64_t>(times.size()) * 128);
}
BENCHMARK(BM_ResonatorBankAudioPath)->ArgsProduct({{0, 1, 2}, {1, 2}})->Iterations(2)->Unit(benchmark::kMillisecond);

// ---------------------------------------------------------------------------------------------
// P1-DSP-005 mip-mapped wavetable oscillator (DECISIONS D-200). Tables are plugin-generated:
// frames morph from a saw to a square, 1024 harmonics each. Playback reads two frames (morph) and
// up to two mip levels (crossfade) per sample. Percent of one core for 128 samples at 48 kHz:
// time / 2.667 ms. Kept as one self-contained section (own includes).
#include "dsp/Wavetable.h"
#include "dsp/WavetableOscillator.h"

#include <numbers>

namespace {

std::vector<double> wavetableBenchHarmonics(std::size_t frames, std::vector<double>& cosAmp) {
    constexpr std::size_t kH = km::dsp::Wavetable::kMaxHarmonics;
    std::vector<double> s(frames * kH);
    cosAmp.assign(frames * kH, 0.0);
    for (std::size_t f = 0; f < frames; ++f) {
        const double u = frames > 1 ? static_cast<double>(f) / static_cast<double>(frames - 1) : 0.0;
        for (std::size_t k = 1; k <= kH; ++k) {
            const double saw = -(2.0 / std::numbers::pi) / static_cast<double>(k);
            const double square = k % 2 == 1 ? (4.0 / std::numbers::pi) / static_cast<double>(k) : 0.0;
            s[f * kH + k - 1] = (1.0 - u) * saw + u * square;
        }
    }
    return s;
}

const km::dsp::Wavetable& wavetableBenchTable() {
    static const km::dsp::Wavetable table = [] {
        std::vector<double> c;
        const auto s = wavetableBenchHarmonics(8, c);
        km::dsp::Wavetable t;
        t.buildFromHarmonics(s, c, 8);
        return t;
    }();
    return table;
}

/// The 2 s kick pitch curve of BM_OscillatorKickSweep2s: 5 kHz to 40 Hz in 30 ms, then 40 Hz.
std::vector<float> wavetableKickCurve() {
    std::vector<float> f(96000);
    for (std::size_t i = 0; i < f.size(); ++i) {
        const double u = std::min(static_cast<double>(i) / 1440.0, 1.0);
        f[i] = static_cast<float>(40.0 * std::pow(125.0, 1.0 - u));
    }
    return f;
}

} // namespace

// Constant frequency (arg, Hz), position 0.3 (two frames read), 128 samples at 48 kHz.
static void BM_WavetableOsc(benchmark::State& state) {
    km::dsp::WavetableOscillator o;
    o.prepare(48000.0, 128);
    o.setTable(&wavetableBenchTable());
    o.setPosition(0.3f);
    o.noteOn();
    std::vector<float> buf(128);
    const auto hz = static_cast<double>(state.range(0));
    for (auto _ : state) {
        o.process(hz, buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_WavetableOsc)->Arg(55)->Arg(5000);

// Per-sample frequency and position (automation-lane form), 128-sample blocks walking through the
// 2 s kick curve while the position sweeps 0 to 1 and back: level and frame change every block.
static void BM_WavetableOscMorphSweep(benchmark::State& state) {
    const auto f = wavetableKickCurve();
    std::vector<float> pos(f.size());
    for (std::size_t i = 0; i < pos.size(); ++i)
        pos[i] = 0.5f - 0.5f * static_cast<float>(std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / 24000.0));
    km::dsp::WavetableOscillator o;
    o.prepare(48000.0, 128);
    o.setTable(&wavetableBenchTable());
    o.noteOn();
    std::vector<float> buf(128);
    std::size_t at = 0;
    for (auto _ : state) {
        o.process(f.data() + at, pos.data() + at, buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
        at = at + 256 < f.size() ? at + 128 : 0;
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_WavetableOscMorphSweep);

// One 2 s kick (per-sample frequency, slewed position 0.5) in 128-sample blocks: the
// oscillator's share of a background render (budget 60 ms standard, BRIEF 9b).
static void BM_WavetableOscKickSweep2s(benchmark::State& state) {
    const auto f = wavetableKickCurve();
    std::vector<float> buf(f.size());
    km::dsp::WavetableOscillator o;
    o.prepare(48000.0, 128);
    o.setTable(&wavetableBenchTable());
    o.setPosition(0.5f);
    for (auto _ : state) {
        o.noteOn();
        for (std::size_t i = 0; i < f.size(); i += 128) o.process(f.data() + i, buf.data() + i, 128);
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(f.size()));
}
BENCHMARK(BM_WavetableOscKickSweep2s)->Unit(benchmark::kMicrosecond);

// Building the largest table: 64 frames of 1024 harmonics (off the audio thread; part of the
// 200 ms load and state-restore budget, BRIEF 9b).
static void BM_WavetableBuild64(benchmark::State& state) {
    std::vector<double> c;
    const auto s = wavetableBenchHarmonics(64, c);
    for (auto _ : state) {
        km::dsp::Wavetable t;
        bool ok = t.buildFromHarmonics(s, c, 64);
        benchmark::DoNotOptimize(ok);
        benchmark::DoNotOptimize(t.data());
    }
    state.SetItemsProcessed(state.iterations() * 64);
}
BENCHMARK(BM_WavetableBuild64)->Unit(benchmark::kMillisecond);

// ---------------------------------------------------------------------------------------------
// P3 reverbs (features P3-DSP-014 to 017). 128 samples per iteration at 48 kHz: percent of one
// core = time / 2.667 ms. Self-contained section (own includes and helpers) for simple merges.
#include "dsp/BandLimit.h"
#include "dsp/DistortedReverb.h"
#include "dsp/FdnReverb.h"
#include "dsp/GatedReverb.h"
#include "dsp/PlateReverb.h"
#include "dsp/Reverb.h"

namespace {
std::vector<float> reverbBenchInput(std::size_t n) {
    std::vector<float> x(n);
    unsigned s = 7u;
    for (auto& v : x) {
        s = s * 1664525u + 1013904223u;
        v = 0.5f * (static_cast<float>(s >> 8) / 8388608.0f - 1.0f);
    }
    return x;
}
} // namespace

// Arg: path (0 scalar, 1 baseline, 2 AVX2).
static void BM_FdnReverb(benchmark::State& state) {
    const auto path = static_cast<km::dsp::simd::Path>(state.range(0));
    if (!km::dsp::simd::isAvailable(path)) {
        state.SkipWithError("SIMD path not available on this CPU or build");
        return;
    }
    km::dsp::FdnReverb r;
    r.prepare(48000.0, 128);
    r.setDecay(1.5f);
    r.setHfDamping(0.5f);
    r.setModulation(0.3f, 0.7f);
    r.setMix(1.0f);
    r.setSimdPath(path);
    r.reset();
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        r.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_FdnReverb)->Arg(0)->Arg(1)->Arg(2);

static void BM_PlateReverb(benchmark::State& state) {
    km::dsp::PlateReverb r;
    r.prepare(48000.0, 128);
    r.setDecay(1.5f);
    r.setHfDamping(0.5f);
    r.setMix(1.0f);
    r.reset();
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        r.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_PlateReverb);

// Arg: 0 steady FDN, 1 during an FDN to plate crossfade (both engines run).
static void BM_ReverbTypeSwitch(benchmark::State& state) {
    km::dsp::Reverb r;
    r.prepare(48000.0, 128);
    r.setDecay(1.5f);
    r.setCrossfadeMs(1e6f); // keep crossfading for the whole run
    r.reset();
    if (state.range(0) == 1) r.setType(km::dsp::ReverbType::Plate);
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        r.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_ReverbTypeSwitch)->Arg(0)->Arg(1);

// The quality argument of the reverb benchmarks, named so that it cannot drift from the enum.
constexpr int kBenchLive = static_cast<int>(km::dsp::RenderQuality::Live);
constexpr int kBenchEco = static_cast<int>(km::dsp::RenderQuality::Eco);
constexpr int kBenchLiveHq = static_cast<int>(km::dsp::RenderQuality::LiveHq);
constexpr int kBenchReference = static_cast<int>(km::dsp::RenderQuality::Reference);

// Args: render quality (0 Live, 1 Eco, 2 LiveHq, 3 Reference) and drive (8 when above 1). Loop
// factor (D-076): Eco 2x IIR; Live and LiveHq 8x IIR at every drive; Reference 16x FIR.
static void BM_DistortedReverb(benchmark::State& state) {
    km::dsp::DistortedReverb r;
    const float drive = state.range(1) > 1 ? 8.0f : 1.0f;
    r.prepare(48000.0, 128, static_cast<km::dsp::RenderQuality>(state.range(0)));
    r.setDecay(1.5f);
    r.setDrive(drive);
    r.setMix(1.0f);
    r.reset();
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        r.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_DistortedReverb)
    ->Args({kBenchEco, 8})
    ->Args({kBenchLive, 1})
    ->Args({kBenchLive, 8})
    ->Args({kBenchLiveHq, 8})
    ->Args({kBenchReference, 8});

// Arg: render quality (0 Live, 3 Reference). 44.1 kHz, drive 8: the loop input band-limit runs
// (D-086). Percent of one core = time / 2.902 ms (128 samples at 44.1 kHz).
static void BM_DistortedReverb44k(benchmark::State& state) {
    km::dsp::DistortedReverb r;
    r.prepare(44100.0, 128, static_cast<km::dsp::RenderQuality>(state.range(0)));
    r.setDecay(1.5f);
    r.setDrive(8.0f);
    r.setMix(1.0f);
    r.reset();
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        r.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_DistortedReverb44k)->Arg(kBenchLive)->Arg(kBenchReference);

// The loop input band-limit alone (D-086), 128 samples at 44.1 kHz.
static void BM_BandLimit(benchmark::State& state) {
    km::dsp::BandLimit b;
    b.prepare(44100.0);
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        b.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_BandLimit);

// Worst case for the parameter ramps (D-087): a new decay and drive every block, so the ramp
// instantiation runs all the time (an automation lane moving on every 128-sample block).
// Arg for the distorted reverb: render quality (0 Live, 3 Reference).
static void BM_FdnReverbRamping(benchmark::State& state) {
    km::dsp::FdnReverb r;
    r.prepare(48000.0, 128);
    r.setDecay(1.5f);
    r.setHfDamping(0.5f);
    r.setModulation(0.3f, 0.7f);
    r.setMix(1.0f);
    r.reset();
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128);
    bool flip = false;
    for (auto _ : state) {
        r.setDecay(flip ? 1.5f : 1.6f);
        flip = !flip;
        buf = in;
        r.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_FdnReverbRamping);

static void BM_PlateReverbRamping(benchmark::State& state) {
    km::dsp::PlateReverb r;
    r.prepare(48000.0, 128);
    r.setDecay(1.5f);
    r.setHfDamping(0.5f);
    r.setMix(1.0f);
    r.reset();
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128);
    bool flip = false;
    for (auto _ : state) {
        r.setDecay(flip ? 1.5f : 1.6f);
        flip = !flip;
        buf = in;
        r.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_PlateReverbRamping);

static void BM_DistortedReverbRamping(benchmark::State& state) {
    km::dsp::DistortedReverb r;
    r.prepare(48000.0, 128, static_cast<km::dsp::RenderQuality>(state.range(0)));
    r.setDecay(1.5f);
    r.setDrive(8.0f);
    r.setMix(1.0f);
    r.reset();
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128);
    bool flip = false;
    for (auto _ : state) {
        r.setDecay(flip ? 1.5f : 1.6f);
        r.setDrive(flip ? 8.0f : 9.0f);
        flip = !flip;
        buf = in;
        r.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_DistortedReverbRamping)->Arg(kBenchLive)->Arg(kBenchReference);

// Arg: render quality (0 Live, 2 LiveHq, 3 Reference). Gate driven per sample, as a lane would.
static void BM_GatedReverb(benchmark::State& state) {
    km::dsp::GatedReverb g;
    g.prepare(48000.0, 128, static_cast<km::dsp::RenderQuality>(state.range(0)));
    g.reverb().setDecay(1.0f);
    g.setDrive(4.0f);
    g.reset();
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128), gain(128, 0.7f);
    for (auto _ : state) {
        buf = in;
        g.process(buf.data(), gain.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_GatedReverb)->Arg(kBenchLive)->Arg(kBenchLiveHq)->Arg(kBenchReference);

// Worst case of the drive glide (D-130): a new drive every block, so the glide never ends.
static void BM_GatedReverbDriveGliding(benchmark::State& state) {
    km::dsp::GatedReverb g;
    g.prepare(48000.0, 128, static_cast<km::dsp::RenderQuality>(state.range(0)));
    g.reverb().setDecay(1.0f);
    g.setDrive(4.0f);
    g.reset();
    const auto in = reverbBenchInput(128);
    std::vector<float> buf(128), gain(128, 0.7f);
    bool flip = false;
    for (auto _ : state) {
        g.setDrive(flip ? 4.0f : 5.0f);
        flip = !flip;
        buf = in;
        g.process(buf.data(), gain.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_GatedReverbDriveGliding)->Arg(kBenchLive)->Arg(kBenchReference);

// ---------------------------------------------------------------------------------------------
// P1-DSP-020: true-peak limiter and loudness normaliser (D-252)
// ---------------------------------------------------------------------------------------------

namespace {
/// A loud kick-like pair (fast pitch drop, exponential decay, a noisy tok) about 9 dB over full
/// scale, so the limiter really works; deterministic.
std::vector<float> limiterBenchInput(std::size_t n, double sr, double phase) {
    std::vector<float> x(n);
    std::uint32_t s = 12345u;
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / sr;
        s = s * 1664525u + 1013904223u;
        const double noise = static_cast<double>(s >> 8) / 8388608.0 - 1.0;
        const double ph = 2.0 * std::numbers::pi * (45.0 * t + 220.0 * 0.025 * (1.0 - std::exp(-t / 0.025))) + phase;
        x[i] = static_cast<float>(2.8 * std::exp(-t / 0.3) * std::sin(ph) + 0.6 * std::exp(-t / 0.004) * noise);
    }
    return x;
}
} // namespace

// Arg: 1 mono, 2 linked stereo. 48 kHz, blocks of 128 out of a 0.5 s loud kick, cycled (budget in
// the contract: stereo 128 within 0.2% of one core, i.e. under 5.3 us per block).
static void BM_TruePeakLimiter(benchmark::State& state) {
    const bool stereo = state.range(0) == 2;
    constexpr double sr = 48000.0;
    constexpr std::size_t kBlock = 128;
    km::dsp::TruePeakLimiter lim;
    lim.prepare(sr, static_cast<int>(kBlock));
    const auto inL = limiterBenchInput(24000, sr, 0.0), inR = limiterBenchInput(24000, sr, 0.7);
    std::vector<float> l(kBlock), r(kBlock);
    std::size_t pos = 0;
    for (auto _ : state) {
        std::copy_n(inL.begin() + static_cast<std::ptrdiff_t>(pos), kBlock, l.begin());
        std::copy_n(inR.begin() + static_cast<std::ptrdiff_t>(pos), kBlock, r.begin());
        if (stereo) lim.processStereo(l.data(), r.data(), kBlock);
        else lim.process(l.data(), kBlock);
        benchmark::DoNotOptimize(l.data());
        benchmark::DoNotOptimize(r.data());
        pos = pos + 2 * kBlock > inL.size() ? 0 : pos + kBlock;
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(kBlock));
}
BENCHMARK(BM_TruePeakLimiter)->Arg(1)->Arg(2);

// The bench kick in linked stereo, thread CPU time per 128-sample block: p50 and p99 against 5.33 us
// (normal content; the costly blocks are where stage 1 reduces gain).
static void BM_TruePeakLimiterKickBlocks(benchmark::State& state) {
    constexpr double sr = 48000.0;
    constexpr std::size_t kBlock = 128;
    km::dsp::TruePeakLimiter lim;
    lim.prepare(sr, static_cast<int>(kBlock));
    const auto inL = limiterBenchInput(24000, sr, 0.0), inR = limiterBenchInput(24000, sr, 0.7);
    std::vector<float> l(kBlock), r(kBlock);
    std::vector<double> times;
    times.reserve(inL.size() / kBlock * 4);
    for (auto _ : state) {
        for (std::size_t pos = 0; pos + kBlock <= inL.size(); pos += kBlock) {
            std::copy_n(inL.begin() + static_cast<std::ptrdiff_t>(pos), kBlock, l.begin());
            std::copy_n(inR.begin() + static_cast<std::ptrdiff_t>(pos), kBlock, r.begin());
            const double t0 = threadTimeNs();
            lim.processStereo(l.data(), r.data(), kBlock);
            times.push_back(threadTimeNs() - t0);
            benchmark::DoNotOptimize(l.data());
        }
    }
    std::sort(times.begin(), times.end());
    const auto at = [&](double q) { return times[static_cast<std::size_t>(q * static_cast<double>(times.size() - 1))] / 1000.0; };
    state.counters["p50_us"] = at(0.50);
    state.counters["p99_us"] = at(0.99);
    state.counters["max_us"] = times.back() / 1000.0;
    state.counters["budget_us"] = 5.333;
}
BENCHMARK(BM_TruePeakLimiterKickBlocks)->Iterations(3);

// Worst case for the verification stage (BLOCKERS P1-DSP-020 cost): searched inputs that defeat stage 1,
// tiled at gain 4 in both channels, so stage 2 reduces gain and decide() bisects. Thread CPU time per
// 128-sample block at 48 kHz, linked stereo: p50, p90 and p99 against the 0.2% budget (5.33 us).
static void BM_TruePeakLimiterStage2Active(benchmark::State& state) {
    constexpr double kBudgetUs = 5.333;
    constexpr std::size_t kBlock = 128;
    static const float a[] = {-0.9f, 0.96f, -0.26f, 0.62f, 0.96f, -0.04f, -0.2f, 0.8f, -1, 1, -1, 0, -1, 1, -0.7f, 0, 0, 0, 0,
                              0, 0, 0.5f, -1, 0.6f, 0, 0, -1, 1, -0.8f, 1, 1, -1, 1, -1, 1, -1, 1, -1};
    static const float b[] = {1, 0, 0, 0, 1.3f, -1.9f, 1.23f, 1.95f, 0.6f, -1.1f, 1.3f, -2, 2, -1.98f, 1.98f, -1.97f, 1.98f, -1.06f, 1.3f, 0, 1, -1,
                              0, 0, 0, 0, 0, -0.7f, 0, 0, 0, -2, 2, 2, -2, 2, -2, 2, -2, 2, -2, 0, -2};
    std::vector<float> inL, inR;
    for (std::size_t k = 0; inL.size() < 48000; ++k) {
        for (std::size_t z = 0; z < 3 + (k * 7) % 23; ++z) {
            inL.push_back(0.0f);
            inR.push_back(0.0f);
        }
        const float* v = k % 2 == 0 ? b : a;
        const std::size_t n = k % 2 == 0 ? std::size(b) : std::size(a);
        for (std::size_t i = 0; i < n; ++i) {
            inL.push_back(4.0f * v[i]);
            inR.push_back(-4.0f * v[n - 1 - i]);
        }
    }
    km::dsp::TruePeakLimiter lim;
    lim.prepare(48000.0, static_cast<int>(kBlock));
    std::vector<float> l(kBlock), r(kBlock);
    std::vector<double> times;
    times.reserve(inL.size() / kBlock * 4);
    for (auto _ : state) {
        for (std::size_t pos = 0; pos + kBlock <= inL.size(); pos += kBlock) {
            std::copy_n(inL.begin() + static_cast<std::ptrdiff_t>(pos), kBlock, l.begin());
            std::copy_n(inR.begin() + static_cast<std::ptrdiff_t>(pos), kBlock, r.begin());
            const double t0 = threadTimeNs();
            lim.processStereo(l.data(), r.data(), kBlock);
            times.push_back(threadTimeNs() - t0);
            benchmark::DoNotOptimize(l.data());
        }
    }
    std::sort(times.begin(), times.end());
    const auto at = [&](double q) { return times[static_cast<std::size_t>(q * static_cast<double>(times.size() - 1))] / 1000.0; };
    state.counters["p50_us"] = at(0.50);
    state.counters["p90_us"] = at(0.90);
    state.counters["p99_us"] = at(0.99);
    state.counters["max_us"] = times.back() / 1000.0;
    state.counters["budget_us"] = kBudgetUs;
    state.counters["gr_db"] = lim.maxGainReductionDb();
}
BENCHMARK(BM_TruePeakLimiterStage2Active)->Iterations(3);

// The width stage behind the mono limiter, blocks of 128 of the loud kick, 48 kHz, per block. Arg: width in
// percent; 100 is off and only copies; 201 is 200 with a new edge, corner and width every 375 ms, which move
// over 5 ms. Budget with the width on: 4 us p99 on the reference machine (contract stereo-width).
static void BM_StereoWidth(benchmark::State& state) {
    constexpr std::size_t kBlock = 128, kLookahead = 39;
    const bool moving = state.range(0) == 201;
    const float amount = static_cast<float>(state.range(0) / 100 * 100) / 100.0f;
    km::dsp::StereoWidth width;
    width.prepare(48000.0, static_cast<int>(kLookahead), 0.98855f);
    width.begin({amount, 900.0f, 100.0f});
    const auto in = limiterBenchInput(24000, 48000.0, 0.0);
    std::vector<float> l(kBlock), r(kBlock);
    std::vector<double> times;
    times.reserve(std::size_t{1} << 20);
    std::size_t pos = 0, blocks = 0;
    for (auto _ : state) {
        if (moving && ++blocks % 140 == 0) {
            const bool odd = blocks / 140 % 2 == 1;
            width.schedule({odd ? 1.6f : 2.0f, odd ? 3000.0f : 900.0f, odd ? 200.0f : 100.0f}, 75, 240);
        }
        const double t0 = threadTimeNs();
        width.process(in.data() + pos + kLookahead, in.data() + pos, l.data(), r.data(), kBlock);
        const double ns = threadTimeNs() - t0;
        state.SetIterationTime(1e-9 * ns);
        if (times.size() < times.capacity()) times.push_back(1e-9 * ns);
        benchmark::DoNotOptimize(l.data());
        benchmark::DoNotOptimize(r.data());
        benchmark::ClobberMemory();
        pos = pos + 2 * kBlock + kLookahead > in.size() ? 0 : pos + kBlock;
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(kBlock));
    if (times.empty()) return;
    std::sort(times.begin(), times.end());
    state.counters["p50_us"] = 1e6 * times[times.size() / 2];
    state.counters["p99_us"] = 1e6 * times[times.size() * 99 / 100];
    state.counters["budget_us"] = 4.0;
}
BENCHMARK(BM_StereoWidth)->Arg(100)->Arg(200)->Arg(201)->UseManualTime();

// The 4x true-peak meter alone (what other features' tests and the UI meter use), mono, blocks of 128.
static void BM_TruePeakMeter(benchmark::State& state) {
    km::dsp::TruePeakMeter m;
    m.prepare(48000.0, 128);
    const auto in = limiterBenchInput(24000, 48000.0, 0.0);
    std::size_t pos = 0;
    for (auto _ : state) {
        m.process(in.data() + pos, 128);
        pos = pos + 256 > in.size() ? 0 : pos + 128;
    }
    benchmark::DoNotOptimize(m.peakLinear());
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_TruePeakMeter);

// The normaliser's measure pass over a whole 2 s stereo render at 48 kHz (once per rendered kick),
// then gainDb() and the gain applied to both channels. Items are stereo frames.
static void BM_LoudnessNormaliserMeasure(benchmark::State& state) {
    constexpr double sr = 48000.0;
    const auto inL = limiterBenchInput(96000, sr, 0.0), inR = limiterBenchInput(96000, sr, 0.7);
    std::vector<float> l(inL.size()), r(inR.size());
    km::dsp::LoudnessNormaliser n;
    n.prepare(sr, 4096);
    for (auto _ : state) {
        n.reset();
        n.analyseStereo(inL.data(), inR.data(), inL.size());
        std::copy(inL.begin(), inL.end(), l.begin());
        std::copy(inR.begin(), inR.end(), r.begin());
        n.process(l.data(), l.size());
        n.process(r.data(), r.size());
        benchmark::DoNotOptimize(l.data());
        benchmark::DoNotOptimize(r.data());
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(inL.size()));
}
BENCHMARK(BM_LoudnessNormaliserMeasure)->Unit(benchmark::kMicrosecond);

// ---- RBJ static EQ (P1-DSP-009, D-245), 128 samples per iteration at 48 kHz. Self-contained section.
// Arg: number of enabled bands (8: every type, the contract's budget case; 1: one peak). Items are
// samples; per band-sample cost = time per item / bands. Target <= 4 ns per band-sample on the
// reference machine (contract budget), judged from CI only (D-226.5).
#include "dsp/StaticEq.h"

static void BM_StaticEq(benchmark::State& state) {
    using km::dsp::RbjType;
    const auto bands = static_cast<std::size_t>(state.range(0));
    km::dsp::StaticEq eq;
    eq.prepare(48000.0, 128);
    const RbjType types[8] = {RbjType::LowCut, RbjType::LowShelf, RbjType::Peak, RbjType::Peak,
                              RbjType::Peak, RbjType::HighShelf, RbjType::HighCut, RbjType::Peak};
    const float freqs[8] = {30.0f, 120.0f, 400.0f, 1200.0f, 3500.0f, 8000.0f, 16000.0f, 700.0f};
    for (std::size_t i = 0; i < bands; ++i) {
        km::dsp::BandSettings b;
        b.enabled = true;
        b.type = bands == 1 ? RbjType::Peak : types[i];
        b.freqHz = freqs[i];
        b.gainDb = (i % 2 == 0) ? 4.0f : -3.0f;
        b.q = 1.5f;
        eq.setBand(i, b);
    }
    std::vector<float> buf(128);
    for (auto _ : state) {
        for (std::size_t i = 0; i < buf.size(); ++i) buf[i] = 0.8f * static_cast<float>(i % 64) / 64.0f - 0.4f;
        eq.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
    }
    state.SetItemsProcessed(state.iterations() * 128);
    state.counters["bands"] = static_cast<double>(bands);
}
BENCHMARK(BM_StaticEq)->Arg(8)->Arg(1);

// ------------------------------------------------------------------ P1-ENG-003 layer graph (D-253)
// A heavy, realistic graph: the four shaper groups spread over tok, punch, tail and the bus (only
// four groups exist, so "two groups per layer" is not expressible; every layer gets bells and an
// effect instead), twelve bells, flanger, ring, disperser, phaser, resonator and both reverbs.
// Local numbers are information; the reference machine decides (BRIEF 9b).
#include "engine/LayerGraph.h"

namespace graph_bench {
using namespace km::engine;

ParamValues heavyGraphValues() {
    ParamValues v;
    for (std::uint32_t l = 0; l < 6; ++l) v.set(pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Enabled), 1.0f);
    auto group = [&](std::uint32_t g, Route r, int pos, int type, float driveDb, int passes) {
        v.set(pid::shaper(g, pid::ShaperSlot::Enabled), 1.0f);
        v.set(pid::shaper(g, pid::ShaperSlot::Route), static_cast<float>(r));
        v.set(pid::shaper(g, pid::ShaperSlot::Position), static_cast<float>(pos));
        v.set(pid::shaper(g, pid::ShaperSlot::Type), static_cast<float>(type));
        v.set(pid::shaper(g, pid::ShaperSlot::Drive), driveDb);
        v.set(pid::shaper(g, pid::ShaperSlot::Passes), static_cast<float>(passes));
    };
    group(0, Route::Tok, 1, 0, 9.0f, 1);    // hard clip
    group(1, Route::Punch, 1, 1, 12.0f, 1); // tanh
    group(2, Route::Tail, 1, 7, 6.0f, 2);   // inflator, two passes
    group(3, Route::Bus, 2, 1, 3.0f, 1);    // tanh on the bus
    const Route bellRoutes[12] = {Route::Tok, Route::Tok, Route::Punch, Route::Punch, Route::Tail, Route::Tail,
                                  Route::Rumble, Route::Rumble, Route::Tick, Route::Noise, Route::Bus, Route::Bus};
    for (std::uint32_t b = 0; b < 12; ++b) {
        v.set(pid::bell(b, pid::BellSlot::Enabled), 1.0f);
        v.set(pid::bell(b, pid::BellSlot::Route), static_cast<float>(bellRoutes[b]));
        v.set(pid::bell(b, pid::BellSlot::Position), b % 2 ? 2.0f : 0.0f);
        v.set(pid::bell(b, pid::BellSlot::Gain), b % 2 ? -3.0f : 4.0f);
    }
    auto effect = [&](pid::Fx f, Route r, int pos) {
        v.set(pid::fx(f, pid::kFxEnabled), 1.0f);
        v.set(pid::fx(f, pid::kFxRoute), static_cast<float>(r));
        v.set(pid::fx(f, pid::kFxPosition), static_cast<float>(pos));
    };
    effect(pid::Fx::Flanger, Route::Tok, 3);
    effect(pid::Fx::Disperser, Route::Punch, 3);
    effect(pid::Fx::ReverbA, Route::Tail, 3);
    effect(pid::Fx::Resonator, Route::Rumble, 3);
    effect(pid::Fx::RingMod, Route::Tick, 3);
    effect(pid::Fx::Phaser, Route::Noise, 3);
    effect(pid::Fx::ReverbB, Route::Bus, 4);
    return v.quantised();
}

/// The graph alone on six injected sources, 64-sample blocks at 48 kHz. Arg: 0 Live, 1 Reference.
void BM_LayerGraphHeavy64(benchmark::State& state) {
    const auto q = state.range(0) ? km::dsp::RenderQuality::Reference : km::dsp::RenderQuality::Live;
    constexpr double sr = 48000.0;
    constexpr std::size_t n = 64;
    const ParamValues v = heavyGraphValues();
    const CurveSet curves;
    const GraphDesc d = describeGraph(v, curves);
    LayerGraph g;
    g.prepare(sr, 512, q);
    g.configure(v, curves, d, 41);
    std::array<std::vector<float>, kNumSources> src;
    for (std::size_t l = 0; l < kNumSources; ++l) {
        src[l].resize(n);
        for (std::size_t i = 0; i < n; ++i)
            src[l][i] = 0.3f * static_cast<float>(std::sin(2.0 * std::numbers::pi * (50.0 + 30.0 * l) * i / sr));
    }
    std::array<const float*, kNumSources> p{};
    for (std::size_t l = 0; l < kNumSources; ++l) p[l] = src[l].data();
    std::vector<float> out(n);
    for (auto _ : state) {
        g.process(p, out.data(), n);
        benchmark::DoNotOptimize(out.data());
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(n));
    // Percent of one core = time per iteration / (64 / 48000 s) (BRIEF 9b live budget: 5 percent).
    state.counters["latency"] = g.latency();
}
BENCHMARK(BM_LayerGraphHeavy64)->Arg(0)->Arg(1)->Unit(benchmark::kMicrosecond);

/// A whole 2 s kick through the voice with the heavy graph (background render budget: 60 ms
/// standard, 150 ms reference). Arg: 0 Live, 1 Reference. Also reports the prepared voice's size.
void BM_KickVoiceHeavyGraph2s(benchmark::State& state) {
    const auto q = state.range(0) ? km::dsp::RenderQuality::Reference : km::dsp::RenderQuality::Live;
    constexpr double sr = 48000.0;
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512, q);
    voice->setParams(heavyGraphValues());
    voice->setTempo(150.0);
    std::vector<float> out(static_cast<std::size_t>(2.0 * sr));
    for (auto _ : state) {
        voice->noteOn(41, 100);
        for (std::size_t i = 0; i < out.size(); i += 64) voice->processTimbre(out.data() + i, 64);
        benchmark::DoNotOptimize(out.data());
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(out.size()));
    state.counters["sizeofVoice"] = static_cast<double>(sizeof(KickVoice));
}
BENCHMARK(BM_KickVoiceHeavyGraph2s)->Arg(0)->Arg(1)->Unit(benchmark::kMillisecond)->Iterations(5);

/// setParams (describeGraph) plus the note-on configure of the heavy graph (contract: below 30 us
/// for describe + configure). Arg: 0 Live, 1 Reference.
void BM_LayerGraphHandOver(benchmark::State& state) {
    const auto q = state.range(0) ? km::dsp::RenderQuality::Reference : km::dsp::RenderQuality::Live;
    constexpr double sr = 48000.0;
    const ParamValues v = heavyGraphValues();
    const CurveSet curves;
    LayerGraph g;
    g.prepare(sr, 512, q);
    for (auto _ : state) {
        const GraphDesc d = describeGraph(v, curves);
        g.configure(v, curves, d, 41);
        benchmark::DoNotOptimize(&d);
    }
}
BENCHMARK(BM_LayerGraphHandOver)->Arg(0)->Arg(1)->Unit(benchmark::kMicrosecond);

/// describeGraph alone (the setParams part, change-only).
void BM_DescribeGraph(benchmark::State& state) {
    const ParamValues v = heavyGraphValues();
    const CurveSet curves;
    for (auto _ : state) {
        const GraphDesc d = describeGraph(v, curves);
        benchmark::DoNotOptimize(&d);
    }
}
BENCHMARK(BM_DescribeGraph)->Unit(benchmark::kMicrosecond);

/// The fullest legal description (P4-ENG-001 budget): 20 bells of every type that runs, 4 shaper
/// groups x 5 passes and 7 effects, over every route. `turn` moves every bell's frequency.
ParamValues fullGraphValues(int turn) {
    ParamValues v = heavyGraphValues();
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) v.set(pid::shaper(g, pid::ShaperSlot::Passes), 5.0f);
    for (std::uint32_t b = 0; b < pid::kNumEqBells; ++b) {
        v.set(pid::bell(b, pid::BellSlot::Enabled), 1.0f);
        v.set(pid::bell(b, pid::BellSlot::Type), static_cast<float>(b % 5));
        v.set(pid::bell(b, pid::BellSlot::Route), static_cast<float>(b % kNumRoutes));
        v.set(pid::bell(b, pid::BellSlot::Position), static_cast<float>(b % 4));
        v.set(pid::bell(b, pid::BellSlot::Freq), 40.0f * static_cast<float>(b + 1) + 3.0f * static_cast<float>(turn));
        v.set(pid::bell(b, pid::BellSlot::Gain), b % 2 ? -6.0f : 6.0f);
        v.set(pid::bell(b, pid::BellSlot::Q), b % 3 ? 4.0f : 0.4f);
    }
    return v.quantised();
}

/// describeGraph of the full graph plus the note-on configure at Live (Args: case, 1 with configure
/// or 0 describe alone). Case 0: the pure overload; 1: the first call (an empty BellBoundCache);
/// 2: no bell changed; 3: one bell changed. Budget with configure on the reference machine: 30 us
/// for case 1, 12 us for case 2 (report only, D-140).
void BM_DescribeGraphFull(benchmark::State& state) {
    const auto which = state.range(0);
    const bool configure = state.range(1) != 0;
    const std::array<ParamValues, 2> v = [&] {
        std::array<ParamValues, 2> a{fullGraphValues(0), fullGraphValues(0)};
        if (which == 3) a[1].set(pid::bell(7, pid::BellSlot::Freq), 1234.0f);
        if (which == 2) a[1].set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 9.0f); // something else changed
        return a;
    }();
    const CurveSet curves;
    LayerGraph g;
    g.prepare(48000.0, 512, km::dsp::RenderQuality::Live);
    BellBoundCache cache;
    (void)describeGraph(v[1], curves, cache);
    std::size_t i = 0;
    std::uint32_t evaluated = 0;
    for (auto _ : state) {
        const ParamValues& p = v[i++ & 1u];
        if (which == 1) cache = BellBoundCache{};
        const GraphDesc d = which == 0 ? describeGraph(p, curves) : describeGraph(p, curves, cache);
        evaluated = cache.lastEvaluated;
        if (configure) g.configure(p, curves, d, 41);
        benchmark::DoNotOptimize(&d);
    }
    state.counters["bellsEvaluated"] = which == 0 ? static_cast<double>(pid::kNumEqBells) : static_cast<double>(std::popcount(evaluated));
}
BENCHMARK(BM_DescribeGraphFull)->ArgsProduct({{0, 1, 2, 3}, {0, 1}})->Unit(benchmark::kMicrosecond);

/// Worst-case patches after D-254 (every reprocess pass counts in the layout rule). Variant 0: the
/// requested patch, four groups (tanh and diode at +24 dB) with five passes each, which the rule cuts
/// to one pass per group. Variant 1: the heaviest legal patch found, four groups (diode, tanh,
/// overdrive, hard clip) at +30 dB on tok, punch, tail and the bus, so every segment runs the top
/// Live tier, IIR 8x (16x is offline only, D-254 round 2; FIR 8x in Reference). Variant 2: variant 1
/// with every group at bias 1 (D-646), which is still fully open at that drive. All keep the heavy
/// effects of heavyGraphValues().
ParamValues worstGraphValues(int variant) {
    ParamValues v = heavyGraphValues();
    const Route routes[4] = {Route::Tok, Route::Punch, Route::Tail, Route::Bus};
    const int types[4] = {variant == 0 ? 1 : 5, variant == 0 ? 5 : 1, variant == 0 ? 1 : 4, variant == 0 ? 5 : 0};
    for (std::uint32_t g = 0; g < 4; ++g) {
        v.set(pid::shaper(g, pid::ShaperSlot::Route), static_cast<float>(routes[g]));
        v.set(pid::shaper(g, pid::ShaperSlot::Type), static_cast<float>(types[g]));
        v.set(pid::shaper(g, pid::ShaperSlot::Drive), variant == 0 ? 24.0f : 30.0f);
        v.set(pid::shaper(g, pid::ShaperSlot::Passes), variant == 0 ? 5.0f : 1.0f);
        v.set(pid::shaper(g, pid::ShaperSlot::Bias), variant == 2 ? 1.0f : 0.0f); // D-646: the same graph at full bias
    }
    return v.quantised();
}

/// A 2 s kick through the voice with a worst-case patch, timed per 64-sample block (wall clock):
/// p50 and p99 block time and the whole render. Args: variant, quality (0 Live, 1 Reference), rate.
void BM_KickVoiceWorstGraph2s(benchmark::State& state) {
    const ParamValues v = worstGraphValues(static_cast<int>(state.range(0)));
    const auto q = state.range(1) ? km::dsp::RenderQuality::Reference : km::dsp::RenderQuality::Live;
    const auto sr = static_cast<double>(state.range(2));
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512, q);
    voice->setParams(v);
    voice->setTempo(150.0);
    std::vector<float> out(static_cast<std::size_t>(2.0 * sr));
    std::vector<double> blockUs;
    blockUs.reserve(out.size() / 64 + 1);
    for (auto _ : state) {
        voice->noteOn(41, 100);
        for (std::size_t i = 0; i < out.size(); i += 64) {
            const auto t0 = std::chrono::steady_clock::now();
            voice->processTimbre(out.data() + i, std::min<std::size_t>(64, out.size() - i));
            blockUs.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count());
        }
        benchmark::DoNotOptimize(out.data());
    }
    std::sort(blockUs.begin(), blockUs.end());
    state.counters["p50us"] = blockUs[blockUs.size() / 2];
    state.counters["p99us"] = blockUs[blockUs.size() * 99 / 100];
    state.counters["blockBudgetUs"] = 64.0 / sr * 1e6 * 0.05; // 5 percent of one core
    const GraphDesc d = describeGraph(v, CurveSet{});
    int passes = 0;
    for (std::size_t r = 0; r < kNumRoutes; ++r)
        for (std::size_t i = 0; i < d.count[r]; ++i)
            if (d.blocks[r][i].kind == BlockKind::ShaperGroup && d.blocks[r][i].active) passes += d.blocks[r][i].passes;
    state.counters["passesRun"] = passes;
}
BENCHMARK(BM_KickVoiceWorstGraph2s)
    ->Args({0, 0, 48000})->Args({0, 1, 48000})->Args({1, 0, 48000})->Args({1, 1, 48000})
    ->Args({1, 0, 192000})->Args({1, 1, 192000})
    ->Args({2, 0, 48000})->Args({2, 1, 48000})->Args({2, 0, 192000})
    ->Unit(benchmark::kMillisecond)->Iterations(3);

/// P1-ENG-004: the reference renderer, a whole 2 s kick at 48 kHz (voice at Reference quality,
/// normaliser, limiter, trim), against the BRIEF 9b background budget of 150 ms. Arg: 0 default
/// preset, 1 heavy graph, 2 heavy graph normalised to -8 LUFS (the limiter takes the boost back),
/// 3 the worst legal graph (variant 1), 4 the same at full shaper bias (variant 2). bestMs is the minimum over the iterations (the gate's
/// statistic, robust on a shared machine); the default time column is the mean.
void BM_ReferenceRenderer2s(benchmark::State& state) {
    using km::engine::ReferenceRenderer;
    using km::engine::RenderReport;
    using km::engine::RenderRequest;
    const int which = static_cast<int>(state.range(0));
    ParamValues v;
    if (which == 1 || which == 2) v = heavyGraphValues();
    if (which >= 3) v = worstGraphValues(which - 2);
    if (which == 2) {
        v.set(pid::fx(pid::Fx::Output, pid::kFxEnabled), 1.0f);
        v.set(pid::fx(pid::Fx::Output, 2), -8.0f); // out.targetLufs
    }
    v.set(pid::kVoiceLengthSec, 2.0f);
    ReferenceRenderer rr;
    std::vector<float> out;
    RenderReport rep;
    const RenderRequest rq{41, 127, 150.0, 48000.0};
    rr.render(v, rq, out, &rep); // prepare and warm
    double best = 1e30;
    for (auto _ : state) {
        const auto t0 = std::chrono::steady_clock::now();
        rr.render(v, rq, out, &rep);
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        benchmark::DoNotOptimize(out.data());
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(out.size()));
    state.counters["bestMs"] = best;
    state.counters["budgetMs"] = 150.0;
    state.counters["reductionDb"] = rep.maxGainReductionDb;
    state.counters["normGainDb"] = rep.normaliserGainDb;
}
BENCHMARK(BM_ReferenceRenderer2s)->Arg(0)->Arg(1)->Arg(2)->Arg(3)->Arg(4)->Unit(benchmark::kMillisecond)->Iterations(7);

/// P1-ENG-004: the renderer's output chain alone, the true-peak limiter over 2 s of a hot kick at
/// 48 kHz in 512-sample blocks, against the contract's 6 ms gate. bestMs as above.
void BM_ReferenceLimiter2s(benchmark::State& state) {
    std::vector<float> x(96000);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = 1.4f * std::sin(0.05f * static_cast<float>(i)) * std::exp(-static_cast<float>(i) * 1e-4f);
    km::dsp::TruePeakLimiter lim;
    lim.prepare(48000.0, 512);
    std::vector<float> y(x.size());
    double best = 1e30;
    for (auto _ : state) {
        state.PauseTiming();
        y = x;
        lim.reset();
        state.ResumeTiming();
        const auto t0 = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < y.size(); i += 512) lim.process(y.data() + i, std::min<std::size_t>(512, y.size() - i));
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        benchmark::DoNotOptimize(y.data());
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(y.size()));
    state.counters["bestMs"] = best;
    state.counters["budgetMs"] = 6.0;
}
BENCHMARK(BM_ReferenceLimiter2s)->Unit(benchmark::kMillisecond)->Iterations(20);

/// D-265: the offline zero-phase subsonic removal of the reference renderer over a 2 s kick at
/// 48 kHz (forward and backward biquad in double over the kick plus a 0.3 s pad, then the weighted
/// subtraction). It runs once per render, plus once per post-limiter DC pass. bestMs as above.
void BM_ZeroPhaseSubsonic2s(benchmark::State& state) {
    std::vector<float> x(96000);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = 0.9f * std::tanh(2.0f * std::sin(0.01f * static_cast<float>(i))) * std::exp(-static_cast<float>(i) * 3e-5f) + 0.01f;
    km::dsp::ZeroPhaseSubsonic z;
    z.prepare(48000.0, x.size());
    std::vector<float> y(x.size());
    double best = 1e30;
    for (auto _ : state) {
        state.PauseTiming();
        y = x;
        state.ResumeTiming();
        const auto t0 = std::chrono::steady_clock::now();
        z.process(y.data(), y.size(), y.size(), 240.0);
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        benchmark::DoNotOptimize(y.data());
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(y.size()));
    state.counters["bestMs"] = best;
}
BENCHMARK(BM_ZeroPhaseSubsonic2s)->Unit(benchmark::kMillisecond)->Iterations(20);

/// D-265: one post-limiter DC pass of the reference renderer without its limiter run: the D-260
/// reading, the window-shaped removal and the reading again, over a 2 s kick at 48 kHz.
void BM_WindowedDc2s(benchmark::State& state) {
    std::vector<float> x(96000);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = 0.9f * std::sin(0.0057f * static_cast<float>(i)) * std::exp(-static_cast<float>(i) * 3e-5f) + 0.003f;
    std::vector<float> y(x.size());
    double best = 1e30, sink = 0.0;
    for (auto _ : state) {
        state.PauseTiming();
        y = x;
        state.ResumeTiming();
        const auto t0 = std::chrono::steady_clock::now();
        const double dc = km::dsp::WindowedDc::read(y.data(), y.size(), 48000.0);
        km::dsp::WindowedDc::remove(y.data(), y.size(), 48000.0, 240.0, dc);
        sink += km::dsp::WindowedDc::read(y.data(), y.size(), 48000.0);
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        benchmark::DoNotOptimize(y.data());
    }
    benchmark::DoNotOptimize(sink);
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(y.size()));
    state.counters["bestMs"] = best;
}
BENCHMARK(BM_WindowedDc2s)->Unit(benchmark::kMillisecond)->Iterations(20);
} // namespace graph_bench

// ------------------------------------------------------------------ P3-ENG-AA01 and P3-DSP-026
// Gated on the reference machine, report only with KM_BENCH_REPORT_ONLY=1 (D-140): the voice with
// three driven groups at 8x (median at most 133 us per 128-sample block, 5% of the period), and the
// bus band-limiter alone (at most 8 us per block, 0.3% of a core at 48 kHz).
#if __has_include("dsp/BusBandLimit.h")
#include "dsp/BusBandLimit.h"
#define KM_HAS_BUS_BANDLIMIT 1
#else
#define KM_HAS_BUS_BANDLIMIT 0
#endif

namespace aa01_bench {
using namespace km::engine;
std::atomic<int> overBudget{0};
std::atomic<int> configErrors{0}; ///< a tier or block the case needs is missing: always fails
constexpr std::size_t kBlock = 128;
constexpr double kRate = 48000.0;

/// Tanh on tok, diode on tail, hard clip on the bus, all +12 dB, rich layers on, bus clipper on.
ParamValues threeGroupValues() {
    ParamValues v;
    for (std::uint32_t l = 0; l < 6; ++l) {
        v.set(pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Enabled), 1.0f);
        v.set(pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::AmpHold), 2000.0f);
    }
    v.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::Waveform), 2.0f);  // saw
    v.set(pid::layer(pid::Layer::Punch, pid::LayerSlot::Waveform), 3.0f); // square
    const auto group = [&](std::uint32_t g, Route r, int type) {
        v.set(pid::shaper(g, pid::ShaperSlot::Enabled), 1.0f);
        v.set(pid::shaper(g, pid::ShaperSlot::Route), static_cast<float>(r));
        v.set(pid::shaper(g, pid::ShaperSlot::Type), static_cast<float>(type));
        v.set(pid::shaper(g, pid::ShaperSlot::Drive), 12.0f);
    };
    group(0, Route::Tok, 1);
    group(1, Route::Tail, 5);
    group(2, Route::Bus, 0);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 12.0f);
    return v;
}
} // namespace aa01_bench

static void BM_LiveThreeDrivenGroups(benchmark::State& state) {
    using namespace aa01_bench;
    const ParamValues v = threeGroupValues();
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kRate, static_cast<int>(kBlock), km::dsp::RenderQuality::Live);
    voice->setParams(v);
    voice->noteOn(41, 100);
    auto graph = std::make_unique<LayerGraph>();
    graph->prepare(kRate, 32, km::dsp::RenderQuality::Live);
    const ParamValues q = v.quantised();
    const CurveSet curves;
    graph->configure(q, curves, describeGraph(q, curves), 41);
    if (graph->segmentFactor(Route::Tok) != 8 || graph->segmentFactor(Route::Tail) != 8 ||
        graph->segmentFactor(Route::Bus) != 8 || voice->clipOversampling() != 8) {
        state.SkipWithError("a driven group or the bus clipper does not run at 8x in Live");
        configErrors.fetch_add(1);
        return;
    }
    std::vector<float> buf(kBlock);
    std::vector<double> us;
    us.reserve(1u << 20);
    (void)km::bench::ticksPerMicrosecond(); // calibrate outside the timed region
    std::size_t b = 0;
    for (auto _ : state) {
        const auto t0 = km::bench::threadTicks();
        if (b == 0) voice->noteOn(41, 100);
        voice->process(buf.data(), kBlock);
        const auto t1 = km::bench::threadTicks();
        benchmark::DoNotOptimize(buf.data());
        const double t = km::bench::ticksToMicroseconds(t0, t1);
        state.SetIterationTime(t * 1e-6);
        if (us.size() < us.capacity()) us.push_back(t);
        if (++b == 150) b = 0; // a new note every 0.4 s
    }
    const double p50 = km::bench::percentile(us, 50.0);
    state.counters["p50_us"] = p50;
    state.counters["p99_us"] = km::bench::percentile(us, 99.0);
    state.counters["budget_us"] = 133.0;
    if (us.size() >= 500 && p50 > 133.0) {
        state.SkipWithError("three driven groups over 133 us per 128-sample block (median)");
        overBudget.fetch_add(1);
    }
}
BENCHMARK(BM_LiveThreeDrivenGroups)->UseManualTime()->Unit(benchmark::kMicrosecond);

// Lanes on output gains inside oversampled segments (P4-ENG-003, D-563): the kick above, whose groups run at
// 8x in the graph, with 0, 1 or 3 lanes over the whole measurement window. Arg: lanes. Per 128 samples.
static void BM_LiveOutputGainLanes(benchmark::State& state) {
    using namespace aa01_bench;
    const auto lanes = static_cast<std::uint32_t>(state.range(0));
    ParamValues v = threeGroupValues();
    for (std::uint32_t i = 0; i < lanes; ++i) {
        const std::uint32_t group = (i + 1) % 3; // the tail's first
        v.set(pid::lane(i, pid::LaneSlot::Enabled), 1.0f);
        v.set(pid::lane(i, pid::LaneSlot::Target), static_cast<float>(pid::shaper(group, pid::ShaperSlot::OutGain)));
        v.set(pid::lane(i, pid::LaneSlot::Depth), -0.2f);
        v.set(pid::lane(i, pid::LaneSlot::LengthMs), 2000.0f);
        v.set(pid::lanePoint(i, 1, 1), 1.0f);
        v.set(pid::lanePoint(i, 1, 2), 0.5f);
    }
    auto graph = std::make_unique<LayerGraph>();
    graph->prepare(kRate, 32, km::dsp::RenderQuality::Live);
    const ParamValues q = v.quantised();
    const CurveSet curves;
    graph->configure(q, curves, describeGraph(q, curves), 41);
    if (graph->segmentFactor(Route::Tok) != 8 || graph->segmentFactor(Route::Tail) != 8 || graph->segmentFactor(Route::Bus) != 8) {
        state.SkipWithError("a driven group does not run at 8x in Live");
        configErrors.fetch_add(1);
        return;
    }
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kRate, static_cast<int>(kBlock), km::dsp::RenderQuality::Live);
    voice->setParams(v);
    std::vector<float> buf(kBlock);
    std::vector<double> us;
    us.reserve(1u << 20);
    (void)km::bench::ticksPerMicrosecond(); // calibrate outside the timed region
    std::size_t b = 0;
    for (auto _ : state) {
        const auto t0 = km::bench::threadTicks();
        if (b == 0) voice->noteOn(41, 100);
        voice->process(buf.data(), kBlock);
        const auto t1 = km::bench::threadTicks();
        benchmark::DoNotOptimize(buf.data());
        const double t = km::bench::ticksToMicroseconds(t0, t1);
        state.SetIterationTime(t * 1e-6);
        if (us.size() < us.capacity()) us.push_back(t);
        if (++b == 500) b = 0; // a new note every 1.33 s, inside the lanes
    }
    state.counters["p50_us"] = km::bench::percentile(us, 50.0);
    state.counters["p99_us"] = km::bench::percentile(us, 99.0);
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(kBlock));
}
BENCHMARK(BM_LiveOutputGainLanes)->Arg(0)->Arg(1)->Arg(3)->UseManualTime()->Unit(benchmark::kMicrosecond);

static void BM_BusBandlimit(benchmark::State& state) {
    using namespace aa01_bench;
#if KM_HAS_BUS_BANDLIMIT
    km::dsp::BusBandLimit filter;
    filter.prepare(kRate, static_cast<int>(kBlock));
    std::vector<float> in(kBlock), buf(kBlock);
    for (std::size_t i = 0; i < kBlock; ++i) in[i] = static_cast<float>(i % 17) / 17.0f - 0.5f;
    std::vector<double> us;
    us.reserve(1u << 20);
    (void)km::bench::ticksPerMicrosecond();
    for (auto _ : state) {
        buf = in;
        const auto t0 = km::bench::threadTicks();
        filter.process(buf.data(), buf.size());
        const auto t1 = km::bench::threadTicks();
        benchmark::DoNotOptimize(buf.data());
        const double t = km::bench::ticksToMicroseconds(t0, t1);
        state.SetIterationTime(t * 1e-6);
        if (us.size() < us.capacity()) us.push_back(t);
    }
    const double p50 = km::bench::percentile(us, 50.0);
    state.counters["p50_us"] = p50;
    state.counters["budget_us"] = 8.0;
    if (us.size() >= 500 && p50 > 8.0) {
        state.SkipWithError("bus band-limiter over 0.3% of a core at 48 kHz, 128-sample blocks");
        overBudget.fetch_add(1);
    }
#else
    state.SkipWithError("dsp/BusBandLimit.h does not exist (P3-DSP-026)");
    configErrors.fetch_add(1);
#endif
}
BENCHMARK(BM_BusBandlimit)->UseManualTime()->Unit(benchmark::kMicrosecond);

// ---------------------------------------- render cache (P4-CCH-001, P4-CCH-002)
// P4-CCH-001: one render key, as at every note-on. Budget 5 us median, report only (D-140).
static void BM_MakeRenderKey(benchmark::State& state) {
    const km::engine::ParamValues values;
    km::engine::RenderContext ctx;
    const auto key = std::make_unique<km::engine::RenderKey>();
    for (auto _ : state) {
        ctx.note = 36 + (ctx.note + 1) % 24;
        km::engine::makeRenderKey(values, ctx, *key);
        benchmark::DoNotOptimize(key->hash);
        benchmark::ClobberMemory();
    }
    state.counters["words"] = static_cast<double>(key->words);
}
BENCHMARK(BM_MakeRenderKey)->Unit(benchmark::kMicrosecond);

// P4-CCH-002: the render cache with every slot taken, on the audio thread. Budgets: find at most
// 0.5 us, insert with one eviction at most 2 us, report only (D-140).
namespace cache_bench {
/// A full cache plus one entry more than fits, each under its own key.
struct FullCache {
    static constexpr std::size_t kEntries = km::engine::RenderCache::kMaxEntries;
    std::vector<km::engine::RenderKey> keys = std::vector<km::engine::RenderKey>(kEntries + 1);
    std::unique_ptr<km::engine::RenderCache> cache = std::make_unique<km::engine::RenderCache>();
    km::engine::RetiredList retired;
    km::engine::CachedRender* spare = nullptr;

    FullCache() {
        const km::engine::ParamValues values;
        km::engine::RenderContext ctx;
        for (std::size_t i = 0; i <= kEntries; ++i) {
            ctx.curvesHash = i + 1;
            km::engine::makeRenderKey(values, ctx, keys[i]);
            spare = km::engine::CachedRender::create(keys[i], 64, 1);
            if (spare != nullptr && i < kEntries) cache->insert(spare, retired);
        }
    }
    ~FullCache() { km::engine::CachedRender::destroy(spare); }
    FullCache(const FullCache&) = delete;
    FullCache& operator=(const FullCache&) = delete;
    [[nodiscard]] bool ready() const { return spare != nullptr && cache->size() == kEntries && retired.empty(); }
};
} // namespace cache_bench

// Hits in seeded random order, so the hit is at any recency (a fixed cycle would always hit the oldest).
static void BM_RenderCacheFind(benchmark::State& state) {
    cache_bench::FullCache full;
    if (!full.ready()) return state.SkipWithError("the cache is not full");
    std::mt19937 rng(0x2B17);
    std::vector<std::size_t> order(4096);
    for (auto& i : order) i = rng() % cache_bench::FullCache::kEntries;
    std::size_t n = 0, misses = 0;
    for (auto _ : state) {
        km::engine::CachedRender* hit = full.cache->find(full.keys[order[n++ % order.size()]]);
        benchmark::DoNotOptimize(hit);
        misses += hit == nullptr ? 1 : 0;
    }
    if (misses > 0) state.SkipWithError("a stored key was not found");
}
BENCHMARK(BM_RenderCacheFind)->Unit(benchmark::kMicrosecond);

// The evicted entry is the next one inserted: its key has just left, so every insert evicts one.
static void BM_RenderCacheInsertEvict(benchmark::State& state) {
    cache_bench::FullCache full;
    if (!full.ready()) return state.SkipWithError("the cache is not full");
    std::size_t wrong = 0;
    for (auto _ : state) {
        const auto result = full.cache->insert(full.spare, full.retired);
        full.spare = full.retired.popFront();
        benchmark::DoNotOptimize(full.spare);
        wrong += result != km::engine::RenderCache::InsertResult::Stored || !full.retired.empty() ? 1 : 0;
    }
    if (wrong > 0) state.SkipWithError("an insert did not evict exactly one entry");
}
BENCHMARK(BM_RenderCacheInsertEvict)->Unit(benchmark::kMicrosecond);

// P4-CCH-007: the audio side of the render handoff, once per block. The argument is the number of
// arrivals, each of which evicts one entry of a full cache. Budgets: nothing pending at most 20 ns,
// 8 arrivals plus 8 retirements at most 4 us p99, report only (D-140).
static void BM_HandoffDrain(benchmark::State& state) {
    using km::engine::CachedRender;
    const auto arrivals = static_cast<std::size_t>(state.range(0));
    cache_bench::FullCache full;
    if (!full.ready()) return state.SkipWithError("the cache is not full");
    km::engine::RenderHandoff handoff;
    std::vector<double> times; // seconds per drain, for the p99
    times.reserve(std::size_t{1} << 20);
    std::uint64_t sequence = 0;
    std::size_t wrong = 0;
    const auto drain = [&] {
        std::size_t taken = handoff.drain(*full.cache);
        benchmark::DoNotOptimize(taken);
        wrong += taken != arrivals ? 1 : 0;
    };
    if (arrivals == 0) {
        for (auto _ : state) drain();
    } else {
        // The worker side runs untimed between two drains, on this thread: fresh keys in, evicted out.
        km::engine::RenderKey key = full.keys[0];
        for (auto _ : state) {
            for (std::size_t i = 0; i < arrivals; ++i) {
                key.data[0] = static_cast<std::int64_t>(++sequence);
                key.hash = sequence * 0x9E3779B97F4A7C15ull;
                CachedRender* entry = CachedRender::create(key, 64, 1);
                if (entry == nullptr || !handoff.tryDeliver(entry)) {
                    CachedRender::destroy(entry);
                    ++wrong;
                }
            }
            const auto t0 = std::chrono::steady_clock::now();
            drain();
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            state.SetIterationTime(seconds);
            if (times.size() < times.capacity()) times.push_back(seconds);
            wrong += handoff.freeRetired() != arrivals ? 1 : 0;
        }
        const auto p99 = times.begin() + static_cast<std::ptrdiff_t>(times.size() * 99 / 100);
        std::nth_element(times.begin(), p99, times.end());
        state.counters["p99_ns"] = *p99 * 1e9;
    }
    if (wrong > 0) state.SkipWithError("a drain did not move exactly the entries it should");
}
BENCHMARK(BM_HandoffDrain)->Arg(0);
BENCHMARK(BM_HandoffDrain)->Arg(8)->UseManualTime();

// One push and one pop on one thread (no cache line moves between cores). Budget: each at most 50 ns.
static void BM_SpscPushPop(benchmark::State& state) {
    km::engine::SpscQueue<std::uint64_t> queue(km::engine::RenderHandoff::kDefaultQueueCapacity);
    std::uint64_t next = 0, out = 0, wrong = 0;
    for (auto _ : state) {
        benchmark::DoNotOptimize(queue.tryPush(next));
        benchmark::DoNotOptimize(queue.tryPop(out));
        wrong += out != next++ ? 1 : 0;
    }
    if (wrong > 0) state.SkipWithError("an item came out wrong");
}
BENCHMARK(BM_SpscPushPop);

// ---------------------------------------------------------------------------------------------
// P3-DSP-012 reference formant shifter (D-502): its share of the 150 ms reference render of a 2 s
// kick is 15 ms of thread CPU at 48 kHz (mono, shift +3, mix 1, 128-sample blocks, median of 5
// renders). The kick is silent after 0.35 s and silence skips most of the work, so the gate covers a
// typical render, not the worst one: sustained_cpu_ms (a saw over the full 2 s) and bypass_cpu_ms
// (the kick at shift 0) are reported without a gate. The 192 kHz row has no gate at all.
namespace formant_bench {

/// Kick-like burst of the acceptance tests (tests/FormantFixtures.h kick_like): sweep 200 to 50 Hz
/// in 0.2 s, tanh drive 4, exponential decay to an exact zero at 0.35 s, peak 0.8.
std::vector<float> kickLike(double sr, std::size_t n) {
    std::vector<float> x(n, 0.0f);
    const double tau = 0.08, length = 0.35, floor = std::exp(-length / tau);
    double phase = std::numbers::pi / 2.0;
    for (std::size_t i = 0; i < std::min(n, static_cast<std::size_t>(length * sr)); ++i) {
        const double t = static_cast<double>(i) / sr;
        const double env = std::max(0.0, (std::exp(-t / tau) - floor) / (1.0 - floor));
        x[i] = static_cast<float>(0.8 * env * std::tanh(4.0 * std::sin(phase)) / std::tanh(4.0));
        phase += 2.0 * std::numbers::pi * 200.0 * std::pow(0.25, std::min(t / 0.2, 1.0)) / sr;
    }
    return x;
}

/// A plain 110 Hz saw at peak 0.5 without a pause: every frame is analysed and warped.
std::vector<float> sustainedSaw(double sr, std::size_t n) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = static_cast<float>(std::fmod(static_cast<double>(i) * 110.0 / sr, 1.0) - 0.5);
    return x;
}

/// Thread CPU of one render of `in` in 128-sample blocks.
double renderMs(km::dsp::FormantShifter& f, const std::vector<float>& in) {
    auto buf = in;
    f.reset();
    const double t0 = km::bench::threadCpuMs();
    for (std::size_t pos = 0; pos < buf.size(); pos += 128) f.process(buf.data() + pos, std::min<std::size_t>(128, buf.size() - pos));
    const double ms = km::bench::threadCpuMs() - t0;
    benchmark::DoNotOptimize(buf.data());
    return ms;
}

double medianOf(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

} // namespace formant_bench

static void BM_FormantShifter2s(benchmark::State& state) {
    constexpr double kBudgetMs = 15.0;
    const double sr = static_cast<double>(state.range(0));
    const auto in = formant_bench::kickLike(sr, static_cast<std::size_t>(2.0 * sr));
    const auto saw = formant_bench::sustainedSaw(sr, in.size());
    km::dsp::FormantShifter f, bypass;
    for (auto* shifter : {&f, &bypass}) {
        shifter->prepare(sr, 128);
        shifter->setShift(shifter == &f ? 3.0f : 0.0f);
        shifter->setMix(1.0f);
    }
    std::vector<double> ms, sustained, bypassed;
    for (auto _ : state) {
        ms.push_back(formant_bench::renderMs(f, in));
        state.PauseTiming();
        sustained.push_back(formant_bench::renderMs(f, saw));
        bypassed.push_back(formant_bench::renderMs(bypass, in));
        state.ResumeTiming();
    }
    const double median = formant_bench::medianOf(ms);
    state.counters["cpu_ms"] = median;
    state.counters["sustained_cpu_ms"] = formant_bench::medianOf(sustained);
    state.counters["bypass_cpu_ms"] = formant_bench::medianOf(bypassed);
    state.counters["memory_bytes"] = static_cast<double>(f.memoryBytes());
    if (state.range(0) == 48000) {
        state.counters["budget_ms"] = kBudgetMs;
        state.counters["within_budget"] = median <= kBudgetMs ? 1.0 : 0.0;
    }
    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(in.size()));
}
BENCHMARK(BM_FormantShifter2s)->Arg(48000)->Arg(192000)->Iterations(5)->Unit(benchmark::kMillisecond);

// One 128-sample block at 48 kHz over 4000 blocks of a kick every 0.4 s, thread time, reported only:
// an analysis frame lands in about every third block, and the block runs on render threads.
static void BM_FormantShifterBlock(benchmark::State& state) {
    constexpr std::size_t kBlock = 128, kBlocks = 4000;
    const auto kick = formant_bench::kickLike(48000.0, 19200);
    km::dsp::FormantShifter f;
    f.prepare(48000.0, static_cast<int>(kBlock));
    f.setShift(3.0f);
    f.setMix(1.0f);
    f.reset();
    std::vector<float> buf(kBlock);
    std::vector<double> us;
    us.reserve(kBlocks);
    for (auto _ : state) {
        for (std::size_t b = 0; b < kBlocks; ++b) {
            for (std::size_t i = 0; i < kBlock; ++i) buf[i] = kick[(b * kBlock + i) % kick.size()];
            const double t0 = threadTimeNs();
            f.process(buf.data(), kBlock);
            us.push_back((threadTimeNs() - t0) / 1000.0);
            benchmark::DoNotOptimize(buf.data());
        }
    }
    std::sort(us.begin(), us.end());
    state.counters["p50_us"] = us[us.size() / 2];
    state.counters["p99_us"] = us[us.size() * 99 / 100];
    state.counters["max_us"] = us.back();
    state.SetItemsProcessed(static_cast<int64_t>(us.size() * kBlock));
}
BENCHMARK(BM_FormantShifterBlock)->Iterations(1)->Unit(benchmark::kMillisecond);

// ---- Block inventory (P3-PRF-001, D-513): time per sample of blocks whose other benchmarks cannot
// give it. No time gate; 48 kHz, 128-sample blocks, the input copied in fresh every iteration.
// MinTime keeps all of them together under 10 s in the micro run of CI (5 repetitions).

// The bus band-limiter with items per second (BM_BusBandlimit has manual time and its own gate).
static void BM_BusBandLimitBlock(benchmark::State& state) {
    km::dsp::BusBandLimit filter;
    filter.prepare(48000.0, 128);
    const auto in = benchNoise(128);
    std::vector<float> buf(128);
    for (auto _ : state) {
        buf = in;
        filter.process(buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_BusBandLimitBlock)->MinTime(0.1);

// ADAA1 and ADAA2 tanh, drive 4, on a sine with exactly 3 periods per block (1125 Hz). BM_Adaa1Tanh
// and BM_Adaa2Tanh shape their own output again, which ends in a constant and in silence.
template <typename Shaper>
static void BM_AdaaTanhBlock(benchmark::State& state) {
    Shaper shaper;
    shaper.prepare(48000.0, 128);
    std::vector<float> in(128), buf(128);
    for (std::size_t i = 0; i < in.size(); ++i)
        in[i] = static_cast<float>(0.9 * std::sin(2.0 * std::numbers::pi * 3.0 * static_cast<double>(i) / 128.0));
    for (auto _ : state) {
        buf = in;
        shaper.process(buf.data(), buf.size(), 4.0f);
        benchmark::DoNotOptimize(buf.data());
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK_TEMPLATE(BM_AdaaTanhBlock, km::dsp::Adaa1<km::dsp::shape::Tanh>)->MinTime(0.1);
BENCHMARK_TEMPLATE(BM_AdaaTanhBlock, km::dsp::Adaa2<km::dsp::shape::Tanh>)->MinTime(0.1);

// The repitcher alone, per output sample, reading a sine from a table (32 periods in 4096 samples).
// BM_Repitcher also times the std::sin of its source, once per input sample.
// Args: semitones, quality (1 = live 32 taps, 3 = reference 64 taps).
static void BM_RepitcherBlock(benchmark::State& state) {
    km::dsp::Repitcher rp;
    rp.setKernel(state.range(1) == 3 ? &km::dsp::SincKernel::reference() : &km::dsp::SincKernel::live());
    rp.start(std::exp2(static_cast<double>(state.range(0)) / 12.0));
    std::vector<float> table(4096), buf(128);
    for (std::size_t i = 0; i < table.size(); ++i)
        table[i] = static_cast<float>(0.9 * std::sin(2.0 * std::numbers::pi * 32.0 * static_cast<double>(i) / 4096.0));
    std::size_t pos = 0;
    auto src = [&table, &pos](float* d, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) {
            d[i] = table[pos];
            pos = (pos + 1) % 4096;
        }
    };
    for (auto _ : state) {
        rp.process(src, buf.data(), buf.size());
        benchmark::DoNotOptimize(buf.data());
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * 128);
}
BENCHMARK(BM_RepitcherBlock)->Args({12, 1})->Args({24, 1})->Args({12, 3})->Args({24, 3})->MinTime(0.1);

namespace km::bench {
int hostSimProblems() noexcept; // bench_host_sim.cpp
}

int main(int argc, char** argv) {
    // The --benchmark_out path, read before Initialize() consumes the flag: the final verdicts of
    // the time-separated confirmation are written into that JSON after the pass.
    std::string outPath;
    for (int i = 1; i < argc; ++i) {
        constexpr std::string_view kOut = "--benchmark_out=";
        const std::string_view a = argv[i];
        if (a.substr(0, kOut.size()) == kOut) outPath = std::string(a.substr(kOut.size()));
    }
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) return 1;
    // D-168: the known-over lists must match checkLayout() before any case is decided. A mismatch
    // is a code error, so it fails in report-only mode too.
    if (const int setupErrors = worst::setupCheck(); setupErrors > 0) {
        std::fprintf(stderr, "km_bench: %d setup check error(s) (D-168)\n", setupErrors);
        return 1;
    }
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    // D-166: time-separated confirmation of the cases still over after their immediate rounds.
    if (!worst::pending.empty()) {
        std::fprintf(stderr, "km_bench: %zu case(s) over after the pass; time-separated confirmation (D-166), up to %d "
                     "rounds after %.0f, %.0f and %.0f s\n", worst::pending.size(), km::bench::kDeferredConfirmRounds,
                     km::bench::deferredBackoffSeconds(1), km::bench::deferredBackoffSeconds(2),
                     km::bench::deferredBackoffSeconds(3));
        const auto wait = [](double seconds) {
            std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
        };
        const auto measure = [](std::size_t i) {
            const worst::Pending& pc = worst::pending[i];
            worst::Prepared p = worst::prepareCase(pc.c, worst::gateDrive(pc.driveArg), km::dsp::RenderQuality::Reference,
                                                   pc.input);
            worst::Timing t;
            for (int k = 0; k < worst::kIterations; ++k) t.once(p.run);
            std::fprintf(stderr, "  re-measured %s: %.1f ms\n", pc.label.c_str(), t.best);
            return t.best;
        };
        km::bench::confirmDeferred(worst::pendingReadings.data(), worst::pendingReadings.size(),
                                   km::bench::kDeferredConfirmRounds, wait, measure);
        std::vector<std::pair<std::string, std::string>> verdicts;
        for (std::size_t i = 0; i < worst::pending.size(); ++i) {
            const worst::Pending& pc = worst::pending[i];
            const km::bench::PendingCase& r = worst::pendingReadings[i];
            char verdict[320];
            if (r.over) {
                std::fprintf(stderr, "%s (confirmed after time-separated rounds, D-166)\n",
                             worst::overMessage(pc.label, r.bestMs, pc.known, false).c_str());
                worst::overBudget.fetch_add(1);
                std::snprintf(verdict, sizeof verdict, "OVER BUDGET (confirmed after time-separated rounds, D-166, best "
                              "%.1f ms > %.1f ms): %s", r.bestMs, r.thresholdMs, pc.label.c_str());
            } else {
                std::fprintf(stderr, "cleared by the time-separated confirmation (D-166): %s: best %.1f ms <= %.1f ms\n",
                             pc.label.c_str(), r.bestMs, r.thresholdMs);
                std::snprintf(verdict, sizeof verdict, "CLEARED by the time-separated confirmation (D-166, best %.1f ms "
                              "<= %.1f ms): %s", r.bestMs, r.thresholdMs, pc.label.c_str());
            }
            verdicts.emplace_back("PENDING (time-separated confirmation, D-166): " + pc.label, verdict);
        }
        if (!outPath.empty()) worst::recordVerdicts(outPath, verdicts);
    }
    if (const int c = km::bench::hostSimProblems(); c > 0) {
        std::fprintf(stderr, "km_bench: %d BM_HostSim run(s) did not measure their mode (P4-PRF-001)\n", c);
        return 1;
    }
    if (const int c = voiceworst::configErrors.load(); c > 0) {
        std::fprintf(stderr, "km_bench: %d BM_KickVoiceWorstCase configuration(s) lighter than intended\n", c);
        return 1; // a broken gate, not a budget verdict: fails also with KM_BENCH_REPORT_ONLY=1
    }
    if (const int v = voiceworst::overBudget.load(); v > 0) {
        // Off the reference machine (i5-12400F) the gates are report only (bench.yml, D-140).
        std::fprintf(stderr, "km_bench: %d BM_KickVoiceWorstCase run(s) over the live budget (D-083)%s\n", v,
                     worst::kReportOnly ? ", report only (KM_BENCH_REPORT_ONLY=1)" : "");
    }
    if (const int c = aa01_bench::configErrors.load(); c > 0) {
        std::fprintf(stderr, "km_bench: %d P3-ENG-AA01 / P3-DSP-026 case(s) without the tier or block they measure\n", c);
        return 1;
    }
    const int aa = aa01_bench::overBudget.load();
    if (aa > 0) {
        std::fprintf(stderr, "km_bench: %d P3-ENG-AA01 / P3-DSP-026 case(s) over budget%s\n", aa,
                     worst::kReportOnly ? ", report only (KM_BENCH_REPORT_ONLY=1)" : "");
    }
    const int n = worst::overBudget.load();
    if (n > 0) {
        std::fprintf(stderr, "km_bench: %d reference case(s) over the %.0f ms shaper share (D-022)%s\n", n,
                     worst::kShaperShareMs, worst::kReportOnly ? ", report only (KM_BENCH_REPORT_ONLY=1)" : "");
    }
    return km::bench::exitCode(n + aa + voiceworst::overBudget.load(), worst::kReportOnly);
}
