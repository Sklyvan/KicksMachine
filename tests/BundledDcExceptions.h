#pragma once
// Live DC of the bundled Uptempo presets over the rule for a shipped kick (P4-ENG-001, 1e-3 x max(1, peak)), D-661.
//
// Joan accepted these kicks with their live DC on 2026-12-27, after hearing them. The stored render has none of it. Nothing
// here changes the rule, a cap or an entry for any other preset. Readings of 2026-12-27 at DSP version 10, every run of
// shapers band-limited (P3-DSP-026B), one row per preset and rate.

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
    static const std::vector<BundledDc> rows{
        {"uptempo_02", 44100.0, {1.66, 5.72, 2.66, 0, 2.36, 6.90, 14.04, 17.08, 2.74, 5.79, 2.10, 0,
                             2.12, 2.45, 9.97, 16.76, 9.55, 8.12, 7.51, 9.32, 19.09, 24.66, 27.94, 20.51}},
        {"uptempo_02", 48000.0, {1.68, 5.66, 2.70, 0, 2.42, 6.88, 14.74, 16.99, 2.84, 5.82, 2.08, 0,
                             2.11, 2.39, 9.88, 16.94, 9.63, 8.23, 7.56, 9.29, 19.27, 24.61, 26.98, 19.17}},
        {"uptempo_02", 88200.0, {1.66, 5.65, 2.77, 0, 2.50, 7.07, 15.27, 18.14, 3.06, 6.02, 2.30, 0,
                             2.03, 2.36, 10.36, 17.86, 10.16, 8.69, 7.99, 9.71, 19.75, 25.16, 29.99, 21.47}},
        {"uptempo_02", 96000.0, {1.63, 5.64, 2.72, 0, 2.50, 7.15, 15.35, 17.92, 3.07, 6.18, 2.32, 0,
                             2.02, 2.35, 10.36, 17.96, 10.18, 8.75, 7.98, 9.70, 19.81, 25.13, 29.97, 21.44}},
        {"uptempo_03", 44100.0, {3.71, 1.55, 0, 7.46, 2.37, 5.34, 3.44, 1.43, 3.69, 2.59, 7.90, 3.43,
                             6.98, 0, 0, 11.21, 0, 10.71, 1.16, 13.72, 3.63, 1.11, 6.91, 1.26}},
        {"uptempo_03", 48000.0, {3.88, 1.53, 0, 6.73, 2.25, 5.24, 3.61, 1.51, 3.78, 2.64, 7.94, 3.37,
                             6.96, 0, 0, 11.07, 0, 10.67, 1.25, 12.44, 3.44, 1.52, 6.83, 1.27}},
        {"uptempo_03", 88200.0, {3.88, 1.58, 0, 6.99, 2.18, 5.47, 3.50, 1.49, 4.01, 2.59, 7.78, 3.59,
                             7.53, 0.99, 0, 11.32, 0, 10.39, 1.51, 12.41, 3.62, 1.23, 6.93, 1.15}},
        {"uptempo_03", 96000.0, {3.80, 1.55, 0, 6.96, 2.15, 5.46, 3.53, 1.53, 3.99, 2.60, 7.87, 3.43,
                             7.38, 0, 0, 11.17, 0, 11.73, 1.58, 12.28, 3.53, 1.24, 7.00, 1.15}},
        {"uptempo_04", 44100.0, {2.09, 4.62, 9.09, 1.50, 1.90, 2.14, 1.32, 2.89, 0, 8.83, 5.12, 0,
                             2.86, 0, 2.47, 1.55, 4.56, 3.63, 4.12, 9.48, 7.04, 2.15, 1.10, 2.79}},
        {"uptempo_04", 48000.0, {2.42, 5.21, 9.80, 1.20, 1.80, 2.54, 0, 2.72, 0, 10.22, 6.54, 0,
                             3.75, 1.78, 4.47, 2.38, 3.55, 3.77, 3.80, 8.77, 7.99, 2.69, 1.79, 2.25}},
        {"uptempo_04", 88200.0, {2.47, 5.29, 10.84, 2.10, 1.59, 3.33, 2.00, 3.13, 0, 10.72, 5.15, 1.26,
                             5.25, 2.41, 3.40, 4.14, 2.56, 2.86, 2.50, 12.31, 8.99, 4.88, 3.83, 4.12}},
        {"uptempo_04", 96000.0, {2.44, 5.22, 11.04, 2.18, 1.53, 3.68, 2.08, 3.08, 0, 10.36, 4.77, 0,
                             5.05, 2.98, 3.60, 4.04, 2.00, 3.15, 2.57, 12.38, 8.94, 5.27, 3.92, 3.68}},
        {"uptempo_05", 44100.0, {1.03, 1.57, 1.51, 9.09, 16.24, 10.52, 10.06, 18.12, 10.10, 1.21, 1.11, 1.37,
                             0, 2.02, 1.48, 1.24, 0, 1.36, 1.16, 1.10, 1.54, 0, 0, 0}},
        {"uptempo_05", 48000.0, {1.02, 1.62, 1.39, 9.55, 16.11, 11.28, 9.98, 18.86, 9.80, 1.19, 1.13, 1.39,
                             0, 1.87, 1.41, 1.37, 0, 1.36, 1.12, 1.17, 1.49, 0, 0, 0}},
        {"uptempo_05", 88200.0, {1.04, 1.64, 1.33, 9.63, 16.25, 10.24, 9.41, 17.68, 9.76, 1.37, 1.27, 1.35,
                             0, 1.93, 1.52, 1.51, 0, 1.35, 1.07, 1.28, 1.48, 0, 0, 0}},
        {"uptempo_05", 96000.0, {1.01, 1.56, 1.42, 9.50, 16.72, 11.77, 9.99, 17.51, 10.10, 1.40, 1.36, 1.30,
                             0, 1.87, 1.52, 1.39, 0, 1.28, 1.10, 1.19, 1.53, 0, 0, 0}},
        {"uptempo_06", 44100.0, {0, 1.25, 7.55, 12.35, 14.28, 12.59, 7.86, 4.75, 5.05, 5.40, 1.44, 1.44,
                             2.14, 1.51, 0, 12.41, 12.53, 6.81, 0, 0, 1.09, 1.62, 1.04, 2.92}},
        {"uptempo_06", 48000.0, {0, 1.29, 7.51, 12.37, 14.13, 12.87, 7.47, 4.73, 4.79, 5.42, 1.51, 1.50,
                             2.18, 1.59, 0, 12.04, 13.10, 6.77, 0, 0, 1.11, 1.63, 1.04, 2.94}},
        {"uptempo_06", 88200.0, {0, 1.29, 7.98, 13.33, 14.81, 13.01, 7.72, 4.72, 4.98, 5.24, 1.50, 1.51,
                             2.25, 1.62, 0, 12.96, 13.36, 6.96, 0, 0, 1.22, 1.66, 0, 2.99}},
        {"uptempo_06", 96000.0, {0, 1.26, 7.93, 12.94, 15.09, 13.18, 7.70, 4.81, 4.72, 5.49, 1.50, 1.54,
                             2.25, 1.55, 0, 12.48, 13.39, 6.89, 0, 0, 1.22, 1.66, 0, 2.99}},
        {"uptempo_07", 44100.0, {47.82, 46.15, 49.57, 47.42, 50.45, 73.08, 77.14, 12.59, 3.16, 24.56, 30.73, 33.72,
                             39.46, 5.70, 36.11, 80.81, 14.25, 58.61, 101.5, 69.56, 7.37, 15.93, 32.10, 16.79}},
        {"uptempo_07", 48000.0, {48.62, 45.31, 49.46, 47.73, 50.58, 73.63, 76.10, 12.46, 2.69, 24.85, 32.04, 35.26,
                             40.97, 6.36, 36.58, 82.95, 16.74, 58.45, 103.3, 71.60, 7.13, 16.94, 32.09, 16.84}},
        {"uptempo_07", 88200.0, {48.36, 46.78, 51.84, 47.70, 53.38, 76.22, 78.62, 12.12, 2.46, 22.32, 30.74, 37.23,
                             40.60, 5.98, 37.99, 86.25, 17.08, 60.64, 108.8, 71.42, 6.74, 14.00, 32.94, 17.14}},
        {"uptempo_07", 96000.0, {48.53, 47.11, 51.96, 47.77, 53.55, 75.24, 78.30, 12.26, 2.63, 23.21, 30.57, 37.39,
                             40.47, 6.10, 37.31, 85.68, 16.44, 59.58, 109.7, 64.77, 6.83, 13.48, 33.07, 17.26}},
        {"uptempo_08", 44100.0, {29.32, 35.96, 41.86, 5.15, 25.64, 3.20, 1.38, 6.80, 28.05, 56.62, 37.99, 17.91,
                             1.20, 1.61, 178.4, 196.5, 205.2, 194.8, 177.4, 92.80, 9.68, 36.06, 105.5, 50.74}},
        {"uptempo_08", 48000.0, {29.21, 34.63, 42.47, 5.48, 25.52, 3.23, 1.55, 6.72, 28.66, 55.63, 38.24, 19.41,
                             1.07, 1.99, 180.1, 190.3, 204.1, 199.1, 178.2, 89.48, 10.29, 36.49, 105.5, 51.05}},
        {"uptempo_08", 88200.0, {29.15, 33.27, 42.61, 5.83, 24.45, 4.07, 2.27, 7.91, 30.45, 58.79, 40.41, 19.80,
                             2.27, 2.25, 186.3, 203.0, 209.7, 205.2, 178.9, 104.8, 11.47, 37.11, 104.1, 54.17}},
        {"uptempo_08", 96000.0, {29.32, 35.31, 44.75, 5.69, 24.75, 4.16, 2.34, 7.97, 30.51, 60.11, 40.52, 19.57,
                             2.50, 2.07, 185.7, 201.0, 210.3, 203.1, 178.7, 105.0, 11.39, 37.28, 103.9, 55.25}},
    };
    return rows;
}

/// The highest live DC of a listed preset under its macros, in times the limit. Presets that are not listed keep the general cap.
struct BundledMacroDc {
    std::string name;
    double cap;
};

inline const std::vector<BundledMacroDc>& bundledMacroDcCaps() {
    // The highest reading of a search (D-663) plus 5 percent at most, and none over 22.1 percent of the peak.
    static const std::vector<BundledMacroDc> rows{
        {"uptempo_02", 45.0}, {"uptempo_03", 27.0},  {"uptempo_04", 35.0}, {"uptempo_05", 25.0},
        {"uptempo_06", 25.0}, {"uptempo_07", 144.0}, {"uptempo_08", 221.0},
    };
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
