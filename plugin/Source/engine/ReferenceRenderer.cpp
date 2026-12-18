// STUB (P1-ENG-004, contract docs/contracts/P1-ENG-004.md, D-255). Replaced by the dsp-engineer.
//
// What the stub does: the voice at Reference quality, length llround(voice.length * sr), nothing else.
// What it must become (the tests pin each line, tests/unit/test_kick_renderer.cpp):
//   - length from KickVoice::lengthSamples() (new read-only accessor), so beat-held layers and
//     retrigger hits extend the kick;
//   - the normaliser: analyse over lengthSamples, one gainDb(), multiply all samples (out.normalise);
//   - the playback gain when options.applyPlaybackGain (before the limiter);
//   - the TruePeakLimiter: reset(), setCeilingDb(once), render lengthSamples + latencySamples() voice
//     samples, process in host blocks, drop the first latencySamples() outputs;
//   - the report (latency, ceiling used, LUFS, gains, capped reduction, playback gain);
//   - no allocation after a first render at a rate (scratch reuse).
#include "engine/ReferenceRenderer.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <cmath>

namespace km::engine {

struct ReferenceRenderer::Impl {
    double sr = 0.0;
    std::unique_ptr<KickVoice> voice;
    void prepare(double rate) {
        sr = rate;
        voice = std::make_unique<KickVoice>();
        voice->prepare(rate, 512, dsp::RenderQuality::Reference);
    }
};

ReferenceRenderer::ReferenceRenderer() : impl_(std::make_unique<Impl>()) {}
ReferenceRenderer::~ReferenceRenderer() = default;
void ReferenceRenderer::prepare(double sampleRate) { impl_->prepare(sampleRate); }

bool ReferenceRenderer::render(const ParamValues& effective, const RenderRequest& rq, std::vector<float>& out,
                               RenderReport* report, const RenderOptions& opt) {
    RenderReport rep;
    out.clear();
    if (!(rq.sampleRate >= 8000.0 && rq.sampleRate <= 384000.0)) {
        if (report) *report = rep;
        return false;
    }
    auto& m = *impl_;
    if (m.sr != rq.sampleRate || !m.voice) m.prepare(rq.sampleRate);
    const dsp::ScopedNoDenormals guard;
    m.voice->reset();
    m.voice->setParams(effective);
    m.voice->setTempo(rq.bpm);
    m.voice->noteOn(std::clamp(rq.note, 0, 127), std::clamp(rq.velocity, 1, 127));
    const auto n = static_cast<std::size_t>(std::llround(static_cast<double>(effective.get(pid::kVoiceLengthSec)) * rq.sampleRate));
    out.assign(n, 0.0f);
    const std::size_t chunk = opt.blockSize ? opt.blockSize : 512;
    for (std::size_t i = 0; i < n; i += chunk) m.voice->processTimbre(out.data() + i, std::min(chunk, n - i));
    rep.lengthSamples = static_cast<std::int64_t>(n);
    rep.playbackGain = static_cast<double>(m.voice->playbackGain());
    if (report) *report = rep;
    return true;
}

} // namespace km::engine
