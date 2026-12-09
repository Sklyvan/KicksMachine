#include "dsp/Wavetable.h"

// Table building (DECISIONS D-200). Runs off the audio thread: it allocates freely. Every level of
// every frame is one inverse FFT of the frame's harmonics, each pre-divided by the degree-7
// B-spline response so that WavetableOscillator's 8-tap spline read reproduces it exactly.

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace km::dsp {

namespace {

using Complex = std::complex<double>;

constexpr bool isPowerOfTwo(std::size_t n) noexcept { return n != 0 && (n & (n - 1)) == 0; }

constexpr std::size_t levelLength(int harmonics) noexcept {
    if (harmonics <= 0) return 0;
    std::size_t len = 32;
    while (len < 4 * static_cast<std::size_t>(harmonics)) len *= 2;
    return len;
}

/// Iterative radix-2 FFT in double precision for every power-of-two size up to maxSize. The
/// twiddles e^{-2 pi i k / maxSize} are computed once, directly (no recurrence), so long
/// transforms keep full precision.
class Fft {
public:
    explicit Fft(std::size_t maxSize) : maxSize_(maxSize), twiddle_(maxSize / 2) {
        for (std::size_t k = 0; k < twiddle_.size(); ++k) {
            const double ang = -2.0 * std::numbers::pi * static_cast<double>(k) / static_cast<double>(maxSize);
            twiddle_[k] = Complex(std::cos(ang), std::sin(ang));
        }
    }

    /// In place. inverse = false: X[k] = sum x[n] e^{-2 pi i k n / N}; inverse = true: the same
    /// with e^{+...} and no 1/N factor. a.size() must be a power of two <= maxSize.
    void transform(std::vector<Complex>& a, bool inverse) const {
        const std::size_t n = a.size();
        for (std::size_t i = 1, j = 0; i < n; ++i) {
            std::size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap(a[i], a[j]);
        }
        for (std::size_t len = 2; len <= n; len <<= 1) {
            const std::size_t half = len / 2;
            const std::size_t step = maxSize_ / len;
            for (std::size_t i = 0; i < n; i += len) {
                for (std::size_t k = 0; k < half; ++k) {
                    const Complex w = inverse ? std::conj(twiddle_[k * step]) : twiddle_[k * step];
                    const Complex u = a[i + k];
                    const Complex v = a[i + k + half] * w;
                    a[i + k] = u + v;
                    a[i + k + half] = u - v;
                }
            }
        }
    }

private:
    std::size_t maxSize_;
    std::vector<Complex> twiddle_;
};

/// Degree-7 B-spline response at normalised frequency x (cycles per coefficient): sinc^8(x).
double splineResponse(double x) noexcept {
    if (x == 0.0) return 1.0;
    const double px = std::numbers::pi * x;
    const double s = std::sin(px) / px;
    const double s2 = s * s;
    const double s4 = s2 * s2;
    return s4 * s4;
}

bool allFinite(std::span<const double> v) noexcept {
    return std::all_of(v.begin(), v.end(), [](double x) { return std::isfinite(x); });
}

} // namespace

void Wavetable::clear() noexcept {
    data_ = {}; // releases the storage
    levels_ = {};
    frameCount_ = 0;
}

bool Wavetable::buildFromHarmonics(std::span<const double> sinAmp, std::span<const double> cosAmp,
                                   std::size_t frameCount) {
    clear();
    if (frameCount == 0 || frameCount > kMaxFrames) return false;
    if (sinAmp.size() != cosAmp.size() || sinAmp.empty() || sinAmp.size() % frameCount != 0) return false;
    if (!allFinite(sinAmp) || !allFinite(cosAmp)) return false;
    const std::size_t perFrame = sinAmp.size() / frameCount;
    const std::size_t used = std::min(perFrame, kMaxHarmonics);

    // Layout: level-major, then frame; each frame of a level holds its L coefficients with
    // kGuardBefore wrapped values in front and kGuardAfter behind (stride L + guards).
    std::array<Level, kLevelCount> levels{};
    std::size_t total = 0;
    for (std::size_t j = 0; j < kLevelCount; ++j) {
        Level& l = levels[j];
        l.harmonics = kLevelHarmonics[j];
        l.length = levelLength(l.harmonics);
        l.stride = l.length == 0 ? 0 : l.length + kGuardBefore + kGuardAfter;
        l.offset = total;
        total += l.stride * frameCount;
    }
    std::vector<float> data(total);

    // Two frames per complex transform: the coefficients are real, so frame a goes in the real
    // part and frame b in the imaginary part of one inverse FFT.
    const Fft fft(levels[0].length);
    std::vector<Complex> buf;
    for (std::size_t j = 0; j < kLevelCount; ++j) {
        const Level& l = levels[j];
        if (l.length == 0) continue;
        const std::size_t len = l.length;
        const std::size_t kTop = std::min(used, static_cast<std::size_t>(l.harmonics));
        buf.assign(len, Complex{});
        for (std::size_t f0 = 0; f0 < frameCount; f0 += 2) {
            std::fill(buf.begin(), buf.end(), Complex{});
            for (std::size_t pair = 0; pair < 2 && f0 + pair < frameCount; ++pair) {
                const std::size_t f = f0 + pair;
                const Complex unit = pair == 0 ? Complex(1.0, 0.0) : Complex(0.0, 1.0);
                for (std::size_t k = 1; k <= kTop; ++k) {
                    const double a = sinAmp[f * perFrame + k - 1];
                    const double b = cosAmp[f * perFrame + k - 1];
                    const double g = 0.5 / splineResponse(static_cast<double>(k) / static_cast<double>(len));
                    // b cos + a sin = C e^{i phi} + conj(C) e^{-i phi} with C = (b - i a) / 2.
                    const Complex c(b * g, -a * g);
                    buf[k] += unit * c;
                    buf[len - k] += unit * std::conj(c);
                }
            }
            fft.transform(buf, true);
            for (std::size_t pair = 0; pair < 2 && f0 + pair < frameCount; ++pair) {
                float* dst = data.data() + l.offset + (f0 + pair) * l.stride;
                for (std::size_t m = 0; m < l.stride; ++m) {
                    const std::size_t n = (m + len - kGuardBefore) & (len - 1);
                    dst[m] = static_cast<float>(pair == 0 ? buf[n].real() : buf[n].imag());
                }
            }
        }
    }

    data_ = std::move(data);
    levels_ = levels;
    frameCount_ = frameCount;
    return true;
}

bool Wavetable::buildFromFrames(std::span<const float> samples, std::size_t frameLength) {
    clear();
    if (!isPowerOfTwo(frameLength) || frameLength < kMinFrameLength || frameLength > kMaxFrameLength) return false;
    if (samples.empty() || samples.size() % frameLength != 0) return false;
    const std::size_t frames = samples.size() / frameLength;
    if (frames > kMaxFrames) return false;
    if (!std::all_of(samples.begin(), samples.end(), [](float x) { return std::isfinite(x); })) return false;

    // Harmonics 1 .. N/2 - 1 (DC and the Nyquist bin are dropped), at most kMaxHarmonics.
    const std::size_t harmonics = std::min(frameLength / 2 - 1, kMaxHarmonics);
    std::vector<double> sinAmp(frames * harmonics), cosAmp(frames * harmonics);
    std::vector<Complex> buf(frameLength);
    const Fft fft(frameLength);
    const double scale = 2.0 / static_cast<double>(frameLength);
    for (std::size_t f = 0; f < frames; ++f) {
        for (std::size_t i = 0; i < frameLength; ++i) buf[i] = Complex(samples[f * frameLength + i], 0.0);
        fft.transform(buf, false);
        // X[k] = (N / 2) (b - i a) for b cos + a sin.
        for (std::size_t k = 1; k <= harmonics; ++k) {
            cosAmp[f * harmonics + k - 1] = scale * buf[k].real();
            sinAmp[f * harmonics + k - 1] = -scale * buf[k].imag();
        }
    }
    return buildFromHarmonics(sinAmp, cosAmp, frames);
}

} // namespace km::dsp
