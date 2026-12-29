#include "engine/InstanceRenders.h"

#include "engine/KickLength.h"

#include <algorithm>

namespace km::engine {

void InstanceRenders::start() noexcept {
    if (executor_ != nullptr) serving_ = executor_->start(*this);
}

void InstanceRenders::stop() noexcept {
    missed_ = false;
    freeOversized();
    if (serving_) executor_->stop(*this);
    else handoff_.releaseAll(cache_); // offline renders without a worker
    serving_ = false;
    // No worker any more: this thread stands in for both sides. A job nobody took belongs to the past.
    (void)jobs_.acquire();
    posted_ = started_ = finished_ = 0;
    taken_.store(0, std::memory_order_relaxed);
    settled_.store(0, std::memory_order_relaxed);
    giveUpWarming();
    leftWork_ = false;
    dropping_ = false;
    // A deactivated plugin keeps neither the renderer (23 MB at 192 kHz) nor its output.
    renderer_.reset();
    std::vector<float>().swap(samples_); // = {} would keep the memory
}

// ---- Audio thread ----

void InstanceRenders::beginBlock() noexcept KM_REALTIME {
    leftWork_ = leftWork_ || handoff_.retiredWaiting() > 0; // drain() hands them back
    const std::size_t arrivals = handoff_.drain(cache_);
    if (dropping()) dropStored();
    if (arrivals == 0) return;
    leftWork_ = true; // room for the next render, and perhaps evicted ones
    // The render was popped, so its epoch can be read; the worker writes the next one only after taken_.
    if (arrivalEpoch_.load(std::memory_order_relaxed) != epoch_.load(std::memory_order_relaxed))
        handoff_.retireStored(cache_);
    taken_.fetch_add(arrivals, std::memory_order_release);
}

void InstanceRenders::dropAll() noexcept KM_REALTIME {
    epoch_.fetch_add(1, std::memory_order_release);
    giveUpWarming(); // but missed_ stays: a note may have started with the new state already (PresetLoader)
    postedHash_.reset(); // the same render may be asked for again
    dropping_ = true;
    leftWork_ = true;
    dropStored();
}

void InstanceRenders::dropStored() noexcept KM_REALTIME {
    handoff_.retireStored(cache_);
    bool left = cache_.size() > 0;
    for (CachedRender*& render : oversized_) {
        if (render != nullptr && render->pins() == 0) moveToSpent(render);
        left = left || render != nullptr;
    }
    dropping_ = left;
}

void InstanceRenders::warm() noexcept KM_REALTIME {
    WarmRequest& request = warmRequests_.writeBuffer();
    request.number = ++warmPosted_;
    request.epoch = epoch_.load(std::memory_order_relaxed);
    warmRequests_.publish();
    warmWanted_.store(warmPosted_, std::memory_order_release);
    leftWork_ = true;
}

CachedRender* InstanceRenders::play(const RenderKey& key) noexcept KM_REALTIME {
    missed_ = false;
    if (dropping()) return nullptr;
    CachedRender* render = cache_.find(key);
    for (std::size_t i = 0; render == nullptr && i < oversized_.size(); ++i)
        if (oversized_[i] != nullptr && oversized_[i]->key() == key) render = oversized_[i];
    if (render != nullptr) cache_.pin(render);
    return render;
}

void InstanceRenders::endPlay(CachedRender* render) noexcept KM_REALTIME {
    cache_.unpin(render);
    if (render->pins() > 0) return;
    const auto place = std::find(oversized_.begin(), oversized_.end(), render);
    if (place != oversized_.end()) moveToSpent(*place);
}

void InstanceRenders::moveToSpent(CachedRender*& oversized) noexcept KM_REALTIME {
    for (auto& spent : spent_) {
        // Only code inside the engine's gate fills a place. One is always free: every offline render empties
        // spent_ first, and oversized_ holds at most as many as there are places.
        if (spent.load(std::memory_order_relaxed) != nullptr) continue;
        spent.store(oversized, std::memory_order_release);
        oversized = nullptr;
        leftWork_ = true;
        return;
    }
}

bool InstanceRenders::request(const RenderKey& key, const ParamValues& effective, const RenderRequest& request,
                              std::int64_t frames) noexcept KM_REALTIME {
    RenderJob& job = jobs_.writeBuffer();
    if (offline_) { // of any length: the caller renders it now, from the slot, for nothing is posted meanwhile
        missed_ = true;
        if (&key != &job.key) job.key = key;
        job.effective = effective;
        job.request = request;
        return false;
    }
    if (dropping()) return false;
    if (CachedRender::bytesFor(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 1) > kMaxEntryBytes)
        return false;
    if (posted_ != 0 && settled_.load(std::memory_order_acquire) != posted_ && key.hash == postedHash_) return false;
    postedHash_ = key.hash;
    job.number = ++posted_;
    if (&key != &job.key) job.key = key;
    job.effective = effective;
    job.request = request;
    job.epoch = epoch_.load(std::memory_order_relaxed);
    jobs_.publish();
    leftWork_ = true;
    return true;
}

// ---- Offline ----

bool InstanceRenders::renderMissed() noexcept {
    if (!missed_) return false;
    missed_ = false;
    freeOversized();
    if (!serving_) (void)handoff_.freeRetired(); // no worker does it
    CachedRender* entry = nullptr;
    {
        const std::lock_guard lock(rendering_);
        entry = render(jobs_.writeBuffer());
        if (CachedRender::bytesFor(samples_.size(), 1) > kMaxEntryBytes) { // several times the entry
            renderer_.reset();
            std::vector<float>().swap(samples_);
        }
    }
    if (entry == nullptr) return false;
    RetiredList out;
    const auto result = cache_.insert(entry, out);
    if (result == RenderCache::InsertResult::TooLarge || result == RenderCache::InsertResult::NoRoom) {
        out.popFront(); // the new entry, the only one there
        // The note that waits for this one holds a player, so at most two others are in use and a place is
        // free. The branch below is for an engine that breaks that rule.
        const auto place = std::find(oversized_.begin(), oversized_.end(), nullptr);
        if (place == oversized_.end()) {
            CachedRender::destroy(entry);
            return false;
        }
        *place = entry;
    }
    while (CachedRender* evicted = out.popFront()) CachedRender::destroy(evicted);
    return true;
}

void InstanceRenders::freeSpent() noexcept {
    for (auto& spent : spent_) CachedRender::destroy(spent.exchange(nullptr, std::memory_order_acquire));
}

void InstanceRenders::freeOversized() noexcept {
    freeSpent();
    for (CachedRender*& entry : oversized_) {
        if (entry == nullptr || entry->pins() > 0) continue;
        CachedRender::destroy(entry);
        entry = nullptr;
    }
}

// ---- Worker ----

const RenderJob* InstanceRenders::nextJob() noexcept {
    freeSpent();
    if (taken_.load(std::memory_order_acquire) != finished_) return nullptr; // one render in flight
    settled_.store(started_, std::memory_order_release);
    if (!jobs_.acquire()) return nullptr;
    const RenderJob& job = jobs_.readBuffer(); // this thread's own slot until the next acquire()
    started_ = job.number;
    takenEpoch_ = job.epoch;
    if (job.epoch == epoch_.load(std::memory_order_acquire)) return &job;
    jobDone(false); // asked for before dropAll()
    return nullptr;
}

bool InstanceRenders::takeJob(RenderJob& job) noexcept {
    const RenderJob* const next = nextJob();
    if (next != nullptr) job = *next;
    return next != nullptr;
}

bool InstanceRenders::takeWarmJob(RenderJob& job) noexcept {
    const std::uint64_t wanted = warmWanted_.load(std::memory_order_acquire);
    if (wanted == 0 || taken_.load(std::memory_order_acquire) != finished_) return false;
    const bool fresh = warmRequests_.acquire();
    const WarmRequest& request = warmRequests_.readBuffer();
    if (fresh) {
        // All its kicks are equally long. So it is known before the first render how many there will be: none
        // over kMaxEntryBytes, and no more than the cache holds.
        const std::int64_t frames = kickLengthSamples(request.effective.quantised(), request.bpm, request.sampleRate);
        const std::size_t bytes = CachedRender::bytesFor(static_cast<std::size_t>(frames), 1);
        warmNext_ = 0;
        warmCount_ = bytes == 0 || bytes > kMaxEntryBytes ? 0 : std::min(request.count, kCacheBytes / bytes);
    }
    if (request.number != wanted || warmNext_ >= warmCount_) return false;
    const auto [note, velocity] = request.notes[warmNext_++];
    makeRenderKey(request.effective,
                  {note, velocity, request.sampleRate, dsp::RenderQuality::Reference, request.bpm, request.curvesHash},
                  job.key);
    job.number = 0;
    job.effective = request.effective;
    job.request = {note, velocity, request.bpm, request.sampleRate};
    job.epoch = takenEpoch_ = request.epoch;
    return true;
}

void InstanceRenders::jobDone(bool made) noexcept {
    if (made) {
        arrivalEpoch_.store(takenEpoch_, std::memory_order_relaxed); // the queue hands it over with the render
        ++finished_;
    } else settled_.store(started_, std::memory_order_release); // nothing will arrive: it may be asked for again
}

CachedRender* InstanceRenders::renderNext() noexcept {
    const RenderJob* const job = nextJob();
    if (job == nullptr) return nullptr;
    CachedRender* entry = nullptr;
    {
        const std::lock_guard lock(rendering_);
        entry = render(*job);
    }
    jobDone(entry != nullptr);
    return entry;
}

CachedRender* InstanceRenders::render(const RenderJob& job) noexcept {
    try {
        if (renderer_ == nullptr) renderer_ = std::make_unique<ReferenceRenderer>();
        // Default options: neither the ceiling nor the playback gain is in the key (D-495).
        RenderReport report;
        if (!renderer_->render(job.effective, job.request, samples_, &report)) return nullptr;
        CachedRender* const entry = CachedRender::create(job.key, samples_.size(), 1);
        if (entry == nullptr) return nullptr;
        std::copy(samples_.begin(), samples_.end(), entry->samples());
        entry->setSoundingFrames(static_cast<std::size_t>(report.soundingSamples));
        return entry;
    } catch (...) { // out of memory, perhaps half way through preparing: start from a new one next time
        renderer_.reset();
        return nullptr;
    }
}

} // namespace km::engine
