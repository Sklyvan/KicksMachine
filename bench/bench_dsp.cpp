// Wall-time benchmarks for DSP blocks and renderers. Budgets: BRIEF 9b.
// Own main(): exits nonzero when a gated benchmark (BM_WorstCaseKick2s) is over its budget, unless
// KM_BENCH_REPORT_ONLY=1 (shared CI runners, D-140): then over-budget runs are printed and recorded
// with their timings, and the exit code is 0 (BenchGate.h).
#include "BenchGate.h"
#include "ThreadCpuTime.h"
#include "dsp/AutomationLane.h"
#include "dsp/DrawnCurve.h"
#include "dsp/FastMath.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Oversampler.h"
#include "dsp/ParametricEq.h"
#include "dsp/Shapers.h"
#include "dsp/Waveshapers.h"
#include "engine/KickRenderer.h"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numbers>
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
// two tanh, both at the case's drive. D-139 rejects four of these layouts above drive 16 (two
// shapers outside their linear range: [diode 0.5, hard clip] and the three pairs); their cases
// stay here on the known-over list (bench/BenchGate.h, kKnownOver): printed as KNOWN OVER, failing
// only above their bound. Arg 0: case (kWorstCases). Arg 1: drive, 0 = 16.01 (just
// above the 16x threshold, most samples in the shapers' mid range), 1 = 32 (+30.1 dB, above every
// fast-path switch at 20). Arg 2: input, 0 full scale with the groups in series (each fed the
// previous one's output, so saturated flat tops repeat), 1 -20 dBFS in series, 2 full scale with
// every group fed the input, 3 to 12 flat tops with a noise floor, every group fed the input
// (flatTopInput: the clipped output of an earlier group, plus a click or noise tail under it; the
// oversampled steps then sit near the 1e-5 relative ill-conditioning threshold of ADAA2).
// Arg 3: 1 reference (gated), 0 live (reported only).
// GATE (D-125): a reference case reads the thread CPU time of its fastest iteration (best_ms,
// ThreadCpuTime.h; time the thread spends preempted by other load does not count; best_wall_ms is
// the wall time, reported only). A reading over kShaperShareMs is re-measured, up to
// kConfirmRounds more rounds of kIterations, and counts as over only when every round reads over
// (confirm_rounds counts them). Then the case fails with SkipWithError and km_bench exits nonzero.
// A case on the known-over list (D-139) is re-measured above its bound instead, and fails only
// above it (bound_ms). With KM_BENCH_REPORT_ONLY=1 the case skips the re-measure (D-127: nothing
// is decided there), keeps its timing, is labelled "OVER BUDGET (unconfirmed, report only)" (or
// KNOWN OVER, likewise unconfirmed) and printed, and km_bench exits 0. The gate registers
// Repetitions(1), so --benchmark_repetitions (bench.yml: 5) does not multiply it; it is already a
// best of kIterations. Measure on an idle machine.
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
    kWsAtanClip, kDiodeHalfTanh, kDiodeHalfDiodeHalf, kTanhTanh, kMixed, kCaseCount
};

const char* caseName(int c) {
    static constexpr const char* names[kCaseCount] = {
        "hard clip", "tanh", "cubic", "sine fold", "diode asym 0.5", "diode asym 1", "half-sine", "inflator",
        "wavefolder", "bitcrusher 8 bit", "waveshaper tanh", "waveshaper atan", "waveshaper algebraic",
        "waveshaper cubic", "waveshaper hard clip", "drawn curve", "[diode asym 0.5, hard clip]",
        "[tanh, hard clip]", "[waveshaper atan, hard clip]", "[diode asym 0.5, tanh unity]",
        "[diode asym 0.5, diode asym 0.5]", "[tanh, tanh]", "mixed chain"};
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

/// Runs the Google Benchmark loop (kIterations), then the confirming re-measure (D-125) when the
/// best reading is over `confirmAbove`; records the counters and returns the confirmed best.
template <typename Body>
double timeGate(benchmark::State& state, double confirmAbove, Body&& body) {
    Timing t;
    for (auto _ : state) t.once(body);
    int rounds = 0;
    const int maxRounds = km::bench::confirmRounds(kConfirmRounds, kReportOnly); // D-127
    const double best = km::bench::confirmedBest(t.best, confirmAbove, maxRounds, [&] {
        ++rounds;
        double round = 1e30;
        for (int i = 0; i < kIterations; ++i) round = std::min(round, t.once(body));
        return round;
    });
    state.counters["best_wall_ms"] = t.bestWall;
    state.counters["confirm_rounds"] = rounds;
    return best;
}

/// Four groups; `setup(group)` configures the stages of one group before its prepare.
template <typename Group, typename Setup>
double runFour(benchmark::State& state, Setup setup, RenderQuality q, int input, double confirmAbove) {
    std::array<Group, 4> g;
    for (auto& s : g) {
        setup(s);
        s.prepare(48000.0, 128, s.qualitySettingsForStages(q)); // the renderers' per-stage settings
    }
    const std::vector<float> kick = gateInput(input);
    std::vector<float> buf(kick.size());
    const auto run = [&buf](Group& group) {
        for (std::size_t i = 0; i < buf.size(); i += 128) group.process(buf.data() + i, 128);
    };
    const double best = timeGate(state, confirmAbove, [&] {
        if (eachFed(input)) {
            for (auto& s : g) {
                std::copy(kick.begin(), kick.end(), buf.begin());
                run(s);
            }
        } else {
            std::copy(kick.begin(), kick.end(), buf.begin());
            for (auto& s : g) run(s);
        }
        benchmark::DoNotOptimize(buf.data());
    });
    state.counters["factor"] = g[0].oversampler().factor();
    return best;
}

template <typename Fn, typename Configure>
double runShaper(benchmark::State& state, Configure configure, double drive, RenderQuality q, int input, double confirm) {
    return runFour<NonlinearStage<ShaperStage<Fn>>>(
        state,
        [&](auto& s) {
            Fn fn;
            configure(fn);
            s.template stage<0>().setShaper(fn);
            s.template stage<0>().setDrive(static_cast<float>(drive));
        },
        q, input, confirm);
}

/// A shaper at `drive` into a unity hard clip, both in one oversampling pair (one group).
/// `groupFir8x`: the D-126 group opt-in, set only for layouts the kick-band gate and the 8x ratchet
/// cover (test_aliasing_kick_band.cpp), as the engine would.
template <typename Fn, typename Configure>
double runIntoClip(benchmark::State& state, Configure configure, double drive, RenderQuality q, int input, double confirm,
                   bool groupFir8x = false) {
    return runFour<NonlinearStage<ShaperStage<Fn>, ShaperStage<shape::HardClip>>>(
        state,
        [&](auto& s) {
            Fn fn;
            configure(fn);
            s.template stage<0>().setShaper(fn);
            s.template stage<0>().setDrive(static_cast<float>(drive));
            s.template stage<1>().setDrive(1.0f);
            s.setReferenceFir8xAtHighDrive(groupFir8x);
        },
        q, input, confirm);
}

/// Two shapers in one oversampling pair (one group), the first at `drive`, the second at `drive2`
/// (PR #7 round 5: layouts that D-139 rejects above drive 16, kept in the gate on its known-over
/// list).
template <typename Fn1, typename Fn2, typename Configure1, typename Configure2>
double runPair(benchmark::State& state, Configure1 configure1, double drive, Configure2 configure2, double drive2,
               RenderQuality q, int input, double confirm) {
    return runFour<NonlinearStage<ShaperStage<Fn1>, ShaperStage<Fn2>>>(
        state,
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
        q, input, confirm);
}

template <typename Fn>
double runPlain(benchmark::State& state, double drive, RenderQuality q, int input, double confirm) {
    return runShaper<Fn>(state, [](Fn&) {}, drive, q, input, confirm);
}

double runWaveshaper(benchmark::State& state, shape::Waveshaper::Curve curve, double drive, RenderQuality q, int input,
                     double confirm) {
    return runShaper<shape::Waveshaper>(state, [curve](shape::Waveshaper& w) { w.setCurve(curve); }, drive, q, input,
                                        confirm);
}

/// `confirm`: the share above which a reading is re-measured (D-125); infinity for live cases.
double runCase(benchmark::State& state, int c, double drive, RenderQuality q, int input, double confirm) {
    using C = shape::Waveshaper::Curve;
    switch (c) {
    case kHardClip: return runPlain<shape::HardClip>(state, drive, q, input, confirm);
    case kTanh: return runPlain<shape::Tanh>(state, drive, q, input, confirm);
    case kCubic: return runPlain<shape::Cubic>(state, drive, q, input, confirm);
    case kSineFold: return runPlain<shape::SineFold>(state, drive, q, input, confirm);
    case kDiodeHalf:
        return runShaper<shape::Diode>(state, [](shape::Diode& d) { d.setAsymmetry(0.5); }, drive, q, input, confirm);
    case kDiodeFull:
        return runShaper<shape::Diode>(state, [](shape::Diode& d) { d.setAsymmetry(1.0); }, drive, q, input, confirm);
    case kHalfSine: return runPlain<shape::HalfSine>(state, drive, q, input, confirm);
    case kInflator: return runPlain<shape::Inflator>(state, drive, q, input, confirm);
    case kWavefolder: return runPlain<shape::Wavefolder>(state, drive, q, input, confirm);
    case kBitcrusher:
        return runShaper<shape::Bitcrusher>(state, [](shape::Bitcrusher& b) { b.setCharacter(0.0); }, drive, q, input, confirm);
    case kWsTanh: return runWaveshaper(state, C::Tanh, drive, q, input, confirm);
    case kWsAtan: return runWaveshaper(state, C::Atan, drive, q, input, confirm);
    case kWsAlgebraic: return runWaveshaper(state, C::Algebraic, drive, q, input, confirm);
    case kWsCubic: return runWaveshaper(state, C::Cubic, drive, q, input, confirm);
    case kWsHardClip: return runWaveshaper(state, C::HardClip, drive, q, input, confirm);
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
        return runFour<NonlinearStage<DrawnShaperStage>>(
            state,
            [&](auto& s) {
                s.template stage<0>().setSource(&curves[next++ % curves.size()]);
                s.template stage<0>().setDrive(static_cast<float>(drive));
            },
            q, input, confirm);
    }
    case kDiodeHalfClip:
        return runIntoClip<shape::Diode>(state, [](shape::Diode& d) { d.setAsymmetry(0.5); }, drive, q, input, confirm);
    case kTanhClip: return runIntoClip<shape::Tanh>(state, [](shape::Tanh&) {}, drive, q, input, confirm);
    case kWsAtanClip:
        return runIntoClip<shape::Waveshaper>(state, [](shape::Waveshaper& w) { w.setCurve(C::Atan); }, drive, q, input,
                                              confirm, true); // D-126
    case kDiodeHalfTanh:
        return runPair<shape::Diode, shape::Tanh>(
            state, [](shape::Diode& d) { d.setAsymmetry(0.5); }, drive, [](shape::Tanh&) {}, 1.0, q, input, confirm);
    case kDiodeHalfDiodeHalf:
        return runPair<shape::Diode, shape::Diode>(
            state, [](shape::Diode& d) { d.setAsymmetry(0.5); }, drive, [](shape::Diode& d) { d.setAsymmetry(0.5); }, drive,
            q, input, confirm);
    case kTanhTanh:
        return runPair<shape::Tanh, shape::Tanh>(state, [](shape::Tanh&) {}, drive, [](shape::Tanh&) {}, drive, q, input,
                                                 confirm);
    default: {
        // The mixed chain of BM_ShaperChainKick2s: tanh, diode, wavefolder, inflator into hard clip.
        NonlinearStage<ShaperStage<shape::Tanh>> g1;
        NonlinearStage<ShaperStage<shape::Diode>> g2;
        NonlinearStage<ShaperStage<shape::Wavefolder>> g3;
        NonlinearStage<ShaperStage<shape::Inflator>, ShaperStage<shape::HardClip>> g4;
        g1.stage<0>().setDrive(static_cast<float>(drive));
        g2.stage<0>().setDrive(static_cast<float>(drive));
        g3.stage<0>().setDrive(static_cast<float>(drive));
        g4.stage<0>().setDrive(static_cast<float>(drive));
        g1.prepare(48000.0, 128, g1.qualitySettingsForStages(q));
        g2.prepare(48000.0, 128, g2.qualitySettingsForStages(q));
        g3.prepare(48000.0, 128, g3.qualitySettingsForStages(q));
        g4.prepare(48000.0, 128, g4.qualitySettingsForStages(q));
        const std::vector<float> kick = gateInput(input);
        std::vector<float> buf(kick.size());
        const auto run = [&buf](auto& group) {
            for (std::size_t i = 0; i < buf.size(); i += 128) group.process(buf.data() + i, 128);
        };
        const auto fresh = [&] { std::copy(kick.begin(), kick.end(), buf.begin()); };
        const double best = timeGate(state, confirm, [&] {
            fresh();
            run(g1);
            if (eachFed(input)) fresh();
            run(g2);
            if (eachFed(input)) fresh();
            run(g3);
            if (eachFed(input)) fresh();
            run(g4);
            benchmark::DoNotOptimize(buf.data());
        });
        state.counters["factor"] = g1.oversampler().factor();
        return best;
    }
    }
}

} // namespace worst

static void BM_WorstCaseKick2s(benchmark::State& state) {
    const int c = static_cast<int>(state.range(0));
    const double drive = state.range(1) == 0 ? 16.01 : 32.0;
    const int input = static_cast<int>(state.range(2));
    const bool ref = state.range(3) == 1;
    const auto q = ref ? km::dsp::RenderQuality::Reference : km::dsp::RenderQuality::Live;
    // D-139: a case of a rejected layout is on the known-over list; it is re-measured only above its
    // bound, and fails only above it.
    const km::bench::KnownOver* known = ref ? km::bench::findKnownOver(worst::caseName(c)) : nullptr;
    const double confirm =
        ref ? km::bench::confirmThreshold(worst::kShaperShareMs, known) : std::numeric_limits<double>::infinity();
    const double best = worst::runCase(state, c, drive, q, input, confirm);
    char label[160];
    std::snprintf(label, sizeof label, "%s x4, drive %.2f, %s, %s", worst::caseName(c), drive, worst::inputName(input),
                  ref ? "reference" : "live");
    state.counters["best_ms"] = best;
    state.counters["share_ms"] = ref ? worst::kShaperShareMs : 0.0;
    state.counters["bound_ms"] = known != nullptr ? known->boundMs() : 0.0;
    const km::bench::CaseVerdict v =
        ref ? km::bench::caseVerdict(best, worst::kShaperShareMs, known) : km::bench::CaseVerdict::Under;
    const bool reportOnly = worst::kReportOnly;
    if (v == km::bench::CaseVerdict::KnownOver) {
        // Printed every run; does not fail (D-139).
        const std::string_view tag = km::bench::knownOverLabel(reportOnly);
        std::fprintf(stderr, "%.*s: %s: best %.1f ms > %.0f ms share, bound %.1f ms (%.*s)\n",
                     static_cast<int>(tag.size()), tag.data(), label, best, worst::kShaperShareMs, known->boundMs(),
                     static_cast<int>(known->blockers.size()), known->blockers.data());
        char over[220];
        std::snprintf(over, sizeof over, "%.*s: %s", static_cast<int>(tag.size()), tag.data(), label);
        state.SetLabel(over);
        return;
    }
    if (km::bench::failsGate(v)) {
        const std::string_view tag = km::bench::overLabel(reportOnly);
        char msg[400];
        if (v == km::bench::CaseVerdict::OverBound) {
            std::snprintf(msg, sizeof msg,
                          "%.*s: %s: best %.1f ms > %.1f ms bound of its known-over entry (D-139, %.*s)",
                          static_cast<int>(tag.size()), tag.data(), label, best, known->boundMs(),
                          static_cast<int>(known->blockers.size()), known->blockers.data());
        } else {
            std::snprintf(msg, sizeof msg,
                          "%.*s: %s: best %.1f ms > %.0f ms shaper share of the %.0f ms reference budget per 2 s "
                          "kick (BRIEF 9b, D-022)",
                          static_cast<int>(tag.size()), tag.data(), label, best, worst::kShaperShareMs,
                          worst::kKickBudgetMs);
        }
        std::fprintf(stderr, "%s\n", msg);
        worst::overBudget.fetch_add(1);
        if (reportOnly) {
            char over[220];
            std::snprintf(over, sizeof over, "%.*s: %s", static_cast<int>(tag.size()), tag.data(), label);
            state.SetLabel(over);
            return;
        }
        state.SkipWithError(msg);
        return;
    }
    state.SetLabel(label);
}
BENCHMARK(BM_WorstCaseKick2s)
    ->ArgsProduct({benchmark::CreateDenseRange(0, worst::kCaseCount - 1, 1), {0, 1},
                   benchmark::CreateDenseRange(0, worst::kFirstFlatInput + worst::kFlatInputCount - 1, 1), {1}})
    ->Args({worst::kDiodeHalf, 0, 2, 0})->Args({worst::kMixed, 0, 0, 0})->Args({worst::kTanh, 0, 2, 0})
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

int main(int argc, char** argv) {
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) return 1;
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    const int n = worst::overBudget.load();
    if (n > 0) {
        std::fprintf(stderr, "km_bench: %d reference case(s) over the %.0f ms shaper share (D-022)%s\n", n,
                     worst::kShaperShareMs, worst::kReportOnly ? ", report only (KM_BENCH_REPORT_ONLY=1)" : "");
    }
    return km::bench::exitCode(n, worst::kReportOnly);
}
