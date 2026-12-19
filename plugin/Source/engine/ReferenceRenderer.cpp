// ReferenceRenderer (P1-ENG-004, contract docs/contracts/P1-ENG-004.md, D-255): the voice at
// Reference quality, then normaliser gain, playback gain, true-peak limiter and the latency trim.
#include "engine/ReferenceRenderer.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <cmath>

namespace km::engine {

namespace {

/// Fx::Output slot of out.targetLufs (ParamRegistry.cpp; engine code names only the slots it uses).
constexpr std::uint32_t kOutTargetLufsSlot = 2;
/// Internal block of the voice, meter and limiter preparation (any n is accepted by each).
constexpr int kPrepareBlock = 512;
/// Scratch reserved at prepare(): a 2 s kick, the default length, plus the limiter latency.
constexpr double kReserveSeconds = 2.0;

bool rateSupported(double sr) noexcept { return sr >= 44100.0 && sr <= 384000.0; } // NaN fails both (D-257)

double clampCeiling(double db) noexcept {
    if (std::isnan(db)) return dsp::TruePeakLimiter::kDefaultCeilingDb;
    return std::clamp(db, dsp::TruePeakLimiter::kMinCeilingDb, dsp::TruePeakLimiter::kMaxCeilingDb);
}

} // namespace

struct ReferenceRenderer::Impl {
    double sr = 0.0;
    std::unique_ptr<KickVoice> voice;
    dsp::TruePeakLimiter limiter;
    dsp::LoudnessNormaliser normaliser;
    std::vector<float> scratch; ///< voice output of length + latency; grows only for a longer kick

    void prepare(double rate) {
        sr = rate;
        voice = std::make_unique<KickVoice>();
        voice->prepare(rate, kPrepareBlock, dsp::RenderQuality::Reference);
        limiter.prepare(rate, kPrepareBlock);
        normaliser.prepare(rate, kPrepareBlock);
        const auto reserve = static_cast<std::size_t>(std::llround(kReserveSeconds * rate)) +
                             static_cast<std::size_t>(limiter.latencySamples());
        if (scratch.capacity() < reserve) scratch.reserve(reserve);
    }

    template <class Fn>
    static void inChunks(std::size_t n, std::size_t chunk, Fn&& fn) {
        for (std::size_t i = 0; i < n; i += chunk) fn(i, std::min(chunk, n - i));
    }
};

ReferenceRenderer::ReferenceRenderer() : impl_(std::make_unique<Impl>()) {}
ReferenceRenderer::~ReferenceRenderer() = default;

void ReferenceRenderer::prepare(double sampleRate) {
    if (!rateSupported(sampleRate)) return; // render() refuses such a rate anyway
    impl_->prepare(sampleRate);
}

bool ReferenceRenderer::render(const ParamValues& effective, const RenderRequest& rq, std::vector<float>& out,
                               RenderReport* report, const RenderOptions& opt) {
    RenderReport rep;
    out.clear();
    if (!rateSupported(rq.sampleRate)) {
        if (report) *report = rep;
        return false;
    }
    auto& m = *impl_;
    if (!m.voice || m.sr != rq.sampleRate) m.prepare(rq.sampleRate);
    const dsp::ScopedNoDenormals guard;
    const std::size_t chunk = opt.blockSize ? opt.blockSize : 512;

    // 1. The voice at Reference quality, for the kick's own length plus the limiter latency.
    KickVoice& voice = *m.voice;
    voice.reset();
    voice.setParams(effective);
    voice.setTempo(rq.bpm); // quantiseBpm clamps (clampBpm) like the key
    voice.noteOn(std::clamp(rq.note, 0, 127), std::clamp(rq.velocity, 1, 127));
    const auto n = static_cast<std::size_t>(std::max<std::int64_t>(0, voice.lengthSamples()));
    const int latency = m.limiter.latencySamples();
    const std::size_t total = n + static_cast<std::size_t>(latency);
    m.scratch.resize(total);
    std::fill(m.scratch.begin(), m.scratch.end(), 0.0f);
    float* const w = m.scratch.data();
    Impl::inChunks(total, chunk, [&](std::size_t i, std::size_t k) { voice.processTimbre(w + i, k); });

    // 2. Normaliser gain: analyse exactly the kick, read the gain once, scale everything.
    rep.normalised = effective.getBool(pid::fx(pid::Fx::Output, pid::kFxEnabled));
    if (rep.normalised) {
        m.normaliser.reset();
        m.normaliser.setTargetLufs(effective.get(pid::fx(pid::Fx::Output, kOutTargetLufsSlot)));
        Impl::inChunks(n, chunk, [&](std::size_t i, std::size_t k) { m.normaliser.analyse(w + i, k); });
        rep.measuredLufs = m.normaliser.measuredLufs();
        rep.normaliserGainDb = m.normaliser.gainDb();
        m.normaliser.process(w, total);
    }

    // 3. Playback gain (the delivered kick only).
    rep.playbackGain = static_cast<double>(voice.playbackGain());
    if (opt.applyPlaybackGain) {
        const float g = voice.playbackGain();
        for (std::size_t i = 0; i < total; ++i) w[i] *= g;
    }

    // 4. The true-peak limiter, always last; the ceiling is set once, from a reset limiter.
    rep.ceilingDb = clampCeiling(opt.ceilingDb);
    m.limiter.reset();
    m.limiter.setCeilingDb(rep.ceilingDb);
    Impl::inChunks(total, chunk, [&](std::size_t i, std::size_t k) { m.limiter.process(w + i, k); });
    rep.maxGainReductionDb = std::min(m.limiter.maxGainReductionDb(), RenderReport::kMaxReportedReductionDb);

    // 5. Drop the limiter latency: the onset is on sample 0, like the bare voice's.
    out.assign(m.scratch.begin() + latency, m.scratch.end());
    rep.lengthSamples = static_cast<std::int64_t>(n);
    rep.latencySamples = latency;
    if (report) *report = rep;
    return true;
}

} // namespace km::engine
