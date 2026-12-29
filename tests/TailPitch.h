#pragma once
// The pitch of a tail in a finished kick (P5-PLG-002), shared by the tests that judge a kick by it. C4 = 60.

#include "engine/ParamIds.h"
#include "engine/ParamValues.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

namespace km::test {

namespace pid = km::engine::pid;
using km::engine::ParamValues;

inline double noteHz(double note) { return 440.0 * std::pow(2.0, (note - 69.0) / 12.0); }
inline double cents(double hz, double ref) { return 1200.0 * std::log2(hz / ref); }

struct Pitch {
    double hz = 0.0;
    double presence = 0.0; ///< fundamental amplitude over sqrt(2) x signal RMS; 1 for a pure sine
};

/// The window of `readPitch`, two periods, and its step, in samples.
struct ReadWindow {
    std::size_t len, hop;
    ReadWindow(double sr, double f0) : len(static_cast<std::size_t>(std::llround(2.0 * sr / f0))), hop(std::max<std::size_t>(1, len / 16)) {}
    /// Whether [from, to) holds a window and four steps, the least `readPitch` reads.
    [[nodiscard]] bool fits(std::size_t from, std::size_t to) const { return from + len + 4 * hop <= to; }
};

/// The fundamental near `f0` in x[from, to): the phase slope of the signal demodulated at f0 and
/// averaged over Hann windows of two periods (which null DC, the image and the harmonics, and fit
/// into the shortest kick), fitted with the squared magnitude as weight, so silence does not count.
inline Pitch readPitch(const std::vector<float>& x, double sr, double f0, std::size_t from, std::size_t to) {
    const ReadWindow shape(sr, f0);
    const std::size_t len = shape.len, hop = shape.hop;
    if (to > x.size() || !shape.fits(from, to)) return {};
    std::vector<double> window(len);
    double windowSum = 0.0;
    for (std::size_t k = 0; k < len; ++k) {
        window[k] = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * (static_cast<double>(k) + 0.5) / static_cast<double>(len));
        windowSum += window[k];
    }
    double sw = 0.0, st = 0.0, sp = 0.0, stt = 0.0, stp = 0.0, energy = 0.0, fundamental = 0.0;
    double previous = 0.0, unwrapped = 0.0;
    bool first = true;
    const double w0 = 2.0 * std::numbers::pi * f0 / sr;
    for (std::size_t at = from; at + len <= to; at += hop) {
        std::complex<double> sum = 0.0;
        double square = 0.0;
        for (std::size_t k = 0; k < len; ++k) {
            const double s = x[at + k];
            const double a = w0 * static_cast<double>(at + k);
            sum += window[k] * s * std::complex<double>(std::cos(a), -std::sin(a));
            square += window[k] * s * s;
        }
        const double amplitude = 2.0 * std::abs(sum) / windowSum;
        const double phase = std::arg(sum);
        if (first) unwrapped = phase;
        else unwrapped += std::remainder(phase - previous, 2.0 * std::numbers::pi);
        previous = phase;
        first = false;
        const double weight = amplitude * amplitude;
        const double t = static_cast<double>(at - from);
        sw += weight;
        st += weight * t;
        sp += weight * unwrapped;
        stt += weight * t * t;
        stp += weight * t * unwrapped;
        energy += 2.0 * square / windowSum;
        fundamental += weight;
    }
    const double det = sw * stt - st * st;
    if (!(det > 0.0) || !(energy > 0.0)) return {};
    const double slope = (sw * stp - st * sp) / det;
    return {f0 + slope * sr / (2.0 * std::numbers::pi), std::sqrt(fundamental / energy)};
}

/// The frequency the tail layer plays for a note: key tracking with its octave, coarse and fine.
inline double tailHz(const ParamValues& v, int note) {
    using S = pid::LayerSlot;
    auto get = [&](S s) { return static_cast<double>(v.get(pid::layer(pid::Layer::Tail, s))); };
    const double cent = get(S::Fine) + static_cast<double>(v.get(pid::kTuneCents));
    return noteHz(note + 12.0 * get(S::Octave) + get(S::Coarse) + cent / 100.0);
}

inline bool tailTracksTheKey(const ParamValues& v) {
    return v.getBool(pid::layer(pid::Layer::Tail, pid::LayerSlot::Enabled)) &&
           v.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::KeyTrack)) == 1.0f;
}

/// Where the reading ends, in seconds after the note: 50 ms before the kick's end. A patch with a
/// rumble layer under the tail is read only while the tail holds: once the tail decays, the sum of
/// the two turns from the tail's phase to the rumble's and the fundamental's phase slope is not the
/// note any more (uptempo_01: up to 15 cents on the voice itself, under 0.1 while the tail holds).
inline double readEndSeconds(const ParamValues& v, std::int64_t len, double sr) {
    using S = pid::LayerSlot;
    double end = static_cast<double>(len) / sr - 0.05;
    if (v.getBool(pid::layer(pid::Layer::Rumble, S::Enabled))) {
        const double hold = 0.001 * (static_cast<double>(v.get(pid::layer(pid::Layer::Tail, S::AmpAttack))) +
                                     static_cast<double>(v.get(pid::layer(pid::Layer::Tail, S::AmpHold))));
        end = std::min(end, hold);
    }
    return end;
}

/// Where the reading starts, in samples after the note, for a kick read up to `to`: 250 ms. Where `readPitch` can read nothing from
/// there it is 150 ms, for every kick that short, which leaves 133 ms to average in a kick of one beat at 180 BPM. A slow slide of
/// a tail can still be under way there; the limit of 5 cents is the same.
inline std::size_t readStart(double sr, double f0, std::size_t to) {
    const auto late = static_cast<std::size_t>(0.25 * sr);
    return ReadWindow(sr, f0).fits(late, to) ? late : static_cast<std::size_t>(0.15 * sr);
}

} // namespace km::test
