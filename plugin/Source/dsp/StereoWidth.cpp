#include "dsp/StereoWidth.h"

#include "dsp/StereoWidthKernels.h"
#include "dsp/TruePeak.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace km::dsp {

namespace {

constexpr std::array<double, 5> kAllpassHz{700.0, 1500.0, 3000.0, 6000.0, 11000.0};
constexpr double kAllpassQ = 0.7;

/// Elliptic high-pass, order 6, 0.25 dB ripple, 65 dB stopband that ends at 1 rad/s, per section the pole's
/// frequency, its damping 1 / Q, and (zero / pole)^2. scipy.signal.ellip(6, 0.25, 65, 1, "highpass",
/// analog=True, output="zpk"), frequencies divided by the end of the stopband. The gain puts the ripple
/// around 0 dB.
struct Prototype {
    double freq, damping, notch;
};
constexpr std::array<Prototype, 3> kElliptic{{{1.5314221598973359, 0.13638483328713746, 0.40418320711113287},
                                              {1.8635547400082428, 0.5509016955037165, 0.1625933524405738},
                                              {3.099807405928824, 1.5370617061249936, 0.008806816526199813}}};
constexpr double kEllipticGain = 0.9857119009006161;

constexpr float kMaxInput = 16.0f;       // the engine's own safety limit; keeps a wild sample from staying
constexpr double kInaudible = 1e-9;      // -180 dBFS
constexpr double kQuietSeconds = 0.02;   // half a period at the lowest edge
constexpr double kMarginDb = 0.05;       // for the slope of the gain inside the interpolator's support

/// out[i] = the largest of in[i .. i + width - 1], for i < n. in is lost.
void slidingMax(float* in, float* out, std::size_t n, std::size_t width) noexcept KM_REALTIME {
    std::size_t span = 1;
    for (std::size_t len = n + width - 1; 2 * span <= width; span *= 2) {
        len -= span;
        for (std::size_t i = 0; i < len; ++i) in[i] = in[i] < in[i + span] ? in[i + span] : in[i];
    }
    const std::size_t rest = width - span;
    for (std::size_t i = 0; i < n; ++i) out[i] = in[i] < in[i + rest] ? in[i + rest] : in[i];
}

/// out[i] = the sum of in[i .. i + width - 1], for i < n, added up in the same order for every i. in is lost.
void slidingSum(float* in, float* out, std::size_t n, std::size_t width) noexcept KM_REALTIME {
    for (std::size_t i = 0; i < n; ++i) out[i] = 0.0f;
    std::size_t at = 0, len = n + width - 1;
    for (std::size_t span = 1; span <= width; span *= 2) {
        if ((width & span) != 0) {
            for (std::size_t i = 0; i < n; ++i) out[i] += in[at + i];
            at += span;
        }
        if (2 * span > width) break;
        len -= span;
        for (std::size_t i = 0; i < len; ++i) in[i] += in[i + span];
    }
}

} // namespace

void StereoWidth::prepare(double sampleRate, int lookahead, float ceiling, simd::Path wanted) noexcept {
    fs_ = sampleRate;
    look_ = static_cast<std::size_t>(std::clamp(lookahead, kMinLookahead, kMaxLookahead));
    average_ = look_ - (kSupport - 1);
    hold_ = look_ + 1;
    flushed_ = look_ + hold_ + average_ + kSupport;
    quietNeeded_ = static_cast<std::size_t>(kQuietSeconds * fs_);
    ceiling_ = ceiling * static_cast<float>(std::pow(10.0, -kMarginDb / 20.0));
    path_ = simd::resolve(wanted);
    // Of the three interpolators the largest sum of tap magnitudes, read from an impulse, a little up for rounding.
    reach_ = 1.0f;
    for (int phase = 1; phase < 4; ++phase) {
        std::array<float, 2 * kSupport + 1> in{};
        std::array<float, kSupport + 1> out{};
        in[kSupport] = 1.0f;
        truepeak::steeringPhase(in.data(), out.size(), phase, out.data(), path_);
        float sum = 0.0f;
        for (const float v : out) sum += std::abs(v);
        reach_ = std::max(reach_, 1.0001f * sum);
    }
    for (std::size_t i = 0; i < kAllpasses; ++i) {
        const double w = 2.0 * std::numbers::pi * kAllpassHz[i] / fs_;
        const double alpha = std::sin(w) / (2.0 * kAllpassQ);
        apCoef_[i] = {-2.0 * std::cos(w) / (1.0 + alpha), (1.0 - alpha) / (1.0 + alpha)};
    }
    reset();
}

void StereoWidth::clearFilters() noexcept KM_REALTIME {
    z1_.fill(0.0);
    z2_.fill(0.0);
    hp_ = 0.0;
    ic1_.fill(0.0);
    ic2_.fill(0.0);
    quiet_ = 0;
}

void StereoWidth::clearBuffers() noexcept KM_REALTIME {
    x_.fill(0.0f);
    s_.fill(0.0f);
    need_.fill(0.0f);
    zeroRun_ = flushed_;
    calm_ = flushed_;
}

void StereoWidth::reset() noexcept KM_REALTIME {
    clearFilters();
    clearBuffers();
    settings_ = Settings{};
    now_ = from_ = to_ = next_ = valuesOf(settings_);
    fadePos_ = fadeLen_ = delayLeft_ = nextFade_ = 0;
    pending_ = running_ = false;
    minFactor_ = 1.0f;
}

StereoWidth::Settings StereoWidth::checked(const Settings& s) const noexcept KM_REALTIME {
    Settings c = settings_;
    if (std::isfinite(s.width)) c.width = std::clamp(s.width, 0.0f, 2.0f);
    if (std::isfinite(s.freqHz)) c.freqHz = std::clamp(s.freqHz, 500.0f, 16000.0f);
    if (std::isfinite(s.bypassHz)) c.bypassHz = std::clamp(s.bypassHz, 20.0f, 500.0f);
    return c;
}

StereoWidth::Values StereoWidth::valuesOf(const Settings& s) const noexcept KM_REALTIME {
    const double corner = std::tan(std::numbers::pi * static_cast<double>(s.freqHz) / fs_);
    return {std::max(0.0, 2.0 * (static_cast<double>(s.width) - 1.0)), corner / (1.0 + corner),
            std::tan(std::numbers::pi * static_cast<double>(s.bypassHz) / fs_)};
}

void StereoWidth::setEdge(double edge) noexcept KM_REALTIME {
    for (std::size_t i = 0; i < kSections; ++i) {
        // Band and low of the filter from the input v, d = v - ic2: band = a1 ic1 + a2 d, low = ic2 + a2 ic1 + a3 d.
        // Output v + (notch - 1) low - damping band, states 2 band - ic1 and 2 low - ic2, multiplied out.
        const double g = kElliptic[i].freq * edge, damping = kElliptic[i].damping, notch = kElliptic[i].notch - 1.0;
        const double a1 = 1.0 / (1.0 + g * (g + damping)), a2 = g * a1, a3 = g * a2;
        sec_[i] = {1.0 + notch * a3 - damping * a2, notch * a2 - damping * a1, notch * (1.0 - a3) + damping * a2,
                   2.0 * a1 - 1.0, 2.0 * a2, 2.0 * a3};
    }
}

void StereoWidth::begin(const Settings& s) noexcept KM_REALTIME {
    settings_ = checked(s);
    clearFilters();
    clearBuffers();
    now_ = to_ = valuesOf(settings_);
    setEdge(now_.edge);
    fadePos_ = fadeLen_ = 0;
    pending_ = false;
    running_ = now_.gain > 0.0;
}

void StereoWidth::schedule(const Settings& s, std::size_t delay, std::size_t fade) noexcept KM_REALTIME {
    settings_ = checked(s);
    next_ = valuesOf(settings_);
    if (!running_) {
        pending_ = false;
        if (next_.gain <= 0.0) return;
        // The filters start now, unheard, and have the delay to settle in.
        if (zeroRun_ >= flushed_) clearBuffers();
        clearFilters();
        now_ = {0.0, next_.corner, next_.edge};
        setEdge(now_.edge);
        running_ = true;
    } else if (next_.gain <= 0.0) {
        next_ = {0.0, now_.corner, now_.edge}; // only the level goes
        if (fadeLen_ > 0) next_ = {0.0, to_.corner, to_.edge};
    }
    pending_ = true;
    delayLeft_ = delay;
    nextFade_ = std::max<std::size_t>(fade, 1);
}

void StereoWidth::makeSide(const float* x, float* s, std::size_t k, bool fading) noexcept KM_REALTIME {
    const auto ap = apCoef_; // locals: the outputs could be members for all the compiler knows
    std::array<double, kAllpasses> z1 = z1_, z2 = z2_;
    std::array<double, kSections> ic1 = ic1_, ic2 = ic2_;
    double hp = hp_, gain = now_.gain, corner = now_.corner;
    std::array<Section, kSections> sec = sec_;
    std::size_t quiet = quiet_, zeroRun = zeroRun_;
    for (std::size_t i = 0; i < k; ++i) {
        if (fading) {
            const double t = static_cast<double>(++fadePos_) / static_cast<double>(fadeLen_);
            now_.gain = gain = from_.gain + (to_.gain - from_.gain) * t;
            now_.corner = corner = from_.corner + (to_.corner - from_.corner) * t;
            if (from_.edge != to_.edge) {
                now_.edge = from_.edge + (to_.edge - from_.edge) * t;
                setEdge(now_.edge);
                sec = sec_;
            }
        }
        double v = static_cast<double>(x[i]);
        for (std::size_t a = 0; a < kAllpasses; ++a) {
            const double y = ap[a][1] * v + z1[a];
            z1[a] = ap[a][0] * (v - y) + z2[a];
            z2[a] = v - ap[a][1] * y;
            v = y;
        }

        const double d = (v - hp) * corner;
        const double low = d + hp;
        hp = low + d;
        v -= low;

        for (std::size_t q = 0; q < kSections; ++q) {
            const Section& c = sec[q];
            const double b = ic1[q], l = ic2[q], y = c.outIn * v + (c.outBand * b + c.outLow * l);
            const double d2 = v - l;
            ic1[q] = c.keep * b + c.band * d2;
            ic2[q] = l + c.band * b + c.low * d2;
            v = y;
        }
        v *= kEllipticGain;
        s[i] = static_cast<float>(v * gain);

        if (x[i] != 0.0f) {
            quiet = zeroRun = 0;
            continue;
        }
        quiet = std::abs(v) < kInaudible ? quiet + 1 : 0;
        if (quiet >= quietNeeded_) { // exact zeros from here on, until something comes in
            z1.fill(0.0);
            z2.fill(0.0);
            ic1.fill(0.0);
            ic2.fill(0.0);
            hp = 0.0;
            s[i] = 0.0f;
        }
        zeroRun = s[i] == 0.0f ? zeroRun + 1 : 0;
    }
    quiet_ = std::min(quiet, quietNeeded_);
    zeroRun_ = std::min(zeroRun, flushed_);
    z1_ = z1;
    z2_ = z2;
    ic1_ = ic1;
    ic2_ = ic2;
    hp_ = hp;
}

void StereoWidth::makeSideAvx2(const float* x, float* s, std::size_t k, bool fading) noexcept KM_REALTIME {
    width::Filters f{};
    std::copy_n(ic1_.data(), kSections, f.ic1);
    std::copy_n(ic2_.data(), kSections, f.ic2);
    for (std::size_t a = 0; a < kAllpasses; ++a) {
        f.apBand[a] = apCoef_[a][0];
        f.apEnd[a] = apCoef_[a][1];
        f.z1[a] = z1_[a];
        f.z2[a] = z2_[a];
    }
    f.hp = hp_;
    std::array<double, kChunk> gain, corner, edge, out;
    const bool moving = fading && from_.edge != to_.edge;
    if (fading) {
        const double len = static_cast<double>(fadeLen_), done = static_cast<double>(fadePos_);
        for (std::size_t i = 0; i < k; ++i) {
            const double t = (done + static_cast<double>(static_cast<int>(i + 1))) / len; // whole numbers: exact
            gain[i] = from_.gain + (to_.gain - from_.gain) * t;
            corner[i] = from_.corner + (to_.corner - from_.corner) * t;
            edge[i] = from_.edge + (to_.edge - from_.edge) * t;
        }
        fadePos_ += k;
        now_.gain = gain[k - 1];
        now_.corner = corner[k - 1];
        if (moving) {
            now_.edge = edge[k - 1];
            for (std::size_t q = 0; q < kSections; ++q) {
                f.freq[q] = kElliptic[q].freq;
                f.damping[q] = kElliptic[q].damping;
                f.notch[q] = kElliptic[q].notch - 1.0;
            }
        }
    } else {
        std::fill_n(gain.begin(), k, now_.gain);
        std::fill_n(corner.begin(), k, now_.corner);
    }
    if (!moving)
        for (std::size_t q = 0; q < kSections; ++q) {
            const Section& c = sec_[q];
            f.coef[0][q] = c.outIn;
            f.coef[1][q] = c.outBand;
            f.coef[2][q] = c.outLow;
            f.coef[3][q] = c.keep;
            f.coef[4][q] = c.band;
            f.coef[5][q] = c.low;
        }
    width::filtersAvx2(f, x, corner.data(), moving ? edge.data() : nullptr, out.data(), k);
    if (moving) setEdge(now_.edge);

    for (std::size_t i = 0; i < k; ++i) out[i] *= kEllipticGain;
    for (std::size_t i = 0; i < k; ++i) s[i] = static_cast<float>(out[i] * gain[i]);
    // Both counts are over the newest samples in a row, so they are read from the end.
    std::size_t quiet = 0, zeroRun = 0;
    while (quiet < k && x[k - 1 - quiet] == 0.0f && std::abs(out[k - 1 - quiet]) < kInaudible) ++quiet;
    while (zeroRun < k && x[k - 1 - zeroRun] == 0.0f && s[k - 1 - zeroRun] == 0.0f) ++zeroRun;
    quiet_ = quiet < k ? quiet : quiet_ + k;
    zeroRun_ = zeroRun < k ? zeroRun : std::min(zeroRun_ + k, flushed_);
    for (std::size_t a = 0; a < kAllpasses; ++a) {
        z1_[a] = f.z1[a];
        z2_[a] = f.z2[a];
    }
    hp_ = f.hp;
    std::copy_n(f.ic1, kSections, ic1_.data());
    std::copy_n(f.ic2, kSections, ic2_.data());
}

bool StereoWidth::sideFactor(std::size_t k) noexcept KM_REALTIME {
    // Point i of the chunk lies between the inputs 10 and 9 samples back; mid and side are read together,
    // |mid| + |side| is the larger of |left| and |right| there.
    const std::size_t past = hold_ + average_ - 2;
    float* need = need_.data() + past;
    const float* const x = x_.data();
    const float* const s = s_.data() + look_ - kSupport;
    for (std::size_t i = 0; i < k; ++i) need[i] = 0.0f;
    // Where no point between the samples can pass the ceiling there is nothing to look for.
    std::array<float, 4> mids{}, sides{};
    for (std::size_t i = 0; i < k + kSupport; i += 4)
        for (std::size_t l = 0; l < 4; ++l) {
            const std::size_t at = std::min(i + l, k + kSupport - 1);
            const float m = std::abs(x[at]), d = std::abs(s[at]);
            mids[l] = mids[l] < m ? m : mids[l];
            sides[l] = sides[l] < d ? d : sides[l];
        }
    const float most = reach_ * (std::max({mids[0], mids[1], mids[2], mids[3]}) + std::max({sides[0], sides[1], sides[2], sides[3]}));
    for (int phase = 0; phase < 4 && most > ceiling_; ++phase) {
        const float* m = x + 10;
        const float* d = s + 10;
        if (phase > 0) {
            truepeak::steeringPhase(x, k, phase, mids_.data(), path_);
            truepeak::steeringPhase(s, k, phase, sides_.data(), path_);
            m = mids_.data();
            d = sides_.data();
        }
        const float top = ceiling_;
        for (std::size_t i = 0; i < k; ++i) {
            const float side = std::abs(d[i]);
            float over = std::abs(m[i]) + side - top;
            over = over > 0.0f ? over : 0.0f;
            float part = over / (side + 1e-30f);
            part = part < 1.0f ? part : 1.0f;
            need[i] = need[i] < part ? part : need[i];
        }
    }
    int any = 0;
    for (std::size_t i = 0; i < k; ++i) any |= need[i] > 0.0f ? 1 : 0;
    if (any == 0 && calm_ >= past) return false;
    std::size_t calm = 0;
    while (calm < k && need[k - 1 - calm] == 0.0f) ++calm;
    calm_ = calm < k ? calm : std::min(calm_ + k, flushed_);

    std::copy_n(need_.data(), past + k, work_.data());
    slidingMax(work_.data(), held_.data(), k + average_ - 1, hold_);
    slidingSum(held_.data(), factor_.data(), k, average_);
    const float inv = 1.0f / static_cast<float>(average_);
    std::array<float, 4> least{1.0f, 1.0f, 1.0f, 1.0f};
    for (std::size_t i = 0; i < k; ++i) {
        const float f = 1.0f - factor_[i] * inv;
        factor_[i] = f > 0.0f ? f : 0.0f;
    }
    std::fill(factor_.begin() + static_cast<std::ptrdiff_t>(k), factor_.end(), 1.0f);
    for (std::size_t i = 0; i < kChunk; i += 4)
        for (std::size_t l = 0; l < 4; ++l) least[l] = factor_[i + l] < least[l] ? factor_[i + l] : least[l];
    for (const float f : least) minFactor_ = std::min(minFactor_, f);
    return true;
}

void StereoWidth::processChunk(const float* early, const float* mid, float* left, float* right,
                               std::size_t k) noexcept KM_REALTIME {
    float* const x = x_.data() + kSupport;
    float* const s = s_.data() + look_;
    for (std::size_t i = 0; i < k; ++i) {
        const float v = early[i];
        const float low = v > -kMaxInput ? v : -kMaxInput, limited = low < kMaxInput ? low : kMaxInput;
        x[i] = v - v == 0.0f ? limited : 0.0f; // NaN and infinity count as 0
    }

    for (std::size_t pos = 0; pos < k;) {
        if (pending_ && delayLeft_ == 0) {
            pending_ = false;
            from_ = now_;
            to_ = next_;
            fadePos_ = 0;
            fadeLen_ = nextFade_;
        }
        std::size_t m = k - pos;
        if (pending_) m = std::min(m, delayLeft_);
        const bool fading = fadeLen_ > 0;
        if (fading) m = std::min(m, fadeLen_ - fadePos_);
        if (running_) {
            const bool rests = quiet_ + m >= quietNeeded_; // the filters may be emptied inside
            if (path_ == simd::Path::Avx2 && m >= width::kMinRun && !rests) makeSideAvx2(x + pos, s + pos, m, fading);
            else makeSide(x + pos, s + pos, m, fading);
        } else {
            std::fill_n(s + pos, m, 0.0f);
            zeroRun_ = std::min(zeroRun_ + m, flushed_);
        }
        if (pending_) delayLeft_ -= m;
        if (fading && fadePos_ == fadeLen_) {
            fadeLen_ = 0;
            now_ = to_;
            setEdge(now_.edge);
            if (now_.gain <= 0.0 && !pending_) {
                running_ = false;
                zeroRun_ = 0;
            }
        }
        pos += m;
    }

    const bool reduced = sideFactor(k);
    for (std::size_t i = 0; i < k; ++i) {
        const float side = reduced ? s_[i] * factor_[i] : s_[i];
        const float m = mid[i];
        left[i] = m + side;
        right[i] = m - side;
    }
    std::copy_n(x_.data() + k, kSupport, x_.data());
    std::copy_n(s_.data() + k, look_, s_.data());
    std::copy_n(need_.data() + k, hold_ + average_ - 2, need_.data());
}

void StereoWidth::process(const float* early, const float* mid, float* left, float* right,
                          std::size_t n) noexcept KM_REALTIME {
    for (std::size_t pos = 0; pos < n;) {
        const std::size_t k = std::min(n - pos, kChunk);
        const float* const e = early + pos;
        if (isSilent() && (!running_ || std::all_of(e, e + k, [](float v) { return v == 0.0f; }))) {
            std::copy_n(mid + pos, k, right + pos);
            if (left != mid) std::copy_n(mid + pos, k, left + pos);
        } else {
            processChunk(e, mid + pos, left + pos, right + pos, k);
        }
        pos += k;
    }
}

#if !KM_SIMD_AVX2_DISPATCH
// Never called (simd::resolve() does not give Avx2); defined so the call links.
void width::filtersAvx2(Filters&, const float*, const double*, const double*, double*, std::size_t) noexcept KM_REALTIME {}
bool width::avx2UnitHasAvx2() noexcept { return false; }
#endif

} // namespace km::dsp
