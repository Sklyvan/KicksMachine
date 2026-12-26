#include "engine/KickEngine.h"

#include "dsp/Denormals.h"
#include "engine/AudioThreadGuard.h"
#include "engine/HostParams.h"
#include "engine/Macros.h"
#include "engine/ParamIds.h"
#include "engine/StereoSettings.h"
#include "engine/TempoTime.h"
#include "engine/Velocity.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace km::engine {

namespace {
float dbToGain(float db) noexcept KM_REALTIME { return static_cast<float>(std::pow(10.0, static_cast<double>(db) / 20.0)); }

void silent(const AudioOut& out, std::size_t n) noexcept KM_REALTIME {
    std::fill_n(out.left, n, 0.0f);
    if (out.right != nullptr) std::fill_n(out.right, n, 0.0f);
}
} // namespace

KickEngine::KickEngine(RenderExecutor* executor) : renders_(executor) {
    const auto list = hostParams(); // builds the registry and the list, off the audio thread
    hostCount_ = std::min(list.size(), hostIndex_.size());
    for (std::size_t i = 0; i < hostCount_; ++i) hostIndex_[i] = list[i].index;
    for (auto& note : recentNotes_) note.store(kNoNote, std::memory_order_relaxed);
}

KickEngine::~KickEngine() { release(); }

void KickEngine::release() {
    const CallbackGate::Closed closed(gate_);
    silence(); // no render is pinned from here on
    renders_.stop();
    prepared_ = false;
}

bool KickEngine::prepare(double sampleRate, int maxBlock, dsp::RenderQuality mode) {
    const CallbackGate::Closed closed(gate_);
    silence();
    renders_.stop();
    prepared_ = false;
    latency_ = 0;
    if (!(sampleRate >= kMinSampleRate && sampleRate <= kMaxSampleRate)) return false; // NaN too
    if (mode == dsp::RenderQuality::Reference) return false;
    sampleRate = quantiseSampleRate(sampleRate); // the rate the render key names (D-535)
    const int block = std::max(1, maxBlock);
    voice_.prepare(sampleRate, block, mode);
    verification_.setCeilingDb(kCeilingDb);
    verification_.prepare(sampleRate, block); // caps its own chunk, so a huge maxBlock costs no memory
    latency_ = verification_.latencySamples();
    width_.prepare(sampleRate, verification_.verificationLatencySamples(), dbToGain(static_cast<float>(kCeilingDb)));
    entryDelay_ = static_cast<std::size_t>(verification_.smoothingLatencySamples());
    for (auto& player : players_) {
        player.smoothing.setCeilingDb(kCeilingDb);
        player.smoothing.prepare(sampleRate, static_cast<int>(kChunk));
        player.tail.assign(entryDelay_, 0.0f);
        player.tailLeft = 0;
        player.gain.prepare(sampleRate, entryDelay_, kChunk);
    }
    past_.assign(kFadedBefore + kSeenBefore + entryDelay_, 0.0f);
    widthMoves_.prepare(sampleRate, entryDelay_, kChunk);
    playerStates_.fill({});
    endedReductionDb_ = 0.0;
    sampleRate_ = sampleRate;
    pendingParams_ = true;
    warmFresh_ = true;
    prepared_ = true;
    renders_.start();
    return true;
}

void KickEngine::reset() noexcept KM_REALTIME {
    resetDue_.store(true, std::memory_order_seq_cst);
    // Turned away by a block or another reset(): the request above stays for the next block. By prepare()
    // or release(): they silence the engine themselves, and one reset() more does no harm.
    if (!gate_.enter()) return;
    silence();
    if (prepared_) verification_.reset(); // the players' stages are reset by their next note
    gate_.leave();
}

void KickEngine::silence() noexcept KM_REALTIME {
    resetDue_.store(false, std::memory_order_seq_cst); // before the work: a reset() from here on counts again
    width_.reset();
    widthMoves_.reset();
    widthDue_ = WidthDue::Nothing;
    setState(State::Idle);
    if (!prepared_) return;
    voice_.reset();
    for (std::size_t p = 0; p < kNumPlayers; ++p) {
        endSource(p);
        players_[p].tailLeft = 0;
    }
    playerStates_.fill({});
    endedReductionDb_ = 0.0;
}

double KickEngine::maxGainReductionDb() const noexcept {
    double smoothing = endedReductionDb_;
    for (std::size_t p = 0; p < kNumPlayers; ++p)
        if (playerStates_[p].inMix()) smoothing = std::max(smoothing, players_[p].smoothing.maxGainReductionDb());
    return smoothing + verification_.maxGainReductionDb();
}

void KickEngine::updateValues(const float* hostValues) noexcept KM_REALTIME {
    const bool newSnapshot = handoff_.acquire();
    if (newSnapshot) {
        base_ = handoff_.current().values;
        macros_ = handoff_.current().macros;
        curvesHash_ = hashCurves(handoff_.current().curves);
    }
    // Compared as bytes: a NaN that stays is not a change.
    const std::size_t bytes = hostCount_ * sizeof(float);
    const bool newHost =
        hostValues != nullptr && (!haveHostValues_ || std::memcmp(hostValues_.data(), hostValues, bytes) != 0);
    if (newHost) {
        std::memcpy(hostValues_.data(), hostValues, bytes);
        haveHostValues_ = true;
    }
    if (!newSnapshot && !newHost) return;
    if (haveHostValues_)
        for (std::size_t i = 0; i < hostCount_; ++i) base_.setAt(hostIndex_[i], hostValues_[i]);
    playedValues(macros_, base_, effective_);
    pendingParams_ = true;
    valuesTouched_ = true;
}

void KickEngine::playedValues(const MacroSet& macros, const ParamValues& base, ParamValues& effective) noexcept KM_REALTIME {
    applyMacros(macros, base, effective);
    // The normaliser needs the whole kick, so a live note cannot have it. Off for the key and the job as
    // well: a hit is as loud as the miss before it, and both positions share one render (D-537).
    effective.set(pid::fx(pid::Fx::Output, pid::kFxEnabled), 0.0f);
}

std::size_t KickEngine::collectNotes(const MidiEvent* events, std::size_t numEvents,
                                     std::size_t numSamples) noexcept KM_REALTIME {
    const std::int64_t last = numSamples > 0 ? static_cast<std::int64_t>(numSamples) - 1 : 0;
    std::size_t count = 0;
    for (std::size_t i = 0; i < numEvents; ++i) {
        const MidiEvent& e = events[i];
        if ((e.status & 0xF0u) != 0x90u || e.data1 > 127 || e.data2 == 0 || e.data2 > 127) continue;
        if (count == notes_.size()) {
            ++droppedNoteOns_;
            continue;
        }
        const Note note{static_cast<std::size_t>(std::clamp<std::int64_t>(e.offset, 0, last)), e.data1, e.data2};
        // Insertion keeps offset order and, on one sample, arrival order. Hosts send events sorted, so
        // this is one comparison per note.
        std::size_t at = count++;
        for (; at > 0 && notes_[at - 1].offset > note.offset; --at) notes_[at] = notes_[at - 1];
        notes_[at] = note;
    }
    return count;
}

bool KickEngine::renderMissed() noexcept {
    if (!gate_.enter()) return false; // prepare(), release() or a reset() is at work: the note is gone
    const bool stored = prepared_ && renders_.renderMissed();
    if (stored) --cacheMisses_; // the note is started again and hits
    gate_.leave();
    return stored;
}

// ---- Player states: the declick weights and when they change ----

float KickEngine::PlayerState::weight() const noexcept KM_REALTIME {
    const float inv = 1.0f / static_cast<float>(len + 1);
    switch (phase) {
    case Phase::Free:
    case Phase::Waiting: return 0.0f;
    case Phase::Steady: return 1.0f;
    case Phase::In: return static_cast<float>(pos) * inv;
    case Phase::Out: return pos == 0 ? start : start * (1.0f - static_cast<float>(pos) * inv);
    }
    return 0.0f;
}

std::size_t KickEngine::PlayerState::untilChange() const noexcept KM_REALTIME {
    std::size_t n = std::numeric_limits<std::size_t>::max();
    if (phase == Phase::Free) return n;
    if (phase == Phase::Waiting) n = wait;
    if (phase == Phase::In || phase == Phase::Out) n = len - pos;
    return drain > 0 ? std::min(n, drain) : n;
}

void KickEngine::PlayerState::advance(std::size_t n) noexcept KM_REALTIME {
    if (phase == Phase::Free) return;
    if (phase == Phase::Waiting) wait -= n;
    if (phase == Phase::In || phase == Phase::Out) pos += n;
    if (phase == Phase::In && pos >= len) phase = Phase::Steady;
    if (phase == Phase::Out && pos >= len) phase = Phase::Free;
    if (drain > 0 && (drain -= n) == 0) phase = Phase::Free;
}

void KickEngine::enterMix(PlayerStates& states, std::size_t p) noexcept KM_REALTIME {
    using Phase = PlayerState::Phase;
    const std::size_t len = states[p].len;
    bool others = false;
    for (std::size_t i = 0; i < kNumPlayers; ++i) {
        PlayerState& s = states[i];
        if (i == p || !s.inMix()) continue;
        others = true;
        if (s.phase == Phase::Out && s.len == len) continue; // keeps its schedule (D-235)
        s.start = s.weight();
        s.phase = Phase::Out;
        s.pos = 0;
        s.len = len;
    }
    states[p].phase = others ? Phase::In : Phase::Steady;
    states[p].pos = 0;
}

// ---- Players ----

float KickEngine::stepValue(ParamId id) const noexcept KM_REALTIME {
    const ParamSpec* spec = ParamRegistry::instance().find(id);
    return spec != nullptr ? quantise(*spec, effective_.get(id)) : 0.0f;
}

void KickEngine::startSource(std::size_t p, const Note& note) noexcept KM_REALTIME {
    if (!renders_.usable()) return startVoice(p, note);
    // Key, lookup and job all read the same values at the same moment: the ones this note uses.
    RenderKey& key = renders_.nextKey();
    keyMemo_.make(effective_, {note.note, note.velocity, sampleRate_, dsp::RenderQuality::Reference, bpm_, curvesHash_},
                  key);
    Player& player = players_[p];
    player.render = renders_.play(key);
    if (player.render == nullptr) {
        ++cacheMisses_;
        startVoice(p, note);
        if (renders_.request(key, effective_, {note.note, note.velocity, bpm_, sampleRate_}, voice_.lengthSamples()))
            ++jobsPosted_;
        return;
    }
    ++cacheHits_;
    player.readPos = 0;
    // As the voice works it out (KickVoice::startCore), from the same steps.
    const float velocity = velocityGain(note.velocity, stepValue(pid::kVelGainDepth));
    const float gain = velocity * dbToGain(stepValue(pid::kMasterGain));
    player.smoothed = gain > 1.0f;
    player.gain.latch(velocity, gain);
}

void KickEngine::startVoice(std::size_t p, const Note& note) noexcept KM_REALTIME {
    // Hits do not come here, so the voice may be several changes behind.
    if (pendingParams_) {
        voice_.setParams(effective_);
        ++setParamsCalls_;
        pendingParams_ = false;
    }
    voice_.setTempo(bpm_);
    voice_.noteOnSlot(p, note.note, note.velocity);
    players_[p].smoothed = true;
    players_[p].gain.latch(velocityGain(note.velocity, stepValue(pid::kVelGainDepth)), voice_.slotPlaybackGain(p));
}

void KickEngine::endSource(std::size_t p) noexcept KM_REALTIME {
    if (players_[p].render != nullptr) renders_.endPlay(players_[p].render);
    players_[p].render = nullptr;
    voice_.releaseSlot(p);
}

void KickEngine::readRender(const Player& player, std::int64_t from, float* out, std::size_t n) noexcept KM_REALTIME {
    const std::size_t lead = from < 0 ? std::min(n, static_cast<std::size_t>(-from)) : 0;
    const std::size_t first = from < 0 ? 0 : static_cast<std::size_t>(from), frames = player.render->frames();
    const std::size_t count = lead < n && first < frames ? std::min(n - lead, frames - first) : 0;
    std::fill_n(out, lead, 0.0f);
    // Clamped here and not only before a smoothing stage: a gain of 1 or less has none (D-454).
    const float* const stored = player.render->samples();
    for (std::size_t i = 0; i < count; ++i) out[lead + i] = std::clamp(stored[first + i], -kSafetyCeiling, kSafetyCeiling);
    std::fill(out + lead + count, out + n, 0.0f);
}

void KickEngine::readSource(std::size_t p, float* out, std::size_t n, bool alone) noexcept KM_REALTIME {
    Player& player = players_[p];
    if (player.render != nullptr) {
        // Without a stage the render itself is the delay line: sample q of the note is q - entryDelay_ of
        // the render, so what is left to read at any moment is what a stage would still hold.
        const std::size_t delay = player.smoothed ? 0 : entryDelay_;
        readRender(player, static_cast<std::int64_t>(player.readPos) - static_cast<std::int64_t>(delay), out, n);
        player.readPos += n;
        return;
    }
    // Alone, the voice also does repitch work ahead of need, so that a note-on finds little left (D-248).
    voice_.processSlot(p, out, n, alone);
}

void KickEngine::addSmoothing(Player& player) noexcept KM_REALTIME {
    // What the stage holds, and before it what its detector still sees. In front of that the kick is faded in:
    // a sudden start would read as a peak and turn down what follows for as long as the release lasts.
    readRender(player, static_cast<std::int64_t>(player.readPos) - static_cast<std::int64_t>(past_.size()), past_.data(), past_.size());
    for (std::size_t i = 0; i < kFadedBefore; ++i) past_[i] *= static_cast<float>(i) / static_cast<float>(kFadedBefore);
    player.smoothing.reset();
    player.smoothing.processSmoothingOnly(past_.data(), past_.size());
    player.smoothed = true;
}

bool KickEngine::anySourceActive() const noexcept KM_REALTIME {
    for (std::size_t p = 0; p < kNumPlayers; ++p)
        if (sourceActive(p)) return true;
    return false;
}

std::size_t KickEngine::choosePlayer() const noexcept KM_REALTIME {
    for (std::size_t p = 0; p < kNumPlayers; ++p)
        if (playerStates_[p].phase == PlayerState::Phase::Free) return p;
    // None free: play the states forward to the sample on which the new note will enter the mix, the
    // entries of the notes still waiting included. One change is passed per turn, so this is short.
    PlayerStates ahead = playerStates_;
    for (std::size_t left = entryDelay_; left > 0;) {
        std::size_t n = left;
        for (const auto& s : ahead) n = std::min(n, s.untilChange());
        for (auto& s : ahead) s.advance(n);
        for (std::size_t p = 0; p < kNumPlayers; ++p)
            if (ahead[p].phase == PlayerState::Phase::Waiting && ahead[p].wait == 0) enterMix(ahead, p);
        left -= n;
    }
    std::size_t quietest = 0;
    for (std::size_t p = 1; p < kNumPlayers; ++p)
        if (ahead[p].weight() < ahead[quietest].weight()) quietest = p;
    return quietest;
}

void KickEngine::takePlayer(std::size_t p) noexcept KM_REALTIME {
    // The new note needs this player's source and smoothing stage now, but is heard only entryDelay_
    // samples from now. The smoothing stage still holds that many samples of the old note: they are
    // pushed out here (a fixed, small amount of work) and mixed on a ramp to zero. The stage's last
    // input is held behind them: a cut to zero there would read as a peak and turn them down.
    if (playerStates_[p].inMix()) { // a note that is still waiting was never heard: nothing to end
        Player& player = players_[p];
        if (player.smoothed) {
            std::fill(player.tail.begin(), player.tail.end(), player.last);
            player.smoothing.processSmoothingOnly(player.tail.data(), player.tail.size());
        } else {
            readSource(p, player.tail.data(), player.tail.size(), false); // no stage: its next samples
        }
        const float weight = playerStates_[p].weight();
        const float inv = 1.0f / static_cast<float>(entryDelay_ + 1);
        for (std::size_t i = 0; i < entryDelay_; ++i)
            player.tail[i] *= weight * player.gain.downAhead(i) * (static_cast<float>(entryDelay_ - i) * inv);
        // An earlier tail of this player ended when the note now taken entered the mix.
        player.tailLeft = entryDelay_;
    }
    freePlayer(p);
}

void KickEngine::freePlayer(std::size_t p) noexcept KM_REALTIME {
    if (playerStates_[p].inMix())
        endedReductionDb_ = std::max(endedReductionDb_, players_[p].smoothing.maxGainReductionDb());
    playerStates_[p] = PlayerState{};
    endSource(p);
}

void KickEngine::startNote(const Note& note) noexcept KM_REALTIME {
    remember(note);
    if (state_ == State::Idle) {
        verification_.reset();
        endedReductionDb_ = 0.0;
    }
    const bool fromSilence = state_ == State::Idle && width_.isSilent();
    // The fade of this note, as the voice quantises it, D-235: 2 to 5 ms, at least one sample.
    const double ms = std::clamp<double>(stepValue(pid::kDeclickMs), 2.0, 5.0);
    const auto declick = static_cast<std::size_t>(std::max(1L, std::lround(0.001 * ms * sampleRate_)));

    for (std::size_t p = 0; p < kNumPlayers; ++p) {
        PlayerState& s = playerStates_[p];
        // Two notes on one sample (a zero-length block between them): only the second is heard.
        if (s.phase == PlayerState::Phase::Waiting && s.wait == entryDelay_) freePlayer(p);
        // A kick that has ended is not faded out: it leaves the mix when its smoothing stage is empty,
        // which is not after the new note's entry, so the new note starts at full weight.
        if (s.phase != PlayerState::Phase::Free && s.drain == 0 && !sourceSounding(p)) s.drain = entryDelay_;
    }
    if (stereo_) {
        // The stage is linear, so a kick that still sounds and this one need no side of their own.
        if (widthDue_ == WidthDue::Nothing) widthDue_ = fromSilence ? WidthDue::Begin : WidthDue::Schedule;
        widthNext_ = stereoSettings(effective_);
        widthFade_ = declick;
        if (!widthMoves_.note(effective_, declick, widthDue_ == WidthDue::Begin)) widthDue_ = WidthDue::Nothing;
    }
    const std::size_t p = choosePlayer();
    if (playerStates_[p].phase != PlayerState::Phase::Free) takePlayer(p);

    startSource(p, note);
    players_[p].smoothing.reset();
    playerStates_[p].phase = PlayerState::Phase::Waiting;
    playerStates_[p].wait = entryDelay_;
    playerStates_[p].len = declick;
    setState(State::Sounding);
    gridPos_ = 0;
}

std::size_t KickEngine::mixPlayers(float* out, std::size_t n, std::size_t sample) noexcept KM_REALTIME {
    std::size_t used = 0, only = 0;
    for (std::size_t p = 0; p < kNumPlayers; ++p) {
        if (playerStates_[p].phase == PlayerState::Phase::Free) continue;
        ++used;
        only = p;
    }
    const bool alone = used == 1;
    if (state_ == State::Sounding) {
        if (alone) {
            // Rendered in grid steps up to the end of the kick, then limited and mixed in one go.
            std::size_t done = 0;
            do {
                const std::size_t step = std::min(n - done, kGrid - (gridPos_ + done) % kGrid);
                readSource(only, chunk_.data() + done, step, true);
                done += step;
            } while (done < n && ((gridPos_ + done) % kGrid != 0 || sourceActive(only)));
            n = done;
        } else {
            n = std::min(n, kGrid - gridPos_);
        }
    }
    const float* master = nullptr;
    std::size_t first = 0; // from here on the host's curve counts
    if (gainMoves_.moves()) {
        float db = 0.0f;
        for (std::size_t i = 0; i < n; ++i) {
            const float next = gainMoves_.at(sample + i);
            if (!gainMoves_.left()) first = i + 1;
            master_[i] = i > 0 && next == db ? master_[i - 1] : dbToGain(next);
            db = next;
        }
        master = master_.data();
    }
    std::fill_n(out, n, 0.0f);
    for (std::size_t p = 0; p < kNumPlayers; ++p) {
        Player& player = players_[p];
        if (player.tailLeft > 0) {
            const std::size_t m = std::min(n, player.tailLeft);
            const float* tail = player.tail.data() + (player.tail.size() - player.tailLeft);
            for (std::size_t i = 0; i < m; ++i) out[i] += tail[i];
            player.tailLeft -= m;
        }
        const PlayerState& s = playerStates_[p];
        if (s.phase == PlayerState::Phase::Free) continue;

        float* x = chunk_.data();
        if (!alone || state_ != State::Sounding) readSource(p, x, n, false); // else rendered above
        const bool moves = player.gain.next(master, first, n, ups_.data(), downs_.data());
        const float* const ups = ups_.data();
        std::size_t from = player.smoothed ? 0 : n; // the first sample that goes through the smoothing stage
        if (moves && !player.smoothed) {
            from = static_cast<std::size_t>(std::find_if(ups, ups + n, [](float g) { return g > 1.0f; }) - ups);
            if (from < n) { // the gain passes 1: the note needs a stage from this very sample on
                player.readPos -= n - from;
                addSmoothing(player);
                readSource(p, x + from, n - from, false);
            }
        }
        if (from < n) {
            const float up = player.gain.up();
            for (std::size_t i = from; i < n; ++i) x[i] = std::clamp(x[i] * (moves ? ups[i] : up), -kSafetyCeiling, kSafetyCeiling); // D-454
            player.last = x[n - 1];
            player.smoothing.processSmoothingOnly(x + from, n - from);
        }
        if (moves) {
            const float* const downs = downs_.data();
            for (std::size_t i = 0; i < n; ++i) x[i] *= downs[i];
        } else {
            const float down = player.gain.down();
            for (std::size_t i = 0; i < n; ++i) x[i] *= down;
        }
        const float inv = 1.0f / static_cast<float>(s.len + 1);
        switch (s.phase) {
        case PlayerState::Phase::Free:
        case PlayerState::Phase::Waiting: break; // only the stage's delay line fills
        case PlayerState::Phase::Steady:
            for (std::size_t i = 0; i < n; ++i) out[i] += x[i];
            break;
        case PlayerState::Phase::In:
            for (std::size_t i = 0; i < n; ++i) out[i] += x[i] * (static_cast<float>(s.pos + i + 1) * inv);
            break;
        case PlayerState::Phase::Out:
            for (std::size_t i = 0; i < n; ++i)
                out[i] += x[i] * (s.start * (1.0f - static_cast<float>(s.pos + i + 1) * inv));
            break;
        }
    }
    return n;
}

std::size_t KickEngine::renderSum(float* out, std::size_t n, std::size_t sample) noexcept KM_REALTIME {
    std::size_t pos = 0;
    while (pos < n && state_ != State::Idle) {
        // Up to the next sample on which anything changes: a note enters, a fade or a drain ends, the
        // last source is seen to have ended (read once per grid step, header), or the flush ends.
        std::size_t take = std::min(n - pos, kChunk);
        if (state_ == State::Flushing) take = std::min(take, flushLeft_);
        for (const auto& s : playerStates_) take = std::min(take, s.untilChange());
        take = mixPlayers(out + pos, take, sample + pos);
        for (std::size_t p = 0; p < kNumPlayers; ++p) {
            PlayerState next = playerStates_[p];
            next.advance(take);
            if (next.phase == PlayerState::Phase::Free && playerStates_[p].phase != PlayerState::Phase::Free) freePlayer(p);
            else playerStates_[p] = next;
        }
        for (std::size_t p = 0; p < kNumPlayers; ++p)
            if (playerStates_[p].phase == PlayerState::Phase::Waiting && playerStates_[p].wait == 0) enterMix(playerStates_, p);
        if (state_ == State::Sounding) {
            gridPos_ = (gridPos_ + take) % kGrid;
            if (gridPos_ == 0 && !anySourceActive()) {
                setState(State::Flushing);
                flushLeft_ = static_cast<std::size_t>(latencySamples());
            }
        } else {
            flushLeft_ -= take;
            if (flushLeft_ == 0) {
                setState(State::Idle);
                for (std::size_t p = 0; p < kNumPlayers; ++p) freePlayer(p);
            }
        }
        pos += take;
    }
    return pos;
}

void KickEngine::render(AudioOut out, std::size_t n, std::size_t sample) noexcept KM_REALTIME {
    if (n == 0) return;
    if (widthDue_ == WidthDue::Begin) width_.begin(widthNext_);
    if (widthDue_ == WidthDue::Schedule) width_.schedule(widthNext_, entryDelay_, widthFade_);
    widthDue_ = WidthDue::Nothing;
    const std::size_t sounded = renderSum(out.left, n, sample);
    std::fill(out.left + sounded, out.left + n, 0.0f);
    // The host's points lead the width stage until the engine is idle, a sample that no cutting moves. What the
    // stage has got from then on is silence, and it runs out with the settings it has: were it led on, it would
    // never rest while a line goes on.
    const std::size_t led = out.right != nullptr && widthMoves_.leads() ? sounded : 0;
    // Both stages give the same samples for any partition: without a side, one run over what sounded.
    if (out.right == nullptr || (led == 0 && width_.isOff())) {
        if (sounded > 0) verification_.processVerificationOnly(out.left, sounded);
        if (out.right != nullptr) std::copy_n(out.left, n, out.right);
        widthMoves_.pass(n);
        if (state_ == State::Idle) widthMoves_.reset();
        return;
    }
    for (std::size_t pos = 0, k = 0; pos < n; pos += k) {
        k = std::min((pos < led ? led : n) - pos, kChunk);
        float* const mid = out.left + pos;
        std::copy_n(mid, k, early_.begin());
        if (pos < sounded) verification_.processVerificationOnly(mid, std::min(k, sounded - pos));
        if (pos < led) widthMoves_.process(width_, sample + pos, early_.data(), mid, mid, out.right + pos, k);
        else width_.process(early_.data(), mid, mid, out.right + pos, k);
    }
    widthMoves_.pass(n - led);
    if (state_ == State::Idle) widthMoves_.reset();
}

void KickEngine::processBlock(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                              const MidiEvent* events, std::size_t numEvents, const HostMoves* moves) noexcept KM_REALTIME {
    KM_AUDIO_SCOPE;
    if (out.right == out.left) out.right = nullptr; // one buffer is one channel
    if (!gate_.enter()) { // prepare() or release() is at work, or a reset() on another thread
        silent(out, numSamples);
        return;
    }
    if (resetDue_.load(std::memory_order_seq_cst)) { // the reset() that met the last block
        silence();
        if (prepared_) verification_.reset();
    }
    if (prepared_) playBlock(out, numSamples, hostValues, bpm, events, numEvents, moves);
    else silent(out, numSamples);
    gate_.leave();
}

void KickEngine::playBlock(AudioOut out, std::size_t numSamples, const float* hostValues, double bpm,
                           const MidiEvent* events, std::size_t numEvents, const HostMoves* moves) noexcept KM_REALTIME {
    // Before the notes: nothing may be inserted, so nothing evicted, while a note looks for its render.
    if (renders_.usable()) renders_.beginBlock();
    updateValues(hostValues); // before the guard: a denormal host value is sanitised like any other
    const dsp::ScopedNoDenormals noDenormals;
    if (bpm == bpm) bpm_ = clampBpm(bpm); // NaN keeps the last tempo

    stereo_ = out.right != nullptr;
    if (!stereo_) { // the host took a channel away; the next note sets the width again
        widthDue_ = WidthDue::Nothing;
        if (!width_.isOff()) width_.reset();
        widthMoves_.reset();
    }
    const bool moving = moves != nullptr && moves->points->sent() && numSamples > 0;
    const std::size_t at = moving ? moves->at : 0; // this call's first sample in the host's block
    if (moving) {
        gainMoves_.begin(*moves->points, macros_, base_);
        if (stereo_) widthMoves_.beginBlock(*moves->points, macros_, base_);
    }

    const std::size_t count = collectNotes(events, numEvents, numSamples);
    std::size_t pos = 0;
    for (std::size_t i = 0; i < count; ++i) {
        render(out.from(pos), notes_[i].offset - pos, at + pos);
        pos = notes_[i].offset;
        // Of notes on one sample only the last is heard: the voice drops a kick that never sounded.
        if (i + 1 < count && notes_[i + 1].offset == pos) continue;
        startNote(notes_[i]);
    }
    render(out.from(pos), numSamples - pos, at + pos);
    if (moving) {
        gainMoves_.end();
        widthMoves_.endBlock();
    }
    idle_.store(state_ == State::Idle && width_.isSilent(), std::memory_order_relaxed);
    playedSamples_ += numSamples;
}

// ---- Pre-warm ----

void KickEngine::remember(const Note& note) noexcept KM_REALTIME {
    // Everything in front of its old place moves back by one; a new note pushes the oldest out.
    std::uint8_t number = note.note, velocity = note.velocity;
    for (std::size_t i = 0; i < recentNotes_.size(); ++i) {
        const std::uint8_t old = recentNotes_[i].load(std::memory_order_relaxed);
        recentNotes_[i].store(number, std::memory_order_relaxed);
        std::swap(recentVelocities_[i], velocity);
        if (old == note.note || old == kNoNote) return;
        number = old;
    }
}

RecentNotes KickEngine::recentNotes() const noexcept {
    RecentNotes out;
    // While remember() moves them, a note can be seen twice, which append() refuses, or not at all.
    for (const auto& note : recentNotes_) (void)out.append(note.load(std::memory_order_relaxed));
    return out;
}

bool KickEngine::forgetRenders(const RecentNotes& recent) noexcept KM_REALTIME {
    KM_AUDIO_SCOPE;
    if (!gate_.enter()) return false;
    for (std::size_t i = 0; i < recentNotes_.size(); ++i) {
        recentNotes_[i].store(i < recent.count ? recent.notes[i] : kNoNote, std::memory_order_relaxed);
        recentVelocities_[i] = 127; // a state does not hold them
    }
    renders_.dropAll();
    gate_.leave();
    return true;
}

bool KickEngine::prewarm(bool now) noexcept KM_REALTIME {
    KM_AUDIO_SCOPE;
    if (!gate_.enter()) return false;
    if (prepared_ && renders_.serving()) updateWarming(now);
    gate_.leave();
    return true;
}

namespace {
/// No difference but in values that are not in the render key, such as the master gain or the width.
bool sameRender(const ParamValues& a, const ParamValues& b) noexcept KM_REALTIME {
    if (a == b) return true;
    const auto& registry = ParamRegistry::instance();
    for (std::size_t i = 0; i < registry.size(); ++i)
        if (registry[i].keyed && a.at(i) != b.at(i)) return false;
    return true;
}
} // namespace

void KickEngine::updateWarming(bool now) noexcept KM_REALTIME {
    bool changed = false;
    if (valuesTouched_) changed = !sameRender(effective_, seen_); // drawn curves change with a load only: `now`
    if (bpm_ != seenBpm_) changed = changed || (usesTempo(effective_) && bpmKeyWord(bpm_) != bpmKeyWord(seenBpm_));
    if (changed) {
        renders_.giveUpWarming();
        warmDue_ = false;
        warmResting_ = true;
        restSince_ = playedSamples_;
        seen_ = effective_;
    }
    valuesTouched_ = false;
    seenBpm_ = bpm_;
    const auto rested = static_cast<double>(playedSamples_ - restSince_);
    if (now || warmFresh_ || (warmResting_ && rested >= 0.001 * kWarmRestMs * sampleRate_)) {
        warmDue_ = true;
        warmFresh_ = warmResting_ = false;
    }
    if (!warmDue_ || renders_.dropping()) return;
    warmDue_ = false;
    postWarmRequest();
}

void KickEngine::postWarmRequest() noexcept KM_REALTIME {
    const auto frames = static_cast<std::size_t>(static_cast<double>(stepValue(pid::kVoiceLengthSec)) * sampleRate_);
    if (CachedRender::bytesFor(frames, 1) > InstanceRenders::kMaxEntryBytes) return; // such kicks play live
    WarmRequest& request = renders_.nextWarmRequest();
    request.effective = effective_;
    request.curvesHash = curvesHash_;
    request.bpm = bpm_;
    request.sampleRate = sampleRate_;
    request.count = 0;
    RecentNotes notes = recentNotes();
    for (std::size_t i = 0; i < notes.count; ++i) request.notes[request.count++] = {notes.notes[i], recentVelocities_[i]};
    for (std::uint8_t note = 24; note <= 35; ++note)
        if (notes.append(note)) request.notes[request.count++] = {note, 127};
    static_assert(RecentNotes::kMax == WarmRequest::kMaxNotes);
    renders_.warm();
    ++warmupsPosted_;
}

} // namespace km::engine
