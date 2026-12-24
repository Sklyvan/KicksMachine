// Planted real-time violations (P4-CI-001 rows 3 and 4): `rt_probe MODE WHERE`.
//   MODE   clean | malloc | new | vector-growth | free | delete | mutex | fwrite | sleep
//          engine   (WHERE inside, Linux) the built KickEngine::processBlock() writes to a protected page, and
//                   the handler of that fault allocates: an allocation inside the real function, which
//                   nothing in the engine has to be changed for
//   WHERE  inside   in a KM_REALTIME function and an audio scope: RTSan or the allocation guard must end
//                   the process
//          before, after   on the same thread, next to a clean call of that function
//          thread   on a second thread while the first is inside it
// tests/CMakeLists.txt registers what each build can see; the other modes run without a complaint there.

#include "dsp/Realtime.h"
#include "engine/AudioThreadGuard.h"
#include "engine/HostParams.h"
#include "engine/KickEngine.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string_view>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <csignal>
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace {

void* volatile gSink = nullptr; // keeps the compiler from dropping an allocation nobody reads

struct Things {
    void* fromMalloc = std::malloc(64);
    int* fromNew = new int(1);
    std::vector<int> full = std::vector<int>(16);
    std::mutex mutex;
    std::FILE* file = std::tmpfile();
    std::atomic<bool> inside{false}, leave{false};
};

/// False for a mode it does not know. What it allocates is left to the end of the process.
KM_NOINLINE bool violate(std::string_view mode, Things& t) noexcept {
    if (mode == "clean") return true;
    if (mode == "malloc") gSink = std::malloc(64);
    else if (mode == "new") gSink = new int(2);
    else if (mode == "vector-growth") {
        t.full.resize(t.full.capacity()); // no growth yet
        t.full.push_back(1);
    } else if (mode == "free") std::free(t.fromMalloc);
    else if (mode == "delete") delete t.fromNew;
    else if (mode == "mutex") {
        const std::lock_guard lock(t.mutex);
        gSink = &t;
    } else if (mode == "fwrite") return t.file != nullptr && std::fwrite("x", 1, 1, t.file) == 1;
    else if (mode == "sleep") std::this_thread::sleep_for(std::chrono::milliseconds(1));
    else return false;
    return true;
}

KM_NOINLINE bool audioCall(std::string_view mode, Things& t) noexcept KM_REALTIME {
    KM_AUDIO_SCOPE;
    return violate(mode, t);
}

/// Stays inside until it is told to leave.
KM_NOINLINE void waitInside(Things& t) noexcept KM_REALTIME {
    KM_AUDIO_SCOPE;
    t.inside = true;
    while (!t.leave) {}
}

#if defined(__linux__)
/// Only returns when it cannot set up: the handler ends the process, with 0 when nobody stopped it.
void violateInsideTheEngine() {
    km::engine::KickEngine engine;
    const std::vector<float> values(km::engine::hostParams().size(), 0.0f);
    void* page = ::mmap(nullptr, 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (page == MAP_FAILED || !engine.prepare(48000.0, 64)) return;
    struct sigaction action {};
    action.sa_handler = [](int) {
        gSink = std::malloc(64);
        ::_exit(0);
    };
    if (::sigaction(SIGSEGV, &action, nullptr) != 0) return;
    engine.processBlock(static_cast<float*>(page), 64, values.data(), 150.0, nullptr, 0);
}
#endif

} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const std::string_view mode = argv[1], where = argv[2];
#if defined(__linux__)
    if (mode == "engine" && where == "inside") {
        violateInsideTheEngine();
        return 2;
    }
#endif
    Things things;
    bool known = false;
    if (where == "inside") {
        known = audioCall(mode, things);
    } else if (where == "before") {
        known = violate(mode, things) && audioCall("clean", things);
    } else if (where == "after") {
        known = audioCall("clean", things) && violate(mode, things);
    } else if (where == "thread") {
        std::thread other([&] {
            while (!things.inside) {}
            known = violate(mode, things);
            things.leave = true;
        });
        waitInside(things);
        other.join();
    }
    return known ? 0 : 2;
}
