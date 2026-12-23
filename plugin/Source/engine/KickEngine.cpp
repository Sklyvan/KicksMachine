#include "engine/KickEngine.h"

#include "dsp/Denormals.h"
#include "engine/HostParams.h"
#include "engine/Macros.h"
#include "engine/ParamIds.h"
#include "engine/TempoTime.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace km::engine {

KickEngine::KickEngine(RenderExecutor* executor) : executor_(executor) {
    const auto list = hostParams(); // builds the registry and the list, off the audio thread
    hostCount_ = std::min(list.size(), hostIndex_.size());
    for (std::size_t i = 0; i < hostCount_; ++i) hostIndex_[i] = list[i].index;
    const auto& registry = ParamRegistry::instance();
    declickIndex_ = registry.indexOf(pid::kDeclickMs).value_or(0);
    declickSpec_ = &registry[declickIndex_];
}

KickEngine::~KickEngine() { release(); }

void KickEngine::release() {}

bool KickEngine::prepare(double sampleRate, int maxBlock) {
    prepared_ = false;
    state_ = State::Idle;
    latency_ = 0;
    if (!(sampleRate >= kMinSampleRate && sampleRate <= kMaxSampleRate)) return false; // NaN too
    const int block = std::max(1, maxBlock);
    voice_.prepare(sampleRate, block, dsp::RenderQuality::Live);
    verification_.setCeilingDb(kCeilingDb);
    verification_.prepare(sampleRate, block); // caps its own chunk, so a huge maxBlock costs no memory
    latency_ = verification_.latencySamples();
    entryDelay_ = static_cast<std::size_t>(verification_.smoothingLatencySamples());
    for (auto& player : players_) {
        player.smoothing.setCeilingDb(kCeilingDb);
        player.smoothing.prepare(sampleRate, static_cast<int>(kChunk));
        player.tail.assign(entryDelay_, 0.0f);
        player.tailLeft = 0;
    }
    playerStates_.fill({});
    endedReductionDb_ = 0.0;
    sampleRate_ = sampleRate;
    pendingParams_ = true;
    prepared_ = true;
    return true;
}

void KickEngine::reset() noexcept KM_REALTIME {
    state_ = State::Idle;
    if (!prepared_) return;
    voice_.reset();
    verification_.reset(); // the players' stages are reset by their next note
    for (auto& player : players_) player.tailLeft = 0;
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
    applyMacros(macros_, base_, effective_);
    pendingParams_ = true;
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

void KickEngine::startSource(std::size_t p, const Note& note) noexcept KM_REALTIME {
    voice_.noteOnSlot(p, note.note, note.velocity);
}

void KickEngine::readSource(std::size_t p, float* out, std::size_t n, bool alone) noexcept KM_REALTIME {
    // Alone, the voice also does repitch work ahead of need, so that a note-on finds little left (D-248).
    voice_.processSlot(p, out, n, alone);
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
        std::fill(player.tail.begin(), player.tail.end(), player.last);
        player.smoothing.processSmoothingOnly(player.tail.data(), player.tail.size());
        const float weight = playerStates_[p].weight() * player.down;
        const float inv = 1.0f / static_cast<float>(entryDelay_ + 1);
        for (std::size_t i = 0; i < entryDelay_; ++i)
            player.tail[i] *= weight * (static_cast<float>(entryDelay_ - i) * inv);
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
    if (state_ == State::Idle) {
        verification_.reset();
        endedReductionDb_ = 0.0;
    }
    if (pendingParams_) {
        voice_.setParams(effective_);
        // As the voice quantises it, D-235: 2 to 5 ms, at least one sample.
        const double ms = quantise(*declickSpec_, effective_.at(declickIndex_));
        declick_ = static_cast<std::size_t>(
            std::max(1L, std::lround(0.001 * std::clamp(ms, 2.0, 5.0) * sampleRate_)));
        ++setParamsCalls_;
        pendingParams_ = false;
    }
    voice_.setTempo(bpm_);

    for (std::size_t p = 0; p < kNumPlayers; ++p) {
        PlayerState& s = playerStates_[p];
        // Two notes on one sample (a zero-length block between them): only the second is heard.
        if (s.phase == PlayerState::Phase::Waiting && s.wait == entryDelay_) freePlayer(p);
        // A kick that has ended is not faded out: it leaves the mix when its smoothing stage is empty,
        // which is not after the new note's entry, so the new note starts at full weight.
        if (s.phase != PlayerState::Phase::Free && s.drain == 0 && !sourceActive(p)) s.drain = entryDelay_;
    }
    const std::size_t p = choosePlayer();
    if (playerStates_[p].phase != PlayerState::Phase::Free) takePlayer(p);

    startSource(p, note);
    Player& player = players_[p];
    const float gain = sourceGain(p);
    player.up = std::max(gain, 1.0f);
    player.down = std::min(gain, 1.0f);
    player.smoothing.reset();
    playerStates_[p].phase = PlayerState::Phase::Waiting;
    playerStates_[p].wait = entryDelay_;
    playerStates_[p].len = declick_;
    state_ = State::Sounding;
    gridPos_ = 0;
}

std::size_t KickEngine::mixPlayers(float* out, std::size_t n) noexcept KM_REALTIME {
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
        for (std::size_t i = 0; i < n; ++i) x[i] = std::clamp(x[i] * player.up, -kSafetyCeiling, kSafetyCeiling); // D-454
        player.last = x[n - 1];
        player.smoothing.processSmoothingOnly(x, n);
        const float down = player.down, inv = 1.0f / static_cast<float>(s.len + 1);
        switch (s.phase) {
        case PlayerState::Phase::Free:
        case PlayerState::Phase::Waiting: break; // only the stage's delay line fills
        case PlayerState::Phase::Steady:
            for (std::size_t i = 0; i < n; ++i) out[i] += x[i] * down;
            break;
        case PlayerState::Phase::In:
            for (std::size_t i = 0; i < n; ++i) out[i] += x[i] * down * (static_cast<float>(s.pos + i + 1) * inv);
            break;
        case PlayerState::Phase::Out:
            for (std::size_t i = 0; i < n; ++i)
                out[i] += x[i] * down * (s.start * (1.0f - static_cast<float>(s.pos + i + 1) * inv));
            break;
        }
    }
    return n;
}

void KickEngine::render(float* out, std::size_t n) noexcept KM_REALTIME {
    std::size_t pos = 0;
    while (pos < n && state_ != State::Idle) {
        // Up to the next sample on which anything changes: a note enters, a fade or a drain ends, the
        // last source is seen to have ended (read once per grid step, header), or the flush ends.
        std::size_t take = std::min(n - pos, kChunk);
        if (state_ == State::Flushing) take = std::min(take, flushLeft_);
        for (const auto& s : playerStates_) take = std::min(take, s.untilChange());
        take = mixPlayers(out + pos, take);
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
                state_ = State::Flushing;
                flushLeft_ = static_cast<std::size_t>(latency_);
            }
        } else {
            flushLeft_ -= take;
            if (flushLeft_ == 0) {
                state_ = State::Idle;
                for (std::size_t p = 0; p < kNumPlayers; ++p) freePlayer(p);
            }
        }
        pos += take;
    }
    // The stage gives the same samples for any partition, so it runs once over what sounded.
    if (pos > 0) verification_.processVerificationOnly(out, pos);
    std::fill(out + pos, out + n, 0.0f);
}

void KickEngine::processBlock(float* mono, std::size_t numSamples, const float* hostValues, double bpm,
                              const MidiEvent* events, std::size_t numEvents) noexcept KM_REALTIME {
    if (!prepared_) {
        std::fill_n(mono, numSamples, 0.0f);
        return;
    }
    updateValues(hostValues); // before the guard: a denormal host value is sanitised like any other
    const dsp::ScopedNoDenormals noDenormals;
    if (bpm == bpm) bpm_ = clampBpm(bpm); // NaN keeps the last tempo

    const std::size_t count = collectNotes(events, numEvents, numSamples);
    std::size_t pos = 0;
    for (std::size_t i = 0; i < count; ++i) {
        render(mono + pos, notes_[i].offset - pos);
        pos = notes_[i].offset;
        // Of notes on one sample only the last is heard: the voice drops a kick that never sounded.
        if (i + 1 < count && notes_[i + 1].offset == pos) continue;
        startNote(notes_[i]);
    }
    render(mono + pos, numSamples - pos);
}

} // namespace km::engine
