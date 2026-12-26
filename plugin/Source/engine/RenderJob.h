#pragma once
// One background render as the audio thread asks for it (P4-CCH-003, D-470). Key, values and request
// are copied at one moment of the note-on, so nothing that changes later can reach the render.
// Drawn curves are not carried: they do not sound yet (D-465), the key holds their hash.

#include "engine/ParamValues.h"
#include "engine/ReferenceRenderer.h"
#include "engine/RenderKey.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace km::engine {

struct RenderJob {
    std::uint64_t number = 0; ///< counts the jobs of one engine since its worker started, from 1
    RenderKey key;            ///< what the finished render is filed under
    ParamValues effective;    ///< after macros
    RenderRequest request;
    std::uint64_t epoch = 0;  ///< how often the engine had dropped its renders by then: an older one is not kept
};

/// Renders for notes that may come (P4-CCH-010): one state and the notes to make with it, in this order.
struct WarmRequest {
    static constexpr std::size_t kMaxNotes = 12;
    struct Note {
        std::uint8_t note = 0, velocity = 0;
    };
    std::uint64_t number = 0; ///< from 1
    std::uint64_t epoch = 0;  ///< as in RenderJob
    ParamValues effective;    ///< after macros
    std::uint64_t curvesHash = 0;
    double bpm = 120.0;
    double sampleRate = 48000.0;
    std::array<Note, kMaxNotes> notes{};
    std::size_t count = 0;
};

} // namespace km::engine
