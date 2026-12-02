// render_cli: offline renderer.
// Target interface (BRIEF 6.4):
//   render_cli --preset presets/zaag_01.json --note F#1 --bpm 160 --quality reference --out renders/x.wav
// With --preset (or --voice) it renders the registry-driven KickVoice (macros applied, tempo and
// velocity honoured); without, the P0 skeleton kick. --param-schema writes the parameter schema JSON
// (IDs, keys, ranges, flags) for the preset fitter and the frozen snapshot.

#include "engine/KickRenderer.h"
#include "engine/KickVoice.h"
#include "engine/Preset.h"
#include "engine/WavWriter.h"

#include <cctype>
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
                 "                  [--seconds 2] [--sr 48000] [--quality reference|live] --out file.wav\n"
                 "       render_cli --param-schema schema.json\n");
}

} // namespace

int main(int argc, char** argv) {
    std::string out, presetPath, schemaPath;
    int note = 30; // F#1
    int velocity = 127;
    double seconds = 2.0;
    double bpm = 150.0;
    int sr = 48000;
    bool voiceMode = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view a = argv[i];
        auto next = [&]() -> std::string_view { return i + 1 < argc ? std::string_view(argv[++i]) : std::string_view{}; };
        if (a == "--out") out = std::string(next());
        else if (a == "--note") {
            auto n = parseNote(next());
            if (!n) { usage(); return 2; }
            note = *n;
        } else if (a == "--seconds") seconds = std::atof(std::string(next()).c_str());
        else if (a == "--sr") sr = std::atoi(std::string(next()).c_str());
        else if (a == "--bpm") bpm = std::atof(std::string(next()).c_str());
        else if (a == "--velocity") velocity = std::atoi(std::string(next()).c_str());
        else if (a == "--preset") { presetPath = std::string(next()); voiceMode = true; }
        else if (a == "--voice") voiceMode = true;
        else if (a == "--param-schema") schemaPath = std::string(next());
        else if (a == "--quality") (void)next(); // wired with the live/reference renderers (P4)
        else { usage(); return 2; }
    }

    if (!schemaPath.empty()) {
        std::ofstream f(schemaPath, std::ios::binary | std::ios::trunc);
        const auto text = km::engine::schemaSnapshotJson(km::engine::ParamRegistry::instance());
        if (!f || !f.write(text.data(), static_cast<std::streamsize>(text.size()))) {
            std::fprintf(stderr, "render_cli: cannot write %s\n", schemaPath.c_str());
            return 1;
        }
        if (out.empty()) return 0;
    }
    if (out.empty() || sr < 8000 || seconds <= 0.0) { usage(); return 2; }

    std::vector<float> buf(static_cast<std::size_t>(seconds * sr));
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
        auto voice = std::make_unique<km::engine::KickVoice>();
        voice->prepare(sr, 512);
        voice->setParams(effective);
        voice->setTempo(bpm);
        voice->noteOn(note, velocity);
        voice->process(buf.data(), buf.size());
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
