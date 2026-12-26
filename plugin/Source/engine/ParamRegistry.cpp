#include "engine/ParamRegistry.h"

#include "engine/Json.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace km::engine {

namespace {

using pid::Layer;
using pid::LayerSlot;

const std::vector<std::string> kWaveforms{"sine", "triangle", "saw", "square", "wavetable", "slice"};
const std::vector<std::string> kRoutes{"tok", "tick", "punch", "tail", "rumble", "noise", "bus"};
const std::vector<std::string> kLengthModes{"ms", "beats"};
const std::vector<std::string> kShaperTypes{"hard",      "tanh",       "cubic",    "sinefold",
                                            "overdrive", "diode",      "waveshaper", "inflator",
                                            "halfsine",  "wavefolder", "bitcrusher"};
const std::vector<std::string> kBellTypes{"bell", "lowCut", "highCut", "lowShelf", "highShelf", "notch", "bandPass"};
const std::vector<std::string> kLaneSync{"seconds", "beats"};
const std::vector<std::string> kPolarity{"positive", "negative"};
const std::vector<std::string> kScales{"harmonic", "chromatic", "major", "minor", "harmonicMinor", "pentatonic"};
const std::vector<std::string> kCarriers{"saw", "square", "noise"};
const std::vector<std::string> kReverbTypes{"fdn", "plate"};

constexpr int routeIndex(Layer l) { return static_cast<int>(l); }
constexpr int kRouteBus = 6;

class Builder {
public:
    std::vector<ParamSpec> specs;

    ParamSpec& real(ParamId id, std::string key, std::string name, std::string group, ParamUnit unit, float min,
                    float max, float def, float step, bool automatable, ParamScale scale = ParamScale::Linear) {
        ParamSpec p;
        p.id = id;
        p.key = std::move(key);
        p.name = std::move(name);
        p.group = std::move(group);
        p.type = ParamType::Float;
        p.unit = unit;
        p.scale = scale;
        p.min = min;
        p.max = max;
        p.def = def;
        p.step = step;
        p.automatable = automatable;
        specs.push_back(std::move(p));
        return specs.back();
    }
    ParamSpec& integer(ParamId id, std::string key, std::string name, std::string group, ParamUnit unit, int min,
                       int max, int def, bool automatable = false) {
        auto& p = real(id, std::move(key), std::move(name), std::move(group), unit, static_cast<float>(min),
                       static_cast<float>(max), static_cast<float>(def), 1.0f, automatable);
        p.type = ParamType::Int;
        return p;
    }
    ParamSpec& boolean(ParamId id, std::string key, std::string name, std::string group, bool def) {
        auto& p = real(id, std::move(key), std::move(name), std::move(group), ParamUnit::None, 0.0f, 1.0f,
                       def ? 1.0f : 0.0f, 1.0f, false);
        p.type = ParamType::Bool;
        return p;
    }
    ParamSpec& choice(ParamId id, std::string key, std::string name, std::string group,
                      const std::vector<std::string>& choices, int def) {
        auto& p = real(id, std::move(key), std::move(name), std::move(group), ParamUnit::None, 0.0f,
                       static_cast<float>(choices.size() - 1), static_cast<float>(def), 1.0f, false);
        p.type = ParamType::Choice;
        p.choices = choices;
        return p;
    }
};

struct OscLayerDefaults {
    Layer layer;
    const char* key;
    const char* label;
    bool enabled;
    float levelDb;
    int waveform;
    float startPhase;
    float keyTrack;
    int fixedNote;
    float pitchStart;
    float pitchTimeMs;
    float pitchTension;
    float attackMs;
    float holdMs;
    float holdBeats;
    float decayMs;
    float ampTension;
    bool repitch;
};

// Defaults follow the analysis (D-035): the high start pitch lives in the punch, the tail starts on
// its note and follows the key; tok and tick are fixed-pitch clicks.
constexpr OscLayerDefaults kOscLayers[] = {
    {Layer::Tok, "tok", "Tok", false, -6.0f, 0, 0.25f, 0.0f, 47, 12.0f, 5.0f, 0.5f, 0.0f, 2.0f, 0.0f, 8.0f, 0.5f, false},
    {Layer::Tick, "tick", "Tick", false, -12.0f, 1, 0.25f, 0.0f, 84, 24.0f, 2.0f, 0.5f, 0.0f, 0.0f, 0.0f, 3.0f, 0.5f,
     false},
    {Layer::Punch, "punch", "Punch", true, 0.0f, 0, 0.25f, 1.0f, 41, 36.0f, 150.0f, 0.8f, 0.5f, 0.0f, 0.0f, 300.0f,
     0.3f, false},
    {Layer::Tail, "tail", "Tail", true, -3.0f, 0, 0.0f, 1.0f, 41, 0.0f, 100.0f, 0.5f, 2.0f, 150.0f, 0.5f, 400.0f, 0.3f,
     true},
    {Layer::Rumble, "rumble", "Rumble", false, -12.0f, 0, 0.0f, 1.0f, 41, 0.0f, 50.0f, 0.0f, 20.0f, 100.0f, 0.5f,
     800.0f, 0.3f, false},
};

void addEnvelope(Builder& b, Layer l, const std::string& k, const std::string& label, float attack, float hold,
                 float holdBeats, float decay, float tension) {
    using U = ParamUnit;
    b.real(pid::layer(l, LayerSlot::AmpAttack), k + ".ampAttack", label + " Attack", k, U::Milliseconds, 0.0f, 100.0f,
           attack, 0.01f, true);
    b.real(pid::layer(l, LayerSlot::AmpHold), k + ".ampHold", label + " Hold", k, U::Milliseconds, 0.0f, 4000.0f, hold,
           0.1f, true);
    b.real(pid::layer(l, LayerSlot::AmpHoldBeats), k + ".ampHoldBeats", label + " Hold (beats)", k, U::Beats, 0.0f,
           4.0f, holdBeats, 0.001f, true);
    b.choice(pid::layer(l, LayerSlot::LengthMode), k + ".lengthMode", label + " Length Mode", k, kLengthModes, 0);
    b.real(pid::layer(l, LayerSlot::AmpDecay), k + ".ampDecay", label + " Decay", k, U::Milliseconds, 1.0f, 8000.0f,
           decay, 0.1f, true, ParamScale::Log);
    b.real(pid::layer(l, LayerSlot::AmpTension), k + ".ampTension", label + " Decay Curve", k, U::None, -1.0f, 1.0f,
           tension, 0.001f, true);
}

void addOscLayer(Builder& b, const OscLayerDefaults& d) {
    using U = ParamUnit;
    const Layer l = d.layer;
    const std::string k = d.key;
    const std::string label = d.label;
    b.boolean(pid::layer(l, LayerSlot::Enabled), k + ".enabled", label + " On", k, d.enabled);
    b.real(pid::layer(l, LayerSlot::Level), k + ".level", label + " Level", k, U::Decibels, -60.0f, 12.0f, d.levelDb,
           0.01f, true);
    b.choice(pid::layer(l, LayerSlot::Waveform), k + ".waveform", label + " Waveform", k, kWaveforms, d.waveform);
    b.real(pid::layer(l, LayerSlot::StartPhase), k + ".startPhase", label + " Start Phase", k, U::None, 0.0f, 1.0f,
           d.startPhase, 0.001f, false);
    b.real(pid::layer(l, LayerSlot::KeyTrack), k + ".keyTrack", label + " Key Track", k, U::None, 0.0f, 1.0f,
           d.keyTrack, 0.001f, false);
    b.integer(pid::layer(l, LayerSlot::FixedNote), k + ".fixedNote", label + " Fixed Note", k, U::Note, 0, 127,
              d.fixedNote);
    b.integer(pid::layer(l, LayerSlot::Octave), k + ".octave", label + " Octave", k, U::None, -3, 3, 0);
    b.integer(pid::layer(l, LayerSlot::Coarse), k + ".coarse", label + " Coarse", k, U::Semitones, -24, 24, 0, true);
    b.real(pid::layer(l, LayerSlot::Fine), k + ".fine", label + " Fine", k, U::Cents, -100.0f, 100.0f, 0.0f, 0.1f,
           true);
    b.real(pid::layer(l, LayerSlot::PitchStart), k + ".pitchStart", label + " Pitch Start", k, U::Semitones, 0.0f,
           72.0f, d.pitchStart, 0.01f, true);
    b.real(pid::layer(l, LayerSlot::PitchTime), k + ".pitchTime", label + " Pitch Drop", k, U::Milliseconds, 0.5f,
           2000.0f, d.pitchTimeMs, 0.01f, true, ParamScale::Log);
    b.real(pid::layer(l, LayerSlot::PitchTension), k + ".pitchTension", label + " Pitch Curve", k, U::None, -1.0f,
           1.0f, d.pitchTension, 0.001f, true);
    addEnvelope(b, l, k, label, d.attackMs, d.holdMs, d.holdBeats, d.decayMs, d.ampTension);
    b.boolean(pid::layer(l, LayerSlot::Repitch), k + ".repitch", label + " Render and Repitch", k, d.repitch);
}

void addNoiseLayer(Builder& b) {
    using U = ParamUnit;
    const Layer l = Layer::Noise;
    const std::string k = "noise";
    b.boolean(pid::layer(l, LayerSlot::Enabled), "noise.enabled", "Noise On", k, false);
    b.real(pid::layer(l, LayerSlot::Level), "noise.level", "Noise Level", k, U::Decibels, -60.0f, 12.0f, -18.0f, 0.01f,
           true);
    addEnvelope(b, l, k, "Noise", 0.0f, 0.0f, 0.0f, 60.0f, 0.5f);
    b.real(pid::layer(l, LayerSlot::NoiseLowCut), "noise.lowCut", "Noise Low Cut", k, U::Hertz, 20.0f, 20000.0f,
           200.0f, 0.01f, true, ParamScale::Log);
    b.real(pid::layer(l, LayerSlot::NoiseHighCut), "noise.highCut", "Noise High Cut", k, U::Hertz, 20.0f, 20000.0f,
           12000.0f, 0.01f, true, ParamScale::Log);
    b.integer(pid::layer(l, LayerSlot::NoiseSeed), "noise.seed", "Noise Seed", k, U::None, 0, 65535, 1);
}

void addGlobal(Builder& b) {
    using U = ParamUnit;
    b.real(pid::kMasterGain, "master.gain", "Master Gain", "global", U::Decibels, -48.0f, 12.0f, 0.0f, 0.01f, true)
        .keyed = false;
    b.real(pid::kVelGainDepth, "vel.gainDepth", "Velocity to Gain", "global", U::None, 0.0f, 1.0f, 1.0f, 0.001f, true)
        .keyed = false;
    b.real(pid::kVelTimbreDepth, "vel.timbreDepth", "Velocity to Timbre", "global", U::None, 0.0f, 1.0f, 0.0f, 0.001f,
           true);
    b.integer(pid::kVelBuckets, "vel.buckets", "Velocity Timbre Buckets", "global", U::None, 2, 4, 3);
    b.real(pid::kTuneCents, "tune.cents", "Fine Tune", "global", U::Cents, -100.0f, 100.0f, 0.0f, 0.1f, true);
    b.real(pid::kDeclickMs, "voice.declickMs", "Retrigger Declick", "global", U::Milliseconds, 2.0f, 5.0f, 3.0f, 0.01f,
           false)
        .keyed = false;
    b.real(pid::kVoiceLengthSec, "voice.length", "Kick Length", "global", U::Seconds, 0.25f, 8.0f, 2.0f, 0.001f, false);
}

void addShaperGroups(Builder& b) {
    using U = ParamUnit;
    using S = pid::ShaperSlot;
    static const char* kNames[] = {"A", "B", "C", "D"};
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) {
        const std::string k = std::string("shp") + kNames[g];
        const std::string label = std::string("Shaper ") + kNames[g];
        b.boolean(pid::shaper(g, S::Enabled), k + ".enabled", label + " On", k, false);
        b.choice(pid::shaper(g, S::Route), k + ".route", label + " Route", k, kRoutes,
                 g < 2 ? routeIndex(Layer::Tail) : kRouteBus);
        b.integer(pid::shaper(g, S::Position), k + ".position", label + " Position", k, U::None, 0, 7,
                  static_cast<int>(g));
        b.choice(pid::shaper(g, S::Type), k + ".type", label + " Type", k, kShaperTypes, 1);
        b.integer(pid::shaper(g, S::Passes), k + ".passes", label + " Reprocess Passes", k, U::None, 1, 5, 1);
        b.real(pid::shaper(g, S::Drive), k + ".drive", label + " Drive", k, U::Decibels, 0.0f, 48.0f, 12.0f, 0.01f,
               true);
        b.real(pid::shaper(g, S::Bias), k + ".bias", label + " Bias", k, U::None, -1.0f, 1.0f, 0.0f, 0.001f, true);
        b.real(pid::shaper(g, S::Shape), k + ".shape", label + " Character", k, U::None, 0.0f, 1.0f, 0.5f, 0.001f,
               true);
        b.real(pid::shaper(g, S::OutGain), k + ".outGain", label + " Output", k, U::Decibels, -24.0f, 12.0f, 0.0f,
               0.01f, true);
        b.real(pid::shaper(g, S::Mix), k + ".mix", label + " Mix", k, U::None, 0.0f, 1.0f, 1.0f, 0.001f, true);
    }
}

void addEq(Builder& b) {
    using U = ParamUnit;
    using S = pid::BellSlot;
    static constexpr float kDefaultFreqs[pid::kNumEqBells] = {30,   60,   100,  150,  200,  300,  400,
                                                              500,  700,  1000, 1500, 2000, 3000, 4000,
                                                              5000, 7000, 9000, 12000, 15000, 18000};
    for (std::uint32_t i = 0; i < pid::kNumEqBells; ++i) {
        char buf[8];
        std::snprintf(buf, sizeof buf, "eq%02u", static_cast<unsigned>(i + 1));
        const std::string k = buf;
        const std::string label = std::string("EQ ") + std::to_string(i + 1);
        b.boolean(pid::bell(i, S::Enabled), k + ".enabled", label + " On", k, false);
        b.choice(pid::bell(i, S::Type), k + ".type", label + " Type", k, kBellTypes, 0);
        b.choice(pid::bell(i, S::Route), k + ".route", label + " Route", k, kRoutes, routeIndex(Layer::Tail));
        b.integer(pid::bell(i, S::Position), k + ".position", label + " Position", k, U::None, 0, 7, 0);
        b.real(pid::bell(i, S::Freq), k + ".freq", label + " Frequency", k, U::Hertz, 20.0f, 20000.0f,
               kDefaultFreqs[i], 0.01f, true, ParamScale::Log);
        b.real(pid::bell(i, S::Gain), k + ".gain", label + " Gain", k, U::Decibels, -30.0f, 30.0f, 0.0f, 0.01f, true);
        b.real(pid::bell(i, S::Q), k + ".q", label + " Q", k, U::None, 0.1f, 40.0f, 0.707f, 0.001f, true,
               ParamScale::Log);
    }
}

void addLanes(Builder& b) {
    using U = ParamUnit;
    using S = pid::LaneSlot;
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) {
        const std::string k = "lane" + std::to_string(i + 1);
        const std::string label = "Lane " + std::to_string(i + 1);
        b.boolean(pid::lane(i, S::Enabled), k + ".enabled", label + " On", k, false);
        b.integer(pid::lane(i, S::Target), k + ".target", label + " Target", k, U::None, 0,
                  static_cast<int>(kMaxParamId - 1), 0);
        b.real(pid::lane(i, S::Depth), k + ".depth", label + " Depth", k, U::None, -1.0f, 1.0f, 1.0f, 0.001f, true);
        b.choice(pid::lane(i, S::SyncMode), k + ".syncMode", label + " Sync", k, kLaneSync, 0);
        b.real(pid::lane(i, S::LengthMs), k + ".lengthMs", label + " Length", k, U::Milliseconds, 0.0f, 2000.0f,
               500.0f, 0.1f, false);
        b.real(pid::lane(i, S::LengthBeats), k + ".lengthBeats", label + " Length (beats)", k, U::Beats, 0.0f, 4.0f,
               1.0f, 0.001f, false);
        b.integer(pid::lane(i, S::PointCount), k + ".points", label + " Breakpoints", k, U::None, 3,
                  static_cast<int>(pid::kMaxLanePoints), 3);
        for (std::uint32_t p = 0; p < pid::kMaxLanePoints; ++p) {
            const std::string pk = k + ".p" + std::to_string(p + 1);
            const std::string pl = label + " Point " + std::to_string(p + 1);
            const float t = static_cast<float>(p) / static_cast<float>(pid::kMaxLanePoints - 1);
            b.real(pid::lanePoint(i, p, 0), pk + ".time", pl + " Time", k, U::None, 0.0f, 1.0f, t, 0.001f, false);
            b.real(pid::lanePoint(i, p, 1), pk + ".value", pl + " Value", k, U::None, 0.0f, 1.0f, p == 0 ? 1.0f : 0.0f,
                   0.001f, false);
            b.real(pid::lanePoint(i, p, 2), pk + ".tension", pl + " Tension", k, U::None, -1.0f, 1.0f, 0.0f, 0.001f,
                   false);
        }
    }
}

void addEffects(Builder& b) {
    using U = ParamUnit;
    using pid::Fx;
    using pid::fx;
    const auto log = ParamScale::Log;
    const int punch = routeIndex(Layer::Punch);

    // Static flanger / comb (BRIEF 6.1): key-tracked delay k / f0, feedback polarity switch.
    b.boolean(fx(Fx::Flanger, 0), "flanger.enabled", "Flanger On", "fx.flanger", false);
    b.choice(fx(Fx::Flanger, 1), "flanger.route", "Flanger Route", "fx.flanger", kRoutes, punch);
    b.boolean(fx(Fx::Flanger, 2), "flanger.keyTrack", "Flanger Key Track", "fx.flanger", true);
    b.real(fx(Fx::Flanger, 3), "flanger.k", "Flanger Harmonic k", "fx.flanger", U::Ratio, 0.25f, 16.0f, 1.0f, 0.001f,
           true, log);
    b.real(fx(Fx::Flanger, 4), "flanger.delayMs", "Flanger Delay", "fx.flanger", U::Milliseconds, 0.05f, 25.0f, 2.0f,
           0.001f, true, log);
    b.real(fx(Fx::Flanger, 5), "flanger.feedback", "Flanger Feedback", "fx.flanger", U::None, 0.0f, 0.95f, 0.5f,
           0.001f, true);
    b.choice(fx(Fx::Flanger, 6), "flanger.polarity", "Flanger Polarity", "fx.flanger", kPolarity, 0);
    b.real(fx(Fx::Flanger, 7), "flanger.mix", "Flanger Mix", "fx.flanger", U::None, 0.0f, 1.0f, 0.5f, 0.001f, true);

    // Ring modulator: carrier ratio relative to the note.
    b.boolean(fx(Fx::RingMod, 0), "ring.enabled", "Ring Mod On", "fx.ring", false);
    b.choice(fx(Fx::RingMod, 1), "ring.route", "Ring Mod Route", "fx.ring", kRoutes, punch);
    b.real(fx(Fx::RingMod, 2), "ring.ratio", "Ring Mod Ratio", "fx.ring", U::Ratio, 0.125f, 16.0f, 2.0f, 0.001f, true,
           log);
    b.real(fx(Fx::RingMod, 3), "ring.mix", "Ring Mod Mix", "fx.ring", U::None, 0.0f, 1.0f, 0.5f, 0.001f, true);
    b.boolean(fx(Fx::RingMod, 4), "ring.keyTrack", "Ring Mod Key Track", "fx.ring", true);

    // Allpass disperser: up to 32 stages live, 128 in the reference render.
    b.boolean(fx(Fx::Disperser, 0), "disperser.enabled", "Disperser On", "fx.disperser", false);
    b.choice(fx(Fx::Disperser, 1), "disperser.route", "Disperser Route", "fx.disperser", kRoutes, punch);
    b.real(fx(Fx::Disperser, 2), "disperser.freq", "Disperser Frequency", "fx.disperser", U::Hertz, 20.0f, 5000.0f,
           380.0f, 0.01f, true, log);
    b.real(fx(Fx::Disperser, 3), "disperser.spread", "Disperser Spread", "fx.disperser", U::None, 0.1f, 10.0f, 1.0f,
           0.001f, true, log);
    b.integer(fx(Fx::Disperser, 4), "disperser.stages", "Disperser Stages", "fx.disperser", U::None, 1, 128, 16);
    b.real(fx(Fx::Disperser, 5), "disperser.mix", "Disperser Mix", "fx.disperser", U::None, 0.0f, 1.0f, 1.0f, 0.001f,
           true);

    // Static phaser: high-resonance allpass chain.
    b.boolean(fx(Fx::Phaser, 0), "phaser.enabled", "Phaser On", "fx.phaser", false);
    b.choice(fx(Fx::Phaser, 1), "phaser.route", "Phaser Route", "fx.phaser", kRoutes, punch);
    b.real(fx(Fx::Phaser, 2), "phaser.freq", "Phaser Frequency", "fx.phaser", U::Hertz, 20.0f, 5000.0f, 1000.0f, 0.01f,
           true, log);
    b.real(fx(Fx::Phaser, 3), "phaser.resonance", "Phaser Resonance", "fx.phaser", U::None, 0.0f, 0.99f, 0.7f, 0.001f,
           true);
    b.integer(fx(Fx::Phaser, 4), "phaser.stages", "Phaser Stages", "fx.phaser", U::None, 2, 16, 6);
    b.real(fx(Fx::Phaser, 5), "phaser.spread", "Phaser Spread", "fx.phaser", U::None, 0.0f, 1.0f, 0.5f, 0.001f, true);
    b.real(fx(Fx::Phaser, 6), "phaser.mix", "Phaser Mix", "fx.phaser", U::None, 0.0f, 1.0f, 1.0f, 0.001f, true);

    // Resonator bank: 16 to 32 resonators tuned to note harmonics and a scale.
    b.boolean(fx(Fx::Resonator, 0), "resonator.enabled", "Resonator On", "fx.resonator", false);
    b.choice(fx(Fx::Resonator, 1), "resonator.route", "Resonator Route", "fx.resonator", kRoutes, punch);
    b.integer(fx(Fx::Resonator, 2), "resonator.count", "Resonator Count", "fx.resonator", U::None, 16, 32, 16);
    b.choice(fx(Fx::Resonator, 3), "resonator.scale", "Resonator Scale", "fx.resonator", kScales, 0);
    b.integer(fx(Fx::Resonator, 4), "resonator.root", "Resonator Root", "fx.resonator", U::Semitones, -24, 24, 0);
    b.real(fx(Fx::Resonator, 5), "resonator.decay", "Resonator Decay", "fx.resonator", U::Milliseconds, 10.0f, 5000.0f,
           300.0f, 0.1f, true, log);
    b.real(fx(Fx::Resonator, 6), "resonator.bright", "Resonator Brightness", "fx.resonator", U::None, 0.0f, 1.0f, 0.5f,
           0.001f, true);
    b.real(fx(Fx::Resonator, 7), "resonator.mix", "Resonator Mix", "fx.resonator", U::None, 0.0f, 1.0f, 0.5f, 0.001f,
           true);
    b.boolean(fx(Fx::Resonator, 8), "resonator.keyTrack", "Resonator Key Track", "fx.resonator", true);

    // Channel vocoder: 16 to 24 bands with envelope followers.
    b.boolean(fx(Fx::Vocoder, 0), "vocoder.enabled", "Vocoder On", "fx.vocoder", false);
    b.choice(fx(Fx::Vocoder, 1), "vocoder.route", "Vocoder Route", "fx.vocoder", kRoutes, punch);
    b.integer(fx(Fx::Vocoder, 2), "vocoder.bands", "Vocoder Bands", "fx.vocoder", U::None, 16, 24, 16);
    b.choice(fx(Fx::Vocoder, 3), "vocoder.carrier", "Vocoder Carrier", "fx.vocoder", kCarriers, 0);
    b.real(fx(Fx::Vocoder, 4), "vocoder.release", "Vocoder Release", "fx.vocoder", U::Milliseconds, 1.0f, 500.0f, 30.0f,
           0.01f, true, log);
    b.real(fx(Fx::Vocoder, 5), "vocoder.mix", "Vocoder Mix", "fx.vocoder", U::None, 0.0f, 1.0f, 1.0f, 0.001f, true);

    // Formant shifter.
    b.boolean(fx(Fx::Formant, 0), "formant.enabled", "Formant On", "fx.formant", false);
    b.choice(fx(Fx::Formant, 1), "formant.route", "Formant Route", "fx.formant", kRoutes, punch);
    b.real(fx(Fx::Formant, 2), "formant.shift", "Formant Shift", "fx.formant", U::Semitones, -24.0f, 24.0f, 0.0f, 0.01f,
           true);
    b.real(fx(Fx::Formant, 3), "formant.mix", "Formant Mix", "fx.formant", U::None, 0.0f, 1.0f, 1.0f, 0.001f, true);

    // Two reverbs (gated style: a second reverb with lowered formant). FDN or plate.
    struct Rev {
        Fx fx;
        const char* key;
        const char* label;
        int route;
    };
    for (const Rev r : {Rev{Fx::ReverbA, "revA", "Reverb A", punch}, Rev{Fx::ReverbB, "revB", "Reverb B", kRouteBus}}) {
        const std::string k = r.key;
        const std::string g = "fx." + k;
        const std::string label = r.label;
        b.boolean(fx(r.fx, 0), k + ".enabled", label + " On", g, false);
        b.choice(fx(r.fx, 1), k + ".route", label + " Route", g, kRoutes, r.route);
        b.choice(fx(r.fx, 2), k + ".type", label + " Type", g, kReverbTypes, 0);
        b.real(fx(r.fx, 3), k + ".decay", label + " Decay", g, U::Seconds, 0.1f, 10.0f, 1.5f, 0.001f, true, log);
        b.real(fx(r.fx, 4), k + ".damping", label + " Damping", g, U::Hertz, 500.0f, 20000.0f, 8000.0f, 0.01f, true,
               log);
        b.real(fx(r.fx, 5), k + ".predelay", label + " Predelay", g, U::Milliseconds, 0.0f, 100.0f, 0.0f, 0.01f, true);
        b.real(fx(r.fx, 6), k + ".size", label + " Size", g, U::None, 0.0f, 1.0f, 0.5f, 0.001f, true);
        b.real(fx(r.fx, 7), k + ".mod", label + " Modulation", g, U::None, 0.0f, 1.0f, 0.2f, 0.001f, false);
        b.real(fx(r.fx, 8), k + ".mix", label + " Mix", g, U::None, 0.0f, 1.0f, 0.3f, 0.001f, true);
    }

    // Multiband dynamics, OTT-style; upward-only by default (downward 0).
    b.boolean(fx(Fx::Multiband, 0), "mb.enabled", "Multiband On", "fx.mb", false);
    b.choice(fx(Fx::Multiband, 1), "mb.route", "Multiband Route", "fx.mb", kRoutes, kRouteBus);
    b.real(fx(Fx::Multiband, 2), "mb.depth", "Multiband Depth", "fx.mb", U::None, 0.0f, 1.0f, 0.5f, 0.001f, true);
    b.real(fx(Fx::Multiband, 3), "mb.upward", "Multiband Upward", "fx.mb", U::None, 0.0f, 1.0f, 1.0f, 0.001f, true);
    b.real(fx(Fx::Multiband, 4), "mb.downward", "Multiband Downward", "fx.mb", U::None, 0.0f, 1.0f, 0.0f, 0.001f, true);
    b.real(fx(Fx::Multiband, 5), "mb.time", "Multiband Time", "fx.mb", U::Milliseconds, 1.0f, 500.0f, 20.0f, 0.01f,
           true, log);
    b.real(fx(Fx::Multiband, 6), "mb.lowX", "Multiband Low Crossover", "fx.mb", U::Hertz, 40.0f, 1000.0f, 120.0f,
           0.01f, false, log);
    b.real(fx(Fx::Multiband, 7), "mb.highX", "Multiband High Crossover", "fx.mb", U::Hertz, 1000.0f, 16000.0f, 2500.0f,
           0.01f, false, log);
    b.real(fx(Fx::Multiband, 8), "mb.outGain", "Multiband Output", "fx.mb", U::Decibels, -24.0f, 24.0f, 0.0f, 0.01f,
           true);

    // Bus blocks.
    b.boolean(fx(Fx::Transient, 0), "transient.enabled", "Transient On", "fx.transient", false);
    b.choice(fx(Fx::Transient, 1), "transient.route", "Transient Route", "fx.transient", kRoutes, kRouteBus);
    b.real(fx(Fx::Transient, 2), "transient.attack", "Transient Attack", "fx.transient", U::None, -1.0f, 1.0f, 0.0f,
           0.001f, true);
    b.real(fx(Fx::Transient, 3), "transient.sustain", "Transient Sustain", "fx.transient", U::None, -1.0f, 1.0f, 0.0f,
           0.001f, true);

    // Width is made after the render cache (D-607): none of these five is in the render key.
    b.boolean(fx(Fx::Widener, 0), "widener.enabled", "Widener On", "fx.widener", false).keyed = false;
    b.real(fx(Fx::Widener, pid::kWidenerWidth), "widener.width", "Width", "fx.widener", U::None, 0.0f, 2.0f, 1.0f, 0.001f,
           true)
        .keyed = false;
    b.real(fx(Fx::Widener, pid::kWidenerLowBypass), "widener.lowBypass", "Width Low Bypass", "fx.widener", U::Hertz,
           20.0f, 500.0f, 200.0f, 0.01f, true, log)
        .keyed = false;

    b.boolean(fx(Fx::MonoBelow, 0), "monoBelow.enabled", "Mono Below On", "fx.monoBelow", true).keyed = false;
    b.real(fx(Fx::MonoBelow, pid::kMonoBelowFreq), "monoBelow.freq", "Mono Below", "fx.monoBelow", U::Hertz, 50.0f,
           500.0f, 200.0f, 0.01f, true, log)
        .keyed = false;

    b.boolean(fx(Fx::BusClip, 0), "busClip.enabled", "Bus Clip On", "fx.busClip", true);
    b.real(fx(Fx::BusClip, pid::kBusClipDrive), "busClip.drive", "Bus Clip Drive", "fx.busClip", U::Decibels, 0.0f,
           36.0f, 6.0f, 0.01f, true);
    b.real(fx(Fx::BusClip, pid::kBusClipCeiling), "busClip.ceiling", "Bus Clip Ceiling", "fx.busClip", U::Decibels,
           -24.0f, 0.0f, -1.0f, 0.01f, true);

    b.boolean(fx(Fx::Output, 0), "out.normalise", "Loudness Normaliser On", "fx.out", false);
    b.real(fx(Fx::Output, 2), "out.targetLufs", "Normaliser Target", "fx.out", U::Decibels, -30.0f, 0.0f, -8.0f, 0.01f,
           false);
    b.real(fx(Fx::Output, pid::kOutDcHz), "out.dcHz", "DC Blocker", "fx.out", U::Hertz, 5.0f, 10.0f, 7.0f, 0.01f, false);
}

// Schema v2 (D-061 update): position of every routable effect inside its route's chain, slot 20 of
// the effect's section. Blocks of one route run in ascending position; equal positions run in
// ascending stable ID (shaper groups, then EQ bells, then effects). Defaults put reverb A before
// the distortion (BRIEF 4: reverb often before distortion) and the dynamics after it.
void addEffectPositionsV2(Builder& b) {
    using pid::Fx;
    struct Pos {
        Fx fx;
        const char* key;
        const char* label;
        int def;
    };
    constexpr Pos kPositions[] = {
        {Fx::Flanger, "flanger", "Flanger", 4},   {Fx::RingMod, "ring", "Ring Mod", 4},
        {Fx::Disperser, "disperser", "Disperser", 4}, {Fx::Phaser, "phaser", "Phaser", 4},
        {Fx::Resonator, "resonator", "Resonator", 4}, {Fx::Vocoder, "vocoder", "Vocoder", 4},
        {Fx::Formant, "formant", "Formant", 4},   {Fx::ReverbA, "revA", "Reverb A", 0},
        {Fx::ReverbB, "revB", "Reverb B", 7},     {Fx::Multiband, "mb", "Multiband", 6},
        {Fx::Transient, "transient", "Transient", 6},
    };
    for (const auto& p : kPositions) {
        const std::string k = p.key;
        b.integer(pid::fx(p.fx, pid::kFxPosition), k + ".position", std::string(p.label) + " Position", "fx." + k,
                  ParamUnit::None, 0, 7, p.def)
            .since = 2;
    }
}

// Schema v3 (D-606): where the width sets in.
void addWidthV3(Builder& b) {
    ParamSpec& p = b.real(pid::fx(pid::Fx::Widener, pid::kWidenerFreq), "widener.freq", "Width Frequency", "fx.widener",
                          ParamUnit::Hertz, 500.0f, 16000.0f, 4000.0f, 0.01f, true, ParamScale::Log);
    p.since = 3;
    p.keyed = false;
}

void addRetrigger(Builder& b) {
    using U = ParamUnit;
    using S = pid::RetrigSlot;
    b.boolean(pid::retrig(S::Enabled), "retrig.enabled", "Retrigger On", "retrig", false);
    b.integer(pid::retrig(S::Count), "retrig.count", "Retrigger Count", "retrig", U::None, 1, 8, 1);
    b.real(pid::retrig(S::OffsetBeats), "retrig.offsetBeats", "Retrigger Offset", "retrig", U::Beats, 0.03125f, 1.0f,
           0.25f, 0.00001f, true);
    b.real(pid::retrig(S::Level), "retrig.level", "Retrigger Level", "retrig", U::Decibels, -48.0f, 6.0f, -6.0f, 0.01f,
           true);
    b.real(pid::retrig(S::Pitch), "retrig.pitch", "Retrigger Pitch", "retrig", U::Semitones, -24.0f, 24.0f, 0.0f,
           0.01f, true);
}

void addMacros(Builder& b) {
    for (std::uint32_t m = 0; m < pid::kNumMacros; ++m) {
        b.real(pid::macro(m), "macro" + std::to_string(m + 1), "Macro " + std::to_string(m + 1), "macro",
               ParamUnit::None, 0.0f, 1.0f, 0.0f, 0.001f, true)
            .keyed = false; // the mapped parameters carry the sound into the key
    }
}

std::vector<ParamSpec> buildSpecs() {
    Builder b;
    addGlobal(b);
    for (const auto& d : kOscLayers) addOscLayer(b, d);
    addNoiseLayer(b);
    addShaperGroups(b);
    addEq(b);
    addLanes(b);
    addEffects(b);
    addRetrigger(b);
    addMacros(b);
    addEffectPositionsV2(b); // appended in schema v2; IDs sort into their sections
    addWidthV3(b);
    return std::move(b.specs);
}

const char* typeName(ParamType t) {
    switch (t) {
    case ParamType::Float: return "float";
    case ParamType::Int: return "int";
    case ParamType::Bool: return "bool";
    case ParamType::Choice: return "choice";
    }
    return "float";
}

double computeInvStep(float step) {
    // Display steps are powers of ten below 1: work with the integer reciprocal so quantised values
    // are the nearest floats to short decimals (0.25, not 0.25000001).
    return step < 1.0f ? std::round(1.0 / static_cast<double>(step)) : 0.0;
}

/// Cached reciprocal (set in finalise); specs built by hand fall back to computing it.
inline double stepScale(const ParamSpec& spec) noexcept {
    if (spec.invStep > 0.0 || spec.step >= 1.0f) return spec.invStep;
    return computeInvStep(spec.step);
}

const char* scaleName(ParamScale s) { return s == ParamScale::Log ? "log" : "linear"; }

} // namespace

#ifdef KM_NEXT_SCHEMA_PARAMS
/// Only in km_next_schema_tests, which defines it: the parameters of a later release (D-555).
void addNextSchemaParams(std::vector<ParamSpec>& specs);
#endif

const ParamRegistry& ParamRegistry::instance() {
    static const ParamRegistry reg = [] {
        ParamRegistry r;
        r.specs_ = buildSpecs();
#ifdef KM_NEXT_SCHEMA_PARAMS
        addNextSchemaParams(r.specs_);
#endif
        r.finalise();
        return r;
    }();
    return reg;
}

ParamRegistry ParamRegistry::fromSpecs(std::vector<ParamSpec> specs) {
    ParamRegistry r;
    r.specs_ = std::move(specs);
    r.finalise();
    return r;
}

void ParamRegistry::finalise() {
    std::stable_sort(specs_.begin(), specs_.end(), [](const ParamSpec& a, const ParamSpec& b) { return a.id < b.id; });
    byId_.fill(0xFFFF);
    automatable_.clear();
    internal_.clear();
    byKey_.clear();
    for (std::size_t i = 0; i < specs_.size(); ++i) {
        auto& p = specs_[i];
        p.invStep = computeInvStep(p.step);
        if (p.id < kMaxParamId && byId_[p.id] == 0xFFFF) byId_[p.id] = static_cast<std::uint16_t>(i);
        (p.automatable ? automatable_ : internal_).push_back(i);
        byKey_.emplace_back(p.key, i);
    }
    std::stable_sort(byKey_.begin(), byKey_.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
}

std::optional<std::size_t> ParamRegistry::indexOf(ParamId id) const noexcept KM_REALTIME {
    if (id >= kMaxParamId || byId_[id] == 0xFFFF) return std::nullopt;
    return byId_[id];
}

std::optional<std::size_t> ParamRegistry::indexOf(std::string_view key) const noexcept {
    const auto it = std::lower_bound(byKey_.begin(), byKey_.end(), key,
                                     [](const auto& e, std::string_view k) { return e.first < k; });
    if (it == byKey_.end() || it->first != key) return std::nullopt;
    return it->second;
}

const ParamSpec* ParamRegistry::find(ParamId id) const noexcept KM_REALTIME {
    const auto i = indexOf(id);
    return i ? &specs_[*i] : nullptr;
}

const ParamSpec* ParamRegistry::find(std::string_view key) const noexcept {
    const auto i = indexOf(key);
    return i ? &specs_[*i] : nullptr;
}

float sanitise(const ParamSpec& spec, float value) noexcept KM_REALTIME {
    if (!(value == value)) value = spec.def; // NaN
    value = std::clamp(value, spec.min, spec.max);
    if (spec.type != ParamType::Float) value = std::round(value);
    return value == 0.0f ? 0.0f : value; // no negative zero
}

std::int64_t quantisedSteps(const ParamSpec& spec, float value) noexcept KM_REALTIME {
    const double v = static_cast<double>(sanitise(spec, value));
    const double inv = stepScale(spec);
    return inv > 0.0 ? std::llround(v * inv) : std::llround(v / static_cast<double>(spec.step));
}

float quantise(const ParamSpec& spec, float value) noexcept KM_REALTIME {
    const auto n = static_cast<double>(quantisedSteps(spec, value));
    const double inv = stepScale(spec);
    const double q = inv > 0.0 ? n / inv : n * static_cast<double>(spec.step);
    const float f = std::clamp(static_cast<float>(q), spec.min, spec.max);
    return f == 0.0f ? 0.0f : f;
}

float toNormalised(const ParamSpec& spec, float value) noexcept {
    const double v = static_cast<double>(sanitise(spec, value));
    const double lo = spec.min, hi = spec.max;
    if (spec.scale == ParamScale::Log) return static_cast<float>(std::log(v / lo) / std::log(hi / lo));
    return static_cast<float>((v - lo) / (hi - lo));
}

float fromNormalised(const ParamSpec& spec, float normalised) noexcept {
    const double n = std::clamp(static_cast<double>(normalised), 0.0, 1.0);
    const double lo = spec.min, hi = spec.max;
    const double v = spec.scale == ParamScale::Log ? lo * std::pow(hi / lo, n) : lo + n * (hi - lo);
    return sanitise(spec, static_cast<float>(v));
}

std::string schemaSnapshotJson(const ParamRegistry& registry) {
    using json::Value;
    Value root = Value::object();
    root.set("format", "kicksmachine.param-schema");
    root.set("schema_version", static_cast<int>(kParamSchemaVersion));
    root.set("automatable", static_cast<int>(registry.automatable().size()));
    root.set("total", static_cast<int>(registry.size()));
    Value params = Value::array();
    for (const auto& p : registry.all()) {
        Value e = Value::object();
        e.set("id", static_cast<int>(p.id));
        e.set("key", p.key);
        e.set("type", typeName(p.type));
        e.set("scale", scaleName(p.scale));
        e.set("automatable", p.automatable);
        e.set("min", Value::fromFloat(p.min));
        e.set("max", Value::fromFloat(p.max));
        e.set("default", Value::fromFloat(p.def));
        e.set("step", Value::fromFloat(p.step));
        e.set("since", static_cast<int>(p.since));
        if (!p.choices.empty()) {
            Value c = Value::array();
            for (const auto& s : p.choices) c.push(s);
            e.set("choices", std::move(c));
        }
        params.push(std::move(e));
    }
    root.set("params", std::move(params));
    return json::write(root);
}

std::vector<std::string> checkSchemaCompatible(std::string_view frozenSnapshotJson, const ParamRegistry& current) {
    std::vector<std::string> errors;
    json::Value root;
    const auto r = json::parse(frozenSnapshotJson, root);
    if (!r.ok) {
        errors.push_back("frozen snapshot is not valid JSON: " + r.error);
        return errors;
    }
    const auto* version = root.get("schema_version");
    const auto* params = root.get("params");
    if (!version || !version->isNumber() || !params || !params->isArray()) {
        errors.push_back("frozen snapshot lacks schema_version or params");
        return errors;
    }
    const int frozenVersion = static_cast<int>(version->asNumber());
    if (kParamSchemaVersion < frozenVersion)
        errors.push_back("kParamSchemaVersion is below the frozen schema version");

    // Duplicates in the current list: lookups would silently resolve to only one of them.
    {
        std::set<ParamId> seenIds;
        std::set<std::string> seenKeys;
        for (const auto& p : current.all()) {
            if (!seenIds.insert(p.id).second) errors.push_back("duplicate param ID " + std::to_string(p.id));
            if (!seenKeys.insert(p.key).second) errors.push_back("duplicate param key '" + p.key + "'");
        }
    }

    std::set<ParamId> frozenIds;
    for (std::size_t i = 0; i < params->size(); ++i) {
        const auto& e = params->at(i);
        const auto* id = e.get("id");
        const auto* key = e.get("key");
        const auto* type = e.get("type");
        const auto* automatable = e.get("automatable");
        if (!id || !key || !type || !automatable) {
            errors.push_back("frozen entry " + std::to_string(i) + " is incomplete");
            continue;
        }
        const auto pidValue = static_cast<ParamId>(id->asNumber());
        frozenIds.insert(pidValue);
        const std::string where = "param " + std::to_string(pidValue) + " '" + key->asString() + "'";
        const auto* p = current.find(pidValue);
        if (!p) {
            errors.push_back(where + " was removed or renumbered (IDs are permanent)");
            continue;
        }
        if (p->key != key->asString()) errors.push_back(where + " changed its key to '" + p->key + "'");
        if (typeName(p->type) != type->asString()) errors.push_back(where + " changed its type");
        if (p->automatable != automatable->asBool()) errors.push_back(where + " changed its automatable flag");
        if (const auto* since = e.get("since"); since && static_cast<int>(since->asNumber()) != p->since)
            errors.push_back(where + " changed its since version");
        if (const auto* scale = e.get("scale"); scale && scale->asString() != scaleName(p->scale))
            errors.push_back(where + " changed its scale");
        const auto* mn = e.get("min");
        const auto* mx = e.get("max");
        if (p->automatable && p->type != ParamType::Choice && mn && mx &&
            (p->min != static_cast<float>(mn->asNumber()) || p->max != static_cast<float>(mx->asNumber())))
            errors.push_back(where + " changed the range of an automatable parameter");
        if (const auto* step = e.get("step"); p->automatable && step && p->step != static_cast<float>(step->asNumber()))
            errors.push_back(where + " changed the step of an automatable parameter");
        if (const auto* ch = e.get("choices")) {
            if (p->choices.size() < ch->size()) {
                errors.push_back(where + " lost choices");
            } else {
                for (std::size_t c = 0; c < ch->size(); ++c)
                    if (p->choices[c] != ch->at(c).asString()) errors.push_back(where + " reordered or renamed choices");
            }
        }
    }
    for (const auto& p : current.all()) {
        if (frozenIds.count(p.id)) continue;
        if (p.since <= frozenVersion)
            errors.push_back("new param " + std::to_string(p.id) + " '" + p.key +
                             "' must have since > frozen schema version " + std::to_string(frozenVersion));
        if (p.since > kParamSchemaVersion)
            errors.push_back("new param '" + p.key + "' has since above kParamSchemaVersion");
    }
    // Keys may not be reused by a different ID either.
    std::set<std::string> frozenKeys;
    for (std::size_t i = 0; i < params->size(); ++i)
        if (const auto* key = params->at(i).get("key")) frozenKeys.insert(key->asString());
    for (const auto& p : current.all())
        if (!frozenIds.count(p.id) && frozenKeys.count(p.key))
            errors.push_back("new param " + std::to_string(p.id) + " reuses the frozen key '" + p.key + "'");
    return errors;
}

std::string schemaAttributesJson(const ParamRegistry& registry, std::uint16_t maxSince) {
    using json::Value;
    Value root = Value::object();
    root.set("format", "kicksmachine.param-attributes");
    root.set("schema_version", static_cast<int>(maxSince));
    Value params = Value::array();
    for (const auto& p : registry.all()) {
        if (p.since > maxSince) continue;
        Value e = Value::object();
        e.set("id", static_cast<int>(p.id));
        e.set("key", p.key);
        e.set("scale", scaleName(p.scale));
        e.set("since", static_cast<int>(p.since));
        e.set("step", Value::fromFloat(p.step));
        e.set("automatable", p.automatable);
        params.push(std::move(e));
    }
    root.set("params", std::move(params));
    return json::write(root);
}

std::vector<std::string> checkFrozenAttributes(std::string_view attributesJson, const ParamRegistry& current) {
    std::vector<std::string> errors;
    json::Value root;
    const auto r = json::parse(attributesJson, root);
    if (!r.ok) {
        errors.push_back("attribute pin is not valid JSON: " + r.error);
        return errors;
    }
    const auto* params = root.get("params");
    if (!params || !params->isArray()) {
        errors.push_back("attribute pin lacks params");
        return errors;
    }
    for (std::size_t i = 0; i < params->size(); ++i) {
        const auto& e = params->at(i);
        const auto* id = e.get("id");
        const auto* scale = e.get("scale");
        const auto* since = e.get("since");
        const auto* step = e.get("step");
        if (!id || !scale || !since || !step) {
            errors.push_back("attribute entry " + std::to_string(i) + " is incomplete");
            continue;
        }
        const auto pidValue = static_cast<ParamId>(id->asNumber());
        const auto* p = current.find(pidValue);
        const std::string where = "pinned param " + std::to_string(pidValue);
        if (!p) {
            errors.push_back(where + " was removed or renumbered");
            continue;
        }
        if (scale->asString() != scaleName(p->scale)) errors.push_back(where + " '" + p->key + "' changed its scale");
        if (static_cast<int>(since->asNumber()) != p->since)
            errors.push_back(where + " '" + p->key + "' changed its since version");
        if (p->automatable && p->step != static_cast<float>(step->asNumber()))
            errors.push_back(where + " '" + p->key + "' changed the step of an automatable parameter");
    }
    return errors;
}

} // namespace km::engine
