#pragma once
// The background render threads of all instances in this module (P4-CCH-008, contract
// docs/contracts/P4-CCH-008.md, D-602 to D-604).
//
//   PooledExecutor (one per instance) --shared_ptr--> RenderPool: sizeFor(cores) threads
//
// One idle thread, the leader, polls every client each 10 ms; the audio thread wakes nobody. It takes a
// job, passes the lead on and renders a copy of the job with its own renderer. Whoever asks for the same key
// meanwhile, or while any instance holds the samples, gets the same samples.
//
// Clients are served in turn, one job each at a time. stop() does not wait for a render under way: its result
// is dropped, unless another client waits for it. The pool's mutex is never held during a render and never
// taken by the audio thread.
//
// Nobody but the executors owns the pool: the last one to go joins the threads. Never from DllMain.

#include "engine/ReferenceRenderer.h"
#include "engine/RenderExecutor.h"
#include "engine/RenderJob.h"
#include "engine/SharedSamples.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace km::engine {

class RenderPool {
public:
    static constexpr int kIdleWaitMs = 10;

    /// max(1, cores / 4); 0 cores: not known.
    [[nodiscard]] static int sizeFor(unsigned cores) noexcept;

    /// What tests replace; the plugin takes the defaults.
    struct Options {
        unsigned cores; ///< the machine's unless set
        /// Without one each thread uses a ReferenceRenderer of its own. May throw, false: failed. Several threads at once.
        std::function<bool(const RenderJob&, std::vector<float>&, RenderReport&)> render;
        /// Called before each thread is made; throwing is a thread that cannot be made.
        std::function<void()> beforeThread;
        /// A thread without a job for this long frees its renderer.
        std::chrono::milliseconds keepRenderer{30'000};
        /// Tests: called at the start of each pass, by the thread that makes it, under the pool's mutex. May
        /// not call the pool.
        std::function<void()> onPass;
        Options();
    };
    struct Stats {
        std::uint64_t renders = 0; ///< renders begun
        std::uint64_t shared = 0;  ///< jobs answered without one
        std::uint64_t warmed = 0;  ///< renders begun for notes nobody has played yet; part of `renders`
        std::uint64_t polls = 0;   ///< passes over all clients
        int renderers = 0;         ///< threads that hold a renderer or its buffer
        std::size_t blocks = 0;    ///< samples somebody holds
        std::size_t clients = 0;
    };

    explicit RenderPool(Options options = {});
    ~RenderPool(); ///< no client left; joins
    RenderPool(const RenderPool&) = delete;
    RenderPool& operator=(const RenderPool&) = delete;

    /// The pool of this module: the one there is, or a new one.
    [[nodiscard]] static std::shared_ptr<RenderPool> shared();

    [[nodiscard]] int threads() const noexcept; ///< that could be made
    /// Serves `client` from now on. False: no thread, no memory, or it is served already.
    bool add(RenderClient& client) noexcept;
    /// No thread touches `client` after this. What the pool held for it is destroyed.
    void remove(RenderClient& client) noexcept;
    [[nodiscard]] Stats stats() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

/// One instance's share of the pool, from its first start() to its destructor.
class PooledExecutor final : public RenderExecutor {
public:
    PooledExecutor() noexcept = default; ///< RenderPool::shared()
    explicit PooledExecutor(std::shared_ptr<RenderPool> pool) noexcept : pool_(std::move(pool)) {}
    ~PooledExecutor() override; ///< stops the client it still serves

    bool start(RenderClient& client) noexcept override; ///< false for a second client while one is served
    void stop(RenderClient& client) noexcept override;

private:
    std::shared_ptr<RenderPool> pool_;
    RenderClient* client_ = nullptr;
};

} // namespace km::engine
