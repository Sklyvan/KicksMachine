// P1-ENG-005: render_cli is the ReferenceRenderer (and the voice) behind a command line.
// Contract docs/contracts/P1-ENG-005.md. Closes the evaluator follow-up of PR #35: two render_cli
// mutants (playback gain off, --seconds ignored) survived because the CI smoke test only compares
// that a file exists and does not use --voice.
//
// Each case runs the real render_cli binary (KM_RENDER_CLI_PATH, built before km_tests) as a child
// process and compares the WAV data bytes with an in-process render. No shell is involved.

#include "PresetCorpus.h"
#include "ProcessRunner.h"
#include "RenderHelpers.h"
#include "WavRead.h"

#include "engine/Macros.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#ifndef KM_RENDER_CLI_PATH
#error "KM_RENDER_CLI_PATH is defined by tests/CMakeLists.txt"
#endif

using namespace km::test;
namespace fs = std::filesystem;

namespace {

const CorpusEntry& entryNamed(const char* name) {
    const CorpusEntry* e = findEntry(name);
    REQUIRE(e != nullptr);
    return *e;
}

fs::path tempFile(const std::string& stem, const char* ext = ".wav") {
    return fs::temp_directory_path() / ("km_cli_" + stem + ext);
}

struct CliRun {
    ProcessResult proc;
    WavFile wav;
    std::vector<float> x;
};

/// Runs render_cli with `args` plus `--out out` and reads the file back (when there is one).
CliRun runCli(std::vector<std::string> args, const fs::path& out) {
    std::error_code ec;
    fs::remove(out, ec);
    args.push_back("--out");
    args.push_back(out.string());
    CliRun r;
    r.proc = runProcess(fs::path(KM_RENDER_CLI_PATH), args);
    if (fs::exists(out)) {
        r.wav = readWav(out);
        if (r.wav.ok) r.x = r.wav.samples();
    }
    fs::remove(out, ec);
    return r;
}

/// The header of a kick of `length` mono float samples at 48 kHz, and the data bytes of `expected`.
void checkWav(const CliRun& r, const std::vector<float>& expected) {
    INFO("render_cli output: " << r.proc.output);
    REQUIRE(r.proc.started);
    REQUIRE(r.proc.exitCode == 0);
    INFO("wav error: " << r.wav.error);
    REQUIRE(r.wav.ok);
    CHECK(r.wav.formatTag == 3); // IEEE float
    CHECK(r.wav.channels == 1);
    CHECK(r.wav.sampleRate == 48000u);
    CHECK(r.wav.bitsPerSample == 32);
    CHECK(r.wav.dataBytes == 4u * expected.size());
    CHECK(r.wav.riffSize == 36u + r.wav.dataBytes);
    INFO("first difference at sample " << firstDifference(r.x, expected) << " of " << expected.size());
    CHECK(sameBytes(r.x, expected));
}

double rmsDbOf(const std::vector<float>& x) {
    double s = 0.0;
    for (const float v : x) s += static_cast<double>(v) * v;
    return x.empty() ? -200.0 : 10.0 * std::log10(std::max(s / static_cast<double>(x.size()), 1e-30));
}

} // namespace

TEST_CASE("render_cli writes exactly what the ReferenceRenderer delivers", "[p1-eng-005][fast][cli]") {
    const CorpusEntry& all = entryNamed("all_layers_default");
    const CorpusEntry& heavy = entryNamed("heavy_drive_chain");

    SECTION("velocity 127") {
        const auto want = renderReference(all.effective, 29, 127, 150.0, 48000.0, true);
        REQUIRE(want.ok);
        checkWav(runCli({"--preset", all.path.string(), "--note", "F1", "--velocity", "127"}, tempFile("v127")), want.x);
    }
    SECTION("velocity 64") {
        const auto want = renderReference(all.effective, 29, 64, 150.0, 48000.0, true);
        const auto loud = renderReference(all.effective, 29, 127, 150.0, 48000.0, true);
        REQUIRE(want.ok);
        CHECK(!sameBytes(want.x, loud.x)); // velocity is a real input here
        checkWav(runCli({"--preset", all.path.string(), "--note", "F1", "--velocity", "64"}, tempFile("v64")), want.x);
    }
    SECTION("master gain -12 dB: the delivered kick carries the playback gain") {
        // A temp copy of the fixture with master.gain at -12 dB.
        km::engine::Preset p = all.preset;
        const auto* spec = km::engine::ParamRegistry::instance().find("master.gain");
        REQUIRE(spec != nullptr);
        p.values.set(spec->id, -12.0f);
        const fs::path copy = tempFile("quiet_copy", ".json");
        REQUIRE(km::engine::savePresetFile(copy, p));
        km::engine::Preset back;
        REQUIRE(km::engine::loadPresetFile(copy, back).ok);
        km::engine::ParamValues eff;
        km::engine::applyMacros(back.macros, back.values, eff);

        const auto delivered = renderReference(eff, 29, 127, 150.0, 48000.0, true);
        const auto cache = renderReference(eff, 29, 127, 150.0, 48000.0, false);
        REQUIRE(delivered.ok);
        REQUIRE(cache.ok);
        const CliRun r = runCli({"--preset", copy.string(), "--note", "F1", "--velocity", "127"}, tempFile("m12"));
        std::error_code ec;
        fs::remove(copy, ec);
        checkWav(r, delivered.x);
        // Control: the product without the playback gain is at least 6 dB louder, so a CLI that left the
        // gain off (the surviving mutant of PR #35) cannot pass the byte comparison above.
        const double diff = rmsDbOf(cache.x) - rmsDbOf(r.x);
        INFO("cache product minus CLI output: " << diff << " dB RMS");
        CHECK(diff >= 6.0);
        CHECK(!sameBytes(cache.x, r.x));
    }
    SECTION("--ceiling -6 on the heavy drive chain") {
        const auto want = renderReference(heavy.effective, 29, 127, 150.0, 48000.0, true, -6.0);
        REQUIRE(want.ok);
        const CliRun r = runCli({"--preset", heavy.path.string(), "--note", "F1", "--ceiling", "-6"}, tempFile("c6"));
        checkWav(r, want.x);
        const auto defaultCeiling = renderReference(heavy.effective, 29, 127, 150.0, 48000.0, true, -0.1);
        CHECK(!sameBytes(defaultCeiling.x, r.x)); // the ceiling reaches the limiter
        CHECK(truePeakDb4x(r.x, 48000.0) <= -6.0 + 0.001);
    }
}

TEST_CASE("render_cli --seconds pads with zeros and truncates", "[p1-eng-005][fast][cli]") {
    SECTION("truncate to 0.1 s") {
        const CorpusEntry& e = entryNamed("all_layers_default");
        const auto full = renderReference(e.effective, 29, 127, 150.0, 48000.0, true);
        REQUIRE(full.x.size() > 4800);
        const CliRun r = runCli({"--preset", e.path.string(), "--note", "F1", "--seconds", "0.1"}, tempFile("s01"));
        REQUIRE(r.proc.exitCode == 0);
        REQUIRE(r.wav.ok);
        CHECK(r.x.size() == 4800);
        const std::vector<float> head(full.x.begin(), full.x.begin() + 4800);
        CHECK(sameBytes(r.x, head));
    }
    SECTION("pad a 0.5 s kick to 3 s") {
        const CorpusEntry& e = entryNamed("reverb_fdn_long"); // voice.length 0.5, no beat-held layer
        const auto full = renderReference(e.effective, 29, 127, 150.0, 48000.0, true);
        REQUIRE(full.x.size() == 24000);
        const CliRun r = runCli({"--preset", e.path.string(), "--note", "F1", "--seconds", "3"}, tempFile("s3"));
        REQUIRE(r.proc.exitCode == 0);
        REQUIRE(r.wav.ok);
        REQUIRE(r.x.size() == 144000);
        CHECK(r.wav.dataBytes == 4u * 144000u);
        const std::vector<float> head(r.x.begin(), r.x.begin() + 24000);
        CHECK(sameBytes(head, full.x));
        std::size_t nonZero = 0;
        for (std::size_t i = 24000; i < r.x.size(); ++i) {
            std::uint32_t bits = 1;
            std::memcpy(&bits, &r.x[i], 4);
            nonZero += bits != 0u ? 1u : 0u; // exactly +0.0f, not -0.0f and not a tiny value
        }
        CHECK(nonZero == 0);
    }
}

TEST_CASE("render_cli argument and exit paths", "[p1-eng-005][fast][cli]") {
    const CorpusEntry& all = entryNamed("all_layers_default");

    SECTION("the voice flag without a file renders the default parameters") {
        const km::engine::ParamValues defaults;
        const auto want = renderReference(defaults, 29, 127, 150.0, 48000.0, true);
        REQUIRE(want.ok);
        checkWav(runCli({"--voice", "--note", "F1"}, tempFile("voice")), want.x);
    }
    SECTION("a missing preset file exits 1 and writes nothing") {
        const fs::path out = tempFile("missing");
        const CliRun r = runCli({"--preset", (fs::temp_directory_path() / "km_cli_no_such_preset.json").string(), "--note", "F1"}, out);
        CHECK(r.proc.started);
        CHECK(r.proc.exitCode == 1);
        CHECK(!r.wav.ok);
        CHECK(r.x.empty());
    }
    SECTION("usage errors exit 2 and write no file") {
        const std::string preset = all.path.string();
        const std::vector<std::vector<std::string>> bad = {
            {"--preset", preset, "--note", "F1", "--frobnicate"},
            {"--preset", preset, "--note", "F1", "--ceiling", "loud"},
            {"--preset", preset, "--note", "F1", "--ceiling", ""},
            {"--preset", preset, "--note", "F1", "--sr", "8000"},
            {"--preset", preset, "--note", "H9"},
            {"--preset", preset, "--note", "F1", "--quality", "ultra"},
        };
        int i = 0;
        for (const auto& args : bad) {
            INFO("argument set " << i);
            const fs::path out = tempFile("bad" + std::to_string(i++));
            std::error_code ec;
            fs::remove(out, ec);
            std::vector<std::string> a = args;
            a.push_back("--out");
            a.push_back(out.string());
            const ProcessResult p = runProcess(fs::path(KM_RENDER_CLI_PATH), a);
            INFO("output: " << p.output);
            CHECK(p.started);
            CHECK(p.exitCode == 2);
            CHECK(!fs::exists(out));
            fs::remove(out, ec);
        }
    }
    SECTION("quality live renders the voice at Live quality") {
        // 0.5 s of the voice played in one call, as render_cli does (the buffer is --seconds long).
        auto voice = makeVoice(all.effective, RenderQuality::Live, 29, 127, 150.0, 48000.0);
        std::vector<float> want(24000, 0.0f);
        voice->process(want.data(), want.size());
        const CliRun r = runCli({"--preset", all.path.string(), "--note", "F1", "--quality", "live", "--seconds", "0.5"},
                                tempFile("live"));
        checkWav(r, want);
        // Control: it is not the reference product.
        const auto ref = renderReference(all.effective, 29, 127, 150.0, 48000.0, true);
        std::vector<float> refPadded = ref.x; // the kick is 0.4 s, --seconds 0.5 pads it
        refPadded.resize(24000, 0.0f);
        CHECK(!sameBytes(refPadded, r.x));
    }
}
