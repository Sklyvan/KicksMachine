// P1-ENG-009: render_cli renders preset + note + BPM + quality to a WAV (contract
// docs/contracts/P1-ENG-009.md, D-281 and D-282). Written before the implementation (D-226).
//
// What test_render_cli.cpp (P1-ENG-005) already covers is not repeated: bytes equal to the
// ReferenceRenderer at F1, master gain, --ceiling -6, --seconds pad and truncate, --voice, a missing
// preset, six usage errors, --quality live. This file adds what the acceptance text names and the old
// cases never ran: --bpm, the note spelled F#1, other sample rates, the 44 byte header compared byte
// for byte, strict number parsing, safe writing and the library root refusal.
//
// Each case starts the real render_cli binary as a child process. The environment of the test process
// is inherited by the child, which is how KICKLAB_LIBRARY_ROOT reaches it.

#include "CliTestUtils.h"
#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "TestScratch.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace km::test;
using namespace km::test::cli;
namespace fs = std::filesystem;

namespace {

const CorpusEntry& entryNamed(const char* name) {
    const CorpusEntry* e = findEntry(name);
    REQUIRE(e != nullptr);
    return *e;
}

struct Result {
    ProcessResult proc;
    bool exists = false;
    std::string bytes;
};

/// render_cli with `args` plus `--out out`; the file (if any) is read back and removed.
Result render(std::vector<std::string> args, const fs::path& out) {
    std::error_code ec;
    fs::remove(out, ec);
    args.push_back("--out");
    args.push_back(out.string());
    Result r;
    r.proc = run(args);
    r.exists = fs::exists(out, ec);
    if (r.exists && fs::is_regular_file(out, ec)) r.bytes = readFileBytes(out);
    fs::remove(out, ec);
    return r;
}

/// Checks exit 0, the exact bytes and that no temp file is left.
void requireFile(const Result& r, const std::vector<float>& x, std::uint32_t rate, const fs::path& out) {
    INFO("render_cli output: " << r.proc.output);
    REQUIRE(r.proc.started);
    REQUIRE(r.proc.exitCode == 0);
    REQUIRE(r.exists);
    REQUIRE(r.bytes.size() == 44 + 4 * x.size());
    // The 44 bytes, from literals.
    const std::string header = expectedHeader(static_cast<std::uint32_t>(x.size()), rate);
    CHECK(std::memcmp(r.bytes.data(), header.data(), 44) == 0);
    // The payload, byte for byte.
    const std::string want = payloadBytes(x);
    INFO("first differing payload byte: " << firstByteDifference(r.bytes.substr(44), want));
    CHECK(r.bytes.compare(44, std::string::npos, want) == 0);
    CHECK(payloadFinite(r.bytes));
    CHECK(!partExists(out));
}

Delivered reference(const CorpusEntry& e, int note, int velocity, double bpm, double sr, double ceiling = -0.1) {
    const Delivered d = renderReference(e.effective, note, velocity, bpm, sr, true, ceiling);
    REQUIRE(d.ok);
    return d;
}

} // namespace

TEST_CASE("the acceptance command line writes a mono float32 WAV with the pinned header", "[p1-eng-009][fast][cli]") {
    // render_cli --preset X --note F#1 --bpm 160 --quality reference --out Y   (F#1 is MIDI note 30)
    const CorpusEntry& e = entryNamed("all_layers_default");
    ScratchDir d("cli_wav");

    SECTION("default sample rate 48000, no --sr") {
        const auto want = reference(e, 30, 127, 160.0, 48000.0);
        const fs::path out = d / "a.wav";
        requireFile(render({"--preset", e.path.string(), "--note", "F#1", "--bpm", "160", "--quality", "reference"}, out), want.x, 48000, out);
        // Control: --bpm is a real input here (for a preset whose length follows the tempo, 160 and 150 give other bytes), so the case cannot pass on a CLI that ignores it.
        const CorpusEntry& tempoBound = entryNamed("layer_tail_sine_beats");
        CHECK(!sameBytes(reference(tempoBound, 30, 127, 160.0, 48000.0).x, reference(tempoBound, 30, 127, 150.0, 48000.0).x));
    }
    for (const int sr : {44100, 96000, 192000}) {
        SECTION("--sr " + std::to_string(sr)) {
            const auto want = reference(e, 30, 127, 160.0, static_cast<double>(sr));
            const fs::path out = d / ("a" + std::to_string(sr) + ".wav");
            requireFile(render({"--preset", e.path.string(), "--note", "F#1", "--bpm", "160", "--quality", "reference", "--sr", std::to_string(sr)}, out),
                        want.x, static_cast<std::uint32_t>(sr), out);
        }
    }
    SECTION("the header of the file is exactly 44 bytes: nothing follows 'data' but samples (no LIST, no fact, no padding)") {
        const auto want = reference(e, 30, 127, 160.0, 48000.0);
        const fs::path out = d / "h.wav";
        const Result r = render({"--preset", e.path.string(), "--note", "F#1", "--bpm", "160"}, out);
        REQUIRE(r.exists);
        REQUIRE(r.bytes.size() >= 44);
        CHECK(r.bytes.substr(36, 4) == "data");
        CHECK(r.bytes.size() == 44 + 4 * want.x.size()); // odd sizes are not padded either
    }
}

TEST_CASE("the --bpm and the spelling of the note reach the renderer", "[p1-eng-009][fast][cli]") {
    ScratchDir d("cli_bpm");

    SECTION("a preset whose length follows the tempo: 160 and 150 BPM are different kicks") {
        const CorpusEntry& e = entryNamed("layer_tail_sine_beats"); // a 2 beat hold sets the length
        const auto w160 = reference(e, 30, 127, 160.0, 48000.0);
        const auto w150 = reference(e, 30, 127, 150.0, 48000.0);
        // About 43300 and 45700 samples (the 2 beat hold is 0.75 s and 0.8 s, plus the release).
        REQUIRE(w160.x.size() < w150.x.size());
        CHECK(w150.x.size() - w160.x.size() >= 2000);
        CHECK(w160.x.size() > 30000);
        CHECK(w150.x.size() < 50000);
        const fs::path o160 = d / "b160.wav";
        const fs::path o150 = d / "b150.wav";
        requireFile(render({"--preset", e.path.string(), "--note", "F#1", "--bpm", "160", "--quality", "reference"}, o160), w160.x, 48000, o160);
        requireFile(render({"--preset", e.path.string(), "--note", "F#1", "--bpm", "150", "--quality", "reference"}, o150), w150.x, 48000, o150);
        // The default (no --bpm) is 150.
        const fs::path od = d / "bdef.wav";
        requireFile(render({"--preset", e.path.string(), "--note", "F#1"}, od), w150.x, 48000, od);
    }
    SECTION("tempo values at both ends of the range reach the renderer unclamped") {
        const CorpusEntry& e = entryNamed("layer_tail_sine_beats");
        for (const char* bpm : {"20", "999", "20.5", "123.456"}) {
            INFO("bpm " << bpm);
            const auto want = reference(e, 30, 127, std::stod(bpm), 48000.0);
            const fs::path out = d / (std::string("bpm") + bpm + ".wav");
            requireFile(render({"--preset", e.path.string(), "--note", "F#1", "--bpm", bpm}, out), want.x, 48000, out);
        }
    }
    SECTION("F#1, f#1, Fs1, fs1, Gb1, gb1 and 30 are one note") {
        const CorpusEntry& e = entryNamed("all_layers_default");
        const auto want = reference(e, 30, 127, 150.0, 48000.0);
        int k = 0;
        for (const char* spelling : {"F#1", "f#1", "Fs1", "fs1", "Gb1", "gb1", "30"}) {
            INFO("note " << spelling);
            const fs::path out = d / ("n_" + std::to_string(k++) + ".wav");
            requireFile(render({"--preset", e.path.string(), "--note", spelling}, out), want.x, 48000, out);
        }
        // Control: F1 is another note.
        const auto other = reference(e, 29, 127, 150.0, 48000.0);
        CHECK(!sameBytes(want.x, other.x));
    }
    SECTION("the ends of the range and the enharmonic spellings: C-1 is 0, G9 is 127, B#3 is 60, Bb2 is A#2 is 46") {
        const CorpusEntry& e = entryNamed("decay_short_sine");
        const std::pair<const char*, int> cases[] = {{"C-1", 0}, {"c-1", 0}, {"0", 0}, {"G9", 127}, {"127", 127},
                                                     {"B#3", 60}, {"C4", 60}, {"Bb2", 46}, {"A#2", 46}, {"A0", 21}, {"B-1", 11}};
        int i = 0;
        for (const auto& [spelling, note] : cases) {
            INFO("note " << spelling << " = " << note);
            const auto want = reference(e, note, 127, 150.0, 48000.0);
            const fs::path out = d / ("e" + std::to_string(i++) + ".wav");
            requireFile(render({"--preset", e.path.string(), "--note", spelling}, out), want.x, 48000, out);
        }
    }
}

TEST_CASE("the other qualities and the skeleton keep the file format", "[p1-eng-009][fast][cli]") {
    const CorpusEntry& e = entryNamed("all_layers_default");
    ScratchDir d("cli_q");

    struct Q {
        const char* name;
        km::dsp::RenderQuality quality;
    };
    for (const Q q : {Q{"live", km::dsp::RenderQuality::Live}, Q{"livehq", km::dsp::RenderQuality::LiveHq}, Q{"eco", km::dsp::RenderQuality::Eco}}) {
        SECTION(std::string("--quality ") + q.name) {
            // seconds * sr samples, the voice played in one call as the CLI does it.
            auto voice = makeVoice(e.effective, q.quality, 30, 127, 160.0, 44100.0);
            std::vector<float> want(static_cast<std::size_t>(0.3 * 44100), 0.0f);
            voice->process(want.data(), want.size());
            const fs::path out = d / (std::string(q.name) + ".wav");
            requireFile(render({"--preset", e.path.string(), "--note", "F#1", "--bpm", "160", "--quality", q.name, "--seconds", "0.3", "--sr", "44100"}, out),
                        want, 44100, out);
        }
    }
    SECTION("a call with no preset: the skeleton kick, same header rules, length seconds * sr") {
        const fs::path out = d / "skeleton.wav";
        const Result r = render({"--note", "F#1", "--seconds", "0.25", "--sr", "96000"}, out);
        INFO(r.proc.output);
        REQUIRE(r.proc.exitCode == 0);
        REQUIRE(r.exists);
        const std::size_t n = static_cast<std::size_t>(0.25 * 96000);
        REQUIRE(r.bytes.size() == 44 + 4 * n);
        const std::string header = expectedHeader(static_cast<std::uint32_t>(n), 96000);
        CHECK(std::memcmp(r.bytes.data(), header.data(), 44) == 0);
        CHECK(payloadFinite(r.bytes));
        bool nonZero = false;
        for (std::size_t o = 44; o + 4 <= r.bytes.size() && !nonZero; o += 4) nonZero = std::memcmp(r.bytes.data() + o, "\0\0\0\0", 4) != 0;
        CHECK(nonZero); // it is a kick, not silence
        CHECK(!partExists(out));
    }
    SECTION("--seconds is cut to whole samples the way the contract says: static_cast<size_t>(seconds * sr)") {
        const fs::path out = d / "frac.wav";
        const Result r = render({"--voice", "--note", "F#1", "--quality", "eco", "--seconds", "0.123457", "--sr", "44100"}, out);
        REQUIRE(r.proc.exitCode == 0);
        const std::size_t n = static_cast<std::size_t>(0.123457 * 44100); // 5444
        CHECK(r.bytes.size() == 44 + 4 * n);
    }
}

TEST_CASE("arguments are parsed whole and refused outside their range, never clamped", "[p1-eng-009][fast][cli]") {
    const CorpusEntry& e = entryNamed("decay_short_sine");
    ScratchDir d("cli_args");

    struct Bad {
        const char* flag;
        std::string value;
    };
    const std::vector<Bad> refused = {
        // --bpm 20 to 999, a whole number text
        {"--bpm", "abc"}, {"--bpm", ""}, {"--bpm", "nan"}, {"--bpm", "inf"}, {"--bpm", "1e999"}, {"--bpm", "19.9"},
        {"--bpm", "1000"}, {"--bpm", "-150"}, {"--bpm", "150 "}, {"--bpm", " 150"}, {"--bpm", "150x"}, {"--bpm", "1,50"}, {"--bpm", "0"},
        // --velocity 1 to 127, an integer
        {"--velocity", "0"}, {"--velocity", "128"}, {"--velocity", "64.5"}, {"--velocity", "abc"}, {"--velocity", ""}, {"--velocity", "-1"},
        // --note: letter A to G, optional #, s or b, a whole octave -1 to 9 and nothing else; or 0 to 127
        {"--note", "BB2"}, {"--note", "F#1x"}, {"--note", "F##1"}, {"--note", "F#"}, {"--note", "H1"}, {"--note", "F#-2"},
        {"--note", "G#9"}, {"--note", "128"}, {"--note", "-1"}, {"--note", "99999999999"}, {"--note", ""}, {"--note", "F 1"},
        {"--note", "F1.5"}, {"--note", "F+1"},
        // break-it (D-330): a leading zero or a sign is not the spelling of a note
        {"--note", "030"}, {"--note", "-0"}, {"--note", "+30"}, {"--note", "F#01"}, {"--note", "C-01"}, {"--note", "F#+1"},
        // --sr 44100 to 384000, an integer
        {"--sr", "44099"}, {"--sr", "384001"}, {"--sr", "48000.5"}, {"--sr", "4.8e4"}, {"--sr", "abc"}, {"--sr", ""},
        // --seconds over 0 to 600
        {"--seconds", "0"}, {"--seconds", "-1"}, {"--seconds", "nan"}, {"--seconds", "inf"}, {"--seconds", "601"}, {"--seconds", "1e-9"},
        {"--seconds", "1,5"}, {"--seconds", "abc"}, {"--seconds", ""},
        // --ceiling -12 to 0
        {"--ceiling", "nan"}, {"--ceiling", "inf"}, {"--ceiling", "-inf"}, {"--ceiling", "3"}, {"--ceiling", "-13"}, {"--ceiling", "0.1"},
        {"--ceiling", "-0.1x"},
        // --quality
        {"--quality", ""}, {"--quality", "ultra"},
        // review round 1 (D-334): whole numbers are spelled without a leading zero, as notes are
        {"--sr", "048000"}, {"--sr", "0048000"}, {"--velocity", "064"}, {"--velocity", "01"}, {"--velocity", "-0"},
        {"--attrs-since", "01"}, {"--attrs-since", "-0"},
    };
    int index = 0;
    auto expectRefused = [&](const std::vector<std::string>& args, const std::string& what) {
        INFO("argument set: " << what);
        const fs::path out = d / ("r" + std::to_string(index++) + ".wav");
        std::vector<std::string> a = args;
        a.push_back("--out");
        a.push_back(out.string());
        const ProcessResult p = run(a);
        INFO("output: " << p.output);
        CHECK(p.started);
        CHECK(p.exitCode == 2);
        CHECK(!fs::exists(out));
        CHECK(!partExists(out));
    };
    auto base = [&](const std::string& without) {
        std::vector<std::string> a = {"--preset", e.path.string()};
        if (without != "--note") {
            a.push_back("--note");
            a.push_back("F#1");
        }
        return a;
    };
    for (const auto& b : refused) {
        std::vector<std::string> a = base(b.flag);
        a.push_back(b.flag);
        a.push_back(b.value);
        expectRefused(a, std::string(b.flag) + " '" + b.value + "'");
    }
    SECTION("a flag as the last argument, with no value") {
        for (const char* flag : {"--bpm", "--velocity", "--note", "--sr", "--seconds", "--ceiling", "--quality", "--preset", "--batch"}) {
            std::vector<std::string> a = base(flag);
            // the value-less flag comes last, after --out (expectRefused appends --out, so put it by hand)
            const fs::path out = d / (std::string("t") + std::to_string(index++) + ".wav");
            a.push_back("--out");
            a.push_back(out.string());
            a.push_back(flag);
            INFO("trailing " << flag);
            const ProcessResult p = run(a);
            INFO("output: " << p.output);
            CHECK(p.exitCode == 2);
            CHECK(!fs::exists(out));
            CHECK(!partExists(out));
        }
        const ProcessResult noOut = run({"--preset", e.path.string(), "--note", "F#1", "--out"});
        CHECK(noOut.exitCode == 2);
    }
    SECTION("no --out at all is a usage error") {
        CHECK(run({"--preset", e.path.string(), "--note", "F#1"}).exitCode == 2);
    }
    SECTION("a refused value does not hide behind a later good one: the last of two copies is not silently preferred over an invalid first") {
        expectRefused({"--preset", e.path.string(), "--note", "F#1", "--bpm", "abc", "--bpm", "150"}, "--bpm abc --bpm 150");
        expectRefused({"--preset", e.path.string(), "--note", "F#1", "--bpm", "150", "--bpm", "abc"}, "--bpm 150 --bpm abc");
    }
    SECTION("an option value that looks like a flag is a value, not a flag") {
        expectRefused({"--preset", e.path.string(), "--note", "--bpm", "150"}, "--note --bpm");
    }
    SECTION("the boundaries themselves are accepted and equal the in-process render") {
        const CorpusEntry& beats = entryNamed("layer_tail_sine_beats");
        const struct {
            const char* flag;
            const char* value;
            int note, velocity;
            double bpm, sr, ceiling;
        } ok[] = {
            {"--bpm", "20", 30, 127, 20.0, 48000.0, -0.1},      {"--bpm", "999", 30, 127, 999.0, 48000.0, -0.1},
            {"--velocity", "1", 30, 1, 150.0, 48000.0, -0.1},   {"--velocity", "127", 30, 127, 150.0, 48000.0, -0.1},
            {"--sr", "44100", 30, 127, 150.0, 44100.0, -0.1},   {"--sr", "384000", 30, 127, 150.0, 384000.0, -0.1},
            {"--ceiling", "-12", 30, 127, 150.0, 48000.0, -12.0}, {"--ceiling", "0", 30, 127, 150.0, 48000.0, 0.0},
            {"--ceiling", "-0", 30, 127, 150.0, 48000.0, 0.0},
        };
        for (const auto& c : ok) {
            INFO(c.flag << " " << c.value);
            const auto want = reference(beats, c.note, c.velocity, c.bpm, c.sr, c.ceiling);
            const fs::path out = d / (std::string("ok") + std::to_string(index++) + ".wav");
            requireFile(render({"--preset", beats.path.string(), "--note", "F#1", c.flag, c.value}, out), want.x, static_cast<std::uint32_t>(c.sr), out);
        }
        // --seconds just over 0: a handful of samples, not zero and not an error.
        const fs::path out = d / "tiny.wav";
        const Result r = render({"--preset", beats.path.string(), "--note", "F#1", "--seconds", "0.0001"}, out);
        REQUIRE(r.proc.exitCode == 0);
        CHECK(r.bytes.size() == 44 + 4 * static_cast<std::size_t>(0.0001 * 48000));
    }
}

TEST_CASE("a render longer than 2^27 samples is refused before anything is allocated", "[p1-eng-009][fast][cli]") {
    // 400 s at 384 kHz is 153.6 million samples (614 MB). The limit is 2^27 samples (512 MB), so the
    // refusal has to come from the argument check, not from running out of memory after a long render.
    const CorpusEntry& e = entryNamed("decay_short_sine");
    ScratchDir d("cli_big");
    const fs::path out = d / "big.wav";
    const ProcessResult p = run({"--preset", e.path.string(), "--note", "F#1", "--seconds", "400", "--sr", "384000", "--out", out.string()});
    INFO("output: " << p.output);
    CHECK(p.exitCode == 2);
    CHECK(!fs::exists(out));
    CHECK(!partExists(out));
}

TEST_CASE("a failed run leaves the file at --out as it was, and no temp file", "[p1-eng-009][fast][cli]") {
    const CorpusEntry& e = entryNamed("all_layers_default");
    ScratchDir d("cli_fail");
    const std::string sentinel = "SENTINEL, NOT A WAV";
    const fs::path out = d / "keep.wav";

    auto checkUntouched = [&] {
        CHECK(fs::exists(out));
        CHECK(readFileBytes(out) == sentinel);
        CHECK(!partExists(out));
    };

    SECTION("a preset that does not exist: exit 1") {
        writeFileBytes(out, sentinel);
        const ProcessResult p = run({"--preset", (d / "no_such_preset.json").string(), "--note", "F#1", "--out", out.string()});
        INFO(p.output);
        CHECK(p.exitCode == 1);
        checkUntouched();
    }
    SECTION("a preset that is not JSON: exit 1") {
        writeFileBytes(d / "garbage.json", "this is not json");
        writeFileBytes(out, sentinel);
        const ProcessResult p = run({"--preset", (d / "garbage.json").string(), "--note", "F#1", "--out", out.string()});
        CHECK(p.exitCode == 1);
        checkUntouched();
    }
    SECTION("an --out in a directory that does not exist: exit 1, the directory is not created") {
        const fs::path deep = d / "no_such_dir" / "x.wav";
        const ProcessResult p = run({"--preset", e.path.string(), "--note", "F#1", "--out", deep.string()});
        INFO(p.output);
        CHECK(p.exitCode == 1);
        CHECK(!fs::exists(d / "no_such_dir"));
    }
    SECTION("an --out that is a directory: exit 1, still an empty directory, no temp file") {
        fs::create_directories(d / "outdir");
        const ProcessResult p = run({"--preset", e.path.string(), "--note", "F#1", "--out", (d / "outdir").string()});
        INFO(p.output);
        CHECK(p.exitCode == 1);
        CHECK(fs::is_directory(d / "outdir"));
        CHECK(fs::is_empty(d / "outdir"));
        CHECK(!partExists(d / "outdir"));
    }
    SECTION("--out equal to the --preset file: exit 2 and the preset is byte identical, in every spelling") {
        const fs::path copy = d / "p.json";
        fs::copy_file(e.path, copy);
        const std::string before = readFileBytes(copy);
        fs::create_directories(d / "sub");
        std::vector<std::string> spellings = {copy.string(), (d / "." / "p.json").string(), (d / "sub" / ".." / "p.json").string()};
#if defined(_WIN32)
        spellings.push_back((d / "P.JSON").string()); // NTFS is case insensitive: the same file
#endif
        for (const auto& spelling : spellings) {
            INFO("--out " << spelling);
            const ProcessResult p = run({"--preset", copy.string(), "--note", "F#1", "--out", spelling});
            INFO(p.output);
            CHECK(p.exitCode == 2);
            CHECK(readFileBytes(copy) == before);
            CHECK(!partExists(copy));
        }
        // The same with the other spelling on the --preset side.
        const ProcessResult q = run({"--preset", (d / "sub" / ".." / "p.json").string(), "--note", "F#1", "--out", copy.string()});
        CHECK(q.exitCode == 2);
        CHECK(readFileBytes(copy) == before);
    }
    SECTION("a good run then replaces the sentinel with a complete WAV, and a stale temp file does not survive") {
        writeFileBytes(out, sentinel);
        writeFileBytes(d / "keep.wav.part", "stale half written file");
        const auto want = reference(e, 30, 127, 150.0, 48000.0);
        const ProcessResult p = run({"--preset", e.path.string(), "--note", "F#1", "--out", out.string()});
        INFO(p.output);
        CHECK(p.exitCode == 0);
        REQUIRE(fs::exists(out));
        CHECK(readFileBytes(out) == expectedFile(want.x, 48000));
        CHECK(!partExists(out));
        // Only the one file is left in the directory.
        std::size_t files = 0;
        for (const auto& it : fs::directory_iterator(d.path())) files += it.is_regular_file() ? 1u : 0u;
        CHECK(files == 1);
    }
}

TEST_CASE("an --out inside the reference library root is refused", "[p1-eng-009][fast][cli]") {
    const CorpusEntry& e = entryNamed("decay_short_sine");
    ScratchDir d("cli_lib");
    const fs::path lib = d / "lib";
    fs::create_directories(lib / "deep");
    fs::create_directories(lib / "sub");
    fs::create_directories(d / "lib2");
    EnvGuard root("KICKLAB_LIBRARY_ROOT", lib.string().c_str());

    auto refusedAt = [&](const std::string& out) {
        INFO("--out " << out);
        const ProcessResult p = run({"--preset", e.path.string(), "--note", "F#1", "--out", out});
        INFO(p.output);
        CHECK(p.started);
        CHECK(p.exitCode == 2);
    };
    const auto libBefore = listing(lib);

    SECTION("inside: plain, dot, dot dot back into the root, deeper, a directory that does not exist") {
        refusedAt((lib / "x.wav").string());
        refusedAt((lib / "." / "x.wav").string());
        refusedAt((lib / "sub" / ".." / "x.wav").string());
        refusedAt((lib / "nosuchdir" / ".." / "x.wav").string()); // lexically inside, even though nosuchdir is not there
        refusedAt((lib / "deep" / "x.wav").string());
        refusedAt((lib / "not_yet" / "deeper" / "x.wav").string()); // exit 2, not 1: refused before any write
#if defined(_WIN32)
        std::string upper = (lib / "x.wav").string();
        for (auto& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        refusedAt(upper); // NTFS ignores case
#endif
        CHECK(listing(lib) == libBefore); // nothing was written into the library
        CHECK(!fs::exists(lib / "x.wav"));
    }
    SECTION("outside: a sibling whose name starts like the root, and a path that leaves the root with dot dot") {
        const auto want = reference(e, 30, 127, 150.0, 48000.0);
        const fs::path sibling = d / "lib2" / "x.wav";
        requireFile(render({"--preset", e.path.string(), "--note", "F#1"}, sibling), want.x, 48000, sibling);
        const fs::path escaped = d / "lib" / ".." / "ok.wav";
        requireFile(render({"--preset", e.path.string(), "--note", "F#1"}, escaped), want.x, 48000, escaped);
        CHECK(listing(lib) == libBefore);
    }
    SECTION("a root given with a trailing separator is the same root") {
        EnvGuard slash("KICKLAB_LIBRARY_ROOT", (lib.string() + "/").c_str());
        refusedAt((lib / "x.wav").string());
        CHECK(listing(lib) == libBefore);
    }
    SECTION("a root that does not exist yet still refuses paths under it") {
        const fs::path ghost = d / "ghost_root";
        EnvGuard g("KICKLAB_LIBRARY_ROOT", ghost.string().c_str());
        refusedAt((ghost / "x.wav").string());
        CHECK(!fs::exists(ghost));
        const auto want = reference(e, 30, 127, 150.0, 48000.0);
        const fs::path fine = d / "fine.wav";
        requireFile(render({"--preset", e.path.string(), "--note", "F#1"}, fine), want.x, 48000, fine);
    }
    SECTION("with no root set (or an empty one) nothing is refused") {
        EnvGuard none("KICKLAB_LIBRARY_ROOT", nullptr);
        const auto want = reference(e, 30, 127, 150.0, 48000.0);
        const fs::path out = lib / "allowed_when_unset.wav";
        requireFile(render({"--preset", e.path.string(), "--note", "F#1"}, out), want.x, 48000, out);
    }
}

// Review round 1 of PR #49 (D-332): the staging file <out>.part is a path the run writes, so it may
// not be the input preset either. Before the fix `--preset x.part --out x` exited 0 and the preset was
// gone (overwritten by the WAV, then renamed to x).
TEST_CASE("the staging file <out>.part of a single run may not be the input preset", "[p1-eng-009][fast][cli]") {
    const CorpusEntry& e = entryNamed("decay_short_sine");
    ScratchDir d("cli_part");
    const fs::path preset = d / "x.part";
    fs::copy_file(e.path, preset);
    const std::string before = readFileBytes(preset);
    std::vector<std::string> outs = {(d / "x").string(), (d / "sub" / ".." / "x").string()};
#if defined(_WIN32)
    outs.push_back((d / "X").string()); // NTFS ignores case: X.part is x.part
#endif
    fs::create_directories(d / "sub");
    for (const auto& out : outs) {
        INFO("--preset x.part --out " << out);
        const ProcessResult p = run({"--preset", preset.string(), "--note", "F#1", "--out", out});
        INFO(p.output);
        CHECK(p.started);
        CHECK(p.exitCode == 2);
        CHECK(readFileBytes(preset) == before);
        CHECK(!fs::exists(d / "x"));
    }
    // Control: the same preset renders to an out whose staging file is not the preset.
    const auto want = reference(e, 30, 127, 150.0, 48000.0);
    const fs::path fine = d / "y.wav";
    requireFile(render({"--preset", preset.string(), "--note", "F#1"}, fine), want.x, 48000, fine);
    CHECK(readFileBytes(preset) == before);
}

// Review round 1 of PR #49 (D-332): every file the tool writes is checked, not only --out, and every
// refusal runs before the first write of any kind. Before the fix --param-schema and --param-attrs wrote
// inside KICKLAB_LIBRARY_ROOT, and `--param-schema s.json --out <root>/x.wav` wrote s.json, then exit 2.
// The root is a scratch folder, never the real library.
TEST_CASE("the --param-schema and --param-attrs files are refused inside the library root, before any write", "[p1-eng-009][fast][cli]") {
    const CorpusEntry& e = entryNamed("decay_short_sine");
    ScratchDir d("cli_schema");
    const fs::path lib = d / "lib";
    fs::create_directories(lib / "sub");
    fs::create_directories(d / "work");
    EnvGuard root("KICKLAB_LIBRARY_ROOT", lib.string().c_str());
    const auto libBefore = listing(lib);

    SECTION("control: both flags write outside the root") {
        CHECK(run({"--param-schema", (d / "work" / "s.json").string()}).exitCode == 0);
        CHECK(run({"--param-attrs", (d / "work" / "a.json").string()}).exitCode == 0);
        CHECK(fs::file_size(d / "work" / "s.json") > 0);
        CHECK(fs::file_size(d / "work" / "a.json") > 0);
    }
    SECTION("a path inside the root: exit 2 and no file, in every spelling") {
        for (const char* flag : {"--param-schema", "--param-attrs"})
            for (const fs::path& inside : {lib / "x.json", lib / "sub" / "x.json", lib / "sub" / ".." / "x.json", lib / "new" / "x.json"}) {
                INFO(flag << " " << inside.string());
                const ProcessResult p = run({flag, inside.string()});
                INFO(p.output);
                CHECK(p.exitCode == 2);
                CHECK(listing(lib) == libBefore);
            }
    }
    const auto workBefore = listing(d / "work");
    auto refusedWhole = [&](const std::vector<std::string>& args, const std::string& what) {
        INFO(what);
        const ProcessResult p = run(args);
        INFO(p.output);
        CHECK(p.exitCode == 2);
        CHECK(listing(lib) == libBefore);
        CHECK(listing(d / "work") == workBefore); // nothing written outside either
    };
    const std::string s = (d / "work" / "s.json").string();
    const std::string a = (d / "work" / "a.json").string();
    SECTION("one refused path stops the writes of the others") {
        refusedWhole({"--param-schema", s, "--param-attrs", (lib / "a.json").string()}, "schema outside, attrs inside");
        refusedWhole({"--param-attrs", a, "--param-schema", (lib / "s.json").string()}, "attrs outside, schema inside");
        refusedWhole({"--param-schema", s, "--preset", e.path.string(), "--note", "F#1", "--out", (lib / "x.wav").string()},
                     "schema outside, --out inside the root");
        refusedWhole({"--param-schema", s, "--param-attrs", a, "--preset", e.path.string(), "--note", "F#1", "--seconds", "400", "--sr", "384000",
                      "--out", (d / "work" / "big.wav").string()},
                     "schema and attrs, then a render longer than 2^27 samples");
    }
    SECTION("the written paths may not be the input preset or each other") {
        const fs::path preset = d / "work" / "p.json";
        fs::copy_file(e.path, preset);
        const std::string presetBytes = readFileBytes(preset);
        const auto withPreset = listing(d / "work");
        const std::string out = (d / "work" / "o.wav").string();
        const std::vector<std::pair<std::vector<std::string>, std::string>> cases = {
            {{"--param-schema", preset.string(), "--preset", preset.string(), "--note", "F#1", "--out", out}, "schema is the preset"},
            {{"--param-attrs", preset.string(), "--preset", preset.string(), "--note", "F#1", "--out", out}, "attrs is the preset"},
            {{"--param-schema", preset.string(), "--preset", preset.string()}, "schema is the preset, no --out"},
            {{"--param-schema", out, "--preset", preset.string(), "--note", "F#1", "--out", out}, "schema is the out"},
            {{"--param-attrs", out + ".part", "--preset", preset.string(), "--note", "F#1", "--out", out}, "attrs is the out's staging file"},
            {{"--param-schema", s, "--param-attrs", s}, "schema and attrs are one file"},
        };
        for (const auto& [args, what] : cases) {
            INFO(what);
            const ProcessResult p = run(args);
            INFO(p.output);
            CHECK(p.exitCode == 2);
            CHECK(readFileBytes(preset) == presetBytes);
            CHECK(listing(d / "work") == withPreset);
        }
    }
}

#if defined(_WIN32)
// Review round 1 of PR #49 (D-333): a loopback share names the same folder as the local path, so the
// library refusal compares folders by identity, not by spelling. Before the fix \\localhost\C$\... and
// \\127.0.0.1\C$\... wrote inside the root. The root is a scratch folder.
TEST_CASE("a loopback share spelling of a path inside the library root is refused", "[p1-eng-009][fast][cli]") {
    const CorpusEntry& e = entryNamed("decay_short_sine");
    ScratchDir d("cli_unc");
    const fs::path lib = d / "lib";
    fs::create_directories(lib / "sub");
    EnvGuard root("KICKLAB_LIBRARY_ROOT", lib.string().c_str());
    const auto libBefore = listing(lib);
    std::error_code ec;
    for (const std::string host : {"localhost", "127.0.0.1"}) {
        const fs::path alias = loopbackShare(lib, host);
        INFO("alias " << alias.string());
        if (alias.empty() || !fs::is_directory(alias, ec)) {
            // On a CI runner this is a failure: these are the only tests of D-333, and a runner image change
            // must not turn them off without a red job (review round 2 of PR #49).
            if (onCiRunner()) FAIL("the loopback share " << alias.string() << " is not reachable on this CI runner: the D-333 case cannot run");
            WARN("the loopback share " << alias.string() << " is not reachable here (no Server service or no administrator): case not run");
            continue;
        }
        for (const fs::path& out : {alias / "x.wav", alias / "sub" / "x.wav", alias / "new" / "x.wav"}) {
            INFO("--out " << out.string());
            const ProcessResult p = run({"--preset", e.path.string(), "--note", "F#1", "--out", out.string()});
            INFO(p.output);
            CHECK(p.exitCode == 2);
        }
        for (const char* flag : {"--param-schema", "--param-attrs"}) {
            INFO(flag);
            CHECK(run({flag, (alias / "s.json").string()}).exitCode == 2);
        }
        CHECK(listing(lib) == libBefore);
        // The root itself given as the share, and the out as the local path.
        EnvGuard viaShare("KICKLAB_LIBRARY_ROOT", alias.string().c_str());
        CHECK(run({"--preset", e.path.string(), "--note", "F#1", "--out", (lib / "y.wav").string()}).exitCode == 2);
        CHECK(listing(lib) == libBefore);
        // Control: a sibling of the root through the same share is written.
        const fs::path sibling = loopbackShare(d / "ok.wav", host);
        const ProcessResult ok = run({"--preset", e.path.string(), "--note", "F#1", "--quality", "eco", "--seconds", "0.05", "--out", sibling.string()});
        INFO(ok.output);
        CHECK(ok.exitCode == 0);
        CHECK(fs::exists(d / "ok.wav"));
        fs::remove(d / "ok.wav", ec);
    }
}
#endif

// Review round 2 of PR #49 (D-335): the path checks resolved a path that does not exist by calling
// themselves once per missing folder, so a deep --out, --param-schema or --preset ended the process
// with a stack overflow (0xC00000FD on Windows at 4000 levels), and each level normalised the whole
// path again. Every such path now ends with exit 1 or 2, a message and nothing written, within
// kDeepPathSeconds. The counts are the deepest a command line can carry: on Windows the whole command
// line holds 32767 characters, on Linux one argument 128 KiB. A batch list (1 MiB) carries 100000
// levels on every platform: see test_render_cli_batch.cpp.
TEST_CASE("a very deep --out, --param-schema or --preset path ends with a message, never a crash", "[p1-eng-009][fast][cli]") {
    const CorpusEntry& e = entryNamed("decay_short_sine");
    ScratchDir d("cli_deep");
    const std::string base = d.path().string() + "/";
#if defined(_WIN32)
    const std::vector<std::size_t> counts = {15000};
#elif defined(__APPLE__)
    const std::vector<std::size_t> counts = {20000, 100000};
#else
    const std::vector<std::size_t> counts = {20000, 60000};
#endif
    const auto before = listing(d.path());
    for (const std::size_t n : counts) {
        const std::string out = base + deepPath(n, "x.wav");
        const std::vector<std::pair<std::vector<std::string>, std::string>> cases = {
            {{"--preset", e.path.string(), "--note", "F#1", "--quality", "eco", "--seconds", "0.05", "--out", out}, "--out"},
            {{"--param-schema", base + deepPath(n, "s.json")}, "--param-schema"},
            {{"--param-attrs", base + deepPath(n, "a.json")}, "--param-attrs"},
            {{"--preset", base + deepPath(n, "p.json"), "--note", "F#1", "--quality", "eco", "--seconds", "0.05", "--out", base + "o.wav"},
             "--preset"},
        };
        for (const auto& [args, what] : cases) {
            INFO(what << " with " << n << " levels");
            const auto t0 = std::chrono::steady_clock::now();
            const ProcessResult p = run(args);
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            INFO(p.output.substr(0, 300));
            REQUIRE(p.started);
            CHECK((p.exitCode == 1 || p.exitCode == 2));
            CHECK(p.output.find("render_cli: ") != std::string::npos);
            CHECK(listing(d.path()) == before);
            CHECK(seconds < kDeepPathSeconds);
        }
    }
}

// Review round 2 of PR #49 (D-333): a hard link is another name of the same file, so an out or a staging
// file that is a hard link of the preset is the preset. This is the case only the identity check (the
// file index on Windows, st_dev and st_ino elsewhere) catches: every spelling differs. Before D-333 the
// staging file was written through the link and the preset was destroyed. Hard links need no
// administrator on NTFS, APFS or ext4.
TEST_CASE("an --out or a staging file that is a hard link of the input preset is refused", "[p1-eng-009][fast][cli]") {
    const CorpusEntry& e = entryNamed("decay_short_sine");
    ScratchDir d("cli_hardlink");
    const fs::path preset = d / "p.json";
    fs::copy_file(e.path, preset);
    const std::string presetBytes = readFileBytes(preset);
    std::error_code ec;
    fs::create_hard_link(preset, d / "linked.wav", ec);
    REQUIRE_FALSE(ec);
    fs::create_hard_link(preset, d / "staged.wav.part", ec);
    REQUIRE_FALSE(ec);
    REQUIRE(fs::hard_link_count(preset) == 3);
    const auto before = listing(d.path());
    for (const char* out : {"linked.wav", "staged.wav"}) {
        INFO("--out " << out);
        const ProcessResult p = run({"--preset", preset.string(), "--note", "F#1", "--quality", "eco", "--seconds", "0.05", "--out", (d / out).string()});
        INFO(p.output);
        CHECK(p.exitCode == 2);
        CHECK((readFileBytes(preset) == presetBytes)); // no expansion: the bytes are binary
        CHECK(listing(d.path()) == before);
        CHECK(fs::hard_link_count(preset) == 3);
    }
    // Control: the same preset renders to an out that is no link of it.
    const ProcessResult ok = run({"--preset", preset.string(), "--note", "F#1", "--quality", "eco", "--seconds", "0.05", "--out", (d / "free.wav").string()});
    INFO(ok.output);
    CHECK(ok.exitCode == 0);
    CHECK(fs::exists(d / "free.wav"));
    CHECK((readFileBytes(preset) == presetBytes)); // no expansion: the bytes are binary
}
