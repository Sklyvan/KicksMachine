// km_automation_host: a small VST3 host that automates the built plugin while its window exists, and counts
// what the audio thread does meanwhile (P5-PAR-004 row 11, D-581). JUCE's VST3 wrapper hands host
// parameter changes to every parameter listener on the audio thread, before processBlock(), so neither the
// probe nor RealtimeSanitizer on processBlock() sees them.
//
//   km_automation_host PLUGIN.so [BLOCKS]
//   km_automation_host PLUGIN.so --offline
//   km_automation_host PLUGIN.so --points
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

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <pthread.h>
#include <random>
#include <string>
#include <thread>
#include <unistd.h>
#include <utility>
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

/// The automation of one parameter in one block: by default one point at sample 0.
struct Point final : Vst::IParamValueQueue {
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID, void** object) override {
        *object = nullptr;
        return kNoInterface;
    }
    Vst::ParamID PLUGIN_API getParameterId() override { return id; }
    int32 PLUGIN_API getPointCount() override { return more.empty() ? 1 : static_cast<int32>(more.size()); }
    tresult PLUGIN_API getPoint(int32 i, int32& offset, Vst::ParamValue& out) override {
        if (i < 0 || i >= getPointCount()) return kResultFalse;
        offset = more.empty() ? 0 : more[static_cast<std::size_t>(i)].first;
        out = more.empty() ? value : more[static_cast<std::size_t>(i)].second;
        return kResultTrue;
    }
    tresult PLUGIN_API addPoint(int32, Vst::ParamValue, int32&) override { return kResultFalse; }
    Vst::ParamID id = 0;
    double value = 0.0;
    std::vector<std::pair<int32, double>> more; ///< in place of the one point: offset and value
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
    int32 PLUGIN_API getEventCount() override { return used == 0 ? 0 : used + silent; }
    tresult PLUGIN_API getEvent(int32 i, Vst::Event& out) override {
        out = event;
        if (i < silent) out.noteOn.velocity = 0.0f;
        return kResultTrue;
    }
    tresult PLUGIN_API addEvent(Vst::Event&) override { return kResultFalse; }
    Vst::Event event{};
    int32 used = 0;
    int32 silent = 0; ///< as many notes of velocity 0 in front of it: note-offs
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

/// A song for one parameter: its curve as points on the time line, and notes. Played in blocks of any size; the
/// curve is cut at the blocks as the VST3 header describes it.
struct Song {
    Vst::ParamID id = 0;
    double before = 0.0;                             ///< the value up to the first point
    std::vector<std::pair<int, double>> points;      ///< sample and value, in order; straight lines between
    std::vector<int> notes;                          ///< samples, in order
    int silent = 0;                                  ///< note-offs in front of each
    int length = 0;

    [[nodiscard]] double at(int sample) const {
        double value = before;
        for (std::size_t i = 0; i < points.size(); ++i) {
            if (points[i].first <= sample) {
                value = points[i].second;
                continue;
            }
            if (i == 0) return before;
            const auto [x1, y1] = points[i - 1];
            const auto [x2, y2] = points[i];
            return y1 + (y2 - y1) * (sample - x1) / (x2 - x1);
        }
        return value;
    }
};

std::vector<float> playSong(Vst::IAudioProcessor& processor, const Song& song, int block, int32 mode = Vst::kOffline) {
    std::vector<float> left(static_cast<std::size_t>(block)), right(left.size()), heard;
    float* channels[] = {left.data(), right.data()};
    Vst::AudioBusBuffers out;
    out.numChannels = 2;
    out.channelBuffers32 = channels;
    Vst::ProcessContext context{};
    context.sampleRate = 48000.0;
    context.tempo = 150.0;
    context.state = Vst::ProcessContext::kTempoValid | Vst::ProcessContext::kPlaying;
    Changes automation;
    automation.points.resize(1);
    automation.points[0].id = song.id;
    Notes notes;
    notes.silent = song.silent;
    notes.event.type = Vst::Event::kNoteOnEvent;
    notes.event.noteOn.pitch = 33;
    notes.event.noteOn.velocity = 1.0f;
    notes.event.noteOn.noteId = -1;
    Vst::ProcessData data{};
    data.processMode = mode; // offline every kick is the stored one, so runs can be compared bit for bit
    data.symbolicSampleSize = Vst::kSample32;
    data.numOutputs = 1;
    data.outputs = &out;
    data.processContext = &context;
    data.inputParameterChanges = &automation;
    data.inputEvents = &notes;
    const auto process = [&](int n) {
        data.numSamples = n;
        if (processor.process(data) != kResultOk) give("a block is refused");
    };
    // The first value, and time for the last song to end.
    automation.used = 1;
    automation.points[0].more = {{0, song.before}};
    for (int i = 0; i < 4 * 48000 / block; ++i) {
        process(block);
        automation.used = 0;
    }
    for (int pos = 0; pos < song.length; pos += block) {
        const int n = std::min(block, song.length - pos), end = pos + n;
        auto& queue = automation.points[0].more;
        queue.clear();
        for (const auto& [sample, value] : song.points)
            if (sample >= pos && sample < end) queue.emplace_back(sample - pos, value);
        // A line that goes on after the block: its value at the last sample.
        if (song.at(end) != song.at(end - 1) && (queue.empty() || queue.back().first != n - 1))
            queue.emplace_back(n - 1, song.at(end - 1));
        automation.used = queue.empty() ? 0 : 1;
        notes.used = 0;
        for (const int note : song.notes) {
            if (note < pos || note >= end) continue;
            if (notes.used == 1) give("one note per block, please");
            notes.used = 1;
            notes.event.sampleOffset = note - pos;
        }
        process(n);
        heard.insert(heard.end(), left.begin(), left.begin() + n);
    }
    return heard;
}

/// Every note plays the values of its own sample, whatever the block size (P5-PAR-002).
int points(Vst::IAudioProcessor& processor, Vst::IEditController& controller) {
    int failed = 0;
    const auto check = [&](bool right, const std::string& what) {
        std::printf("%s: %s\n", right ? "ok" : "FAILED", what.c_str());
        if (!right) std::fprintf(stderr, "a note does not play the value of its own sample: %s\n", what.c_str());
        failed += right ? 0 : 1;
    };
    const auto idOf = [&](const std::string& wanted) {
        for (int32 i = 0; i < controller.getParameterCount(); ++i) {
            Vst::ParameterInfo info;
            if (controller.getParameterInfo(i, info) != kResultOk) continue;
            std::string title;
            for (int k = 0; k < 127 && info.title[k] != 0; ++k) title += static_cast<char>(info.title[k]);
            if (title == wanted) return info.id;
        }
        give(("no parameter " + wanted).c_str());
    };
    // One that shapes the kick. Not the gain: that one belongs to the running output.
    Song song;
    song.id = idOf("Fine Tune");
    constexpr double kOld = 0.25, kNew = 0.75;

    // The jump at sample 77 of a block of 128, a note on every side of it.
    constexpr int kJump = 128 * 8 + 77;
    song.length = 24000;
    const auto kickOf = [&](double value, int note) {
        Song still = song;
        still.points.clear();
        still.before = value;
        still.notes = {note};
        return playSong(processor, still, 128);
    };
    song.before = kOld;
    song.points = {{kJump - 1, kOld}, {kJump, kNew}};
    check(kickOf(kOld, kJump) != kickOf(kNew, kJump), "the two values can be told apart");
    for (const int offset : {0, 1, 40, 75, 76, 77, 78, 100, 127}) {
        song.notes = {128 * 8 + offset};
        const bool right = playSong(processor, song, 128) == kickOf(offset < 77 ? kOld : kNew, song.notes[0]);
        check(right, "jump at 77 of 128, note at " + std::to_string(offset) + (offset < 77 ? ", old value" : ", new value"));
    }

    // More note-offs on a note's sample than the plugin takes notes in a block.
    const auto alone = playSong(processor, song, 128);
    song.silent = 600;
    check(playSong(processor, song, 128) == alone, "a note after 600 note-offs is heard");
    song.silent = 0;

    // A parameter with steps, held half way between two of them: with points or without, one value.
    {
        constexpr double kHalf = 0.59375; // 4.5 semitones
        Song coarse;
        coarse.id = idOf("Tail Coarse");
        coarse.length = 24000;
        coarse.before = kHalf;
        coarse.notes = {128 * 8 + 40};
        const auto without = playSong(processor, coarse, 128);
        coarse.points = {{128 * 8 + 10, kHalf}, {128 * 8 + 20, kHalf}};
        const auto behind = playSong(processor, coarse, 128);
        coarse.points = {{128 * 8 + 10, kHalf}, {128 * 8 + 90, kHalf}};
        const auto between = playSong(processor, coarse, 128);
        coarse.before = 5.0 / 48.0 + 0.5;
        coarse.points.clear();
        check(playSong(processor, coarse, 128) != without, "4 and 5 semitones can be told apart");
        check(behind == without, "half way between two steps, a note behind the points");
        check(between == without, "half way between two steps, a note between the points");
        coarse.before = 0.5; // the default again
        playSong(processor, coarse, 128);
    }

    // The same in real time. There a kick is the live one or, once its render is made, the stored one, so it is
    // compared by distance: a wrong value is much further away than live is from stored.
    const auto distance = [](const std::vector<float>& a, const std::vector<float>& b) {
        double sum = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i) sum += (a[i] - b[i]) * static_cast<double>(a[i] - b[i]);
        return sum;
    };
    for (const int offset : {0, 40, 76, 77, 100}) {
        song.notes = {128 * 8 + offset};
        const auto heard = playSong(processor, song, 128, Vst::kRealtime);
        const double toOld = distance(heard, kickOf(kOld, song.notes[0])), toNew = distance(heard, kickOf(kNew, song.notes[0]));
        const bool right = offset < 77 ? 4.0 * toOld < toNew : 4.0 * toNew < toOld;
        check(right, "in real time, jump at 77 of 128, note at " + std::to_string(offset) + (offset < 77 ? ", old value" : ", new value"));
    }

    // Jumps and notes at random samples: the same song in every block size.
    std::minstd_rand random(20261226);
    const auto between = [&](int low, int high) { return low + static_cast<int>(random() % static_cast<unsigned>(high - low)); };
    song.points.clear();
    song.notes.clear();
    song.length = 96000;
    song.before = 0.5;
    double value = song.before;
    const auto jump = [&](int sample) {
        song.points.emplace_back(sample - 1, value);
        value = value < 0.5 ? 0.05 * between(11, 21) : 0.05 * between(0, 10);
        song.points.emplace_back(sample, value);
    };
    for (int note = 200; note < song.length - 3000; note += between(1100, 4000)) {
        song.notes.push_back(note);
        jump(note + between(2, 14));     // shares even a small block with the note
        jump(note + between(100, 1000)); // anywhere
    }
    const auto want = playSong(processor, song, 1);
    for (const int block : {16, 64, 128, 1024})
        check(playSong(processor, song, block) == want, "random jumps and notes, blocks of " + std::to_string(block) + " as blocks of 1");

    // A kick that already sounds: the gain is the one thing a host moves most. Old up to sample 76, new after 4/3 ms.
    {
        Song gain;
        gain.id = idOf("Master Gain");
        gain.length = 24000;
        gain.notes = {1000};
        constexpr double kFrom = 0.7, kTo = 0.4, kDefault = 0.8; // -6, -24 and 0 dB
        constexpr int kMove = 128 * 40 + 77;
        const auto steady = [&](double value) {
            gain.points.clear();
            gain.before = value;
            return playSong(processor, gain, 128);
        };
        const auto before = steady(kFrom), after = steady(kTo);
        const auto heard = static_cast<std::size_t>(kMove + static_cast<int>(processor.getLatencySamples()));
        gain.before = kFrom;
        gain.points = {{kMove - 1, kFrom}, {kMove, kTo}};
        for (const int block : {64, 128, 1024}) {
            const auto got = playSong(processor, gain, block);
            std::size_t first = 0;
            while (first < got.size() && got[first] == before[first]) ++first;
            check(first >= heard && first <= heard + 1, "blocks of " + std::to_string(block) + ", the gain of a sounding kick moves at its sample");
            check(std::equal(got.begin() + static_cast<std::ptrdiff_t>(heard + 64), got.end(), after.begin() + static_cast<std::ptrdiff_t>(heard + 64)),
                  "blocks of " + std::to_string(block) + ", and is the new one 64 samples later");
        }
        steady(kDefault);
    }
    std::fflush(nullptr);
    return failed == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) give("usage: km_automation_host PLUGIN.so [BLOCKS | --offline | --points]");
    const bool rendersOffline = argc > 2 && std::strcmp(argv[2], "--offline") == 0;
    const bool playsPoints = argc > 2 && std::strcmp(argv[2], "--points") == 0;
    const int blocks = argc > 2 && !rendersOffline && !playsPoints ? std::atoi(argv[2]) : 400;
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
    Vst::ProcessSetup setup{Vst::kRealtime, Vst::kSample32, playsPoints ? 1024 : kBlock, 48000.0};
    if (processor == nullptr || processor->setupProcessing(setup) != kResultOk) give("no audio processor");
    component->activateBus(Vst::kAudio, Vst::kOutput, 0, true);
    component->activateBus(Vst::kEvent, Vst::kInput, 0, true);
    component->setActive(true);
    processor->setProcessing(true);
    if (rendersOffline) _exit(offline(*component, *processor));
    if (playsPoints) _exit(points(*processor, *controller));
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
