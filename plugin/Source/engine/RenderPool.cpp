#include "engine/RenderPool.h"

#include "dsp/Denormals.h"
#include "engine/IdleWait.h"

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <pthread/qos.h>
#endif

namespace km::engine {

static_assert(RenderPool::kIdleWaitMs == IdleWait::kWaitMs);

namespace {
void stayInTheBackground() noexcept {
#if defined(_WIN32)
    (void)SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#elif defined(__APPLE__)
    (void)pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#endif
}
} // namespace

// Everything here is guarded by `mutex`, but for what a worker marks as its own.
struct RenderPool::Impl {
    using Clock = std::chrono::steady_clock;
    using Lock = std::unique_lock<std::mutex>;

    struct Worker {
        std::thread thread;
        RenderJob job;          ///< written under the mutex; while `rendering` it only gets read
        bool rendering = false; ///< others may wait for `job`
        // The thread's own.
        std::unique_ptr<ReferenceRenderer> renderer;
        std::vector<float> samples;
        bool scratch = false; ///< it has one of the two, or may have
        Clock::time_point lastJob{};
    };
    /// One start() of one client. A client that is started again gets a new one, so nothing that was under
    /// way for the old one can reach it.
    struct Registration {
        RenderClient* client;
        const Worker* waitsFor = nullptr; ///< the worker that renders the job taken last
        bool asked = false;               ///< that render was begun for this client
        CachedRender* held = nullptr;     ///< finished, until the queue has room for it

        [[nodiscard]] bool idle() const noexcept { return held == nullptr && waitsFor == nullptr; }
    };

    explicit Impl(Options o) : options(std::move(o)), table(std::make_shared<SampleTable>()) {}

    void run(Worker& me) noexcept;
    bool pass(Worker& me) noexcept;
    bool answered(Worker& me, Registration& r) noexcept;
    void deliver(Registration& to, SharedSamples* samples) noexcept;
    [[nodiscard]] SharedSamples* render(Worker& me) noexcept;
    void finish(Worker& me, SharedSamples* samples) noexcept;
    void freeScratch(Worker& me, Lock& lock) noexcept;

    const Options options;
    const std::shared_ptr<SampleTable> table; ///< has its own lock, taken after `mutex` where both are
    std::vector<std::unique_ptr<Worker>> workers; ///< does not change once the constructor is done

    std::mutex mutex; ///< never taken on the audio thread, never held during a render
    std::condition_variable wake; ///< threads that neither render nor lead sleep here
    std::vector<Registration> clients;
    std::size_t next = 0;     ///< the client whose turn it is
    std::size_t nextWarm = 0; ///< the same for pre-warm
    bool leading = false; ///< a thread waits for the next poll
    bool stopping = false;
    WaitPace pace;
    IdleWait idle; ///< the leader's
    std::uint64_t renders = 0, shared = 0, warmed = 0, polls = 0;
    int renderers = 0;
};

// ---- Threads ----

void RenderPool::Impl::run(Worker& me) noexcept {
    stayInTheBackground();
    const dsp::ScopedNoDenormals noDenormals;
    Lock lock(mutex);
    bool worked = false; // then it looks for more before it sleeps, whoever leads
    while (!stopping) {
        if (me.scratch && (clients.empty() || Clock::now() - me.lastJob >= options.keepRenderer)) {
            freeScratch(me, lock);
            continue;
        }
        if (clients.empty() || (leading && !worked)) {
            if (me.scratch) wake.wait_until(lock, me.lastJob + options.keepRenderer);
            else wake.wait(lock);
            continue;
        }
        worked = pass(me);
        if (worked) {
            if (!leading) wake.notify_one(); // the lead is free: another thread polls meanwhile
            lock.unlock();
            SharedSamples* const samples = render(me);
            lock.lock();
            finish(me, samples);
            lock.unlock();
            if (samples != nullptr) samples->release();
            lock.lock();
        } else if (!leading) {
            leading = true;
            const bool punctual = pace.nextIsPunctual();
            lock.unlock();
            idle.wait(punctual);
            lock.lock();
            leading = false;
        }
    }
    lock.unlock();
}

/// Looks after every client once, in turn, up to the first job that needs a render: that one is in me.job.
/// Notes nobody has played yet come after all others.
bool RenderPool::Impl::pass(Worker& me) noexcept {
    ++polls;
    if (options.onPass) options.onPass();
    for (std::size_t left = clients.size(); left > 0; --left) {
        Registration& r = clients[next];
        next = (next + 1) % clients.size();
        RenderHandoff& handoff = r.client->handoff();
        (void)handoff.freeRetired();
        if (r.held != nullptr) {
            pace.work();
            if (handoff.tryDeliver(r.held)) r.held = nullptr;
        }
        if (r.idle() && r.client->takeJob(me.job) && !answered(me, r)) return true;
    }
    for (std::size_t left = clients.size(); left > 0; --left) {
        Registration& r = clients[nextWarm];
        nextWarm = (nextWarm + 1) % clients.size();
        if (!r.idle() || !r.client->takeWarmJob(me.job) || answered(me, r)) continue;
        ++warmed;
        return true;
    }
    return false;
}

/// me.job was taken for r. False: this thread has to render it.
bool RenderPool::Impl::answered(Worker& me, Registration& r) noexcept {
    pace.work();
    if (SharedSamples* const samples = table->holdListed(me.job.key)) { // some instance has it
        deliver(r, samples);
        samples->release();
        ++shared;
        return true;
    }
    const auto same = std::find_if(workers.begin(), workers.end(), [&me](const auto& w) {
        return w->rendering && w->job.key == me.job.key;
    });
    r.asked = same == workers.end();
    r.waitsFor = r.asked ? &me : same->get();
    if (!r.asked) return true;
    me.rendering = true;
    if (!me.scratch) ++renderers;
    me.scratch = true;
    ++renders;
    return false;
}

void RenderPool::Impl::deliver(Registration& to, SharedSamples* samples) noexcept {
    CachedRender* const entry = samples != nullptr ? CachedRender::create(*samples) : nullptr;
    to.client->jobDone(entry != nullptr);
    // No room: a later pass tries again. Only the audio thread can make some.
    if (entry != nullptr && !to.client->handoff().tryDeliver(entry)) to.held = entry;
}

/// Without the lock. nullptr when it failed.
SharedSamples* RenderPool::Impl::render(Worker& me) noexcept {
    try {
        RenderReport report;
        bool made = false;
        if (options.render) {
            made = options.render(me.job, me.samples, report);
        } else {
            if (me.renderer == nullptr) me.renderer = std::make_unique<ReferenceRenderer>();
            // Default options: neither the ceiling nor the playback gain is in the key (D-495).
            made = me.renderer->render(me.job.effective, me.job.request, me.samples, &report);
        }
        if (!made) return nullptr;
        SharedSamples* const samples = SharedSamples::create(table, me.job.key, me.samples.size());
        if (samples == nullptr) return nullptr;
        std::copy(me.samples.begin(), me.samples.end(), samples->samples());
        samples->setSoundingFrames(static_cast<std::size_t>(report.soundingSamples));
        return samples;
    } catch (...) { // out of memory, perhaps half way through preparing: start from a new one next time
        me.renderer.reset();
        return nullptr;
    }
}

void RenderPool::Impl::finish(Worker& me, SharedSamples* samples) noexcept {
    me.rendering = false;
    me.lastJob = Clock::now();
    if (samples != nullptr) table->share(*samples);
    for (Registration& r : clients) {
        if (r.waitsFor != &me) continue;
        r.waitsFor = nullptr;
        if (samples != nullptr && !r.asked) ++shared;
        deliver(r, samples);
    }
}

void RenderPool::Impl::freeScratch(Worker& me, Lock& lock) noexcept {
    lock.unlock();
    me.renderer.reset();
    std::vector<float>().swap(me.samples); // = {} would keep the memory
    me.scratch = false;
    lock.lock();
    --renderers;
}

// ---- RenderPool ----

RenderPool::Options::Options() : cores(std::thread::hardware_concurrency()) {}

int RenderPool::sizeFor(unsigned cores) noexcept { return static_cast<int>(std::max(1u, cores / 4)); }

RenderPool::RenderPool(Options options) : impl_(std::make_unique<Impl>(std::move(options))) {
    Impl& p = *impl_;
    // All that may throw comes before the first thread, which would have to be joined.
    const auto size = static_cast<std::size_t>(sizeFor(p.options.cores));
    p.workers.reserve(size);
    for (std::size_t i = 0; i < size; ++i) p.workers.push_back(std::make_unique<Impl::Worker>());
    if (!p.idle.open()) p.workers.clear();
    const std::lock_guard lock(p.mutex); // no thread looks at the workers before all are there
    for (auto& worker : p.workers) {
        try {
            if (p.options.beforeThread) p.options.beforeThread();
            worker->thread = std::thread([&p, me = worker.get()] { p.run(*me); });
        } catch (...) { // no thread or no memory: the pool runs with the others
        }
    }
    std::erase_if(p.workers, [](const auto& worker) { return !worker->thread.joinable(); });
}

RenderPool::~RenderPool() {
    {
        const std::lock_guard lock(impl_->mutex);
        impl_->stopping = true;
    }
    impl_->wake.notify_all();
    impl_->idle.requestStop();
    for (auto& worker : impl_->workers) worker->thread.join();
}

std::shared_ptr<RenderPool> RenderPool::shared() {
    // It owns nothing, so unloading the module joins nothing (D-602). While the last owner joins the
    // threads of a pool, that pool cannot be found any more, and this makes a new one.
    static std::mutex mutex;
    static std::weak_ptr<RenderPool> current;
    const std::lock_guard lock(mutex);
    std::shared_ptr<RenderPool> pool = current.lock();
    if (pool == nullptr) {
        pool = std::make_shared<RenderPool>();
        current = pool;
    }
    return pool;
}

int RenderPool::threads() const noexcept { return static_cast<int>(impl_->workers.size()); }

bool RenderPool::add(RenderClient& client) noexcept {
    Impl& p = *impl_;
    if (p.workers.empty()) return false;
    const std::lock_guard lock(p.mutex);
    for (const auto& r : p.clients)
        if (r.client == &client) return false;
    try {
        p.clients.push_back({&client});
    } catch (...) {
        return false;
    }
    if (!p.leading) p.wake.notify_one();
    return true;
}

void RenderPool::remove(RenderClient& client) noexcept {
    Impl& p = *impl_;
    CachedRender* held = nullptr;
    {
        const std::lock_guard lock(p.mutex);
        const auto r = std::find_if(p.clients.begin(), p.clients.end(),
                                    [&client](const auto& c) { return c.client == &client; });
        if (r == p.clients.end()) return;
        held = r->held;
        const auto index = static_cast<std::size_t>(r - p.clients.begin());
        p.clients.erase(r);
        for (std::size_t* turn : {&p.next, &p.nextWarm}) {
            if (index < *turn) --*turn;
            if (*turn >= p.clients.size()) *turn = 0;
        }
        if (p.clients.empty()) p.wake.notify_all(); // they free their renderers
    }
    // No thread of the pool knows the client any more, and no audio callback runs (RenderExecutor::stop):
    // this thread stands in for both sides.
    CachedRender::destroy(held);
    client.handoff().releaseAll(client.cache());
}

RenderPool::Stats RenderPool::stats() noexcept {
    Impl& p = *impl_;
    const std::lock_guard lock(p.mutex);
    return {p.renders, p.shared, p.warmed, p.polls, p.renderers, p.table->listedBlocks(), p.clients.size()};
}

// ---- PooledExecutor ----

PooledExecutor::~PooledExecutor() {
    if (client_ != nullptr) stop(*client_);
}

bool PooledExecutor::start(RenderClient& client) noexcept {
    if (client_ != nullptr) return client_ == &client;
    try {
        const bool own = pool_ == nullptr;
        if (own) pool_ = RenderPool::shared();
        if (pool_->add(client)) {
            client_ = &client;
            return true;
        }
        if (own) pool_.reset(); // no thread could be made: a later start tries a new pool
    } catch (...) {             // no memory for a pool
    }
    return false;
}

void PooledExecutor::stop(RenderClient& client) noexcept {
    if (client_ != &client) return;
    pool_->remove(client);
    client_ = nullptr;
}

} // namespace km::engine
