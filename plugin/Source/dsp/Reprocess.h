#pragma once
// Reprocess passes (BRIEF 4 and 6.1, feature P3-DSP-020): repeat an EQ/clip/distortion sub-chain
// N times (1 to 5) as one block. Used by: shaper groups (`shpX.passes`) in both renderers.
//
// SubChain<Stages...> is one pass: stages run in order. Reprocess<SubChain> holds kMaxPasses
// independent copies (each pass has its own filter and ADAA state, like a real re-recorded pass)
// and runs the first `passes` of them. Put a Reprocess inside ONE dsp::NonlinearStage so every pass
// runs at the oversampled rate between a single up/down pair (BRIEF 6.2 grouping rule): N passes
// never add oversampling filters, only their ADAA half-sample delays.
//
// Stage interface (same as NonlinearStage): reset() and process(float*, std::size_t); optional
// prepare(double highRate, int highBlock), setOrder(AdaaOrder) and delayHalfSamples().
//
// The pass count is structural, like the ADAA order: it changes the declared latency, so set it
// before NonlinearStage::prepare() (off the audio thread). `shpX.passes` is an internal,
// non-automatable parameter and part of the render key.

#include "dsp/NonlinearStage.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <tuple>

namespace km::dsp {

template <typename... Stages>
class SubChain {
    static_assert(sizeof...(Stages) > 0, "SubChain needs at least one stage");

public:
    void setOrder(AdaaOrder order) noexcept {
        forEach([order](auto& s) {
            if constexpr (requires { s.setOrder(order); }) s.setOrder(order);
        });
    }
    void prepare(double highRate, int highBlock) {
        forEach([highRate, highBlock](auto& s) {
            if constexpr (requires { s.prepare(highRate, highBlock); }) s.prepare(highRate, highBlock);
        });
    }
    void reset() noexcept {
        forEach([](auto& s) { s.reset(); });
    }
    void process(float* data, std::size_t n) noexcept {
        forEach([data, n](auto& s) { s.process(data, n); });
    }
    int delayHalfSamples() const noexcept {
        int halves = 0;
        std::apply(
            [&halves](const auto&... s) {
                ((halves += [](const auto& st) {
                     if constexpr (requires { st.delayHalfSamples(); }) return st.delayHalfSamples();
                     else return 0;
                 }(s)),
                 ...);
            },
            stages_);
        return halves;
    }

    template <std::size_t I>
    auto& stage() noexcept {
        return std::get<I>(stages_);
    }
    template <std::size_t I>
    const auto& stage() const noexcept {
        return std::get<I>(stages_);
    }

private:
    template <typename F>
    void forEach(F&& f) {
        std::apply([&f](auto&... s) { (f(s), ...); }, stages_);
    }

    std::tuple<Stages...> stages_{};
};

template <typename Chain, std::size_t MaxPasses = 5>
class Reprocess {
public:
    static constexpr int kMaxPasses = static_cast<int>(MaxPasses);

    /// 1..kMaxPasses. Structural: call before NonlinearStage::prepare().
    void setPasses(int passes) noexcept { passes_ = std::clamp(passes, 1, kMaxPasses); }
    [[nodiscard]] int passes() const noexcept { return passes_; }

    void setOrder(AdaaOrder order) noexcept {
        for (auto& c : chains_)
            if constexpr (requires { c.setOrder(order); }) c.setOrder(order);
    }
    void prepare(double highRate, int highBlock) {
        for (auto& c : chains_)
            if constexpr (requires { c.prepare(highRate, highBlock); }) c.prepare(highRate, highBlock);
    }
    void reset() noexcept {
        for (auto& c : chains_) c.reset();
    }
    void process(float* data, std::size_t n) noexcept {
        for (int p = 0; p < passes_; ++p) chains_[static_cast<std::size_t>(p)].process(data, n);
    }
    /// Delay of the active passes in half samples at the rate the block runs at.
    int delayHalfSamples() const noexcept {
        if constexpr (requires(const Chain& c) { c.delayHalfSamples(); })
            return passes_ * chains_[0].delayHalfSamples();
        else
            return 0;
    }

    /// One pass's sub-chain (0-based), e.g. to set its drive.
    Chain& pass(int p) noexcept { return chains_[static_cast<std::size_t>(std::clamp(p, 0, kMaxPasses - 1))]; }
    /// Applies f to every pass (active or not), e.g. to configure all of them alike.
    template <typename F>
    void forEachPass(F&& f) {
        for (auto& c : chains_) f(c);
    }

private:
    std::array<Chain, MaxPasses> chains_{};
    int passes_ = 1;
};

} // namespace km::dsp
