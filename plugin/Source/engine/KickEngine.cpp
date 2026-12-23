#include "engine/KickEngine.h"

#include "dsp/Denormals.h"
#include "engine/HostParams.h"
#include "engine/Macros.h"
#include "engine/TempoTime.h"

#include <algorithm>
#include <cstring>

namespace km::engine {

KickEngine::KickEngine() {
    const auto list = hostParams(); // builds the registry and the list, off the audio thread
    hostCount_ = std::min(list.size(), hostIndex_.size());
    for (std::size_t i = 0; i < hostCount_; ++i) hostIndex_[i] = list[i].index;
}

bool KickEngine::prepare(double sampleRate, int maxBlock) {
    prepared_ = false;
    state_ = State::Idle;
    latency_ = 0;
    if (!(sampleRate >= kMinSampleRate && sampleRate <= kMaxSampleRate)) return false; // NaN too
    const int block = std::max(1, maxBlock);
    voice_.prepare(sampleRate, block, dsp::RenderQuality::Live);
    limiter_.setCeilingDb(kCeilingDb);
    limiter_.prepare(sampleRate, block); // caps its own chunk, so a huge maxBlock costs no memory
    latency_ = limiter_.latencySamples();
    pendingParams_ = true;
    prepared_ = true;
    return true;
}

void KickEngine::reset() noexcept KM_REALTIME {
    state_ = State::Idle;
    if (!prepared_) return;
    voice_.reset();
    limiter_.reset();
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

void KickEngine::startNote(const Note& note) noexcept KM_REALTIME {
    if (state_ == State::Idle) limiter_.reset();
    if (pendingParams_) {
        voice_.setParams(effective_);
        ++setParamsCalls_;
        pendingParams_ = false;
    }
    voice_.setTempo(bpm_);
    voice_.noteOn(note.note, note.velocity);
    state_ = State::Sounding;
    gridPos_ = 0;
}

void KickEngine::render(float* out, std::size_t n) noexcept KM_REALTIME {
    std::size_t pos = 0;
    while (pos < n && state_ != State::Idle) {
        std::size_t take = n - pos;
        if (state_ == State::Sounding) {
            // One grid step at a time: the voice's activity is read only on the grid (header).
            take = std::min(take, KickVoice::kSubBlock - gridPos_);
            voice_.process(out + pos, take);
            gridPos_ = (gridPos_ + take) % KickVoice::kSubBlock;
            if (gridPos_ == 0 && !voice_.isActive()) {
                state_ = State::Flushing;
                flushLeft_ = static_cast<std::size_t>(latency_);
            }
        } else {
            take = std::min(take, flushLeft_);
            std::fill_n(out + pos, take, 0.0f);
            flushLeft_ -= take;
            if (flushLeft_ == 0) state_ = State::Idle;
        }
        pos += take;
    }
    // The limiter gives the same samples for any partition, so it runs once over what sounded.
    limiter_.process(out, pos);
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
