#pragma once
// First-order high-shelf for reverb loop damping (DECISIONS D-071). Used by: FdnCore (one per
// line, gain included) and PlateReverb (one per tank half).
//
// Analog prototype H(s) = (gHf s + gDc wT) / (s + wT), bilinear with prewarping at fT: gain gDc at
// DC, gHf at Nyquist, transition at fT. Defined by a fixed transition frequency, so the damping
// sounds the same at 44.1 kHz, 192 kHz and inside an oversampled loop (a one-pole defined at
// Nyquist would barely touch the audio band at high rates).
//   y[n] = b0 x[n] + b1 x[n-1] + a1 y[n-1]   (transposed direct form II: y = b0 x + s, s = b1 x + a1 y)

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace km::dsp {

struct ShelfCoefs {
    double b0 = 1.0, b1 = 0.0, a1 = 0.0;

    /// |H| at frequency hz for sample rate fs.
    double magnitude(double hz, double fs) const noexcept {
        const std::complex<double> zi = std::polar(1.0, -2.0 * std::numbers::pi * hz / fs);
        return std::abs((b0 + b1 * zi) / (1.0 - a1 * zi));
    }
};

inline ShelfCoefs dampingShelf(double gDc, double gHf, double transitionHz, double fs) noexcept {
    const double k = std::tan(std::numbers::pi * std::min(transitionHz, 0.45 * fs) / fs);
    ShelfCoefs c;
    c.b0 = (gHf + gDc * k) / (1.0 + k);
    c.b1 = (gDc * k - gHf) / (1.0 + k);
    c.a1 = (1.0 - k) / (1.0 + k);
    return c;
}

} // namespace km::dsp
