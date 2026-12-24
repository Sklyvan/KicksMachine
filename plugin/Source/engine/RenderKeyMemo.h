#pragma once
// RenderKeyMemo: makeRenderKey() for the notes of one engine, without rounding every parameter again
// while none has changed (docs/contracts/note-on-cost.md, D-574). Used by: KickEngine at note-on.
//
// STUB until implemented: it makes the whole key every time, so its keys are right and it saves nothing.

#include "dsp/Realtime.h"
#include "engine/ParamValues.h"
#include "engine/RenderKey.h"

#include <cstdint>

namespace km::engine {

class RenderKeyMemo {
public:
    /// out = the key makeRenderKey(effective, context, out) makes, bit for bit.
    void make(const ParamValues& effective, const RenderContext& context, RenderKey& out) noexcept KM_REALTIME {
        ++walks_;
        makeRenderKey(effective, context, out);
    }
    /// How often every parameter was rounded to its display step.
    [[nodiscard]] std::uint64_t walks() const noexcept { return walks_; }

private:
    std::uint64_t walks_ = 0;
};

} // namespace km::engine
