#include "engine/RenderKey.h"

#include "engine/TempoTime.h"
#include "engine/Velocity.h"

#include "engine/Curves.h"

#include <array>
#include <bit>
#include <cmath>
#include <xxhash.h>

namespace km::engine {

void makeRenderKey(const ParamValues& effective, const RenderContext& ctx, RenderKey& out) noexcept KM_REALTIME {
    makeRenderKey(effective, ctx, out, kDspVersion);
}

void makeRenderKey(const ParamValues& effective, const RenderContext& ctx, RenderKey& out,
                   std::int64_t dspVersion) noexcept KM_REALTIME {
    const auto& reg = ParamRegistry::instance();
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
    put(static_cast<std::int64_t>(reg.size()));
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const auto& spec = reg[i];
        if (!spec.keyed) continue;
        put(quantisedSteps(spec, effective.at(i)));
    }
    out.words = n;
    out.hash = XXH3_64bits(out.data.data(), static_cast<std::size_t>(n) * sizeof(std::int64_t));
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
