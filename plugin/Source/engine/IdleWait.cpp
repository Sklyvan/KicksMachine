#include "engine/IdleWait.h"

#include <chrono>
#include <thread>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION // headers before the Windows 10 1803 SDK
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#elif defined(__APPLE__)
#include <sys/event.h>
#include <unistd.h>
#elif defined(__linux__)
#include <cerrno>
#include <climits>
#include <ctime>
#include <linux/futex.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace km::engine {

#if defined(__APPLE__)
namespace {
constexpr uintptr_t kStopId = 1, kTimerId = 2;

/// A kqueue that knows the stop event, or -1 (no file descriptor left).
int openQueue() noexcept {
    const int queue = kqueue();
    if (queue < 0) return -1;
    struct kevent stop;
    EV_SET(&stop, kStopId, EVFILT_USER, EV_ADD, 0, 0, nullptr);
    if (kevent(queue, &stop, 1, nullptr, 0, nullptr) == 0) return queue;
    close(queue);
    return -1;
}

void closeQueue(int& queue) noexcept {
    if (queue >= 0) close(queue);
    queue = -1;
}
} // namespace
#endif

IdleWait::~IdleWait() {
    close();
#if defined(_WIN32)
    if (waitTimer_ != nullptr) CloseHandle(waitTimer_);
    if (stopEvent_ != nullptr) CloseHandle(stopEvent_);
#endif
}

bool IdleWait::open() noexcept {
    // No thread waits yet; creating it publishes what is set here.
    stop_.store(false, std::memory_order_relaxed);
#if defined(_WIN32)
    if (stopEvent_ == nullptr) stopEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr); // manual reset
    if (stopEvent_ == nullptr || !ResetEvent(stopEvent_)) return false;
    if (waitTimer_ == nullptr) // resets itself when it ends a wait
        waitTimer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                            TIMER_MODIFY_STATE | SYNCHRONIZE);
#elif defined(__APPLE__)
    if (queue_ < 0) queue_ = openQueue();
#elif defined(__linux__)
    stopWord_.store(0, std::memory_order_relaxed);
#endif
    return true;
}

void IdleWait::close() noexcept {
#if defined(__APPLE__)
    closeQueue(queue_);
#endif
}

#if defined(_WIN32)

void IdleWait::requestStop() noexcept {
    stop_.store(true, std::memory_order_release);
    (void)SetEvent(stopEvent_);
}

void IdleWait::wait(bool punctual) noexcept {
    // A timeout ends at the first clock tick after it, 10 to 25.6 ms from now with the default tick of
    // 15.6 ms. The timer ends it after 10 to 11 ms, without timeBeginPeriod in the process of the host.
    if (punctual && waitTimer_ != nullptr) {
        LARGE_INTEGER due;
        due.QuadPart = -10'000LL * kWaitMs; // relative, in units of 100 ns
        if (SetWaitableTimer(waitTimer_, &due, 0, nullptr, nullptr, FALSE)) {
            const HANDLE ends[] = {stopEvent_, waitTimer_};
            // Not INFINITE: should the timer never fire, the worker still polls.
            if (WaitForMultipleObjects(2, ends, FALSE, 4 * kWaitMs) != WAIT_FAILED) return;
        }
    }
    // The handle is valid while a worker runs, so this cannot fail; if it did, the loop must not spin.
    if (WaitForSingleObject(stopEvent_, kWaitMs) == WAIT_FAILED) Sleep(kWaitMs);
}

#elif defined(__linux__)

static_assert(sizeof(std::atomic<std::uint32_t>) == sizeof(std::uint32_t) &&
              std::atomic<std::uint32_t>::is_always_lock_free);

void IdleWait::requestStop() noexcept {
    stop_.store(true, std::memory_order_release);
    stopWord_.store(1, std::memory_order_release);
    (void)syscall(SYS_futex, &stopWord_, FUTEX_WAKE_PRIVATE, INT_MAX, nullptr, nullptr, 0);
}

void IdleWait::wait(bool /*punctual*/) noexcept {
    // One kernel call, as cheap as a sleep. The kernel compares the word before it sleeps, so a request
    // between the check of stop_ and this call is not missed.
    // A signal may end the wait early; that costs one more poll.
    timespec time{};
    static_assert(sizeof(time.tv_sec) == sizeof(long)); // what the raw call reads
    time.tv_nsec = kWaitMs * 1'000'000L;
    if (syscall(SYS_futex, &stopWord_, FUTEX_WAIT_PRIVATE, 0, &time, nullptr, 0) == 0) return;
    if (errno == ETIMEDOUT || errno == EAGAIN || errno == EINTR) return;
    std::this_thread::sleep_for(std::chrono::milliseconds(kWaitMs)); // the loop must not spin
}

#else

void IdleWait::requestStop() noexcept {
    {
        const std::lock_guard lock(mutex_);
        stop_.store(true, std::memory_order_release);
    }
#if defined(__APPLE__)
    if (queue_ >= 0) {
        struct kevent stop;
        EV_SET(&stop, kStopId, EVFILT_USER, 0, NOTE_TRIGGER, 0, nullptr);
        (void)kevent(queue_, &stop, 1, nullptr, 0, nullptr); // if it failed, the timer ends the wait
        return;
    }
#endif
    wake_.notify_one();
}

void IdleWait::wait(bool /*punctual*/) noexcept {
#if defined(__APPLE__)
    // Sets the timer and waits, in one call. NOTE_CRITICAL: "system does minimal timer coalescing". A
    // latency QoS policy would not help: the kernel does not use a stricter one for a background process.
    if (queue_ >= 0) {
        struct kevent timer, ended;
        EV_SET(&timer, kTimerId, EVFILT_TIMER, EV_ADD | EV_ONESHOT, NOTE_CRITICAL, kWaitMs, nullptr);
        const int count = kevent(queue_, &timer, 1, &ended, 1, nullptr);
        if (count > 0 && (ended.flags & EV_ERROR) == 0) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(kWaitMs)); // the loop must not spin
        return;
    }
#endif
    std::unique_lock lock(mutex_);
    wake_.wait_for(lock, std::chrono::milliseconds(kWaitMs),
                   [this] { return stop_.load(std::memory_order_relaxed); });
}

#endif

} // namespace km::engine
