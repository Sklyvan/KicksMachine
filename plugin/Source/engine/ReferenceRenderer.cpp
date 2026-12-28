// ReferenceRenderer (P1-ENG-004, contract docs/contracts/P1-ENG-004.md, D-255): the voice at
// Reference quality, then normaliser gain, playback gain, true-peak limiter and the latency trim.
#include "engine/ReferenceRenderer.h"

#include "dsp/Denormals.h"
#include "dsp/WindowedDc.h"
#include "engine/DcPasses.h"
#include "engine/RenderKey.h"
#include "dsp/ZeroPhaseSubsonic.h"

#include <algorithm>
#include <cmath>

namespace km::engine {

namespace {

/// Fx::Output slot of out.targetLufs (ParamRegistry.cpp; engine code names only the slots it uses).
constexpr std::uint32_t kOutTargetLufsSlot = 2;
/// Internal block of the voice, meter and limiter preparation (any n is accepted by each).
constexpr int kPrepareBlock = 512;
/// Scratch reserved at prepare(): a 2 s kick, the default length, plus the limiter latency once per
/// limiter pass (1 + dcpass::kMaxPasses, D-265).
constexpr double kReserveSeconds = 2.0;
constexpr int kDcPasses = dcpass::kMaxPasses; ///< D-265 step 4b, engine/DcPasses.h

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
    dsp::ZeroPhaseSubsonic subsonic; ///< D-265: zero-phase DC and subsonic removal of the timbre
    std::vector<float> scratch; ///< voice output of length + latency; grows only for a longer kick
    std::vector<float> kept; ///< the best limited kick so far in the D-265 DC passes

    void prepare(double rate) {
        sr = rate;
        voice = std::make_unique<KickVoice>();
        voice->prepare(rate, kPrepareBlock, dsp::RenderQuality::Reference);
        limiter.prepare(rate, kPrepareBlock);
        normaliser.prepare(rate, kPrepareBlock);
        const auto reserve = static_cast<std::size_t>(std::llround(kReserveSeconds * rate)) +
                             (1 + kDcPasses) * static_cast<std::size_t>(limiter.latencySamples());
        if (scratch.capacity() < reserve) scratch.reserve(reserve);
        if (kept.capacity() < reserve) kept.reserve(reserve);
        subsonic.prepare(rate, reserve);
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
    impl_->prepare(quantiseSampleRate(sampleRate)); // the rate render() compares with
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
    // Only what the render key holds reaches the sound (D-069): the rate rounded to the key's mHz and
    // the parameters at their display steps. Below, read `params` and m.sr, never `effective` or rq.sampleRate.
    const double sampleRate = quantiseSampleRate(rq.sampleRate);
    const ParamValues params = effective.quantised();
    if (!m.voice || m.sr != sampleRate) m.prepare(sampleRate);
    const dsp::ScopedNoDenormals guard;
    const std::size_t chunk = opt.blockSize ? opt.blockSize : 512;

    // 1. The voice at Reference quality, for the kick's own length plus the limiter latency once per
    // possible limiter pass (silence after the kick: the end fade is exactly 0 from its last sample on).
    // Rendering silence is cheap next to the kick, so the length does not depend on the passes run.
    KickVoice& voice = *m.voice;
    voice.reset();
    voice.setParams(params);
    voice.setTempo(rq.bpm); // quantiseBpm clamps (clampBpm) like the key
    voice.noteOn(std::clamp(rq.note, 0, 127), std::clamp(rq.velocity, 1, 127));
    const auto n = static_cast<std::size_t>(std::max<std::int64_t>(0, voice.lengthSamples()));
    const int latency = m.limiter.latencySamples();
    const auto lat = static_cast<std::size_t>(latency);
    const std::size_t total = n + (1 + kDcPasses) * lat;
    m.scratch.reserve(total); // no more than that, which resize() alone could take
    m.scratch.resize(total);
    // The undo copy of the D-265 DC passes grows with the scratch, never inside a pass (review
    // round 2 of PR #40, finding A: a kick over 2 s allocated on its first pass).
    if (m.kept.capacity() < total) m.kept.reserve(total);
    std::fill(m.scratch.begin(), m.scratch.end(), 0.0f);
    float* const w = m.scratch.data();
    const std::uint64_t subBlocks = voice.subBlocksRendered();
    Impl::inChunks(total, chunk, [&](std::size_t i, std::size_t k) { voice.processTimbre(w + i, k); });
    // The voice renders sub-blocks until it goes idle, so their number says when that was (D-534). It
    // leaves out the rest of the one the note-on began: within a sub-block of the end means the end.
    const std::uint64_t sounding = KickVoice::kSubBlock * (voice.subBlocksRendered() - subBlocks);
    rep.soundingSamples = static_cast<std::int64_t>(sounding + KickVoice::kSubBlock > n ? n : sounding);

    // 1b. Zero-phase DC and subsonic removal (D-265), offline over the whole timbre, before the
    // normaliser so the loudness is measured on the waveform that is delivered. The bus clipper makes
    // DC again from asymmetric waveforms; a causal filter would tilt its flat tops. The first and the
    // last sample of the kick keep the voice's values.
    const double endFade = std::max(1.0, KickVoice::kEndFadeSeconds * m.sr); // the voice's end fade
    // Over the kick's n samples only (from n - 1 on it is exactly 0 and stays so), so the result
    // does not depend on the limiter latency after it.
    m.subsonic.reserve(n); // allocates only for a kick longer than any before (scratch rule)
    m.subsonic.process(w, n, n, endFade);

    // 2. Normaliser gain: analyse exactly the kick, read the gain once, scale everything.
    rep.normalised = params.getBool(pid::fx(pid::Fx::Output, pid::kFxEnabled));
    if (rep.normalised) {
        m.normaliser.reset();
        m.normaliser.setTargetLufs(params.get(pid::fx(pid::Fx::Output, kOutTargetLufsSlot)));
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
    double reductionDb = m.limiter.maxGainReductionDb();
    std::size_t start = lat; // the onset of the delivered kick in scratch

    // 4b. DC after the limiter (D-265). Where the limiter reduces gain, its gain riding on an
    // asymmetric waveform makes DC again (heavy_drive_chain: up to 3.6e-3 after 1b). Read it as the
    // contract does (D-260, dsp::WindowedDc) on the limited kick; only at dcpass::kTarget or above, remove
    // exactly that reading with a smooth window shaped correction (no fundamental in it) and run the
    // limiter again from reset, so it stays last and the ceiling holds. A pass is kept only when it
    // lowers the reading, otherwise the kick before it is restored and the passes end. A render whose
    // limiter does not reduce gain, or whose reading is under the target, is the single limiter's.
    // The correction lives at the output's scale, so it also works when the input was 1e17.
    // The loop is dcpass::run (engine/DcPasses.h), given the real limiter step; `kept` has capacity
    // for the whole scratch (reserved above), so a pass never allocates.
    const dcpass::Result dcr = dcpass::run(w, start, n, lat, m.sr, endFade, reductionDb, m.kept, [&](std::size_t from) {
        m.limiter.reset();
        m.limiter.setCeilingDb(rep.ceilingDb);
        Impl::inChunks(total - from, chunk, [&](std::size_t i, std::size_t k) { m.limiter.process(w + from + i, k); });
        return m.limiter.maxGainReductionDb();
    });
    start = dcr.start;
    reductionDb = dcr.reductionDb;
    rep.dcPasses = dcr.passes;
    rep.maxGainReductionDb = std::min(reductionDb, RenderReport::kMaxReportedReductionDb);

    // 5. Drop the limiter latency: the onset is on sample 0, like the bare voice's.
    out.assign(m.scratch.begin() + static_cast<std::ptrdiff_t>(start),
               m.scratch.begin() + static_cast<std::ptrdiff_t>(start + n));
    rep.lengthSamples = static_cast<std::int64_t>(n);
    rep.latencySamples = latency;
    if (report) *report = rep;
    return true;
}

} // namespace km::engine
