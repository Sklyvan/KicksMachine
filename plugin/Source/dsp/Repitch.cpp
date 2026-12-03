#include "dsp/Repitch.h"

#include <numbers>

namespace km::dsp {

namespace {

/// Zeroth-order modified Bessel function of the first kind (series; converges fast for x < 30).
double besselI0(double x) noexcept {
    double sum = 1.0, term = 1.0;
    const double q = 0.25 * x * x;
    for (int k = 1; k < 64; ++k) {
        term *= q / (static_cast<double>(k) * static_cast<double>(k));
        sum += term;
        if (term < sum * 1e-17) break;
    }
    return sum;
}

} // namespace

SincKernel::SincKernel(int taps, int phases, double beta, double cutoff)
    : taps_(taps), phases_(phases), beta_(beta), cutoff_(cutoff) {
    const int half = taps / 2;
    const std::size_t n = static_cast<std::size_t>(half) * static_cast<std::size_t>(phases) + 1;
    table_.assign(n + 1, 0.0f); // last entry: zero guard for interpolation at the edge
    const double i0Beta = besselI0(beta);
    for (std::size_t j = 0; j < n; ++j) {
        const double t = static_cast<double>(j) / static_cast<double>(phases);
        const double u = t / static_cast<double>(half);
        const double window = u < 1.0 ? besselI0(beta * std::sqrt(1.0 - u * u)) / i0Beta : 0.0;
        const double x = std::numbers::pi * cutoff * t;
        const double sinc = t == 0.0 ? 1.0 : std::sin(x) / x;
        table_[j] = static_cast<float>(cutoff * sinc * window);
    }
    // Polyphase bank: branch p, tap k holds K(k - half + 1 - p / phases), read from the grid above.
    bank_.assign(static_cast<std::size_t>(phases + 1) * static_cast<std::size_t>(taps), 0.0f);
    for (int p = 0; p <= phases; ++p)
        for (int k = 0; k < taps; ++k) {
            const int grid = (k - half + 1) * phases - p; // offset in table steps, |grid| <= half * phases
            bank_[static_cast<std::size_t>(p) * static_cast<std::size_t>(taps) + static_cast<std::size_t>(k)] =
                table_[static_cast<std::size_t>(grid < 0 ? -grid : grid)];
        }
    // Branch differences (branch p + 1 minus branch p, in float), so the interpolated tap is
    // b + g * d with the same rounding as b0 + g * (b1 - b0).
    delta_.assign(static_cast<std::size_t>(phases) * static_cast<std::size_t>(taps), 0.0f);
    for (std::size_t i = 0; i < delta_.size(); ++i) delta_[i] = bank_[i + static_cast<std::size_t>(taps)] - bank_[i];
}

const SincKernel& SincKernel::live() {
    static const SincKernel k(32, 256, 8.5, 0.825);
    return k;
}

const SincKernel& SincKernel::reference() {
    static const SincKernel k(64, 512, 8.5, 0.913);
    return k;
}

} // namespace km::dsp
