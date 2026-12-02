#pragma once
// NonlinearStage: runs a chain of memoryless shapers, and any linear blocks between them, inside
// ONE oversampling up/down pair (BRIEF 6.2 grouping rule; skill adaa-and-oversampling-rules).
// Used by: every layer's clip/drive chain in both renderers.
//
// Stages are processed in order at the oversampled rate. A stage needs reset() and
// process(float*, std::size_t); optionally prepare(double highRate, int highMaxBlock) (called
// with the oversampled rate and block), setOrder(AdaaOrder) and delayHalfSamples() (its delay in
// half samples at the high rate, so the reference FIR round trip stays a whole number of samples).
// Configure the ADAA order before prepare(): it sets the declared inner delay.
//
// A stage may declare `static constexpr bool kAsymmetric = true` (ShaperStage does for asymmetric
// shapers): the group then runs a DC blocker at the base rate after the down-sampler (BRIEF 6.3).
// process() sets FTZ/DAZ for its duration (ScopedNoDenormals): the half-band IIRs and the DC
// blocker are feedback paths with decaying tails.
//
// Renderer settings (BRIEF 6.4): live = IIR 4x + ADAA1 (HQ: IIR 8x + ADAA1), reference = FIR 8x + ADAA2.
// Shapers inside feedback loops must not use this ADAA path (oversampling only): use AdaaOrder::None.

#include "dsp/DcBlocker.h"
#include "dsp/Denormals.h"
#include "dsp/Oversampler.h"
#include "dsp/Shapers.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <tuple>

namespace km::dsp {

enum class AdaaOrder { None = 0, First = 1, Second = 2 };

/// Anti-aliasing quality per renderer (BRIEF 6.2 and 6.4). ADAA2 appears only in Reference.
enum class RenderQuality { Eco, Live, LiveHq, Reference };

struct QualitySettings {
    int factor;
    OversamplingFilter filter;
    AdaaOrder order;
};

constexpr QualitySettings qualitySettings(RenderQuality q) noexcept {
    switch (q) {
    case RenderQuality::Eco: return {2, OversamplingFilter::LiveIir, AdaaOrder::First};
    case RenderQuality::Live: return {4, OversamplingFilter::LiveIir, AdaaOrder::First};
    case RenderQuality::LiveHq: return {8, OversamplingFilter::LiveIir, AdaaOrder::First};
    case RenderQuality::Reference: return {8, OversamplingFilter::ReferenceFir, AdaaOrder::Second};
    }
    return {4, OversamplingFilter::LiveIir, AdaaOrder::First};
}

/// One memoryless shaper with drive (pre-gain), output gain and a selectable ADAA order.
template <typename Fn>
class ShaperStage {
public:
    static constexpr bool kAsymmetric = shaperIsAsymmetric<Fn>();

    /// Sets the shaper parameters (parameterised shapers). Block rate; keeps the ADAA state consistent.
    void setShaper(const Fn& fn) noexcept {
        fn_ = fn;
        adaa1_.setShaper(fn);
        adaa2_.setShaper(fn);
    }
    const Fn& shaper() const noexcept { return fn_; }

    void setOrder(AdaaOrder order) noexcept { order_ = order; }
    AdaaOrder order() const noexcept { return order_; }
    void setDrive(float drive) noexcept { drive_ = drive; }
    void setOutputGain(float gain) noexcept { gain_ = gain; }

    void reset() noexcept {
        adaa1_.reset();
        adaa2_.reset();
    }

    /// Delay in half samples at the rate the stage runs at: ADAA1 adds 1/2, ADAA2 adds 1.
    int delayHalfSamples() const noexcept { return static_cast<int>(order_); }

    void process(float* data, std::size_t n) noexcept {
        switch (order_) {
        case AdaaOrder::None: processNaiveWith(fn_, data, n, drive_, gain_); break;
        case AdaaOrder::First: adaa1_.process(data, n, drive_, gain_); break;
        case AdaaOrder::Second: adaa2_.process(data, n, drive_, gain_); break;
        }
    }

private:
    Fn fn_{};
    Adaa1<Fn> adaa1_;
    Adaa2<Fn> adaa2_;
    AdaaOrder order_ = AdaaOrder::First;
    float drive_ = 1.0f;
    float gain_ = 1.0f;
};

template <typename S>
constexpr bool stageIsAsymmetric() noexcept {
    if constexpr (requires { S::kAsymmetric; }) return S::kAsymmetric;
    else return false;
}

template <typename... Stages>
class NonlinearStage {
    static_assert(sizeof...(Stages) > 0, "NonlinearStage needs at least one stage");

public:
    /// True when any stage is asymmetric: a DC blocker runs after the group (base rate).
    static constexpr bool kHasDcBlocker = (stageIsAsymmetric<Stages>() || ...);

    /// Sets the ADAA order of every stage that has one (call before prepare()).
    void setAdaaOrder(AdaaOrder order) noexcept {
        forEach([order](auto& s) {
            if constexpr (requires { s.setOrder(order); }) s.setOrder(order);
        });
    }

    /// Allocates; call off the audio thread.
    void prepare(double sampleRate, int maxBlock, int factor, OversamplingFilter filter) {
        int halves = 0;
        forEach([&halves](auto& s) {
            if constexpr (requires { s.delayHalfSamples(); }) halves += s.delayHalfSamples();
        });
        oddHalf_ = halves % 2;
        maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
        os_.prepare(sampleRate, static_cast<int>(maxBlock_), factor, filter, halves / 2);
        const double highRate = sampleRate * os_.factor();
        const int highBlock = static_cast<int>(maxBlock_) * os_.factor();
        forEach([highRate, highBlock](auto& s) {
            if constexpr (requires { s.prepare(highRate, highBlock); }) s.prepare(highRate, highBlock);
        });
        if constexpr (kHasDcBlocker) dc_.prepare(sampleRate, static_cast<int>(maxBlock_));
        reset();
    }

    /// Applies a renderer quality: ADAA order on every shaper, then factor and filter family.
    void prepare(double sampleRate, int maxBlock, RenderQuality quality) {
        const QualitySettings q = qualitySettings(quality);
        setAdaaOrder(q.order);
        prepare(sampleRate, maxBlock, q.factor, q.filter);
    }

    void reset() noexcept {
        os_.reset();
        forEach([](auto& s) { s.reset(); });
        dc_.reset();
    }

    /// In place, any n (chunked internally by maxBlock).
    void process(float* data, std::size_t n) noexcept {
        const ScopedNoDenormals noDenormals;
        while (n > 0) {
            const std::size_t m = std::min(n, maxBlock_);
            auto hi = os_.upsample(data, m);
            forEach([hi](auto& s) { s.process(hi.data(), hi.size()); });
            os_.downsample(data, m);
            if constexpr (kHasDcBlocker) dc_.process(data, m);
            data += m;
            n -= m;
        }
    }

    template <std::size_t I>
    auto& stage() noexcept {
        return std::get<I>(stages_);
    }

    /// Whole base-rate samples to trim or report. Exact for the reference FIR with ADAA2/None stages.
    int latencySamples() const noexcept {
        return oddHalf_ ? static_cast<int>(std::lround(latencyExact())) : os_.latencySamples();
    }
    /// Round-trip latency in base-rate samples, including the ADAA delays.
    double latencyExact() const noexcept { return os_.latencyExact() + 0.5 * oddHalf_ / os_.factor(); }

    const Oversampler& oversampler() const noexcept { return os_; }

private:
    template <typename F>
    void forEach(F&& f) {
        std::apply([&f](auto&... s) { (f(s), ...); }, stages_);
    }

    std::tuple<Stages...> stages_{};
    Oversampler os_;
    DcBlocker dc_;
    std::size_t maxBlock_ = 1;
    int oddHalf_ = 0;
};

} // namespace km::dsp
