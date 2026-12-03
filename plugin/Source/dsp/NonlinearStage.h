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
// Renderer settings (BRIEF 6.4): live = IIR 4x + ADAA1 (HQ: IIR 8x + ADAA1), reference = FIR 8x + ADAA2.
// Shapers inside feedback loops must not use this ADAA path (oversampling only): use AdaaOrder::None.

#include "dsp/Denormals.h"
#include "dsp/Oversampler.h"
#include "dsp/Realtime.h"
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
/// The drive is a plain pre-gain into the shaper: the ADAA state holds the driven input and the
/// output gain does not depend on it, so it can move per sample (glideDrive, DECISIONS D-130).
template <typename Fn>
class ShaperStage {
public:
    void setOrder(AdaaOrder order) noexcept { order_ = order; }
    AdaaOrder order() const noexcept { return order_; }
    /// Sets the drive at once (a step). Cancels a running glide.
    void setDrive(float drive) noexcept {
        drive_ = target_ = drive;
        lin_ = s1_ = s2_ = drive;
        linLeft_ = 0;
        gliding_ = false;
    }
    /// Shape of glideDrive(), in samples at the rate the stage runs at: a linear ramp over
    /// `rampSamples`, then two one-poles in series with coefficient `smoothCoeff` (0 < k <= 1; 1
    /// turns them off). The one-poles round the ramp's corners: a linear drive ramp alone has a
    /// slope step at each end, which a loud input turns into an audible tick (D-130).
    void setDriveGlide(int rampSamples, double smoothCoeff) noexcept {
        glideSamples_ = std::max(rampSamples, 0);
        k_ = std::clamp(smoothCoeff, 1e-9, 1.0);
    }
    /// Moves the drive to `drive` along the glide, per sample, from wherever it is (a new target
    /// during a glide restarts the linear part from its current value; the one-poles carry on, so
    /// the drive stays smooth). Lands exactly on `drive`, then the fixed-drive kernel runs again.
    /// Returns at once for the current target, so a per-block setter call costs nothing. With no
    /// glide configured it steps like setDrive().
    void glideDrive(float drive) noexcept {
        if (!std::isfinite(drive) || drive == target_) return;
        if (glideSamples_ == 0) {
            setDrive(drive);
            return;
        }
        if (!gliding_) lin_ = s1_ = s2_ = drive_;
        target_ = drive;
        linStep_ = (static_cast<double>(target_) - lin_) / static_cast<double>(glideSamples_);
        linLeft_ = glideSamples_;
        gliding_ = true;
    }
    float drive() const noexcept { return drive_; }
    float driveTarget() const noexcept { return target_; }
    bool driveGliding() const noexcept { return gliding_; }
    void setOutputGain(float gain) noexcept { gain_ = gain; }

    /// Clears the shaper state and lands the drive on its target.
    void reset() noexcept {
        adaa1_.reset();
        adaa2_.reset();
        drive_ = target_;
        lin_ = s1_ = s2_ = target_;
        linLeft_ = 0;
        gliding_ = false;
    }

    /// Delay in half samples at the rate the stage runs at: ADAA1 adds 1/2, ADAA2 adds 1.
    int delayHalfSamples() const noexcept { return static_cast<int>(order_); }

    void process(float* data, std::size_t n) noexcept {
        if (gliding_) { // glide samples first, then the fixed-drive kernel below (unchanged)
            std::size_t m = 0;
            switch (order_) {
            case AdaaOrder::None: m = processGlide(data, n, [](double x) { return Fn::f(x); }); break;
            case AdaaOrder::First: m = processGlide(data, n, [this](double x) { return adaa1_.tick(x); }); break;
            case AdaaOrder::Second: m = processGlide(data, n, [this](double x) { return adaa2_.tick(x); }); break;
            }
            data += m;
            n -= m;
        }
        switch (order_) {
        case AdaaOrder::None: processNaive<Fn>(data, n, drive_, gain_); break;
        case AdaaOrder::First: adaa1_.process(data, n, drive_, gain_); break;
        case AdaaOrder::Second: adaa2_.process(data, n, drive_, gain_); break;
        }
    }

private:
    /// Next glide value; ends the glide on the sample it lands on the target.
    double nextDrive() noexcept {
        const double target = target_;
        if (linLeft_ > 0) lin_ = --linLeft_ == 0 ? target : lin_ + linStep_;
        if (k_ >= 1.0) {
            s1_ = s2_ = lin_;
        } else {
            s1_ += k_ * (lin_ - s1_);
            s2_ += k_ * (s1_ - s2_);
        }
        const double eps = 1e-6 * std::max(1.0, std::abs(target)); // double state: no stall above it
        if (linLeft_ == 0 && std::abs(s1_ - target) <= eps && std::abs(s2_ - target) <= eps) {
            lin_ = s1_ = s2_ = target;
            drive_ = target_;
            gliding_ = false;
            return target;
        }
        drive_ = static_cast<float>(s2_);
        return s2_;
    }

    template <typename Tick>
    std::size_t processGlide(float* data, std::size_t n, Tick&& tick) noexcept {
        std::size_t i = 0;
        for (; i < n && gliding_; ++i) {
            const double d = nextDrive();
            data[i] = static_cast<float>(tick(static_cast<double>(data[i]) * d) * gain_);
        }
        return i;
    }

    Adaa1<Fn> adaa1_;
    Adaa2<Fn> adaa2_;
    AdaaOrder order_ = AdaaOrder::First;
    float drive_ = 1.0f;  // the value the fixed kernel uses; the latest glide value while gliding
    float target_ = 1.0f;
    float gain_ = 1.0f;
    double lin_ = 1.0, linStep_ = 0.0, s1_ = 1.0, s2_ = 1.0, k_ = 1.0;
    int glideSamples_ = 0, linLeft_ = 0;
    bool gliding_ = false;
};

template <typename... Stages>
class NonlinearStage {
    static_assert(sizeof...(Stages) > 0, "NonlinearStage needs at least one stage");

public:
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
    }

    /// In place, any n (chunked internally by maxBlock).
    void process(float* data, std::size_t n) noexcept KM_REALTIME {
        const ScopedNoDenormals noDenormals;
        while (n > 0) {
            const std::size_t m = std::min(n, maxBlock_);
            auto hi = os_.upsample(data, m);
            forEach([hi](auto& s) { s.process(hi.data(), hi.size()); });
            os_.downsample(data, m);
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
    std::size_t maxBlock_ = 1;
    int oddHalf_ = 0;
};

} // namespace km::dsp
