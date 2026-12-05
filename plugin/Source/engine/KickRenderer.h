#pragma once
// Minimal deterministic kick renderer (P0 skeleton): one sine/saw punch with a pitch envelope,
// an amplitude envelope and an ADAA soft clip. Processes in fixed 32-sample sub-blocks so the
// output never depends on the caller's block size (BRIEF 6.3). Grows into the layer graph in P1/P3.

#include "dsp/DcBlocker.h"
#include "dsp/Envelope.h"
#include "dsp/Oscillator.h"
#include "dsp/Shapers.h"

#include <array>
#include <cstddef>

namespace km::engine {

inline constexpr std::size_t kSubBlock = 32;

struct SimpleKickParams {
    dsp::Waveform waveform = dsp::Waveform::Sine;
    float startPhase = 0.25f;     ///< cycles; 0.25 starts a sine at its peak (hard transient)
    float pitchStartSemis = 36.f; ///< semitones above the note at t = 0
    double pitchDropSec = 0.15;   ///< time to fall to the note
    float pitchTension = 0.8f;
    double decaySec = 0.6;        ///< amplitude decay
    float ampTension = 0.3f;
    float drive = 2.0f;           ///< pre-gain into the soft clipper
    float outGain = 0.8f;
};

class KickRenderer {
public:
    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;
    void setParams(const SimpleKickParams& p) noexcept { params_ = p; }

    void noteOn(int midiNote) noexcept;
    /// Render mono audio into `out`; any n, internally sub-blocked by kSubBlock.
    void process(float* out, std::size_t n) noexcept;

    /// Number of kSubBlock-sample sub-blocks computed since the last noteOn() or reset(). For any
    /// sequence of host calls totalling n samples it is ceil(n / kSubBlock) (P1-ENG-001).
    [[nodiscard]] std::size_t subBlocksRendered() const noexcept { return subBlocks_; }

private:
    void renderSubBlock(float* out, std::size_t n) noexcept;

    SimpleKickParams params_{};
    double sampleRate_ = 48000.0;
    double noteHz_ = 43.65;
    dsp::Oscillator osc_;
    dsp::Envelope pitchEnv_;
    dsp::Envelope ampEnv_;
    dsp::Adaa1<dsp::shape::Tanh> clip_;
    dsp::DcBlocker dc_;
    std::array<float, kSubBlock> pitch_{};
    std::array<float, kSubBlock> amp_{};
    std::array<float, kSubBlock> freq_{};
    std::array<float, kSubBlock> pending_{}; // sub-block carry for block-size independence
    std::size_t pendingPos_ = kSubBlock;
    std::size_t subBlocks_ = 0;
};

} // namespace km::engine
