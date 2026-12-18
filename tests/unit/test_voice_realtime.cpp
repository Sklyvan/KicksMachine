// KickVoice real-time follow-ups (PR #5 review): the FTZ/DAZ guard is held for the whole audio-path
// call including the note-on priming (D-154), the +3 dB tie of the bus clipper is decided once
// (the voice and the stage it drives agree), and the audio path neither allocates nor takes a lock
// (KM_REALTIME, realtime-safety-checklist). The real-time lambdas below are checked by RTSan in the
// CI sanitizer job; where the allocation counter is compiled out (ASan, TSan, RTSan) the counting
// part skips.
#include "AllocCounter.h"
#include "dsp/Denormals.h"
#include "dsp/Realtime.h"
#include "engine/KickVoice.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;
namespace fpenv = km::dsp::fpenv;

namespace {

constexpr double kSr = 48000.0;

std::unique_ptr<KickVoice> makeVoice(const ParamValues& v, RenderQuality q = RenderQuality::Live) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, q);
    voice->setParams(v);
    voice->setTempo(150.0);
    return voice;
}

ParamValues busyParams() {
    ParamValues v;
    for (auto l : {pid::Layer::Tok, pid::Layer::Tick, pid::Layer::Punch, pid::Layer::Tail, pid::Layer::Rumble,
                   pid::Layer::Noise})
        v.set(pid::layer(l, pid::LayerSlot::Enabled), 1.0f);
    return v;
}

#if KM_HAS_SSE_CSR
// The guard restores the whole control word on exit (D-154), so an inexact flag raised inside the
// guarded scope is gone afterwards. A call that runs part of its floating-point work outside the
// guard leaves the flag set: that is what these checks look for. x86 only (on arm64 the sticky
// flags are in FPSR, which the guard does not touch); nothing between the write and the read of
// the register may do floating-point arithmetic.
constexpr fpenv::Word kStickyFlags = 0x003Fu;

template <typename Call>
bool callLeavesControlWordUntouched(Call&& call) {
    const fpenv::Word clean = fpenv::read() & ~kStickyFlags;
    fpenv::write(clean);
    call();
    const fpenv::Word after = fpenv::read();
    fpenv::write(clean);
    return after == clean;
}
#endif

} // namespace

#if KM_HAS_SSE_CSR
TEST_CASE("the probe sees floating-point work done outside the guard", "[voice][denormals]") {
    // Sensitivity of the probe itself: an inexact division with no guard leaves the flag set.
    CHECK_FALSE(callLeavesControlWordUntouched([] {
        volatile float one = 1.0f, three = 3.0f, q = one / three;
        (void)q;
    }));
    CHECK(callLeavesControlWordUntouched([] {
        const km::dsp::ScopedNoDenormals guard;
        volatile float one = 1.0f, three = 3.0f, q = one / three;
        (void)q;
    }));
}

TEST_CASE("noteOn, including the latency priming, runs under the FTZ/DAZ guard", "[voice][denormals]") {
    auto voice = makeVoice(busyParams());
    std::vector<float> out(256);
    // First note: priming renders whole samples up front; the retrigger path starts the second core.
    CHECK(callLeavesControlWordUntouched([&] { voice->noteOn(41, 127); }));
    voice->process(out.data(), out.size());
    CHECK(callLeavesControlWordUntouched([&] { voice->noteOn(48, 90); }));
    // Reference quality primes more samples (FIR latency).
    auto ref = makeVoice(busyParams(), RenderQuality::Reference);
    CHECK(callLeavesControlWordUntouched([&] { ref->noteOn(41, 127); }));
}

TEST_CASE("process and processTimbre run under the FTZ/DAZ guard", "[voice][denormals]") {
    auto voice = makeVoice(busyParams());
    std::vector<float> out(300);
    voice->noteOn(41, 127);
    CHECK(callLeavesControlWordUntouched([&] { voice->processTimbre(out.data(), out.size()); }));
    voice->noteOn(41, 127);
    CHECK(callLeavesControlWordUntouched([&] { voice->process(out.data(), out.size()); }));
    // The crossfade after a retrigger: the gain and mix loops of process() sit outside renderCore().
    voice->noteOn(48, 100);
    CHECK(callLeavesControlWordUntouched([&] { voice->process(out.data(), 64); }));
}
#endif

TEST_CASE("the bus clipper switch at exactly +3 dB is the same in the voice and in the stage it drives",
          "[voice][tie]") {
    // The voice decides 4x or 8x in dB (D-018: Live up to and including +3 dB), the clipper stage
    // decides from its linear drive (NonlinearStage::liveQuality(): Live up to and including
    // kLiveHqGainThreshold). The float drive of exactly 3 dB rounds 3e-8 above the double
    // threshold, so the two could disagree at the tie. They must not, anywhere.
    constexpr float kTie = KickVoice::kHqDriveThresholdDb;
    REQUIRE(kTie == 3.0f);
    const float justAbove = std::nextafter(kTie, 100.0f); // quantises to 3.00 dB, the tie
    const float justBelow = std::nextafter(kTie, -100.0f);
    for (RenderQuality q : {RenderQuality::Live, RenderQuality::Eco}) {
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(kSr, 512, q);
        for (float db : {0.0f, 2.99f, justBelow, kTie, justAbove, 3.01f, 3.5f, 12.0f, 36.0f}) {
            INFO("quality " << static_cast<int>(q) << ", drive " << db << " dB");
            ParamValues v;
            v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), db);
            voice->setParams(v);
            voice->noteOn(41, 127);
            // The value the voice actually stores is the registry's 0.01 dB quantisation of db.
            const auto* spec = ParamRegistry::instance().find("busClip.drive");
            REQUIRE(spec != nullptr);
            const bool atOrBelowTie = quantise(*spec, db) <= kTie;
            const int expected = atOrBelowTie ? (q == RenderQuality::Eco ? 2 : 4) : 8;
            CHECK(voice->clipOversampling() == expected);
            // The stage's own verdict on the drive it was given must agree with the factor chosen.
            CHECK((voice->clipLiveQuality() == RenderQuality::LiveHq) == !atOrBelowTie);
        }
    }
}

TEST_CASE("the audio path of the voice allocates nothing and takes no lock", "[voice][realtime]") {
    if (!km::test::allocCounterActive()) SKIP("allocation counter compiled out (sanitizer build)");
    ParamValues v = busyParams();
    v.set(pid::kVelTimbreDepth, 0.5f);
    auto voice = makeVoice(v);
    ParamValues changed = v;
    changed.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 24.0f); // forces the 8x clipper at the next note
    std::vector<float> out(1031);

    long allocations = 0;
    {
        const long before = km::test::audioThreadAllocations();
        km::test::AudioThreadScope audio;
        auto run = [&]() noexcept KM_REALTIME {
            for (int round = 0; round < 3; ++round) {
                voice->setParams(round & 1 ? changed : v);
                voice->setTempo(round == 2 ? 91.3 : 150.0);
                voice->noteOn(36 + 5 * round, 20 + 50 * round);
                // Block sizes 1, 17, 64, 1031 (odd sizes against the 32-sample sub-block), then a
                // retrigger in the middle of the running tail and another during the crossfade.
                voice->process(out.data(), 1);
                voice->process(out.data(), 17);
                voice->noteOn(41, 127);
                voice->process(out.data(), 64);
                voice->noteOn(42, 127);
                voice->noteOn(43, 127);
                voice->process(out.data(), 1031);
                voice->processTimbre(out.data(), 1031);
                voice->reset();
            }
        };
        run();
        allocations = km::test::audioThreadAllocations() - before;
    }
    CHECK(allocations == 0);
}
