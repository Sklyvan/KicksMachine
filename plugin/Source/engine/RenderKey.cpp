#include "engine/RenderKey.h"

#include "engine/TempoTime.h"
#include "engine/Velocity.h"

#include <cmath>
#include <xxhash.h>

namespace km::engine {

void makeRenderKey(const ParamValues& effective, const RenderContext& ctx, RenderKey& out) noexcept {
    const auto& reg = ParamRegistry::instance();
    std::uint32_t n = 0;
    auto put = [&](std::int64_t w) { out.data[n++] = w; };

    put(kDspVersion);
    put(kParamSchemaVersion);
    put(ctx.note);
    put(std::llround(ctx.sampleRate * 1000.0));
    put(ctx.quality);
    put(velocityAffectsTimbre(effective) ? velocityBucket(ctx.velocity, effective.getInt(pid::kVelBuckets)) : -1);
    put(usesTempo(effective) ? bpmKeyWord(ctx.bpm) : -1); // the voice renders quantiseBpm(bpm)
    put(static_cast<std::int64_t>(reg.size()));
    for (std::size_t i = 0; i < reg.size(); ++i) {
        const auto& spec = reg[i];
        if (!spec.keyed) continue;
        put(quantisedSteps(spec, effective.at(i)));
    }
    out.words = n;
    out.hash = XXH3_64bits(out.data.data(), static_cast<std::size_t>(n) * sizeof(std::int64_t));
}

} // namespace km::engine
