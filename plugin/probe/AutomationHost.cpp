// km_automation_host: a small VST3 host that automates the built plugin while its window exists, and counts
// what the audio thread does meanwhile (P5-PAR-004 row 11, D-581). JUCE's VST3 wrapper hands host
// parameter changes to every parameter listener on the audio thread, before processBlock(), so neither the
// probe nor RealtimeSanitizer on processBlock() sees them.
//
//   km_automation_host PLUGIN.so [BLOCKS]
//   km_automation_host PLUGIN.so --offline
//
// Per case and parameter change: no allocation, no write to a descriptor, no lock another thread holds, and
// no more locks than JUCE's own three: one per process(), two per change. Exit 1 with a line on stderr
// otherwise, 2 when the plugin cannot be hosted. The report on stdout is for people. Linux with glibc only:
// malloc, the mutexes and write() are replaced here, and the plugin takes them from its host. No display is needed: the window
// is created, never attached.

#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivsthostapplication.h"
#include "pluginterfaces/vst/ivstmessage.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <pthread.h>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

namespace Steinberg {
DEF_CLASS_IID(IPlugFrame)
}
using namespace Steinberg;

namespace {

struct Counts {
    long allocations = 0, frees = 0, locks = 0, contended = 0, writes = 0;
};
Counts counts; // of the audio thread
thread_local bool watching = false;

} // namespace

extern "C" {
void* __libc_malloc(std::size_t);
void* __libc_calloc(std::size_t, std::size_t);
void* __libc_realloc(void*, std::size_t);
void __libc_free(void*);

void* malloc(std::size_t size) {
    if (watching) ++counts.allocations;
    return __libc_malloc(size);
}
void* calloc(std::size_t n, std::size_t size) {
    if (watching) ++counts.allocations;
    return __libc_calloc(n, size);
}
void* realloc(void* p, std::size_t size) {
    if (watching) ++counts.allocations;
    return __libc_realloc(p, size);
}
void free(void* p) {
    if (watching && p != nullptr) ++counts.frees;
    __libc_free(p);
}
int pthread_mutex_lock(pthread_mutex_t* mutex) {
    static const auto real = reinterpret_cast<int (*)(pthread_mutex_t*)>(dlsym(RTLD_NEXT, "pthread_mutex_lock"));
    if (!watching) return real(mutex);
    ++counts.locks;
    if (pthread_mutex_trylock(mutex) == 0) return 0;
    ++counts.contended;
    return real(mutex);
}
ssize_t write(int descriptor, const void* data, std::size_t size) {
    static const auto real = reinterpret_cast<ssize_t (*)(int, const void*, std::size_t)>(dlsym(RTLD_NEXT, "write"));
    if (watching) ++counts.writes;
    return real(descriptor, data, size);
}
}

namespace {

constexpr int kBlock = 128;

/// What the plugin asks its host for. Lives as long as the program.
struct HostApp final : Vst::IHostApplication, Vst::IComponentHandler {
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID id, void** object) override {
        *object = nullptr;
        if (FUnknownPrivate::iidEqual(id, Vst::IComponentHandler::iid)) *object = static_cast<Vst::IComponentHandler*>(this);
        if (FUnknownPrivate::iidEqual(id, Vst::IHostApplication::iid) || FUnknownPrivate::iidEqual(id, FUnknown::iid))
            *object = static_cast<Vst::IHostApplication*>(this);
        return *object != nullptr ? kResultOk : kNoInterface;
    }
    tresult PLUGIN_API getName(Vst::String128 name) override {
        name[0] = 'k';
        name[1] = 0;
        return kResultOk;
    }
    tresult PLUGIN_API createInstance(TUID, TUID, void** object) override {
        *object = nullptr;
        return kResultFalse;
    }
    tresult PLUGIN_API beginEdit(Vst::ParamID) override { return kResultOk; }
    tresult PLUGIN_API performEdit(Vst::ParamID, Vst::ParamValue) override { return kResultOk; }
    tresult PLUGIN_API endEdit(Vst::ParamID) override { return kResultOk; }
    tresult PLUGIN_API restartComponent(int32) override { return kResultOk; }
};

/// One automation point of one parameter.
struct Point final : Vst::IParamValueQueue {
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID, void** object) override {
        *object = nullptr;
        return kNoInterface;
    }
    Vst::ParamID PLUGIN_API getParameterId() override { return id; }
    int32 PLUGIN_API getPointCount() override { return 1; }
    tresult PLUGIN_API getPoint(int32, int32& offset, Vst::ParamValue& out) override {
        offset = 0;
        out = value;
        return kResultTrue;
    }
    tresult PLUGIN_API addPoint(int32, Vst::ParamValue, int32&) override { return kResultFalse; }
    Vst::ParamID id = 0;
    double value = 0.0;
};

struct Changes final : Vst::IParameterChanges {
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID, void** object) override {
        *object = nullptr;
        return kNoInterface;
    }
    int32 PLUGIN_API getParameterCount() override { return used; }
    Vst::IParamValueQueue* PLUGIN_API getParameterData(int32 i) override { return &points[static_cast<std::size_t>(i)]; }
    Vst::IParamValueQueue* PLUGIN_API addParameterData(const Vst::ParamID&, int32&) override { return nullptr; }
    std::vector<Point> points;
    int32 used = 0;
};

template <typename T> T* as(FUnknown* object) {
    void* found = nullptr;
    return object != nullptr && object->queryInterface(T::iid, &found) == kResultOk ? static_cast<T*>(found) : nullptr;
}

[[noreturn]] void give(const char* why) {
    std::fprintf(stderr, "km_automation_host: %s\n", why);
    std::fflush(nullptr);
    _exit(2);
}

/// `blocks` blocks in real time on a thread of their own, `changes` parameters changed before each.
Counts play(Vst::IAudioProcessor& processor, const std::vector<Vst::ParamID>& ids, int changes, int blocks) {
    Counts sum;
    std::thread audio([&] {
        float left[kBlock], right[kBlock];
        float* channels[] = {left, right};
        Vst::AudioBusBuffers out;
        out.numChannels = 2;
        out.channelBuffers32 = channels;
        Vst::ProcessContext context{};
        context.sampleRate = 48000.0;
        context.tempo = 150.0;
        context.state = Vst::ProcessContext::kTempoValid | Vst::ProcessContext::kPlaying;
        Changes automation;
        automation.points.resize(ids.size());
        Vst::ProcessData data{};
        data.processMode = Vst::kRealtime;
        data.symbolicSampleSize = Vst::kSample32;
        data.numSamples = kBlock;
        data.numOutputs = 1;
        data.outputs = &out;
        data.processContext = &context;
        data.inputParameterChanges = &automation;
        std::size_t next = 0;
        const auto fill = [&](int block, int count) {
            automation.used = count;
            for (int k = 0; k < count; ++k) {
                Point& point = automation.points[static_cast<std::size_t>(k)];
                point.id = ids[next++ % ids.size()];
                point.value = 0.1 + 0.008 * ((block * 7 + k * 3) % 101);
            }
        };
        // The first change of a thread is not counted: glibc makes room for JUCE's thread_local then.
        fill(-1, 1);
        processor.process(data);
        auto due = std::chrono::steady_clock::now();
        for (int i = 0; i < blocks; ++i) {
            fill(i, changes);
            counts = {};
            watching = true;
            processor.process(data);
            watching = false;
            sum.allocations += counts.allocations;
            sum.frees += counts.frees;
            sum.locks += counts.locks;
            sum.contended += counts.contended;
            sum.writes += counts.writes;
            due += std::chrono::microseconds(2667);
            std::this_thread::sleep_until(due);
        }
    });
    audio.join();
    return sum;
}

/// The notes of one block.
struct Notes final : Vst::IEventList {
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID, void** object) override {
        *object = nullptr;
        return kNoInterface;
    }
    int32 PLUGIN_API getEventCount() override { return used; }
    tresult PLUGIN_API getEvent(int32, Vst::Event& out) override {
        out = event;
        return kResultTrue;
    }
    tresult PLUGIN_API addEvent(Vst::Event&) override { return kResultFalse; }
    Vst::Event event{};
    int32 used = 0;
};

/// Three seconds from a note at sample 0, as fast as it goes.
std::vector<float> kick(Vst::IAudioProcessor& processor, int32 mode, int16 pitch) {
    std::vector<float> heard;
    float left[kBlock], right[kBlock];
    float* channels[] = {left, right};
    Vst::AudioBusBuffers out;
    out.numChannels = 2;
    out.channelBuffers32 = channels;
    Vst::ProcessContext context{};
    context.sampleRate = 48000.0;
    context.tempo = 150.0;
    context.state = Vst::ProcessContext::kTempoValid | Vst::ProcessContext::kPlaying;
    Notes notes;
    notes.event.type = Vst::Event::kNoteOnEvent;
    notes.event.noteOn.pitch = pitch;
    notes.event.noteOn.velocity = 1.0f;
    notes.event.noteOn.noteId = -1;
    Vst::ProcessData data{};
    data.processMode = mode;
    data.symbolicSampleSize = Vst::kSample32;
    data.numSamples = kBlock;
    data.numOutputs = 1;
    data.outputs = &out;
    data.processContext = &context;
    data.inputEvents = &notes;
    for (int i = 0; i < 3 * 48000 / kBlock; ++i) {
        notes.used = i == 0 ? 1 : 0;
        if (processor.process(data) != kResultOk) give("a block is refused");
        heard.insert(heard.end(), left, left + kBlock);
    }
    return heard;
}

/// The first note of a state, and the same note once the background render has had its time.
struct Twice {
    std::vector<float> first, later;
};
Twice twice(Vst::IAudioProcessor& processor, int32 mode, int16 pitch) {
    Twice t;
    t.first = kick(processor, mode, pitch);
    for (int i = 0; i < 20; ++i) { // blocks take the finished render; the kicks have ended
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        t.later = kick(processor, Vst::kRealtime, pitch);
        if (mode == Vst::kRealtime && t.later != t.first) break;
    }
    return t;
}

/// process() with kOffline (P4-CCH-009 row 12): the first note is the stored kick already.
int offline(Vst::IComponent& component, Vst::IAudioProcessor& processor) {
    int failed = 0;
    const auto check = [&](bool right, const char* what) {
        std::printf("%s: %s\n", right ? "ok" : "FAILED", what);
        if (!right) std::fprintf(stderr, "offline: %s\n", what);
        failed += right ? 0 : 1;
    };
    const uint32 latency = processor.getLatencySamples();
    const Twice live = twice(processor, Vst::kRealtime, 29);
    check(live.first != live.later, "in real time the first note is live and a later one stored");
    const Twice flagged = twice(processor, Vst::kOffline, 31); // told in process() only
    check(flagged.first == flagged.later, "told in process(): the first note is the stored kick");
    processor.setProcessing(false);
    component.setActive(false);
    Vst::ProcessSetup setup{Vst::kOffline, Vst::kSample32, kBlock, 48000.0};
    if (processor.setupProcessing(setup) != kResultOk) give("no offline processing");
    component.setActive(true);
    processor.setProcessing(true);
    check(kick(processor, Vst::kOffline, 31) == flagged.later, "after setupProcessing(): the first note is the stored kick");
    check(processor.getLatencySamples() == latency, "the latency does not change");
    std::fflush(nullptr);
    return failed == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) give("usage: km_automation_host PLUGIN.so [BLOCKS | --offline]");
    const bool rendersOffline = argc > 2 && std::strcmp(argv[2], "--offline") == 0;
    const int blocks = argc > 2 && !rendersOffline ? std::atoi(argv[2]) : 400;
    if (blocks < 1) give("no blocks to play");
    void* library = dlopen(argv[1], RTLD_NOW);
    if (library == nullptr) give(dlerror());
    const auto enter = reinterpret_cast<bool (*)(void*)>(dlsym(library, "ModuleEntry"));
    const auto getFactory = reinterpret_cast<IPluginFactory* (*) ()>(dlsym(library, "GetPluginFactory"));
    if (enter == nullptr || getFactory == nullptr || !enter(library)) give("not a VST3 module");

    static HostApp app;
    FUnknown* const context = static_cast<Vst::IHostApplication*>(&app);
    IPluginFactory* factory = getFactory();
    Vst::IComponent* component = nullptr;
    for (int32 i = 0; i < factory->countClasses() && component == nullptr; ++i) {
        PClassInfo info;
        if (factory->getClassInfo(i, &info) == kResultOk && std::strcmp(info.category, kVstAudioEffectClass) == 0)
            factory->createInstance(info.cid, Vst::IComponent::iid, reinterpret_cast<void**>(&component));
    }
    if (component == nullptr || component->initialize(context) != kResultOk) give("no component");
    Vst::IEditController* controller = nullptr;
    TUID id;
    if (component->getControllerClassId(id) == kResultOk)
        factory->createInstance(id, Vst::IEditController::iid, reinterpret_cast<void**>(&controller));
    if (controller == nullptr || controller->initialize(context) != kResultOk) give("no controller");
    controller->setComponentHandler(&app);
    auto* const one = as<Vst::IConnectionPoint>(component);
    auto* const other = as<Vst::IConnectionPoint>(controller);
    if (one == nullptr || other == nullptr) give("component and controller cannot be connected");
    one->connect(other);
    other->connect(one);
    auto* const processor = as<Vst::IAudioProcessor>(component);
    Vst::ProcessSetup setup{Vst::kRealtime, Vst::kSample32, kBlock, 48000.0};
    if (processor == nullptr || processor->setupProcessing(setup) != kResultOk) give("no audio processor");
    component->activateBus(Vst::kAudio, Vst::kOutput, 0, true);
    component->activateBus(Vst::kEvent, Vst::kInput, 0, true);
    component->setActive(true);
    processor->setProcessing(true);
    if (rendersOffline) _exit(offline(*component, *processor));
    std::vector<Vst::ParamID> ids;
    for (int32 i = 0; i < controller->getParameterCount(); ++i) {
        Vst::ParameterInfo info;
        if (controller->getParameterInfo(i, info) == kResultOk && (info.flags & Vst::ParameterInfo::kCanAutomate) != 0 &&
            (info.flags & (Vst::ParameterInfo::kIsBypass | Vst::ParameterInfo::kIsProgramChange)) == 0)
            ids.push_back(info.id);
    }
    if (ids.empty()) give("no parameter to automate");

    // JUCE's own message thread serves the window: no frame offers it a run loop.
    IPlugView* view = nullptr;
    int failed = 0;
    const int all = static_cast<int>(ids.size());
    std::printf("%zu parameters, %d blocks of %d samples per case\n", ids.size(), blocks, kBlock);
    for (const char* window : {"no window", "window", "window closed"}) {
        if (std::strcmp(window, "window") == 0) {
            view = controller->createView(Vst::ViewType::kEditor);
            if (view == nullptr) give("no editor");
        } else if (view != nullptr) {
            view->release();
            view = nullptr;
        }
        for (const int changes : {0, 1, all}) {
            const Counts n = play(*processor, ids, changes, blocks);
            // JUCE's own, window or not: its callback lock, and two listener locks per value that differs.
            const long most = blocks * (1L + 2L * changes);
            const bool fine = n.allocations == 0 && n.frees == 0 && n.writes == 0 && n.contended == 0 && n.locks <= most;
            char line[256];
            std::snprintf(line, sizeof line, "%-13s %3d changes per block: %ld allocations, %ld frees, %ld writes, %ld locks, %ld contended",
                          window, changes, n.allocations, n.frees, n.writes, n.locks, n.contended);
            std::puts(line);
            if (!fine) std::fprintf(stderr, "automation is not real-time safe: %s\n", line);
            failed += fine ? 0 : 1;
        }
    }
    std::fflush(nullptr);
    _exit(failed == 0 ? 0 : 1);
}
