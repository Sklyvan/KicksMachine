#include "ui/KickSource.h"

#include "engine/KickLength.h"
#include "engine/RenderKey.h"
#include "engine/TempoTime.h"

#include <algorithm>
#include <utility>

namespace km::ui {

KickSource::KickSource(std::size_t columns, std::unique_ptr<engine::RenderExecutor> executor)
    : columns_(columns), executor_(std::move(executor)) {
    (void)executor_->start(*this); // refused: the display stays empty
}

KickSource::~KickSource() { executor_->stop(*this); }

void KickSource::want(const engine::ParamValues& effective, int note, double bpm, double sampleRate, const engine::CurveSet& curves) {
    engine::RenderRequest request;
    request.note = note;
    request.bpm = engine::quantiseBpm(bpm);
    request.sampleRate = sampleRate >= 44100.0 ? std::min(sampleRate, kShownRate) : kShownRate; // D-257
    engine::makeRenderKey(effective, {note, request.velocity, request.sampleRate, dsp::RenderQuality::Reference, request.bpm, engine::hashCurves(curves)}, key_);

    const std::lock_guard lock(mutex_);
    if (key_ == wanted_.key) return;
    wanted_.key = key_;
    wanted_.effective = effective;
    wanted_.request = request;
    const auto frames = engine::kickLengthSamples(effective.quantised(), request.bpm, request.sampleRate);
    waiting_ = engine::CachedRender::bytesFor(static_cast<std::size_t>(frames), 1) <= kMaxBytes;
    tooLong_.reset();
    failed_ = saidFailed_ = false;
    if (waiting_) return;
    tooLong_.emplace();
    tooLong_->note = note;
    tooLong_->lengthMs = 1000.0 * static_cast<double>(frames) / request.sampleRate;
}

std::optional<KickPicture> KickSource::take() {
    if (tooLong_) return std::exchange(tooLong_, std::nullopt);
    if (handoff_.drain(cache_) == 0) {
        const std::lock_guard lock(mutex_);
        if (!std::exchange(failed_, false)) return {};
        std::optional<KickPicture> nothing(std::in_place);
        nothing->note = wanted_.request.note;
        return nothing;
    }
    std::optional<KickPicture> picture;
    // made_ is this thread's until underWay_ is false.
    if (const auto* render = cache_.find(made_.key))
        picture = pictureOf(made_.effective.quantised(), made_.request.note, made_.request.bpm, columns_, render->samples(), render->frames(),
                            render->sampleRate());
    // Freed here, not by the pool at its next look: the window would draw with the samples still there.
    engine::RetiredList done;
    cache_.clear(done);
    while (auto* render = done.popFront()) engine::CachedRender::destroy(render);
    const std::lock_guard lock(mutex_);
    underWay_ = false;
    // Too long meanwhile: what the display says about it must not be painted over.
    const auto& wanted = wanted_.key;
    return waiting_ || wanted == made_.key ? std::move(picture) : std::nullopt;
}

bool KickSource::takeWarmJob(engine::RenderJob& job) noexcept {
    const std::lock_guard lock(mutex_);
    if (!waiting_ || underWay_ || std::chrono::steady_clock::now() < next_) return false;
    made_ = wanted_;
    waiting_ = false;
    underWay_ = true;
    begun_ = std::chrono::steady_clock::now();
    job = made_;
    return true;
}

void KickSource::jobDone(bool made) noexcept {
    const std::lock_guard lock(mutex_);
    const auto now = std::chrono::steady_clock::now();
    next_ = now + std::max<std::chrono::steady_clock::duration>(kPause, kPauseFactor * (now - begun_));
    if (made) {
        failed_ = saidFailed_ = false;
        return;
    }
    underWay_ = false; // nothing will come
    if (waiting_) return; // and something else is wanted by now
    if (wanted_.key == made_.key) {
        waiting_ = true;
        next_ = now + kRetry;
        failed_ = !std::exchange(saidFailed_, true);
    }
}

} // namespace km::ui
