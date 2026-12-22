#pragma once
// WindowedDc: the DC of a rendered kick after its first 100 ms as the P1-ENG-008 contract measures
// it (D-260: the Blackman-Harris weighted mean of x[round(0.1 sr), n)), and the smallest change that
// removes it (D-265). Used by: ReferenceRenderer (every style), after the true-peak limiter. Offline
// only: it reads the whole kick.
//
// The correction subtracts c s(i), s = the same Blackman-Harris window times the voice's end fade
// shape (1 until the last fadeSamples, 0 from n - 1 on), with c chosen so the weighted mean becomes
// 0. Among all corrections that zero the reading it is close to the one of least energy (that one is
// the window itself; the fade only keeps the last sample). Its spectrum is the window's main lobe,
// 4 / T Hz wide with sidelobes 92 dB down, so it removes no fundamental: a 44 Hz tail is untouched,
// unlike a low-pass of the kick whose skirt reads the fundamental. The first 100 ms are untouched.
// Window values come from a rotating phasor (+ and x only after one cos and sin of the step), so a
// render does not pay three cosines per sample per reading.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace km::dsp {

struct WindowedDc {
    static constexpr double kStartSeconds = 0.1; ///< D-260: DC is read from 100 ms on
    static constexpr std::size_t kMinSamples = 8; ///< a shorter window reads 0 (no "after 100 ms")

    static std::size_t startIndex(double sr) noexcept {
        return static_cast<std::size_t>(std::llround(kStartSeconds * sr));
    }

    /// Signed Blackman-Harris weighted mean of x[startIndex(sr), n); 0 when that is under 8 samples.
    /// Non-finite samples count as 0.
    static double read(const float* x, std::size_t n, double sr) noexcept {
        const std::size_t a = startIndex(sr);
        if (n < a + kMinSamples) return 0.0;
        double sw = 0.0, swx = 0.0;
        forEachWeight(n - a, [&](std::size_t k, double w) {
            const double v = static_cast<double>(x[a + k]);
            sw += w;
            swx += w * (std::isfinite(v) ? v : 0.0);
        });
        return sw > 0.0 ? swx / sw : 0.0;
    }

    /// Subtracts c s(i) from x[startIndex(sr), n) so that read() gives `dc` less (0 for dc = read()).
    /// fadeSamples: the voice's end fade; s is 0 from n - 1 on, so the last sample keeps its value.
    static void remove(float* x, std::size_t n, double sr, double fadeSamples, double dc) noexcept {
        const std::size_t a = startIndex(sr);
        if (n < a + kMinSamples || dc == 0.0) return;
        const double fade = std::max(1.0, fadeSamples);
        auto shapeAt = [&](std::size_t k, double w) {
            const double remaining = static_cast<double>(n) - 1.0 - static_cast<double>(a + k);
            return w * std::clamp(remaining / fade, 0.0, 1.0);
        };
        double sw = 0.0, sws = 0.0;
        forEachWeight(n - a, [&](std::size_t k, double w) {
            sw += w;
            sws += w * shapeAt(k, w);
        });
        if (!(sws > 0.0)) return;
        const double c = dc * sw / sws;
        forEachWeight(n - a, [&](std::size_t k, double w) {
            const double s = shapeAt(k, w);
            if (s != 0.0) x[a + k] = static_cast<float>(static_cast<double>(x[a + k]) - c * s);
        });
    }

private:
    /// Calls fn(k, w(k)) for the 4-term Blackman-Harris window of length m (m >= 2).
    template <class Fn>
    static void forEachWeight(std::size_t m, Fn&& fn) noexcept {
        constexpr double a0 = 0.35875, a1 = 0.48829, a2 = 0.14128, a3 = 0.01168;
        const double step = 2.0 * std::numbers::pi / static_cast<double>(m - 1);
        const double cd = std::cos(step), sd = std::sin(step);
        double c1 = 1.0, s1 = 0.0; // cos and sin of k step
        for (std::size_t k = 0; k < m; ++k) {
            const double c2 = 2.0 * c1 * c1 - 1.0;
            const double c3 = c1 * (2.0 * c2 - 1.0); // cos 3t = cos t (2 cos 2t - 1)
            fn(k, a0 - a1 * c1 + a2 * c2 - a3 * c3);
            const double nc = c1 * cd - s1 * sd;
            s1 = s1 * cd + c1 * sd;
            c1 = nc;
        }
    }
};

} // namespace km::dsp
