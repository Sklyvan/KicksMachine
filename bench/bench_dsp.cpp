// Wall-time benchmarks for DSP blocks and renderers. Budgets: BRIEF 9b.
#include "dsp/AutomationLane.h"
#include "dsp/DrawnCurve.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Oversampler.h"
#include "dsp/ParametricEq.h"
#include "dsp/Shapers.h"
#include "dsp/Waveshapers.h"
#include "engine/KickRenderer.h"

#include <benchmark/benchmark.h>

#include <cstddef>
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
