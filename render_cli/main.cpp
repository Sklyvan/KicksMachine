// render_cli: offline renderer.
// Target interface (BRIEF 6.4):
//   render_cli --preset presets/zaag_01.json --note F#1 --bpm 160 --quality reference --out renders/x.wav
// With --preset (or --voice) it renders the registry-driven KickVoice (macros applied, tempo and
// velocity honoured); without, the P0 skeleton kick. --quality reference (the default) renders through
// the ReferenceRenderer (P1-ENG-004, D-255): the delivered kick, playback gain applied, true-peak
// limited at --ceiling dBTP (default -0.1), the kick's own length unless --seconds pads or truncates.
// The live qualities render the voice directly. --param-schema writes the parameter schema JSON
// (IDs, keys, ranges, flags) for the preset fitter and the frozen snapshot; --param-attrs writes the
// attribute pin (scale, since, step) of the parameters up to --attrs-since (default: current schema).
// --dsp-version prints KM_DSP_VERSION of this build and exits (P1-ENG-011, docs/DSP_VERSION.md).

#include "engine/KickRenderer.h"
#include "engine/KickVoice.h"
#include "engine/Preset.h"
#include "engine/ReferenceRenderer.h"
#include "engine/RenderKey.h"
#include "engine/WavWriter.h"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

/// Parses "F#1", "Bb2", "C-1" or a MIDI number. C4 = 60.
std::optional<int> parseNote(std::string_view s) {
    if (s.empty()) return std::nullopt;
    if (std::isdigit(static_cast<unsigned char>(s[0]))) return std::atoi(std::string(s).c_str());
    static constexpr int kSemis[] = {9, 11, 0, 2, 4, 5, 7}; // A B C D E F G
    const char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    if (letter < 'A' || letter > 'G') return std::nullopt;
    int semi = kSemis[letter - 'A'];
    std::size_t i = 1;
    if (i < s.size() && (s[i] == '#' || s[i] == 's')) { ++semi; ++i; }
    else if (i < s.size() && s[i] == 'b') { --semi; ++i; }
    if (i >= s.size()) return std::nullopt;
    const int octave = std::atoi(std::string(s.substr(i)).c_str());
    return (octave + 1) * 12 + semi;
}

void usage() {
    std::fprintf(stderr,
                 "usage: render_cli [--preset file.json | --voice] --note F#1 [--bpm 150] [--velocity 127]\n"
                 "                  [--seconds 2] [--sr 48000] [--quality reference|live|livehq|eco] [--ceiling -0.1]\n"
                 "                  --out file.wav\n"
                 "       (reference: --seconds defaults to the kick's own length, --ceiling is in dBTP)\n"
                 "       render_cli --param-schema schema.json\n"
                 "       render_cli --param-attrs attrs.json [--attrs-since 1]\n"
                 "       render_cli --dsp-version\n");
}

bool writeText(const std::string& path, const std::string& text) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (f && f.write(text.data(), static_cast<std::streamsize>(text.size()))) return true;
    std::fprintf(stderr, "render_cli: cannot write %s\n", path.c_str());
    return false;
}

} // namespace

int main(int argc, char** argv) {
    std::string out, presetPath, schemaPath, attrsPath;
    int attrsSince = km::engine::kParamSchemaVersion;
    auto quality = km::dsp::RenderQuality::Reference;
    int note = 30; // F#1
    int velocity = 127;
    double seconds = 2.0;
    bool secondsGiven = false;
    double ceilingDb = km::dsp::TruePeakLimiter::kDefaultCeilingDb;
    double bpm = 150.0;
    int sr = 48000;
    bool voiceMode = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view a = argv[i];
        auto next = [&]() -> std::string_view { return i + 1 < argc ? std::string_view(argv[++i]) : std::string_view{}; };
        if (a == "--dsp-version") {
            std::printf("%lld\n", static_cast<long long>(km::engine::kDspVersion));
            return 0;
        } else if (a == "--out") out = std::string(next());
        else if (a == "--note") {
            auto n = parseNote(next());
            if (!n) { usage(); return 2; }
            note = *n;
        } else if (a == "--seconds") {
            seconds = std::atof(std::string(next()).c_str());
            secondsGiven = true;
        } else if (a == "--ceiling") {
            const std::string v(next());
            char* end = nullptr;
            ceilingDb = std::strtod(v.c_str(), &end);
            if (v.empty() || end == v.c_str() || *end != '\0') { usage(); return 2; }
        }
        else if (a == "--sr") sr = std::atoi(std::string(next()).c_str());
        else if (a == "--bpm") bpm = std::atof(std::string(next()).c_str());
        else if (a == "--velocity") velocity = std::atoi(std::string(next()).c_str());
        else if (a == "--preset") { presetPath = std::string(next()); voiceMode = true; }
        else if (a == "--voice") voiceMode = true;
        else if (a == "--param-schema") schemaPath = std::string(next());
        else if (a == "--param-attrs") attrsPath = std::string(next());
        else if (a == "--attrs-since") attrsSince = std::atoi(std::string(next()).c_str());
        else if (a == "--quality") {
            const auto q = next();
            if (q == "reference") quality = km::dsp::RenderQuality::Reference;
            else if (q == "live") quality = km::dsp::RenderQuality::Live;
            else if (q == "livehq") quality = km::dsp::RenderQuality::LiveHq;
            else if (q == "eco") quality = km::dsp::RenderQuality::Eco;
            else { usage(); return 2; }
        }
        else { usage(); return 2; }
    }

    const auto& registry = km::engine::ParamRegistry::instance();
    if (!schemaPath.empty() && !writeText(schemaPath, km::engine::schemaSnapshotJson(registry))) return 1;
    if (!attrsPath.empty() &&
        !writeText(attrsPath, km::engine::schemaAttributesJson(registry, static_cast<std::uint16_t>(attrsSince))))
        return 1;
    if ((!schemaPath.empty() || !attrsPath.empty()) && out.empty()) return 0;
    if (out.empty() || sr < 44100 || seconds <= 0.0) { usage(); return 2; }

    const bool reference = voiceMode && quality == km::dsp::RenderQuality::Reference;
    std::vector<float> buf;
    if (!reference) buf.assign(static_cast<std::size_t>(seconds * sr), 0.0f);
    if (voiceMode) {
        km::engine::Preset preset;
        if (!presetPath.empty()) {
            const auto r = km::engine::loadPresetFile(presetPath, preset);
            for (const auto& w : r.warnings) std::fprintf(stderr, "render_cli: warning: %s\n", w.c_str());
            if (!r.ok) {
                std::fprintf(stderr, "render_cli: cannot load preset: %s\n", r.error.c_str());
                return 1;
            }
        }
        km::engine::ParamValues effective;
        km::engine::applyMacros(preset.macros, preset.values, effective);
        if (reference) {
            km::engine::ReferenceRenderer renderer;
            km::engine::RenderOptions options;
            options.applyPlaybackGain = true; // the delivered kick: velocity and master gain applied
            options.ceilingDb = ceilingDb;
            if (!renderer.render(effective, km::engine::RenderRequest{note, velocity, bpm, static_cast<double>(sr)}, buf,
                                 nullptr, options)) {
                std::fprintf(stderr, "render_cli: sample rate %d is outside 44100 to 384000\n", sr);
                return 2;
            }
            // An explicit --seconds pads with zeros or truncates, as before.
            if (secondsGiven) buf.resize(static_cast<std::size_t>(seconds * sr), 0.0f);
        } else {
            auto voice = std::make_unique<km::engine::KickVoice>();
            voice->prepare(sr, 512, quality);
            voice->setParams(effective);
            voice->setTempo(bpm);
            voice->noteOn(note, velocity);
            voice->process(buf.data(), buf.size());
        }
    } else {
        km::engine::KickRenderer kick;
        kick.prepare(sr, 512);
        kick.noteOn(note);
        kick.process(buf.data(), buf.size());
    }
    if (!km::engine::writeWavFloat(out, buf, 1, sr)) {
        std::fprintf(stderr, "render_cli: cannot write %s\n", out.c_str());
        return 1;
    }
    return 0;
}
