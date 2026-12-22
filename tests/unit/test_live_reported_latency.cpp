// Constant live latency ceiling (P3-ENG-AA01, contract section 2, D-313):
// KickVoice::reportedLatencySamples() const noexcept, fixed in prepare(), the same for Eco, Live and
// LiveHq, every drive, note and preset, changing only with the sample rate. It is
//   ceil( largest latencyExact() of the bus clipper over the live tiers (2x, 4x, 8x IIR + ADAA1)
//         + DC group delay of the bus band-limiter (dsp::BusBandLimit::latencyExact()) ).
// The accessor cases fail while it does not exist. The host-facing figure is P5-PLG-003's (it must
// forward 0 while the voice primes): the output keeps its onset on sample 0, also tested here.
#include "VoiceProbe.h"
#include "dsp/NonlinearStage.h"
#include "engine/KickVoice.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#if __has_include("dsp/BusBandLimit.h")
#include "dsp/BusBandLimit.h"
#define KM_HAS_BUS_BANDLIMIT 1
#else
#define KM_HAS_BUS_BANDLIMIT 0
#endif

using namespace km::test::probe;

namespace {

template <typename V>
concept HasReportedLatency = requires(const V& v) {
    { v.reportedLatencySamples() } noexcept -> std::convertible_to<int>;
};

/// The accessor's value; -1 while the voice has none (templates keep this compiling until then).
template <typename V>
int reportedLatency([[maybe_unused]] const V& v) {
    if constexpr (HasReportedLatency<V>) return static_cast<int>(v.reportedLatencySamples());
    else return -1;
}

constexpr const char* kNoAccessor =
    "KickVoice has no 'int reportedLatencySamples() const noexcept' (P3-ENG-AA01, D-313)";

constexpr std::array<double, 4> kRates{44100.0, 48000.0, 96000.0, 192000.0};
constexpr std::array<RenderQuality, 3> kLive{RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq};

double tierLatency(double sr, RenderQuality q) {
    km::dsp::NonlinearStage<km::dsp::ShaperStage<km::dsp::shape::Tanh>> stage;
    stage.prepare(sr, 64, q);
    return stage.latencyExact();
}

double largestTierLatency(double sr) {
    double m = 0.0;
    for (const RenderQuality q : kLive) m = std::max(m, tierLatency(sr, q));
    return m;
}

ParamValues drivenPatch(float busDrive, float groupDrive) {
    ParamValues v;
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), busDrive);
    if (groupDrive >= 0.0f) {
        v.set(pid::shaper(0, pid::ShaperSlot::Enabled), 1.0f);
        v.set(pid::shaper(0, pid::ShaperSlot::Drive), groupDrive);
    }
    return v;
}

long onset(const std::vector<float>& x) {
    float peak = 0.0f;
    for (std::size_t i = 0; i < 256; ++i) peak = std::max(peak, std::abs(x[i]));
    for (std::size_t i = 0; i < 256; ++i)
        if (std::abs(x[i]) >= 0.25f * peak) return static_cast<long>(i);
    return -1;
}

} // namespace

TEST_CASE("reported latency is one value per rate for every live mode and drive", "[p3-eng-aa01][latency]") {
    if (!HasReportedLatency<KickVoice>) FAIL(kNoAccessor);
    for (const double sr : kRates) {
        int first = -1;
        for (const RenderQuality q : kLive) {
            auto voice = std::make_unique<KickVoice>();
            voice->prepare(sr, 128, q);
            const int atPrepare = reportedLatency(*voice);
            if (first < 0) first = atPrepare;
            INFO(qualityName(q) << " at " << sr << " Hz");
            CHECK(atPrepare == first);
            for (const float bus : {0.0f, 2.99f, 3.0f, 3.01f, 6.0f, 12.0f, 24.0f, 36.0f}) {
                for (const float group : {-1.0f, 0.0f, 3.0f, 3.01f, 24.0f, 48.0f}) { // -1: no group
                    voice->setParams(drivenPatch(bus, group));
                    voice->noteOn(41, 100);
                    INFO("bus +" << bus << " dB, group " << group << " dB");
                    REQUIRE(reportedLatency(*voice) == first);
                }
            }
        }
    }
}

TEST_CASE("reported latency is the ceiling of the slowest live tier plus the band-limiter delay",
          "[p3-eng-aa01][latency]") {
    if (!HasReportedLatency<KickVoice>) FAIL(kNoAccessor);
#if KM_HAS_BUS_BANDLIMIT
    for (const double sr : kRates) {
        km::dsp::BusBandLimit bandLimit;
        bandLimit.prepare(sr, 128);
        const double exact = largestTierLatency(sr) + bandLimit.latencyExact();
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(sr, 128, RenderQuality::Live);
        INFO(sr << " Hz: slowest tier " << largestTierLatency(sr) << " + band-limit " << bandLimit.latencyExact());
        CHECK(reportedLatency(*voice) == static_cast<int>(std::ceil(exact)));
    }
#else
    FAIL("dsp/BusBandLimit.h does not exist: its delay is part of the ceiling (P3-DSP-026)");
#endif
}

TEST_CASE("reported latency survives 1000 random changes that hover around +3 dB", "[p3-eng-aa01][latency]") {
    if (!HasReportedLatency<KickVoice>) FAIL(kNoAccessor);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(48000.0, 64, RenderQuality::Live);
    const int value = reportedLatency(*voice);
    CHECK(value >= static_cast<int>(std::ceil(largestTierLatency(48000.0))));
    std::uint32_t seed = 12345u;
    auto next = [&seed] { return seed = seed * 1664525u + 1013904223u; };
    std::vector<float> out(64);
    for (int i = 0; i < 1000; ++i) {
        const float bus = 3.0f + static_cast<float>(static_cast<int>((next() >> 16) % 3) - 1) * 0.01f;
        voice->setParams(drivenPatch(bus, (next() >> 20) % 2 == 0 ? -1.0f : bus));
        voice->noteOn(24 + static_cast<int>((next() >> 16) % 48), 1 + static_cast<int>((next() >> 16) % 127));
        voice->process(out.data(), out.size());
        INFO("iteration " << i);
        REQUIRE(reportedLatency(*voice) == value);
    }
}

TEST_CASE("measured onset is the same sample in every live mode, drive, note and rate",
          "[p3-eng-aa01][latency][guard]") {
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const RenderQuality q : kLive) {
            for (const float drive : {0.0f, 12.0f}) {
                for (const int note : {30, 41, 60}) {
                    ParamValues v;
                    for (const Layer l : kAllLayers)
                        v.set(pid::layer(l, LayerSlot::Enabled), l == Layer::Tok ? 1.0f : 0.0f);
                    v.set(pid::layer(Layer::Tok, LayerSlot::StartPhase), 0.25f);
                    v.set(pid::layer(Layer::Tok, LayerSlot::AmpAttack), 0.0f);
                    setClip(v, true, drive);
                    const long at = onset(render(v, sr, q, 512, note));
                    INFO(qualityName(q) << " at " << sr << " Hz, drive " << drive << ", note " << note << ": onset " << at);
                    CHECK(at == 0);
                }
            }
        }
    }
}

TEST_CASE("the clipper latency the ceiling is built from matches the measured impulse delay",
          "[p3-eng-aa01][latency][guard]") {
    // latencyExact() is the group delay at DC: the first moment of the impulse response over its sum.
    for (const double sr : kRates) {
        for (const RenderQuality q : kLive) {
            km::dsp::NonlinearStage<km::dsp::ShaperStage<km::dsp::shape::Tanh>> stage;
            stage.prepare(sr, 4096, q);
            std::vector<float> x(4096, 0.0f);
            x[0] = 1e-3f; // the tanh is linear here
            stage.process(x.data(), x.size());
            double sum = 0.0, moment = 0.0;
            for (std::size_t i = 0; i < x.size(); ++i) {
                sum += x[i];
                moment += static_cast<double>(i) * x[i];
            }
            INFO(qualityName(q) << " at " << sr << " Hz: measured " << moment / sum << ", latencyExact "
                                << stage.latencyExact());
            CHECK(std::abs(moment / sum - stage.latencyExact()) < 0.05);
        }
    }
}

TEST_CASE("hovering across +3 dB leaves no history: renders are bit-identical to a fresh voice",
          "[p3-eng-aa01][latency][guard]") {
    for (const RenderQuality q : kLive) {
        for (const float drive : {2.99f, 3.01f}) {
            auto pull = [](KickVoice& voice, std::size_t block) {
                voice.noteOn(41, 100);
                std::vector<float> x(9000);
                for (std::size_t i = 0; i < x.size(); i += block)
                    voice.process(x.data() + i, std::min(block, x.size() - i));
                return x;
            };
            const ParamValues v = drivenPatch(drive, -1.0f);
            const auto fresh = pull(*makeVoice(v, 48000.0, q), 64);
            auto voice = makeVoice(v, 48000.0, q);
            std::vector<float> out(64);
            for (int i = 0; i < 50; ++i) {
                voice->setParams(drivenPatch(i % 2 == 0 ? 3.01f : 2.99f, -1.0f));
                voice->noteOn(41, 100);
                voice->process(out.data(), out.size());
            }
            voice->reset();
            voice->setParams(v);
            INFO(qualityName(q) << ", drive " << drive);
            CHECK(pull(*voice, 64) == fresh);
            for (const std::size_t block : {std::size_t{1}, std::size_t{32}, std::size_t{509}}) {
                INFO("block " << block);
                CHECK(pull(*makeVoice(v, 48000.0, q), block) == fresh);
            }
        }
    }
}
