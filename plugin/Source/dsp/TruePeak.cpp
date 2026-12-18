// True-peak meter and limiter (P1-DSP-020), see TruePeak.h and DECISIONS D-252.
#include "dsp/TruePeak.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace km::dsp {

namespace {
// Design values, measured in D-252 (hold, attack and headroom swept against the contract tests and
// 1500 seeded fuzz cases at zero headroom).
constexpr int kHold = 10;             // samples each side of a 4x point whose gain it constrains: the 81-tap support
constexpr double kAttackMs = 0.35;    // box length of the gain ramp (15 samples at 44.1 kHz)
constexpr double kHeadroomDb = 0.15;  // under the ceiling: gain-ramp residue and the 4x blind spot on kicks
constexpr double kReleaseMs = 80.0;   // time constant of the gain deficit
} // namespace

namespace truepeak {
namespace {

double besselI0(double x) noexcept {
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 60; ++k) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}

/// scipy.signal.resample_poly(x, 4, 1): firwin(81, 1/4, window=("kaiser", 5.0)) times 4, so each of the
/// four polyphase branches has a DC gain of about 1.
Interp4 makeInterp4() noexcept {
    std::array<double, 81> h{};
    double sum = 0.0;
    for (std::size_t n = 0; n < 81; ++n) {
        const double t = (static_cast<double>(n) - 40.0) / 4.0;
        const double sinc = std::abs(t) < 1e-12 ? 1.0 : std::sin(std::numbers::pi * t) / (std::numbers::pi * t);
        const double r = 2.0 * static_cast<double>(n) / 80.0 - 1.0;
        h[n] = sinc * besselI0(5.0 * std::sqrt(std::max(0.0, 1.0 - r * r))) / besselI0(5.0);
        sum += h[n];
    }
    for (auto& v : h) v *= 4.0 / sum;
    Interp4 out;
    // Phase p, tap u: x[m - 20 + u] times h[80 - 4u + p] for the point (m - 10) + p / 4.
    for (std::size_t p = 0; p < 4; ++p)
        for (std::size_t u = 0; u <= 20; ++u) {
            const long k = 80 - 4 * static_cast<long>(u) + static_cast<long>(p);
            out.coef[p][u] = (k >= 0 && k <= 80) ? h[static_cast<std::size_t>(k)] : 0.0;
        }
    return out;
}

// Built at static initialisation, before any audio thread exists: no guard on the audio path.
const Interp4 kInterp4 = makeInterp4();

} // namespace

namespace {
inline double finiteOrZero(float v) noexcept { return std::isfinite(v) ? static_cast<double>(v) : 0.0; }
} // namespace

void Detector::prepare(std::size_t maxChunk) {
    chunk_ = std::clamp<std::size_t>(maxChunk, 1, 512);
    lin_.assign(kHistory + chunk_, 0.0);
    acc_.assign(3 * chunk_, 0.0);
}

void Detector::reset() noexcept { std::fill(lin_.begin(), lin_.end(), 0.0); }

void Detector::run(const float* x, std::size_t k, double* out, bool combine) noexcept KM_REALTIME {
    const Interp4& h = kInterp4;
    double* lin = lin_.data(); // lin[i + u] = x[m - 20 + u] for the sample m = chunk start + i
    for (std::size_t i = 0; i < k; ++i) lin[kHistory + i] = finiteOrZero(x[i]);
    for (std::size_t p = 1; p < 4; ++p) {
        double* a = acc_.data() + (p - 1) * chunk_;
        std::fill(a, a + k, 0.0);
        for (std::size_t u = 1; u <= 20; ++u) {
            const double c = h.coef[p][u];
            const double* src = lin + u;
            for (std::size_t i = 0; i < k; ++i) a[i] += c * src[i];
        }
    }
    // Phase 0 is the sample x[m - 10] itself (the other taps sit on sinc zeros): never below its |value|.
    const double c0 = std::max(1.0, h.coef[0][10]);
    const double *a1 = acc_.data(), *a2 = a1 + chunk_, *a3 = a2 + chunk_;
    for (std::size_t i = 0; i < k; ++i) {
        const double v = std::max(std::max(std::abs(lin[i + 10]) * c0, std::abs(a1[i])), std::max(std::abs(a2[i]), std::abs(a3[i])));
        out[i] = combine ? std::max(out[i], v) : v;
    }
    std::copy(lin + k, lin + k + kHistory, lin); // keep the last 20 samples
}

} // namespace truepeak

// ---------------------------------------------------------------------------------------------
// TruePeakMeter
// ---------------------------------------------------------------------------------------------

void TruePeakMeter::prepare(double, int maxBlock) {
    det_.prepare(static_cast<std::size_t>(std::max(1, maxBlock)));
    peaks_.assign(det_.chunk(), 0.0);
    reset();
}

void TruePeakMeter::reset() noexcept {
    det_.reset();
    count_ = 0;
    peak_ = 0.0;
}

void TruePeakMeter::process(const float* data, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    if (peaks_.empty()) return; // not prepared
    for (std::size_t start = 0; start < n;) {
        const std::size_t k = std::min(det_.chunk(), n - start);
        det_.run(data + start, k, peaks_.data(), false);
        for (std::size_t i = 0; i < k; ++i) {
            const float v = data[start + i];
            if (std::isfinite(v)) peak_ = std::max(peak_, static_cast<double>(std::abs(v)));
            // The 4x points of group m - 10 belong to the signal from m = 10 on (kicklab interpolates
            // from time 0 and does not append zeros).
            if (count_ >= 10) peak_ = std::max(peak_, peaks_[i]);
            ++count_;
        }
        start += k;
    }
}

double TruePeakMeter::peakDb() const noexcept {
    return peak_ > 1e-30 ? std::max(20.0 * std::log10(peak_), kFloorDb) : kFloorDb;
}

// ---------------------------------------------------------------------------------------------
// TruePeakLimiter
// ---------------------------------------------------------------------------------------------

void TruePeakLimiter::prepare(double sampleRate, int maxBlock) {
    attack_ = std::max(1, static_cast<int>(std::lround(kAttackMs * 1e-3 * sampleRate)));
    window_ = attack_ + 2 * kHold;
    // A requirement of 4x group c is known once x[c + 10] arrived; it reaches back kHold + attack_ - 1
    // samples before c through the sliding minimum and the box average.
    latency_ = attack_ + kHold + 9;
    releaseCoef_ = std::exp(-1.0 / (kReleaseMs * 1e-3 * sampleRate));
    for (auto& d : delay_) d.assign(static_cast<std::size_t>(latency_), 0.0f);
    for (auto& d : det_) d.prepare(static_cast<std::size_t>(std::max(1, maxBlock)));
    peaks_.assign(det_[0].chunk(), 0.0);
    dqIndex_.assign(static_cast<std::size_t>(window_) + 1, 0);
    dqValue_.assign(static_cast<std::size_t>(window_) + 1, 1.0);
    box_.assign(static_cast<std::size_t>(attack_), 0.0);
    setCeilingDb(ceilingDb_);
    reset();
}

void TruePeakLimiter::reset() noexcept {
    for (auto& d : det_) d.reset();
    for (auto& d : delay_) std::fill(d.begin(), d.end(), 0.0f);
    delayPos_ = 0;
    index_ = -10;
    dqHead_ = 0;
    dqSize_ = 0;
    deficit_ = 0.0;
    std::fill(box_.begin(), box_.end(), 0.0);
    boxPos_ = 0;
    boxSum_ = 0.0;
    boxNonZero_ = 0;
    minGain_ = 1.0;
}

void TruePeakLimiter::setCeilingDb(double dbtp) noexcept {
    if (std::isnan(dbtp)) return;
    ceilingDb_ = std::clamp(dbtp, kMinCeilingDb, kMaxCeilingDb);
    limitLin_ = std::pow(10.0, (ceilingDb_ - kHeadroomDb) / 20.0);
}

double TruePeakLimiter::maxGainReductionDb() const noexcept {
    return minGain_ < 1.0 ? -20.0 * std::log10(minGain_) : 0.0;
}

template <int Channels>
void TruePeakLimiter::run(float* const* io, std::size_t n) noexcept KM_REALTIME {
    // Detection for the chunk first (linked: the larger of the two channels), then the gain per sample.
    for (int ch = 0; ch < Channels; ++ch) det_[static_cast<std::size_t>(ch)].run(io[ch], n, peaks_.data(), ch > 0);
    for (std::size_t i = 0; i < n; ++i) {
        const double peak = peaks_[i];
        const double need = peak > limitLin_ ? limitLin_ / peak : 1.0;

        // Sliding minimum of the requirements over the last window_ groups (monotonic deque).
        const std::size_t cap = dqIndex_.size();
        while (dqSize_ > 0) {
            std::size_t back = dqHead_ + dqSize_ - 1;
            if (back >= cap) back -= cap;
            if (dqValue_[back] < need) break;
            --dqSize_;
        }
        std::size_t slot = dqHead_ + dqSize_;
        if (slot >= cap) slot -= cap;
        dqIndex_[slot] = index_;
        dqValue_[slot] = need;
        ++dqSize_;
        if (dqIndex_[dqHead_] <= index_ - window_) {
            dqHead_ = dqHead_ + 1 == cap ? 0 : dqHead_ + 1;
            --dqSize_;
        }
        const double held = dqValue_[dqHead_];
        ++index_;

        // Release: the gain deficit decays exponentially, never below what the window asks for.
        double d = std::max(1.0 - held, deficit_ * releaseCoef_);
        if (d < 1e-12) d = 0.0;
        deficit_ = d;

        // Box average across the attack: each averaged value is at or below the requirement of the
        // sample the gain lands on, so the gain is too.
        const double old = box_[boxPos_];
        box_[boxPos_] = d;
        boxPos_ = boxPos_ + 1 == box_.size() ? 0 : boxPos_ + 1;
        boxNonZero_ += (d != 0.0 ? 1 : 0) - (old != 0.0 ? 1 : 0);
        boxSum_ += d - old;
        if (boxNonZero_ == 0) boxSum_ = 0.0; // exact unity again, no rounding residue
        const double g = boxSum_ == 0.0 ? 1.0 : 1.0 - boxSum_ / static_cast<double>(attack_);
        minGain_ = std::min(minGain_, g);

        for (int ch = 0; ch < Channels; ++ch) {
            float& slotRef = delay_[static_cast<std::size_t>(ch)][delayPos_];
            const float delayed = slotRef;
            const float in = io[ch][i];
            slotRef = std::isfinite(in) ? in : 0.0f;
            io[ch][i] = g == 1.0 ? delayed : static_cast<float>(static_cast<double>(delayed) * g);
        }
        delayPos_ = delayPos_ + 1 == delay_[0].size() ? 0 : delayPos_ + 1;
    }
}

void TruePeakLimiter::process(float* data, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    if (peaks_.empty()) return; // not prepared
    for (std::size_t start = 0; start < n; start += peaks_.size()) {
        float* io[1] = {data + start};
        run<1>(io, std::min(peaks_.size(), n - start));
    }
}

void TruePeakLimiter::processStereo(float* left, float* right, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    if (peaks_.empty()) return; // not prepared
    for (std::size_t start = 0; start < n; start += peaks_.size()) {
        float* io[2] = {left + start, right + start};
        run<2>(io, std::min(peaks_.size(), n - start));
    }
}

} // namespace km::dsp
