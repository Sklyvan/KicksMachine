#pragma once
// RenderKeyMemo: makeRenderKey() for the notes of one engine, without rounding every parameter again
// while none has changed (docs/contracts/note-on-cost.md, D-574). Used by: KickEngine at note-on.
//
// It compares the parameter values themselves, all bytes, at every note: nobody has to report a change, so
// none can be missed (a stale key plays the wrong cached kick). Only the parameter words are kept; the header
// words (note, rate, quality, velocity bucket, tempo, curves) and the hash are made anew each time. The level
// lanes are parameters like any other. One thread; about 12 KB.

#include "dsp/Realtime.h"
#include "engine/ParamValues.h"
#include "engine/RenderKey.h"

#include <cstdint>

namespace km::engine {

class RenderKeyMemo {
public:
    /// out = the key makeRenderKey(effective, context, out) makes, bit for bit.
    void make(const ParamValues& effective, const RenderContext& context, RenderKey& out) noexcept KM_REALTIME;
    /// How often every parameter was rounded to its display step.
    [[nodiscard]] std::uint64_t walks() const noexcept { return walks_; }

private:
    ParamValues params_; ///< what the parameter words of key_ were made from
    RenderKey key_;
    std::uint64_t walks_ = 0;
};

} // namespace km::engine
