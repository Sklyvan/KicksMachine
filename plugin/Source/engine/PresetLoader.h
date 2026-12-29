#pragma once
// Atomic preset loads around KickEngine (feature P5-PRE-001, D-481, D-520).
//
// A preset reaches the engine in two halves: a snapshot (internal parameters, macros) through
// KickEngine::publish(), and one host value per automatable parameter, which the host gets one by one.
// A note between the two would play a mix. PresetLoader sits between the glue and
// KickEngine::processBlock() and picks the host values that belong to the snapshot the engine holds, so
// every note plays the complete old state or the complete new one. A sounding kick is never changed by it.
//
// Which host value counts. From the block that takes a load on, each parameter has the preset's value
// until its host value differs from the one it had when load() was called (the write arrived, or
// automation moved it) or until hostValuesWritten(); from then on the host rules again.
//
// The race. The engine takes a published snapshot inside processBlock(), so the audio thread cannot see
// beforehand whether it will. load() therefore announces itself and waits for the running block to end:
//  - a block that starts without an announced load cannot meet a new snapshot, and is passed on whole;
//  - a block that starts while a load is being handed over (microseconds) starts its notes one by one in
//    zero-length calls, looks at effectiveValues() and, if the engine's state is not a complete one,
//    starts the note again with the other host values. KickEngine lets only the last of several notes
//    on one sample be heard, and the kicks that sound do not notice (P5-PLG-002 row 3). At most five
//    starts per note.
//
// Limits (D-524): in a block next to a load or with points, note-ons past KickEngine::kMaxNoteOnsPerBlock are left out
// and counted, as in the engine. An undo that lands together with hostValuesWritten() between beginBlock() and the
// read of the host values is heard one block later.
//
// Offline (P4-CCH-009): processBlockOffline() cuts the block at its notes and renders what a note does not
// find stored before it is heard. The block can take seconds, and load() waits for all of it.
//
// Automation inside a block (P5-PAR-002): with points, the block is played in one engine call per sample that
// has a note, each with the host values of that sample. Between notes nothing hears these values, so nothing
// is cut there. Without points a block is passed on whole.
//
// Threads: load(), the host writes and hostValuesWritten() off the audio thread, one such sequence at a
// time (load() takes a mutex the audio thread never takes). beginBlock() and processBlock() on the audio
// thread: no allocation, lock or I/O. KickEngine::publish() must not be called next to a PresetLoader.

#include "dsp/Realtime.h"
#include "engine/HostPoints.h"
#include "engine/KickEngine.h"
#include "engine/Macros.h"
#include "engine/ParamValues.h"
#include "engine/Preset.h"
#include "engine/TripleBuffer.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace km::engine {

class PresetLoader {
public:
    /// The engine must outlive the loader.
    explicit PresetLoader(KickEngine& engine);

    /// Hands over a preset. Its automatable values must be on their display step (Session::planFor), as the
    /// host's are. hostValuesNow: the host's plain values at this moment, in hostParams() order. Then
    /// write the host parameters and call hostValuesWritten(). Waits for the running block to end;
    /// false, with nothing changed, when that takes over a second, not counting offline blocks.
    bool load(const EngineSnapshot& snapshot, const float* hostValuesNow);
    /// Whether anything was loaded yet. Off the audio thread.
    [[nodiscard]] bool loaded();
    /// load() for a saved state (P4-CCH-010): the stored renders are dropped with the first block that has
    /// it, also when another load comes before that block.
    bool restore(const EngineSnapshot& snapshot, const float* hostValuesNow, const RecentNotes& recent);
    /// The notes to save: those of a restore no block has played yet, else what the engine played last. Any
    /// thread but the audio thread.
    [[nodiscard]] RecentNotes recentNotes();
    /// The host parameters now hold the values of the last load.
    void hostValuesWritten() noexcept;

    /// Before the host values of a block are read, each time followed by processBlock(): a load() then
    /// waits for that block, and values read after hostValuesWritten() are known to be newer than the load.
    void beginBlock() noexcept KM_REALTIME;

    /// KickEngine::processBlock() with the host values that belong to the engine's snapshot. hostValues
    /// may be nullptr only before the first load. points: the host's automation in this block, given the
    /// same hostValues, or null.
    void processBlock(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                      const MidiEvent* events, std::size_t numEvents, HostPoints* points = nullptr) noexcept KM_REALTIME;

    /// processBlock() for a host that renders offline, in place of it: every note plays its reference
    /// render, made here when it is not stored. Not real-time safe: it allocates, frees and may wait for the
    /// background render under way. Only the glue calls it, and only while the host says it is not in real
    /// time (scripts/check_audio_callgraph.py).
    void processBlockOffline(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                             const MidiEvent* events, std::size_t numEvents, HostPoints* points = nullptr) noexcept;

    /// Notes that no complete state was found for (diagnostic, audio thread). Always 0, unless a reset()
    /// on another thread turned the engine's call away during a load: that note is lost, never mixed.
    [[nodiscard]] std::uint64_t unresolvedNotes() const noexcept { return unresolved_; }

private:
    friend struct HalfLoad; ///< test_preset_load_atomic.cpp: stops a load between its two halves
    using HostArray = std::array<float, kMaxAutomatable>;

    /// The part of a load that decides the sound.
    struct State {
        std::uint64_t generation = 0; ///< 0: the engine's own defaults
        ParamValues values;
        MacroSet macros;
        HostArray hostBefore{}; ///< the host values when it was loaded
        std::uint64_t restores = 0; ///< saved states among the loads up to this one
        RecentNotes recent;         ///< of the last of them
    };
    /// The engine can hold the newest load or, while that one is on its way, the one before.
    struct Loads {
        State previous, newest;
    };

    /// The first half of load(): the audio thread can read the new state, the engine has no snapshot of it yet.
    /// recent: of a restored state, else null.
    void announce(const EngineSnapshot& snapshot, const float* hostValuesNow, const RecentNotes* recent = nullptr);
    bool handOver(const EngineSnapshot& snapshot, const float* hostValuesNow, const RecentNotes* recent);
    /// The start and the end of processBlock(), and what is between them: any number of calls.
    void startBlock() noexcept KM_REALTIME;
    void endBlock() noexcept KM_REALTIME;
    void play(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm, const MidiEvent* events,
              std::size_t numEvents, HostPoints* points = nullptr) noexcept KM_REALTIME;
    /// play() with one set of host values for the notes. moves: the points for a kick that sounds, or null.
    void playPart(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm, const MidiEvent* events,
                  std::size_t numEvents, const HostMoves* moves = nullptr) noexcept KM_REALTIME;
    /// playPart() for every sample with notes, with the values of that sample.
    void playPoints(AudioOut out, std::size_t numSamples, double bpm, const MidiEvent* events, std::size_t numEvents,
                    HostPoints& points) noexcept KM_REALTIME;
    /// The block's note-ons in offset order, as KickEngine sorts them. Returns how many; those there is
    /// no room for are the last to arrive, and the engine counts them.
    std::size_t sortNotes(const MidiEvent* events, std::size_t numEvents, std::size_t numSamples,
                                 std::array<MidiEvent, KickEngine::kMaxNoteOnsPerBlock>& notes) noexcept KM_REALTIME;
    /// Host values for a load that is not held yet, as from its first block.
    void firstHostValues(const State& state, const float* hostValues, HostArray& out) const noexcept KM_REALTIME;
    void hold(const State& state) noexcept KM_REALTIME;
    /// The engine forgets its renders when a restore came with the held state. playing: a note that has
    /// started with that state already, or null.
    void forgetAfterRestore(const MidiEvent* playing) noexcept KM_REALTIME;
    /// Host values of the held state in this block; drops the latches the host has overtaken.
    const float* heldHostValues(const float* hostValues) noexcept KM_REALTIME;
    [[nodiscard]] bool engineHas(const State& state, const HostArray& host) noexcept KM_REALTIME;
    void processDuringLoad(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                           const MidiEvent* events, std::size_t numEvents) noexcept KM_REALTIME;
    void startNotes(AudioOut at, const float* hostValues, double bpm, const MidiEvent* events,
                    std::size_t numEvents) noexcept KM_REALTIME;

    KickEngine& engine_;
    std::array<std::size_t, kMaxAutomatable> hostIndex_{}; ///< registry index of each host slot
    std::size_t hostCount_ = 0;

    // Shared.
    std::atomic<std::uint64_t> blocks_{0};   ///< odd from beginBlock() to the end of processBlock()
    std::atomic<bool> loading_{false};       ///< a load is being handed over
    std::atomic<bool> offline_{false};       ///< the running block renders offline: it may take long
    std::atomic<std::uint64_t> published_{0}; ///< newest generation the engine was handed completely
    std::atomic<std::uint64_t> written_{0};  ///< generation whose host values are all written
    TripleBuffer<Loads> loads_;              ///< published before the engine's snapshot

    std::atomic<std::uint64_t> forgotten_{0}; ///< restores after which the engine has forgotten its renders

    // Loading side, under mutex_.
    std::mutex mutex_;
    State lastLoad_;
    // Under a mutex of their own, for load() holds the other one while a block runs.
    std::mutex recentMutex_;
    std::uint64_t restores_ = 0; ///< as in lastLoad_
    RecentNotes restored_;

    // Audio thread.
    State held_;                      ///< what the engine plays
    std::array<bool, kMaxAutomatable> latched_{}; ///< the preset's value counts, not the host's
    bool anyLatched_ = false;
    bool wholeBlock_ = false;         ///< this block met no load
    bool warmNow_ = false;            ///< a state was held that no pre-warm was asked for yet
    bool begun_ = false;              ///< beginBlock() has run for this block
    std::uint64_t writtenSeen_ = 0;   ///< written_ before this block's host values were read
    HostArray heldHost_{}, tryHost_{};
    ParamValues base_, expected_;     ///< scratch of engineHas()
    std::array<MidiEvent, KickEngine::kMaxNoteOnsPerBlock> notes_{}, pointNotes_{};
    std::uint64_t unresolved_ = 0;
};

} // namespace km::engine
