#pragma once
// Sub-15 Hz level meter of P4-ENG-001 (row 5): zero-phase low-pass (a fourth-order Butterworth run
// forward and backward, in double, with half a second of zeros after the buffer so the ringing of the
// forward pass is part of the backward one), then the RMS from `fromSeconds` to the end. Fourth order
// because the kick's own fundamental may not leak in: at 43.65 Hz it is 74 dB down (a second-order
// pair passes 1.4 percent of it, which reads 0.03 on a fundamental the phaser has lifted to 3).
// Tests only (allocates). Independent of dsp::ZeroPhaseSubsonic.

#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

namespace km::test {

inline constexpr double kSubsonicMeterHz = 15.0;

/// The content of x below the cutoff, zero phase, same length as x.
inline std::vector<double> subsonicPart(std::span<const float> x, double sr, double cutoffHz = kSubsonicMeterHz) {
    std::vector<double> y(x.begin(), x.end());
    y.resize(x.size() + static_cast<std::size_t>(0.5 * sr), 0.0);
    const double k = std::tan(std::numbers::pi * cutoffHz / sr);
    for (const double damping : {2.0 * std::cos(std::numbers::pi / 8.0), 2.0 * std::cos(3.0 * std::numbers::pi / 8.0)}) {
        const double norm = 1.0 / (1.0 + damping * k + k * k);
        const double b0 = k * k * norm, b1 = 2.0 * b0, b2 = b0;
        const double a1 = 2.0 * (k * k - 1.0) * norm, a2 = (1.0 - damping * k + k * k) * norm;
        auto pass = [&](auto it, const auto end) {
            double z1 = 0.0, z2 = 0.0;
            for (; it != end; ++it) {
                const double in = *it, out = b0 * in + z1;
                z1 = b1 * in - a1 * out + z2;
                z2 = b2 * in - a2 * out;
                *it = out;
            }
        };
        pass(y.begin(), y.end());
        pass(y.rbegin(), y.rend());
    }
    y.resize(x.size());
    return y;
}

inline double subsonicRms(std::span<const float> x, double sr, double fromSeconds = 0.1, double cutoffHz = kSubsonicMeterHz) {
    const auto from = static_cast<std::size_t>(std::llround(fromSeconds * sr));
    if (x.size() <= from) return 0.0;
    const std::vector<double> y = subsonicPart(x, sr, cutoffHz);
    double sum = 0.0;
    for (std::size_t i = from; i < x.size(); ++i) sum += y[i] * y[i];
    return std::sqrt(sum / static_cast<double>(x.size() - from));
}

} // namespace km::test
