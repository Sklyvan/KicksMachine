// Break-it pass over the reverb blocks (P3-DSP-014 to 017, 027): non-finite and out-of-range
// parameters, extreme and odd block sizes, long decays flushing to exact silence, and no heap
// allocation on the audio path. BRIEF 6.3 and 9b, DECISIONS D-051, D-078, D-154.
#include "dsp/Denormals.h"
#include "dsp/DistortedReverb.h"
#include "dsp/FdnReverb.h"
#include "dsp/GatedReverb.h"
#include "dsp/PlateReverb.h"
#include "dsp/Reverb.h"
#include "AllocCounter.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

constexpr float kPosInf = std::numeric_limits<float>::infinity();
constexpr float kQuietNan = std::numeric_limits<float>::quiet_NaN();

/// Values a host or an automation lane might hand a parameter setter.
const std::vector<float>& hostile() {
    static const std::vector<float> v = {kQuietNan, kPosInf, -kPosInf, 0.0f, -1.0f, 1e-30f, 1e30f, -1e30f, 1e-40f};
    return v;
}

/// One setter at a time, each hostile value on a fresh block. A non-finite value must be ignored:
/// the block's output is bit-identical to a twin that never got the call (a clamp to a range end
/// would differ). Any hostile value must keep the output finite and, for a clamped range, below a
/// bound far above what the range can produce. One setter per run names the culprit.
template <class R>
struct Setter {
    const char* name;
    std::function<void(R&, float)> set;
    bool unboundedGain = false;           ///< a linear gain with no upper limit by design: finite is all we ask
    std::function<void(R&)> before = {};  ///< applied to the block and to its twin before the call
};

template <class R>
std::vector<float> runNoise(R& r) {
    auto x = noise(2048, 0.5f, 3u);
    for (std::size_t i = 0; i < x.size(); i += 61) r.process(x.data() + i, std::min<std::size_t>(61, x.size() - i));
    return x;
}

template <class R, class Make>
void hammer(const std::vector<Setter<R>>& setters, Make make) {
    for (const auto& s : setters) {
        auto twin = make();
        if (s.before) s.before(*twin);
        const auto reference = runNoise(*twin);
        for (float v : hostile()) {
            auto r = make();
            if (s.before) s.before(*r);
            s.set(*r, v);
            const auto x = runNoise(*r);
            INFO(s.name << " = " << v);
            CHECK(allFinite(x));
            if (!s.unboundedGain) CHECK(peakAbs(x) < 1e4f);
            if (!std::isfinite(v)) CHECK(x == reference); // ignored: the same bits as no call
        }
    }
}

} // namespace

TEST_CASE("Reverb blocks: NaN, infinite and out-of-range parameters keep the output finite", "[reverb][robust][break-it]") {
    SECTION("FdnReverb") {
        hammer<FdnReverb>(
            {{"decay", [](FdnReverb& b, float v) { b.setDecay(v); }},
             {"hfDamping", [](FdnReverb& b, float v) { b.setHfDamping(v); }},
             {"dampingFrequency", [](FdnReverb& b, float v) { b.setDampingFrequency(v); }},
             {"modulation depth", [](FdnReverb& b, float v) { b.setModulation(v, 1.0f); }},
             {"modulation rate", [](FdnReverb& b, float v) { b.setModulation(1.0f, v); }},
             {"preDelay", [](FdnReverb& b, float v) { b.setPreDelayMs(v); }},
             {"mix", [](FdnReverb& b, float v) { b.setMix(v); }}},
            [] {
                auto r = std::make_unique<FdnReverb>();
                r->prepare(48000.0, 64);
                r->setMix(1.0f);
                return r;
            });
    }
    SECTION("PlateReverb") {
        hammer<PlateReverb>(
            {{"decay", [](PlateReverb& b, float v) { b.setDecay(v); }},
             {"hfDamping", [](PlateReverb& b, float v) { b.setHfDamping(v); }},
             {"dampingFrequency", [](PlateReverb& b, float v) { b.setDampingFrequency(v); }},
             {"modulation depth", [](PlateReverb& b, float v) { b.setModulation(v, 1.0f); }},
             {"modulation rate", [](PlateReverb& b, float v) { b.setModulation(1.0f, v); }},
             {"preDelay", [](PlateReverb& b, float v) { b.setPreDelayMs(v); }},
             {"bandwidth", [](PlateReverb& b, float v) { b.setBandwidthHz(v); }},
             {"mix", [](PlateReverb& b, float v) { b.setMix(v); }}},
            [] {
                auto r = std::make_unique<PlateReverb>();
                r->prepare(48000.0, 64);
                r->setMix(1.0f);
                return r;
            });
    }
    SECTION("Reverb type switch") {
        hammer<Reverb>(
            {{"crossfade", [](Reverb& b, float v) { b.setCrossfadeMs(v); }, false, [](Reverb& b) { b.setType(ReverbType::Plate); }},
             {"decay", [](Reverb& b, float v) { b.setDecay(v); }, false, [](Reverb& b) { b.setType(ReverbType::Plate); }},
             {"hfDamping", [](Reverb& b, float v) { b.setHfDamping(v); }},
             {"dampingFrequency", [](Reverb& b, float v) { b.setDampingFrequency(v); }},
             {"modulation", [](Reverb& b, float v) { b.setModulation(v, v); }},
             {"preDelay", [](Reverb& b, float v) { b.setPreDelayMs(v); }},
             {"mix", [](Reverb& b, float v) { b.setMix(v); }}},
            [] {
                auto r = std::make_unique<Reverb>();
                r->prepare(48000.0, 64);
                r->setMix(1.0f);
                return r;
            });
    }
    SECTION("DistortedReverb in every quality") {
        for (RenderQuality q : {RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
            hammer<DistortedReverb>(
                {{"decay", [](DistortedReverb& b, float v) { b.setDecay(v); }},
                 {"hfDamping", [](DistortedReverb& b, float v) { b.setHfDamping(v); }},
                 {"dampingFrequency", [](DistortedReverb& b, float v) { b.setDampingFrequency(v); }},
                 {"modulation", [](DistortedReverb& b, float v) { b.setModulation(v, v); }},
                 {"preDelay", [](DistortedReverb& b, float v) { b.setPreDelayMs(v); }},
                 {"drive", [](DistortedReverb& b, float v) { b.setDrive(v); }},
                 {"mix", [](DistortedReverb& b, float v) { b.setMix(v); }}},
                [q] {
                    auto r = std::make_unique<DistortedReverb>();
                    r->prepare(48000.0, 64, q);
                    r->setMix(1.0f);
                    return r;
                });
        }
    }
    SECTION("GatedReverb") {
        hammer<GatedReverb>(
            {{"decay", [](GatedReverb& b, float v) { b.reverb().setDecay(v); }},
             {"hfDamping", [](GatedReverb& b, float v) { b.reverb().setHfDamping(v); }},
             {"mix", [](GatedReverb& b, float v) { b.reverb().setMix(v); }},
             {"gate", [](GatedReverb& b, float v) { b.setGateGain(v); }, true},
             {"gate smoothing", [](GatedReverb& b, float v) { b.setGateSmoothingMs(v); }},
             {"drive", [](GatedReverb& b, float v) { b.setDrive(v); }},
             {"output gain", [](GatedReverb& b, float v) { b.setOutputGain(v); }, true}},
            [] {
                auto r = std::make_unique<GatedReverb>();
                r->prepare(48000.0, 64, RenderQuality::Live);
                r->setGateGain(1.0f);
                return r;
            });
    }
}

TEST_CASE("Reverb blocks: a NaN gate lane value does not poison the tail", "[reverb][robust][gated][break-it]") {
    GatedReverb r;
    r.prepare(48000.0, 64, RenderQuality::Live);
    r.setGateGain(1.0f);
    auto x = noise(512, 0.5f, 9u);
    std::vector<float> gate(x.size(), 1.0f);
    gate[100] = kQuietNan;
    gate[101] = kPosInf;
    gate[102] = -1.0f;
    r.process(x.data(), gate.data(), x.size());
    auto y = noise(4096, 0.5f, 10u);
    r.process(y.data(), y.size());
    CHECK(allFinite(x));
    CHECK(allFinite(y));
}

TEST_CASE("Reverb blocks: block sizes of 0, 1 and maxBlock, odd rates and a one-sample maxBlock", "[reverb][robust][invariance][break-it]") {
    for (double sr : {44100.0, 96000.0, 192000.0}) {
        for (int maxBlock : {1, 64, 4096}) {
            INFO("rate " << sr << " maxBlock " << maxBlock);
            FdnReverb fdn;
            fdn.prepare(sr, maxBlock);
            PlateReverb plate;
            plate.prepare(sr, maxBlock);
            Reverb rev;
            rev.prepare(sr, maxBlock);
            DistortedReverb dist;
            dist.prepare(sr, maxBlock, RenderQuality::Live);
            GatedReverb gated;
            gated.prepare(sr, maxBlock, RenderQuality::Live);
            fdn.setMix(1.0f);
            plate.setMix(1.0f);
            rev.setMix(1.0f);
            dist.setMix(1.0f);
            gated.setGateGain(1.0f);
            const auto in = noise(3000, 0.5f, 4u);
            auto a = in, b = in, c = in, d = in, e = in;
            fdn.process(a.data(), 0);
            plate.process(b.data(), 0);
            rev.process(c.data(), 0);
            dist.process(d.data(), 0);
            gated.process(e.data(), 0);
            CHECK(a == in);
            CHECK(b == in);
            CHECK(c == in);
            CHECK(d == in);
            CHECK(e == in);
            // Odd chunk lengths up to far above maxBlock (the blocks split internally).
            for (std::size_t off = 0, n = 1; off < in.size(); off += n, n = (n * 3 + 1) % 1500 + 1) {
                const std::size_t m = std::min(n, in.size() - off);
                fdn.process(a.data() + off, m);
                plate.process(b.data() + off, m);
                rev.process(c.data() + off, m);
                dist.process(d.data() + off, m);
                gated.process(e.data() + off, m);
            }
            CHECK(allFinite(a));
            CHECK(allFinite(b));
            CHECK(allFinite(c));
            CHECK(allFinite(d));
            CHECK(allFinite(e));
        }
    }
}

namespace {

/// A 50 ms burst then silence for `seconds`, with FTZ/DAZ left as the block sets them. The tail
/// must hold no subnormal and end in exact zero (D-051, D-078).
template <class R>
void checkLongTail(R& r, double sr, double seconds) {
    const std::size_t total = static_cast<std::size_t>(seconds * sr);
    auto x = noise(total, 0.8f, 21u);
    std::fill(x.begin() + static_cast<std::ptrdiff_t>(0.05 * sr), x.end(), 0.0f);
    for (std::size_t i = 0; i < total; i += 256) r.process(x.data() + i, std::min<std::size_t>(256, total - i));
    CHECK(allFinite(x));
    CHECK_FALSE(anySubnormal(x));
    std::size_t lastNonZero = 0;
    for (std::size_t i = 0; i < x.size(); ++i) if (x[i] != 0.0f) lastNonZero = i;
    INFO("last non-zero sample " << lastNonZero << " of " << x.size() << ": " << x[lastNonZero]);
    CHECK(x.back() == 0.0f);
}

} // namespace

TEST_CASE("Reverb blocks: a 3 s decay flushes to exact zero", "[reverb][numerics][tails][break-it]") {
    // The FDN loop parks on the D-051 grid (about -540 dBFS), nine T60s: 27 s at a 3 s decay, run to 40 s.
    SECTION("FdnReverb") {
        FdnReverb r;
        r.prepare(48000.0, 256);
        r.setDecay(3.0f);
        r.setMix(1.0f);
        checkLongTail(r, 48000.0, 40.0);
    }
    SECTION("PlateReverb") {
        PlateReverb r;
        r.prepare(48000.0, 256);
        r.setDecay(3.0f);
        r.setMix(1.0f);
        checkLongTail(r, 48000.0, 40.0);
    }
    SECTION("Reverb, plate side of a type switch") {
        Reverb r;
        r.prepare(48000.0, 256);
        r.setDecay(3.0f);
        r.setMix(1.0f);
        r.setType(ReverbType::Plate);
        checkLongTail(r, 48000.0, 40.0);
    }
}

TEST_CASE("Reverb blocks: a long decay cut short flushes to exact zero", "[reverb][numerics][tails][break-it]") {
    // The maximum decay is set while the burst rings, then the decay drops to the minimum: the
    // loops must still reach exact silence, not park on a subnormal or a tiny constant.
    const double sr = 48000.0;
    const std::size_t total = static_cast<std::size_t>(30.0 * sr);
    auto run = [&](auto& r, auto setDecay) {
        auto x = noise(total, 0.8f, 33u);
        std::fill(x.begin() + 2400, x.end(), 0.0f);
        setDecay(20.0f);
        std::size_t i = 0;
        for (; i < static_cast<std::size_t>(sr); i += 128) r.process(x.data() + i, 128);
        setDecay(0.2f);
        for (; i + 128 <= total; i += 128) r.process(x.data() + i, 128);
        CHECK(allFinite(x));
        CHECK_FALSE(anySubnormal(x));
        CHECK(x.back() == 0.0f);
    };
    SECTION("FdnReverb") {
        FdnReverb r;
        r.prepare(sr, 128);
        r.setMix(1.0f);
        run(r, [&](float t) { r.setDecay(t); });
    }
    SECTION("PlateReverb") {
        PlateReverb r;
        r.prepare(sr, 128);
        r.setMix(1.0f);
        run(r, [&](float t) { r.setDecay(t); });
    }
    SECTION("DistortedReverb") {
        DistortedReverb r;
        r.prepare(sr, 128, RenderQuality::Live);
        r.setMix(1.0f);
        r.setDrive(4.0f);
        run(r, [&](float t) { r.setDecay(t); });
    }
}

TEST_CASE("Reverb blocks: process, setters and type switches allocate nothing", "[reverb][alloc][break-it]") {
    if (!allocCounterActive()) SKIP("the allocation counter is compiled out under ASan, TSan and RTSan");
    FdnReverb fdn;
    fdn.prepare(48000.0, 128);
    PlateReverb plate;
    plate.prepare(48000.0, 128);
    Reverb rev;
    rev.prepare(48000.0, 128);
    DistortedReverb dist;
    dist.prepare(48000.0, 128, RenderQuality::Live);
    GatedReverb gated;
    gated.prepare(48000.0, 128, RenderQuality::Live);
    fdn.setMix(1.0f);
    plate.setMix(1.0f);
    rev.setMix(1.0f);
    dist.setMix(1.0f);
    gated.setGateGain(1.0f);
    auto x = noise(128, 0.5f, 7u);
    std::vector<float> gate(128, 0.5f);
    std::vector<float> a(128), b(128), c(128), d(128), e(128), f(128); // built here: the scope counts
    const long before = audioThreadAllocations();
    {
        AudioThreadScope audio;
        for (int blk = 0; blk < 400; ++blk) {
            const float t = 0.3f + 0.05f * static_cast<float>(blk % 50);
            fdn.setDecay(t);
            fdn.setModulation(0.5f, 1.0f);
            plate.setDecay(t);
            plate.setBandwidthHz(8000.0f + static_cast<float>(blk));
            rev.setDecay(t);
            rev.setType(blk % 20 < 10 ? ReverbType::Plate : ReverbType::Fdn);
            dist.setDecay(t);
            dist.setDrive(1.0f + static_cast<float>(blk % 16));
            dist.setShape(blk % 30 < 10 ? LoopShape::Tanh : (blk % 30 < 20 ? LoopShape::HardClip : LoopShape::Linear));
            gated.setDrive(1.0f + static_cast<float>(blk % 8));
            gated.setGateGain(static_cast<float>(blk % 3) * 0.5f);
            for (std::size_t i = 0; i < x.size(); ++i) a[i] = b[i] = c[i] = d[i] = e[i] = f[i] = x[i];
            fdn.process(a.data(), a.size());
            plate.process(b.data(), b.size());
            rev.process(c.data(), c.size());
            dist.process(d.data(), d.size());
            gated.process(e.data(), e.size());
            gated.process(f.data(), gate.data(), f.size());
        }
    }
    CHECK(audioThreadAllocations() == before);
}
