#pragma once
// Small shared helpers of the P1-ENG-005, 006 and 008 tests: one call renders a corpus entry through
// the ReferenceRenderer or through a bare KickVoice at a quality. Tests only (allocates freely).
// No Catch2 macros in here: these run on worker threads too.

#include "dsp/NonlinearStage.h"
#include "dsp/TruePeak.h"
#include "engine/KickVoice.h"
#include "engine/ParamValues.h"
#include "engine/ReferenceRenderer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace km::test {

using km::dsp::RenderQuality;
using km::engine::KickVoice;
using km::engine::ParamValues;
using km::engine::ReferenceRenderer;
using km::engine::RenderOptions;
using km::engine::RenderReport;
using km::engine::RenderRequest;

struct Delivered {
    bool ok = false;
    std::vector<float> x;
    RenderReport report;
};

/// The delivered kick (product A: applyPlaybackGain true) or the cache product (B: false).
inline Delivered renderReference(ReferenceRenderer& rr, const ParamValues& v, int note, int velocity, double bpm, double sr,
                                 bool applyPlaybackGain, double ceilingDb = -0.1, std::size_t blockSize = 512) {
    Delivered d;
    RenderOptions o;
    o.applyPlaybackGain = applyPlaybackGain;
    o.ceilingDb = ceilingDb;
    o.blockSize = blockSize;
    d.ok = rr.render(v, RenderRequest{note, velocity, bpm, sr}, d.x, &d.report, o);
    return d;
}

inline Delivered renderReference(const ParamValues& v, int note, int velocity, double bpm, double sr, bool applyPlaybackGain,
                                 double ceilingDb = -0.1, std::size_t blockSize = 512) {
    ReferenceRenderer rr;
    return renderReference(rr, v, note, velocity, bpm, sr, applyPlaybackGain, ceilingDb, blockSize);
}

/// A prepared voice with the note on. `lengthSamples()` is valid afterwards.
inline std::unique_ptr<KickVoice> makeVoice(const ParamValues& v, RenderQuality q, int note, int velocity, double bpm,
                                            double sr, int maxBlock = 512) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, maxBlock, q);
    voice->setParams(v);
    voice->setTempo(bpm);
    voice->noteOn(note, velocity);
    return voice;
}

/// KickVoice::process() for the kick's own length, in chunks of `block`.
inline std::vector<float> renderLive(const ParamValues& v, RenderQuality q, int note, int velocity, double bpm, double sr,
                                     std::size_t block, std::size_t* lengthOut = nullptr) {
    auto voice = makeVoice(v, q, note, velocity, bpm, sr);
    const auto n = static_cast<std::size_t>(std::max<std::int64_t>(0, voice->lengthSamples()));
    if (lengthOut) *lengthOut = n;
    std::vector<float> x(n, 0.0f);
    for (std::size_t i = 0; i < n; i += block) voice->process(x.data() + i, std::min(block, n - i));
    return x;
}

inline bool sameBytes(const std::vector<float>& a, const std::vector<float>& b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
}

/// Index of the first differing float (by bytes), or -1 when equal; size mismatch reports min size.
inline std::ptrdiff_t firstDifference(const std::vector<float>& a, const std::vector<float>& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i)
        if (std::memcmp(&a[i], &b[i], sizeof(float)) != 0) return static_cast<std::ptrdiff_t>(i);
    return a.size() == b.size() ? -1 : static_cast<std::ptrdiff_t>(n);
}

/// True peak in dBTP on the 4x meter the limiter is specified against.
inline double truePeakDb4x(const std::vector<float>& x, double sr) {
    km::dsp::TruePeakMeter m;
    m.prepare(sr, 4096);
    for (std::size_t i = 0; i < x.size(); i += 4096) m.process(x.data() + i, std::min<std::size_t>(4096, x.size() - i));
    return m.peakDb();
}

inline const char* qualityName(RenderQuality q) {
    switch (q) {
    case RenderQuality::Eco: return "Eco";
    case RenderQuality::Live: return "Live";
    case RenderQuality::LiveHq: return "LiveHq";
    case RenderQuality::Reference: return "Reference";
    }
    return "?";
}

} // namespace km::test
