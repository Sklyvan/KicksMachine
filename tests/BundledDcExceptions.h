#pragma once
// Live DC of the bundled Uptempo presets over the rule for a shipped kick (P4-ENG-001, 1e-3 x max(1, peak)), D-661.
//
// PENDING: the exception waits for Joan's decision, so the list is empty and the cases that read it are red for these
// presets. Nothing here changes the rule, a cap or an entry for any other preset. Once it is decided, one row per preset and
// rate goes in, as the case "live DC of the bundled presets, as saved" prints it. Until then no file may be merged.

#include "PresetCorpus.h"
#include "RenderInvariants.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace km::test {

/// One preset at one rate: the reading of each note 24 to 47 in times the limit, live as saved. 0: inside the limit.
struct BundledDc {
    std::string name;
    double sr;
    std::array<double, 24> ofLimit;
};

inline const std::vector<BundledDc>& bundledDcExceptions() {
    static const std::vector<BundledDc> rows{};
    return rows;
}

/// The highest live DC of a listed preset under its macros, in times the limit. Presets that are not listed keep the general cap.
struct BundledMacroDc {
    std::string name;
    double cap;
};

inline const std::vector<BundledMacroDc>& bundledMacroDcCaps() {
    static const std::vector<BundledMacroDc> rows{};
    return rows;
}

inline constexpr double kBundledDcMargin = 1.05; ///< another compiler may read a little more (D-585)

/// The listed reading, or 0 without one. Never for a fixture.
inline double listedLiveDc(const CorpusEntry& e, int note, double sr) {
    if (e.fixture || note < 24 || note > 47) return 0.0;
    for (const BundledDc& r : bundledDcExceptions())
        if (r.name == e.name && std::abs(r.sr - sr) < 1.0) return r.ofLimit[static_cast<std::size_t>(note - 24)];
    return 0.0;
}

/// How many times the limit a kick may read: 1, or its listed reading plus the margin.
inline double allowedLiveDc(const CorpusEntry& e, int note, double sr) {
    const double listed = listedLiveDc(e, note, sr);
    return listed > 0.0 ? kBundledDcMargin * listed : 1.0;
}

/// The cap under the macros: the preset's own, or the general one.
inline double allowedMacroDc(const CorpusEntry& e, double general) {
    for (const BundledMacroDc& r : bundledMacroDcCaps())
        if (!e.fixture && r.name == e.name) return r.cap;
    return general;
}

} // namespace km::test
