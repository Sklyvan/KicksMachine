#include "dsp/FormantShifter.h"

#include "dsp/Denormals.h"
#include "dsp/SimdArch.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <type_traits>
#include <utility>

namespace km::dsp {

namespace {

using DoubleBatch = xsimd::batch<double, SimdArch>;

// The analysis settings, in seconds and Hz so that every sample rate sees the same analysis. They
// come from a joint search over the acceptance rows at 44.1 to 192 kHz; the comments say what each
// one trades.
constexpr double kLookAhead = 512.0 / 48000.0; // 10.67 ms
constexpr std::size_t kMaxLatency = 2048;
constexpr double kHop = 1.0 / 150.0; // shorter follows a pitch sweep better, longer is cheaper
// The squared window has to reject twice the lowest tone (87 Hz for a 43.7 Hz kick tail): what is
// left of it is the envelope following the phase of the tone, heard as sidebands. A peak later
// than the middle brings the model closer to the sound it filters (a sweeping kick), and lets more
// of that ripple through.
constexpr double kWindow = 0.050;
constexpr double kWindowPeak = 0.57;
constexpr double kWindowPower = 1.3; // of the Hann shape
// Largest gain of one frozen filter, |A / A'| g' / g: 17 dB for formants, less where only the
// fundamental of a kick lives. It does not bound the filter while it moves: a sweeping tone leaks
// through the notch of A, which trails it, and rings up a pole of A' that travels along (27 times
// the input with this cap alone). Hence the two measures below. Known limit with them, measured
// for shifts of -12 to +12: 5.79 times the input for tones that fall, 11.9 times for driven tones that
// rise (D-508). The falling sweeps of the tests stay below 4 times.
constexpr double kMaxGain = 7.0, kMaxGainLow = 2.0;
constexpr double kMaxGainHz = 330.0; // kMaxGain from here up, 12 dB per octave down to kMaxGainLow
// Peakiness: arithmetic over geometric mean of the power on the warped axis. Noise has 2 to 6 dB, saw
// vowels 10 to 12, a kick with formants 26 to 34, a sine 38. A steady lone tone has no formants to
// shift: its filter is blended with an identity, not all the way, so that it stays a filter.
constexpr double kPeakinessFloor = 1e-4; // of the mean
constexpr double kToneFromDb = 36.0, kToneToDb = 38.0, kToneMost = 0.98;
// Motion: how much worse the model of kMotionFrames hops ago predicts the new spectrum than its own
// model does. 0 dB for a steady sound, up to 1.4 for noise, 2 to 4 for a kick, 5 to 19 for sweeps.
// It counts for more in a lone tone, and for less in the first frames of a sound, which are compared
// with a flat model. Motion closes kMaxGain to 1 and widens every resonance of A and A' with a
// shorter lag window, so that nothing can ring up. At full motion the block is close to a bypass.
constexpr double kMotionFromDb = 2.8, kMotionToDb = 5.0, kMotionOnset = 0.45;
constexpr double kMotionToneDb = 32.0, kMotionPerToneDb = 0.4;
constexpr double kMotionLagWindowHz = 120.0;
constexpr double kDcBlockHz = 10.0;
// How much the warped axis stretches the lowest frequencies, per Hz of sample rate. With kOrder it
// sets the longest lag of the model there: 36 x 6.27 / 48 kHz = 4.7 ms. Longer locks onto the
// harmonics of a 110 Hz saw, shorter cannot cancel a narrow formant at 400 Hz.
constexpr double kStretchPerHz = 6.2727 / 48000.0;
constexpr double kLagWindowHz = 2.0;
constexpr double kNoiseFloor = 1e-2;     // of the mean emphasised power: how deep the model sees
constexpr double kAbsoluteFloor = 1e-7;  // full scale: quieter input fades to an identity
constexpr float kSilence = 1e-9f;        // peak of a window that counts as silence
// 2^126. The analysis hears no more than this: above it 1 / peak is not a normal float, it flushes to
// 0 and the model becomes NaN, which the filter state would keep.
constexpr float kLoudest = 0x1p126f;
constexpr int kEnvelopePasses = 2; // refits with the valleys filled
// The fit hears the input with +6 dB per octave between these, so that a kick's fundamental does not
// take all of the model and counts less as a formant.
constexpr double kEmphasisLowHz = 600.0, kEmphasisHighHz = 1500.0;

inline DoubleBatch load(const double* p) noexcept { return DoubleBatch::load_unaligned(p); }
inline FloatBatch load(const float* p) noexcept { return FloatBatch::load_unaligned(p); }
inline FloatBatch loadReversed(const float* p) noexcept { // p[3], p[2], p[1], p[0]
    return xsimd::swizzle(load(p), xsimd::batch_constant<std::uint32_t, SimdArch, 3, 2, 1, 0>{});
}

// Sum of a[i] b[i]. The accumulation order is fixed here instead of left to the compiler, so every
// target adds in the same order.
double dot(const double* a, const double* b, std::size_t n) noexcept {
    DoubleBatch s0(0.0), s1(0.0), s2(0.0), s3(0.0);
    std::size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        s0 += load(a + i) * load(b + i);
        s1 += load(a + i + 2) * load(b + i + 2);
        s2 += load(a + i + 4) * load(b + i + 4);
        s3 += load(a + i + 6) * load(b + i + 6);
    }
    alignas(16) double t[2];
    ((s0 + s1) + (s2 + s3)).store_aligned(t);
    double s = t[0] + t[1];
    for (; i < n; ++i) s += a[i] * b[i];
    return s;
}

float peakOf(const float* x, std::size_t n) noexcept {
    FloatBatch p(0.0f), q(0.0f);
    std::size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        p = xsimd::max(p, xsimd::abs(load(x + i)));
        q = xsimd::max(q, xsimd::abs(load(x + i + 4)));
    }
    alignas(16) float t[4];
    xsimd::max(p, q).store_aligned(t);
    float peak = std::max(std::max(t[0], t[1]), std::max(t[2], t[3]));
    for (; i < n; ++i) peak = std::max(peak, std::abs(x[i]));
    return peak;
}

// The allpass that warps the axis, D(z) = (z^-1 - l) / (1 - l z^-1), maps w to theta with this
// cosine; low frequencies are stretched for l > 0.
double warpedCos(double cosW, double l) noexcept {
    return std::clamp(((1.0 + l * l) * cosW - 2.0 * l) / (1.0 + l * l - 2.0 * l * cosW), -1.0, 1.0);
}

// Squared magnitude of (1 - b z^-1) / (1 - a z^-1) for a given cos(w).
double shelfPower(double cosW, double b, double a) noexcept {
    return (1.0 + b * b - 2.0 * b * cosW) / (1.0 + a * a - 2.0 * a * cosW);
}

} // namespace

void FormantShifter::prepare(double sampleRate, int /*maxBlock*/) {
    sr_ = std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000.0, 768000.0) : 48000.0;
    const double pi = std::numbers::pi;
    latency_ = std::min(kMaxLatency, static_cast<std::size_t>(sr_ * kLookAhead));
    window_ = static_cast<std::size_t>(std::lround(sr_ * kWindow));
    bins_ = std::bit_ceil(window_) / 2;
    sub_ = static_cast<std::size_t>(std::lround(sr_ * kHop / static_cast<double>(kSubBlocks)));
    hop_ = sub_ * kSubBlocks;
    const double stretch = kStretchPerHz * sr_; // (1 + l) / (1 - l)
    lambda_ = (stretch - 1.0) / (stretch + 1.0);
    emphasisB_ = std::exp(-2.0 * pi * kEmphasisLowHz / sr_);
    emphasisA_ = std::exp(-2.0 * pi * kEmphasisHighHz / sr_);

    dry_.assign(latency_, 0.0f);
    input_.assign(2 * window_, 0.0f);
    blockerGain_ = 1.0 - std::exp(-2.0 * pi * std::min(kDcBlockHz, 0.1 * sr_) / sr_);
    taper_.resize(window_);
    for (std::size_t i = 0; i < window_; ++i) {
        const double u = (static_cast<double>(i) + 0.5) / static_cast<double>(window_);
        const double v = u < kWindowPeak ? 0.5 * u / kWindowPeak : 0.5 + 0.5 * (u - kWindowPeak) / (1.0 - kWindowPeak);
        taper_[i] = static_cast<float>(std::pow(0.5 - 0.5 * std::cos(2.0 * pi * v), kWindowPower));
    }
    for (auto* v : {&re_, &im_, &re2_, &im2_}) v->assign(bins_, 0.0f);
    cos_.resize(bins_ + 1);
    sin_.resize(bins_ + 1);
    binWeight_.resize(bins_ + 1);
    binFraction_.resize(bins_ + 1);
    binCell_.resize(bins_ + 1);
    const double l = lambda_;
    for (std::size_t m = 0; m <= bins_; ++m) {
        const double w = pi * static_cast<double>(m) / static_cast<double>(bins_), c = std::cos(w);
        cos_[m] = static_cast<float>(c);
        sin_[m] = static_cast<float>(std::sin(w));
        const double cell = std::acos(warpedCos(c, l)) / pi * static_cast<double>(kGrid);
        const std::size_t i = std::min(static_cast<std::size_t>(cell), kGrid - 1);
        binCell_[m] = static_cast<std::uint16_t>(i);
        binFraction_[m] = static_cast<float>(cell - static_cast<double>(i));
        const double slope = (1.0 - l * l) / (1.0 + l * l - 2.0 * l * c); // d theta / d w
        binWeight_[m] = static_cast<float>((m == 0 || m == bins_ ? 0.5 : 1.0) * slope * shelfPower(c, emphasisB_, emphasisA_));
    }
    for (std::size_t i = 0; i <= kGrid; ++i) {
        const double theta = pi * static_cast<double>(i) / static_cast<double>(kGrid);
        gridCos_[i] = std::cos(theta);
        if (2 * i <= kGrid) gridCos2_[i] = std::cos(2.0 * theta);
        const double c = warpedCos(gridCos_[i], -l);
        omega_[i] = std::acos(c);
        gridWeight_[i] = shelfPower(c, emphasisB_, emphasisA_);
        const double u = omega_[i] * sr_ / (2.0 * pi * kMaxGainHz);
        const double cap = std::clamp(kMaxGain * u * u, kMaxGainLow, kMaxGain);
        gridCap_[i] = cap * cap;
    }
    for (std::size_t k = 0; k <= kOrder; ++k) {
        const double u = 2.0 * pi * kLagWindowHz / sr_ * stretch * static_cast<double>(k);
        lag_[k] = std::exp(-0.5 * u * u);
        const double wide = u * (kMotionLagWindowHz / kLagWindowHz);
        lagMoving_[k] = std::exp(-0.5 * wide * wide);
    }
    double q = 1.0;
    for (double& v : power_) v = q *= -l;
    wet_.assign(sub_, 0.0f);
    mapShift_ = 0.0f;
    reset();
}

std::size_t FormantShifter::memoryBytes() const noexcept {
    std::size_t n = binCell_.capacity() * sizeof(std::uint16_t);
    for (const auto* v : {&dry_, &input_, &taper_, &re_, &im_, &re2_, &im2_, &cos_, &sin_, &binWeight_, &binFraction_, &wet_})
        n += v->capacity() * sizeof(float);
    return n;
}

void FormantShifter::reset() noexcept KM_REALTIME {
    std::fill(dry_.begin(), dry_.end(), 0.0f);
    std::fill(input_.begin(), input_.end(), 0.0f);
    blocker_ = 0.0;
    dryPos_ = inputPos_ = hopPos_ = 0;
    from_ = Model{};
    to_ = Model{};
    forgetPast();
    x_ = Chain{};
    y_ = Chain{};
    active_ = closing_ = steady_ = silent_ = false;
    quietFrames_ = 0;
    shift_ = shiftTarget_;
    shiftLeft_ = 0;
    mix_.snap(mix_.target());
}

void FormantShifter::setShift(float semitones) noexcept KM_REALTIME {
    if (!std::isfinite(semitones)) return;
    const float st = std::clamp(semitones, -kMaxShift, kMaxShift);
    if (st == shiftTarget_) return;
    shiftTarget_ = st;
    shiftStep_ = (st - shift_) / static_cast<float>(kGlideFrames);
    shiftLeft_ = kGlideFrames;
}

void FormantShifter::setMix(float wet) noexcept KM_REALTIME {
    if (std::isfinite(wet)) mix_.setTarget(std::clamp(wet, 0.0f, 1.0f));
}

// Levinson-Durbin on r_ (r_[0] > 0). Writes the reflection coefficients and returns the prediction
// error; the coefficients of A stay in up_. The polynomial and its reversal are updated as a pair,
// so the inner loop has no dependency between its elements.
double FormantShifter::levinson(Row& reflection) noexcept {
    std::array<double, kOrder + 1> reversed;
    for (std::size_t i = 0; i <= kOrder; ++i) reversed[kOrder - i] = r_[i];
    up_.fill(0.0);
    down_.fill(0.0);
    double* a = up_.data();
    double* b = down_.data() + kOrder + 1;
    a[0] = b[0] = 1.0;
    double e = r_[0];
    for (std::size_t m = 1; m <= kOrder; ++m) {
        const double k = std::clamp(-dot(a, reversed.data() + (kOrder - m), m) / e, -0.999999, 0.999999);
        reflection[m - 1] = k;
        --b; // b[i] is now the reversed polynomial delayed by one
        for (std::size_t i = 0; i <= m; ++i) {
            const double t = a[i];
            a[i] = t + k * b[i];
            b[i] = b[i] + k * t;
        }
        e *= 1.0 - k * k;
    }
    return e;
}

// Reflection coefficients to the polynomial, in up_.
void FormantShifter::stepUp(const Row& reflection) noexcept {
    up_.fill(0.0);
    down_.fill(0.0);
    double* a = up_.data();
    double* b = down_.data() + kOrder + 1;
    a[0] = b[0] = 1.0;
    for (std::size_t m = 1; m <= kOrder; ++m) {
        const double k = reflection[m - 1];
        --b;
        for (std::size_t i = 0; i <= m; ++i) {
            const double t = a[i];
            a[i] = t + k * b[i];
            b[i] = b[i] + k * t;
        }
    }
}

// Complex forward FFT of length bins_ on re_ + j im_ (Stockham, radix 4 and one radix 2 pass when
// needed; re2_ and im2_ are scratch).
void FormantShifter::transform() noexcept {
    float *xr = re_.data(), *xi = im_.data(), *yr = re2_.data(), *yi = im2_.data();
    std::size_t n = bins_, s = 1; // n: length still to do, s: stride
    for (; n >= 4; n /= 4, s *= 4) {
        const std::size_t q = n / 4;
        for (std::size_t j = 0; j < q; ++j) {
            const std::size_t t = 2 * j * s; // the tables step by pi / bins_
            const auto wr = [&](std::size_t k) { return k <= bins_ ? cos_[k] : -cos_[k - bins_]; };
            const auto wi = [&](std::size_t k) { return k <= bins_ ? -sin_[k] : sin_[k - bins_]; };
            const float r1 = wr(t), i1 = wi(t), r2 = wr(2 * t), i2 = wi(2 * t), r3 = wr(3 * t), i3 = wi(3 * t);
            const float *ar = xr + s * j, *ai = xi + s * j;
            float *cr = yr + 4 * s * j, *ci = yi + 4 * s * j;
            const auto butterfly = [&]<class V>(std::size_t i, V) {
                const auto get = [](const float* p) {
                    if constexpr (std::is_same_v<V, float>) return *p;
                    else return load(p);
                };
                const auto put = [](float* p, V v) {
                    if constexpr (std::is_same_v<V, float>) *p = v;
                    else v.store_unaligned(p);
                };
                const V ar0 = get(ar + i), ai0 = get(ai + i), ar1 = get(ar + s * q + i), ai1 = get(ai + s * q + i);
                const V ar2 = get(ar + 2 * s * q + i), ai2 = get(ai + 2 * s * q + i);
                const V ar3 = get(ar + 3 * s * q + i), ai3 = get(ai + 3 * s * q + i);
                const V pr = ar0 + ar2, pi = ai0 + ai2, mr = ar0 - ar2, mi = ai0 - ai2;
                const V qr = ar1 + ar3, qi = ai1 + ai3, dr = ar1 - ar3, di = ai1 - ai3;
                put(cr + i, pr + qr);
                put(ci + i, pi + qi);
                const V ur = mr + di, ui = mi - dr, vr = pr - qr, vi = pi - qi, zr = mr - di, zi = mi + dr;
                put(cr + s + i, ur * V(r1) - ui * V(i1));
                put(ci + s + i, ur * V(i1) + ui * V(r1));
                put(cr + 2 * s + i, vr * V(r2) - vi * V(i2));
                put(ci + 2 * s + i, vr * V(i2) + vi * V(r2));
                put(cr + 3 * s + i, zr * V(r3) - zi * V(i3));
                put(ci + 3 * s + i, zr * V(i3) + zi * V(r3));
            };
            if (s >= 4) {
                for (std::size_t i = 0; i < s; i += 4) butterfly(i, FloatBatch(0.0f));
            } else {
                for (std::size_t i = 0; i < s; ++i) butterfly(i, 0.0f);
            }
        }
        std::swap(xr, yr);
        std::swap(xi, yi);
    }
    if (n == 2) {
        for (std::size_t i = 0; i < s; ++i) {
            const float ar = xr[i], ai = xi[i], br = xr[s + i], bi = xi[s + i];
            yr[i] = ar + br;
            yi[i] = ai + bi;
            yr[s + i] = ar - br;
            yi[s + i] = ai - bi;
        }
        std::swap(xr, yr);
        std::swap(xi, yi);
    }
    if (xr != re_.data()) {
        re_.swap(re2_);
        im_.swap(im2_);
    }
}

// r_[k] = sum over the grid of spectrum[i] cos(k theta_i). The grid is symmetric about pi / 2, where
// even k are even and odd k are odd, so each parity runs over half of it, folded, with the
// recurrence cos((k + 2) t) = 2 cos(2 t) cos(k t) - cos((k - 2) t).
void FormantShifter::cosineSums(const GridRow& spectrum) noexcept {
    constexpr std::size_t half = kGrid / 2;
    double *even = work0_.data(), *evenOld = even + half + 1, *odd = work1_.data(), *oddOld = odd + half + 1;
    for (std::size_t i = 0; i < half; ++i) {
        const double a = spectrum[i], b = spectrum[kGrid - i];
        even[i] = a + b;
        evenOld[i] = (a + b) * gridCos2_[i]; // k = -2
        odd[i] = oddOld[i] = (a - b) * gridCos_[i]; // k = 1 and -1
    }
    even[half] = spectrum[half];
    evenOld[half] = -spectrum[half];
    odd[half] = oddOld[half] = 0.0;
    const auto sumAndStep = [this](double*& now, double*& old) noexcept {
        DoubleBatch s0(0.0), s1(0.0);
        for (std::size_t i = 0; i < half; i += 4) {
            const DoubleBatch b0 = load(now + i), b1 = load(now + i + 2);
            s0 += b0;
            s1 += b1;
            const DoubleBatch c0 = load(gridCos2_.data() + i) * b0, c1 = load(gridCos2_.data() + i + 2) * b1;
            (c0 + c0 - load(old + i)).store_unaligned(old + i);
            (c1 + c1 - load(old + i + 2)).store_unaligned(old + i + 2);
        }
        alignas(16) double t[2];
        (s0 + s1).store_aligned(t);
        const double sum = (t[0] + t[1]) + now[half];
        old[half] = 2.0 * gridCos2_[half] * now[half] - old[half];
        std::swap(now, old);
        return sum;
    };
    for (std::size_t k = 0; k < kOrder; k += 2) {
        r_[k] = sumAndStep(even, evenOld);
        r_[k + 1] = sumAndStep(odd, oddOld);
    }
    r_[kOrder] = sumAndStep(even, evenOld);
}

// The regularised autocorrelation of a spectrum on the grid, and its model. `motion` widens it.
void FormantShifter::fit(const GridRow& spectrum, double floor, double motion, Row& reflection) noexcept {
    cosineSums(spectrum);
    for (std::size_t k = 0; k <= kOrder; ++k) r_[k] *= lag_[k] + motion * (lagMoving_[k] - lag_[k]);
    r_[0] = r_[0] * (1.0 + kNoiseFloor) + floor;
    error_ = levinson(reflection);
}

// Model of the newest window: reflection coefficients, A in up_, prediction error in error_.
// Returns false (and an identity) for silence.
bool FormantShifter::analyse(Row& reflection) noexcept {
    const float* x = input_.data() + inputPos_; // oldest first
    const float peak = peakOf(x, window_);
    if (!(peak > kSilence)) {
        reflection.fill(0.0);
        forgetPast();
        return false;
    }
    const float scale = 1.0f / peak;
    std::fill(re_.begin(), re_.end(), 0.0f);
    std::fill(im_.begin(), im_.end(), 0.0f);
    for (std::size_t i = 0; 2 * i + 1 < window_; ++i) {
        re_[i] = (x[2 * i] * scale) * taper_[2 * i];
        im_[i] = (x[2 * i + 1] * scale) * taper_[2 * i + 1];
    }
    transform();

    // Weighted power of every bin (the real transform unpacked from the complex one)...
    const auto power = [&](auto er, auto ei, auto fr, auto fi, auto c, auto s, auto w) noexcept {
        const auto pr = er + c * fr + s * fi, pi = ei + c * fi - s * fr;
        return (pr * pr + pi * pi) * w;
    };
    re2_[0] = power(re_[0], 0.0f, im_[0], 0.0f, cos_[0], sin_[0], binWeight_[0]);
    const float last = power(re_[0], 0.0f, im_[0], 0.0f, cos_[bins_], sin_[bins_], binWeight_[bins_]);
    std::size_t k = 1;
    const FloatBatch h(0.5f);
    for (; k + 4 <= bins_; k += 4) {
        const FloatBatch ra = load(&re_[k]), ia = load(&im_[k]);
        const FloatBatch rb = loadReversed(&re_[bins_ - k - 3]), ib = loadReversed(&im_[bins_ - k - 3]);
        power(h * (ra + rb), h * (ia - ib), h * (ia + ib), h * (rb - ra), load(&cos_[k]), load(&sin_[k]), load(&binWeight_[k]))
            .store_unaligned(&re2_[k]);
    }
    for (; k < bins_; ++k) {
        const float ra = re_[k], ia = im_[k], rb = re_[bins_ - k], ib = im_[bins_ - k];
        re2_[k] = power(0.5f * (ra + rb), 0.5f * (ia - ib), 0.5f * (ia + ib), 0.5f * (rb - ra), cos_[k], sin_[k], binWeight_[k]);
    }
    // ... dealt onto the warped grid in linear shares between the two nearest points. The cells
    // come in ascending order, so each one is summed in registers.
    spectrum_.fill(0.0);
    const auto deal = [this](std::size_t cell, float left, float right) noexcept {
        spectrum_[cell] += static_cast<double>(left);
        spectrum_[cell + 1] += static_cast<double>(right);
    };
    for (std::size_t i = 0; i < bins_;) {
        const std::size_t cell = binCell_[i];
        float all = 0.0f, right = 0.0f;
        for (; i < bins_ && binCell_[i] == cell; ++i) {
            all += re2_[i];
            right += re2_[i] * binFraction_[i];
        }
        deal(cell, all - right, right);
    }
    deal(kGrid - 1, 0.0f, last); // Nyquist is the last grid point

    const double quiet = kAbsoluteFloor * static_cast<double>(scale);
    const double floor = quiet * quiet * static_cast<double>(window_ * bins_);
    fit(spectrum_, floor, 0.0, reflection);
    measureTone();
    // LPC of a harmonic sound leans towards the strongest harmonics, because the valleys between
    // them count as envelope. Fill whatever lies below the model with the model and fit again.
    for (int pass = 0; pass < kEnvelopePasses; ++pass) {
        envelope(gridCos_, filled_, work0_);
        const double level = error_ / static_cast<double>(kGrid);
        filled_[0] *= 2.0; // the ends of the grid count half
        filled_[kGrid] *= 2.0;
        for (std::size_t i = 0; i <= kGrid; ++i) {
            const double model = level / filled_[i];
            filled_[i] = model > spectrum_[i] ? model : spectrum_[i];
        }
        fit(filled_, floor, motion_, reflection);
    }
    return true;
}

void FormantShifter::forgetPast() noexcept {
    for (auto& past : past_) past.fill(0.0); // a model has past[0] >= 1
    motion_ = tone_ = 0.0;
}

// tone_ and motion_ of the newest window, from the power on the grid and its first model (r_, up_
// and error_). Ratios only, so neither depends on the level.
void FormantShifter::measureTone() noexcept {
    double sum = 0.0;
    for (const double v : spectrum_) sum += v;
    if (!(sum > 0.0)) {
        motion_ = tone_ = 0.0;
        return;
    }
    // The geometric mean as one product, its exponent taken out before it can overflow.
    const double scale = static_cast<double>(kGrid + 1) / sum;
    double product = 1.0;
    int exponent = 0;
    for (std::size_t i = 0; i <= kGrid; ++i) {
        product *= spectrum_[i] * scale + kPeakinessFloor;
        if (i % 8 == 7 || i == kGrid) {
            int e = 0;
            product = std::frexp(product, &e);
            exponent += e;
        }
    }
    constexpr double kDbPerOctave = 3.0102999566398120; // of power
    const double peakiness = -kDbPerOctave * (std::log2(product) + exponent) / static_cast<double>(kGrid + 1);

    // Power that the old A leaves of the new spectrum, over the least that any A leaves.
    auto& past = past_[pastPos_];
    pastPos_ = (pastPos_ + 1) % kMotionFrames;
    const bool onset = past[0] == 0.0;
    const double left = onset ? r_[0] : dot(past.data(), r_.data(), kOrder + 1);
    const double change = (onset ? kMotionOnset : 1.0) * kDbPerOctave * std::log2(std::max(left / error_, 1.0));
    past[0] = dot(up_.data(), up_.data(), kOrder + 1);
    for (std::size_t k = 1; k <= kOrder; ++k) past[k] = 2.0 * dot(up_.data(), up_.data() + k, kOrder + 1 - k);

    const double motion = change + kMotionPerToneDb * std::max(peakiness - kMotionToneDb, 0.0);
    motion_ = std::clamp((motion - kMotionFromDb) / (kMotionToDb - kMotionFromDb), 0.0, 1.0);
    tone_ = kToneMost * std::clamp((peakiness - kToneFromDb) / (kToneToDb - kToneFromDb), 0.0, 1.0);
}

// The points of the warped grid divided by the shift ratio, clamped at Nyquist, and the emphasis at
// the point over the emphasis at its source: the emphasis itself must not move.
void FormantShifter::updateMap() noexcept {
    const double step = std::exp2(-static_cast<double>(shift_) / 12.0);
    for (std::size_t i = 0; i <= kGrid; ++i) {
        const double c = std::cos(std::min(omega_[i] * step, std::numbers::pi));
        mapCos_[i] = warpedCos(c, lambda_);
        mapWeight_[i] = gridWeight_[i] / shelfPower(c, emphasisB_, emphasisA_);
    }
    mapShift_ = shift_;
}

// |A|^2 for the polynomial in up_ at the angles whose cosines are given: c_0 + 2 sum c_k cos(k theta)
// with c the autocorrelation of the coefficients (Clenshaw).
void FormantShifter::envelope(const GridRow& cosines, GridRow& out, std::array<double, kGrid + 2>& work) noexcept {
    work.fill(0.0);
    out.fill(0.0);
    double *a = work.data(), *b = out.data();
    double least = std::abs(up_[0]);
    for (std::size_t k = kOrder; k >= 1; --k) {
        least += std::abs(up_[k]);
        const double c = 2.0 * dot(up_.data(), up_.data() + k, kOrder + 1 - k);
        for (std::size_t i = 0; i <= kGrid; ++i) a[i] = c + 2.0 * cosines[i] * b[i] - a[i];
        std::swap(a, b);
    }
    static_assert(kOrder % 2 == 0); // the last sums are back in out
    const double c0 = dot(up_.data(), up_.data(), kOrder + 1);
    least = 1e-12 * least * least; // rounding level of the sum: never divide by less
    for (std::size_t i = 0; i <= kGrid; ++i) out[i] = std::max(c0 + cosines[i] * b[i] - a[i], least);
}

// P'(f) = P(f / ratio) on the grid, at most the allowed gain above P(f), refitted: A' and the
// gain of the model whose A is in up_, blended with an identity for a lone tone.
void FormantShifter::warp(Model& model) noexcept {
    if (shift_ != mapShift_) updateMap();
    envelope(mapCos_, spectrum_, work0_);
    envelope(gridCos_, filled_, work0_);
    for (std::size_t i = 0; i <= kGrid; ++i) {
        const double cap = 1.0 + (1.0 - motion_) * (gridCap_[i] - 1.0);
        spectrum_[i] = error_ * std::min(mapWeight_[i] / spectrum_[i], cap / filled_[i]);
    }
    spectrum_[0] *= 0.5;
    spectrum_[kGrid] *= 0.5;
    cosineSums(spectrum_);
    const double e = levinson(model.pole) / static_cast<double>(kGrid);
    model.gain = std::sqrt(e / error_);
    model.gain += tone_ * (1.0 - model.gain);
    for (std::size_t i = 0; i < kOrder; ++i) model.pole[i] += tone_ * (model.zero[i] - model.pole[i]);
}

// Runs at every hop boundary: advances the shift glide, enters or leaves the bypass, and puts the
// model of the newest window at the far end of the next hop.
void FormantShifter::frame() noexcept {
    if (shiftLeft_ > 0) shift_ = --shiftLeft_ == 0 ? shiftTarget_ : shift_ + shiftStep_;
    const bool flat = shift_ == 0.0f && shiftLeft_ == 0;
    if (mix_.settledAt(0.0f) || (closing_ && flat)) active_ = false;
    closing_ = false;
    silent_ = false;
    if (!active_ && (mix_.settledAt(0.0f) || flat)) return;

    if (!active_) forgetPast(); // from before the bypass
    from_ = to_;
    const bool sound = analyse(to_.zero);
    if (sound && shift_ != 0.0f) {
        warp(to_);
    } else {
        to_.pole = to_.zero;
        to_.gain = 1.0;
    }
    if (!active_) { // enter with an exact identity: equal models, output history = input history
        from_.zero = from_.pole = to_.zero;
        from_.gain = 1.0;
        y_ = x_;
        active_ = true;
        quietFrames_ = 0;
    }
    steady_ = from_.zero == to_.zero && from_.pole == to_.pole && from_.gain == to_.gain;
    // Silence at both ends: the filter is an identity, and all the audio path reads until the next
    // frame lies inside this silent window as long as the look-ahead covers a hop. Skip the filter.
    silent_ = !sound && steady_ && latency_ >= hop_;
    // The analysis hears no DC, so silence can be a constant: D(1) = 1, the chains settle at it.
    if (silent_) {
        const double constant = static_cast<double>(flushTiny(dry_[dryPos_]));
        x_.section.fill(constant);
        x_.input = constant;
        y_ = x_;
    }
    quietFrames_ = flat ? quietFrames_ + 1 : 0;
    closing_ = quietFrames_ > kSettleFrames;
}

void FormantShifter::updateFilter(std::size_t subBlock) noexcept {
    if (steady_ && subBlock > 0) return; // both ends equal, for instance silence
    const double t = (static_cast<double>(subBlock) + 0.5) / static_cast<double>(kSubBlocks);
    Row k;
    for (std::size_t i = 0; i < kOrder; ++i) k[i] = from_.zero[i] + t * (to_.zero[i] - from_.zero[i]);
    stepUp(k);
    std::copy(up_.begin() + 1, up_.begin() + 1 + kOrder, num_.begin());
    for (std::size_t i = 0; i < kOrder; ++i) k[i] = from_.pole[i] + t * (to_.pole[i] - from_.pole[i]);
    stepUp(k);
    std::copy(up_.begin() + 1, up_.begin() + 1 + kOrder, den_.begin());
    gain_ = from_.gain + t * (to_.gain - from_.gain);
    norm_ = 1.0 / (1.0 + dot(den_.data(), power_.data(), kOrder));
}

namespace {

// The nearest finite float: the gain can carry a huge input past the range of a float.
inline float toFloatRange(double v) noexcept {
    constexpr double most = std::numeric_limits<float>::max();
    return static_cast<float>(std::clamp(v, -most, most));
}

// Sections 1..Order of a chain of D(z) one sample on, for a new input of 0:
//     s_k = v_(k-1) + l v_k - l s_(k-1),  v = the sections and `in` the input at the last sample.
// The recursion over k is unrolled four steps (s_k = e_k + l^4 s_(k-4)), so that it runs in two
// lanes. A new input is added afterwards by feed(): section k gets (-l)^k times it. All loads and
// stores use the same pairs, so that a load never waits for two pending stores.
struct WarpPowers {
    explicit WarpPowers(double l) noexcept : l1(l), l2(l * l), l4(l * l * l * l) {}
    DoubleBatch l1, l2, l4;
};

inline DoubleBatch straddle(DoubleBatch a, DoubleBatch b) noexcept { // a[1], b[0]
    return xsimd::shuffle(a, b, xsimd::batch_constant<std::uint64_t, SimdArch, 1, 2>{});
}

template <std::size_t Order>
inline void advance(const double* v, double in, double* s, const WarpPowers& l) noexcept {
    DoubleBatch last(in), c1(0.0), d1(0.0), sa(0.0), sb(0.0);
    for (std::size_t k = 0; k < Order; k += 4) {
        const DoubleBatch va = DoubleBatch::load_aligned(v + k), vb = DoubleBatch::load_aligned(v + k + 2);
        const DoubleBatch ca = straddle(last, va) + l.l1 * va, cb = straddle(va, vb) + l.l1 * vb;
        const DoubleBatch da = ca - l.l1 * straddle(c1, ca), db = cb - l.l1 * straddle(ca, cb);
        sa = (da + l.l2 * d1) + l.l4 * sa;
        sb = (db + l.l2 * da) + l.l4 * sb;
        sa.store_aligned(s + k);
        sb.store_aligned(s + k + 2);
        last = vb;
        c1 = cb;
        d1 = db;
    }
}

template <std::size_t Order>
inline void feed(double* v, const double* s, const double* power, double in) noexcept {
    const DoubleBatch x(in);
    for (std::size_t k = 0; k < Order; k += 2)
        (DoubleBatch::load_aligned(s + k) + x * DoubleBatch::load_aligned(power + k)).store_aligned(v + k);
}

} // namespace

// y = gain A(D) / A'(D) x on two chains. A' has a path without delay from y to itself (D has one),
// solved by norm_. Direct form I: the states are plain signal history, so nothing jumps when the
// coefficients move.
void FormantShifter::filter(const float* dry, float* wet, std::size_t n) noexcept {
    alignas(16) std::array<double, kOrder> s;
    const WarpPowers powers(lambda_);
    for (std::size_t i = 0; i < n; ++i) {
        const double x = static_cast<double>(dry[i]);
        advance<kOrder>(x_.section.data(), x_.input, s.data(), powers);
        feed<kOrder>(x_.section.data(), s.data(), power_.data(), x);
        x_.input = x;
        if (!active_) continue;
        const double u = gain_ * (x + dot(num_.data(), x_.section.data(), kOrder));
        advance<kOrder>(y_.section.data(), y_.input, s.data(), powers);
        const double y = (u - dot(den_.data(), s.data(), kOrder)) * norm_;
        feed<kOrder>(y_.section.data(), s.data(), power_.data(), y);
        y_.input = y;
        wet[i] = toFloatRange(y);
    }
}

void FormantShifter::process(float* data, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals; // D-154
    while (n > 0) {
        if (hopPos_ == 0) frame();
        const std::size_t subPos = hopPos_ % sub_;
        if (active_ && subPos == 0) updateFilter(hopPos_ / sub_);
        const std::size_t m = std::min(n, sub_ - subPos);
        for (std::size_t i = 0; i < m; ++i) {
            const float in = std::isfinite(data[i]) ? data[i] : 0.0f;
            data[i] = dry_[dryPos_];
            dry_[dryPos_] = in;
            if (++dryPos_ == latency_) dryPos_ = 0;
            // The analysis hears no DC: it is no formant, and would put a pole next to z = 1.
            const double v = static_cast<double>(in);
            blocker_ += blockerGain_ * (v - blocker_);
            const float heard = static_cast<float>(std::clamp<double>(v - blocker_, -kLoudest, kLoudest));
            input_[inputPos_] = input_[inputPos_ + window_] = heard;
            if (++inputPos_ == window_) inputPos_ = 0;
        }
        if (silent_) std::transform(data, data + m, wet_.data(), [](float v) noexcept { return flushTiny(v); });
        else filter(data, wet_.data(), m);
        for (std::size_t i = 0; i < m; ++i) {
            const float mix = mix_.next();
            if (!active_ || mix == 0.0f) continue;
            float w = wet_[i];
            if (closing_) w = toFloatRange(w + static_cast<float>(hopPos_ + i + 1) / static_cast<float>(hop_) * (data[i] - w));
            data[i] = mix == 1.0f ? w : toFloatRange(data[i] + mix * (w - data[i]));
        }
        hopPos_ += m;
        if (hopPos_ == hop_) hopPos_ = 0;
        data += m;
        n -= m;
    }
}

} // namespace km::dsp
