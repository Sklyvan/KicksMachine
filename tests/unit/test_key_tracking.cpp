// P3-DSP-025: the MIDI note sets the tail pitch (key tracking); punch pitch follows per-layer
// settings; octave-down notes are supported (uptempo is played on D2..A#2 but its tail sits on
// D1..A#1, Phase 2 analysis).
#include "engine/KeyTracking.h"
#include "engine/KickVoice.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <memory>
#include <vector>

using namespace km::engine;
using Catch::Matchers::WithinAbs;
using pid::Layer;
using pid::LayerSlot;

namespace {
constexpr double kSr = 48000.0;

std::vector<float> render(const ParamValues& v, int note, std::size_t n, int velocity = 127) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512);
    voice->setParams(v);
    voice->setTempo(150.0);
    voice->noteOn(note, velocity);
    std::vector<float> out(n);
    voice->process(out.data(), n);
    return out;
}

/// Fundamental from rising zero crossings (sub-sample interpolated) inside [from, to) seconds.
double zeroCrossingHz(const std::vector<float>& x, double from, double to) {
    const auto a = static_cast<std::size_t>(from * kSr), b = static_cast<std::size_t>(to * kSr);
    double first = -1.0, last = -1.0;
    int count = 0;
    for (std::size_t i = a + 1; i < b && i < x.size(); ++i) {
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) {
            const double t = static_cast<double>(i - 1) + x[i - 1] / static_cast<double>(x[i - 1] - x[i]);
            if (first < 0.0) first = t;
            last = t;
            ++count;
        }
    }
    if (count < 2) return 0.0;
    return static_cast<double>(count - 1) * kSr / (last - first);
}

double cents(double f, double ref) { return 1200.0 * std::log2(f / ref); }

ParamValues tailSolo() {
    ParamValues v;
    v.set(pid::layer(Layer::Punch, LayerSlot::Enabled), 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHold), 2000.0f);
    return v;
}

ParamValues punchSolo(float keyTrack) {
    ParamValues v;
    v.set(pid::layer(Layer::Tail, LayerSlot::Enabled), 0.0f);
    v.set(pid::layer(Layer::Punch, LayerSlot::KeyTrack), keyTrack);
    return v;
}
} // namespace

TEST_CASE("layer pitch: key tracking, fixed note, octave, coarse and fine", "[keytrack]") {
    ParamValues v;
    CHECK(layerBaseNote(v, Layer::Tail, 29) == 29.0);
    v.set(pid::layer(Layer::Tail, LayerSlot::Octave), -1.0f);
    CHECK(layerBaseNote(v, Layer::Tail, 38) == 26.0);
    v.set(pid::layer(Layer::Tail, LayerSlot::Coarse), 2.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::Fine), 50.0f);
    CHECK_THAT(layerBaseNote(v, Layer::Tail, 38), WithinAbs(28.5, 1e-9));
    v.set(pid::kTuneCents, -50.0f);
    CHECK_THAT(layerBaseNote(v, Layer::Tail, 38), WithinAbs(28.0, 1e-9));

    ParamValues p;
    p.set(pid::layer(Layer::Punch, LayerSlot::KeyTrack), 0.0f);
    p.set(pid::layer(Layer::Punch, LayerSlot::FixedNote), 45.0f);
    CHECK(layerBaseNote(p, Layer::Punch, 29) == 45.0);
    CHECK(layerBaseNote(p, Layer::Punch, 41) == 45.0);
    p.set(pid::layer(Layer::Punch, LayerSlot::KeyTrack), 0.5f);
    CHECK_THAT(layerBaseNote(p, Layer::Punch, 29), WithinAbs(37.0, 1e-9));
    CHECK_THAT(layerHz(p, Layer::Punch, 33 + 24), WithinAbs(midiNoteHz(51.0), 1e-9));
    CHECK_THAT(midiNoteHz(29.0), WithinAbs(43.6535, 1e-4));
}

TEST_CASE("note F1 renders the tail fundamental at 43.65 Hz within 5 cents", "[keytrack]") {
    const auto x = render(tailSolo(), 29, 96000);
    REQUIRE(km::test::allFinite(x));
    const double f = zeroCrossingHz(x, 0.3, 1.8);
    INFO(f);
    CHECK(std::abs(cents(f, 43.6535)) < 5.0);
}

TEST_CASE("octave-down tail: uptempo note D2 with tail octave -1 renders D1", "[keytrack]") {
    auto v = tailSolo();
    v.set(pid::layer(Layer::Tail, LayerSlot::Octave), -1.0f);
    const auto x = render(v, 38, 96000);
    const double f = zeroCrossingHz(x, 0.3, 1.8);
    INFO(f);
    CHECK(std::abs(cents(f, 36.7081)) < 5.0);
}

TEST_CASE("the tail follows every note across two octaves", "[keytrack]") {
    for (int note : {24, 29, 34, 36, 41, 46, 48}) {
        INFO(note);
        const auto x = render(tailSolo(), note, 72000);
        const double f = zeroCrossingHz(x, 0.3, 1.4);
        CHECK(std::abs(cents(f, midiNoteHz(note))) < 5.0);
    }
}

TEST_CASE("punch pitch follows its own key-track setting", "[keytrack]") {
    SECTION("fixed punch is identical for every note") {
        const auto a = render(punchSolo(0.0f), 29, 9600);
        const auto b = render(punchSolo(0.0f), 41, 9600);
        CHECK(a == b);
    }
    SECTION("tracked punch ends on the played note") {
        auto v = punchSolo(1.0f);
        v.set(pid::layer(Layer::Punch, LayerSlot::AmpDecay), 3000.0f);
        v.set(pid::layer(Layer::Punch, LayerSlot::PitchTime), 50.0f);
        for (int note : {29, 41}) {
            const auto x = render(v, note, 48000);
            CHECK(std::abs(cents(zeroCrossingHz(x, 0.2, 0.9), midiNoteHz(note))) < 5.0);
        }
    }
    SECTION("the punch carries the high start pitch, the tail starts on its note") {
        ParamValues v;
        CHECK(v.get(pid::layer(Layer::Punch, LayerSlot::PitchStart)) > 0.0f);
        CHECK(v.get(pid::layer(Layer::Tail, LayerSlot::PitchStart)) == 0.0f);
    }
}

TEST_CASE("range test: notes 24 to 72 render without NaN", "[keytrack]") {
    ParamValues full; // default patch: punch + tail
    full.set(pid::layer(Layer::Tok, LayerSlot::Enabled), 1.0f);
    full.set(pid::layer(Layer::Tick, LayerSlot::Enabled), 1.0f);
    full.set(pid::layer(Layer::Rumble, LayerSlot::Enabled), 1.0f);
    full.set(pid::layer(Layer::Noise, LayerSlot::Enabled), 1.0f);
    for (int note = 24; note <= 72; ++note) {
        INFO(note);
        const auto x = render(full, note, 24000, 64 + (note * 5) % 64); // velocities 64..127
        CHECK(km::test::allFinite(x));
        CHECK(km::test::peakAbs(x) <= 1.0f);
        CHECK(km::test::peakAbs(x) > 0.01f);
    }
}
