#pragma once
// BusBandLimit: steep low-pass at the base rate in front of a clipper's oversampler (P3-DSP-026,
// DECISIONS D-310). BRIEF 6.2. Used by: KickVoice (bus, before the bus clipper) and LayerGraph
// (input of a layer chain whose first block is a shaper group, D-355).
//
// The oversampler's half-bands (D-015) pass 0 to 20 kHz and leave their transition band, 20 kHz to
// the base-rate Nyquist, partly open. Content there (the top harmonics of a saw or square at a high
// note) is clipped as if it were in band and comes back below 20 kHz as inharmonic tones. This
// block removes it first: elliptic, order 9, flat within 0.05 dB to 0.375 fs and 100 dB down from
// 0.4167 fs (BusBandLimitCoeffs.h, from tools/dsp_design/design_bus_bandlimit.py). The design is in
// fractions of fs, so the coefficients are the same at every rate and so is the delay.
//
// Minimum phase (no pre-ringing). DC group delay latencyExact() = 1.26 samples at every rate; the
// caller compensates it with the clipper latency. Double-precision coefficients and state,
// transposed direct form II, float in and out. A dead-zone flush on the state (below 1e-30, every
// 256 samples of the filter's own time, so it never depends on the call sizes) keeps
// the decaying tail out of the double denormal range when no FTZ guard is held; inside the voice
// the guard is held as well (D-154). No allocation; prepare() only resets.

#include "dsp/BusBandLimitCoeffs.h"
#include "dsp/Realtime.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace km::dsp {

class BusBandLimit {
public:
    static constexpr std::size_t kSections = busbandlimit::kSections.size();

    /// Group delay at DC in samples: the sum over sections of (b1 + 2 b2) / (b0 + b1 + b2) minus
    /// (a1 + 2 a2) / (1 + a1 + a2). The same at every rate.
    static constexpr double kLatency = [] {
        double d = 0.0;
        for (const auto& c : busbandlimit::kSections)
            d += (c[1] + 2.0 * c[2]) / (c[0] + c[1] + c[2]) - (c[3] + 2.0 * c[4]) / (1.0 + c[3] + c[4]);
        return d;
    }();

    /// The coefficients do not depend on the rate (fractions of fs); kept for the block interface.
    void prepare(double sampleRate, int maxBlock) noexcept {
        (void)sampleRate;
        (void)maxBlock;
        reset();
    }
    void reset() noexcept KM_REALTIME {
        s_ = {};
        pos_ = 0;
    }

    /// Every state is exactly zero: zeros in give zeros out and leave it so.
    [[nodiscard]] bool atRest() const noexcept KM_REALTIME {
        for (const auto& s : s_)
            if (s[0] != 0.0 || s[1] != 0.0) return false;
        return true;
    }
    /// What process() of n zeros does at rest: only the time of the flush grid moves on.
    void skip(std::size_t n) noexcept KM_REALTIME { pos_ += n; }

    /// DC group delay in base-rate samples.
    [[nodiscard]] static constexpr double latencyExact() noexcept { return kLatency; }

    /// In place, any n.
    void process(float* data, std::size_t n) noexcept KM_REALTIME {
        std::size_t i = 0;
        while (i < n) {
            // The dead-zone flush runs every kFlushPeriod samples of the filter's own time, never per
            // sample (it would double the cost) and never at call boundaries (the output would then
            // depend on the host's block size). Between two flushes the slowest pole (0.972) lowers
            // a state of 1e-30 by at most 0.972^256 = 7e-4: far above the double denormal range.
            const std::size_t toFlush = kFlushPeriod - (pos_ & (kFlushPeriod - 1));
            const std::size_t m = std::min(n - i, toFlush);
            run(data + i, m);
            i += m;
            pos_ += m;
            if ((pos_ & (kFlushPeriod - 1)) == 0) flushState();
        }
    }

private:
    static constexpr std::size_t kFlushPeriod = 256; // power of two
    static constexpr double kTiny = 1e-30;

    void run(float* data, std::size_t n) noexcept KM_REALTIME {
        // Coefficients and state go to plain local arrays once per call: in an unoptimised build
        // every std::array subscript is a function call, about 60 per sample here (95 against 38 ns
        // per sample at -O0, 7.5 against 6.3 at -O2). The arithmetic and its order are unchanged.
        double c[kSections][5];
        double s[kSections][2];
        for (std::size_t k = 0; k < kSections; ++k) {
            for (std::size_t j = 0; j < 5; ++j) c[k][j] = busbandlimit::kSections[k][j];
            s[k][0] = s_[k][0];
            s[k][1] = s_[k][1];
        }
        for (std::size_t i = 0; i < n; ++i) {
            double v = static_cast<double>(data[i]);
            for (std::size_t k = 0; k < kSections; ++k) {
                const double y = c[k][0] * v + s[k][0];
                s[k][0] = c[k][1] * v - c[k][3] * y + s[k][1];
                s[k][1] = c[k][2] * v - c[k][4] * y;
                v = y;
            }
            data[i] = static_cast<float>(v);
        }
        for (std::size_t k = 0; k < kSections; ++k) {
            s_[k][0] = s[k][0];
            s_[k][1] = s[k][1];
        }
    }
    void flushState() noexcept KM_REALTIME {
        for (auto& s : s_)
            for (auto& v : s)
                if (v < kTiny && v > -kTiny) v = 0.0;
    }

    std::array<std::array<double, 2>, kSections> s_{};
    std::uint64_t pos_ = 0; ///< samples since reset(): fixes where the flush falls
};

} // namespace km::dsp
