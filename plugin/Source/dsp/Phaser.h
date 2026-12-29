#pragma once
// Phaser: static high-resonance chain of 1st-order allpasses with zero-delay feedback.
// BRIEF 6.1, DECISIONS D-054, D-058, D-677. Used by: piep, tonal, industrial hollowing.
//
//   A(z) = ((a + z^-1) / (1 + a z^-1))^N,  a = (t - 1) / (t + 1),  t = tan(pi fb / fs)
//   chain input u = x + r HP(y) (solved without a unit delay),  y = A u
//   out = (1 - mix) (x + 2 mix (u - x)) + mix y      (D-164)
// Each stage has phase -2 atan(tan(w / 2) / t). At mix 0.5 the output is (1 + A) u / 2, so the
// notches are true zeros where the chain phase is an odd multiple of -pi:
// tan(w_m / 2) = t tan((2m + 1) pi / (2N)), for any resonance r and whatever the loop high-pass
// does to u (the feedback only raises the peaks between them, to about 1 / (1 - r)). Mix 0 is the
// input untouched and mix 1 the chain output y.
// HP is a TPT one-pole high-pass at kFeedbackHighPassHz inside the loop. Positive feedback through
// an allpass peaks at DC (1 / (1 - r), +34 dB at r = 0.98). The high-pass brings DC itself to unity
// gain (D-058), but it does not remove the resonance: its phase lead (about fc / f) cancels the
// chain's lag (about 2 N f / fb) near f = sqrt(fc fb / (2 N)), and the loop peaks there instead.
// The lower the corner fc, the nearer that peak stays to 1 / (1 - r): with 1 Hz it was 18.2
// (+25 dB) at 6.5 Hz for r 0.95, 12 stages and a 1 kHz break, and a kick rang there (P4-ENG-001).
// 6 Hz moves this peak up and lowers it, it does not remove it: 9.7 (+19.7 dB) at 15.9 Hz there
// (D-444), and higher for fewer stages or a higher break: 15.4 at 27.7 Hz for 4 stages and 1 kHz,
// 16.7 at 32.3 Hz for 12 stages and 4 kHz.
// The price: for breaks of about 1 kHz and up at high resonance the peak now lies on the
// fundamentals of low kicks, and the gain there changes a lot. Against 1 Hz, 12 stages, 4 kHz and
// r 0.95: +16.6 to +24.5 dB at C1, +13.6 to +18.6 dB at F1 (table in D-444). The designed peaks
// above the first notch move little, about r / (1 - r) times the filter's phase: +5 cents and
// -0.04 dB on the lowest peak of the first setting (268 Hz), +23 cents and -1.8 dB at 300 Hz,
// 16 stages and r 0.98 (60 Hz). Designed peaks near or below the corner (a break near 20 Hz) are
// damped. The notches do not move at all: with the D-164 dry tap they are zeros of 1 + A,
// whatever the loop filter does to u.
// Spread (D-677): the formulas above are for identical stages, spread 0. Else stage k of N breaks at
// fb 2^(spread (k / (N - 1) - 1/2)): fanned out to both sides of fb, `spread` octaves from the first to the
// last. The notches then lie where the sum of the stage phases is an odd multiple of -pi, further apart and
// still true zeros at mix 0.5. Less than 0 does not exist: 1st-order stages have their closest notches when
// they are identical.
// The coefficients a and the resonance r are ramped per sample over 32 samples, so frequency and
// resonance changes mid-note do not zipper. Non-finite parameter values are ignored.
// Tails (D-051, D-189, D-444): every loop state is flushed, so it rests on multiples of 2^-90
// (8.1e-28). The output is a sum of those states with coefficients off that grid, so a tail that
// rests on a limit cycle could still nearly cancel to any small value; the output is therefore
// flushed too, as the disperser's (D-175): a sample is exactly 0 or at least 8.1e-28. Nothing
// above about 1.7e-13 changes, so mix 0 passes any audible input bit for bit.

#include "dsp/ParamRamp.h"

#include <array>
#include <cstddef>

namespace km::dsp {

class Phaser {
public:
    static constexpr int kMaxStages = 16;         // registry phaser.stages 2 to 16 (D-177)
    // Registry phaser.resonance goes to 0.99; the block clamps at 0.98 (D-177): stable at 0.99,
    // but its tail at 300 Hz and 12 stages is still at -93 dBFS 10 s after a burst (-168 at 0.98),
    // so the D-051 silence check of P3-DSP-027 fails there.
    static constexpr float kMaxResonance = 0.98f;
    static constexpr float kMaxSpreadOctaves = 6.0f;
    static constexpr double kFeedbackHighPassHz = 6.0; // by measurement, D-444

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    void setStages(int n) noexcept;          // 1 to kMaxStages
    void setFrequency(float hz) noexcept;    // stage break frequency (90 degrees per stage), ramped
    void setSpread(float octaves) noexcept;  // first stage to last, 0 to 6, ramped; 0: identical
    void setResonance(float r) noexcept;     // 0 to kMaxResonance, ramped
    void setMix(float wet) noexcept;         // 0 to 1, ramped over 32 samples

    int stages() const noexcept { return stages_; }
    float resonance() const noexcept { return res_.target(); }

    /// Diagnostics and tests: the stage states and the loop high-pass state.
    const std::array<float, kMaxStages>& stageStates() const noexcept { return s_; }
    float loopFilterState() const noexcept { return hpS_; }

    /// Predicted notch m (0-based) in Hz at mix 0.5, or a negative value if it does not exist.
    double notchHz(int m) const noexcept;

    void process(float* data, std::size_t n) noexcept; // in place, any n

private:
    void updateLoop() noexcept;
    void aimStages() noexcept;
    double breakHz(int stage) const noexcept;
    float coefficientFor(double hz) const noexcept;

    double sr_ = 48000.0;
    int stages_ = 6;
    float freq_ = 1000.0f;
    float spread_ = 0.0f;                    // octaves from the first stage to the last
    std::array<ParamRamp, kMaxStages> ramp_; // one per stage
    int moving_ = 0;                         // samples until every ramp has ended
    std::array<float, kMaxStages> a_{};      // their current values
    ParamRamp res_{0.0f};
    float loopScale_ = 1.0f; // 1 / (1 - r c a_1 ... a_N): solves the delay-free feedback loop
    float hpG_ = 0.0f;       // one-pole high-pass: G = g / (1 + g), g = tan(pi fc / fs)
    float hpC_ = 1.0f;       // 1 - G: HP(in) = c (in - state)
    float hpS_ = 0.0f;       // high-pass integrator state
    std::array<float, kMaxStages> s_{};
    ParamRamp mix_{0.5f};
};

} // namespace km::dsp
