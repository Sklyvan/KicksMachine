#include "engine/Macros.h"

#include "dsp/Envelope.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace km::engine {

void Macro::setName(std::string_view n) noexcept {
    nameBuf.fill('\0');
    std::size_t len = std::min(n.size(), kMacroNameLength);
    // Never cut inside a UTF-8 sequence: step back over continuation bytes (10xxxxxx) so the cut
    // falls before the lead byte of the sequence that does not fit.
    if (len < n.size())
        while (len > 0 && (static_cast<unsigned char>(n[len]) & 0xC0u) == 0x80u) --len;
    std::memcpy(nameBuf.data(), n.data(), len);
}

std::string_view Macro::name() const noexcept {
    return {nameBuf.data(), static_cast<std::size_t>(std::find(nameBuf.begin(), nameBuf.end(), '\0') - nameBuf.begin())};
}

namespace {
bool isFinite(const MacroTarget& t) noexcept KM_REALTIME {
    return std::isfinite(t.from) && std::isfinite(t.to) && std::isfinite(t.curve);
}
} // namespace

bool Macro::addTarget(const MacroTarget& t) noexcept {
    if (targetCount >= kMaxMacroTargets || !isFinite(t)) return false;
    targets[targetCount++] = t;
    return true;
}

bool MacroSet::add(const Macro& m) noexcept {
    if (count >= kMaxMacros) return false;
    macros[count++] = m;
    return true;
}

float macroTargetValue(const MacroTarget& t, float m) noexcept KM_REALTIME {
    const double s = dsp::Envelope::shape(static_cast<double>(std::clamp(m, 0.0f, 1.0f)), t.curve);
    // Only values far outside every parameter's range are cut here: a double beyond float has no conversion.
    constexpr double kLimit = static_cast<double>(std::numeric_limits<float>::max());
    return static_cast<float>(
        std::clamp(static_cast<double>(t.from) + static_cast<double>(t.to - t.from) * s, -kLimit, kLimit));
}

double macroTargetOffset(const MacroTarget& t, float m) noexcept KM_REALTIME {
    return (static_cast<double>(t.to) - static_cast<double>(t.from)) *
           dsp::Envelope::shape(static_cast<double>(std::clamp(m, 0.0f, 1.0f)), t.curve);
}

float withOffsets(float value, double offsets) noexcept KM_REALTIME {
    constexpr double kLimit = static_cast<double>(std::numeric_limits<float>::max());
    return static_cast<float>(std::clamp(static_cast<double>(value) + offsets, -kLimit, kLimit));
}

// MovingParam (RunningOutput.cpp) is the same rule for one parameter, sample by sample.
void applyMacros(const MacroSet& set, const ParamValues& base, ParamValues& effective) noexcept KM_REALTIME {
    effective = base;
    const auto& reg = ParamRegistry::instance();
    // Parameters that already received a mapping in this pass (the first sets, later ones add).
    std::array<ParamId, kMaxMacros * kMaxMacroTargets> seenIds{};
    std::size_t seenCount = 0;
    struct Sum {
        std::size_t index = 0;
        double offsets = 0.0;
    };
    std::array<Sum, kMaxMacros * kMaxMacroTargets> sums{}; // of the adding mappings, one per parameter
    std::size_t sumCount = 0;
    for (std::size_t m = 0; m < set.count && m < kMaxMacros; ++m) {
        const float knob = base.get(pid::macro(static_cast<std::uint32_t>(m)));
        const Macro& macro = set.macros[m];
        for (std::size_t t = 0; t < macro.targetCount && t < kMaxMacroTargets; ++t) {
            const MacroTarget& tg = macro.targets[t];
            const auto idx = reg.indexOf(tg.param);
            if (!idx || isMacroParam(tg.param) || !isFinite(tg)) continue;
            if (tg.mode == MacroMode::Add) {
                std::size_t s = 0;
                while (s < sumCount && sums[s].index != *idx) ++s;
                if (s == sumCount) sums[sumCount++].index = *idx;
                sums[s].offsets += macroTargetOffset(tg, knob);
                continue;
            }
            bool first = true;
            for (std::size_t s = 0; s < seenCount; ++s)
                if (seenIds[s] == tg.param) first = false;
            if (first) seenIds[seenCount++] = tg.param;
            const float value = first ? macroTargetValue(tg, knob)
                                      : effective.at(*idx) + (macroTargetValue(tg, knob) - tg.from);
            effective.setAt(*idx, value);
        }
    }
    for (std::size_t s = 0; s < sumCount; ++s)
        effective.setAt(sums[s].index, withOffsets(effective.at(sums[s].index), sums[s].offsets));
}

std::vector<std::string> validateMacros(const MacroSet& set) {
    std::vector<std::string> errors;
    const auto& reg = ParamRegistry::instance();
    if (set.count > kMaxMacros) errors.push_back("more than 8 macros");
    for (std::size_t m = 0; m < set.count && m < kMaxMacros; ++m) {
        const Macro& macro = set.macros[m];
        const std::string where = "macro " + std::to_string(m + 1) + " '" + std::string(macro.name()) + "'";
        if (macro.name().empty()) errors.push_back(where + " has no name");
        if (macro.targetCount == 0) errors.push_back(where + " has no targets");
        for (std::size_t t = 0; t < macro.targetCount && t < kMaxMacroTargets; ++t) {
            const MacroTarget& tg = macro.targets[t];
            const auto* spec = reg.find(tg.param);
            if (!spec) {
                errors.push_back(where + " targets unknown parameter " + std::to_string(tg.param));
                continue;
            }
            if (isMacroParam(tg.param)) errors.push_back(where + " targets another macro");
            if (!spec->automatable) errors.push_back(where + " targets internal parameter " + spec->key);
            const std::pair<const char*, float> fields[] = {{"from", tg.from}, {"to", tg.to}, {"curve", tg.curve}};
            for (const auto& [field, value] : fields)
                if (!std::isfinite(value)) errors.push_back(where + ": " + field + " of " + spec->key + " is not a finite number");
            if (!isFinite(tg)) continue;
            if (tg.from < spec->min || tg.from > spec->max || tg.to < spec->min || tg.to > spec->max)
                errors.push_back(where + " maps " + spec->key + " outside its range");
            if (tg.curve < -1.0f || tg.curve > 1.0f) errors.push_back(where + " curve outside -1..1");
        }
    }
    return errors;
}

namespace {

using pid::Layer;
using pid::LayerSlot;

// Display names become default preset names, so they follow the preset text rules (D-287): no slash
// (alternative names go in parentheses).
constexpr StyleInfo kStyles[] = {
    // Hardstyle family
    {"euphoric", "hardstyle", "Euphoric", 148.0f, 152.0f},
    {"reversebass", "hardstyle", "Reverse Bass", 148.0f, 156.0f},
    {"midintro", "hardstyle", "Mid-intro", 148.0f, 156.0f},
    {"laser", "hardstyle", "Laser", 148.0f, 156.0f},
    {"hardpsy", "hardstyle", "Hardpsy", 148.0f, 156.0f},
    {"screech", "hardstyle", "Screech (FX)", 150.0f, 160.0f},
    {"earlyhard", "hardstyle", "Early Hardstyle", 138.0f, 145.0f},
    // Rawstyle family
    {"raw", "rawstyle", "Raw", 155.0f, 165.0f},
    {"gated", "rawstyle", "Gated", 155.0f, 165.0f},
    {"industrial", "rawstyle", "Industrial (Hollow)", 155.0f, 165.0f},
    {"kloenk", "rawstyle", "Kloenk (PVC)", 155.0f, 165.0f},
    {"zaag", "rawstyle", "Zaag", 155.0f, 165.0f},
    {"color", "rawstyle", "Color (Rainbow)", 155.0f, 165.0f},
    {"tonal", "rawstyle", "Tonal", 155.0f, 165.0f},
    {"klaplong", "rawstyle", "Klaplong (Pingpong)", 155.0f, 165.0f},
    {"barrel", "rawstyle", "Barrel", 155.0f, 165.0f},
    // Hardcore family
    {"gabber", "hardcore", "Gabber", 150.0f, 200.0f},
    {"millennium", "hardcore", "Millennium", 160.0f, 180.0f},
    {"mainstream", "hardcore", "Mainstream", 165.0f, 180.0f},
    {"frenchcore", "hardcore", "Frenchcore", 195.0f, 205.0f},
    {"terrorcore", "hardcore", "Terrorcore (Speedcore)", 230.0f, 300.0f},
    {"crossbreed", "hardcore", "Crossbreed", 170.0f, 180.0f},
    {"indhardcore", "hardcore", "Industrial Hardcore", 150.0f, 200.0f},
    // Uptempo family
    {"uptempo", "uptempo", "Uptempo", 190.0f, 260.0f},
    {"bounce", "uptempo", "Uptempo Bounce", 190.0f, 260.0f},
    {"upzaag", "uptempo", "Uptempo Zaag", 190.0f, 260.0f},
    {"piep", "uptempo", "Piep (Peep)", 190.0f, 260.0f},
    {"helicopter", "uptempo", "Helicopter", 190.0f, 260.0f},
    {"krach", "uptempo", "Krach", 130.0f, 220.0f},
    {"microwave", "uptempo", "Microwave", 155.0f, 165.0f},
    {"downtempo", "uptempo", "Downtempo (Slowtempo)", 100.0f, 140.0f},
    // Adjacent
    {"hardtechno", "adjacent", "Hard Techno", 140.0f, 155.0f},
    {"revtechno", "adjacent", "Reverse Bass Techno", 140.0f, 150.0f},
    {"schranz", "adjacent", "Schranz", 140.0f, 160.0f},
    {"hardtek", "adjacent", "Hardtek", 170.0f, 190.0f},
    {"hardtekk", "adjacent", "Hardtekk", 160.0f, 180.0f},
    {"jumpstyle", "adjacent", "Jumpstyle", 140.0f, 150.0f},
};

struct MacroDef {
    const char* name;
    std::uint8_t count;
    MacroTarget targets[3];
};

constexpr ParamId L(Layer l, LayerSlot s) { return pid::layer(l, s); }
constexpr ParamId EQ(std::uint32_t oneBased, pid::BellSlot s) { return pid::bell(oneBased - 1, s); }
constexpr ParamId FX(pid::Fx f, std::uint32_t slot) { return pid::fx(f, slot); }

// EQ bell roles used by the templates: eq02 pre-distortion resonant boost (400 Hz to 1 kHz),
// eq03 bass re-add / sub band (around 150 Hz), eq04 hollowing cut (around 300 Hz), eq05..eq07
// harmonic-hunting bells (zaag). Lane roles: lane1 bounce (EQ gain or level), lane2 sub knock,
// lane3 buzz (AM/FM movement). Phase 6 replaces these with fitted mappings.
const MacroDef kDefs[] = {
    {"Punch", 2, {{L(Layer::Punch, LayerSlot::Level), -12.0f, 3.0f, 0.0f}, {L(Layer::Punch, LayerSlot::PitchStart), 24.0f, 48.0f, 0.0f}}},
    {"Tail", 2, {{L(Layer::Tail, LayerSlot::AmpHold), 50.0f, 800.0f, 0.0f}, {L(Layer::Tail, LayerSlot::AmpDecay), 150.0f, 1500.0f, 0.0f}}},
    {"Length", 1, {{L(Layer::Tail, LayerSlot::AmpHoldBeats), 0.25f, 1.5f, 0.0f}}},
    {"Drive", 2, {{pid::shaper(0, pid::ShaperSlot::Drive), 6.0f, 36.0f, 0.0f}, {FX(pid::Fx::BusClip, pid::kBusClipDrive), 0.0f, 12.0f, 0.0f}}},
    {"Boost", 1, {{EQ(2, pid::BellSlot::Gain), 0.0f, 15.0f, 0.0f}}},
    {"Growl", 1, {{EQ(2, pid::BellSlot::Freq), 300.0f, 900.0f, 0.0f}}},
    {"Sweep", 1, {{L(Layer::Punch, LayerSlot::PitchTime), 60.0f, 420.0f, 0.0f}}},
    {"Space", 1, {{FX(pid::Fx::ReverbA, 8), 0.0f, 0.6f, 0.0f}}},
    {"Gate", 2, {{FX(pid::Fx::ReverbA, 8), 0.2f, 1.0f, 0.0f}, {L(Layer::Rumble, LayerSlot::Level), -30.0f, -6.0f, 0.0f}}},
    {"Hollow", 2, {{FX(pid::Fx::Phaser, 6), 0.0f, 1.0f, 0.0f}, {EQ(4, pid::BellSlot::Gain), 0.0f, -12.0f, 0.0f}}},
    {"Flange", 2, {{FX(pid::Fx::Flanger, 7), 0.0f, 1.0f, 0.0f}, {FX(pid::Fx::Flanger, 5), 0.2f, 0.9f, 0.0f}}},
    {"Ring", 1, {{FX(pid::Fx::RingMod, 3), 0.0f, 1.0f, 0.0f}}},
    {"Bells", 3, {{EQ(5, pid::BellSlot::Gain), 0.0f, 12.0f, 0.0f}, {EQ(6, pid::BellSlot::Gain), 0.0f, 12.0f, 0.0f}, {EQ(7, pid::BellSlot::Gain), 0.0f, 12.0f, 0.0f}}},
    {"Color", 2, {{FX(pid::Fx::Resonator, 7), 0.0f, 1.0f, 0.0f}, {FX(pid::Fx::Disperser, 5), 0.0f, 1.0f, 0.0f}}},
    {"Resonance", 2, {{FX(pid::Fx::Resonator, 5), 50.0f, 2000.0f, 0.0f}, {FX(pid::Fx::Phaser, 3), 0.3f, 0.95f, 0.0f}}},
    {"Retrig", 2, {{pid::retrig(pid::RetrigSlot::Level), -24.0f, 0.0f, 0.0f}, {pid::retrig(pid::RetrigSlot::Pitch), -12.0f, 0.0f, 0.0f}}},
    {"Bounce", 1, {{pid::lane(0, pid::LaneSlot::Depth), 0.0f, 1.0f, 0.0f}}},
    {"Knock", 2, {{pid::lane(1, pid::LaneSlot::Depth), 0.0f, 1.0f, 0.0f}, {EQ(3, pid::BellSlot::Gain), 0.0f, -24.0f, 0.0f}}},
    {"Piep", 2, {{FX(pid::Fx::Phaser, 3), 0.5f, 0.99f, 0.0f}, {L(Layer::Tick, LayerSlot::Level), -30.0f, 0.0f, 0.0f}}},
    {"Buzz", 2, {{pid::lane(2, pid::LaneSlot::Depth), 0.0f, 1.0f, 0.0f}, {pid::shaper(1, pid::ShaperSlot::Drive), 0.0f, 30.0f, 0.0f}}},
    {"Sub", 2, {{L(Layer::Rumble, LayerSlot::Level), -30.0f, 0.0f, 0.0f}, {EQ(3, pid::BellSlot::Gain), 0.0f, 9.0f, 0.0f}}},
    {"Width", 1, {{FX(pid::Fx::Widener, 2), 0.0f, 1.5f, 0.0f}}},
    {"Noise", 1, {{L(Layer::Noise, LayerSlot::Level), -40.0f, -6.0f, 0.0f}}},
    {"Click", 1, {{L(Layer::Tok, LayerSlot::Level), -30.0f, 0.0f, 0.0f}}},
    {"Disperse", 2, {{FX(pid::Fx::Disperser, 5), 0.0f, 1.0f, 0.0f}, {FX(pid::Fx::Disperser, 2), 200.0f, 800.0f, 0.0f}}},
    {"Crush", 1, {{pid::shaper(3, pid::ShaperSlot::Shape), 0.0f, 1.0f, 0.0f}}},
};

struct StyleTemplate {
    const char* style;
    const char* macros[kMaxMacros];
};

// Starter mappings from BRIEF section 4 and MILESTONE 2 (D-035). Four to eight per style.
const StyleTemplate kTemplates[] = {
    {"euphoric", {"Punch", "Tail", "Drive", "Boost", "Space", "Click"}},
    {"reversebass", {"Punch", "Tail", "Drive", "Sub", "Width", "Retrig"}},
    {"midintro", {"Punch", "Sweep", "Drive", "Space", "Click"}},
    {"laser", {"Punch", "Sweep", "Disperse", "Drive", "Space"}},
    {"hardpsy", {"Punch", "Length", "Drive", "Boost", "Space"}},
    {"screech", {"Punch", "Drive", "Boost", "Growl", "Space", "Tail"}},
    {"earlyhard", {"Punch", "Tail", "Drive", "Boost", "Click"}},
    {"raw", {"Punch", "Tail", "Drive", "Boost", "Growl", "Flange", "Width"}},
    {"gated", {"Punch", "Gate", "Drive", "Flange", "Width"}},
    {"industrial", {"Punch", "Hollow", "Drive", "Sub", "Noise", "Tail"}},
    {"kloenk", {"Punch", "Flange", "Ring", "Space", "Drive", "Tail"}},
    {"zaag", {"Tail", "Drive", "Bells", "Boost", "Sub", "Width"}},
    {"color", {"Punch", "Color", "Resonance", "Gate", "Drive"}},
    {"tonal", {"Punch", "Tail", "Resonance", "Color", "Drive", "Sub"}},
    {"klaplong", {"Punch", "Retrig", "Tail", "Drive", "Boost"}},
    {"barrel", {"Punch", "Flange", "Resonance", "Tail", "Drive"}},
    {"gabber", {"Punch", "Tail", "Drive", "Sweep", "Space"}},
    {"millennium", {"Punch", "Tail", "Drive", "Space", "Boost"}},
    {"mainstream", {"Punch", "Tail", "Drive", "Width", "Boost"}},
    {"frenchcore", {"Punch", "Tail", "Drive", "Sub", "Boost"}},
    {"terrorcore", {"Punch", "Tail", "Drive", "Crush"}},
    {"crossbreed", {"Punch", "Tail", "Drive", "Sub"}},
    {"indhardcore", {"Punch", "Tail", "Drive", "Noise", "Hollow"}},
    {"uptempo", {"Punch", "Tail", "Drive", "Boost", "Width", "Sub"}},
    {"bounce", {"Punch", "Tail", "Drive", "Bounce", "Width"}},
    {"upzaag", {"Tail", "Drive", "Bells", "Bounce", "Width"}},
    {"piep", {"Punch", "Piep", "Tail", "Drive", "Sub"}},
    {"helicopter", {"Tail", "Retrig", "Drive", "Bells"}},
    {"krach", {"Knock", "Tail", "Drive", "Boost"}},
    {"microwave", {"Buzz", "Drive", "Tail", "Punch"}},
    {"downtempo", {"Punch", "Length", "Drive", "Boost", "Width"}},
    {"hardtechno", {"Punch", "Space", "Drive", "Tail", "Sub"}},
    {"revtechno", {"Punch", "Tail", "Drive", "Sub"}},
    {"schranz", {"Punch", "Drive", "Tail", "Noise"}},
    {"hardtek", {"Punch", "Tail", "Drive", "Boost"}},
    {"hardtekk", {"Punch", "Tail", "Drive", "Boost"}},
    {"jumpstyle", {"Punch", "Tail", "Drive", "Click"}},
};

const MacroDef* findDef(std::string_view name) noexcept {
    for (const auto& d : kDefs)
        if (name == d.name) return &d;
    return nullptr;
}

} // namespace

std::span<const StyleInfo> styles() noexcept { return kStyles; }

const StyleInfo* findStyle(std::string_view id) noexcept {
    for (const auto& s : kStyles)
        if (id == s.id) return &s;
    return nullptr;
}

MacroSet styleMacros(std::string_view styleId) noexcept {
    MacroSet set;
    for (const auto& t : kTemplates) {
        if (styleId != t.style) continue;
        for (const char* name : t.macros) {
            if (!name) break;
            const MacroDef* def = findDef(name);
            if (!def) continue;
            Macro m(def->name);
            for (std::uint8_t i = 0; i < def->count; ++i) m.addTarget(def->targets[i]);
            set.add(m);
        }
        break;
    }
    return set;
}

} // namespace km::engine
