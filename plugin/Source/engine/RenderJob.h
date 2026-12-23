#pragma once
// One background render as the audio thread asks for it (P4-CCH-003, D-470). Key, values and request
// are copied at one moment of the note-on, so nothing that changes later can reach the render.
// Drawn curves are not carried: they do not sound yet (D-465), the key holds their hash.

#include "engine/ParamValues.h"
#include "engine/ReferenceRenderer.h"
#include "engine/RenderKey.h"

#include <cstdint>

namespace km::engine {

struct RenderJob {
    std::uint64_t number = 0; ///< counts the jobs of one engine since its worker started, from 1
    RenderKey key;            ///< what the finished render is filed under
    ParamValues effective;    ///< after macros
    RenderRequest request;
};

} // namespace km::engine
