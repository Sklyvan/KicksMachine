// CaseParts.h: one test over many presets, split into cases that ctest runs side by side (D-662).
// A part reads what it covers from its own name, so name and content can not differ:
//     TEST_CASE("the tail sits on the played note, part 1 of 2") { checkTail(thisPart()); }
//     TEST_CASE("row 7: ... judged as saved, zaag_02") { checkAsSaved(thisCaseSuffix()); }
// Every test program with split cases has a guard case that reads the registered names (partProblems, suffixProblems).
#pragma once

#include <catch2/catch_test_case_info.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/interfaces/catch_interfaces_capture.hpp>
#include <catch2/interfaces/catch_interfaces_registry_hub.hpp>
#include <catch2/interfaces/catch_interfaces_testcase.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace km::test {

/// Every count-th entry, from index on. The default is all of them.
struct Part {
    std::size_t index = 0, count = 1;
    [[nodiscard]] bool has(std::size_t i) const { return i % count == index; }
};

/// "..., part 2 of 3" gives {1, 3} and the name before the comma. False without such an end, or for part 0 or 4 of 3.
inline bool splitPartName(std::string_view name, std::string& group, Part& part) {
    const auto at = name.rfind(", part ");
    if (at == std::string_view::npos) return false;
    const std::string end(name.substr(at));
    std::size_t which = 0, of = 0;
    int used = 0;
    if (std::sscanf(end.c_str(), ", part %zu of %zu%n", &which, &of, &used) != 2) return false;
    if (static_cast<std::size_t>(used) != end.size() || which < 1 || which > of) return false;
    group = std::string(name.substr(0, at));
    part = {which - 1, of};
    return true;
}

inline std::string thisCaseName() { return Catch::getResultCapture().getCurrentTestName(); }

/// The part in the name of the running case.
inline Part thisPart() {
    std::string group;
    Part part;
    if (!splitPartName(thisCaseName(), group, part)) FAIL("no part in the name of this case");
    return part;
}

/// What stands behind the last ", " of the running case: a preset.
inline std::string thisCaseSuffix() {
    const std::string name = thisCaseName();
    const auto at = name.rfind(", ");
    if (at == std::string::npos) FAIL("no preset in the name of this case");
    return name.substr(at + 2);
}

/// The names of the cases in this program. Without `slow`: a hidden or [slow] part would not cover anything in the fast suite.
inline std::vector<std::string> registeredCases(bool slow = false) {
    std::vector<std::string> names;
    for (const auto& test : Catch::getRegistryHub().getTestCaseRegistry().getAllTests()) {
        const auto& info = test.getTestCaseInfo();
        if (!slow && (info.isHidden() || info.tagsAsString().find("[slow]") != std::string::npos)) continue;
        names.push_back(info.name);
    }
    return names;
}

/// What is wrong with the parts of `group` among `cases`, over `entries` entries: one line per entry that is in no part or
/// in more than one. Empty: every entry is in exactly one.
inline std::vector<std::string> partProblems(const std::vector<std::string>& cases, const std::string& group, std::size_t entries) {
    std::vector<std::string> problems;
    if (entries == 0) problems.push_back(group + ": nothing to split");
    for (const auto& name : cases) {
        std::string g;
        Part part;
        if (splitPartName(name, g, part) && g == group && part.index >= entries) problems.push_back(name + ": empty");
    }
    for (std::size_t i = 0; i < entries; ++i) {
        std::size_t in = 0;
        for (const auto& name : cases) {
            std::string g;
            Part part;
            if (splitPartName(name, g, part) && g == group && part.has(i)) ++in;
        }
        if (in != 1) problems.push_back(group + ": entry " + std::to_string(i) + " is in " + std::to_string(in) + " parts");
    }
    return problems;
}

/// The groups of `cases` that are split into parts and are not in `known`: they would have no guard.
inline std::vector<std::string> unguardedGroups(const std::vector<std::string>& cases, const std::vector<std::string>& known) {
    std::vector<std::string> out;
    for (const auto& name : cases) {
        std::string g;
        Part part;
        if (splitPartName(name, g, part) && std::find(known.begin(), known.end(), g) == known.end()) out.push_back(g);
    }
    return out;
}

/// The same for a test with one case per preset, "<group>, <preset>": each preset once, and no other name.
inline std::vector<std::string> suffixProblems(const std::vector<std::string>& cases, const std::string& group,
                                               const std::vector<std::string>& presets) {
    std::vector<std::string> problems;
    for (const auto& p : presets) {
        const auto n = std::count(cases.begin(), cases.end(), group + ", " + p);
        if (n != 1) problems.push_back(group + ": " + p + " has " + std::to_string(n) + " cases");
    }
    for (const auto& name : cases)
        if (name.rfind(group + ", ", 0) == 0 && std::find(presets.begin(), presets.end(), name.substr(group.size() + 2)) == presets.end())
            problems.push_back(name + ": no such preset");
    return problems;
}

} // namespace km::test
