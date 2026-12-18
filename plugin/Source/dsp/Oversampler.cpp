#include "dsp/Oversampler.h"

#include "dsp/HalfbandCoeffs.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace km::dsp {

namespace detail {

// ------------------------------------------------------------------------------------- FIR up
void FirHalfbandUp::setTaps(std::span<const float> side) noexcept {
    k_ = std::min(side.size(), kMaxSide);
    m_ = k_ / 2;
    for (std::size_t t = 0; t < m_; ++t) g_[t] = 2.0f * side[t]; // gain 2 restores the zero-stuffed level
    reset();
}

void FirHalfbandUp::reset() noexcept {
    hist_.fill(0.0f);
    pos_ = 0;
}

void FirHalfbandUp::process(const float* in, std::size_t n, float* out) noexcept {
    // v[2n] = sum_t 2 h[2t] x[n - t] (side taps), v[2n + 1] = x[n - M + 1] (centre tap 1/2, times 2).
    for (std::size_t i = 0; i < n; ++i) {
        pos_ = (pos_ == 0 ? k_ : pos_) - 1;
        hist_[pos_] = in[i];
        hist_[pos_ + k_] = in[i];
        const float* h = hist_.data() + pos_; // h[t] = x[n - t], t < k
        float acc = 0.0f;
        for (std::size_t t = 0; t < m_; ++t) acc += g_[t] * (h[t] + h[k_ - 1 - t]);
        out[2 * i] = acc;
        out[2 * i + 1] = h[m_ - 1];
    }
}

// ----------------------------------------------------------------------------------- FIR down
void FirHalfbandDown::setTaps(std::span<const float> side) noexcept {
    k_ = std::min(side.size(), kMaxSide);
    m_ = k_ / 2;
    for (std::size_t t = 0; t < m_; ++t) h_[t] = side[t];
    reset();
}

void FirHalfbandDown::reset() noexcept {
    even_.fill(0.0f);
    odd_.fill(0.0f);
    pos_ = 0;
}

void FirHalfbandDown::process(const float* in, std::size_t n, float* out) noexcept {
    // y[n] = (h * w)[2n] = sum_t h[2t] w_even[n - t] + 1/2 w_odd[n - M].
    for (std::size_t i = 0; i < n; ++i) {
        const float e = in[2 * i];
        const float o = in[2 * i + 1];
        pos_ = (pos_ == 0 ? k_ : pos_) - 1;
        even_[pos_] = e;
        even_[pos_ + k_] = e;
        odd_[pos_] = o;
        odd_[pos_ + k_] = o;
        const float* ev = even_.data() + pos_;
        float acc = 0.0f;
        for (std::size_t t = 0; t < m_; ++t) acc += h_[t] * (ev[t] + ev[k_ - 1 - t]);
        out[i] = acc + 0.5f * odd_[pos_ + m_];
    }
}

// ------------------------------------------------------------------------------------- IIR
void AllpassChain::setCoefs(std::span<const float> coefs, std::size_t first) noexcept {
    n_ = 0;
    for (std::size_t i = first; i < coefs.size() && n_ < kMax; i += 2) a_[n_++] = coefs[i];
    reset();
}

void AllpassChain::reset() noexcept { mem_.fill(0.0f); }

void IirHalfbandUp::setCoefs(std::span<const float> coefs) noexcept {
    p0_.setCoefs(coefs, 0);
    p1_.setCoefs(coefs, 1);
}

void IirHalfbandUp::reset() noexcept {
    p0_.reset();
    p1_.reset();
    count_ = 0;
}

void IirHalfbandUp::process(const float* in, std::size_t n, float* out) noexcept {
    // Zero-stuffed input through 2 H(z) = A0(z^2) + z^-1 A1(z^2): even outputs A0(x), odd A1(x).
    for (std::size_t i = 0; i < n; ++i) {
        const float x = in[i];
        out[2 * i] = p0_.tick(x);
        out[2 * i + 1] = p1_.tick(x);
        if ((++count_ & 31u) == 0u) {
            p0_.flushState();
            p1_.flushState();
        }
    }
}

void IirHalfbandDown::setCoefs(std::span<const float> coefs) noexcept {
    p0_.setCoefs(coefs, 0);
    p1_.setCoefs(coefs, 1);
    reset();
}

void IirHalfbandDown::reset() noexcept {
    p0_.reset();
    p1_.reset();
    prevOdd_ = 0.0f;
    count_ = 0;
}

void IirHalfbandDown::process(const float* in, std::size_t n, float* out) noexcept {
    // y[n] = (H w)[2n] = 1/2 (A0(w_even)[n] + A1(w_odd)[n - 1]).
    for (std::size_t i = 0; i < n; ++i) {
        const float e = in[2 * i];
        const float o = in[2 * i + 1];
        out[i] = 0.5f * (p0_.tick(e) + p1_.tick(prevOdd_));
        prevOdd_ = o;
        if ((++count_ & 31u) == 0u) {
            p0_.flushState();
            p1_.flushState();
            prevOdd_ = flushTiny(prevOdd_);
        }
    }
}

} // namespace detail

// --------------------------------------------------------------------------------- Oversampler
std::span<const float> Oversampler::firStageTaps(int stage) noexcept {
    switch (stage) {
    case 1: return halfband::kFirStage1;
    case 2: return halfband::kFirStage2;
    case 3: return halfband::kFirStage3;
    case 4: return halfband::kFirStage4;
    default: return {};
    }
}

std::span<const float> Oversampler::iirStageCoefs(int factor, int stage) noexcept {
    switch (factor) {
    case 2:
        if (stage == 1) return halfband::kIir2xStage1;
        break;
    case 4:
        if (stage == 1) return halfband::kIir4xStage1;
        if (stage == 2) return halfband::kIir4xStage2;
        break;
    case 8:
        if (stage == 1) return halfband::kIir8xStage1;
        if (stage == 2) return halfband::kIir8xStage2;
        if (stage == 3) return halfband::kIir8xStage3;
        break;
    case 16:
        if (stage == 1) return halfband::kIir16xStage1;
        if (stage == 2) return halfband::kIir16xStage2;
        if (stage == 3) return halfband::kIir16xStage3;
        if (stage == 4) return halfband::kIir16xStage4;
        break;
    default: break;
    }
    return {};
}

void Oversampler::prepare(double sampleRate, int maxBlock, int factor, OversamplingFilter filter,
                          int innerDelayTopRate) {
    sampleRate_ = sampleRate;
    filter_ = filter;
    factor_ = 1;
    stages_ = 0;
    while (factor_ < factor && factor_ < kMaxFactor) {
        factor_ *= 2;
        ++stages_;
    }
    maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
    bufA_.assign(maxBlock_ * static_cast<std::size_t>(factor_), 0.0f);
    bufB_.assign(maxBlock_ * static_cast<std::size_t>(factor_), 0.0f);

    const int inner = std::max(innerDelayTopRate, 0);
    padLen_ = 0;
    if (filter_ == OversamplingFilter::ReferenceFir) {
        // Round trip in top-rate samples: stage s contributes its centre delay c_s = 2M_s - 1 at
        // rate 2^s twice (up and down), i.e. c_s * 2^(S - s + 1) top-rate samples.
        long long top = inner;
        for (int s = 1; s <= stages_; ++s) {
            const auto taps = firStageTaps(s);
            firUp_[static_cast<std::size_t>(s - 1)].setTaps(taps);
            firDown_[static_cast<std::size_t>(s - 1)].setTaps(taps);
            top += static_cast<long long>(taps.size() - 1) << (stages_ - s + 1);
        }
        const long long pad = (factor_ - top % factor_) % factor_;
        padLen_ = static_cast<std::size_t>(pad);
        latency_ = static_cast<int>((top + pad) / factor_);
        latencyExact_ = static_cast<double>(latency_);
    } else {
        double l = static_cast<double>(inner) / factor_;
        for (int s = 1; s <= stages_; ++s) {
            const auto coefs = iirStageCoefs(factor_, s);
            iirUp_[static_cast<std::size_t>(s - 1)].setCoefs(coefs);
            iirDown_[static_cast<std::size_t>(s - 1)].setCoefs(coefs);
            // DC group delay of H = 1/2 [A0(z^2) + z^-1 A1(z^2)] at its high rate: the mean of the
            // two paths (they are in phase at DC); a first-order allpass in z^2 adds 2 (1-a)/(1+a).
            double gd = 1.0;
            for (float a : coefs) gd += 2.0 * (1.0 - a) / (1.0 + a);
            gd *= 0.5;
            l += gd / static_cast<double>(1 << (s - 1)); // round trip, in base-rate samples
        }
        latencyExact_ = l;
        latency_ = static_cast<int>(std::lround(l));
    }
    upCalls_ = 0;
    downCalls_ = 0;
    reset();
}

void Oversampler::reset() noexcept {
    for (auto& s : firUp_) s.reset();
    for (auto& s : firDown_) s.reset();
    for (auto& s : iirUp_) s.reset();
    for (auto& s : iirDown_) s.reset();
    pad_.fill(0.0f);
    padPos_ = 0;
}

std::span<float> Oversampler::upsample(const float* in, std::size_t n) noexcept {
    assert(denormalsFlushed() && "Oversampler::upsample: caller must hold ScopedNoDenormals (FTZ/DAZ)");
    n = std::min(n, maxBlock_);
    ++upCalls_;
    const bool fir = filter_ == OversamplingFilter::ReferenceFir;
    if (stages_ == 0) {
        std::copy(in, in + n, bufA_.data());
        topInA_ = true;
        topLen_ = n;
        return {bufA_.data(), n};
    }
    const float* src = in;
    std::size_t len = n;
    for (int s = 0; s < stages_; ++s) {
        float* dst = (s % 2 == 0) ? bufA_.data() : bufB_.data();
        const auto idx = static_cast<std::size_t>(s);
        if (fir)
            firUp_[idx].process(src, len, dst);
        else
            iirUp_[idx].process(src, len, dst);
        src = dst;
        len *= 2;
    }
    topInA_ = (stages_ - 1) % 2 == 0;
    topLen_ = len;
    return {topInA_ ? bufA_.data() : bufB_.data(), len};
}

void Oversampler::downsample(float* out, std::size_t n) noexcept {
    assert(denormalsFlushed() && "Oversampler::downsample: caller must hold ScopedNoDenormals (FTZ/DAZ)");
    n = std::min(n, maxBlock_);
    ++downCalls_;
    float* top = topInA_ ? bufA_.data() : bufB_.data();
    std::size_t len = n * static_cast<std::size_t>(factor_);
    if (padLen_ > 0) {
        for (std::size_t i = 0; i < len; ++i) {
            const float v = top[i];
            top[i] = pad_[padPos_];
            pad_[padPos_] = v;
            padPos_ = padPos_ + 1 == padLen_ ? 0 : padPos_ + 1;
        }
    }
    if (stages_ == 0) {
        std::copy(top, top + n, out);
        return;
    }
    const bool fir = filter_ == OversamplingFilter::ReferenceFir;
    for (int s = stages_ - 1; s >= 0; --s) {
        float* dst = s == 0 ? out : top; // decimation in place is safe: writes trail the reads
        const auto idx = static_cast<std::size_t>(s);
        if (fir)
            firDown_[idx].process(top, len / 2, dst);
        else
            iirDown_[idx].process(top, len / 2, dst);
        len /= 2;
    }
}

} // namespace km::dsp
