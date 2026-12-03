// Wall-time benchmarks for DSP blocks and renderers. Budgets: BRIEF 9b.
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Oversampler.h"
#include "dsp/Repitch.h"
#include "dsp/Reprocess.h"
#include "dsp/Shapers.h"
#include "engine/KickRenderer.h"
#include "engine/KickVoice.h"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <chrono>

#include <cmath>
#include <cstddef>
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
// 1, fixed note 41, played on note 65) and 8 punch retriggers 1/32 beat apart at 150 BPM, so 13
// repitched instances overlap. Same pattern as the review probe: a note-on every 40 blocks of 64
// samples. Manual time is the mean steady block (the block right after a note-on is reported
// separately). Counters: core_pct (mean steady block / block period; gate 5% for live at 48 kHz,
// BRIEF 9b live renderer per instance), max_pct (worst steady block), onset_max_pct (worst block after a note-on).
static void BM_KickVoiceWorstCase64(benchmark::State& state) {
    using namespace km::engine;
    using Clock = std::chrono::steady_clock;
    const double sr = static_cast<double>(state.range(0));
    ParamValues p;
    for (auto l : {pid::Layer::Tok, pid::Layer::Tick, pid::Layer::Punch, pid::Layer::Tail, pid::Layer::Rumble,
                   pid::Layer::Noise}) {
        p.set(pid::layer(l, pid::LayerSlot::Enabled), 1.0f);
        p.set(pid::layer(l, pid::LayerSlot::AmpHold), 2000.0f);
        if (l == pid::Layer::Noise) continue;
        p.set(pid::layer(l, pid::LayerSlot::Repitch), 1.0f);
        p.set(pid::layer(l, pid::LayerSlot::KeyTrack), 1.0f);
        p.set(pid::layer(l, pid::LayerSlot::FixedNote), 41.0f);
    }
    p.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
    p.set(pid::retrig(pid::RetrigSlot::Count), 8.0f);
    p.set(pid::retrig(pid::RetrigSlot::OffsetBeats), 0.03125f);
    p.set(pid::kDeclickMs, 5.0f);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512, static_cast<km::dsp::RenderQuality>(state.range(1)));
    voice->setParams(p);
    voice->setTempo(150.0);
    voice->noteOn(65, 100);
    std::vector<float> buf(64);
    const double periodUs = 64.0 / sr * 1e6;
    double sum = 0.0, worst = 0.0, onsetWorst = 0.0;
    std::int64_t blocks = 0;
    int b = 0;
    for (auto _ : state) {
        if (b == 40) {
            voice->noteOn(65, 100);
            const auto t0 = Clock::now();
            voice->process(buf.data(), buf.size());
            const double us = std::chrono::duration<double, std::micro>(Clock::now() - t0).count();
            onsetWorst = std::max(onsetWorst, us);
            b = 1;
        }
        const auto t0 = Clock::now();
        voice->process(buf.data(), buf.size());
        const double us = std::chrono::duration<double, std::micro>(Clock::now() - t0).count();
        benchmark::DoNotOptimize(buf.data());
        state.SetIterationTime(us * 1e-6);
        sum += us;
        worst = std::max(worst, us);
        ++blocks;
        ++b;
    }
    const double meanPct = 100.0 * sum / static_cast<double>(std::max<std::int64_t>(blocks, 1)) / periodUs;
    state.counters["core_pct"] = meanPct;
    state.counters["max_pct"] = 100.0 * worst / periodUs;
    state.counters["onset_max_pct"] = 100.0 * onsetWorst / periodUs;
    // Gate: BRIEF 9b states the live budget at 48 kHz (at 192 kHz even the default voice exceeds 5%).
    if (sr == 48000.0 && state.range(1) != 3 && meanPct > 5.0)
        state.SkipWithError("live worst case above 5% of a core at 48 kHz");
}
BENCHMARK(BM_KickVoiceWorstCase64)
    ->Args({48000, 1})->Args({192000, 1})->Args({48000, 3})->Args({192000, 3})
    ->UseManualTime()->Unit(benchmark::kMicrosecond);