// P1-ENG-009: render_cli --batch list.json (contract docs/contracts/P1-ENG-009.md section 3, D-283).
// Written before the implementation (D-226): `--batch` does not exist yet, so every case here fails,
// the invalid-list case at its first line (the valid control list must render).
//
// The rule under test: a batch is the single runs, in a loop. Each output file equals the file the
// same arguments give as a single run, in any entry order, however long the list, with one reused
// renderer. Validation comes first (exit 2, nothing written, not even for the valid entries), then the
// entries render, a runtime failure in one does not stop the others (exit 1).

#include "CliTestUtils.h"
#include "AllocCounter.h"
#include "PresetCorpus.h"
#include "TestScratch.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace km::test;
using namespace km::test::cli;
namespace fs = std::filesystem;

namespace {

const char* kFormat = "kicksmachine.render_batch";

const CorpusEntry& entryNamed(const char* name) {
    const CorpusEntry* e = findEntry(name);
    REQUIRE(e != nullptr);
    return *e;
}

/// A value as it appears in the list (JSON text) and on the command line.
struct V {
    std::string json, cli;
};
V S(const std::string& s) { return {"\"" + s + "\"", s}; }
V N(double v) {
    char b[48];
    std::snprintf(b, sizeof b, "%g", v);
    return {b, b};
}

using Keys = std::map<std::string, V>;

std::string objectJson(const Keys& k) {
    std::string s = "{";
    bool first = true;
    for (const auto& [key, v] : k) {
        s += (first ? "" : ",") + std::string("\"") + key + "\":" + v.json;
        first = false;
    }
    return s + "}";
}

/// A batch workspace: preset copies next to the list (relative paths resolve against it) and an out/ folder.
struct Work {
    ScratchDir dir{"batch"};
    Work() {
        fs::create_directories(dir / "out");
        copy("a.json", "all_layers_default");
        copy("b.json", "layer_tail_sine_beats");
        copy("c.json", "heavy_drive_chain");
        copy("t.json", "layer_tick_saw");
        copy("n.json", "layer_noise_seeded");
        copy("p.json", "layer_punch_triangle_repitch");
    }
    void copy(const std::string& as, const char* corpus) { fs::copy_file(entryNamed(corpus).path, dir / as); }
    [[nodiscard]] fs::path list() const { return dir / "list.json"; }
    void write(const std::string& text) const { writeFileBytes(list(), text); }
    void clearOut() const {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(dir / "out", ec)) fs::remove_all(e.path(), ec);
    }
};

std::string listText(const std::vector<std::string>& entries, const std::string& defaults = "{}", const std::string& extraTop = "",
                     const std::string& version = "1", const std::string& format = "") {
    std::string s = "{\"format\":\"" + (format.empty() ? std::string(kFormat) : format) + "\",\"version\":" + version;
    if (defaults != "none") s += ",\"defaults\":" + defaults;
    s += ",\"entries\":[";
    for (std::size_t i = 0; i < entries.size(); ++i) s += (i ? "," : "") + entries[i];
    s += "]";
    if (!extraTop.empty()) s += "," + extraTop;
    return s + "}";
}

std::string entryText(const std::string& preset, const V& note, const std::string& out, const Keys& more = {}) {
    Keys k = more;
    k["preset"] = S(preset);
    k["note"] = note;
    k["out"] = S(out);
    return objectJson(k);
}

/// One resolved entry: what to put in the list and the single-run arguments with the same meaning.
struct Spec {
    std::string preset;
    V note;
    std::string out;
    Keys more;
};

/// The single run argument vector of a spec (defaults then entry, then the single-run defaults).
std::vector<std::string> singleArgs(const Work& w, const Spec& s, const Keys& defaults, const fs::path& out) {
    Keys merged = defaults;
    for (const auto& [k, v] : s.more) merged[k] = v;
    static const std::map<std::string, std::string> flags = {{"bpm", "--bpm"}, {"velocity", "--velocity"}, {"quality", "--quality"},
                                                             {"sample_rate", "--sr"}, {"ceiling_db", "--ceiling"}, {"seconds", "--seconds"}};
    std::vector<std::string> a = {"--preset", (w.dir / s.preset).string(), "--note", s.note.cli};
    for (const auto& [k, v] : merged) {
        a.push_back(flags.at(k));
        a.push_back(v.cli);
    }
    a.push_back("--out");
    a.push_back(out.string());
    return a;
}

std::string listOf(const std::vector<Spec>& specs, const Keys& defaults) {
    std::vector<std::string> es;
    for (const auto& s : specs) es.push_back(entryText(s.preset, s.note, s.out, s.more));
    return listText(es, objectJson(defaults));
}

/// Runs a single render and returns the bytes of the file ("" when none).
std::string singleRun(const Work& w, const Spec& s, const Keys& defaults, const std::string& tag) {
    const fs::path out = w.dir / ("single_" + tag + ".wav");
    const ProcessResult p = run(singleArgs(w, s, defaults, out));
    INFO("single run output: " << p.output);
    REQUIRE(p.exitCode == 0);
    REQUIRE(fs::exists(out));
    std::string b = readFileBytes(out);
    std::error_code ec;
    fs::remove(out, ec);
    return b;
}

ProcessResult batch(const Work& w) { return run({"--batch", w.list().string()}); }

/// Six entries of the equals-the-single-runs case: three presets, notes spelled three ways, four
/// qualities, three rates, a defaults block that some entries use and some override.
const Keys kDefaults6 = {{"bpm", N(140)}, {"sample_rate", N(44100)}, {"velocity", N(100)}};
std::vector<Spec> specs6() {
    return {
        {"a.json", S("F#1"), "out/o1.wav", {{"bpm", N(160)}, {"quality", S("reference")}, {"sample_rate", N(48000)}}},
        {"b.json", N(41), "out/o2.wav", {{"quality", S("live")}, {"seconds", N(0.25)}}},
        {"c.json", S("C2"), "out/o3.wav", {{"quality", S("livehq")}, {"sample_rate", N(96000)}, {"seconds", N(0.2)}, {"velocity", N(90)}}},
        {"a.json", S("G1"), "out/o4.wav", {{"quality", S("eco")}, {"seconds", N(0.2)}, {"ceiling_db", N(-3)}}},
        {"b.json", S("A1"), "out/o5.wav", {{"quality", S("reference")}, {"sample_rate", N(96000)}, {"ceiling_db", N(-6)}, {"velocity", N(64)}}},
        {"c.json", S("F#1"), "out/o6.wav", {}}, // everything from the defaults block and the single-run defaults
    };
}

} // namespace

TEST_CASE("a batch writes exactly the files the single runs write", "[p1-eng-009][fast][cli][batch]") {
    Work w;
    const auto specs = specs6();
    w.write(listOf(specs, kDefaults6));
    // cwd is the test's, not the list's: relative paths in the list resolve against the list's directory.
    const ProcessResult p = batch(w);
    INFO("batch output: " << p.output);
    REQUIRE(p.started);
    CHECK(p.exitCode == 0);
    CHECK(lastLine(p.output) == "render_cli: batch rendered 6 of 6");
    for (std::size_t i = 0; i < specs.size(); ++i) {
        INFO("entry " << i << " -> " << specs[i].out);
        const fs::path out = w.dir / specs[i].out;
        REQUIRE(fs::exists(out));
        const std::string got = readFileBytes(out);
        const std::string want = singleRun(w, specs[i], kDefaults6, std::to_string(i));
        INFO("first differing byte: " << firstByteDifference(got, want));
        CHECK(got == want);
        CHECK(got.size() >= 44);
        CHECK(payloadFinite(got));
        CHECK(!partExists(out));
    }
    // Two entries at different rates really differ in header (the case cannot pass on one fixed rate).
    CHECK(readFileBytes(w.dir / "out/o3.wav").substr(24, 4) != readFileBytes(w.dir / "out/o1.wav").substr(24, 4));
    // Nothing else appeared next to the list.
    std::size_t outFiles = 0;
    for (const auto& e : fs::directory_iterator(w.dir / "out")) outFiles += e.is_regular_file() ? 1u : 0u;
    CHECK(outFiles == 6);
}

TEST_CASE("batch output does not depend on the order of the entries or on a previous entry", "[p1-eng-009][fast][cli][batch]") {
    Work w;
    const auto specs = specs6();
    w.write(listOf(specs, kDefaults6));
    REQUIRE(batch(w).exitCode == 0);
    std::vector<std::string> first;
    for (const auto& s : specs) first.push_back(readFileBytes(w.dir / s.out));

    SECTION("the list reversed") {
        w.clearOut();
        auto reversed = specs;
        std::reverse(reversed.begin(), reversed.end());
        w.write(listOf(reversed, kDefaults6));
        const ProcessResult p = batch(w);
        INFO(p.output);
        REQUIRE(p.exitCode == 0);
        for (std::size_t i = 0; i < specs.size(); ++i) {
            INFO("entry " << i);
            CHECK(readFileBytes(w.dir / specs[i].out) == first[i]);
        }
    }
    SECTION("a fixed shuffle, and the same entry twice with another entry between") {
        w.clearOut();
        std::vector<Spec> mixed = {specs[3], specs[0], specs[5], specs[1], specs[4], specs[2]};
        // A second copy of entry 0 under another name, after a different quality and rate ran.
        Spec again = specs[0];
        again.out = "out/again.wav";
        mixed.push_back(again);
        w.write(listOf(mixed, kDefaults6));
        REQUIRE(batch(w).exitCode == 0);
        for (std::size_t i = 0; i < specs.size(); ++i) {
            INFO("entry " << i);
            CHECK(readFileBytes(w.dir / specs[i].out) == first[i]);
        }
        CHECK(readFileBytes(w.dir / "out/again.wav") == first[0]);
    }
}

TEST_CASE("a long batch does not leak state from one entry to the next", "[p1-eng-009][fast][cli][batch]") {
    // 3 presets x 20 entries, interleaved, each preset at its own sample rate: 60 renders with one
    // reused renderer. The 20 files of a preset must be identical to each other and to the single run.
    Work w;
    const struct {
        const char* preset;
        int sr;
        const char* note;
    } groups[3] = {{"t.json", 44100, "F#1"}, {"n.json", 48000, "G1"}, {"p.json", 96000, "F1"}};
    std::vector<Spec> specs;
    for (int i = 0; i < 20; ++i)
        for (int g = 0; g < 3; ++g)
            specs.push_back({groups[g].preset, S(groups[g].note), "out/m_" + std::to_string(g) + "_" + std::to_string(i) + ".wav",
                             {{"quality", S("reference")}, {"sample_rate", N(groups[g].sr)}, {"bpm", N(150)}}});
    w.write(listOf(specs, {}));
    const ProcessResult p = batch(w);
    INFO("batch output: " << p.output);
    REQUIRE(p.exitCode == 0);
    CHECK(lastLine(p.output) == "render_cli: batch rendered 60 of 60");
    for (int g = 0; g < 3; ++g) {
        INFO("preset " << groups[g].preset);
        const Spec s = specs[static_cast<std::size_t>(g)];
        const std::string want = singleRun(w, s, {}, "g" + std::to_string(g));
        for (int i = 0; i < 20; ++i) {
            const std::string got = readFileBytes(w.dir / ("out/m_" + std::to_string(g) + "_" + std::to_string(i) + ".wav"));
            INFO("entry " << i << ", first differing byte " << firstByteDifference(got, want));
            CHECK(got == want);
        }
    }
}

TEST_CASE("a runtime failure in one entry does not stop the others", "[p1-eng-009][fast][cli][batch]") {
    Work w;
    const std::string sentinel = "SENTINEL, NOT A WAV";
    writeFileBytes(w.dir / "out/f1.wav", sentinel);

    SECTION("a missing preset (entry 1) and an out in a missing directory (entry 3)") {
        const std::vector<Spec> specs = {
            {"a.json", S("F#1"), "out/g0.wav", {{"quality", S("eco")}, {"seconds", N(0.2)}}},
            {"no_such_preset.json", S("F#1"), "out/f1.wav", {}},
            {"b.json", S("F#1"), "out/g2.wav", {{"quality", S("reference")}}},
            {"c.json", S("F#1"), "no_such_dir/f3.wav", {}},
            {"a.json", S("G1"), "out/g4.wav", {{"quality", S("live")}, {"seconds", N(0.2)}}},
        };
        w.write(listOf(specs, {}));
        const ProcessResult p = batch(w);
        INFO("batch output: " << p.output);
        REQUIRE(p.started);
        CHECK(p.exitCode == 1);
        CHECK(lastLine(p.output) == "render_cli: batch rendered 3 of 5");
        CHECK(p.output.find("entries[1]") != std::string::npos);
        CHECK(p.output.find("entries[3]") != std::string::npos);
        for (const char* ok : {"entries[0]", "entries[2]", "entries[4]"}) {
            INFO(ok);
            CHECK(p.output.find(ok) == std::string::npos); // only the failed entries are named
        }
        for (const std::size_t i : {std::size_t{0}, std::size_t{2}, std::size_t{4}}) {
            INFO("entry " << i);
            const fs::path out = w.dir / specs[i].out;
            REQUIRE(fs::exists(out));
            CHECK(readFileBytes(out) == singleRun(w, specs[i], {}, std::to_string(i)));
        }
        CHECK(readFileBytes(w.dir / "out/f1.wav") == sentinel); // a failed entry leaves its out alone
        CHECK(!fs::exists(w.dir / "no_such_dir"));
        CHECK(!partExists(w.dir / "out/f1.wav"));
    }
    SECTION("an unparsable preset and an out that is a directory") {
        writeFileBytes(w.dir / "garbage.json", "not json");
        fs::create_directories(w.dir / "out/adir");
        const std::vector<Spec> specs = {
            {"garbage.json", S("F#1"), "out/h0.wav", {}},
            {"a.json", S("F#1"), "out/adir", {}},
            {"a.json", S("F#1"), "out/h2.wav", {{"quality", S("eco")}, {"seconds", N(0.2)}}},
        };
        w.write(listOf(specs, {}));
        const ProcessResult p = batch(w);
        INFO("batch output: " << p.output);
        CHECK(p.exitCode == 1);
        CHECK(lastLine(p.output) == "render_cli: batch rendered 1 of 3");
        CHECK(p.output.find("entries[0]") != std::string::npos);
        CHECK(p.output.find("entries[1]") != std::string::npos);
        CHECK(!fs::exists(w.dir / "out/h0.wav"));
        CHECK(fs::is_directory(w.dir / "out/adir"));
        CHECK(fs::is_empty(w.dir / "out/adir"));
        CHECK(readFileBytes(w.dir / "out/h2.wav") == singleRun(w, specs[2], {}, "h2"));
    }
    SECTION("every entry fails: exit 1 and rendered 0 of N") {
        const std::vector<Spec> specs = {{"nope1.json", S("F#1"), "out/z0.wav", {}}, {"nope2.json", S("F#1"), "out/z1.wav", {}}};
        w.write(listOf(specs, {}));
        const ProcessResult p = batch(w);
        CHECK(p.exitCode == 1);
        CHECK(lastLine(p.output) == "render_cli: batch rendered 0 of 2");
    }
}

TEST_CASE("an invalid list is refused whole: exit 2 and nothing is written, even for the valid entries", "[p1-eng-009][fast][cli][batch]") {
    Work w;
    const std::string e1 = entryText("a.json", S("F#1"), "out/v1.wav", {{"quality", S("eco")}, {"seconds", N(0.1)}, {"sample_rate", N(44100)}});
    const std::string e2 = entryText("b.json", S("G1"), "out/v2.wav", {{"quality", S("eco")}, {"seconds", N(0.1)}, {"sample_rate", N(44100)}});
    const std::string good = listText({e1, e2});

    // Control: the unmodified list renders. Without this an unknown option would "pass" every refusal below.
    w.write(good);
    {
        const ProcessResult p = batch(w);
        INFO("control output: " << p.output);
        REQUIRE(p.exitCode == 0);
        REQUIRE(lastLine(p.output) == "render_cli: batch rendered 2 of 2");
        REQUIRE(fs::exists(w.dir / "out/v1.wav"));
        REQUIRE(fs::exists(w.dir / "out/v2.wav"));
        w.clearOut();
    }

    struct Bad {
        std::string what;
        std::string text;
    };
    auto withEntry = [&](const std::string& third) { return listText({e1, e2, third}); };
    auto entryWith = [&](const Keys& more) { return entryText("a.json", S("F#1"), "out/v3.wav", more); };
    std::vector<Bad> bad = {
        {"not JSON", "render the batch please"},
        {"empty file", ""},
        {"BOM before the JSON", std::string("\xEF\xBB\xBF") + good},
        {"trailing comma", good.substr(0, good.size() - 2) + ",]}"},
        {"text after the value", good + " x"},
        {"a comment", "/* c */" + good},
        {"top level array", "[" + e1 + "]"},
        {"duplicate top level key", listText({e1, e2}, "{}", "\"version\":1")},
        {"duplicate key in an entry", listText({e1, "{\"preset\":\"a.json\",\"note\":\"F#1\",\"note\":\"G1\",\"out\":\"out/v3.wav\"}"})},
        {"wrong format", listText({e1, e2}, "{}", "", "1", "kicksmachine.preset")},
        {"version 2", listText({e1, e2}, "{}", "", "2")},
        {"version 0", listText({e1, e2}, "{}", "", "0")},
        {"version as a string", listText({e1, e2}, "{}", "", "\"1\"")},
        {"empty entries", listText({})},
        {"entries not an array", "{\"format\":\"" + std::string(kFormat) + "\",\"version\":1,\"entries\":{}}"},
        {"entries missing", "{\"format\":\"" + std::string(kFormat) + "\",\"version\":1}"},
        {"defaults not an object", listText({e1, e2}, "[]")},
        {"an entry that is a number", listText({e1, "7", e2})},
        {"an entry that is a string", listText({e1, "\"a.json\"", e2})},
        {"an entry that is an array", listText({e1, "[]", e2})},
        {"an entry that is null", listText({e1, "null"})},
        {"unknown key in an entry (qualty)", withEntry(entryWith({{"qualty", S("live")}}))},
        {"unknown key in defaults", listText({e1, e2}, "{\"bmp\":150}")},
        {"unknown key at top level", listText({e1, e2}, "{}", "\"extra\":1")},
        {"missing preset", withEntry("{\"note\":\"F#1\",\"out\":\"out/v3.wav\"}")},
        {"missing note", withEntry("{\"preset\":\"a.json\",\"out\":\"out/v3.wav\"}")},
        {"missing out", withEntry("{\"preset\":\"a.json\",\"note\":\"F#1\"}")},
        {"bpm 1000", withEntry(entryWith({{"bpm", N(1000)}}))},
        {"bpm 19", withEntry(entryWith({{"bpm", N(19)}}))},
        {"bpm null", withEntry(entryWith({{"bpm", {"null", ""}}}))},
        {"bpm true", withEntry(entryWith({{"bpm", {"true", ""}}}))},
        {"velocity 0", withEntry(entryWith({{"velocity", N(0)}}))},
        {"velocity 64.5", withEntry(entryWith({{"velocity", N(64.5)}}))},
        {"sample_rate 44099", withEntry(entryWith({{"sample_rate", N(44099)}}))},
        {"sample_rate 384001", withEntry(entryWith({{"sample_rate", N(384001)}}))},
        {"seconds 0", withEntry(entryWith({{"seconds", N(0)}}))},
        {"seconds 601", withEntry(entryWith({{"seconds", N(601)}}))},
        {"ceiling_db 3", withEntry(entryWith({{"ceiling_db", N(3)}}))},
        {"ceiling_db -13", withEntry(entryWith({{"ceiling_db", N(-13)}}))},
        {"quality ultra", withEntry(entryWith({{"quality", S("ultra")}}))},
        {"quality in defaults ultra", listText({e1, e2}, "{\"quality\":\"ultra\"}")},
        {"bpm in defaults 1000", listText({e1, e2}, "{\"bpm\":1000}")},
        {"note H9", withEntry(entryText("a.json", S("H9"), "out/v3.wav"))},
        {"note BB2", withEntry(entryText("a.json", S("BB2"), "out/v3.wav"))},
        {"note 128", withEntry(entryText("a.json", N(128), "out/v3.wav"))},
        {"note -1", withEntry(entryText("a.json", N(-1), "out/v3.wav"))},
        {"note 41.5", withEntry(entryText("a.json", N(41.5), "out/v3.wav"))},
        {"note empty", withEntry(entryText("a.json", S(""), "out/v3.wav"))},
        {"preset empty", withEntry(entryText("", S("F#1"), "out/v3.wav"))},
        {"out empty", withEntry(entryText("a.json", S("F#1"), ""))},
        {"duplicate out", withEntry(entryText("a.json", S("F#1"), "out/v1.wav"))},
        {"duplicate out spelled ./", withEntry(entryText("a.json", S("F#1"), "./out/v1.wav"))},
        {"duplicate out spelled with ..", withEntry(entryText("a.json", S("F#1"), "out/../out/v1.wav"))},
        {"out equal to a listed preset", withEntry(entryText("a.json", S("F#1"), "a.json"))},
        {"out equal to a listed preset, spelled ./", withEntry(entryText("a.json", S("F#1"), "./b.json"))},
        {"out equal to the list itself", withEntry(entryText("a.json", S("F#1"), "list.json"))},
        {"out equal to the list, spelled out/../", withEntry(entryText("a.json", S("F#1"), "out/../list.json"))},
    };
#if defined(_WIN32)
    bad.push_back({"duplicate out differing only in case (NTFS)", withEntry(entryText("a.json", S("F#1"), "OUT/V1.WAV"))});
    bad.push_back({"out equal to a listed preset in another case (NTFS)", withEntry(entryText("a.json", S("F#1"), "A.JSON"))});
#endif
    {
        // Over 1 MiB: a valid list followed by whitespace.
        bad.push_back({"a list over 1 MiB", good + std::string((1u << 20) + 1, ' ')});
        // 10001 entries, every one valid and with its own out: only the count is wrong.
        std::vector<std::string> many;
        for (int i = 0; i < 10001; ++i) many.push_back("{\"preset\":\"a.json\",\"note\":\"F#1\",\"out\":\"out/e" + std::to_string(i) + ".wav\"}");
        bad.push_back({"10001 entries", listText(many)});
    }

    const auto before = listing(w.dir.path());
    for (const auto& b : bad) {
        INFO("invalid list: " << b.what);
        w.write(b.text);
        const auto beforeThis = listing(w.dir.path());
        const ProcessResult p = batch(w);
        INFO("output: " << p.output.substr(0, 600));
        CHECK(p.started);
        CHECK(p.exitCode == 2);
        CHECK(listing(w.dir.path()) == beforeThis); // not even the valid entries were rendered
        CHECK(!fs::exists(w.dir / "out/v1.wav"));
        CHECK(!fs::exists(w.dir / "out/v2.wav"));
    }
    (void)before;
}

TEST_CASE("a batch out inside the library root is refused with the whole list", "[p1-eng-009][fast][cli][batch]") {
    Work w;
    const fs::path lib = w.dir / "lib";
    fs::create_directories(lib / "sub");
    EnvGuard root("KICKLAB_LIBRARY_ROOT", lib.string().c_str());
    auto quick = [](const std::string& out) {
        return entryText("a.json", S("F#1"), out, {{"quality", S("eco")}, {"seconds", N(0.1)}, {"sample_rate", N(44100)}});
    };
    // Control: an entry outside the root renders (entry 0), alone.
    w.write(listText({quick("out/ok0.wav"), quick("lib/../out/ok1.wav")}));
    {
        const ProcessResult p = batch(w);
        INFO(p.output);
        REQUIRE(p.exitCode == 0);
        REQUIRE(fs::exists(w.dir / "out/ok0.wav"));
        REQUIRE(fs::exists(w.dir / "out/ok1.wav"));
        w.clearOut();
    }
    for (const char* inside : {"lib/x.wav", "lib/./x.wav", "lib/sub/../x.wav", "lib/sub/y.wav", "lib/nosuch/../x.wav"}) {
        INFO("out " << inside);
        w.write(listText({quick("out/first.wav"), quick(inside)}));
        const auto before = listing(w.dir.path());
        const ProcessResult p = batch(w);
        INFO(p.output);
        CHECK(p.exitCode == 2);
        CHECK(listing(w.dir.path()) == before); // the valid first entry was not rendered either
    }
}

TEST_CASE("a batch of all 19 fixtures renders within the budget", "[p1-eng-009][perf]") {
    // Min of 3 under 4 s wall, report-only where the allocation counter is compiled out (as P1-ENG-004).
    ScratchDir d("batch_perf");
    fs::create_directories(d / "out");
    std::vector<std::string> es;
    std::size_t n = 0;
    for (const auto& e : corpus()) {
        if (!e.fixture) continue;
        es.push_back("{\"preset\":\"" + e.path.generic_string() + "\",\"note\":\"F1\",\"out\":\"out/" + e.name + ".wav\"}");
        ++n;
    }
    REQUIRE(n == kExpectedFixtureCount);
    writeFileBytes(d / "list.json", listText(es, "{\"sample_rate\":48000}"));
    double best = 1e9;
    for (int rep = 0; rep < 3; ++rep) {
        const auto t0 = std::chrono::steady_clock::now();
        const ProcessResult p = run({"--batch", (d / "list.json").string()});
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        INFO(p.output);
        REQUIRE(p.exitCode == 0);
        CHECK(lastLine(p.output) == "render_cli: batch rendered 19 of 19");
        best = std::min(best, s);
    }
    INFO("best of 3: " << best << " s");
    if (km::test::allocCounterActive()) CHECK(best < 4.0);
    else WARN("timing gate is report-only in this build: " << best << " s");
}

TEST_CASE("batch paths are checked as the OS will open them", "[p1-eng-009][fast][cli][batch]") {
    // Break-it pass (D-330). The list is UTF-8, so a non-ASCII out lands under that exact name. A control
    // character (a NUL cuts the name the OS sees) is refused. On Windows a trailing dot or space is dropped
    // by the OS, so "d.wav" and "d.wav." are the same file and count as a duplicate out.
    Work w;
    auto quick = [](const std::string& out) {
        return entryText("a.json", S("F#1"), out, {{"quality", S("eco")}, {"seconds", N(0.1)}, {"sample_rate", N(44100)}});
    };
    {
        w.write(listText({quick("out/\\u00e9t\\u00e9.wav")}));
        const ProcessResult p = batch(w);
        INFO(p.output);
        REQUIRE(p.exitCode == 0);
        CHECK(fs::exists(w.dir.path() / fs::path(u8"out/\u00e9t\u00e9.wav")));
        w.clearOut();
    }
    std::vector<std::pair<std::string, std::string>> bad = {
        {"NUL in out", listText({quick("out/a\\u0000b.wav")})},
        {"tab in out", listText({quick("out/a\\tb.wav")})},
        {"NUL in preset", listText({entryText("a.json\\u0000x", S("F#1"), "out/p.wav")})},
    };
#if defined(_WIN32)
    bad.push_back({"trailing dot", listText({quick("out/d.wav"), quick("out/d.wav.")})});
    bad.push_back({"trailing space", listText({quick("out/d.wav"), quick("out/D.WAV ")})});
    bad.push_back({"out is the preset with a trailing dot", listText({quick("a.json.")})});
#endif
    for (const auto& [what, text] : bad) {
        INFO(what);
        w.write(text);
        const auto before = listing(w.dir.path());
        const ProcessResult p = batch(w);
        INFO(p.output);
        CHECK(p.exitCode == 2);
        CHECK(listing(w.dir.path()) == before);
    }
}

// Review round 1 of PR #49 (D-332): each entry writes <out>.part and then <out>, so both are paths the
// batch writes. Before the fix [a.wav.part, a.wav] exited 0 with "rendered 2 of 2" and one file (the
// second entry staged into the first one's output and renamed it away), and a preset k.part with an
// out k was destroyed before a later entry could read it.
TEST_CASE("the staging file <out>.part counts as a path the batch writes", "[p1-eng-009][fast][cli][batch]") {
    Work w;
    fs::copy_file(w.dir / "a.json", w.dir / "k.part");
    const std::string presetBytes = readFileBytes(w.dir / "k.part");
    auto quick = [](const std::string& preset, const std::string& out) {
        return entryText(preset, S("F#1"), out, {{"quality", S("eco")}, {"seconds", N(0.05)}, {"sample_rate", N(44100)}});
    };
    // Control: two outs whose staging files collide with nothing render.
    w.write(listText({quick("a.json", "out/a.wav"), quick("k.part", "out/b.wav")}));
    {
        const ProcessResult p = batch(w);
        INFO(p.output);
        REQUIRE(p.exitCode == 0);
        REQUIRE(lastLine(p.output) == "render_cli: batch rendered 2 of 2");
        w.clearOut();
    }
    std::vector<std::pair<std::string, std::string>> bad = {
        {"an out that is the staging file of a later out", listText({quick("a.json", "out/a.wav.part"), quick("a.json", "out/a.wav")})},
        {"an out that is the staging file of an earlier out", listText({quick("a.json", "out/a.wav"), quick("a.json", "out/a.wav.part")})},
        {"the staging file of an out is a listed preset", listText({quick("k.part", "k"), quick("k.part", "out/z.wav")})},
        {"the staging file of an out is a preset of another entry", listText({quick("a.json", "k"), quick("k.part", "out/z.wav")})},
        {"the staging file of an out, spelled with dot dot, is a listed preset", listText({quick("k.part", "out/../k")})},
    };
#if defined(_WIN32)
    bad.push_back({"staging collision in another case (NTFS)", listText({quick("a.json", "OUT/A.WAV.PART"), quick("a.json", "out/a.wav")})});
    bad.push_back({"staging file of an out is a preset in another case (NTFS)", listText({quick("k.part", "K")})});
#endif
    for (const auto& [what, text] : bad) {
        INFO(what);
        w.write(text);
        const auto before = listing(w.dir.path());
        const ProcessResult p = batch(w);
        INFO(p.output);
        CHECK(p.exitCode == 2);
        CHECK(listing(w.dir.path()) == before);
        CHECK(readFileBytes(w.dir / "k.part") == presetBytes);
        CHECK(!fs::exists(w.dir / "k"));
    }
    SECTION("the staging file of an out is the list itself") {
        const fs::path list = w.dir / "l.part";
        writeFileBytes(list, listText({quick("a.json", "l")}));
        const std::string listBytes = readFileBytes(list);
        const auto before = listing(w.dir.path());
        const ProcessResult p = run({"--batch", list.string()});
        INFO(p.output);
        CHECK(p.exitCode == 2);
        CHECK(listing(w.dir.path()) == before);
        CHECK(readFileBytes(list) == listBytes);
    }
}

// Review round 1 of PR #49 (D-334): --batch takes no other argument, --attrs-since included.
TEST_CASE("a --batch run with any other argument is refused before anything is written", "[p1-eng-009][fast][cli][batch]") {
    Work w;
    w.write(listText({entryText("a.json", S("F#1"), "out/q.wav", {{"quality", S("eco")}, {"seconds", N(0.05)}})}));
    const auto before = listing(w.dir.path());
    const std::vector<std::vector<std::string>> extras = {
        {"--attrs-since", "1"}, {"--param-schema", (w.dir / "s.json").string()}, {"--param-attrs", (w.dir / "a2.json").string()},
        {"--out", (w.dir / "o.wav").string()}, {"--bpm", "150"}, {"--voice"},
    };
    for (const auto& extra : extras) {
        std::vector<std::string> args = {"--batch", w.list().string()};
        args.insert(args.end(), extra.begin(), extra.end());
        INFO("--batch list " << extra.front());
        const ProcessResult p = run(args);
        INFO(p.output);
        CHECK(p.exitCode == 2);
        CHECK(listing(w.dir.path()) == before);
    }
    // Control: the list alone renders.
    CHECK(batch(w).exitCode == 0);
}

#if defined(_WIN32)
// Review round 1 of PR #49 (D-333): a loopback share names the same file as the local path. Before the
// fix an out given both ways was "rendered 2 of 2" with one file, and an out inside the root through the
// share was written there. The root is a scratch folder.
TEST_CASE("a batch compares paths by the folder they name, loopback shares included", "[p1-eng-009][fast][cli][batch]") {
    Work w;
    const fs::path lib = w.dir / "lib";
    fs::create_directories(lib);
    EnvGuard root("KICKLAB_LIBRARY_ROOT", lib.string().c_str());
    auto quick = [](const std::string& preset, const fs::path& out) {
        return "{\"preset\":" + jsonString(preset) + ",\"note\":\"F#1\",\"out\":" + jsonString(out.string()) +
               ",\"quality\":\"eco\",\"seconds\":0.05}";
    };
    std::error_code ec;
    for (const std::string host : {"localhost", "127.0.0.1"}) {
        const fs::path dirAlias = loopbackShare(w.dir.path(), host);
        INFO("alias " << dirAlias.string());
        if (dirAlias.empty() || !fs::is_directory(dirAlias, ec)) {
            // On a CI runner this is a failure: these are the only tests of D-333, and a runner image change
            // must not turn them off without a red job (review round 2 of PR #49).
            if (onCiRunner()) FAIL("the loopback share " << dirAlias.string() << " is not reachable on this CI runner: the D-333 case cannot run");
            WARN("the loopback share " << dirAlias.string() << " is not reachable here (no Server service or no administrator): case not run");
            continue;
        }
        // Control: through the share, two different outs render.
        w.write(listText({quick("a.json", w.dir / "out" / "a.wav"), quick("a.json", dirAlias / "out" / "b.wav")}));
        {
            const ProcessResult p = batch(w);
            INFO(p.output);
            REQUIRE(p.exitCode == 0);
            CHECK(fs::exists(w.dir / "out" / "b.wav"));
            w.clearOut();
        }
        const std::vector<std::pair<std::string, std::string>> bad = {
            {"the same out, local and through the share", listText({quick("a.json", w.dir / "out" / "a.wav"), quick("a.json", dirAlias / "out" / "a.wav")})},
            {"an out through the share that is a listed preset", listText({quick("a.json", dirAlias / "a.json")})},
            {"an out through the share that is the preset of another entry", listText({quick("a.json", dirAlias / "b.json"), quick("b.json", w.dir / "out" / "c.wav")})},
            {"an out through the share whose staging file is the local out", listText({quick("a.json", w.dir / "out" / "a.wav.part"), quick("a.json", dirAlias / "out" / "a.wav")})},
            {"an out inside the root through the share", listText({quick("a.json", w.dir / "out" / "ok.wav"), quick("a.json", dirAlias / "lib" / "x.wav")})},
            {"an out in a new folder inside the root through the share", listText({quick("a.json", dirAlias / "lib" / "new" / "x.wav")})},
            {"the list through the share", listText({quick("a.json", dirAlias / "list.json")})},
        };
        for (const auto& [what, text] : bad) {
            INFO(what);
            w.write(text);
            const auto before = listing(w.dir.path());
            const ProcessResult p = batch(w);
            INFO(p.output);
            CHECK(p.exitCode == 2);
            CHECK(listing(w.dir.path()) == before);
        }
    }
}
#endif

// Review round 2 of PR #49 (D-335): a deep out or preset in a list ended the process with a stack
// overflow (0xC00000FD on Windows at 4000 levels) during validation, and each level normalised the whole
// path again. A list of up to 1 MiB must end with exit 0, 1 or 2: these end with exit 1 or 2, a message
// and nothing written, within kDeepPathSeconds. 15000 levels on Windows stay under the 32767 character
// limit of a path, so they reach the folder walk; 20000 and 100000 levels are over every system's limit.
TEST_CASE("a batch with a very deep out or preset path ends with a message, never a crash", "[p1-eng-009][fast][cli][batch]") {
    Work w;
    auto entry = [](const std::string& preset, const std::string& out) {
        return entryText(preset, S("F#1"), out, {{"quality", S("eco")}, {"seconds", N(0.05)}, {"sample_rate", N(44100)}});
    };
#if defined(_WIN32)
    const std::vector<std::size_t> counts = {15000, 20000, 100000};
#else
    const std::vector<std::size_t> counts = {20000, 100000};
#endif
    for (const std::size_t n : counts) {
        const std::vector<std::pair<std::string, std::string>> cases = {
            {"a deep out", listText({entry("a.json", deepPath(n, "x.wav"))})},
            {"a deep preset", listText({entry(deepPath(n, "p.json"), "out/o.wav")})},
        };
        for (const auto& [what, text] : cases) {
            INFO(what << " with " << n << " levels");
            REQUIRE(text.size() < 1024 * 1024);
            w.write(text);
            const auto before = listing(w.dir.path());
            const auto t0 = std::chrono::steady_clock::now();
            const ProcessResult p = batch(w);
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            INFO(p.output.substr(0, 300));
            REQUIRE(p.started);
            CHECK((p.exitCode == 1 || p.exitCode == 2));
            CHECK(p.output.find("render_cli: ") != std::string::npos);
            CHECK(listing(w.dir.path()) == before);
            CHECK(seconds < kDeepPathSeconds);
        }
    }
}

// Review round 3 of PR #49: the message for an over-long out showed its first 80 UTF-16 units. When the
// 80th unit was the first half of a surrogate pair (a character above U+FFFF), converting the excerpt
// to UTF-8 threw, nothing caught it and the process ended with 0xC0000409 and no message. 0 to 3 ASCII
// letters in front of the run of U+1F600 put the cut on both halves of a pair, whatever the parity of
// the scratch folder's path. Every one must end with exit 2, a message, and nothing written.
TEST_CASE("a batch out over the path limit made of non-BMP characters is refused with a message, never a crash",
          "[p1-eng-009][fast][cli][batch]") {
    Work w;
    const std::string grin = "\xF0\x9F\x98\x80"; // U+1F600: 4 bytes of UTF-8, 2 units of UTF-16
    std::string wide;
    for (int i = 0; i < 20000; ++i) wide += grin; // 40000 UTF-16 units, 80000 bytes: over 32767 and PATH_MAX
    const fs::path missing = w.dir / "missing";
    if (missing.native().size() + 1 + 3 >= 80)
        WARN("the scratch folder path is long, so the first 80 units of the out end before the non-BMP run");
    for (const std::string prefix : {"", "a", "ab", "abc"}) {
        INFO("ASCII letters before the non-BMP run: " << prefix.size());
        const std::string text =
            listText({entryText("a.json", S("F#1"), "missing/" + prefix + wide + ".wav",
                                {{"quality", S("eco")}, {"seconds", N(0.05)}, {"sample_rate", N(44100)}})});
        REQUIRE(text.size() < 1024 * 1024);
        w.write(text);
        const auto before = listing(w.dir.path());
        const ProcessResult p = batch(w);
        INFO(p.output.substr(0, 300));
        REQUIRE(p.started);
        CHECK(p.exitCode == 2);
        CHECK(p.output.find("render_cli: ") != std::string::npos);
        CHECK(p.output.find("more than the") != std::string::npos);
        CHECK(listing(w.dir.path()) == before);
        CHECK_FALSE(fs::exists(missing));
    }
}

// Review round 2 of PR #49 (D-333): a hard link is another name of the same file. An out, or the staging
// file of an out, that is a hard link of a listed preset is that preset, although every spelling differs;
// only the identity check (the file index on Windows, st_dev and st_ino elsewhere) sees it. Before D-333
// the staging file was written through the link and the preset was destroyed before its entry read it.
// Hard links need no administrator on NTFS, APFS or ext4.
TEST_CASE("a batch out or staging file that is a hard link of a listed preset is refused", "[p1-eng-009][fast][cli][batch]") {
    Work w;
    const std::string presetBytes = readFileBytes(w.dir / "a.json");
    std::error_code ec;
    fs::create_hard_link(w.dir / "a.json", w.dir / "out" / "linked.wav", ec);
    REQUIRE_FALSE(ec);
    fs::create_hard_link(w.dir / "a.json", w.dir / "out" / "staged.wav.part", ec);
    REQUIRE_FALSE(ec);
    REQUIRE(fs::hard_link_count(w.dir / "a.json") == 3);
    auto quick = [](const std::string& preset, const std::string& out) {
        return entryText(preset, S("F#1"), out, {{"quality", S("eco")}, {"seconds", N(0.05)}, {"sample_rate", N(44100)}});
    };
    const std::vector<std::pair<std::string, std::string>> bad = {
        {"an out that is a hard link of its preset", listText({quick("a.json", "out/linked.wav")})},
        {"an out that is a hard link of another entry's preset", listText({quick("b.json", "out/linked.wav"), quick("a.json", "out/z.wav")})},
        {"an out whose staging file is a hard link of its preset", listText({quick("a.json", "out/staged.wav")})},
        {"an out whose staging file is a hard link of a later entry's preset",
         listText({quick("b.json", "out/staged.wav"), quick("a.json", "out/z.wav")})},
    };
    for (const auto& [what, text] : bad) {
        INFO(what);
        w.write(text);
        const auto before = listing(w.dir.path());
        const ProcessResult p = batch(w);
        INFO(p.output);
        CHECK(p.exitCode == 2);
        CHECK(listing(w.dir.path()) == before);
        CHECK((readFileBytes(w.dir / "a.json") == presetBytes)); // no expansion: the bytes are binary
        CHECK(fs::hard_link_count(w.dir / "a.json") == 3);
    }
    // Control: the same preset renders to outs that are no link of it.
    w.write(listText({quick("a.json", "out/free.wav"), quick("b.json", "out/free2.wav")}));
    const ProcessResult ok = batch(w);
    INFO(ok.output);
    CHECK(ok.exitCode == 0);
    CHECK(fs::exists(w.dir / "out" / "free.wav"));
    CHECK((readFileBytes(w.dir / "a.json") == presetBytes)); // no expansion: the bytes are binary
}
