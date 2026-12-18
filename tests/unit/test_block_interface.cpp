// P1-DSP-001: every DSP block shares one interface (BRIEF 6, skill dsp-block-template, D-026).
// Core: prepare(double sampleRate, int maxBlock) with exactly two arguments, reset() noexcept,
// no virtual dispatch, no process() overload on double buffers. process() comes in one of three
// documented forms, all noexcept:
//   buffer              process(float* data, std::size_t n)
//   modulated generator process(const float* freqHz, float* out, std::size_t n)
//   high-rate host      process(float* data, std::size_t n, F&& atHighRate), F gets std::span<float>
// The checks are compile-time; the Catch2 case only makes ctest list them.
#include "dsp/AllpassDisperser.h"
#include "dsp/CombFilter.h"
#include "dsp/DcBlocker.h"
#include "dsp/Envelope.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Oversampler.h"
#include "dsp/Phaser.h"
#include "dsp/ResonatorBank.h"
#include "dsp/RingModulator.h"
#include "dsp/Shapers.h"
#include "dsp/StaticEq.h"
#include "dsp/WavetableOscillator.h"

#include <catch2/catch_test_macros.hpp>

#include <concepts>
#include <cstddef>
#include <span>
#include <type_traits>

namespace km::test {

/// Stand-in for the high-rate callable a host block receives.
struct HighRateProbe {
    void operator()(std::span<float>) const noexcept {}
};

template <typename T>
concept HasTwoArgPrepare = requires(T b, double sampleRate, int maxBlock) { b.prepare(sampleRate, maxBlock); };

template <typename T>
concept HasNoexceptReset = requires(T b) {
    { b.reset() } noexcept;
};

template <typename T>
concept BufferProcess = requires(T b, float* data, std::size_t n) {
    { b.process(data, n) } noexcept;
};

template <typename T>
concept GeneratorProcess = requires(T b, const float* freqHz, float* out, std::size_t n) {
    { b.process(freqHz, out, n) } noexcept;
};

template <typename T>
concept HighRateHostProcess = requires(T b, float* data, std::size_t n, HighRateProbe f) {
    { b.process(data, n, f) } noexcept;
};

template <typename T>
concept HasDoubleBufferProcess = requires(T b, double* data, const double* in, std::size_t n) {
    b.process(data, n);
} || requires(T b, double* out, const double* in, std::size_t n) { b.process(in, out, n); };

template <typename T>
concept DspBlock = HasTwoArgPrepare<T> && HasNoexceptReset<T> && !std::is_polymorphic_v<T> &&
                   (BufferProcess<T> || GeneratorProcess<T> || HighRateHostProcess<T>) &&
                   !HasDoubleBufferProcess<T>;

} // namespace km::test

namespace {

using km::test::DspBlock;
using namespace km::dsp;

// The eight blocks of D-026.
static_assert(DspBlock<Oscillator>);
static_assert(DspBlock<Envelope>);
static_assert(DspBlock<DcBlocker>);
static_assert(DspBlock<Oversampler>);

template <typename Fn>
constexpr bool shaperBlocksConform() {
    static_assert(DspBlock<Adaa1<Fn>>);
    static_assert(DspBlock<Adaa2<Fn>>);
    static_assert(DspBlock<ShaperStage<Fn>>);
    static_assert(DspBlock<NonlinearStage<ShaperStage<Fn>>>);
    return true;
}
static_assert(shaperBlocksConform<shape::HardClip>());
static_assert(shaperBlocksConform<shape::Tanh>());
static_assert(shaperBlocksConform<shape::Cubic>());
static_assert(shaperBlocksConform<shape::SineFold>());
static_assert(shaperBlocksConform<shape::Overdrive>());
static_assert(DspBlock<NonlinearStage<ShaperStage<shape::Tanh>, DcBlocker, ShaperStage<shape::HardClip>>>);

// The P3 colour blocks (P3-DSP-008, 009, 010 and the comb and ring modulator): buffer form.
static_assert(DspBlock<AllpassDisperser> && km::test::BufferProcess<AllpassDisperser>);
static_assert(DspBlock<CombFilter> && km::test::BufferProcess<CombFilter>);
static_assert(DspBlock<Phaser> && km::test::BufferProcess<Phaser>);
static_assert(DspBlock<ResonatorBank> && km::test::BufferProcess<ResonatorBank>);
static_assert(DspBlock<RingModulator> && km::test::BufferProcess<RingModulator>);
// P1-DSP-009: the RBJ static EQ, buffer form.
static_assert(DspBlock<StaticEq> && km::test::BufferProcess<StaticEq>);

// P1-DSP-005: the wavetable oscillator is a modulated generator like Oscillator.
static_assert(DspBlock<WavetableOscillator>);

// The forms are distinct: each block matches the form its header documents.
static_assert(km::test::GeneratorProcess<Oscillator> && !km::test::BufferProcess<Oscillator>);
static_assert(km::test::GeneratorProcess<WavetableOscillator> && !km::test::BufferProcess<WavetableOscillator>);
static_assert(km::test::HighRateHostProcess<Oversampler> && !km::test::BufferProcess<Oversampler>);
static_assert(km::test::BufferProcess<NonlinearStage<ShaperStage<shape::Tanh>>>);

// The concept is not vacuous: each of these breaks one rule.
struct NoPrepare {
    void reset() noexcept {}
    void process(float*, std::size_t) noexcept {}
};
struct PrepareNeedsThirdArgument {
    void prepare(double, int, int) {}
    void reset() noexcept {}
    void process(float*, std::size_t) noexcept {}
};
struct NoProcess {
    void prepare(double, int) {}
    void reset() noexcept {}
};
struct VirtualProcess {
    void prepare(double, int) {}
    void reset() noexcept {}
    virtual void process(float*, std::size_t) noexcept {}
    virtual ~VirtualProcess() = default;
};
struct DoubleProcess {
    void prepare(double, int) {}
    void reset() noexcept {}
    void process(float*, std::size_t) noexcept {}
    void process(double*, std::size_t) noexcept {}
};
struct ResetMayThrow {
    void prepare(double, int) {}
    void reset() {}
    void process(float*, std::size_t) noexcept {}
};
struct ProcessMayThrow {
    void prepare(double, int) {}
    void reset() noexcept {}
    void process(float*, std::size_t) {}
};
struct Conforming {
    void prepare(double, int) {}
    void reset() noexcept {}
    void process(float*, std::size_t) noexcept {}
};
static_assert(!DspBlock<NoPrepare>);
static_assert(!DspBlock<PrepareNeedsThirdArgument>);
static_assert(!DspBlock<NoProcess>);
static_assert(!DspBlock<VirtualProcess>);
static_assert(!DspBlock<DoubleProcess>);
static_assert(!DspBlock<ResetMayThrow>);
static_assert(!DspBlock<ProcessMayThrow>);
static_assert(DspBlock<Conforming>);

} // namespace

TEST_CASE("every DSP block satisfies the block interface", "[block-interface]") {
    // All checks above are static_asserts: reaching this line means the file compiled.
    SUCCEED("block interface concept holds for every block and rejects the broken types");
}
