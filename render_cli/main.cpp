// render_cli: offline renderer. P0 skeleton renders the built-in simple kick.
// Target interface (BRIEF 6.4):
//   render_cli --preset presets/zaag_01.json --note F#1 --bpm 160 --quality reference --out renders/x.wav

#include "engine/KickRenderer.h"
#include "engine/WavWriter.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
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
                 "usage: render_cli [--preset file.json] --note F#1 [--bpm 150] [--seconds 2]\n"
                 "                  [--sr 48000] [--quality reference|live] --out file.wav\n");
}

} // namespace

int main(int argc, char** argv) {
    std::string out;
    int note = 30; // F#1
    double seconds = 2.0;
    int sr = 48000;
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
        else if (a == "--preset" || a == "--bpm" || a == "--quality") (void)next(); // wired in P1/P3
        else { usage(); return 2; }
    }
    if (out.empty() || sr < 8000 || seconds <= 0.0) { usage(); return 2; }

    km::engine::KickRenderer kick;
    kick.prepare(sr, 512);
    kick.noteOn(note);
    std::vector<float> buf(static_cast<std::size_t>(seconds * sr));
    kick.process(buf.data(), buf.size());
    if (!km::engine::writeWavFloat(out, buf, 1, sr)) {
        std::fprintf(stderr, "render_cli: cannot write %s\n", out.c_str());
        return 1;
    }
    return 0;
}
