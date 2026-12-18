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
// prepare(double highRate, int highBlock), setOrder(AdaaOrder) and delayHalfSamples(). A stage with
// setOrder() also follows the ADAA order protocol (StageOrderProtocol: order() and limitOrder()),
// and SubChain and Reprocess forward both, so a group's live cap reaches every pass (D-089, D-250).
//
// The pass count is structural, like the ADAA order: it changes the declared latency, so set it
// before NonlinearStage::prepare() (off the audio thread). `shpX.passes` is an internal,
// non-automatable parameter and part of the render key.

#include "dsp/NonlinearStage.h"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <tuple>

namespace km::dsp {

// Optional stage members, detected with named concepts and small helpers. Not with a requires
// expression written inline in a generic lambda: MSVC 19.44 evaluates that false, silently, inside
// a lambda nested in a fold, so SubChain reported no ADAA delay there (PR #9 re-review, D-111).
namespace reprocess_detail {

template <typename T>
concept HasSetOrder = requires(T& t, AdaaOrder order) { t.setOrder(order); };
template <typename T>
concept HasPrepare = requires(T& t, double highRate, int highBlock) { t.prepare(highRate, highBlock); };
template <typename T>
concept HasDelayHalfSamples = requires(const T& t) {
    { t.delayHalfSamples() } -> std::convertible_to<int>;
};

template <typename T>
void setOrderIfAny(T& s, AdaaOrder order) noexcept {
    if constexpr (HasSetOrder<T>) s.setOrder(order);
}
template <typename T>
void limitOrderIfAny(T& s, const OrderCapKey& key, AdaaOrder highest) noexcept {
    if constexpr (HasSetOrder<T>) s.limitOrder(key, highest);
}
/// The order a stage runs, AdaaOrder::None for a stage without one.
template <typename T>
AdaaOrder orderOf(const T& s) noexcept {
    if constexpr (HasSetOrder<T>)
        return s.order();
    else
        return AdaaOrder::None;
}
inline AdaaOrder higher(AdaaOrder a, AdaaOrder b) noexcept { return a < b ? b : a; }
template <typename T>
void prepareIfAny(T& s, double highRate, int highBlock) {
    if constexpr (HasPrepare<T>) s.prepare(highRate, highBlock);
}
template <typename T>
int delayHalfSamplesOf(const T& s) noexcept {
    if constexpr (HasDelayHalfSamples<T>)
        return static_cast<int>(s.delayHalfSamples());
    else
        return 0;
}

} // namespace reprocess_detail

template <typename... Stages>
class SubChain {
    static_assert(sizeof...(Stages) > 0, "SubChain needs at least one stage");
    static_assert((StageOrderProtocol<Stages> && ...),
                  "a SubChain stage with setOrder(AdaaOrder) also needs order() and limitOrder() (D-089)");

public:
    void setOrder(AdaaOrder order) noexcept {
        forEach([order](auto& s) { reprocess_detail::setOrderIfAny(s, order); });
    }
    /// The group's cap, forwarded to every stage with an order (StageOrderProtocol).
    void limitOrder(const OrderCapKey& key, AdaaOrder highest) noexcept {
        forEach([&key, highest](auto& s) { reprocess_detail::limitOrderIfAny(s, key, highest); });
    }
    /// The highest order any stage runs (None when no stage has one).
    [[nodiscard]] AdaaOrder order() const noexcept {
        return std::apply(
            [](const auto&... s) {
                AdaaOrder o = AdaaOrder::None;
                ((o = reprocess_detail::higher(o, reprocess_detail::orderOf(s))), ...);
                return o;
            },
            stages_);
    }
    void prepare(double highRate, int highBlock) {
        forEach([highRate, highBlock](auto& s) { reprocess_detail::prepareIfAny(s, highRate, highBlock); });
    }
    void reset() noexcept {
        forEach([](auto& s) { s.reset(); });
    }
    void process(float* data, std::size_t n) noexcept {
        forEach([data, n](auto& s) { s.process(data, n); });
    }
    int delayHalfSamples() const noexcept {
        return std::apply([](const auto&... s) { return (0 + ... + reprocess_detail::delayHalfSamplesOf(s)); },
                          stages_);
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
    static_assert(StageOrderProtocol<Chain>, "a Reprocess chain with setOrder(AdaaOrder) also needs order() and limitOrder() (D-089)");

public:
    static constexpr int kMaxPasses = static_cast<int>(MaxPasses);

    /// 1..kMaxPasses. Structural: call before NonlinearStage::prepare().
    void setPasses(int passes) noexcept { passes_ = std::clamp(passes, 1, kMaxPasses); }
    [[nodiscard]] int passes() const noexcept { return passes_; }

    void setOrder(AdaaOrder order) noexcept {
        for (auto& c : chains_) reprocess_detail::setOrderIfAny(c, order);
    }
    /// The group's cap, forwarded to every pass (active or not, so a later pass count keeps it).
    void limitOrder(const OrderCapKey& key, AdaaOrder highest) noexcept {
        for (auto& c : chains_) reprocess_detail::limitOrderIfAny(c, key, highest);
    }
    /// The highest order any pass runs (None when the chain has no ordered stage).
    [[nodiscard]] AdaaOrder order() const noexcept {
        AdaaOrder o = AdaaOrder::None;
        for (const auto& c : chains_) o = reprocess_detail::higher(o, reprocess_detail::orderOf(c));
        return o;
    }
    void prepare(double highRate, int highBlock) {
        for (auto& c : chains_) reprocess_detail::prepareIfAny(c, highRate, highBlock);
    }
    void reset() noexcept {
        for (auto& c : chains_) c.reset();
    }
    void process(float* data, std::size_t n) noexcept {
        for (int p = 0; p < passes_; ++p) chains_[static_cast<std::size_t>(p)].process(data, n);
    }
    /// Delay of the active passes in half samples at the rate the block runs at: the sum over the
    /// active passes, since pass(p) lets each pass run its own ADAA order.
    int delayHalfSamples() const noexcept {
        int sum = 0;
        for (int p = 0; p < passes_; ++p) sum += reprocess_detail::delayHalfSamplesOf(chains_[static_cast<std::size_t>(p)]);
        return sum;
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
