// Guard of the split cases in km_tests, and controls that the guard can fail (D-662).
#include "CaseParts.h"
#include "PresetCorpus.h"

#include <catch2/catch_test_macros.hpp>

using namespace km::test;

TEST_CASE("split cases: the parts in km_tests cover every preset once", "[parts]") {
    std::size_t bundled = 0;
    for (const auto& e : corpus()) bundled += e.fixture ? 0 : 1;
    const std::vector<std::string> overCorpus{
        "block independence at host blocks 1 to 4096: voice process() at Eco Live LiveHq and Reference on a host timeline",
        "every corpus entry renders identically on four threads under both FP states",
        "uninitialised heap and stack memory cannot reach the sound",
        "every corpus entry is finite and bounded at the live qualities"};
    const std::vector<std::string> overBundled{
        "sample rate: the live voice keeps body, attack, pitch and timing of the bundled presets",
        "sample rate: stored kicks of the bundled presets keep balance, pitch, timing and peak",
        "a shipped preset's macros are usable over their whole range"};
    const auto cases = registeredCases();
    const std::vector<std::string> none;
    for (const auto& g : overCorpus) CHECK(partProblems(cases, g, corpus().size()) == none);
    for (const auto& g : overBundled) CHECK(partProblems(cases, g, bundled) == none);
    auto known = overCorpus;
    known.insert(known.end(), overBundled.begin(), overBundled.end());
    CHECK(unguardedGroups(cases, known) == none);
}

TEST_CASE("split cases: a preset in no part or in two parts is found", "[parts]") {
    using Names = std::vector<std::string>;
    const Names whole{"a, part 1 of 3", "a, part 2 of 3", "a, part 3 of 3", "b, part 1 of 2"};
    CHECK(partProblems(whole, "a", 7).empty());
    CHECK(partProblems({"a, part 1 of 3", "a, part 3 of 3"}, "a", 7) == Names{"a: entry 1 is in 0 parts", "a: entry 4 is in 0 parts"});
    CHECK(partProblems({"a, part 1 of 2", "a, part 2 of 2", "a, part 2 of 3"}, "a", 3) == Names{"a: entry 1 is in 2 parts"});
    CHECK(partProblems(whole, "c", 1) == Names{"c: entry 0 is in 0 parts"});
    CHECK(partProblems(whole, "a", 0).size() == 4); // nothing to split, and three empty parts
    CHECK(partProblems(whole, "a", 2) == Names{"a, part 3 of 3: empty"});
    CHECK(unguardedGroups(whole, {"a"}) == Names{"b"});

    CHECK(suffixProblems({"s, x", "s, y"}, "s", {"x", "y"}).empty());
    CHECK(suffixProblems({"s, x"}, "s", {"x", "y"}) == Names{"s: y has 0 cases"});
    CHECK(suffixProblems({"s, x", "s, x"}, "s", {"x"}) == Names{"s: x has 2 cases"});
    CHECK(suffixProblems({"s, x", "s, z"}, "s", {"x"}) == Names{"s, z: no such preset"});

    std::string group;
    Part part;
    for (const char* bad : {"a", "a, part 0 of 3", "a, part 4 of 3", "a, part 1 of 3 b", "a, part x of 3", "a, part 1"})
        CHECK_FALSE(splitPartName(bad, group, part));
}
