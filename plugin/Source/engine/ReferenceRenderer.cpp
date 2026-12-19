// ReferenceRenderer (P1-ENG-004, contract docs/contracts/P1-ENG-004.md, D-255): the voice at
// Reference quality, then normaliser gain, playback gain, true-peak limiter and the latency trim.
#include "engine/ReferenceRenderer.h"

#include "dsp/Denormals.h"
#include "dsp/WindowedDc.h"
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
/// limiter pass (1 + kDcPasses, D-265).
constexpr double kReserveSeconds = 2.0;
/// D-265: at most this many post-limiter DC passes (WindowedDc removal, then the limiter again),
/// run only while the D-260 reading of the limited kick is at or above kDcTarget, and kept only when
/// they lower it.
constexpr int kDcPasses = 3;
constexpr double kDcTarget = 2.5e-4;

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

    // 1. The voice at Reference quality, for the kick's own length plus the limiter latency once per
    // possible limiter pass (silence after the kick: the end fade is exactly 0 from its last sample on).
    // Rendering silence is cheap next to the kick, so the length does not depend on the passes run.
    KickVoice& voice = *m.voice;
    voice.reset();
    voice.setParams(effective);
    voice.setTempo(rq.bpm); // quantiseBpm clamps (clampBpm) like the key
    voice.noteOn(std::clamp(rq.note, 0, 127), std::clamp(rq.velocity, 1, 127));
    const auto n = static_cast<std::size_t>(std::max<std::int64_t>(0, voice.lengthSamples()));
    const int latency = m.limiter.latencySamples();
    const auto lat = static_cast<std::size_t>(latency);
    const std::size_t total = n + (1 + kDcPasses) * lat;
    m.scratch.resize(total);
    std::fill(m.scratch.begin(), m.scratch.end(), 0.0f);
    float* const w = m.scratch.data();
    Impl::inChunks(total, chunk, [&](std::size_t i, std::size_t k) { voice.processTimbre(w + i, k); });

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
    double reductionDb = m.limiter.maxGainReductionDb();
    std::size_t start = lat; // the onset of the delivered kick in scratch

    // 4b. DC after the limiter (D-265). Where the limiter reduces gain, its gain riding on an
    // asymmetric waveform makes DC again (heavy_drive_chain: up to 3.6e-3 after 1b). Read it as the
    // contract does (D-260, dsp::WindowedDc) on the limited kick; only at kDcTarget or above, remove
    // exactly that reading with a smooth window shaped correction (no fundamental in it) and run the
    // limiter again from reset, so it stays last and the ceiling holds. A pass is kept only when it
    // lowers the reading, otherwise the kick before it is restored and the passes end. A render whose
    // limiter does not reduce gain, or whose reading is under the target, is the single limiter's.
    // The correction lives at the output's scale, so it also works when the input was 1e17.
    if (reductionDb > 0.0) {
        double dc = dsp::WindowedDc::read(w + start, n, m.sr);
        for (int pass = 0; pass < kDcPasses && std::abs(dc) >= kDcTarget; ++pass) {
            m.kept.assign(w + start, w + start + n); // within the reserved capacity (scratch rule)
            dsp::WindowedDc::remove(w + start, n, m.sr, endFade, dc);
            m.limiter.reset();
            m.limiter.setCeilingDb(rep.ceilingDb);
            Impl::inChunks(total - start, chunk, [&](std::size_t i, std::size_t k) { m.limiter.process(w + start + i, k); });
            const double next = dsp::WindowedDc::read(w + start + lat, n, m.sr);
            if (!(std::abs(next) < std::abs(dc))) { // not lowered: keep the kick before this pass
                std::copy(m.kept.begin(), m.kept.end(), w + start);
                break;
            }
            reductionDb = std::max(reductionDb, m.limiter.maxGainReductionDb());
            start += lat;
            dc = next;
            ++rep.dcPasses;
        }
    }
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
