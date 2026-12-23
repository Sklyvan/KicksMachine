#pragma once
// Shared helpers of the cached playback tests (docs/contracts/P4-CCH-003.md): an executor that does
// nothing until the test tells it to, and the oracle of a hit. The oracle is written from the contract
// (entry = ReferenceRenderer at its default options, hit = entry x the voice's playback gain, delayed by
// the engine latency), never from KickEngine code.

#include "LimiterSplit.h"

#include "engine/ReferenceRenderer.h"
#include "engine/RenderCache.h"
#include "engine/RenderExecutor.h"
#include "engine/RenderHandoff.h"
#include "engine/RenderKey.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace km::test::cached {

/// The worker's steps one by one, on the test's own thread: render, then deliver, each when asked.
/// Every finished render comes from renderNext() (the client counts them, contract Amendment 2).
class ManualExecutor final : public km::engine::RenderExecutor {
public:
    ~ManualExecutor() override { km::engine::CachedRender::destroy(held); }
    bool start(km::engine::RenderClient& c) noexcept override {
        if (refuse) return false;
        client = &c;
        ++starts;
        return true;
    }
    void stop(km::engine::RenderClient& c) noexcept override {
        if (client != &c) return;
        km::engine::CachedRender::destroy(held);
        held = nullptr;
        c.handoff().releaseAll(c.cache());
        client = nullptr;
        ++stops;
    }
    /// Asks the client for its next render and holds it. False when there was nothing to render. With
    /// `freeFirst` false what the last block evicted is still there meanwhile: the audio thread may evict
    /// between the worker's two steps.
    bool render(bool freeFirst = true) {
        if (client == nullptr) throw std::logic_error("no client is served");
        if (held != nullptr) throw std::logic_error("a render is already held");
        if (freeFirst) client->handoff().freeRetired();
        held = client->renderNext();
        return held != nullptr;
    }
    /// Hands the held render over; the engine takes it at its next block.
    void deliver() {
        if (held == nullptr || !client->handoff().tryDeliver(held)) throw std::logic_error("nothing to deliver, or no room");
        held = nullptr;
    }
    /// render() and deliver(); false when there was no job.
    bool serve() {
        if (!render()) return false;
        deliver();
        return true;
    }
    /// Replaces the held render by a copy filed under another key (the forged collision of row 8).
    void refile(const km::engine::RenderKey& key) {
        auto* copy = km::engine::CachedRender::create(key, held->frames(), held->channels());
        if (copy == nullptr) throw std::bad_alloc();
        std::copy_n(held->samples(), held->frames(), copy->samples());
        copy->setSoundingFrames(held->soundingFrames());
        km::engine::CachedRender::destroy(held);
        held = copy;
    }

    km::engine::RenderClient* client = nullptr;
    km::engine::CachedRender* held = nullptr;
    bool refuse = false;
    int starts = 0, stops = 0;
};

/// The reference render of one note ("product B"): ceiling -0.1 dBTP, no playback gain.
struct Product {
    std::vector<float> samples;
    km::engine::RenderReport report;
};
inline Product product(const km::engine::ParamValues& effective, int note = 29, int velocity = 127,
                       double sr = split::kSr, double bpm = 150.0) {
    static km::engine::ReferenceRenderer renderer;
    Product p;
    km::engine::RenderRequest request;
    request.note = note;
    request.velocity = velocity;
    request.bpm = bpm;
    request.sampleRate = sr;
    if (!renderer.render(effective, request, p.samples, &p.report)) throw std::runtime_error("refused by the reference renderer");
    return p;
}

/// The key a note must have: the quality word is that of what an entry holds.
inline km::engine::RenderKey keyOf(const km::engine::ParamValues& effective, int note = 29, int velocity = 127,
                                   double sr = split::kSr, double bpm = 150.0, std::uint64_t curvesHash = 0) {
    km::engine::RenderKey key;
    km::engine::RenderContext context;
    context.note = note;
    context.velocity = velocity;
    context.sampleRate = sr;
    context.quality = km::dsp::RenderQuality::Reference;
    context.bpm = bpm;
    context.curvesHash = curvesHash;
    km::engine::makeRenderKey(effective, context, key);
    return key;
}

/// What a lone hit at sample 0 sounds like over `total` samples at a gain of 1 or less.
inline std::vector<float> hitOracle(const Product& p, float gain, std::int64_t total, std::int64_t latency = split::kLatency) {
    const km::dsp::ScopedNoDenormals noDenormals;
    std::vector<float> out(static_cast<std::size_t>(total), 0.0f);
    for (std::size_t i = 0; i < p.samples.size(); ++i) {
        const std::size_t at = i + static_cast<std::size_t>(latency);
        if (at < out.size()) out[at] = 0.0f + p.samples[i] * gain;
    }
    return out;
}

} // namespace km::test::cached
