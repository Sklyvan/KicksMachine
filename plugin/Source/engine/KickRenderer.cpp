#include "engine/KickRenderer.h"

#include "dsp/Denormals.h"
#include "dsp/FastMath.h"

#include <algorithm>

namespace km::engine {

void KickRenderer::prepare(double sampleRate, int maxBlock) noexcept {
    sampleRate_ = sampleRate;
    osc_.prepare(sampleRate, maxBlock);
    pitchEnv_.prepare(sampleRate, maxBlock);
    ampEnv_.prepare(sampleRate, maxBlock);
    dc_.prepare(sampleRate, maxBlock);
    reset();
}

void KickRenderer::reset() noexcept {
    osc_.reset();
    pitchEnv_.reset();
    ampEnv_.reset();
    clip_.reset();
    dc_.reset();
    pendingPos_ = kSubBlock;
    subBlocks_ = 0;
}

void KickRenderer::noteOn(int midiNote) noexcept {
    noteHz_ = dsp::fastmath::midiToHz(static_cast<double>(midiNote));

    osc_.setWaveform(params_.waveform);
    osc_.setStartPhase(params_.startPhase);
    osc_.noteOn();

    pitchEnv_.setStart(params_.pitchStartSemis);
    const dsp::EnvSegment pitchSegs[] = {{params_.pitchDropSec, 0.0f, params_.pitchTension}};
    pitchEnv_.setSegments(pitchSegs, 1);
    pitchEnv_.noteOn();

    ampEnv_.setStart(1.0f);
    const dsp::EnvSegment ampSegs[] = {{params_.decaySec, 0.0f, params_.ampTension}};
    ampEnv_.setSegments(ampSegs, 1);
    ampEnv_.noteOn();

    clip_.reset();
    dc_.reset();
    pendingPos_ = kSubBlock;
    subBlocks_ = 0;
}

void KickRenderer::renderSubBlock(float* out, std::size_t n) noexcept {
    pitchEnv_.process(pitch_.data(), n);
    ampEnv_.process(amp_.data(), n);
    const auto base = static_cast<float>(noteHz_);
    // base x semitonesToRatio(pitch) through the block exp2 (same bits, vectorised on MSVC too).
    for (std::size_t i = 0; i < n; ++i) freq_[i] = pitch_[i] * (1.0f / 12.0f);
    dsp::fastmath::exp2(freq_.data(), freq_.data(), n);
    for (std::size_t i = 0; i < n; ++i) freq_[i] = base * freq_[i];
    osc_.process(freq_.data(), out, n);
    for (std::size_t i = 0; i < n; ++i) out[i] *= amp_[i];
    // DC blocker before the final clipper (BRIEF 6.1, P1-DSP-010, D-155): the clipper is the last
    // stage, so its ceiling (outGain) holds; a blocker after it overshoots the ceiling by up to 2x.
    dc_.process(out, n);
    clip_.process(out, n, params_.drive, params_.outGain);
}

void KickRenderer::process(float* out, std::size_t n) noexcept {
    dsp::ScopedNoDenormals noDenormals;
    std::size_t written = 0;
    while (written < n) {
        if (pendingPos_ >= kSubBlock) {
            renderSubBlock(pending_.data(), kSubBlock);
            pendingPos_ = 0;
            ++subBlocks_;
        }
        const std::size_t take = std::min(n - written, kSubBlock - pendingPos_);
        std::copy_n(pending_.data() + pendingPos_, take, out + written);
        pendingPos_ += take;
        written += take;
    }
}

} // namespace km::engine
