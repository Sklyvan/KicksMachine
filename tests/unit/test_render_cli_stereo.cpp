// render_cli --stereo and "stereo" in a batch list (docs/contracts/stereo-width.md, row 14): the kick with its
// width, as the plugin gives it. Without the flag a file is what it was, whatever the preset says.

#include "CliTestUtils.h"
#include "PresetCorpus.h"
#include "TestScratch.h"
#include "WavRead.h"

#include "engine/ParamRegistry.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace km::test;
using namespace km::test::cli;
namespace fs = std::filesystem;

namespace {

/// A bundled preset, and the same one made wide.
struct Presets {
    ScratchDir dir{"stereo"};
    fs::path plain = dir / "plain.json", wide = dir / "wide.json";
    Presets() {
        km::engine::Preset p;
        REQUIRE(km::engine::loadPresetFile(pluginPresetDir() / "uptempo_01.json", p).ok);
        REQUIRE(km::engine::savePresetFile(plain, p));
        const auto& reg = km::engine::ParamRegistry::instance();
        for (const auto& [key, v] : std::vector<std::pair<const char*, float>>{{"widener.enabled", 1.0f}, {"widener.width", 1.8f}, {"widener.freq", 900.0f}}) {
            INFO(key);
            REQUIRE(reg.indexOf(key).has_value());
            p.values.setAt(*reg.indexOf(key), v);
        }
        REQUIRE(km::engine::savePresetFile(wide, p));
    }
    /// One render of note 33; `more` holds further arguments.
    [[nodiscard]] fs::path render(const fs::path& preset, const std::string& name, const std::vector<std::string>& more = {}) const {
        const fs::path out = dir / name;
        std::vector<std::string> args{"--preset", preset.string(), "--note", "33", "--out", out.string()};
        args.insert(args.end(), more.begin(), more.end());
        const auto r = run(args);
        INFO(r.output);
        REQUIRE(r.exitCode == 0);
        return out;
    }
};

struct Split {
    std::vector<float> left, right;
};
Split channels(const fs::path& file) {
    const WavFile w = readWav(file);
    INFO(w.error);
    REQUIRE(w.ok);
    REQUIRE(w.channels == 2);
    const auto x = w.samples();
    REQUIRE(x.size() % 2 == 0);
    Split s;
    for (std::size_t i = 0; i < x.size(); i += 2) {
        s.left.push_back(x[i]);
        s.right.push_back(x[i + 1]);
    }
    return s;
}

std::vector<float> mono(const fs::path& file) {
    const WavFile w = readWav(file);
    REQUIRE(w.ok);
    REQUIRE(w.channels == 1);
    return w.samples();
}

} // namespace

TEST_CASE("render_cli without --stereo writes the same file for a wide preset", "[p3-dsp-019][width][cli]") {
    const Presets p;
    CHECK(readFileBytes(p.render(p.wide, "a.wav")) == readFileBytes(p.render(p.plain, "b.wav")));
}

TEST_CASE("render_cli --stereo writes left and right around the mono kick", "[p3-dsp-019][width][cli]") {
    const Presets p;
    for (const auto& more : std::vector<std::vector<std::string>>{{}, {"--sr", "96000"}, {"--seconds", "0.4"}, {"--quality", "live", "--seconds", "0.4"}}) {
        INFO((more.empty() ? std::string("reference") : more.back()));
        auto flags = more;
        flags.emplace_back("--stereo");
        const auto m = mono(p.render(p.wide, "m.wav", more));
        const auto s = channels(p.render(p.wide, "s.wav", flags));
        REQUIRE(s.left.size() >= m.size());
        if (std::find(more.begin(), more.end(), "--seconds") != more.end()) CHECK(s.left.size() == m.size()); // a given length is kept
        double error = 0.0, side = 0.0;
        for (std::size_t i = 0; i < m.size(); ++i) {
            error = std::max(error, std::abs(0.5 * (static_cast<double>(s.left[i]) + s.right[i]) - m[i]));
            side = std::max(side, std::abs(0.5 * (static_cast<double>(s.left[i]) - s.right[i])));
        }
        CHECK(error <= 1e-6);
        CHECK(side > 0.05);
    }
}

TEST_CASE("render_cli --stereo lets the side ring out after a kick that is cut", "[p3-dsp-019][width][cli]") {
    const Presets p;
    km::engine::Preset cut;
    REQUIRE(km::engine::loadPresetFile(pluginPresetDir() / "zaag_01.json", cut).ok);
    const auto& reg = km::engine::ParamRegistry::instance();
    cut.values.setAt(*reg.indexOf("widener.enabled"), 1.0f);
    cut.values.setAt(*reg.indexOf("widener.width"), 2.0f);
    cut.values.setAt(*reg.indexOf("widener.freq"), 500.0f);
    REQUIRE(km::engine::savePresetFile(p.dir / "cut.json", cut));
    const auto m = mono(p.render(p.dir / "cut.json", "m.wav"));
    const auto s = channels(p.render(p.dir / "cut.json", "s.wav", {"--stereo"}));
    REQUIRE(s.left.size() > m.size());
    CHECK(s.left.size() < m.size() + 48000);
    CHECK(std::abs(0.5f * (s.left[m.size() - 1] - s.right[m.size() - 1])) > 0.01f); // what a file of the kick's length would end with
    float largest = 0.0f;
    for (std::size_t i = m.size(); i < s.left.size(); ++i) largest = std::max(largest, std::abs(s.left[i] + s.right[i]));
    CHECK(largest == 0.0f);
    CHECK(std::abs(s.left.back()) <= 2e-5f);
}

TEST_CASE("render_cli --stereo with the width off gives the mono kick twice", "[p3-dsp-019][width][cli]") {
    const Presets p;
    const auto m = mono(p.render(p.plain, "m.wav"));
    const auto s = channels(p.render(p.plain, "s.wav", {"--stereo"}));
    CHECK(s.left == m);
    CHECK(s.right == m);
}

TEST_CASE("a batch entry with stereo equals the single run", "[p3-dsp-019][width][cli][batch]") {
    const Presets p;
    const auto wantStereo = readFileBytes(p.render(p.wide, "s.wav", {"--stereo"})), wantMono = readFileBytes(p.render(p.wide, "m.wav"));
    const auto list = [&](const std::string& defaults, const std::string& a, const std::string& b) {
        const std::string e = R"({"preset":"wide.json","note":33,"out":)";
        writeFileBytes(p.dir / "list.json", R"({"format":"kicksmachine.render_batch","version":1,"defaults":{)" + defaults + R"(},"entries":[)" + e +
                                                R"("x.wav")" + a + "}," + e + R"("y.wav")" + b + "}]}");
        return run({"--batch", (p.dir / "list.json").string()});
    };
    // One renderer serves mono and stereo entries in turn, and an entry overrides the defaults.
    REQUIRE(list("", R"(,"stereo":true)", "").exitCode == 0);
    CHECK(readFileBytes(p.dir / "x.wav") == wantStereo);
    CHECK(readFileBytes(p.dir / "y.wav") == wantMono);
    REQUIRE(list(R"("stereo":true)", R"(,"stereo":false)", "").exitCode == 0);
    CHECK(readFileBytes(p.dir / "x.wav") == wantMono);
    CHECK(readFileBytes(p.dir / "y.wav") == wantStereo);

    const auto before = listing(p.dir.path());
    for (const char* bad : {R"(,"stereo":1)", R"(,"stereo":"yes")", R"(,"stereo":null)"}) {
        INFO(bad);
        CHECK(list("", bad, "").exitCode == 2);
    }
    CHECK(listing(p.dir.path()).size() == before.size());
    CHECK(run({"--batch", (p.dir / "list.json").string(), "--stereo"}).exitCode == 2);
}
