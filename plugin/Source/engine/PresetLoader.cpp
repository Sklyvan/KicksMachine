#include "engine/PresetLoader.h"

#include "engine/HostParams.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace km::engine {

namespace {
/// As KickEngine::collectNotes() reads it.
bool isNoteOn(const MidiEvent& e) noexcept KM_REALTIME {
    return (e.status & 0xF0u) == 0x90u && e.data1 <= 127 && e.data2 > 0 && e.data2 <= 127;
}
} // namespace

PresetLoader::PresetLoader(KickEngine& engine) : engine_(engine) {
    const auto list = hostParams();
    hostCount_ = std::min(list.size(), hostIndex_.size());
    for (std::size_t i = 0; i < hostCount_; ++i) hostIndex_[i] = list[i].index;
}

// ---- Loading side ----

bool PresetLoader::load(const EngineSnapshot& snapshot, const float* hostValuesNow) {
    return handOver(snapshot, hostValuesNow, nullptr);
}

bool PresetLoader::restore(const EngineSnapshot& snapshot, const float* hostValuesNow, const RecentNotes& recent) {
    return handOver(snapshot, hostValuesNow, &recent);
}

bool PresetLoader::loaded() {
    const std::lock_guard<std::mutex> lock(mutex_);
    return lastLoad_.generation > 0;
}

RecentNotes PresetLoader::recentNotes() {
    const std::lock_guard<std::mutex> lock(recentMutex_);
    return forgotten_.load(std::memory_order_acquire) < restores_ ? restored_ : engine_.recentNotes();
}

bool PresetLoader::handOver(const EngineSnapshot& snapshot, const float* hostValuesNow, const RecentNotes* recent) {
    const std::lock_guard<std::mutex> lock(mutex_);
    // Sequentially consistent on both sides: either this thread sees the running block and waits for its
    // end, or that block sees the announcement.
    loading_.store(true, std::memory_order_seq_cst);
    const std::uint64_t running = blocks_.load(std::memory_order_seq_cst);
    if (running % 2 == 1) {
        auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
        while (blocks_.load(std::memory_order_seq_cst) == running) {
            const auto now = std::chrono::steady_clock::now();
            if (offline_.load(std::memory_order_seq_cst)) deadline = now + std::chrono::seconds(1);
            if (now > deadline) {
                loading_.store(false, std::memory_order_seq_cst);
                return false;
            }
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    }
    announce(snapshot, hostValuesNow, recent); // first: whoever finds the snapshot in the engine finds this too
    engine_.publish(snapshot);
    published_.store(lastLoad_.generation, std::memory_order_seq_cst);
    loading_.store(false, std::memory_order_seq_cst);
    return true;
}

void PresetLoader::announce(const EngineSnapshot& snapshot, const float* hostValuesNow, const RecentNotes* recent) {
    Loads& loads = loads_.writeBuffer();
    loads.previous = lastLoad_;
    ++lastLoad_.generation;
    lastLoad_.values = snapshot.values;
    lastLoad_.macros = snapshot.macros;
    std::copy_n(hostValuesNow, hostCount_, lastLoad_.hostBefore.begin());
    if (recent != nullptr) {
        const std::lock_guard<std::mutex> lock(recentMutex_);
        restores_ = ++lastLoad_.restores;
        restored_ = lastLoad_.recent = *recent;
    }
    loads.newest = lastLoad_;
    loads_.publish();
}

void PresetLoader::hostValuesWritten() noexcept {
    const std::lock_guard<std::mutex> lock(mutex_);
    written_.store(lastLoad_.generation, std::memory_order_release);
}

// ---- Audio thread ----

void PresetLoader::firstHostValues(const State& state, const float* hostValues,
                                   HostArray& out) const noexcept KM_REALTIME {
    const bool written = writtenSeen_ >= state.generation;
    for (std::size_t i = 0; i < hostCount_; ++i) {
        const bool moved = hostValues[i] != state.hostBefore[i];
        out[i] = written || moved ? hostValues[i] : state.values.at(hostIndex_[i]);
    }
}

void PresetLoader::hold(const State& state) noexcept KM_REALTIME {
    held_ = state;
    latched_.fill(true);
    anyLatched_ = true; // heldHostValues() drops what the host already overtook
    warmNow_ = true;
}

void PresetLoader::forgetAfterRestore(const MidiEvent* playing) noexcept KM_REALTIME {
    if (forgotten_.load(std::memory_order_relaxed) == held_.restores) return;
    RecentNotes recent;
    if (playing != nullptr) (void)recent.append(playing->data1);
    for (std::size_t i = 0; i < held_.recent.count; ++i) (void)recent.append(held_.recent.notes[i]);
    if (engine_.forgetRenders(recent)) forgotten_.store(held_.restores, std::memory_order_release);
}

const float* PresetLoader::heldHostValues(const float* hostValues) noexcept KM_REALTIME {
    if (anyLatched_ && writtenSeen_ >= held_.generation) anyLatched_ = false;
    if (!anyLatched_) return hostValues;
    bool any = false;
    for (std::size_t i = 0; i < hostCount_; ++i) {
        latched_[i] = latched_[i] && hostValues[i] == held_.hostBefore[i];
        heldHost_[i] = latched_[i] ? held_.values.at(hostIndex_[i]) : hostValues[i];
        any = any || latched_[i];
    }
    anyLatched_ = any;
    return heldHost_.data();
}

bool PresetLoader::engineHas(const State& state, const HostArray& host) noexcept KM_REALTIME {
    base_ = state.values;
    for (std::size_t i = 0; i < hostCount_; ++i) base_.setAt(hostIndex_[i], host[i]);
    KickEngine::playedValues(state.macros, base_, expected_);
    return engine_.effectiveValues() == expected_;
}

void PresetLoader::startNotes(AudioOut at, const float* hostValues, double bpm, const MidiEvent* events,
                              std::size_t numEvents) noexcept KM_REALTIME {
    const float* host = heldHostValues(hostValues);
    std::copy_n(host, hostCount_, tryHost_.begin());
    engine_.processBlock(at, 0, tryHost_.data(), bpm, events, numEvents);
    if (engineHas(held_, tryHost_)) return;
    // The engine has taken a newer load, so its State is readable by now. It holds the newest one, or the
    // one before while the newest is on its way; that one can still arrive between two starts.
    for (int round = 0; round < 2; ++round) {
        loads_.acquire();
        const Loads& loads = loads_.readBuffer();
        for (const State* state : {&loads.previous, &loads.newest}) {
            if (state->generation <= held_.generation) continue;
            firstHostValues(*state, hostValues, tryHost_);
            engine_.processBlock(at, 0, tryHost_.data(), bpm, events, numEvents);
            if (!engineHas(*state, tryHost_)) continue;
            hold(*state);
            forgetAfterRestore(events);
            return;
        }
    }
    // A reset(), prepare() or release() turned a start away, and the last start that got through may be the
    // new host values on the old snapshot (D-583). Each of them ends every kick before this note, so only
    // this one is dropped.
    ++unresolved_;
    engine_.reset();
}

std::size_t PresetLoader::sortNotes(const MidiEvent* events, std::size_t numEvents, std::size_t numSamples,
                                    std::array<MidiEvent, KickEngine::kMaxNoteOnsPerBlock>& notes) noexcept KM_REALTIME {
    const std::int64_t last = numSamples > 0 ? static_cast<std::int64_t>(numSamples) - 1 : 0;
    std::size_t count = 0;
    std::uint64_t dropped = 0;
    for (std::size_t i = 0; i < numEvents; ++i) {
        MidiEvent e = events[i];
        if (!isNoteOn(e)) continue; // takes no room: nothing but a note-on does anything (D-423)
        if (count == notes.size()) {
            ++dropped;
            continue;
        }
        e.offset = static_cast<std::int32_t>(std::clamp<std::int64_t>(e.offset, 0, last));
        std::size_t at = count++;
        for (; at > 0 && notes[at - 1].offset > e.offset; --at) notes[at] = notes[at - 1];
        notes[at] = e;
    }
    if (dropped > 0) engine_.countDroppedNoteOns(dropped);
    return count;
}

void PresetLoader::processDuringLoad(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                                     const MidiEvent* events, std::size_t numEvents) noexcept KM_REALTIME {
    const std::size_t count = sortNotes(events, numEvents, numSamples, notes_);
    // A load that finished since the last block is certainly in the engine. It has to be held before the
    // notes start: the load on its way may bring the snapshot of the old held state back, and engineHas()
    // would then find that state with the host values of the load in between. No further load gets past
    // the wait in load() while this block runs, so the generation is one of the two here.
    if (const std::uint64_t published = published_.load(std::memory_order_seq_cst); published > held_.generation) {
        loads_.acquire();
        const Loads& loads = loads_.readBuffer();
        hold(loads.newest.generation == published ? loads.newest : loads.previous);
    }
    forgetAfterRestore(nullptr);
    std::size_t pos = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto offset = static_cast<std::size_t>(notes_[i].offset);
        if (i + 1 < count && notes_[i + 1].offset == notes_[i].offset) continue; // only the last is heard
        // What sounds already does not depend on the values.
        if (offset > pos) engine_.processBlock(out.from(pos), offset - pos, heldHostValues(hostValues), bpm, nullptr, 0);
        pos = offset;
        MidiEvent note = notes_[i];
        note.offset = 0;
        startNotes(out.from(pos), hostValues, bpm, &note, 1);
    }
    engine_.processBlock(out.from(pos), numSamples - pos, heldHostValues(hostValues), bpm, nullptr, 0);
}

void PresetLoader::beginBlock() noexcept KM_REALTIME {
    if (begun_) return;
    begun_ = true;
    blocks_.fetch_add(1, std::memory_order_seq_cst); // odd: a load() from here on waits
    writtenSeen_ = written_.load(std::memory_order_acquire);
}

void PresetLoader::startBlock() noexcept KM_REALTIME {
    wholeBlock_ = true; // until play() meets a load
    if (!begun_) blocks_.fetch_add(1, std::memory_order_seq_cst); // these values are older: writtenSeen_ stays
}

void PresetLoader::endBlock() noexcept KM_REALTIME {
    writtenSeen_ = written_.load(std::memory_order_acquire);
    begun_ = false;
    blocks_.fetch_add(1, std::memory_order_seq_cst);
}

void PresetLoader::playPart(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                            const MidiEvent* events, std::size_t numEvents, const HostMoves* moves) noexcept KM_REALTIME {
    const bool loading = loading_.load(std::memory_order_seq_cst);
    // An engine that is not prepared (latency 0) takes no snapshot and starts no note.
    if (loading && hostValues != nullptr && engine_.latencySamples() > 0) {
        wholeBlock_ = false;
        processDuringLoad(out, numSamples, hostValues, bpm, events, numEvents);
        return;
    }
    // No load can start in this block, and the snapshot of a finished one is already waiting in the
    // engine: this call takes both.
    if (hostValues != nullptr) {
        if (!loading) {
            loads_.acquire();
            if (loads_.readBuffer().newest.generation > held_.generation) hold(loads_.readBuffer().newest);
        }
        hostValues = heldHostValues(hostValues);
        forgetAfterRestore(nullptr);
    }
    // While values of a load stand in front of the host's, the host's points are not what is played.
    if (hostValues == nullptr || anyLatched_) moves = nullptr;
    engine_.processBlock(out, numSamples, hostValues, bpm, events, numEvents, moves);
}

void PresetLoader::playPoints(AudioOut out, std::size_t numSamples, double bpm, const MidiEvent* events,
                              std::size_t numEvents, HostPoints& points) noexcept KM_REALTIME {
    const std::size_t count = sortNotes(events, numEvents, numSamples, pointNotes_);
    std::size_t pos = 0;
    for (std::size_t i = 0; i < count;) {
        // The notes of one sample, and the time up to the next sample that has one.
        const auto at = static_cast<std::size_t>(pointNotes_[i].offset);
        std::size_t next = i;
        for (; next < count && static_cast<std::size_t>(pointNotes_[next].offset) == at; ++next)
            pointNotes_[next].offset = static_cast<std::int32_t>(at - pos);
        const std::size_t end = next < count ? static_cast<std::size_t>(pointNotes_[next].offset) : numSamples;
        const HostMoves moves{&points, pos};
        playPart(out.from(pos), end - pos, points.at(at), bpm, &pointNotes_[i], next - i, &moves);
        pos = end;
        i = next;
    }
}

void PresetLoader::play(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                        const MidiEvent* events, std::size_t numEvents, HostPoints* points) noexcept KM_REALTIME {
    if (points != nullptr && points->any() && hostValues != nullptr && std::any_of(events, events + numEvents, isNoteOn))
        return playPoints(out, numSamples, bpm, events, numEvents, *points);
    const HostMoves moves{points, 0};
    playPart(out, numSamples, hostValues, bpm, events, numEvents, points != nullptr ? &moves : nullptr);
}

void PresetLoader::processBlock(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                                const MidiEvent* events, std::size_t numEvents, HostPoints* points) noexcept KM_REALTIME {
    startBlock();
    play(out, numSamples, hostValues, bpm, events, numEvents, points);
    // Now the engine plays the held state and no trial values.
    if (wholeBlock_ && engine_.prewarm(warmNow_)) warmNow_ = false;
    endBlock();
}

// ---- Offline ----

void PresetLoader::processBlockOffline(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                                       const MidiEvent* events, std::size_t numEvents, HostPoints* points) noexcept {
    const bool moving = points != nullptr && points->any() && hostValues != nullptr;
    // A note can miss twice: for the state held, and for the one load that was announced before this block
    // and arrives meanwhile. Later ones wait. The rest is margin.
    constexpr int kMaxMisses = 4;
    offline_.store(true, std::memory_order_seq_cst); // a load that waits for this block has patience
    startBlock();
    engine_.setOffline(true);
    const std::int64_t last = numSamples > 0 ? static_cast<std::int64_t>(numSamples) - 1 : 0;
    std::size_t pos = 0;
    const auto part = [&](std::size_t start, std::size_t n) noexcept {
        const HostMoves moves{points, start};
        playPart(out.from(start), n, hostValues, bpm, nullptr, 0, points != nullptr ? &moves : nullptr);
    };
    for (std::int64_t from = 0; from <= last; ++from) {
        // The first sample from here on with notes, and the one of them that is heard: the last.
        const MidiEvent* next = nullptr;
        std::int64_t at = last + 1;
        for (std::size_t i = 0; i < numEvents; ++i) {
            const std::int64_t offset = std::clamp<std::int64_t>(events[i].offset, 0, last);
            if (!isNoteOn(events[i]) || offset < from || offset > at) continue;
            at = offset;
            next = &events[i];
        }
        if (next == nullptr) break;
        MidiEvent note = *next;
        note.offset = 0;
        const auto start = static_cast<std::size_t>(at);
        if (moving) hostValues = points->at(start);
        if (start > pos) part(pos, start - pos);
        pos = start;
        playPart(out.from(pos), 0, hostValues, bpm, &note, 1);
        for (int misses = 0; misses < kMaxMisses && engine_.renderMissed(); ++misses)
            playPart(out.from(pos), 0, hostValues, bpm, &note, 1); // only the last start on a sample is heard
        from = at;
    }
    part(pos, numSamples - pos);
    engine_.setOffline(false);
    endBlock();
    offline_.store(false, std::memory_order_seq_cst);
}

} // namespace km::engine
