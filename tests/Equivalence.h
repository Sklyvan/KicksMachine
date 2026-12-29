#pragma once
// Live against reference: the distance, the caps and the points of comparison (P4-ENG-002, contract
// docs/contracts/P4-ENG-002.md, D-472 to D-475).
//
// logSpectralDistance(): Hann STFT at 256, 1024 and 4096 samples, hop a quarter, frames centred on
// multiples of the hop with zeros around the signal, so the first sample counts in full. Bins from 20 Hz to
// 0.375 fs. Magnitudes in dB, floored 60 dB under the largest bin of that size. A frame counts when its
// energy is within 60 dB of the loudest one. Per frame: RMS of the dB difference over the bins above the
// floor. Regions by frame centre: 0 to 20 ms (not at 4096), 20 to 150 ms, 150 ms to the end. The distance
// is the largest region RMS over all sizes.
//
// Where this makes the contract precise (D-546): the largest bin, the loudest frame and "above the floor"
// are taken over both signals, which makes the distance symmetric and lets it see sound where the
// reference has none; and bins at the floor on both sides are left out of the mean. A kick fills a few of the
// 1500 bins, so counting the empty ones would read a gain error of 1.5 dB as 0.2 dB.
//
// Tests only: allocates freely.

#include "GoldenHarness.h"
#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "TestUtils.h"
#include "dsp/TruePeak.h"
#include "dsp/ZeroPhaseSubsonic.h"
#include "engine/ParamRegistry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <filesystem>
#include <limits>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

namespace km::test::equivalence {

/// What tolerances.json may hold at most (D-475). Here, not in the file, so editing the file cannot raise it.
inline constexpr double kLsdCapDb = 1.0;
inline constexpr double kStopRuleDb = 0.8; ///< the largest reading a freeze accepts (contract, step 4)
inline constexpr double kPeakCap = 0.01; ///< -40 dBFS, BRIEF 6.4
/// Readings from here on stop the freeze.
inline constexpr double kLsdStopDb = 0.8;
inline constexpr double kPeakStop = 0.008;

inline constexpr std::array<std::size_t, 3> kSizes{256, 1024, 4096};
inline constexpr std::array<const char*, 3> kRegions{"0-20ms", "20-150ms", "150ms-end"};
inline constexpr double kLowHz = 20.0, kHighFs = 0.375, kRangeDb = 60.0;

struct Distance {
    std::string error;                             ///< why there is no distance; "" when there is one
    std::array<std::array<double, 3>, 3> cells{};  ///< [size][region] in dB; NaN where no frame counts
    double lsdDb = std::numeric_limits<double>::infinity();
    [[nodiscard]] bool ok() const { return error.empty(); }
};

namespace detail {

/// Power in the compared bins, frame after frame.
struct Frames {
    std::size_t bins = 0, count = 0;
    std::vector<double> power, energy;
    double top = 0.0, loudest = 0.0;
};

inline Frames analyse(const std::vector<float>& x, double sr, std::size_t size) {
    const std::size_t hop = size / 4, half = size / 2;
    const auto lo = static_cast<std::size_t>(std::ceil(kLowHz * static_cast<double>(size) / sr));
    const auto hi = static_cast<std::size_t>(std::floor(kHighFs * static_cast<double>(size)));
    std::vector<double> window(size);
    for (std::size_t i = 0; i < size; ++i)
        window[i] = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(size));
    Frames f;
    f.bins = hi - lo + 1;
    std::vector<std::complex<double>> a(size);
    for (std::size_t centre = 0; centre < x.size(); centre += hop) {
        for (std::size_t i = 0; i < size; ++i) {
            const std::size_t at = centre + i; // half a frame ahead of the sample's index
            a[i] = at >= half && at - half < x.size() ? window[i] * static_cast<double>(x[at - half]) : 0.0;
        }
        fftInPlace(a);
        double energy = 0.0;
        for (std::size_t k = lo; k <= hi; ++k) {
            const double p = std::norm(a[k]);
            f.power.push_back(p);
            energy += p;
            f.top = std::max(f.top, p);
        }
        f.energy.push_back(energy);
        f.loudest = std::max(f.loudest, energy);
        ++f.count;
    }
    return f;
}

} // namespace detail

inline Distance logSpectralDistance(const std::vector<float>& a, const std::vector<float>& b, double sr) {
    Distance d;
    for (auto& row : d.cells) row.fill(std::numeric_limits<double>::quiet_NaN());
    if (a.size() != b.size() || a.empty()) {
        d.error = "lengths " + std::to_string(a.size()) + " and " + std::to_string(b.size());
        return d;
    }
    if (!allFinite(a) || !allFinite(b)) {
        d.error = "a sample is not finite";
        return d;
    }
    const bool silentA = peakAbs(a) == 0.0f, silentB = peakAbs(b) == 0.0f;
    if (silentA != silentB) {
        d.error = "one of the two is silent";
        return d;
    }
    d.lsdDb = 0.0;
    if (silentA) return d;
    const double range = std::pow(10.0, -kRangeDb / 10.0);
    for (std::size_t s = 0; s < kSizes.size(); ++s) {
        const auto fa = detail::analyse(a, sr, kSizes[s]), fb = detail::analyse(b, sr, kSizes[s]);
        const double floor = range * std::max(fa.top, fb.top), quiet = range * std::max(fa.loudest, fb.loudest);
        std::array<double, 3> sum{};
        std::array<std::size_t, 3> n{};
        for (std::size_t k = 0; k < fa.count; ++k) {
            if (std::max(fa.energy[k], fb.energy[k]) < quiet) continue;
            double square = 0.0;
            std::size_t used = 0;
            for (std::size_t i = k * fa.bins; i < (k + 1) * fa.bins; ++i) {
                if (std::max(fa.power[i], fb.power[i]) <= floor) continue;
                const double db = 10.0 * std::log10(std::max(fa.power[i], floor) / std::max(fb.power[i], floor));
                square += db * db;
                ++used;
            }
            if (used == 0) continue;
            const double ms = 1000.0 * static_cast<double>(k * (kSizes[s] / 4)) / sr;
            const std::size_t region = ms < 20.0 ? 0 : ms < 150.0 ? 1 : 2;
            sum[region] += square / static_cast<double>(used);
            ++n[region];
        }
        for (std::size_t r = 0; r < 3; ++r) {
            if (n[r] == 0 || (r == 0 && kSizes[s] == 4096)) continue;
            d.cells[s][r] = std::sqrt(sum[r] / static_cast<double>(n[r]));
            d.lsdDb = std::max(d.lsdDb, d.cells[s][r]);
        }
    }
    return d;
}

inline double peakDifference(const std::vector<float>& a, const std::vector<float>& b) {
    if (a.size() != b.size()) return std::numeric_limits<double>::infinity();
    double worst = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const double e = std::fabs(static_cast<double>(a[i]) - static_cast<double>(b[i]));
        worst = std::isfinite(e) ? std::max(worst, e) : std::numeric_limits<double>::infinity();
    }
    return worst;
}

/// Level of a against b over the whole kick, in dB.
inline double levelDifferenceDb(const std::vector<float>& a, const std::vector<float>& b) {
    double pa = 0.0, pb = 0.0;
    for (const float v : a) pa += static_cast<double>(v) * static_cast<double>(v);
    for (const float v : b) pb += static_cast<double>(v) * static_cast<double>(v);
    return 10.0 * std::log10(pa / pb);
}

/// Every file of plugin/presets and the retired presets, found at run time.
inline std::vector<const CorpusEntry*> committedPresets() {
    std::vector<const CorpusEntry*> out;
    for (const auto& e : corpus())
        if (!e.fixture) out.push_back(&e);
    return out;
}

struct Note {
    int note = 29;
    double rate = 48000.0;
    double bpm = 150.0;
    int velocity = 127;
};

/// processTimbre() of the whole kick plus `extra` samples, in blocks of 64.
inline std::vector<float> timbre(const ParamValues& v, RenderQuality q, const Note& n, std::size_t extra = 0) {
    const auto voice = makeVoice(v, q, n.note, n.velocity, n.bpm, n.rate, 64);
    std::vector<float> x(static_cast<std::size_t>(voice->lengthSamples()) + extra);
    for (std::size_t i = 0; i < x.size(); i += 64) voice->processTimbre(x.data() + i, std::min<std::size_t>(64, x.size() - i));
    return x;
}

/// Point H, live: what a cache miss plays at unity gain.
inline std::vector<float> heardLive(const ParamValues& v, const Note& n, RenderQuality q = RenderQuality::Live) {
    dsp::TruePeakLimiter limiter;
    limiter.prepare(n.rate, 64);
    limiter.setCeilingDb(-0.1);
    const auto latency = static_cast<std::size_t>(limiter.latencySamples());
    auto x = timbre(v, q, n, latency);
    for (std::size_t i = 0; i < x.size(); i += 64) limiter.process(x.data() + i, std::min<std::size_t>(64, x.size() - i));
    x.erase(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(latency));
    return x;
}

/// Point H, reference: what a cache hit plays at unity gain.
inline Delivered heardReference(const ParamValues& v, const Note& n) {
    return renderReference(v, n.note, n.velocity, n.bpm, n.rate, false);
}

/// Step 1b of ReferenceRenderer.
inline void subsonicStage(std::vector<float>& x, double rate) {
    dsp::ZeroPhaseSubsonic stage;
    stage.prepare(rate, x.size());
    stage.process(x.data(), x.size(), x.size(), std::max(1.0, KickVoice::kEndFadeSeconds * rate));
}

/// The distance at point H. Both sides pass the stage first (D-549): the window leaks what is below
/// 20 Hz into the lowest bins, so the band edge alone does not leave it out.
inline Distance heardDistance(std::vector<float> a, std::vector<float> b, double rate) {
    if (!a.empty() && a.size() == b.size()) {
        subsonicStage(a, rate);
        subsonicStage(b, rate);
    }
    return logSpectralDistance(a, b, rate);
}

inline std::size_t indexOf(std::string_view key) { return engine::ParamRegistry::instance().indexOf(key).value(); }
inline ParamValues with(ParamValues v, std::string_view key, float value) {
    v.setAt(indexOf(key), value);
    return v;
}

/// The preset with every shaper group and the bus clipper off.
inline ParamValues cleanLayers(ParamValues v) {
    const auto& registry = engine::ParamRegistry::instance();
    for (std::size_t i = 0; i < registry.size(); ++i) {
        const std::string& key = registry[i].key;
        if (key == "busClip.enabled" || (key.starts_with("shp") && key.ends_with(".enabled"))) v.setAt(i, 0.0f);
    }
    return v;
}

/// Point C: the clean layers of both sides, with the renderer's subsonic stage or as they are.
struct CleanPeaks {
    double staged = 0.0, raw = 0.0;
};
inline CleanPeaks cleanPeaks(const ParamValues& v, const Note& n, RenderQuality q = RenderQuality::Live) {
    const ParamValues clean = cleanLayers(v);
    auto live = timbre(clean, q, n), reference = timbre(clean, RenderQuality::Reference, n);
    CleanPeaks out;
    out.raw = peakDifference(live, reference);
    subsonicStage(live, n.rate);
    subsonicStage(reference, n.rate);
    out.staged = peakDifference(live, reference);
    return out;
}

/// The frozen thresholds, or why there are none: a missing section is a failure, never a skip.
struct Frozen {
    std::string error;
    golden::EquivalenceTolerance value;
};
inline Frozen frozenFrom(const golden::Tolerances& t) {
    if (!t.ok) return {t.error, {}};
    if (!t.equivalence) return {"tolerances.json has no \"equivalence\" section (D-475: written at the freeze)", {}};
    if (t.equivalence->lsdDb > kLsdCapDb) return {"lsd_db is above the cap", {}};
    if (t.equivalence->peakAbs > kPeakCap) return {"peak_abs is above the cap", {}};
    return {"", *t.equivalence};
}

/// The calibration run reads the protected folder and never writes there (P4-HAR-001).
inline bool insideGolden(const std::filesystem::path& out, const std::filesystem::path& protectedDir) {
    std::error_code ec;
    // A link can lead there without its path saying so: refuse them all.
    if (std::filesystem::is_symlink(out, ec)) return true;
    if (const auto links = std::filesystem::hard_link_count(out, ec); !ec && links > 1) return true;
    const auto g = std::filesystem::weakly_canonical(protectedDir, ec);
    for (auto p = std::filesystem::weakly_canonical(std::filesystem::absolute(out, ec), ec);; p = p.parent_path()) {
        if (p == g) return true;
        if (p == p.parent_path()) return false;
    }
}

} // namespace km::test::equivalence
