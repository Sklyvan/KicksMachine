#pragma once
// MovingBell: one EQ bell whose frequency and gain move per sample (P4-ENG-003, D-696). All seven types of
// StaticEq, with the response of rbjCoefs() at every moment, ranges clamped as there.
// Used by: automation lanes on eqNN.freq and eqNN.gain (the krach knock, sweeps, notches that travel).
//
// A trapezoidal state-variable filter whose states are its band signal v1, its low-pass signal v2 and the last input,
// g = tan(pi f / fs), damping k > 0. Every step takes the g and k of its moment for both ends of the trapezoid. Without
// input it is then the Cayley transform of a dissipative matrix, so v1^2 + v2^2 cannot grow however fast g and k move, which
// a biquad with moving coefficients does not promise. When the damping of a peak rises, v1 shrinks in proportion,
// which keeps the band signal k v1 the output is made of. The usual form, with the integrators' own states, gets up
// to 63 times louder than the still filter when the frequency falls from near the top; for the same ways this one gets
// to 6 (peakGrowth()).
//
// Frequency and gain come once per base-rate sample. At a higher rate g, k and the output mix are joined by lines, so
// sample `factor` after a value is the first that has it in full.
// Real-time safe, no heap. Output is the same bits for every block split.

#include "dsp/FastMath.h"
#include "dsp/RbjBiquad.h"
#include "dsp/Realtime.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace km::dsp {

class MovingBell {
public:
    static constexpr std::size_t kMaxBlock = 32; ///< base-rate samples per process()
    static constexpr double kFlushLevel = 1e-20; ///< as StaticEq: a tail ends at exact zero

    /// Before a note: the rate the filter runs at, its type and Q. Clears the states.
    void start(double rate, RbjType type, double q) noexcept KM_REALTIME {
        rate_ = rate;
        type_ = type;
        damping_ = 1.0 / std::clamp(q, 0.1, 40.0);
        begun_ = false;
        reset();
    }
    void reset() noexcept KM_REALTIME { v1_ = v2_ = x_ = 0.0; }
    [[nodiscard]] bool atRest() const noexcept KM_REALTIME { return v1_ == 0.0 && v2_ == 0.0 && x_ == 0.0; }

    /// The most the peak bound of a bell can grow because it moves, over the largest one at the ends of its way, for any
    /// input: `octaves` and `db` are how far it moves, `lanes` (at least 1) how many lanes of five points move it. Every
    /// jump adds to it near the top of the band; the worst way jumps back and forth on every sample. An envelope
    /// over a search, all types and Q, 44.1 and 48 kHz, no proof (docs/contracts/P4-ENG-003-effect-lanes.md).
    static double peakGrowth(RbjType type, double octaves, double db, std::uint32_t lanes) noexcept KM_REALTIME {
        const double gain = type == RbjType::Peak ? std::min(5.2, std::pow(10.0, db / 30.0)) : 1.0 + 0.01 * db;
        return 1.3 * std::sqrt(static_cast<double>(lanes)) * (1.3 + 0.2 * octaves) * gain;
    }

    /// n (at most kMaxBlock) base-rate values, n x factor samples in place.
    void process(float* x, const float* log2Hz, const float* gainDb, std::size_t n, std::size_t factor) noexcept KM_REALTIME {
        const bool still = holds(log2Hz, gainDb, n);
        std::array<Coefs, kMaxBlock> to;
        if (!still) coefficients(log2Hz, gainDb, n, to.data());
        if (!begun_) {
            last_ = to[0];
            k_ = last_.k;
        }
        begun_ = true;
        double v1 = v1_, v2 = v2_, before = x_;
        const auto tick = [&](float& sample, const Coefs& c, const Step& s) noexcept {
            const double in = static_cast<double>(sample), both = before + in;
            const double band = s.b * both + (s.a * v1 - s.b2 * v2), low = s.e * both + (s.d * v1 + s.c * v2);
            v1 = band;
            v2 = low;
            before = in;
            if (std::abs(v1) < kFlushLevel && std::abs(v2) < kFlushLevel && in == 0.0) [[unlikely]] v1 = v2 = 0.0;
            sample = static_cast<float>(c.m0 * in + c.m1 * v1 + c.m2 * v2);
        };
        if (still) {
            tick(x[0], last_, Step(last_, k_)); // the last step of a movement may end here
            k_ = last_.k;
            const Step s(last_, k_);
            for (std::size_t i = 1; i < n * factor; ++i) tick(x[i], last_, s);
        } else if (factor == 1) {
            for (std::size_t i = 0; i < n; ++i) {
                tick(x[i], to[i], Step(to[i], k_));
                k_ = to[i].k;
            }
        } else {
            const double inv = 1.0 / static_cast<double>(factor);
            for (std::size_t i = 0; i < n; ++i) {
                const Coefs step = (to[i] - last_) * inv;
                for (std::size_t j = 0; j < factor; ++j) {
                    const Coefs c = last_ + step * static_cast<double>(j);
                    tick(x[i * factor + j], c, Step(c, k_));
                    k_ = c.k;
                }
                last_ = to[i];
            }
        }
        if (!still) last_ = to[n - 1];
        v1_ = v1;
        v2_ = v2;
        x_ = before;
        lastHz_ = log2Hz[n - 1];
        lastDb_ = gainDb[n - 1];
    }

    /// The filter is at rest and gets nothing but zeros: only the values go on.
    void skip(const float* log2Hz, const float* gainDb, std::size_t n) noexcept KM_REALTIME {
        if (holds(log2Hz, gainDb, n)) return;
        coefficients(log2Hz + n - 1, gainDb + n - 1, 1, &last_);
        begun_ = true;
        lastHz_ = log2Hz[n - 1];
        lastDb_ = gainDb[n - 1];
    }

private:
    /// g, the damping k, and the output m0 x + m1 v1 + m2 v2.
    struct Coefs {
        double g = 0.0, k = 0.0, m0 = 0.0, m1 = 0.0, m2 = 0.0;
        friend Coefs operator+(const Coefs& a, const Coefs& b) noexcept { return {a.g + b.g, a.k + b.k, a.m0 + b.m0, a.m1 + b.m1, a.m2 + b.m2}; }
        friend Coefs operator-(const Coefs& a, const Coefs& b) noexcept { return {a.g - b.g, a.k - b.k, a.m0 - b.m0, a.m1 - b.m1, a.m2 - b.m2}; }
        friend Coefs operator*(const Coefs& a, double x) noexcept { return {a.g * x, a.k * x, a.m0 * x, a.m1 * x, a.m2 * x}; }
    };

    /// One step of the filter written out, for a short chain from sample to sample: with u the last input plus this one,
    /// v1' = a v1 + b (u - 2 v2) and v2' = v2 + g (v1 + v1'). `before`: the damping of the last sample. A v1 that
    /// has to shrink does so in a and d.
    struct Step {
        double a, b, b2, c, d, e;
        Step(const Coefs& to, double before) noexcept {
            const double a1 = 1.0 / (1.0 + to.g * (to.g + to.k));
            const double shrink = to.k > before ? before / to.k : 1.0; // only a peak whose gain moves
            a = a1 * (1.0 - to.g * (to.g + to.k));
            b = a1 * to.g;
            b2 = 2.0 * b;
            c = 1.0 - to.g * b2;
            d = to.g * (1.0 + a) * shrink;
            a *= shrink;
            e = to.g * b;
        }
    };

    /// All values are the last ones: the coefficients stay.
    [[nodiscard]] bool holds(const float* log2Hz, const float* gainDb, std::size_t n) const noexcept KM_REALTIME {
        if (!begun_) return false;
        bool same = true;
        for (std::size_t i = 0; i < n; ++i) same = same && log2Hz[i] == lastHz_ && gainDb[i] == lastDb_;
        return same;
    }

    void coefficients(const float* log2Hz, const float* gainDb, std::size_t n, Coefs* out) const noexcept KM_REALTIME {
        constexpr float kLog2PerDb = 0.0830482023721841f; // A = 10^(dB / 40)
        std::array<float, kMaxBlock> hz, a{}, rootA;
        fastmath::exp2(log2Hz, hz.data(), n);
        const bool shelf = type_ == RbjType::LowShelf || type_ == RbjType::HighShelf;
        if (shelf || type_ == RbjType::Peak) {
            for (std::size_t i = 0; i < n; ++i) a[i] = std::clamp(gainDb[i], -36.0f, 36.0f) * kLog2PerDb;
            for (std::size_t i = 0; i < n; ++i) rootA[i] = 0.5f * a[i];
            fastmath::exp2(a.data(), a.data(), n);
            if (shelf) fastmath::exp2(rootA.data(), rootA.data(), n);
        }
        const double most = 0.49 * rate_, half = 0.5 * std::numbers::pi / rate_;
        for (std::size_t i = 0; i < n; ++i) {
            // tan(2u) from the [5/4] Pade approximant of tan(u), u under 0.77: within 1e-8.
            const double u = std::clamp(static_cast<double>(hz[i]), 10.0, most) * half, uu = u * u;
            const double p = u * (945.0 + uu * (uu - 105.0)), q = 945.0 + uu * (15.0 * uu - 420.0);
            Coefs& c = out[i];
            c = {2.0 * p * q / (q * q - p * p), damping_, 0.0, 0.0, 0.0};
            const double A = static_cast<double>(a[i]);
            switch (type_) {
            case RbjType::Peak:
                c.k = damping_ / A;
                c.m0 = 1.0;
                c.m1 = c.k * (A * A - 1.0);
                break;
            case RbjType::LowShelf:
                c.g /= static_cast<double>(rootA[i]);
                c.m0 = 1.0;
                c.m1 = damping_ * (A - 1.0);
                c.m2 = A * A - 1.0;
                break;
            case RbjType::HighShelf:
                c.g *= static_cast<double>(rootA[i]);
                c.m0 = A * A;
                c.m1 = damping_ * (1.0 - A) * A;
                c.m2 = 1.0 - A * A;
                break;
            case RbjType::LowCut:
                c.m0 = 1.0;
                c.m1 = -damping_;
                c.m2 = -1.0;
                break;
            case RbjType::HighCut: c.m2 = 1.0; break;
            case RbjType::Notch:
                c.m0 = 1.0;
                c.m1 = -damping_;
                break;
            case RbjType::BandPass: c.m1 = damping_; break;
            }
        }
    }

    double rate_ = 48000.0, damping_ = 1.0;
    RbjType type_ = RbjType::Peak;
    bool begun_ = false; ///< last_ holds the coefficients of lastHz_ and lastDb_
    float lastHz_ = 0.0f, lastDb_ = 0.0f;
    Coefs last_{};
    double k_ = 1.0; ///< damping of the last sample
    double v1_ = 0.0, v2_ = 0.0, x_ = 0.0;
};

} // namespace km::dsp
