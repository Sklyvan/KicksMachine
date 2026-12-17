// Render cache key coverage (BRIEF 9b, D-065, D-069): the key must never let a stale render play.
// For every registry parameter: if changing it changes the cacheable render (KickVoice::
// processTimbre), the render key must change too; a parameter that is not part of the key
// (master gain, velocity gain depth, declick, macro knobs) must change neither the key nor the
// timbre. Parameters that are keyed but do not yet change the audio are listed by name below: they
// belong to blocks the voice does not render yet, and the test fails if one outside that list
// appears (a voice parameter that is keyed but inert is a registry or voice bug).
#include "engine/KickVoice.h"
#include "engine/RenderKey.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;

namespace {

constexpr double kSr = 48000.0;
constexpr int kNote = 45; // not the default fixed note (41), so key tracking off is audible
constexpr int kVelocity = 40; // a low bucket, so the velocity timbre parameters can matter
constexpr double kBpm = 150.0;
constexpr std::size_t kSamples = 24000; // 0.5 s: covers every layer's attack, pitch drop and clip

constexpr pid::Layer kVoiceLayers[] = {pid::Layer::Tok,  pid::Layer::Tick, pid::Layer::Punch,
                                       pid::Layer::Tail, pid::Layer::Rumble, pid::Layer::Noise};

/// All six layers sounding, velocity timbre on, every layer with a pitch drop, so that as many
/// parameters as possible reach the audio. Base A holds in milliseconds and tracks the note; base B
/// (beats) holds in beats and plays fixed pitches, which makes the parameters that base A leaves
/// inert (hold in beats, length mode, fixed note) audible.
ParamValues busyBase(bool beatsAndFixedPitch) {
    ParamValues v;
    for (auto l : kVoiceLayers) {
        v.set(pid::layer(l, pid::LayerSlot::Enabled), 1.0f);
        v.set(pid::layer(l, pid::LayerSlot::PitchStart), 12.0f);
        if (beatsAndFixedPitch) {
            v.set(pid::layer(l, pid::LayerSlot::LengthMode), 1.0f);
            v.set(pid::layer(l, pid::LayerSlot::AmpHoldBeats), 0.25f);
            v.set(pid::layer(l, pid::LayerSlot::KeyTrack), 0.0f);
        }
    }
    v.set(pid::kVelTimbreDepth, 0.5f);
    v.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 1.0f);
    return v;
}

struct Rendered {
    RenderKey key;
    std::vector<float> audio;
};

Rendered render(const ParamValues& v, int note = kNote, double sr = kSr, RenderQuality q = RenderQuality::Live,
                double bpm = kBpm) {
    Rendered r;
    RenderContext ctx;
    ctx.note = note;
    ctx.velocity = kVelocity;
    ctx.sampleRate = sr;
    ctx.quality = q;
    ctx.bpm = bpm;
    makeRenderKey(v, ctx, r.key);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512, q);
    voice->setParams(v);
    voice->setTempo(bpm);
    voice->noteOn(note, kVelocity);
    r.audio.assign(kSamples, 0.0f);
    voice->processTimbre(r.audio.data(), r.audio.size());
    return r;
}

bool sameAudio(const std::vector<float>& a, const std::vector<float>& b) {
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

/// The probe values of a parameter: a fifth and four fifths into its range and both ends,
/// sanitised; a probe equal to the base value is replaced by the other end of the range.
std::vector<float> probes(const ParamSpec& s, float base) {
    std::vector<float> out;
    for (float t : {0.2f, 0.8f, 0.0f, 1.0f}) {
        float x = sanitise(s, s.min + t * (s.max - s.min));
        if (quantise(s, x) == quantise(s, base)) x = sanitise(s, t < 0.5f ? s.max : s.min);
        if (quantise(s, x) != quantise(s, base)) out.push_back(x);
    }
    return out;
}

/// Keyed parameters of blocks the voice does not render yet (KickVoice.h, Scope), by key prefix.
bool notRenderedYet(const std::string& key) {
    static const char* const kPrefixes[] = {
        "shpA.", "shpB.", "shpC.", "shpD.", "lane",     "retrig.",    "flanger.",   "ring.",     "disperser.",
        "phaser.", "resonator.", "vocoder.", "formant.", "revA.",     "revB.",      "mb.",       "transient.",
        "widener.", "monoBelow.", "out.normalise", "out.targetLufs", "eq"};
    for (const char* p : kPrefixes)
        if (key.rfind(p, 0) == 0) return true;
    // Render and repitch (BRIEF 6.5) is not in the voice yet.
    return key.size() > 8 && key.compare(key.size() - 8, 8, ".repitch") == 0;
}

} // namespace

TEST_CASE("every parameter that changes the render changes the key, and a parameter outside the key changes neither",
          "[cachekey][params]") {
    const auto& reg = ParamRegistry::instance();
    std::set<std::string> changedTheAudio;
    std::size_t outsideKey = 0;
    for (bool beatsAndFixedPitch : {false, true}) {
        const ParamValues base = busyBase(beatsAndFixedPitch);
        const Rendered ref = render(base);
        REQUIRE(ref.audio.size() == kSamples);
        float peak = 0.0f;
        for (float x : ref.audio) peak = std::max(peak, std::abs(x));
        REQUIRE(peak > 0.1f); // the base kick sounds

        for (std::size_t i = 0; i < reg.size(); ++i) {
            const ParamSpec& spec = reg[i];
            for (float x : probes(spec, base.at(i))) {
                ParamValues v = base;
                v.setAt(i, x);
                const Rendered r = render(v);
                const bool audioChanged = !sameAudio(ref.audio, r.audio);
                const bool keyChanged = !(ref.key == r.key);
                INFO(spec.key << " " << base.at(i) << " -> " << x);
                if (!spec.keyed) {
                    ++outsideKey;
                    CHECK_FALSE(keyChanged);   // outside the key: the key must not move
                    CHECK_FALSE(audioChanged); // and the cacheable timbre must not depend on it
                    continue;
                }
                CHECK(keyChanged); // a keyed parameter's value is always in the key
                if (audioChanged) changedTheAudio.insert(spec.key);
            }
        }
    }
    // A keyed parameter that changes the audio in neither base is inert: only blocks the voice does
    // not render yet may have such parameters.
    std::string names;
    for (std::size_t i = 0; i < reg.size(); ++i)
        if (reg[i].keyed && !changedTheAudio.count(reg[i].key) && !notRenderedYet(reg[i].key)) names += reg[i].key + " ";
    INFO("keyed, never audible in the voice and not on the not-rendered-yet list: " << names);
    CHECK(names.empty());
    CHECK(changedTheAudio.size() > 100);
    CHECK(outsideKey >= 20); // master gain, velocity gain depth, declick and eight macros, in two bases
}

TEST_CASE("the render context changes the key exactly when it changes the render", "[cachekey]") {
    const ParamValues base = busyBase(false);
    const Rendered ref = render(base);
    auto differs = [&](const Rendered& r) { return !sameAudio(ref.audio, r.audio); };
    auto keyDiffers = [&](const Rendered& r) { return !(ref.key == r.key); };

    const Rendered note = render(base, kNote + 1);
    CHECK(differs(note));
    CHECK(keyDiffers(note));
    const Rendered rate = render(base, kNote, 44100.0);
    CHECK(differs(rate));
    CHECK(keyDiffers(rate));
    const Rendered quality = render(base, kNote, kSr, RenderQuality::Reference);
    CHECK(differs(quality));
    CHECK(keyDiffers(quality));
    // No parameter of the base kick is tempo-synced: the tempo is neither in the key nor the render.
    const Rendered bpm = render(base, kNote, kSr, RenderQuality::Live, 90.0);
    CHECK_FALSE(differs(bpm));
    CHECK_FALSE(keyDiffers(bpm));
    // A beat-length hold makes both depend on it.
    ParamValues synced = base;
    synced.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::LengthMode), 1.0f);
    synced.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::AmpHoldBeats), 1.0f);
    const Rendered s1 = render(synced, kNote, kSr, RenderQuality::Live, 150.0);
    const Rendered s2 = render(synced, kNote, kSr, RenderQuality::Live, 90.0);
    CHECK_FALSE(s1.key == s2.key);
    CHECK_FALSE(sameAudio(s1.audio, s2.audio));
}
