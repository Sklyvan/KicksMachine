// Wall-time benchmarks for DSP blocks and renderers. Budgets: BRIEF 9b.
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Oversampler.h"
#include "dsp/Shapers.h"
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
BENCHMARK(BM_Phaser)->Arg(6)->Arg(12);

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

// Whole-bank tuning solve on a settings change (D-059), 32 resonators at 48 kHz. Arg: 0 harmonics
// of F1 at T60 1 s, 1 chromatic from F1 at T60 1 s (dense), 2 chromatic from F1 at T60 0.25 s
// (merged peaks: the solve gives up early), 3 chromatic from C3 at T60 0.212 s (just below the
// boundary: every round runs, the worst case).
static void BM_ResonatorBankRetune(benchmark::State& state) {
    km::dsp::ResonatorBank b;
    b.prepare(48000.0, 128);
    b.setCount(32);
    b.setTuning(state.range(0) == 0 ? km::dsp::ResonatorTuning::Harmonic : km::dsp::ResonatorTuning::Scale);
    b.setScale(km::dsp::ResonatorScale::Chromatic);
    const float decays[] = {1.0f, 1.0f, 0.25f, 0.212f};
    b.setDecay(decays[state.range(0)]);
    const float base = state.range(0) == 3 ? 130.81f : 43.65f;
    float note = base;
    for (auto _ : state) {
        note = note == base ? base + 0.01f : base; // a real change every time
        b.setNoteHz(note);
        b.updateCoefficients();
        benchmark::DoNotOptimize(b.peaksResolved());
    }
}
BENCHMARK(BM_ResonatorBankRetune)->DenseRange(0, 3)->Unit(benchmark::kMicrosecond);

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

// Args: render quality (0 Eco, 1 Live, 2 LiveHq, 3 Reference) and drive (8 when above 1). Loop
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
BENCHMARK(BM_DistortedReverb)->Args({0, 8})->Args({1, 1})->Args({1, 8})->Args({2, 8})->Args({3, 8});

// Arg: render quality (1 Live, 3 Reference). 44.1 kHz, drive 8: the loop input band-limit runs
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
BENCHMARK(BM_DistortedReverb44k)->Arg(1)->Arg(3);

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
// Arg for the distorted reverb: render quality (1 Live, 3 Reference).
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
BENCHMARK(BM_DistortedReverbRamping)->Arg(1)->Arg(3);

// Arg: render quality (1 Live, 2 LiveHq, 3 Reference). Gate driven per sample, as a lane would.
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
BENCHMARK(BM_GatedReverb)->Arg(1)->Arg(2)->Arg(3);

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
BENCHMARK(BM_GatedReverbDriveGliding)->Arg(1)->Arg(3);
