#pragma once
// KickEngine: the JUCE-free facade between a host and the kick voice (features P5-PLG-001,
// P5-PAR-001 and P5-PLG-002; D-421, D-422, D-423). The plugin glue only converts and copies.
//
// Signal (D-452, docs/contracts/limiter-per-note.md). The two stages of dsp::TruePeakLimiter are split:
//  - Per note, in one of three players: the note's timbre (KickVoice slot, Live quality) times
//    max(gain, 1), clamped to the voice's safety ceiling (D-454), through the player's own smoothing
//    stage, times min(gain, 1), times the declick weight (D-235). The stage is reset at every note-on,
//    so a limited kick does not depend on the kicks before it, and a gain below one scales the limited
//    kick, as it scales a cached one.
//  - On the sum of the players: one verification stage at -0.1 dBTP, always in the path, reset only by
//    a note that finds the engine idle.
// A note whose render is stored (engine/InstanceRenders.h, P4-CCH-003) plays that instead of the voice.
// The render is limited already, so at a gain of 1 or less it takes no smoothing stage: it is read one
// smoothing latency behind its note, which puts a hit and a miss on the same sample (D-533). Above 1 it
// goes through gain and stage like the voice's timbre. A miss plays live and asks for the render.
// A note enters the mix one smoothing latency after its note-on (36 samples at 48 kHz); the crossfade
// runs from there. The voice primes its own latency away, so the reported latency is that of both
// stages (75 samples at 48 kHz), constant for a sample rate.
//
// Players: a note takes a free one. With none free it takes the one that will be quietest when it
// enters the mix. What that player still holds in its smoothing stage plays on, on a ramp that
// reaches zero as the new note enters (D-455): no step, no wait, no allocation.
//
// Threads: the constructor, the destructor, prepare(), release(), publish() and latencySamples() run off
// the audio thread, publish() from any thread at any time. processBlock() and the diagnostics belong to
// the audio thread: no allocation, lock, wait or I/O. A callback that meets prepare() or release()
// writes silence, and those wait until the callback before them has left (D-531). They also wait for the
// background render under way. reset() is as cheap as a callback and may come from any thread: a VST3
// host stops processing on its own thread. A block that meets a reset() at work writes silence.
//
// Offline (P4-CCH-009, D-595): while setOffline(true) a miss posts no job. The caller, outside the marked
// code, asks renderMissed() after every note and starts a note again whose render was missing. See
// PresetLoader::processBlockOffline(), the only caller.
//
// Values: the automatable parameters always come from the host array, a published snapshot supplies
// the internal parameters and the macros. Drawn curves travel in the snapshot, but KickVoice has no
// input for them yet, so they do not sound. Parameter and tempo changes are heard from the next
// note-on; a sounding kick is never changed, with one exception: the points a host sends inside a block for
// master.gain, the widener and mono below (HostMoves, P5-PAR-002). The kicks that sound then follow them from
// their sample on (engine/RunningOutput.h).
//
// Notes: every note-on starts a one-shot kick at its sample offset, on any channel. Note-off, velocity
// 0 and every other message are ignored. In a zero-length block a note starts on the next sample.
//
// Block size: the output does not depend on how the host cuts the stream. The end of a kick is looked
// for on a 32-sample grid counted from the last note-on, so the idle point is the same sample for every
// block size. When idle, the output is exactly zero and neither the voice nor a limiter stage runs.
// Everything else that happens between two samples (a note enters, a fade ends) is counted in samples.

#include "dsp/Realtime.h"
#include "dsp/StereoWidth.h"
#include "dsp/TruePeak.h"
#include "engine/CallbackGate.h"
#include "engine/InstanceRenders.h"
#include "engine/KickVoice.h"
#include "engine/ParamIds.h"
#include "engine/ParamRegistry.h"
#include "engine/ParamValues.h"
#include "engine/Preset.h"
#include "engine/RecentNotes.h"
#include "engine/RenderKeyMemo.h"
#include "engine/RunningOutput.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::engine {

/// One short MIDI message at a sample offset inside the block.
struct MidiEvent {
    std::int32_t offset = 0;
    std::uint8_t status = 0, data1 = 0, data2 = 0;
};

/// Where a block goes: left and right, or one channel alone, which never gets a side signal.
struct AudioOut {
    float* left = nullptr;
    float* right = nullptr;
    AudioOut(float* mono) noexcept KM_REALTIME : left(mono) {} // NOLINT(google-explicit-constructor): one channel is an output
    AudioOut(float* l, float* r) noexcept KM_REALTIME : left(l), right(r) {}
    [[nodiscard]] AudioOut from(std::size_t sample) const noexcept KM_REALTIME {
        return {left + sample, right != nullptr ? right + sample : nullptr};
    }
};

class KickEngine {
public:
    static constexpr std::size_t kMaxNoteOnsPerBlock = 256;
    static constexpr double kMinSampleRate = 44100.0;
    static constexpr double kMaxSampleRate = 192000.0;
    static constexpr double kCeilingDb = -0.1;

    /// The executor runs the background renders and must outlive the engine. Without one every note plays
    /// live and nothing is cached (D-470 rule 8).
    explicit KickEngine(RenderExecutor* executor = nullptr);
    ~KickEngine();
    KickEngine(const KickEngine&) = delete;
    KickEngine& operator=(const KickEngine&) = delete;

    /// Allocates; stored renders are dropped. False outside 44.1 to 192 kHz: processBlock() then writes silence. A maxBlock below 1
    /// counts as 1; processBlock() takes blocks of any size whatever maxBlock was. mode: the quality of the
    /// live voice, Eco, Live or LiveHq (Reference is refused). It changes neither the latency (D-488) nor
    /// the stored renders.
    bool prepare(double sampleRate, int maxBlock, dsp::RenderQuality mode = dsp::RenderQuality::Live);
    /// Stops every kick and the background renders and frees the stored ones. Silence until the next
    /// prepare().
    void release();
    /// Hands over internal parameters, macros and curves; taken at the start of the next block.
    void publish(const EngineSnapshot& snapshot) { handoff_.publish(snapshot); }
    /// Both limiter stages; 0 before the first prepare() and after a failed one. Any thread: the
    /// PresetLoader asks on the audio thread.
    [[nodiscard]] int latencySamples() const noexcept KM_REALTIME { return latency_.load(std::memory_order_relaxed); }
    /// What a note plays when the engine holds these macros and base values: effectiveValues() of that
    /// state. The macros applied, and out.normalise off (D-537).
    static void playedValues(const MacroSet& macros, const ParamValues& base, ParamValues& effective) noexcept KM_REALTIME;

    /// Writes numSamples samples to out. hostValues: hostParams().size() plain values in that order.
    /// bpm: the host tempo, NaN when the host gives none (the last one stays, 120 before any).
    /// moves: the host's points of this block for the kicks that sound, or null. hostValues hold for the notes.
    void processBlock(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                      const MidiEvent* events, std::size_t numEvents, const HostMoves* moves = nullptr) noexcept KM_REALTIME;
    /// Silence at once, no fade. Values and tempo stay. From any thread: during a block on another
    /// thread, that block ends as it would have and the next one starts silent.
    void reset() noexcept KM_REALTIME;

    /// The processing thread. Belongs to the blocks that follow.
    void setOffline(bool offline) noexcept KM_REALTIME { renders_.setOffline(offline); }
    /// The processing thread of an offline render: makes the render the last note-on did not find. True:
    /// it is stored, start the note again on its sample. Not real-time safe. prepare() and release() wait
    /// for it as for a callback.
    bool renderMissed() noexcept;

    // Pre-warm (P4-CCH-010): the renders a note will need are asked for before it is played. Audio thread,
    // between two calls of processBlock(), by PresetLoader: only it knows when the values are complete. An
    // engine without a loader warms nothing. False: prepare(), release() or a reset() is at work, ask again.
    /// After a whole block in real time. Asks for up to RecentNotes::kMax notes with the values played now:
    /// at once when `now` is set or after prepare(), else when changed values have rested for kWarmRestMs.
    bool prewarm(bool now) noexcept KM_REALTIME;
    /// A restored state: every stored render goes, what sounds as soon as it ends, and so does a render still
    /// under way. Until then no job is posted. `recent` replaces the notes played last.
    bool forgetRenders(const RecentNotes& recent) noexcept KM_REALTIME;
    static constexpr double kWarmRestMs = 200.0;
    /// Any thread. While a note starts, one of the list may be missing.
    [[nodiscard]] RecentNotes recentNotes() const noexcept;
    /// Requests of prewarm(). Diagnostic, audio thread.
    [[nodiscard]] std::uint64_t warmupsPosted() const noexcept { return warmupsPosted_; }

    /// Any thread, any time, also while prepare() or release() run: the plugin asks while it is bypassed.
    [[nodiscard]] bool isIdle() const noexcept KM_REALTIME { return idle_.load(std::memory_order_relaxed); }

    // Diagnostics, read on the audio thread; not valid while prepare() or release() run, nor while a
    // reset() runs on another thread: it writes what maxGainReductionDb() reads. A meter needs its own atomics.
    [[nodiscard]] const ParamValues& effectiveValues() const noexcept { return effective_; }
    [[nodiscard]] std::uint64_t subBlocksRendered() const noexcept { return voice_.subBlocksRendered(); }
    [[nodiscard]] std::uint64_t setParamsCalls() const noexcept { return setParamsCalls_; }
    [[nodiscard]] std::uint64_t droppedNoteOns() const noexcept { return droppedNoteOns_; }
    /// Adds note-ons the PresetLoader had to leave out before they reached the engine. Audio thread.
    void countDroppedNoteOns(std::uint64_t notes) noexcept KM_REALTIME { droppedNoteOns_ += notes; }
    /// While the executor serves this engine: note-ons that played a stored render, note-ons that played
    /// live, and render jobs posted.
    [[nodiscard]] std::uint64_t cacheHits() const noexcept { return cacheHits_; }
    [[nodiscard]] std::uint64_t cacheMisses() const noexcept { return cacheMisses_; }
    [[nodiscard]] std::uint64_t jobsPosted() const noexcept { return jobsPosted_; }
    /// Largest gain reduction in dB (positive) since reset() or since a note found the engine idle: the
    /// most a heard note's smoothing stage took off, plus the most the stage on the sum did.
    [[nodiscard]] double maxGainReductionDb() const noexcept;

private:
    enum class State : std::uint8_t {
        Idle,     ///< zeros, no work
        Sounding, ///< a source renders
        Flushing, ///< every source has ended, the limiter stages' delay lines run out
    };
    struct Note {
        std::size_t offset = 0;
        std::uint8_t note = 0, velocity = 0;
    };

    static constexpr std::size_t kNumPlayers = KickVoice::kNumCores; ///< player i plays voice slot i, or a stored render
    static constexpr std::size_t kGrid = KickVoice::kSubBlock; ///< activity is read on this grid (D-460)
    static constexpr std::size_t kChunk = 128; ///< most samples mixed in one go (the limiter stage likes long runs)

    /// Where a player is in its life, and its declick weight (D-235): Steady 1; In (k + 1) / (len + 1)
    /// for sample k; Out start x (1 - that). Everything the choice of a player to take needs to look
    /// ahead, so it is a value of its own.
    struct PlayerState {
        enum class Phase : std::uint8_t { Free, Waiting, In, Steady, Out } phase = Phase::Free;
        std::size_t wait = 0;    ///< Waiting: samples until the note enters the mix
        std::size_t pos = 0, len = 1; ///< In, Out: position and length; len is the note's own until it fades out
        float start = 1.0f;      ///< Out: the weight it turned around from
        std::size_t drain = 0;   ///< source ended: samples until the smoothing stage holds only zeros; 0: not ended

        [[nodiscard]] bool inMix() const noexcept KM_REALTIME { return phase != Phase::Free && phase != Phase::Waiting; }
        /// Weight of the last sample mixed (what a fade turns around from), 0 outside the mix.
        [[nodiscard]] float weight() const noexcept KM_REALTIME;
        /// Samples until the phase changes; no limit for a steady note.
        [[nodiscard]] std::size_t untilChange() const noexcept KM_REALTIME;
        /// Moves on by n <= untilChange() samples. A note whose wait is over stays Waiting with wait 0.
        void advance(std::size_t n) noexcept KM_REALTIME;
    };
    using PlayerStates = std::array<PlayerState, kNumPlayers>;

    struct Player {
        CachedRender* render = nullptr; ///< pinned while it plays; null: the voice slot
        std::size_t readPos = 0;        ///< with a render: samples since the note-on
        bool smoothed = true;           ///< false: a render that needs no stage, read entryDelay_ late
        dsp::TruePeakLimiter smoothing; ///< stage 1 only, reset at note-on
        NoteGain gain;                  ///< above 1 before the stage, below 1 after it
        float last = 0.0f;              ///< the stage's latest input sample
        std::vector<float> tail;        ///< the end of a note this player was taken from (D-455)
        std::size_t tailLeft = 0;       ///< its last samples still to be mixed
    };

    // The source of a player: the only code that knows whether it is a voice slot or a stored render.
    void startSource(std::size_t p, const Note& note) noexcept KM_REALTIME;
    void startVoice(std::size_t p, const Note& note) noexcept KM_REALTIME;
    /// n samples of the player's render from a sample of it on, zeros outside.
    static void readRender(const Player& player, std::int64_t from, float* out, std::size_t n) noexcept KM_REALTIME;
    /// A stored note without a smoothing stage gets one before its next sample, as if it had run all along.
    void addSmoothing(Player& player) noexcept KM_REALTIME;
    /// Samples are left to read: what keeps the engine awake.
    [[nodiscard]] bool sourceActive(std::size_t p) const noexcept KM_REALTIME {
        const Player& player = players_[p];
        return player.render != nullptr ? player.readPos < player.render->frames() : voice_.slotActive(p);
    }
    /// The kick has not ended for a note that starts now. A render goes on inaudibly to voice.length after
    /// the point where the voice went idle; a new note must not fade in over that (D-534).
    [[nodiscard]] bool sourceSounding(std::size_t p) const noexcept KM_REALTIME {
        const Player& player = players_[p];
        return player.render != nullptr ? player.readPos < player.render->soundingFrames() : voice_.slotActive(p);
    }
    void setState(State s) noexcept KM_REALTIME {
        state_ = s;
        idle_.store(s == State::Idle && width_.isOff(), std::memory_order_relaxed);
    }
    [[nodiscard]] bool anySourceActive() const noexcept KM_REALTIME;
    void readSource(std::size_t p, float* out, std::size_t n, bool alone) noexcept KM_REALTIME;
    void endSource(std::size_t p) noexcept KM_REALTIME;
    void silence() noexcept KM_REALTIME; ///< every kick ends, no render stays pinned
    /// A parameter of the next note at its display step, as the voice and the render key read it.
    [[nodiscard]] float stepValue(ParamId id) const noexcept KM_REALTIME;

    /// The note waiting at p enters the mix: every other note in it fades out over p's fade length.
    static void enterMix(PlayerStates& states, std::size_t p) noexcept KM_REALTIME;
    /// A player for a note that starts now: a free one, else the one to take (contract rule 4).
    [[nodiscard]] std::size_t choosePlayer() const noexcept KM_REALTIME;
    /// Cuts p's note short: what is left of it goes to its tail (D-455).
    void takePlayer(std::size_t p) noexcept KM_REALTIME;
    void freePlayer(std::size_t p) noexcept KM_REALTIME;
    /// Writes the sum of the players' next samples to out, at most n <= kChunk and never past a grid
    /// point at which every source has ended; returns how many. No player state may change inside n samples.
    /// sample: the first one's place in the host's block.
    std::size_t mixPlayers(float* out, std::size_t n, std::size_t sample) noexcept KM_REALTIME;

    /// processBlock() behind the gate, prepared.
    void playBlock(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                   const MidiEvent* events, std::size_t numEvents, const HostMoves* moves) noexcept KM_REALTIME;
    void updateValues(const float* hostValues) noexcept KM_REALTIME;
    /// Fills notes_ with the block's note-ons in offset order; returns how many.
    std::size_t collectNotes(const MidiEvent* events, std::size_t numEvents, std::size_t numSamples) noexcept KM_REALTIME;
    void startNote(const Note& note) noexcept KM_REALTIME;
    void remember(const Note& note) noexcept KM_REALTIME; ///< as the note played last
    /// prewarm() behind the gate.
    void updateWarming(bool now) noexcept KM_REALTIME;
    void postWarmRequest() noexcept KM_REALTIME;
    /// Renders n samples: players, the stage on the sum, the change to idle and the width.
    void render(AudioOut out, std::size_t n, std::size_t sample) noexcept KM_REALTIME;
    /// The players' sum before the stage on it, in out.left; returns how many samples were not idle.
    std::size_t renderSum(float* out, std::size_t n, std::size_t sample) noexcept KM_REALTIME;

    KickVoice voice_;
    std::array<Player, kNumPlayers> players_;
    PlayerStates playerStates_{};
    dsp::TruePeakLimiter verification_; ///< stage 2 only, on the sum
    dsp::StereoWidth width_;    ///< left and right from the sum; fed ahead of the stage on it, whose delay is its lookahead
    std::array<float, kChunk> early_{};
    bool stereo_ = false;       ///< this block has two channels
    /// What the notes since the last sample ask of the width stage. It is told at the next sample, so of
    /// several starts on one sample the last one counts, as it does for the kick.
    enum class WidthDue : std::uint8_t { Nothing, Begin, Schedule };
    WidthDue widthDue_ = WidthDue::Nothing;
    dsp::StereoWidth::Settings widthNext_{};
    std::size_t widthFade_ = 1;
    WidthMoves widthMoves_;     ///< the host's points for the width stage
    MovingParam gainMoves_{pid::kMasterGain}; ///< and for master.gain
    static constexpr std::size_t kFadedBefore = 64, kSeenBefore = 32; ///< addSmoothing()
    std::vector<float> past_;   ///< what a late smoothing stage starts with
    std::array<float, kChunk> ups_{}, downs_{}; ///< the moving gain of the player that is mixed
    std::array<float, kChunk> master_{}; ///< master gain at each sample of a chunk, linear
    std::array<float, kChunk> chunk_{}; ///< one player's samples
    std::size_t entryDelay_ = 0; ///< the smoothing stage's latency
    double endedReductionDb_ = 0.0; ///< largest smoothing reduction of the notes that have left the mix
    PresetHandoff handoff_;
    InstanceRenders renders_;
    RenderKeyMemo keyMemo_;
    std::uint64_t curvesHash_ = 0; ///< of the current snapshot's drawn curves
    /// The end of every section between gate_.enter() and here. The worker hears first: once the gate is open,
    /// prepare() may take its flag back.
    void leaveGate() noexcept KM_REALTIME {
        renders_.tellWorker();
        gate_.leave();
    }
    CallbackGate gate_;            ///< processBlock(), reset(), and prepare() with release(): one at a time
    std::atomic<bool> resetDue_{false}; ///< a reset() that met a block: the next block starts with it

    ParamValues base_;      ///< snapshot values with the host values written over them
    ParamValues effective_; ///< base_ after the macros, out.normalise off (D-537)
    MacroSet macros_{};
    std::array<float, kMaxAutomatable> hostValues_{}; ///< the previous block's host array
    std::array<std::size_t, kMaxAutomatable> hostIndex_{}; ///< registry index of each host slot
    std::size_t hostCount_ = 0;
    bool haveHostValues_ = false;
    bool pendingParams_ = true; ///< effective_ has not reached the voice yet

    // Pre-warm. The notes are read on any thread, so each is an atomic of its own.
    static constexpr std::uint8_t kNoNote = 0xFF;
    std::array<std::atomic<std::uint8_t>, RecentNotes::kMax> recentNotes_; ///< newest first, then kNoNote
    std::array<std::uint8_t, RecentNotes::kMax> recentVelocities_{};
    ParamValues seen_;               ///< the values of the last look for a change
    double seenBpm_ = 0.0;
    bool valuesTouched_ = false;     ///< effective_ was worked out again since then
    bool warmFresh_ = false;         ///< prepare() ran: warm without waiting for rest
    bool warmDue_ = false;           ///< to be asked for as soon as the old renders are gone
    bool warmResting_ = false;       ///< values changed at restSince_
    std::uint64_t playedSamples_ = 0, restSince_ = 0;

    std::array<Note, kMaxNoteOnsPerBlock> notes_{};
    double bpm_ = 120.0;
    double sampleRate_ = 48000.0;
    State state_ = State::Idle; ///< set through setState()
    std::atomic<bool> idle_{true}; ///< state_ == Idle and no side left, for isIdle() on any thread
    static_assert(std::atomic<bool>::is_always_lock_free);
    std::size_t gridPos_ = 0;  ///< samples since the last note-on, modulo KickVoice::kSubBlock
    std::size_t flushLeft_ = 0; ///< Flushing: samples until both stages hold only zeros
    std::atomic<int> latency_{0};
    static_assert(std::atomic<int>::is_always_lock_free);
    bool prepared_ = false;
    std::uint64_t setParamsCalls_ = 0;
    std::uint64_t droppedNoteOns_ = 0;
    std::uint64_t cacheHits_ = 0, cacheMisses_ = 0, jobsPosted_ = 0, warmupsPosted_ = 0;
};

} // namespace km::engine
