// Review findings 3, 6 and 7: the voice goes idle (voice.length, finished envelopes), finished
// layers stop computing, overlapping note-ons crossfade over voice.declickMs (BRIEF 8, 2 to 5 ms),
// and the playback output never exceeds the fixed safety ceiling.
#include "engine/KickVoice.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

using namespace km::engine;
using pid::Layer;
using pid::LayerSlot;

namespace {
constexpr double kSr = 48000.0;

std::unique_ptr<KickVoice> makeVoice(const ParamValues& v) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512);
    voice->setParams(v);
    voice->setTempo(150.0);
    return voice;
}

std::vector<float> pull(KickVoice& voice, std::size_t n) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; i += 128) voice.process(x.data() + i, std::min<std::size_t>(128, n - i));
    return x;
}

float maxStep(const std::vector<float>& x, std::size_t from, std::size_t to) {
    float m = 0.0f;
    for (std::size_t i = std::max<std::size_t>(from, 1); i < to && i < x.size(); ++i) m = std::max(m, std::abs(x[i] - x[i - 1]));
    return m;
}
} // namespace

TEST_CASE("the default kick goes idle after its envelopes finish", "[voice][idle]") {
    ParamValues v;
    auto voice = makeVoice(v);
    voice->noteOn(41, 127);
    CHECK(voice->isActive());
    CHECK(voice->activeLayerCount() == 2); // punch and tail
    auto head = pull(*voice, static_cast<std::size_t>(0.4 * kSr));
    CHECK(voice->activeLayerCount() == 1); // the punch (300 ms decay) has finished, the tail has not
    auto rest = pull(*voice, static_cast<std::size_t>(1.1 * kSr));
    CHECK_FALSE(voice->isActive()); // tail ends near 0.55 s; DC blocker settled before 1.5 s
    CHECK(voice->activeLayerCount() == 0);
    const auto after = pull(*voice, 4800);
    CHECK(std::all_of(after.begin(), after.end(), [](float s) { return s == 0.0f; }));
}

TEST_CASE("voice.length ends the kick and changes the render", "[voice][idle]") {
    ParamValues v;
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHold), 3000.0f); // a tail longer than both lengths
    v.set(pid::kVoiceLengthSec, 2.0f);
    auto longVoice = makeVoice(v);
    longVoice->noteOn(41, 127);
    const auto a = pull(*longVoice, static_cast<std::size_t>(2.5 * kSr));

    v.set(pid::kVoiceLengthSec, 0.5f);
    auto shortVoice = makeVoice(v);
    shortVoice->noteOn(41, 127);
    const auto b = pull(*shortVoice, static_cast<std::size_t>(2.5 * kSr));

    CHECK(a != b);
    const auto end = static_cast<std::size_t>(0.5 * kSr);
    CHECK(std::all_of(b.begin() + static_cast<std::ptrdiff_t>(end), b.end(), [](float s) { return s == 0.0f; }));
    CHECK(km::test::peakAbs(std::vector<float>(b.begin() + static_cast<std::ptrdiff_t>(end - 2400),
                                               b.begin() + static_cast<std::ptrdiff_t>(end - 480))) > 0.05f);
    CHECK(maxStep(b, end - 960, end + 10) < 0.05f); // faded, not cut
    CHECK_FALSE(shortVoice->isActive());
    // Long voice: still sounding at 1.9 s, silent after 2 s.
    CHECK(km::test::peakAbs(std::vector<float>(a.begin() + static_cast<std::ptrdiff_t>(1.8 * kSr),
                                               a.begin() + static_cast<std::ptrdiff_t>(1.9 * kSr))) > 0.05f);
    CHECK(std::all_of(a.begin() + static_cast<std::ptrdiff_t>(2.0 * kSr), a.end(), [](float s) { return s == 0.0f; }));
}

TEST_CASE("an idle voice does no layer work", "[voice][idle]") {
    ParamValues v;
    auto voice = makeVoice(v);
    CHECK_FALSE(voice->isActive()); // before any note
    CHECK(voice->activeLayerCount() == 0);
    const auto x = pull(*voice, 4096);
    CHECK(std::all_of(x.begin(), x.end(), [](float s) { return s == 0.0f; }));
}

TEST_CASE("retrigger mid-voice crossfades over the declick time without a click", "[voice][declick]") {
    ParamValues v;
    // Smooth onset (no intentional peak-phase transient) so any step at the retrigger is the click.
    for (auto l : {Layer::Punch, Layer::Tail}) {
        v.set(pid::layer(l, LayerSlot::StartPhase), 0.0f);
        v.set(pid::layer(l, LayerSlot::AmpAttack), 3.0f);
    }
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling), -6.0f);
    v.set(pid::kDeclickMs, 3.0f);
    const std::size_t retrig = 6000; // 125 ms into the first kick, mid punch and tail
    auto voice = makeVoice(v);
    voice->noteOn(41, 127);
    auto x = pull(*voice, retrig);
    voice->noteOn(41, 127);
    const auto y = pull(*voice, 4800);
    x.insert(x.end(), y.begin(), y.end());
    CHECK(km::test::allFinite(x));
    const float before = std::abs(x[retrig - 1]);
    REQUIRE(before > 0.05f); // the old kick is loud at the retrigger point
    CHECK(maxStep(x, retrig - 64, retrig + 400) < 0.1f);
    // After the crossfade the output equals a fresh kick.
    auto fresh = makeVoice(v);
    fresh->noteOn(41, 127);
    const auto f = pull(*fresh, 4800);
    const auto fadeEnd = static_cast<std::size_t>(0.003 * kSr) + 1;
    for (std::size_t i = fadeEnd; i < 4800; i += 37) CHECK(y[i] == f[i]);
}

TEST_CASE("playback output never exceeds the fixed safety ceiling", "[voice][ceiling]") {
    ParamValues v;
    v.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 0.0f);
    for (auto l : {Layer::Tok, Layer::Tick, Layer::Punch, Layer::Tail, Layer::Rumble, Layer::Noise}) {
        v.set(pid::layer(l, LayerSlot::Enabled), 1.0f);
        v.set(pid::layer(l, LayerSlot::Level), 12.0f);
    }
    v.set(pid::kMasterGain, 12.0f);
    auto voice = makeVoice(v);
    voice->noteOn(41, 127);
    const auto x = pull(*voice, 24000);
    CHECK(km::test::allFinite(x));
    CHECK(km::test::peakAbs(x) <= kSafetyCeiling);
    CHECK(km::test::peakAbs(x) > 0.5f);
}
