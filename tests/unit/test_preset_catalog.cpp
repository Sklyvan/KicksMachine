// P5-PRE-001 rows 1 to 7: bundled presets, catalogue, search, favourites and
// the message-side session (docs/contracts/P5-PRE-001.md with its amendments,
// D-480, D-482). The search oracle reads the raw JSON itself and knows nothing
// of PresetCatalog.

#include "PresetCorpus.h"
#include "Sha256.h"
#include "TestScratch.h"

#include "engine/BundledPresets.h"
#include "engine/Favourites.h"
#include "engine/HostParams.h"
#include "engine/Json.h"
#include "engine/ParamRegistry.h"
#include "engine/PresetCatalog.h"
#include "engine/Session.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#if !defined(_WIN32)
#include <csignal>
#include <sys/resource.h>
#endif

using namespace km::engine;
using namespace km::test;
namespace fs = std::filesystem;

#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define KM_TEST_SANITIZED 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define KM_TEST_SANITIZED 1
#endif
#endif

namespace {

#if defined(NDEBUG) && !defined(KM_TEST_SANITIZED)
constexpr bool kTimed = true;
#else
constexpr bool kTimed = false; // time limits hold for optimised builds only
#endif

// ---- Synthetic presets ----

struct Made {
    std::string id, json;
};

struct Meta {
    std::string name = "Plain", style = "raw", family = "", description = "", author = "";
    std::vector<std::string> tags{};
    bool verified = false;
};

std::string familyOfStyle(const std::string& style) {
    for (const auto& s : styles())
        if (style == s.id)
            return s.family;
    return std::string{kOtherFamily};
}

/// A complete preset, as savePreset writes it, so that it loads without a
/// warning of its own.
Made make(const std::string& id, const Meta& m) {
    Preset p;
    p.meta.name = m.name;
    p.meta.style = m.style;
    p.meta.family = m.family.empty() ? familyOfStyle(m.style) : m.family;
    p.meta.description = m.description;
    p.meta.author = m.author;
    p.meta.tags = m.tags;
    p.meta.verified = m.verified;
    return {id, savePreset(p)};
}

/// The smallest preset that names its metadata (for the large catalogue).
Made small(const std::string& id, const std::string& style, const std::string& tag) {
    return {id, R"({"format":"kicksmachine.preset","schema_version":2,"metadata":{"name":"N )" + id + R"(","style":")" +
                    style + R"(","family":")" + familyOfStyle(style) + R"(","tags":[")" + tag +
                    R"("]},"macros":[],"params":{}})"};
}

std::vector<BundledPreset> bundle(const std::vector<Made>& made) {
    std::vector<BundledPreset> out;
    for (const auto& m : made)
        out.push_back({m.id, m.json});
    return out;
}

/// Two entries per style of styles() (the second sorts first by name) and
/// decoys for the search.
std::vector<Made> synthetic() {
    std::vector<Made> v;
    for (const auto& s : styles()) {
        const std::string id = s.id;
        v.push_back(make("s_" + id + "_1", {.name = "Beta", .style = id}));
        v.push_back(make("s_" + id + "_2", {.name = "Alpha", .style = id}));
    }
    v.push_back(make("t_2", {.name = "Twin", .style = "raw"}));
    v.push_back(make("t_1", {.name = "Twin", .style = "raw"}));
    v.push_back(make("d_desc", {.name = "Quiet", .style = "euphoric", .description = "A zaag in words only, zaag."}));
    v.push_back(make("d_author", {.name = "Signed", .style = "euphoric", .author = "zaag"}));
    v.push_back(make("d_tag", {.name = "Tagged", .style = "raw", .tags = {"first", "ZaagBells"}}));
    v.push_back(make("d_name", {.name = "Big Zaag Thing", .style = "gabber"}));
    v.push_back(make("x_zaag_x", {.name = "By Id", .style = "gabber"}));
    v.push_back(make("d_contra", {.name = "Contra", .style = "raw", .family = "uptempo"}));
    v.push_back(make("d_verified", {.name = "Sure", .style = "raw", .verified = true}));
    v.push_back(make("d_unknown", {.name = "Stranger", .style = "mysterystyle", .family = "rawstyle"}));
    v.push_back(make("d_umlaut", {.name = "Umlaut",
                                  .style = "raw",
                                  .tags = {"\xC3\x84"
                                           "CHT"}}));
    return v;
}

// ---- The oracle ----

char lowerAscii(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

std::string lowerAscii(std::string s) {
    for (auto& c : s)
        c = lowerAscii(c);
    return s;
}

/// The searched fields of one preset, from the raw JSON: id, name, style id,
/// style display name, family of the style, tags.
std::vector<std::string> searchedFields(const std::string& id, std::string_view text) {
    json::Value root;
    REQUIRE(json::parse(text, root).ok);
    const auto* meta = root.get("metadata");
    REQUIRE(meta != nullptr);
    const auto str = [&](const char* key) {
        const auto* v = meta->get(key);
        return v && v->isString() ? v->asString() : std::string{};
    };
    const std::string style = str("style");
    std::string display = style;
    for (const auto& s : styles())
        if (style == s.id)
            display = s.name;
    std::vector<std::string> fields{id, str("name"), style, display, familyOfStyle(style)};
    if (const auto* tags = meta->get("tags"))
        for (std::size_t i = 0; i < tags->size(); ++i)
            fields.push_back(tags->at(i).asString());
    for (auto& f : fields)
        f = lowerAscii(f);
    return fields;
}

/// Ids whose fields hold every term.
std::set<std::string> oracle(const std::vector<BundledPreset>& presets, const std::vector<std::string>& terms) {
    std::set<std::string> out;
    for (const auto& p : presets) {
        const auto fields = searchedFields(std::string(p.id), p.json);
        const bool all = std::all_of(terms.begin(), terms.end(), [&](const std::string& t) {
            return std::any_of(fields.begin(), fields.end(),
                               [&](const std::string& f) { return f.find(lowerAscii(t)) != std::string::npos; });
        });
        if (all)
            out.insert(std::string(p.id));
    }
    return out;
}

std::vector<std::string> idsOf(const std::vector<const PresetEntry*>& entries) {
    std::vector<std::string> out;
    for (const auto* e : entries) {
        REQUIRE(e != nullptr);
        out.push_back(e->id);
    }
    return out;
}

std::vector<std::string> idsOf(const PresetCatalog& c) {
    std::vector<std::string> out;
    for (const auto& e : c.entries())
        out.push_back(e.id);
    return out;
}

std::set<std::string> asSet(const std::vector<std::string>& v) { return {v.begin(), v.end()}; }

/// The ids `found` in the order the catalogue lists them.
bool inCatalogueOrder(const PresetCatalog& c, const std::vector<std::string>& found) {
    const auto all = idsOf(c);
    std::size_t at = 0;
    for (const auto& id : found) {
        while (at < all.size() && all[at] != id)
            ++at;
        if (at == all.size())
            return false;
    }
    return true;
}

bool contains(const std::vector<std::string>& v, const std::string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

bool anyKeyContains(const json::Value& v, const std::string& part) {
    if (v.isObject()) {
        for (std::size_t i = 0; i < v.size(); ++i)
            if (lowerAscii(v.keyAt(i)).find(part) != std::string::npos || anyKeyContains(v.valueAt(i), part))
                return true;
    } else if (v.isArray()) {
        for (std::size_t i = 0; i < v.size(); ++i)
            if (anyKeyContains(v.at(i), part))
                return true;
    }
    return false;
}

// ---- The favourites file ----

/// The ids of a favourites file that holds exactly format, version and sorted
/// ids.
std::vector<std::string> readStrict(const fs::path& file) {
    const std::string text = readFileBytes(file);
    json::Value root;
    REQUIRE(json::parse(text, root, {.rejectDuplicateKeys = true}).ok);
    REQUIRE(root.isObject());
    REQUIRE(root.size() == 3);
    REQUIRE(root.get("format") != nullptr);
    CHECK(root.get("format")->asString() == "kicksmachine.favourites");
    REQUIRE(root.get("version") != nullptr);
    CHECK(root.get("version")->asNumber() == 1.0);
    const auto* ids = root.get("ids");
    REQUIRE(ids != nullptr);
    REQUIRE(ids->isArray());
    std::vector<std::string> out;
    for (std::size_t i = 0; i < ids->size(); ++i)
        out.push_back(ids->at(i).asString());
    CHECK(std::is_sorted(out.begin(), out.end()));
    return out;
}

std::string favouritesJson(const std::vector<std::string>& quotedIds) {
    std::string s = R"({"format":"kicksmachine.favourites","version":1,"ids":[)";
    for (std::size_t i = 0; i < quotedIds.size(); ++i)
        s += (i ? "," : "") + quotedIds[i];
    return s + "]}";
}

std::string quoted(const std::string& s) { return "\"" + s + "\""; }

std::vector<std::string> filesIn(const fs::path& dir) {
    std::vector<std::string> out;
    for (const auto& e : fs::recursive_directory_iterator(dir))
        out.push_back(e.path().lexically_relative(dir).generic_string());
    std::sort(out.begin(), out.end());
    return out;
}

/// Makes writing the favourites file fail while it lives, also for a superuser.
/// Windows: the file is read-only. POSIX: no file of this process may grow past
/// 0 bytes. No assertions while it lives.
class NoWrites {
public:
    explicit NoWrites(const fs::path& file) : file_(file) {
#if defined(_WIN32)
        fs::permissions(file_, fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write,
                        fs::perm_options::remove);
#else
        previous_ = std::signal(SIGXFSZ, SIG_IGN);
        getrlimit(RLIMIT_FSIZE, &limit_);
        const rlimit none{0, limit_.rlim_max};
        setrlimit(RLIMIT_FSIZE, &none);
#endif
    }
    ~NoWrites() {
#if defined(_WIN32)
        fs::permissions(file_, fs::perms::owner_write, fs::perm_options::add);
#else
        setrlimit(RLIMIT_FSIZE, &limit_);
        std::signal(SIGXFSZ, previous_);
#endif
    }
    NoWrites(const NoWrites&) = delete;
    NoWrites& operator=(const NoWrites&) = delete;

private:
    fs::path file_;
#if !defined(_WIN32)
    rlimit limit_{};
    void (*previous_)(int) = nullptr;
#endif
};

// ---- A preset for the session ----

ParamId idOf(std::string_view key) {
    const auto& reg = ParamRegistry::instance();
    return reg[*reg.indexOf(key)].id;
}

/// Values off their display steps, internal values, a drawn curve and macros
/// that share a target.
Preset offStep() {
    const auto& reg = ParamRegistry::instance();
    Preset p;
    p.meta.name = "Off Step";
    p.meta.style = "raw";
    p.meta.family = "rawstyle";
    const auto set = [&](std::string_view key, float v) { p.values.setAt(*reg.indexOf(key), v); };
    set("tail.level", -3.14159f);
    set("punch.pitchTime", 123.45678f);
    set("master.gain", -0.00123f);
    set("punch.fine", 7.77777f);
    set("voice.length", 1.5f);
    set("noise.seed", 4242.0f);
    const CurvePoint points[] = {{-1.0f, -0.5f, 0.0f}, {0.25f, 0.75f, 0.5f}, {1.0f, 1.0f, 0.0f}};
    REQUIRE(p.curves.set(1, points));
    Macro first{"First"}, second{"Second"}, third{"Third"};
    first.addTarget({idOf("punch.level"), -12.0f, 0.0f, 0.0f});
    second.addTarget({idOf("tail.level"), -20.0f, 0.0f, 0.0f});
    second.addTarget({idOf("punch.level"), 0.0f, 3.0f, 0.0f});
    third.addTarget({idOf("eq02.freq"), 100.0f, 900.0f, 0.5f});
    p.macros.add(first);
    p.macros.add(second);
    p.macros.add(third);
    return p;
}

void requireSameMacros(const MacroSet& got, const MacroSet& want) {
    REQUIRE(got.count == want.count);
    for (std::size_t m = 0; m < want.count; ++m) {
        CHECK(got.macros[m].name() == want.macros[m].name());
        REQUIRE(got.macros[m].targetCount == want.macros[m].targetCount);
        for (std::size_t t = 0; t < want.macros[m].targetCount; ++t) {
            const auto &a = got.macros[m].targets[t], &b = want.macros[m].targets[t];
            CHECK(a.param == b.param);
            CHECK(a.from == b.from);
            CHECK(a.to == b.to);
            CHECK(a.curve == b.curve);
            CHECK(a.mode == b.mode);
        }
    }
}

} // namespace

// ---- Rows 1 and 2: search ----

TEST_CASE("search zaag returns every zaag-family preset", "[p5-pre-001][presets]") {
    const auto made = synthetic();
    const std::vector<BundledPreset> synth = bundle(made);
    const std::vector<BundledPreset> real{bundledPresets().begin(), bundledPresets().end()};
    for (const auto* presets : {&real, &synth}) {
        INFO((presets == &real ? "bundled" : "synthetic"));
        const PresetCatalog catalogue(*presets);
        REQUIRE(catalogue.rejected() == 0);
        const auto found = idsOf(catalogue.search("zaag"));
        CHECK(asSet(found) == oracle(*presets, {"zaag"}));
        CHECK(found.size() == asSet(found).size());
        CHECK(inCatalogueOrder(catalogue, found));

        // Every entry of the two zaag styles, whatever else matched.
        std::size_t family = 0;
        for (const auto& e : catalogue.entries()) {
            if (e.preset.meta.style == "zaag" || e.preset.meta.style == "upzaag") {
                ++family;
                CHECK(contains(found, e.id));
            }
        }
        CHECK(family >= 1);

        for (const char* variant : {"ZAAG", " zaag ", "Zaag", "\tzAAg\r\n"}) {
            INFO("query '" << variant << "'");
            CHECK(idsOf(catalogue.search(variant)) == found);
        }
    }
}

TEST_CASE("search does not guess", "[p5-pre-001][presets]") {
    const auto made = synthetic();
    const auto presets = bundle(made);
    const PresetCatalog catalogue(presets);

    const auto zaag = idsOf(catalogue.search("zaag"));
    CHECK_FALSE(contains(zaag, "d_desc"));
    CHECK_FALSE(contains(zaag, "d_author"));
    CHECK(contains(zaag, "d_tag"));
    CHECK(contains(zaag, "d_name"));
    CHECK(contains(zaag, "x_zaag_x"));

    const auto both = idsOf(catalogue.search("zaag raw"));
    CHECK(contains(both, "d_tag"));
    CHECK(contains(both, "s_zaag_1")); // style zaag, family rawstyle
    CHECK_FALSE(contains(both, "s_upzaag_1"));
    CHECK_FALSE(contains(both, "d_name"));
    CHECK_FALSE(contains(both, "s_raw_1"));
    CHECK(idsOf(catalogue.search("  raw \t zaag ")) == both);

    const std::vector<std::vector<std::string>> queries{{"zaag", "raw"},
                                                        {"rawstyle"},
                                                        {"alpha", "zaag"},
                                                        {"hollow"},
                                                        {"(psy"},
                                                        {"pingpong)"},
                                                        {"zaag", "missing"},
                                                        {"d_"},
                                                        {"rawstylezaag"},
                                                        {"Uptempo", "Zaag"},
                                                        {"other"},
                                                        {"stranger"},
                                                        {"\xC3\x84"
                                                         "ch"}};
    for (const auto& terms : queries) {
        std::string q;
        for (const auto& t : terms)
            q += t + " ";
        INFO("query '" << q << "'");
        const auto found = idsOf(catalogue.search(q));
        auto want = oracle(presets, terms);
        CHECK(asSet(found) == want);
        CHECK(inCatalogueOrder(catalogue, found));
    }
    // Only ASCII is folded.
    CHECK(catalogue
              .search("\xC3\xA4"
                      "cht")
              .empty());

    CHECK(idsOf(catalogue.search("")) == idsOf(catalogue));
    CHECK(idsOf(catalogue.search("   \t ")) == idsOf(catalogue));
}

TEST_CASE("hostile search queries are harmless and fast", "[p5-pre-001][presets]") {
    std::vector<Made> many;
    const auto all = styles();
    for (int i = 0; i < 1000; ++i)
        many.push_back(small("p" + std::to_string(i), all[static_cast<std::size_t>(i) % all.size()].id, "abc abc abc"));
    const auto presets = bundle(many);
    const PresetCatalog catalogue(presets);
    REQUIRE(catalogue.entries().size() == 1001);

    std::string repeated, growing;
    while (repeated.size() < 10'000)
        repeated += "a ";
    for (int i = 0; growing.size() < 10'000; ++i)
        growing += "q" + std::to_string(i) + " ";
    const std::vector<std::string> queries{
        std::string(10'000, 'z'),
        repeated,
        growing,
        std::string("zaa\0g", 5),
        std::string("\0", 1),
        "\"'`",
        "([.*+?^$|\\",
        "%s%n{0}",
        "\xff\xfe\xc3",
        std::string(10'000, '\xc3'),
        std::string(10'000, ' '),
    };
    for (std::size_t q = 0; q < queries.size(); ++q) {
        INFO("query " << q);
        double best = 1e9;
        std::size_t count = 0;
        for (int run = 0; run < 5; ++run) {
            const auto t0 = std::chrono::steady_clock::now();
            count = catalogue.search(queries[q]).size();
            best = std::min(best,
                            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        }
        CHECK(count <= catalogue.entries().size());
        if (kTimed)
            CHECK(best < 5.0);
    }
    CHECK(catalogue.search(queries[0]).empty());
    CHECK(catalogue.search(std::string("zaa\0g", 5)).empty()); // the query does not end at a NUL
    CHECK(catalogue.search(std::string(10'000, ' ')).size() == catalogue.entries().size());
}

// ---- Rows 3 to 5: favourites ----

TEST_CASE("favourites survive a new store", "[p5-pre-001][favourites]") {
    const ScratchDir scratch("fav");
    // The user's settings folder does not exist before the first favourite.
    const auto dir = scratch / "KicksMachine";
    {
        Favourites store(dir);
        CHECK(store.ids().empty());
        CHECK(store.warning().empty());
        CHECK_FALSE(store.contains("raw_01"));
        CHECK_FALSE(fs::exists(dir / "favourites.json"));
        CHECK(store.toggle("zaag_01"));
        CHECK(store.toggle("raw_01"));
        CHECK(store.toggle("a_future_preset")); // unknown ids are kept
        CHECK(store.contains("raw_01"));
    }
    const std::vector<std::string> want{"a_future_preset", "raw_01", "zaag_01"};
    Favourites again(dir);
    CHECK(again.ids() == want);
    CHECK(again.contains("zaag_01"));
    CHECK_FALSE(again.contains("zaag_0"));
    CHECK(again.warning().empty());
    CHECK(readStrict(dir / "favourites.json") == want);
    CHECK(filesIn(dir) == std::vector<std::string>{"favourites.json"});

    CHECK(again.toggle("raw_01"));
    CHECK_FALSE(again.contains("raw_01"));
    CHECK(Favourites(dir).ids() == std::vector<std::string>{"a_future_preset", "zaag_01"});
    CHECK(again.toggle("a_future_preset"));
    CHECK(again.toggle("zaag_01"));
    CHECK(Favourites(dir).ids().empty());
}

TEST_CASE("a favourite never touches a preset", "[p5-pre-001][favourites]") {
    const ScratchDir scratch("fav");
    const PresetCatalog catalogue(bundledPresets());
    REQUIRE(catalogue.entries().size() >= 7);
    const auto saved = [&] {
        std::vector<std::string> out;
        for (const auto& e : catalogue.entries())
            out.push_back(savePreset(e.preset));
        for (const auto& b : bundledPresets())
            out.emplace_back(b.json);
        return out;
    };
    const auto before = saved();
    Favourites store(scratch.path());
    for (const auto& e : catalogue.entries())
        REQUIRE(store.toggle(e.id));
    CHECK(saved() == before);
    CHECK(Favourites(scratch.path()).ids().size() == catalogue.entries().size());
    for (const auto& text : before) {
        json::Value root;
        REQUIRE(json::parse(text, root).ok);
        CHECK_FALSE(anyKeyContains(root, "favo"));
    }
    for (const auto& e : catalogue.entries())
        REQUIRE(store.toggle(e.id));
    CHECK(saved() == before);
}

TEST_CASE("a broken or shared settings file", "[p5-pre-001][favourites]") {
    const ScratchDir scratch("fav");
    const auto dir = scratch / "settings";
    fs::create_directories(dir);
    const auto file = dir / "favourites.json";
    const std::string good = favouritesJson({quoted("raw_01"), quoted("zaag_01")});

    SECTION("files that give an empty set and a warning") {
        std::string manyIds = favouritesJson({});
        std::vector<std::string> over;
        for (int i = 0; i < 4097; ++i)
            over.push_back(quoted("p" + std::to_string(i)));
        std::string huge = R"({"format":"kicksmachine.favourites","version":1,"ids":["raw_01"]})";
        huge += std::string(10u * 1024u * 1024u, ' ');
        const std::vector<std::pair<const char*, std::string>> cases{
            {"truncated", good.substr(0, good.size() - 3)},
            {"empty", ""},
            {"10 MB", huge},
            {"just over 256 KiB", good + std::string(256 * 1024, ' ')},
            {"4097 ids", favouritesJson(over)},
            {"foreign format", R"({"format":"other.favourites","version":1,"ids":["raw_01"]})"},
            {"no format", R"({"ids":["raw_01"]})"},
            {"a preset", std::string(bundledPresets().front().json)},
            {"an array", R"(["raw_01"])"},
            {"ids not an array", R"({"format":"kicksmachine.favourites","version":1,"ids":"raw_01"})"},
            {"deep nesting", std::string(200'000, '[')},
            {"binary", std::string("\x00\xff\x00{", 4)},
        };
        for (const auto& [name, text] : cases) {
            INFO(name);
            writeFileBytes(file, text);
            Favourites store(dir);
            CHECK(store.warning().empty()); // constructing reads nothing
            CHECK(store.ids().empty());
            CHECK_FALSE(store.warning().empty());
            CHECK(store.warning().find(scratch.path().filename().string()) == std::string::npos);
            CHECK(readFileBytes(file) == text); // reading writes nothing
        }
    }
    SECTION("malformed ids in a good file are skipped") {
        const std::string longest(64, 'x');
        writeFileBytes(
            file, favouritesJson({quoted("../evil"), quoted("a/b"), quoted("c:\\\\d"), quoted(".."), quoted("Upper"),
                                  quoted(""), quoted(std::string(1024, 'y')), quoted(std::string(65, 'x')), "5", "null",
                                  "{}", quoted("ok_1"), quoted(longest)}));
        Favourites store(dir);
        CHECK(store.ids() == std::vector<std::string>{"ok_1", longest});
        CHECK_FALSE(store.warning().empty());
        CHECK(store.toggle("raw_01"));
        CHECK(readStrict(file) == std::vector<std::string>{"ok_1", "raw_01", longest});
        CHECK(filesIn(scratch.path()) == std::vector<std::string>{"settings", "settings/favourites.json"});
    }
    SECTION("a malformed id is not stored") {
        writeFileBytes(file, good);
        Favourites store(dir);
        for (const std::string& id : {std::string("../x"), std::string("a b"), std::string(""), std::string(65, 'a'),
                                      std::string("A"), std::string("a\0b", 3)}) {
            INFO(id);
            CHECK_FALSE(store.toggle(id));
            CHECK_FALSE(store.contains(id));
        }
        CHECK(store.ids() == std::vector<std::string>{"raw_01", "zaag_01"});
        CHECK(filesIn(scratch.path()) == std::vector<std::string>{"settings", "settings/favourites.json"});
    }
    SECTION("a full set takes no more and still gives one back") {
        std::vector<std::string> full;
        for (int i = 0; i < 4096; ++i)
            full.push_back(quoted("p" + std::to_string(i)));
        writeFileBytes(file, favouritesJson(full));
        Favourites store(dir);
        CHECK(store.ids().size() == Favourites::kMaxIds);
        CHECK(store.warning().empty());
        CHECK_FALSE(store.toggle("one_more"));
        CHECK(Favourites(dir).ids().size() == Favourites::kMaxIds);
        CHECK_FALSE(store.contains("one_more"));
        CHECK(store.toggle("p7"));
        CHECK(store.toggle("one_more"));
        CHECK(Favourites(dir).contains("one_more"));
    }
    SECTION("two stores on one directory lose nothing") {
        Favourites a(dir), b(dir);
        // Both have read the empty set before the other one writes.
        CHECK(a.ids().empty());
        CHECK(b.ids().empty());
        std::vector<std::string> want;
        for (int i = 0; i < 100; ++i) {
            const std::string id = (i % 2 == 0 ? "a_" : "b_") + std::to_string(1000 + i);
            REQUIRE((i % 2 == 0 ? a : b).toggle(id));
            want.push_back(id);
        }
        std::sort(want.begin(), want.end());
        CHECK(readStrict(file) == want);
        REQUIRE(b.toggle("a_1000")); // removes what the other one added
        CHECK_FALSE(Favourites(dir).contains("a_1000"));
        CHECK(Favourites(dir).ids().size() == 99);
        CHECK(filesIn(dir) == std::vector<std::string>{"favourites.json"});
    }
    SECTION("a file that cannot be written") {
        writeFileBytes(file, good);
        Favourites store(dir);
        CHECK(store.contains("raw_01"));
        bool added = true, removed = true;
        {
            const NoWrites locked(file);
            added = store.toggle("new_one");
            removed = store.toggle("raw_01");
        }
        CHECK_FALSE(added);
        CHECK_FALSE(removed);
        CHECK(store.ids() == std::vector<std::string>{"raw_01", "zaag_01"});
        CHECK(readFileBytes(file) == good); // the old file is whole
        CHECK(store.toggle("new_one"));
        CHECK(Favourites(dir).ids() == std::vector<std::string>{"new_one", "raw_01", "zaag_01"});
    }
    SECTION("the settings directory is a file") {
        const auto blocker = scratch / "blocker";
        writeFileBytes(blocker, "x");
        Favourites store(blocker);
        CHECK(store.ids().empty());
        CHECK_FALSE(store.toggle("raw_01"));
        CHECK_FALSE(store.contains("raw_01"));
        CHECK(readFileBytes(blocker) == "x");
    }
    SECTION("the favourites file is a directory") {
        fs::create_directories(file / "inside");
        Favourites store(dir);
        CHECK(store.ids().empty());
        CHECK_FALSE(store.toggle("raw_01"));
        CHECK_FALSE(store.contains("raw_01"));
        CHECK(fs::is_directory(file / "inside"));
    }
}

// ---- Row 6: the embedded presets ----

TEST_CASE("the embedded presets are the files", "[p5-pre-001][presets]") {
    const auto files = listJson(pluginPresetDir());
    const auto embedded = bundledPresets();
    REQUIRE(files.size() >= 6);
    REQUIRE(embedded.size() == files.size());
    CHECK(bundledPresets().data() == embedded.data()); // static storage

    std::map<std::string, fs::path> byStem;
    for (const auto& f : files)
        byStem[f.stem().string()] = f;
    std::vector<std::string> ids;
    for (const auto& b : embedded) {
        const std::string id{b.id};
        INFO(id);
        ids.push_back(id);
        CHECK(isPresetId(id));
        REQUIRE(byStem.count(id) == 1);
        const std::string bytes = readFileBytes(byStem[id]);
        CHECK(sha256Hex(b.json.data(), b.json.size()) == sha256Hex(bytes.data(), bytes.size()));
        Preset p;
        const auto loaded = loadPreset(b.json, p);
        REQUIRE(loaded.ok);
        CHECK(loaded.warnings.empty());
        CHECK(savePreset(p) == std::string(b.json));
    }
    CHECK(std::is_sorted(ids.begin(), ids.end()));
    CHECK(asSet(ids).size() == ids.size());
}

// ---- Row 7: browse and badge data ----

TEST_CASE("only [a-z0-9_] of 1 to 64 is a preset id", "[p5-pre-001][presets]") {
    for (const std::string& id : {std::string("a"), std::string("zaag_01"), std::string("0_9"), std::string(64, 'q')})
        CHECK(isPresetId(id));
    for (const std::string& id :
         {std::string(""), std::string(65, 'q'), std::string("A"), std::string("a-b"), std::string("a b"),
          std::string("a.b"), std::string("a/b"), std::string(".."), std::string("\xC3\xA9"), std::string("a\0b", 3)}) {
        INFO(id);
        CHECK_FALSE(isPresetId(id));
    }
}

TEST_CASE("catalogue by family and style", "[p5-pre-001][presets]") {
    const auto made = synthetic();
    auto presets = bundle(made);
    std::reverse(presets.begin(),
                 presets.end()); // the order of the input must not matter
    const PresetCatalog catalogue(presets);
    CHECK(catalogue.rejected() == 0);
    REQUIRE(catalogue.entries().size() == presets.size() + 1);

    // init, then by style in styles() order, name, id; an unknown style last.
    std::vector<std::tuple<std::size_t, std::string, std::string>> order;
    for (const auto& p : presets) {
        Preset loaded;
        REQUIRE(loadPreset(p.json, loaded).ok);
        std::size_t style = 0;
        while (style < styles().size() && loaded.meta.style != styles()[style].id)
            ++style;
        order.emplace_back(style, loaded.meta.name, std::string(p.id));
    }
    std::sort(order.begin(), order.end());
    std::vector<std::string> want{std::string(kInitPresetId)};
    for (const auto& o : order)
        want.push_back(std::get<2>(o));
    CHECK(idsOf(catalogue) == want);
    CHECK(want.back() == "d_unknown");

    std::vector<std::string> families;
    for (const auto& s : styles())
        if (!contains(families, s.family))
            families.push_back(s.family);
    families.emplace_back(kOtherFamily);
    CHECK(catalogue.families() == families);

    // Every entry under exactly one family and style.
    std::multiset<std::string> listed;
    for (const auto& family : catalogue.families()) {
        std::vector<std::string> wantStyles;
        for (const auto& s : styles())
            if (family == s.family)
                wantStyles.emplace_back(s.id);
        if (family == kOtherFamily)
            wantStyles = {"mysterystyle"};
        CHECK(catalogue.stylesIn(family) == wantStyles);
        for (const auto& style : catalogue.stylesIn(family)) {
            for (const auto* e : catalogue.withStyle(style)) {
                listed.insert(e->id);
                CHECK(e->family == family);
                CHECK(e->preset.meta.style == style);
            }
        }
    }
    CHECK(listed == std::multiset<std::string>(want.begin() + 1, want.end()));
    CHECK(idsOf(catalogue.withStyle("raw")) ==
          std::vector<std::string>{"s_raw_2", "s_raw_1", "d_contra", "d_verified", "d_tag", "t_1", "t_2", "d_umlaut"});
    CHECK(catalogue.withStyle("nothing").empty());
    CHECK(catalogue.stylesIn("nothing").empty());

    for (const auto& e : catalogue.entries()) {
        INFO(e.id);
        REQUIRE(catalogue.find(e.id) == &e);
        if (e.id == kInitPresetId)
            continue;
        CHECK(e.unverified == (e.id != "d_verified"));
        if (const auto* style = findStyle(e.preset.meta.style))
            CHECK(e.styleName == style->name);
        // A warning exactly where the listing differs from the file.
        CHECK(e.warnings.empty() == (e.id != "d_contra" && e.id != "d_unknown"));
    }
    REQUIRE(catalogue.find("d_contra") != nullptr);
    CHECK(catalogue.find("d_contra")->family == "rawstyle");
    CHECK_FALSE(catalogue.find("d_contra")->warnings.empty());
    CHECK(catalogue.find("d_unknown")->family == kOtherFamily);
    CHECK(catalogue.find("d_unknown")->styleName == "mysterystyle");
    CHECK(catalogue.find("") == nullptr);
    CHECK(catalogue.find("s_raw") == nullptr);
}

TEST_CASE("the first entry is init and the bundled presets are unverified", "[p5-pre-001][presets]") {
    const PresetCatalog catalogue(bundledPresets());
    CHECK(catalogue.rejected() == 0);
    REQUIRE(catalogue.entries().size() == bundledPresets().size() + 1);
    const auto& init = catalogue.entries().front();
    CHECK(init.id == kInitPresetId);
    CHECK(init.preset.meta.name == "Init");
    REQUIRE(init.preset.macros.count == 4);
    const char* const knobs[] = {"Punch", "Tail", "Drive", "Length"};
    for (std::size_t m = 0; m < 4; ++m) {
        CHECK(init.preset.macros.macros[m].name() == knobs[m]);
        CHECK(init.preset.macros.macros[m].targetCount >= 1);
    }
    for (std::uint32_t m = 0; m < pid::kNumMacros; ++m) CHECK(init.preset.values.get(pid::macro(m)) == 0.0f);
    CHECK(init.preset.values == ParamValues{});
    CHECK(init.preset.curves.empty());
    CHECK(init.family.empty());
    CHECK_FALSE(init.unverified);
    for (const auto& e : catalogue.entries().subspan(1)) {
        INFO(e.id);
        CHECK(e.unverified);
        CHECK(e.warnings.empty());
        REQUIRE(findStyle(e.preset.meta.style) != nullptr);
        CHECK(e.family == findStyle(e.preset.meta.style)->family);
    }
    CHECK_FALSE(contains(catalogue.families(), ""));
}

TEST_CASE("a preset that cannot be listed is left out and counted", "[p5-pre-001][presets]") {
    Meta leak{.name = "Leak", .style = "raw"};
    leak.description = "from C:\\samples\\kick"; // refused by the privacy rule of the loader
    const std::vector<Made> made{
        make("fine", {.name = "Fine", .style = "raw"}),
        {"broken", "{\"format\":\"kicksmachine.preset\","},
        {"not_a_preset", "[]"},
        {"leaky", make("leaky", leak).json},
        make("Bad-Id", {.name = "Bad"}),
        make(std::string(65, 'a'), {.name = "Long"}),
        make("", {.name = "Empty"}),
        make("init", {.name = "Impostor"}),
        make("twice", {.name = "Twice"}),
        make("twice", {.name = "Twice again"}),
    };
    const auto presets = bundle(made);
    const PresetCatalog catalogue(presets);
    CHECK(catalogue.rejected() == 8);
    CHECK(asSet(idsOf(catalogue)) == std::set<std::string>{"init", "fine", "twice"});
    CHECK(catalogue.entries().size() == 3);
    CHECK(catalogue.entries().front().preset.meta.name == "Init");

    const PresetCatalog none({});
    CHECK(none.entries().size() == 1);
    CHECK(none.families().empty());
}

// ---- The session ----

TEST_CASE("a session plan holds the preset on the host's steps", "[p5-pre-001][session]") {
    const auto made = std::vector<Made>{{"off_step", savePreset(offStep())}};
    std::vector<BundledPreset> presets = bundle(made);
    for (const auto& b : bundledPresets())
        presets.push_back(b);
    const PresetCatalog catalogue(presets);
    REQUIRE(catalogue.rejected() == 0);
    const Session session(catalogue);
    const auto& reg = ParamRegistry::instance();
    const auto list = hostParams();

    // Init's four knobs by value, from the contract P5-PAR-006: Init has no file, so its plan is compared with
    // its catalogue entry below, and this keeps that from comparing a mistake with itself.
    MacroSet initKnobs;
    const auto knob = [&](const char* name, std::string_view key, float from, float to) {
        Macro macro{name};
        macro.addTarget({idOf(key), from, to, 0.0f, MacroMode::Add});
        initKnobs.add(macro);
    };
    knob("Punch", "punch.pitchStart", 36.0f, 60.0f);
    knob("Tail", "tail.level", -3.0f, 6.0f);
    knob("Drive", "busClip.drive", 6.0f, 24.0f);
    knob("Length", "tail.ampHold", 150.0f, 900.0f);
    requireSameMacros(catalogue.find(kInitPresetId)->preset.macros, initKnobs);

    for (const auto& entry : catalogue.entries()) {
        INFO(entry.id);
        const auto plan = session.planFor(entry.id);
        REQUIRE(plan.has_value());
        REQUIRE(plan->hostValues.size() == list.size());
        // What the file says, read again.
        Preset file;
        if (entry.id != kInitPresetId) {
            const auto b =
                std::find_if(presets.begin(), presets.end(), [&](const auto& p) { return p.id == entry.id; });
            REQUIRE(b != presets.end());
            REQUIRE(loadPreset(b->json, file).ok);
        } else {
            file.macros = entry.preset.macros; // the knobs pinned above; values and curves stay the defaults
        }
        std::vector<bool> automatable(reg.size(), false);
        for (std::size_t i = 0; i < list.size(); ++i) {
            const std::size_t at = list[i].index;
            automatable[at] = true;
            INFO(reg[at].key);
            CHECK(plan->hostValues[i] == quantise(reg[at], file.values.at(at)));
            CHECK(plan->snapshot.values.at(at) == plan->hostValues[i]);
        }
        for (std::size_t i = 0; i < reg.size(); ++i) {
            if (automatable[i])
                continue;
            INFO(reg[i].key);
            CHECK(plan->snapshot.values.at(i) == file.values.at(i));
        }
        requireSameMacros(plan->snapshot.macros, file.macros);
        for (std::size_t g = 0; g < pid::kNumShaperGroups; ++g) {
            REQUIRE(plan->snapshot.curves.curve(g).size() == file.curves.curve(g).size());
            for (std::size_t i = 0; i < file.curves.curve(g).size(); ++i) {
                CHECK(plan->snapshot.curves.curve(g)[i].x == file.curves.curve(g)[i].x);
                CHECK(plan->snapshot.curves.curve(g)[i].y == file.curves.curve(g)[i].y);
                CHECK(plan->snapshot.curves.curve(g)[i].tension == file.curves.curve(g)[i].tension);
            }
        }
    }
}

TEST_CASE("a session changes only when a preset is made current", "[p5-pre-001][p5-par-004][session]") {
    const auto made = std::vector<Made>{{"off_step", savePreset(offStep())}};
    const auto presets = bundle(made);
    const PresetCatalog catalogue(presets);
    Session session(catalogue);

    const auto onInit = [&] {
        CHECK(session.current().id == kInitPresetId);
        CHECK(session.macroCount() == 4);
        const char* const knobs[] = {"Punch", "Tail", "Drive", "Length"};
        for (std::size_t m = 0; m < 4; ++m)
            CHECK(session.macroName(m) == knobs[m]);
        for (std::size_t m = 4; m < 10; ++m)
            CHECK(session.macroName(m).empty());
        CHECK_FALSE(session.macroOf(idOf("punch.level")).has_value());
    };
    onInit();
    CHECK(session.planFor("off_step").has_value());
    onInit();
    for (const char* unknown : {"", "off", "off_step ", "Off_step", "raw_01", "../off_step"}) {
        INFO(unknown);
        CHECK_FALSE(session.planFor(unknown).has_value());
        CHECK_FALSE(session.setCurrent(unknown));
        onInit();
    }

    REQUIRE(session.setCurrent("off_step"));
    CHECK(session.current().id == "off_step");
    CHECK(&session.current() == catalogue.find("off_step"));
    CHECK(session.macroCount() == 3);
    CHECK(session.macroName(0) == "First");
    CHECK(session.macroName(1) == "Second");
    CHECK(session.macroName(2) == "Third");
    for (std::size_t m = 3; m < 10; ++m)
        CHECK(session.macroName(m).empty());
    CHECK(session.macroName(static_cast<std::size_t>(-1)).empty());
    // The first macro that maps a parameter sets it.
    CHECK(session.macroOf(idOf("punch.level")) == std::optional<std::size_t>{0});
    CHECK(session.macroOf(idOf("tail.level")) == std::optional<std::size_t>{1});
    CHECK(session.macroOf(idOf("eq02.freq")) == std::optional<std::size_t>{2});
    CHECK_FALSE(session.macroOf(idOf("master.gain")).has_value());
    CHECK_FALSE(session.macroOf(pid::macro(0)).has_value());

    CHECK_FALSE(session.setCurrent("nope"));
    CHECK(session.current().id == "off_step");
    CHECK(session.planFor(kInitPresetId).has_value());
    CHECK(session.current().id == "off_step");
    REQUIRE(session.setCurrent(kInitPresetId));
    onInit();
}
