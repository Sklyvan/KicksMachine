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
