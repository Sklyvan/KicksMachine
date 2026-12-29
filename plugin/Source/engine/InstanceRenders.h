#pragma once
// The stored renders of one engine and the way to new ones (P4-CCH-003, P4-CCH-004, D-470, D-530,
// D-532): the render cache, the handoff, the job mailbox and a reference renderer. The
// pool brings renderers of its own (P4-CCH-008): with it only an offline render makes the one here.
//
// A pool visits an instance only after tellWorker() (P4-CCH-008, Amendment 6). So whatever the audio side leaves
// for the worker, and a render it takes, has to set leftWork_.
//
//   audio thread:  request() -> mailbox (newest job wins) -> worker: takeJob() -> finished queue
//                  -> beginBlock() -> cache -> play()
//
// Never stale: a render is filed under the key made together with its values, and play() needs that
// whole key to be equal. A render that arrives late can only be found by the state it was made from.
//
// In flight: the worker starts no job before the audio thread has taken its last render, so at most one
// finished render waits outside the cache, however long the callbacks stop. `taken_` counts what
// beginBlock() took, so every render has to come from renderNext() or be told to jobDone(), also in tests.
//
// Pre-warm (P4-CCH-010, D-605): warm() -> a mailbox of its own -> takeWarmJob(), one note at a time, only
// when the pool has nothing else to do. giveUpWarming() ends it; the render under way still arrives.
//
// Dropping (restored state): dropAll() starts a new epoch. A job, a request and a render know theirs. One
// render at most is in flight, so when one of an older epoch arrives, nothing newer from the worker can be stored yet.
//
// Offline (P4-CCH-009, D-595): between two calls of the marked code the host's processing thread makes the
// render of the last miss itself with renderMissed(), and no job is posted. It works without a worker.

#include "dsp/Realtime.h"
#include "engine/RenderCache.h"
#include "engine/RenderExecutor.h"
#include "engine/RenderHandoff.h"
#include "engine/RenderJob.h"
#include "engine/TripleBuffer.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace km::engine {

class InstanceRenders final : private RenderClient {
public:
    /// The largest entry a job may make, header included: 9.5 s mono at 48 kHz, 2.4 s at 192 kHz. In real
    /// time a longer kick plays live, unless it was rendered offline and is still stored. It bounds what is in
    /// flight and the renderer's scratch: an offline render over it gives its scratch back at once.
    static constexpr std::size_t kMaxEntryBytes = std::size_t{7} * 256 * 1024;
    /// 48 kicks of 2 s at 48 kHz. Below the 32 MiB the cache may have: at 192 kHz the voice and the
    /// worker's renderer take 36 MB, and the plugin stays under 64 MB with its editor open (D-539).
    static constexpr std::size_t kCacheBytes = std::size_t{18} * 1024 * 1024;

    /// Null: serving() stays false and nothing else may be called.
    explicit InstanceRenders(RenderExecutor* executor) noexcept : executor_(executor) {}
    ~InstanceRenders() override { stop(); }

    // Off the audio thread, while no audio callback runs.
    void start() noexcept;
    /// Joins the worker and frees every render, those made offline too. No render may still be playing.
    void stop() noexcept;

    // Audio thread.
    /// A worker serves this engine.
    [[nodiscard]] bool serving() const noexcept KM_REALTIME { return serving_; }
    /// While set, request() posts nothing and keeps the miss for renderMissed().
    void setOffline(bool offline) noexcept KM_REALTIME { offline_ = offline; }
    /// beginBlock(), play() and request() may be called only while this is true.
    [[nodiscard]] bool usable() const noexcept KM_REALTIME { return serving_ || offline_; }
    /// Once per block, before the notes: takes finished renders, hands back retired ones.
    void beginBlock() noexcept KM_REALTIME;
    /// Room for the key of the next note, for play() and request(): request() then need not copy it.
    [[nodiscard]] RenderKey& nextKey() noexcept KM_REALTIME { return jobs_.writeBuffer().key; }
    /// The render stored under exactly this key, pinned until endPlay(); nullptr on a miss.
    [[nodiscard]] CachedRender* play(const RenderKey& key) noexcept KM_REALTIME;
    void endPlay(CachedRender* render) noexcept KM_REALTIME;
    /// Asks for the render of a kick of `frames` samples; true when a job was posted. Not posted: a kick
    /// over kMaxEntryBytes, and the state of the last job while that job is not settled.
    bool request(const RenderKey& key, const ParamValues& effective, const RenderRequest& request,
                 std::int64_t frames) noexcept KM_REALTIME;

    /// Drops every render: at once, what plays when it ends, and what is on its way when it arrives. Until
    /// the last one has gone, play() finds nothing and nothing is posted: dropping() is true. Offline that
    /// waits, for there no note may play live: what is left goes with the next block in real time.
    void dropAll() noexcept KM_REALTIME;
    [[nodiscard]] bool dropping() const noexcept KM_REALTIME { return dropping_ && !offline_; }
    /// The request to fill for warm(). number and epoch are not the caller's.
    [[nodiscard]] WarmRequest& nextWarmRequest() noexcept KM_REALTIME { return warmRequests_.writeBuffer(); }
    /// Asks for the renders of nextWarmRequest() in place of those asked for before.
    void warm() noexcept KM_REALTIME;
    /// At the end of every section inside the engine's gate, before it is left: tells the pool when the section
    /// left something for the worker. One store then, none otherwise.
    void tellWorker() noexcept KM_REALTIME {
        if (!leftWork_) return;
        leftWork_ = false;
        if (workFlag_ != nullptr) workFlag_->store(true, std::memory_order_release);
    }
    void giveUpWarming() noexcept KM_REALTIME { warmWanted_.store(0, std::memory_order_relaxed); }

    // The processing thread of an offline render, outside the marked code: allocates, frees, and waits for
    // a render that renderNext() is making.
    /// Makes and files the render the last note missed. False when the last note missed none, or when
    /// memory runs out.
    bool renderMissed() noexcept;

private:
    // RenderClient, the worker's side.
    CachedRender* renderNext() noexcept override;
    bool takeJob(RenderJob& job) noexcept override;
    bool takeWarmJob(RenderJob& job) noexcept override;
    void jobDone(bool made) noexcept override;
    const RenderJob* nextJob() noexcept; ///< in the worker's slot until the next call
    void useWorkFlag(std::atomic<bool>* flag) noexcept override { workFlag_ = flag; }
    RenderHandoff& handoff() noexcept override { return handoff_; }
    RenderCache& cache() noexcept override { return cache_; }
    CachedRender* render(const RenderJob& job) noexcept;
    /// One step of dropAll(), once per block until nothing is left.
    void dropStored() noexcept KM_REALTIME;
    void moveToSpent(CachedRender*& oversized) noexcept KM_REALTIME;
    void freeOversized() noexcept; ///< those that do not play; not in marked code
    void freeSpent() noexcept;     ///< any thread but the marked code

    RenderExecutor* const executor_;
    bool serving_ = false;
    RenderCache cache_{kCacheBytes};
    RenderHandoff handoff_;
    TripleBuffer<RenderJob> jobs_;
    TripleBuffer<WarmRequest> warmRequests_;

    // Audio thread.
    /// Of the key of the newest job. Two keys with one hash would only put off a request to the next note.
    std::optional<std::uint64_t> postedHash_;
    std::uint64_t posted_ = 0; ///< its number, 0: none yet
    std::uint64_t warmPosted_ = 0; ///< number of the newest warm request
    std::atomic<bool>* workFlag_ = nullptr; ///< the pool's, raised by tellWorker(); set while no callback runs
    bool leftWork_ = false; ///< this section left a job, a request or a render for the worker
    bool dropping_ = false;
    bool offline_ = false;
    bool missed_ = false; ///< the last note found no render, and the write slot of jobs_ is what it needs
    /// Offline renders the cache has no room for: at most one per player. A player that ends its render
    /// moves it to spent_, where the worker finds it, or the next offline render, or stop().
    std::array<CachedRender*, KickVoice::kNumCores> oversized_{};
    // Worker, and the processing thread offline: whoever holds the mutex. The marked code never does.
    std::mutex rendering_;
    std::unique_ptr<ReferenceRenderer> renderer_;
    std::vector<float> samples_;
    // Worker.
    std::uint64_t started_ = 0;  ///< number of the last job taken
    std::uint64_t finished_ = 0; ///< renders handed over
    std::uint64_t takenEpoch_ = 0; ///< of the job taken last
    std::size_t warmNext_ = 0, warmCount_ = 0; ///< the note of the warm request that comes next; how many it makes
    // Shared.
    std::array<std::atomic<CachedRender*>, KickVoice::kNumCores> spent_{}; ///< nobody plays them any more
    static_assert(std::atomic<CachedRender*>::is_always_lock_free);
    std::atomic<std::uint64_t> taken_{0};   ///< audio to worker: renders taken out of the finished queue
    std::atomic<std::uint64_t> settled_{0}; ///< worker to audio: last job that is over, its render taken
    std::atomic<std::uint64_t> warmWanted_{0}; ///< audio to worker: the warm request that counts, 0: none
    std::atomic<std::uint64_t> epoch_{0};      ///< audio to worker: calls of dropAll()
    std::atomic<std::uint64_t> arrivalEpoch_{0}; ///< worker to audio: of the one render in flight
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
};

} // namespace km::engine
