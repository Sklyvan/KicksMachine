#pragma once
// StaticEq: RBJ biquad static EQ, up to 8 bands in series (peak, low shelf, high shelf, low cut,
// high cut, notch, band-pass). BRIEF 6.1; feature P1-DSP-009, contract docs/contracts/P1-DSP-009.md, DECISIONS D-245.
// Used by: every style (tone shaping of layers and the master chain).
//
// - Coefficients come from rbjCoefs() and are computed on the control side only: in setBand() when an
//   enabled band's effective (clamped) values change, and in prepare() for the new rate. Never in
//   process(). coefficientUpdates() counts the computations.
// - Ranges, clamped: 10 Hz to 0.49 fs, Q 0.1 to 40, gain -36 to +36 dB. A non-finite field keeps that
//   field's previous value (D-058). Cuts, notch and band-pass ignore the gain.
// - A disabled band is skipped (all disabled: the input comes back bit for bit). Enabling a band starts
//   it from a zero state.
// - process(): transposed direct form II, coefficients and states in double, and the chain stays in
//   double between bands (one rounding to float per sample, at the output). After every sample of a
//   band, when |s1| and |s2| are both below kFlushLevel, both become exactly 0: the decision is per
//   sample, so the output is bit-identical for every block split, and a tail ends at exact zero.
//   ScopedNoDenormals is held by process() itself (D-154).
// - A setBand() takes effect at the next process() call, unsmoothed, with the band's state kept: a
//   change during sound may click and ring. Automation belongs to ParametricEq's TPT bells.
//   Measured zipper (DSP review of PR #31, D-245): a high shelf at 8 kHz dragged from 0 to -12 dB in
//   0.5 dB steps every 64 samples under a 60 Hz sine of 0.5 steps by 0.029 (about -31 dBFS) at each
//   block boundary. A PR that maps a live parameter to setBand() during sound needs its own zipper test,
//   or must change bands only at voice start or under the engine fade.
// - One thread: setBand(), prepare(), reset() and process() are serialised by the caller.

#include "dsp/RbjBiquad.h"
#include "dsp/Realtime.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace km::dsp {

struct BandSettings {
    bool enabled = false;
    RbjType type = RbjType::Peak;
    float freqHz = 1000.0f;
    float gainDb = 0.0f;
    float q = 0.707f;
};

class StaticEq {
public:
    static constexpr std::size_t kMaxBands = 8;
    /// Per-sample state flush level (contract: 1e-24 to 1e-16).
    static constexpr double kFlushLevel = 1e-20;

    /// Recomputes every enabled band for sampleRate (non-positive: 48 kHz), then reset(). maxBlock is
    /// not a limit: process() takes any n.
    void prepare(double sampleRate, int maxBlock) noexcept;
    /// Clears the filter states and nothing else.
    void reset() noexcept;
    /// Control side, block rate. index >= kMaxBands is ignored. May come before the first prepare()
    /// (the rate is 48 kHz until then).
    void setBand(std::size_t index, const BandSettings& settings) noexcept;
    /// In place, any n (n == 0 with a null pointer included). Real-time safe.
    void process(float* data, std::size_t n) noexcept KM_REALTIME;
    /// Every running band's state is exactly zero: zeros in give zeros out and leave it so.
    [[nodiscard]] bool atRest() const noexcept KM_REALTIME {
        for (const Band& b : bands_)
            if (b.raw.enabled && (b.s1 != 0.0 || b.s2 != 0.0)) return false;
        return true;
    }
    /// Number of coefficient computations so far.
    std::uint64_t coefficientUpdates() const noexcept { return updates_; }

private:
    struct Effective {
        RbjType type = RbjType::Peak;
        double freqHz = 1000.0, gainDb = 0.0, q = 0.707;
        bool operator==(const Effective&) const noexcept = default;
    };
    struct Band {
        BandSettings raw{}; ///< last finite value of every field (the clamp depends on the rate)
        Effective eff{};    ///< clamped values the coefficients were computed for
        RbjCoefs c{};
        double s1 = 0.0, s2 = 0.0;
    };

    Effective effective(const BandSettings& raw) const noexcept;
    void recompute(Band& b) noexcept;

    std::array<Band, kMaxBands> bands_{};
    double sampleRate_ = 48000.0;
    std::uint64_t updates_ = 0;
};

} // namespace km::dsp
