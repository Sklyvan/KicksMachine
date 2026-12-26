// True-peak meter and limiter (P1-DSP-020), see TruePeak.h and DECISIONS D-252.
#include "dsp/TruePeak.h"

#include "dsp/Denormals.h"
#include "dsp/TruePeakKernels.h"

#ifndef KM_SIMD_AVX2_DISPATCH
#define KM_SIMD_AVX2_DISPATCH 0
#endif

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace km::dsp {

namespace {
// Design values, measured in D-252.
constexpr int kHold = 10;            // stage 1: samples each side of a 4x point whose gain it constrains (the support)
constexpr double kAttackMs = 0.35;   // stage 1: box length of the gain ramp (15 samples at 44.1 kHz)
constexpr double kHeadroomDb = 0.15; // stage 1 target under the ceiling: keeps stage 2 idle on kicks, 16x margin
constexpr double kReleaseMs = 80.0;  // stage 1: time constant of the gain deficit
// Stage 2 target: the ceiling less a relative margin for rounding. Its partial sums run in float over
// at most 20 taps: error at most 20 * 2^-24 * sum |h| |z| <= 2.7e-6 of the ceiling per part, with
// sum |h| <= 2.25 and k |z| <= ceiling on the samples (phase 0 is constrained); a point has two parts,
// and the float output adds 2^-24 * sum |h| |y| < 1.4e-7. Total under 6e-6; 2e-5 is 0.00017 dB, far
// inside the contract's 0.001 dB.
constexpr double kStage2Margin = 2.0e-5;

/// A usable sample rate: NaN, infinite or non-positive rates fall back to 48 kHz, others are clamped
/// to 8 kHz .. 768 kHz so the lookahead buffers stay bounded.
double sanitiseRate(double sampleRate) noexcept {
    if (!(sampleRate > 0.0) || !std::isfinite(sampleRate)) return 48000.0;
    return std::clamp(sampleRate, 8000.0, 768000.0);
}

inline double finiteOrZero(float v) noexcept { return std::isfinite(v) ? static_cast<double>(v) : 0.0; }

double besselI0(double x) noexcept {
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 60; ++k) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}

struct Interp4 {
    std::array<std::array<double, 21>, 4> coef{};
};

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
const double kPhase0Gain = std::max(1.0, kInterp4.coef[0][10]);

/// Stage 2 tables, float, 20 lanes (the 19 points straddling a boundary b, c = b - 10 + g, and the
/// point b + 9 wholly after it as lane 19): right[p][u][g] keeps the tap when it reads a sample at or
/// after b (g + u >= 20), left[p][u][g] when it reads one before b (g + u <= 19); else 0.
struct SplitTaps {
    float right[4][21][truepeak::kLanes]{};
    float left[4][21][truepeak::kLanes]{};
};
SplitTaps makeSplitTaps() noexcept {
    SplitTaps t;
    for (std::size_t p = 1; p < 4; ++p)
        for (std::size_t u = 1; u <= 20; ++u)
            for (std::size_t g = 0; g < 20; ++g) { // lanes 20..23 stay 0
                const auto c = static_cast<float>(kInterp4.coef[p][u]);
                t.right[p][u][g] = g + u >= 20 ? c : 0.0f;
                t.left[p][u][g] = g + u <= 19 ? c : 0.0f;
            }
    return t;
}
const SplitTaps kSplit = makeSplitTaps();

/// Stage 1 taps in float (it only steers the gain).
struct Taps1 {
    float t[4][21]{};
    const float* operator[](std::size_t p) const noexcept { return t[p]; }
};
Taps1 makeTaps1() noexcept {
    Taps1 r;
    for (std::size_t p = 0; p < 4; ++p)
        for (std::size_t u = 0; u <= 20; ++u) r.t[p][u] = static_cast<float>(kInterp4.coef[p][u]);
    return r;
}
const Taps1 kTaps1 = makeTaps1();

struct BaselineTag {};

} // namespace

// ---------------------------------------------------------------------------------------------
// Phase detector
// ---------------------------------------------------------------------------------------------

namespace truepeak {

void steeringPhase(const float* lin, std::size_t n, int phase, float* out, simd::Path resolved) noexcept KM_REALTIME {
    const float* taps = kTaps1[static_cast<std::size_t>(phase)];
    if (resolved == simd::Path::Avx2) detail::phaseAvx2(lin, n, taps, out);
    else kimpl::phase<BaselineTag>(lin, n, taps, out);
}

void PhaseDetector::prepare(std::size_t maxChunk) {
    chunk_ = std::clamp<std::size_t>(maxChunk, 1, 512);
    lin_.assign(kHistory + chunk_, 0.0);
}

void PhaseDetector::reset() noexcept { std::fill(lin_.begin(), lin_.end(), 0.0); }

void PhaseDetector::load(const float* x, std::size_t k) noexcept KM_REALTIME {
    double* lin = lin_.data();
    for (std::size_t i = 0; i < k; ++i) lin[kHistory + i] = finiteOrZero(x[i]);
}

void PhaseDetector::phases(std::size_t k, double* p1, double* p2, double* p3) const noexcept KM_REALTIME {
    // One phase at a time across the chunk (vectorises); every sample's sum runs over u = 1..20 in
    // the same order, so the result does not depend on the chunking.
    const double* lin = lin_.data();
    double* out[3] = {p1, p2, p3};
    for (std::size_t p = 1; p < 4; ++p) {
        double* acc = out[p - 1];
        std::fill(acc, acc + k, 0.0);
        for (std::size_t u = 1; u <= 20; ++u) {
            const double c = kInterp4.coef[p][u];
            const double* src = lin + u;
            for (std::size_t i = 0; i < k; ++i) acc[i] += c * src[i];
        }
    }
}

void PhaseDetector::commit(std::size_t k) noexcept KM_REALTIME {
    double* lin = lin_.data();
    std::copy(lin + k, lin + k + kHistory, lin); // keep the last 20 samples
}

} // namespace truepeak

// ---------------------------------------------------------------------------------------------
// TruePeakMeter
// ---------------------------------------------------------------------------------------------

void TruePeakMeter::prepare(double, int maxBlock) {
    det_.prepare(static_cast<std::size_t>(std::max(1, maxBlock)));
    scratch_.assign(3 * det_.chunk(), 0.0);
    reset();
}

void TruePeakMeter::reset() noexcept {
    det_.reset();
    count_ = 0;
    peak_ = 0.0;
}

void TruePeakMeter::process(const float* data, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    if (scratch_.empty()) return; // not prepared
    const std::size_t chunk = det_.chunk();
    double *p1 = scratch_.data(), *p2 = p1 + chunk, *p3 = p2 + chunk;
    for (std::size_t start = 0; start < n;) {
        const std::size_t k = std::min(chunk, n - start);
        det_.load(data + start, k);
        det_.phases(k, p1, p2, p3);
        const double* lin = det_.lin();
        for (std::size_t i = 0; i < k; ++i) {
            const double x = lin[truepeak::PhaseDetector::kHistory + i];
            peak_ = std::max(peak_, std::abs(x));
            // The 4x points of group m - 10 belong to the signal from m = 10 on (kicklab interpolates
            // from time 0 and does not append zeros).
            if (count_ >= 10) {
                const double v = std::max(std::max(std::abs(lin[i + 10]) * kPhase0Gain, std::abs(p1[i])),
                                          std::max(std::abs(p2[i]), std::abs(p3[i])));
                peak_ = std::max(peak_, v);
            }
            ++count_;
        }
        det_.commit(k);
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
    const double fs = sanitiseRate(sampleRate);
    attack_ = std::max(1, static_cast<int>(std::lround(kAttackMs * 1e-3 * fs)));
    window_ = attack_ + 2 * kHold;
    // Stage 1: a requirement of 4x group c is known once x[c + 10] arrived; it reaches back
    // kHold + attack_ - 1 samples before c through the sliding minimum and the box average.
    latency1_ = attack_ + kHold + 9;
    // Stage 2: segment s is decided once its next segment and the left parts of the boundary after
    // that are known, 2 segments minus one sample after its first sample.
    latency2_ = 2 * kSegment - 1;
    releaseCoef_ = std::exp(-1.0 / (kReleaseMs * 1e-3 * fs));
    const std::size_t c = std::clamp<std::size_t>(static_cast<std::size_t>(std::max(1, maxBlock)), 1, 512);
    for (int ch = 0; ch < 2; ++ch) {
        lin1_[ch].assign(truepeak::PhaseDetector::kHistory + c, 0.0f);
        delay1_[ch].assign(static_cast<std::size_t>(latency1_), 0.0f);
        delay2_[ch].assign(static_cast<std::size_t>(latency2_), 0.0f);
        z_[ch].assign(c, 0.0f);
    }
    acc1_.assign(c, 0.0f);
    peaks_.assign(c, 0.0);
    g1_.assign(c, 1.0);
    delayGain_.assign(static_cast<std::size_t>(latency2_), 1.0);
    dqIndex_.assign(static_cast<std::size_t>(window_) + 1, 0);
    dqValue_.assign(static_cast<std::size_t>(window_) + 1, 1.0);
    box_.assign(static_cast<std::size_t>(attack_), 0.0);
    setSimdPath(path_);
    setCeilingDb(ceilingDb_);
    reset();
}

void TruePeakLimiter::reset() noexcept KM_REALTIME {
    for (int ch = 0; ch < 2; ++ch) {
        std::fill(lin1_[ch].begin(), lin1_[ch].end(), 0.0f);
        zbuf_[ch].fill(0.0f);
        std::fill(delay1_[ch].begin(), delay1_[ch].end(), 0.0f);
        std::fill(delay2_[ch].begin(), delay2_[ch].end(), 0.0f);
    }
    std::fill(delayGain_.begin(), delayGain_.end(), 1.0);
    delay1Pos_ = 0;
    delay2Pos_ = 0;
    index_ = -10;
    dqHead_ = 0;
    dqSize_ = 0;
    deficit_ = 0.0;
    std::fill(box_.begin(), box_.end(), 0.0);
    boxPos_ = 0;
    boxSum_ = 0.0;
    boxNonZero_ = 0;
    zIndex_ = 0;
    zPos_ = 0;
    outSeg_ = 0;
    outPos_ = -latency2_;
    segPeak0_ = 0.0;
    for (auto& s : seg_) s = Segment{};
    for (auto& b : bnd_) b = Boundary{}; // boundary 0: nothing before the stream, P_a = 0
    witness_ = 0.0;
    prevGain_ = 1.0;
    minGain_ = 1.0;
}

void TruePeakLimiter::setCeilingDb(double dbtp) noexcept {
    if (std::isnan(dbtp)) return;
    ceilingDb_ = std::clamp(dbtp, kMinCeilingDb, kMaxCeilingDb);
    limitLin_ = std::pow(10.0, (ceilingDb_ - kHeadroomDb) / 20.0);
    ceilLin_ = std::pow(10.0, ceilingDb_ / 20.0) * (1.0 - kStage2Margin);
}

double TruePeakLimiter::maxGainReductionDb() const noexcept KM_REALTIME {
    // A gain that rounded to 0 (from about 280 dB of reduction the deficit 1 - g has no bits left for g)
    // reports the smallest normal double, about 6153 dB, a number and never inf or NaN (D-266).
    return minGain_ < 1.0 ? -20.0 * std::log10(std::max(minGain_, std::numeric_limits<double>::min())) : 0.0;
}

// Stage 1: the smoothing limiter. Writes the chunk's output to z_ and its gains to g1_.
template <int Channels>
void TruePeakLimiter::stage1(float* const* io, std::size_t n) noexcept KM_REALTIME {
    // Detection for the chunk (linked: the larger of the two channels), then the gain per sample.
    // Float, one phase at a time across the chunk (vectorises); every sample's sum runs over the taps
    // in the same order whatever the chunking.
    constexpr std::size_t H = truepeak::PhaseDetector::kHistory;
    float* acc = acc1_.data();
    for (int ch = 0; ch < Channels; ++ch) {
        float* lin = lin1_[ch].data();
        const float* x = io[ch];
        for (std::size_t i = 0; i < n; ++i) lin[H + i] = std::isfinite(x[i]) ? x[i] : 0.0f;
        const auto c0 = static_cast<float>(kPhase0Gain);
        for (std::size_t i = 0; i < n; ++i) {
            const double v = static_cast<double>(std::abs(lin[i + 10]) * c0);
            peaks_[i] = ch == 0 ? v : std::max(peaks_[i], v);
        }
        for (std::size_t p = 1; p < 4; ++p) {
            // One tap at a time across the chunk (vectorises on every compiler); each sample still
            // sums u = 1..20 in order from 0.
            if (avx2_)
                truepeak::detail::phaseAvx2(lin, n, kTaps1[p], acc);
            else
                truepeak::kimpl::phase<BaselineTag>(lin, n, kTaps1[p], acc);
            for (std::size_t i = 0; i < n; ++i) peaks_[i] = std::max(peaks_[i], static_cast<double>(std::abs(acc[i])));
        }
        std::copy(lin + n, lin + n + H, lin); // keep the last 20 samples
    }
    const std::size_t cap = dqIndex_.size();
    for (std::size_t i = 0; i < n; ++i) {
        const double peak = peaks_[i];
        const double need = peak > limitLin_ ? limitLin_ / peak : 1.0;

        // Sliding minimum of the requirements over the last window_ groups (monotonic deque).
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

        // Box average across the attack.
        const double old = box_[boxPos_];
        box_[boxPos_] = d;
        boxPos_ = boxPos_ + 1 == box_.size() ? 0 : boxPos_ + 1;
        boxNonZero_ += (d != 0.0 ? 1 : 0) - (old != 0.0 ? 1 : 0);
        boxSum_ += d - old;
        if (boxNonZero_ == 0) boxSum_ = 0.0; // exact unity again, no rounding residue
        // Never below 0: from about 280 dB of reduction 1 - sum / attack rounds to or under 0 (D-266).
        const double g = boxSum_ == 0.0 ? 1.0 : std::max(0.0, 1.0 - boxSum_ / static_cast<double>(attack_));
        g1_[i] = g;

        for (int ch = 0; ch < Channels; ++ch) {
            float& slotRef = delay1_[ch][delay1Pos_];
            const float delayed = slotRef;
            const float in = io[ch][i];
            slotRef = std::isfinite(in) ? in : 0.0f;
            z_[ch][i] = g == 1.0 ? delayed : static_cast<float>(static_cast<double>(delayed) * g);
        }
        delay1Pos_ = delay1Pos_ + 1 == delay1_[0].size() ? 0 : delay1Pos_ + 1;
    }
}

// End of segment s (its last sample just entered zbuf_): the right parts P_b of boundary s, the point
// wholly inside s, the left parts P_a of boundary s + 1, then the decision for segment s - 1. Each
// point's sum runs over its taps in a fixed order, so the result does not depend on the chunking.
template <int Channels>
void TruePeakLimiter::endOfSegment(std::int64_t s) noexcept KM_REALTIME {
    constexpr std::size_t G = kStraddleGroups;
    Boundary& here = bnd_[static_cast<std::size_t>(s) & 3u];      // P_a filled at the end of s - 1
    Boundary& next = bnd_[static_cast<std::size_t>(s + 1) & 3u];  // P_a filled now, P_b at the end of s + 1
    Segment& seg = seg_[static_cast<std::size_t>(s) & 3u];
    double inside = segPeak0_ * kPhase0Gain, left = 0.0, whole = 0.0;
    for (int ch = 0; ch < 2; ++ch) {
        for (std::size_t p = 1; p < 4; ++p) {
            double* pb = here.b.data() + (static_cast<std::size_t>(ch) * 3 + (p - 1)) * G;
            double* pa = next.a.data() + (static_cast<std::size_t>(ch) * 3 + (p - 1)) * G;
            if (ch >= Channels) {
                std::fill(pb, pb + G, 0.0);
                std::fill(pa, pa + G, 0.0);
                continue;
            }
            // zb[k] = z[sL - 20 + k]. Lane g of block q (g = 4q + l): the point sL - 10 + g reads
            // zb[g + u] (right part when g + u >= 20); the point (s + 1)L - 10 + g reads zb[20 + g + u]
            // (left part when g + u <= 19). Blocks skip the taps that are 0 on all four lanes; each
            // lane still sums its taps in increasing u.
            const float* zb = zbuf_[ch].data();
            alignas(32) float accB[truepeak::kLanes], accA[truepeak::kLanes];
            if (avx2_)
                truepeak::detail::segmentAvx2(zb, kSplit.right[p][0], kSplit.left[p][0], accB, accA);
            else
                truepeak::kimpl::segment<BaselineTag, 4>(zb, kSplit.right[p][0], kSplit.left[p][0], accB, accA);
            const double* ha = here.a.data() + (static_cast<std::size_t>(ch) * 3 + (p - 1)) * G;
            for (std::size_t g = 0; g < G; ++g) {
                pb[g] = static_cast<double>(accB[g]);
                pa[g] = static_cast<double>(accA[g]);
                left = std::max(left, std::abs(pa[g]));
                whole = std::max(whole, std::abs(ha[g] + pb[g]));
            }
            inside = std::max(inside, static_cast<double>(std::abs(accB[19]))); // the point sL + 9
        }
    }
    seg.maxInside = inside;
    seg.maxLeftPart = left;
    here.maxWhole = whole;
    for (int ch = 0; ch < Channels; ++ch)
        std::copy(zbuf_[ch].begin() + kSegment, zbuf_[ch].begin() + 2 * kSegment, zbuf_[ch].begin());
    segPeak0_ = 0.0;
    if (s >= 1) decide(s - 1);
}

bool TruePeakLimiter::leftOk(const Boundary& left, double prev, double v, std::size_t pairs) const noexcept KM_REALTIME {
    double m = 0.0;
    for (std::size_t j = 0; j < pairs; ++j) m = std::max(m, std::abs(prev * left.a[j] + v * left.b[j]));
    return m <= ceilLin_;
}

void TruePeakLimiter::nextRange(const Boundary& right, double v, double wMax, std::size_t pairs, double& lo,
                                double& hi) const noexcept KM_REALTIME {
    const double c = ceilLin_;
    lo = 0.0;
    hi = wMax;
    for (std::size_t j = 0; j < pairs; ++j) {
        const double r = v * right.a[j], b = right.b[j];
        if (b > 0.0) {
            hi = std::min(hi, (c - r) / b);
            lo = std::max(lo, (-c - r) / b);
        } else if (b < 0.0) {
            hi = std::min(hi, (-c - r) / b);
            lo = std::max(lo, (c - r) / b);
        } else if (std::abs(r) > c) {
            lo = 1.0;
            hi = 0.0;
            return;
        }
    }
}

// Segment s gets the largest gain v with: every point inside s at or below the ceiling (v <= R_s),
// every point across its left boundary at or below it with the previous segment's gain, and a gain w
// for segment s + 1 in [0, min(1, R_{s+1}, Gamma_{s+1})] that keeps every point across the right
// boundary legal. Gamma_{s+1} = ceiling / max |P_a| over the boundary after s + 1, so w = 0 is legal
// there for any value at or below it: the next step is always feasible (D-252).
void TruePeakLimiter::decide(std::int64_t s) noexcept KM_REALTIME {
    const double c = ceilLin_, big = std::numeric_limits<double>::max();
    Segment& cur = seg_[static_cast<std::size_t>(s) & 3u];
    const Segment& next = seg_[static_cast<std::size_t>(s + 1) & 3u];
    const Boundary& left = bnd_[static_cast<std::size_t>(s) & 3u];
    const Boundary& right = bnd_[static_cast<std::size_t>(s + 1) & 3u];
    const std::size_t pairs = kPairs; // in mono the pairs of the unused channel are 0 and always legal
    const double rS = cur.maxInside > 0.0 ? c / cur.maxInside : big;
    const double rN = next.maxInside > 0.0 ? c / next.maxInside : big;
    const double gN = next.maxLeftPart > 0.0 ? c / next.maxLeftPart : big;
    const double wMax = std::min(1.0, std::min(rN, gN));
    const double vHi = std::min(1.0, rS);

    // Shortcut: gain 1 after gain 1, every point of both boundaries legal at gain 1 (the same sums the
    // loops below evaluate at v = w = prev = 1), and the next segment may also take gain 1.
    if (prevGain_ == 1.0 && vHi == 1.0 && wMax == 1.0 && left.maxWhole <= c && right.maxWhole <= c) {
        cur.gain = 1.0;
        witness_ = 1.0;
        return;
    }

    auto feasible = [&](double v, double& w) noexcept {
        // At prev = v = 1 the left check is |P_a + P_b| <= c, the same sums maxWhole holds.
        const bool leftLegal = (prevGain_ == 1.0 && v == 1.0) ? left.maxWhole <= c : leftOk(left, prevGain_, v, pairs);
        if (!leftLegal) return false;
        // Fast check: the largest allowed next gain.
        double m = 0.0;
        for (std::size_t j = 0; j < pairs; ++j) m = std::max(m, std::abs(v * right.a[j] + wMax * right.b[j]));
        if (m <= c) {
            w = wMax;
            return true;
        }
        double lo = 0.0, hi = 0.0;
        nextRange(right, v, wMax, pairs, lo, hi);
        if (lo > hi) return false;
        w = hi;
        return true;
    };

    double v = vHi, w = 0.0;
    if (!feasible(v, w)) {
        // The feasible set is an interval that holds the witness: bisect between them.
        double good = std::min(witness_, vHi), bad = vHi;
        double wGood = 0.0;
        if (!feasible(good, wGood)) wGood = 0.0; // rounding only: the witness is feasible by induction
        for (int it = 0; it < 40; ++it) {
            const double mid = 0.5 * (good + bad);
            double wm = 0.0;
            if (feasible(mid, wm)) {
                good = mid;
                wGood = wm;
            } else {
                bad = mid;
            }
        }
        v = good;
        w = wGood;
    }
    cur.gain = v;
    prevGain_ = v;
    witness_ = w;
}

// Stage 2: the verification stage on the chunk z_ (stage 1 output); writes the final output to io.
template <int Channels>
void TruePeakLimiter::stage2(float* const* io, std::size_t n) noexcept KM_REALTIME {
    for (std::size_t i = 0; i < n; ++i) {
        // zIndex_ counts segments, zPos_ the sample inside the current one; outPos_ trails them by
        // latency2_ samples (negative before the first output sample).
        const std::size_t pos = zPos_;
        for (int ch = 0; ch < Channels; ++ch) {
            const float zv = z_[ch][i];
            zbuf_[ch][kSegment + pos] = zv;
            segPeak0_ = std::max(segPeak0_, static_cast<double>(std::abs(zv)));
        }
        if (pos + 1 == static_cast<std::size_t>(kSegment)) {
            endOfSegment<Channels>(zIndex_);
            ++zIndex_;
            zPos_ = 0;
        } else {
            zPos_ = pos + 1;
        }

        // Output: the sample latency2_ before, with its segment's gain (decided at the end of the
        // segment after it).
        const double k = outPos_ >= 0 ? seg_[static_cast<std::size_t>(outSeg_) & 3u].gain : 1.0;
        if (++outPos_ == kSegment) {
            outPos_ = 0;
            ++outSeg_;
        }
        const double gPrev = delayGain_[delay2Pos_];
        delayGain_[delay2Pos_] = g1_[i];
        minGain_ = std::min(minGain_, gPrev * k);
        for (int ch = 0; ch < Channels; ++ch) {
            float& slotRef = delay2_[ch][delay2Pos_];
            const float zo = slotRef;
            slotRef = z_[ch][i];
            io[ch][i] = k == 1.0 ? zo : static_cast<float>(static_cast<double>(zo) * k);
        }
        delay2Pos_ = delay2Pos_ + 1 == delay2_[0].size() ? 0 : delay2Pos_ + 1;
    }
}

template <int Channels>
void TruePeakLimiter::run(float* const* io, std::size_t n) noexcept KM_REALTIME {
    stage1<Channels>(io, n);
    stage2<Channels>(io, n);
}

void TruePeakLimiter::processSmoothingOnly(float* data, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    if (peaks_.empty()) return; // not prepared
    for (std::size_t start = 0; start < n; start += peaks_.size()) {
        const std::size_t m = std::min(peaks_.size(), n - start);
        float* io[1] = {data + start};
        stage1<1>(io, m);
        std::copy_n(z_[0].begin(), m, data + start);
        // process() reads the gains at the end of stage 2.
        for (std::size_t i = 0; i < m; ++i) minGain_ = std::min(minGain_, g1_[i]);
    }
}

void TruePeakLimiter::processVerificationOnly(float* data, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    if (peaks_.empty()) return; // not prepared
    for (std::size_t start = 0; start < n; start += peaks_.size()) {
        const std::size_t m = std::min(peaks_.size(), n - start);
        for (std::size_t i = 0; i < m; ++i) {
            const float x = data[start + i];
            z_[0][i] = std::isfinite(x) ? x : 0.0f;
            g1_[i] = 1.0;
        }
        float* io[1] = {data + start};
        stage2<1>(io, m);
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

void TruePeakLimiter::setSimdPath(simd::Path p) noexcept {
    path_ = simd::resolve(p);
    avx2_ = path_ == simd::Path::Avx2;
}

#if !KM_SIMD_AVX2_DISPATCH
// Never selected (isAvailable(Avx2) is false); defined so the calls link.
namespace truepeak::detail {
void phaseAvx2(const float* lin, std::size_t n, const float* taps, float* acc) noexcept KM_REALTIME {
    kimpl::phase<BaselineTag>(lin, n, taps, acc);
}
void segmentAvx2(const float* zb, const float* right, const float* left, float* accB, float* accA) noexcept KM_REALTIME {
    kimpl::segment<BaselineTag, 4>(zb, right, left, accB, accA);
}
bool truePeakAvx2UnitHasAvx2() noexcept { return false; }
} // namespace truepeak::detail
#endif

} // namespace km::dsp
