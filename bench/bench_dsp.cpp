// Wall-time benchmarks for DSP blocks and renderers. Budgets: BRIEF 9b.
#include "dsp/DcBlocker.h"
#include "dsp/Denormals.h"
#include "dsp/Envelope.h"
#include "dsp/FastMath.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Oversampler.h"
#include "dsp/Shapers.h"
#include "engine/KickRenderer.h"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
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
#include <memory>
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
