#include "engine/RenderKey.h"

#include "engine/RenderKeyMemo.h"
#include "engine/TempoTime.h"
#include "engine/Velocity.h"

#include "engine/Curves.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <type_traits>
#include <xxhash.h>

namespace km::engine {

void makeRenderKey(const ParamValues& effective, const RenderContext& ctx, RenderKey& out) noexcept KM_REALTIME {
    makeRenderKey(effective, ctx, out, kDspVersion);
}

namespace {

void putHeader(const ParamValues& effective, const RenderContext& ctx, RenderKey& out, std::int64_t dspVersion) noexcept KM_REALTIME {
    std::uint32_t n = 0;
    auto put = [&](std::int64_t w) { out.data[n++] = w; };
    put(dspVersion);
    put(kParamSchemaVersion);
    put(ctx.note);
    put(sampleRateKeyWord(ctx.sampleRate));
    put(qualityKeyWord(ctx.quality));
    put(velocityAffectsTimbre(effective) ? velocityBucket(ctx.velocity, effective.getInt(pid::kVelBuckets)) : -1);
    put(usesTempo(effective) ? bpmKeyWord(ctx.bpm) : -1);
    put(static_cast<std::int64_t>(ctx.curvesHash));
    put(static_cast<std::int64_t>(ParamRegistry::instance().size()));
}

void putHash(RenderKey& out) noexcept KM_REALTIME {
    out.hash = XXH3_64bits(out.data.data(), static_cast<std::size_t>(out.words) * sizeof(std::int64_t));
}

} // namespace

void makeRenderKey(const ParamValues& effective, const RenderContext& ctx, RenderKey& out,
                   std::int64_t dspVersion) noexcept KM_REALTIME {
    putHeader(effective, ctx, out, dspVersion);
    const auto& reg = ParamRegistry::instance();
    std::uint32_t n = RenderKey::kHeaderWords;
    for (std::size_t i = 0; i < reg.size(); ++i)
        if (reg[i].keyed) out.data[n++] = quantisedSteps(reg[i], effective.at(i));
    out.words = n;
    putHash(out);
}

void RenderKeyMemo::make(const ParamValues& effective, const RenderContext& context, RenderKey& out) noexcept KM_REALTIME {
    // Compared as bytes: a NaN that stays is not a change, and -0 for 0 is one that costs a walk.
    static_assert(std::is_trivially_copyable_v<ParamValues>);
    if (walks_ != 0 && std::memcmp(&params_, &effective, sizeof params_) == 0) {
        putHeader(effective, context, key_, kDspVersion);
        putHash(key_);
    } else {
        ++walks_;
        params_ = effective;
        makeRenderKey(effective, context, key_);
    }
    out.hash = key_.hash;
    out.words = key_.words;
    std::copy_n(key_.data.begin(), key_.words, out.data.begin());
}

std::uint64_t hashCurves(const CurveSet& curves) noexcept KM_REALTIME {
    if (curves.empty()) return 0;
    constexpr std::size_t kWords = pid::kNumShaperGroups * (1 + 3 * kMaxCurvePoints);
    std::array<std::uint32_t, kWords> buf{};
    std::size_t n = 0;
    for (std::size_t g = 0; g < pid::kNumShaperGroups; ++g) {
        buf[n++] = curves.count[g];
        for (const auto& p : curves.curve(g)) {
            buf[n++] = std::bit_cast<std::uint32_t>(p.x);
            buf[n++] = std::bit_cast<std::uint32_t>(p.y);
            buf[n++] = std::bit_cast<std::uint32_t>(p.tension);
        }
    }
    const auto h = XXH3_64bits(buf.data(), n * sizeof(std::uint32_t));
    return h == 0 ? 1 : h; // 0 is reserved for "no curves"
}

} // namespace km::engine
