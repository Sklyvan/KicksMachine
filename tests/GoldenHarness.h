#pragma once
// Golden test harness (P1-HAR-001, contract docs/contracts/P1-HAR-001.md, D-284 to D-286).
//
// The API tests/unit/test_golden_harness.cpp and the two existing golden cases are written against
// (the types, constants and signatures came first, D-226). The thresholds live in the protected
// tests/golden/tolerances.json (D-285); only kToleranceCap, the ceiling any entry may reach, lives here.
//
// One comparison routine for golden files (compareGolden). A Tolerance whose max_abs is above
// kToleranceCap (or NaN) is a StructureMismatch before any file is read (D-334). Then, per case:
//   1. Structure, exact whatever the tag: case count and name, rate, quality, note, length, latency
//      (every field the file has), decimated sample count == ceil(length / stride), hash is 16
//      lowercase hex digits, "samples" is an array of finite numbers. Any breach, an unreadable or
//      unparsable file included: StructureMismatch.
//   2. FNV-1a 64 of the float bytes equal: Match (the tolerance is not consulted).
//   3. Hash differs and `tag` equals the generating tag: SameBuildMismatch, a failure even when the
//      difference is inside the tolerance. The generating tag is the file's top level "platform" key;
//      only when the file has none, Tolerance::hashPlatform. When neither exists no tag is "the
//      generating one", so every mismatch is judged by the tolerance (documented gap 2).
//   4. Hash differs on another tag: the decimated samples (and v2 "peaks") are compared with
//      max_abs; inside (<=): ToleranceOnly (a pass that prints a WARN naming both tags and the worst
//      value), outside: OutOfTolerance. A non-finite render sample counts as an infinite difference.
//
// File formats. v1 (the two committed files): {"description", "platform", "cases":[{"name", "rate",
// "length", "latency", "quality", "note", "hash", "samples"}]}; every case field except "hash" and
// "samples" is optional ("name", "length", "latency", "quality" and "note" are checked when present).
// v2 (written for new files, makeGoldenCase(render, 2)) adds per case "stride", "peak_stride" (default
// 256) and "peaks" (max |x| per window of peak_stride samples). The reader accepts both.
//
// Tests only: allocates and does file I/O freely.

#include "engine/Json.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace km::test::golden {

/// Largest max_abs tolerances.json may hold (-60 dBFS, twice the loosest value in use). Lives here,
/// not in the json file, so editing the file cannot raise it.
inline constexpr double kToleranceCap = 1e-3;
/// Default window of the v2 "peaks" array.
inline constexpr std::size_t kDefaultPeakStride = 256;

enum class Status {
    Match,             ///< hash equal: bit identical
    ToleranceOnly,     ///< hash differs on another tag, every compared value within max_abs: a pass with a WARN
    OutOfTolerance,    ///< hash differs on another tag and a value is outside max_abs (or not finite)
    SameBuildMismatch, ///< hash differs on the generating tag: a failure whatever the size
    StructureMismatch  ///< the file and the render do not describe the same case(s), or the file is malformed
};

constexpr const char* statusName(Status s) noexcept {
    switch (s) {
    case Status::Match: return "Match";
    case Status::ToleranceOnly: return "ToleranceOnly";
    case Status::OutOfTolerance: return "OutOfTolerance";
    case Status::SameBuildMismatch: return "SameBuildMismatch";
    case Status::StructureMismatch: return "StructureMismatch";
    }
    return "?";
}

/// What a test rendered for one golden case.
struct Render {
    std::string name;            ///< empty: the file's case has no name either
    double rate = 0.0;
    std::string quality;         ///< "" when the case has no quality (checked only if the file has one)
    int note = -1;               ///< -1 when the case has no note
    std::int64_t latency = -1;   ///< samples; -1 when the case has none
    std::size_t stride = 128;    ///< decimation of the stored "samples": every stride-th sample, from 0
    std::size_t peakStride = kDefaultPeakStride; ///< window of the v2 "peaks"
    std::vector<float> samples;  ///< the full render; its size is the case length
};

/// The frozen thresholds of live against reference (P4-ENG-002, D-475): the optional object
/// "equivalence":{"lsd_db":..,"peak_abs":..,"decision":"D-475","dsp_version":..}, all four required in it.
/// What the two numbers may be at most is in tests/Equivalence.h.
struct EquivalenceTolerance {
    double lsdDb = 0.0;
    double peakAbs = 0.0;
    std::string decision;        ///< heading of docs/DECISIONS.md that records the calibration
    std::int64_t dspVersion = 0; ///< KM_DSP_VERSION it was calibrated with; a later one does not void it
};

/// The threshold set of one golden file, resolved from tolerances.json.
struct Tolerance {
    double maxAbs = 1e-4;        ///< compared with <=
    std::string hashPlatform;    ///< "" when the file has none
};

/// tests/golden/tolerances.json: {"format":"kicksmachine.golden_tolerances","version":1,
/// "default":{"max_abs":1e-4},"files":{"<name>.json":{"max_abs":..,"hash_platform":".."}}}.
struct Tolerances {
    bool ok = false;
    std::string error;                       ///< why the load was refused ("" when ok)
    Tolerance defaults;                      ///< what a file without an entry gets
    std::map<std::string, Tolerance> files;  ///< by golden file name (no directory)
    std::optional<EquivalenceTolerance> equivalence; ///< nothing until the freeze of D-475
    /// The entry of `fileName` (a bare name such as "reference_renderer_default.json"), else defaults.
    [[nodiscard]] Tolerance forFile(std::string_view fileName) const;
};

struct Verdict {
    Status status = Status::StructureMismatch; ///< the most severe case: Match < ToleranceOnly < OutOfTolerance < SameBuildMismatch < StructureMismatch
    double worstAbs = 0.0;                     ///< largest |render - golden| over the compared values (infinity for a non-finite render)
    std::int64_t worstIndex = -1;              ///< sample index of worstAbs in the render (for SameBuildMismatch: the index of the first decimated sample that differs, else of the first differing float if known, else -1)
    std::string message;                       ///< human readable; names both tags for ToleranceOnly and the index for mismatches
    std::vector<Status> cases;                 ///< one entry per case of the file (a single StructureMismatch when the file or case count is wrong)
    [[nodiscard]] bool passed() const noexcept { return status == Status::Match || status == Status::ToleranceOnly; }
};

struct GoldenCase {
    std::string name;
    double rate = 0.0;
    std::int64_t length = -1;   ///< -1: the file has no "length"
    std::int64_t latency = -1;  ///< -1: none
    std::string quality;        ///< "": none
    int note = -1;              ///< -1: none
    std::string hash;           ///< 16 lowercase hex digits
    std::vector<float> samples; ///< every `stride`-th sample
    std::size_t stride = 0;     ///< 0: not stored (v1)
    std::size_t peakStride = 0; ///< 0: no peaks (v1)
    std::vector<float> peaks;   ///< v2 only
};

struct GoldenFile {
    std::string description;
    std::string platform;       ///< generating tag; "" writes no "platform" key
    std::vector<GoldenCase> cases;
};

/// FNV-1a 64 offset basis of every committed golden hash: 1469598103934665603. It is the standard
/// basis 14695981039346656037 with its last digit lost (the loops of the P1-ENG-003 and P1-ENG-004
/// tests that made the committed files); the files stay valid only with it, so it is kept (D-300).
inline constexpr std::uint64_t kFnvGoldenBasis = 1469598103934665603ull;
/// The published FNV-1a 64 offset basis (0xcbf29ce484222325), for the reference vectors.
inline constexpr std::uint64_t kFnvStandardBasis = 14695981039346656037ull;

inline std::string fnv1a64Hex(const std::vector<float>& x);

namespace detail {

namespace json = km::engine::json;

inline bool readAll(const std::filesystem::path& path, std::string& out, std::string& error) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        error = "not a readable file: " + path.string();
        return false;
    }
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        error = "cannot open " + path.string();
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    if (f.bad()) {
        error = "cannot read " + path.string();
        return false;
    }
    return true;
}

/// Parses `text` strictly: valid JSON, no duplicate key. Returns "" or the reason.
inline std::string parseStrict(std::string_view text, json::Value& root) {
    json::ParseOptions strict;
    strict.rejectDuplicateKeys = true;
    const auto r = json::parse(text, root, strict);
    if (!r.ok) return "invalid JSON at byte " + std::to_string(r.offset) + ": " + r.error;
    return {};
}

inline bool isHash(const std::string& s) {
    if (s.size() != 16) return false;
    return std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

/// A JSON number that is a whole number in [lo, hi].
inline bool wholeNumber(const json::Value& v, double lo, double hi, std::int64_t& out) {
    if (!v.isNumber()) return false;
    const double d = v.asNumber();
    if (!std::isfinite(d) || d != std::floor(d) || d < lo || d > hi) return false;
    out = static_cast<std::int64_t>(d);
    return true;
}

/// An array of numbers that are finite as floats (the form the samples are stored and compared in).
inline bool floatArray(const json::Value& v, std::vector<float>& out) {
    if (!v.isArray()) return false;
    out.clear();
    out.reserve(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) {
        const json::Value& e = v.at(i);
        if (!e.isNumber()) return false;
        const double d = e.asNumber();
        if (!std::isfinite(d) || std::fabs(d) > static_cast<double>(std::numeric_limits<float>::max())) return false;
        out.push_back(static_cast<float>(d));
    }
    return true;
}

inline std::size_t ceilDiv(std::size_t n, std::size_t d) { return d == 0 ? 0 : (n + d - 1) / d; }

/// A float as JSON text that reads back bit exactly (shortest round-trip form; -0 keeps its sign).
/// A non-finite value is written as an out-of-range literal the reader refuses, never as a number
/// that would read back as something else.
inline std::string floatText(float f) {
    if (std::isnan(f)) return "NaN";
    if (std::isinf(f)) return f > 0 ? "1e999" : "-1e999";
    if (f == 0.0f) return std::signbit(f) ? "-0.0" : "0";
    return json::formatFloat(f);
}

inline std::string quote(const std::string& s) {
    std::string out = "\"";
    for (const char c : s) {
        const auto u = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (u < 0x20) {
            char b[8];
            std::snprintf(b, sizeof b, "\\u%04x", u);
            out += b;
        } else {
            out += c;
        }
    }
    return out + "\"";
}

inline std::string floatArrayText(const std::vector<float>& x) {
    std::string s = "[";
    for (std::size_t i = 0; i < x.size(); ++i) {
        if (i) s += ',';
        s += floatText(x[i]);
    }
    return s + "]";
}

inline bool known(const std::string& key, std::initializer_list<const char*> keys) {
    return std::any_of(keys.begin(), keys.end(), [&](const char* k) { return key == k; });
}

/// One case of a golden file; "" or the reason it is malformed.
inline std::string readCase(const json::Value& c, GoldenCase& out) {
    if (!c.isObject()) return "a case is not an object";
    for (std::size_t i = 0; i < c.size(); ++i)
        if (!known(c.keyAt(i), {"name", "id", "rate", "length", "latency", "quality", "note", "dsp_version", "hash", "samples", "stride",
                                "peak_stride", "peaks"}))
            return "unknown case key \"" + c.keyAt(i) + "\"";
    out = GoldenCase{};
    if (const auto* v = c.get("name")) {
        if (!v->isString()) return "\"name\" is not a string";
        out.name = v->asString();
    }
    const auto* rate = c.get("rate");
    if (!rate || !rate->isNumber() || !std::isfinite(rate->asNumber()) || !(rate->asNumber() > 0.0))
        return "\"rate\" is missing or not a positive number";
    out.rate = rate->asNumber();
    if (const auto* v = c.get("length"); v && !wholeNumber(*v, 1.0, 4.0e9, out.length)) return "\"length\" is not a positive whole number";
    if (const auto* v = c.get("latency"); v && !wholeNumber(*v, 0.0, 4.0e9, out.latency)) return "\"latency\" is not a whole number >= 0";
    if (const auto* v = c.get("quality")) {
        if (!v->isString()) return "\"quality\" is not a string";
        out.quality = v->asString();
    }
    if (const auto* v = c.get("note")) {
        std::int64_t n = 0;
        if (!wholeNumber(*v, 0.0, 127.0, n)) return "\"note\" is not a MIDI note 0 to 127";
        out.note = static_cast<int>(n);
    }
    const auto* hash = c.get("hash");
    if (!hash || !hash->isString() || !isHash(hash->asString())) return "\"hash\" is not 16 lowercase hex digits";
    out.hash = hash->asString();
    const auto* samples = c.get("samples");
    if (!samples || !floatArray(*samples, out.samples) || out.samples.empty())
        return "\"samples\" is not a non-empty array of finite numbers";
    if (const auto* v = c.get("stride")) {
        std::int64_t s = 0;
        if (!wholeNumber(*v, 1.0, 1.0e9, s)) return "\"stride\" is not a positive whole number";
        out.stride = static_cast<std::size_t>(s);
    }
    const auto* peaks = c.get("peaks");
    if (const auto* v = c.get("peak_stride")) {
        std::int64_t s = 0;
        if (!wholeNumber(*v, 1.0, 1.0e9, s)) return "\"peak_stride\" is not a positive whole number";
        out.peakStride = static_cast<std::size_t>(s);
    } else if (peaks) {
        out.peakStride = kDefaultPeakStride;
    }
    if (peaks && (!floatArray(*peaks, out.peaks) || out.peaks.empty())) return "\"peaks\" is not a non-empty array of finite numbers";
    if (out.peakStride > 0 && out.peaks.empty()) return "\"peak_stride\" without \"peaks\"";
    // Self-consistency of what the case states.
    if (out.length >= 0) {
        const auto n = static_cast<std::size_t>(out.length);
        if (out.samples.size() > n) return "more stored samples than \"length\"";
        if (out.stride > 0 && out.samples.size() != ceilDiv(n, out.stride))
            return "stored sample count " + std::to_string(out.samples.size()) + " is not ceil(length / stride) = " +
                   std::to_string(ceilDiv(n, out.stride));
        if (!out.peaks.empty() && out.peaks.size() != ceilDiv(n, out.peakStride))
            return "peak count " + std::to_string(out.peaks.size()) + " is not ceil(length / peak_stride) = " +
                   std::to_string(ceilDiv(n, out.peakStride));
    }
    return {};
}

/// The largest |x| of each window of `stride` samples.
inline std::vector<float> peaksOf(const std::vector<float>& x, std::size_t stride) {
    std::vector<float> p;
    if (stride == 0) return p;
    for (std::size_t i = 0; i < x.size(); i += stride) {
        float m = 0.0f;
        for (std::size_t k = i; k < std::min(i + stride, x.size()); ++k) m = std::max(m, std::fabs(x[k]));
        p.push_back(m);
    }
    return p;
}

struct CaseResult {
    Status status = Status::StructureMismatch;
    double worstAbs = 0.0;
    std::int64_t worstIndex = -1;
    std::string message;
};

inline std::string numText(double d) {
    char b[48];
    std::snprintf(b, sizeof b, "%.6g", d);
    return b;
}

inline CaseResult compareCase(const GoldenCase& c, const Render& r, const std::string& tag, const std::string& generating,
                              const Tolerance& tol) {
    CaseResult out;
    const std::size_t n = r.samples.size();
    auto structure = [&](const std::string& why) {
        out.status = Status::StructureMismatch;
        out.message = why;
        return out;
    };
    // 1. Structure, exact on any tag.
    if (n == 0) return structure("the render is empty");
    if (!c.name.empty() && c.name != r.name) return structure("name \"" + r.name + "\" is not the golden \"" + c.name + "\"");
    if (c.rate != r.rate) return structure("rate " + numText(r.rate) + " is not the golden " + numText(c.rate));
    if (!c.quality.empty() && c.quality != r.quality) return structure("quality \"" + r.quality + "\" is not the golden \"" + c.quality + "\"");
    if (c.note >= 0 && c.note != r.note) return structure("note " + std::to_string(r.note) + " is not the golden " + std::to_string(c.note));
    if (c.latency >= 0 && c.latency != r.latency)
        return structure("latency " + std::to_string(r.latency) + " is not the golden " + std::to_string(c.latency));
    if (c.length >= 0 && static_cast<std::size_t>(c.length) != n)
        return structure("length " + std::to_string(n) + " is not the golden " + std::to_string(c.length));
    if (r.stride == 0) return structure("the render's stride is 0");
    if (c.stride > 0 && c.stride != r.stride)
        return structure("stride " + std::to_string(r.stride) + " is not the golden " + std::to_string(c.stride));
    if (c.samples.size() != ceilDiv(n, r.stride))
        return structure("the golden holds " + std::to_string(c.samples.size()) + " stored samples, the render needs ceil(" +
                         std::to_string(n) + " / " + std::to_string(r.stride) + ") = " + std::to_string(ceilDiv(n, r.stride)));
    if (!c.peaks.empty() && c.peaks.size() != ceilDiv(n, c.peakStride))
        return structure("the golden holds " + std::to_string(c.peaks.size()) + " peaks, the render needs " +
                         std::to_string(ceilDiv(n, c.peakStride)));

    // 2. The hash of every sample.
    const std::string hash = fnv1a64Hex(r.samples);
    if (hash == c.hash) {
        out.status = Status::Match;
        out.message = "match";
        return out;
    }

    // The difference, measured on every tag: a non-finite sample anywhere is an infinite difference;
    // then every stored sample and (v2) every window peak. NaN never compares smaller: it is found first.
    std::int64_t firstStoredDiff = -1;
    for (std::size_t i = 0; i < n; ++i)
        if (!std::isfinite(r.samples[i])) {
            out.worstAbs = std::numeric_limits<double>::infinity();
            out.worstIndex = static_cast<std::int64_t>(i);
            break;
        }
    for (std::size_t k = 0; k < c.samples.size(); ++k) {
        const std::size_t i = k * r.stride;
        const float a = r.samples[i], b = c.samples[k];
        if (firstStoredDiff < 0 && std::memcmp(&a, &b, sizeof a) != 0) firstStoredDiff = static_cast<std::int64_t>(i);
        const double d = std::fabs(static_cast<double>(a) - static_cast<double>(b));
        if (std::isfinite(out.worstAbs) && d > out.worstAbs) {
            out.worstAbs = d;
            out.worstIndex = static_cast<std::int64_t>(i);
        }
    }
    if (!c.peaks.empty()) {
        const std::vector<float> p = peaksOf(r.samples, c.peakStride);
        for (std::size_t w = 0; w < p.size(); ++w) {
            const double d = std::fabs(static_cast<double>(p[w]) - static_cast<double>(c.peaks[w]));
            if (std::isfinite(out.worstAbs) && d > out.worstAbs) {
                out.worstAbs = d;
                std::size_t at = w * c.peakStride;
                for (std::size_t k = at; k < std::min(at + c.peakStride, n); ++k)
                    if (std::fabs(r.samples[k]) == p[w]) {
                        at = k;
                        break;
                    }
                out.worstIndex = static_cast<std::int64_t>(at);
            }
        }
    }

    // 3. Same build: bit identity is the rule, whatever the size of the difference (D-284).
    if (!generating.empty() && tag == generating) {
        out.status = Status::SameBuildMismatch;
        out.worstIndex = firstStoredDiff >= 0 ? firstStoredDiff : (std::isinf(out.worstAbs) ? out.worstIndex : -1);
        out.message = "hash " + hash + " is not the golden " + c.hash + " on the generating platform " + tag +
                      (out.worstIndex >= 0 ? "; first differing sample at index " + std::to_string(out.worstIndex)
                                           : "; every stored sample is equal, the difference is between them") +
                      "; worst stored difference " + numText(out.worstAbs);
        return out;
    }
    // 4. Another platform: the tolerance decides.
    const std::string where = "worst difference " + numText(out.worstAbs) +
                              (out.worstIndex >= 0 ? " at sample " + std::to_string(out.worstIndex) : std::string()) + ", max_abs " +
                              numText(tol.maxAbs);
    const std::string tags = "hash differs on " + (tag.empty() ? std::string("<no tag>") : tag) + " (golden generated on " +
                             (generating.empty() ? std::string("an unrecorded platform") : generating) + ")";
    if (out.worstAbs <= tol.maxAbs) {
        out.status = Status::ToleranceOnly;
        out.message = "WARN: " + tags + ", inside the tolerance: " + where;
    } else {
        out.status = Status::OutOfTolerance;
        out.message = tags + ", outside the tolerance: " + where;
    }
    return out;
}

inline Tolerance readTolerance(const json::Value& v, bool allowPlatform, std::string& error) {
    Tolerance t;
    if (!v.isObject()) {
        error = "a tolerance entry is not an object";
        return t;
    }
    for (std::size_t i = 0; i < v.size(); ++i) {
        const std::string& k = v.keyAt(i);
        if (k != "max_abs" && !(allowPlatform && k == "hash_platform")) {
            error = "unknown key \"" + k + "\" in a tolerance entry";
            return t;
        }
    }
    const auto* m = v.get("max_abs");
    if (!m || !m->isNumber()) {
        error = "\"max_abs\" is missing or not a number";
        return t;
    }
    const double d = m->asNumber();
    if (!std::isfinite(d) || !(d > 0.0) || d > kToleranceCap) {
        error = "\"max_abs\" " + numText(d) + " is outside (0, " + numText(kToleranceCap) + "]";
        return t;
    }
    t.maxAbs = d;
    if (const auto* p = v.get("hash_platform")) {
        if (!p->isString() || p->asString().empty()) {
            error = "\"hash_platform\" is not a non-empty string";
            return t;
        }
        t.hashPlatform = p->asString();
    }
    return t;
}

inline EquivalenceTolerance readEquivalence(const json::Value& v, std::string& error) {
    EquivalenceTolerance t;
    if (!v.isObject()) {
        error = "not an object";
        return t;
    }
    for (std::size_t i = 0; i < v.size(); ++i)
        if (!known(v.keyAt(i), {"lsd_db", "peak_abs", "decision", "dsp_version"})) {
            error = "unknown key \"" + v.keyAt(i) + "\"";
            return t;
        }
    for (const auto& [key, out] : {std::pair{"lsd_db", &t.lsdDb}, std::pair{"peak_abs", &t.peakAbs}}) {
        const auto* n = v.get(key);
        if (!n || !n->isNumber() || !std::isfinite(n->asNumber()) || n->asNumber() <= 0.0) {
            error = std::string("\"") + key + "\" must be a number above 0";
            return t;
        }
        *out = n->asNumber();
    }
    const auto* d = v.get("decision");
    if (d && d->isString()) t.decision = d->asString();
    if (t.decision.size() < 3 || t.decision.compare(0, 2, "D-") != 0 ||
        t.decision.find_first_not_of("0123456789", 2) != std::string::npos) {
        error = "\"decision\" must be a decision id such as \"D-475\"";
        return t;
    }
    const auto* n = v.get("dsp_version");
    if (!n || !wholeNumber(*n, 1.0, 1e6, t.dspVersion)) error = "\"dsp_version\" must be a whole number from 1";
    return t;
}

} // namespace detail

/// "windows-x64-clang", "linux-arm64-gcc", "macos-x64-clang": OS, architecture and compiler of this
/// build. The one definition; the two existing golden tests move onto it.
inline std::string platformTag() {
#if defined(_WIN32)
    std::string tag = "windows";
#elif defined(__APPLE__)
    std::string tag = "macos";
#else
    std::string tag = "linux";
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
    tag += "-arm64";
#else
    tag += "-x64";
#endif
#if defined(__clang__)
    tag += "-clang";
#elif defined(_MSC_VER)
    tag += "-msvc";
#else
    tag += "-gcc";
#endif
    return tag;
}

/// FNV-1a 64 from `basis` as 16 lowercase hex digits; prime 1099511628211.
inline std::string fnv1a64Hex(const void* data, std::size_t bytes, std::uint64_t basis) {
    std::uint64_t h = basis;
    const auto* p = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < bytes; ++i) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
    return text;
}
/// FNV-1a 64 as 16 lowercase hex digits, offset basis kFnvGoldenBasis (1469598103934665603), prime
/// 1099511628211: the hash the golden files hold.
inline std::string fnv1a64Hex(const void* data, std::size_t bytes) { return fnv1a64Hex(data, bytes, kFnvGoldenBasis); }
/// The same over the little-endian bytes of the floats (what the committed files hold).
inline std::string fnv1a64Hex(const std::vector<float>& x) {
    std::uint64_t h = kFnvGoldenBasis;
    for (const float f : x) {
        std::uint32_t b = 0;
        std::memcpy(&b, &f, sizeof b);
        for (int i = 0; i < 4; ++i) {
            h ^= (b >> (8 * i)) & 0xFFu;
            h *= 1099511628211ull;
        }
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
    return text;
}

/// Parses tolerances.json text. Refuses (ok false, error set): not JSON, trailing text, a duplicate
/// key at any level, a wrong "format" or "version" (only 1), an unknown key at any level, a
/// max_abs that is not a finite JSON number, at most 0 or above kToleranceCap, a hash_platform that
/// is not a string, "files" not an object.
inline Tolerances parseTolerances(std::string_view text) {
    Tolerances t;
    auto refuse = [&](std::string why) {
        Tolerances bad;
        bad.error = std::move(why);
        return bad;
    };
    detail::json::Value root;
    if (auto e = detail::parseStrict(text, root); !e.empty()) return refuse(e);
    if (!root.isObject()) return refuse("tolerances.json is not a JSON object");
    for (std::size_t i = 0; i < root.size(); ++i)
        if (!detail::known(root.keyAt(i), {"format", "version", "default", "files", "equivalence"}))
            return refuse("unknown top level key \"" + root.keyAt(i) + "\"");
    const auto* format = root.get("format");
    if (!format || !format->isString() || format->asString() != "kicksmachine.golden_tolerances")
        return refuse("\"format\" must be \"kicksmachine.golden_tolerances\"");
    const auto* version = root.get("version");
    if (!version || !version->isNumber() || version->asNumber() != 1.0) return refuse("\"version\" must be the number 1");
    const auto* def = root.get("default");
    if (!def) return refuse("\"default\" is missing");
    std::string error;
    t.defaults = detail::readTolerance(*def, false, error);
    if (!error.empty()) return refuse("default: " + error);
    if (const auto* files = root.get("files")) {
        if (!files->isObject()) return refuse("\"files\" is not an object");
        for (std::size_t i = 0; i < files->size(); ++i) {
            const std::string& name = files->keyAt(i);
            if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos)
                return refuse("file entry \"" + name + "\" is not a bare file name");
            const Tolerance one = detail::readTolerance(files->valueAt(i), true, error);
            if (!error.empty()) return refuse("files." + name + ": " + error);
            t.files[name] = one;
        }
    }
    if (const auto* e = root.get("equivalence")) {
        t.equivalence = detail::readEquivalence(*e, error);
        if (!error.empty()) return refuse("equivalence: " + error);
    }
    t.ok = true;
    return t;
}
/// parseTolerances over a file; a missing or unreadable file is ok false.
inline Tolerances loadTolerancesFile(const std::filesystem::path& path) {
    std::string text, error;
    if (!detail::readAll(path, text, error)) {
        Tolerances bad;
        bad.error = error;
        return bad;
    }
    Tolerances t = parseTolerances(text);
    if (!t.ok) t.error = path.filename().string() + ": " + t.error;
    return t;
}
inline Tolerance Tolerances::forFile(std::string_view fileName) const {
    const auto it = files.find(std::string(fileName));
    return it != files.end() ? it->second : defaults;
}

/// Builds the stored form of a render: hash, every render.stride-th sample, length, rate and the
/// optional fields the render states. version 2 also fills stride, peakStride and peaks; version 1
/// leaves them empty (and the file then holds no "stride", "peak_stride" or "peaks").
inline GoldenCase makeGoldenCase(const Render& render, int version = 2) {
    GoldenCase c;
    c.name = render.name;
    c.rate = render.rate;
    c.length = static_cast<std::int64_t>(render.samples.size());
    c.latency = render.latency;
    c.quality = render.quality;
    c.note = render.note;
    c.hash = fnv1a64Hex(render.samples);
    const std::size_t stride = std::max<std::size_t>(1, render.stride);
    for (std::size_t i = 0; i < render.samples.size(); i += stride) c.samples.push_back(render.samples[i]);
    if (version >= 2) {
        c.stride = stride;
        c.peakStride = render.peakStride > 0 ? render.peakStride : kDefaultPeakStride;
        c.peaks = detail::peaksOf(render.samples, c.peakStride);
    }
    return c;
}

/// Writes `file` as JSON. Returns "" on success, else the reason. Refuses an existing path (and never
/// replaces it) unless `regenVar` names an environment variable that is set (non-empty);
/// `regenVar == nullptr` means never. The write is atomic (temp file in the same directory, rename).
inline std::string writeGoldenFile(const std::filesystem::path& path, const GoldenFile& file, const char* regenVar = nullptr) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (fs::exists(path, ec)) {
        const char* v = regenVar ? std::getenv(regenVar) : nullptr;
        if (!v || !*v)
            return "refusing to replace the existing golden file " + path.string() +
                   (regenVar ? std::string(" (set ") + regenVar + " to regenerate it)" : std::string());
        if (!fs::is_regular_file(path, ec)) return "not a regular file: " + path.string();
    }
    const fs::path dir = path.has_parent_path() ? path.parent_path() : fs::path(".");
    if (!fs::is_directory(dir, ec)) return "no such directory: " + dir.string();

    std::string s = "{\n";
    s += "  \"description\": " + detail::quote(file.description);
    if (!file.platform.empty()) s += ",\n  \"platform\": " + detail::quote(file.platform);
    s += ",\n  \"cases\": [";
    for (std::size_t i = 0; i < file.cases.size(); ++i) {
        const GoldenCase& c = file.cases[i];
        s += i ? ",\n    {" : "\n    {";
        if (!c.name.empty()) s += "\"name\": " + detail::quote(c.name) + ", ";
        s += "\"rate\": " + detail::json::formatNumber(c.rate);
        if (c.length >= 0) s += ", \"length\": " + std::to_string(c.length);
        if (c.latency >= 0) s += ", \"latency\": " + std::to_string(c.latency);
        if (!c.quality.empty()) s += ", \"quality\": " + detail::quote(c.quality);
        if (c.note >= 0) s += ", \"note\": " + std::to_string(c.note);
        s += ", \"hash\": " + detail::quote(c.hash);
        if (c.stride > 0) s += ", \"stride\": " + std::to_string(c.stride);
        if (c.peakStride > 0) {
            s += ", \"peak_stride\": " + std::to_string(c.peakStride);
            s += ",\n     \"peaks\": " + detail::floatArrayText(c.peaks);
        }
        s += ",\n     \"samples\": " + detail::floatArrayText(c.samples) + "}";
    }
    s += "\n  ]\n}\n";

    fs::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return "cannot create " + tmp.string();
        f.write(s.data(), static_cast<std::streamsize>(s.size()));
        f.flush();
        if (!f) {
            f.close();
            fs::remove(tmp, ec);
            return "cannot write " + tmp.string();
        }
    }
    fs::rename(tmp, path, ec);
    if (ec) {
        std::error_code ignored;
        fs::remove(tmp, ignored);
        return "cannot replace " + path.string() + ": " + ec.message();
    }
    return {};
}
/// Reads a v1 or v2 file. Returns "" on success, else the reason (the structure rules above apply).
inline std::string readGoldenFile(const std::filesystem::path& path, GoldenFile& out) {
    out = GoldenFile{};
    std::string text, error;
    if (!detail::readAll(path, text, error)) return error;
    detail::json::Value root;
    if (auto e = detail::parseStrict(text, root); !e.empty()) return e;
    if (!root.isObject()) return "a golden file is a JSON object";
    for (std::size_t i = 0; i < root.size(); ++i)
        if (!detail::known(root.keyAt(i), {"description", "platform", "cases", "format", "version"}))
            return "unknown top level key \"" + root.keyAt(i) + "\"";
    if (const auto* d = root.get("description")) {
        if (!d->isString()) return "\"description\" is not a string";
        out.description = d->asString();
    }
    if (const auto* p = root.get("platform")) {
        if (!p->isString()) return "\"platform\" is not a string";
        out.platform = p->asString();
    }
    const auto* cases = root.get("cases");
    if (!cases || !cases->isArray() || cases->size() == 0) return "\"cases\" is missing or not a non-empty array";
    for (std::size_t i = 0; i < cases->size(); ++i) {
        GoldenCase c;
        if (auto e = detail::readCase(cases->at(i), c); !e.empty()) {
            out = GoldenFile{};
            return "case " + std::to_string(i) + ": " + e;
        }
        out.cases.push_back(std::move(c));
    }
    return {};
}

/// The render-independent structure check of one file ("" when well formed, else the first problem):
/// parses, has a non-empty "cases" array, every case has a positive "rate", a 16 lowercase hex digit
/// "hash", a non-empty array of finite numbers as "samples", "peaks" (if any) finite and consistent
/// with length and peak_stride, and when length is known the sample count fits some stride (exactly
/// ceil(length / stride) for the stored "stride" of a v2 case). A v1 case stores no stride: its count
/// must be ceil(length / s) for a power of two s (1 to 65536), the strides every golden test uses.
inline std::string validateGoldenFile(const std::filesystem::path& path) {
    GoldenFile f;
    if (auto e = readGoldenFile(path, f); !e.empty()) return e;
    for (std::size_t i = 0; i < f.cases.size(); ++i) {
        const GoldenCase& c = f.cases[i];
        if (c.length < 0 || c.stride > 0) continue; // a v2 stride was checked exactly by the reader
        const auto n = static_cast<std::size_t>(c.length);
        bool fits = false;
        for (std::size_t s = 1; s <= 65536 && !fits; s *= 2) fits = c.samples.size() == detail::ceilDiv(n, s);
        if (!fits)
            return "case " + std::to_string(i) + ": " + std::to_string(c.samples.size()) + " stored samples fit no power of two stride of length " +
                   std::to_string(n);
    }
    return {};
}

/// The comparison routine. `renders[i]` is compared with case i of the file at `goldenFile`; `tag` is
/// the platform tag of this run (platformTag() in the real tests, a literal in the self tests).
inline Verdict compareGolden(const std::filesystem::path& goldenFile, const std::vector<Render>& renders, const std::string& tag,
                             const Tolerance& tolerance) {
    Verdict v;
    // The cap holds here too, not only in the loader: a hand-built Tolerance cannot bypass
    // tolerances.json (D-334). NaN fails the comparison as well.
    if (!(tolerance.maxAbs <= kToleranceCap)) {
        v.status = Status::StructureMismatch;
        v.message = goldenFile.filename().string() + ": tolerance max_abs " + std::to_string(tolerance.maxAbs) + " is above the cap " +
                    std::to_string(kToleranceCap) + " (kToleranceCap)";
        v.cases = {Status::StructureMismatch};
        return v;
    }
    GoldenFile file;
    if (auto e = readGoldenFile(goldenFile, file); !e.empty()) {
        v.status = Status::StructureMismatch;
        v.message = goldenFile.filename().string() + ": " + e;
        v.cases = {Status::StructureMismatch};
        return v;
    }
    if (renders.size() != file.cases.size()) {
        v.status = Status::StructureMismatch;
        v.message = goldenFile.filename().string() + ": " + std::to_string(file.cases.size()) + " golden cases, " +
                    std::to_string(renders.size()) + " renders";
        v.cases = {Status::StructureMismatch};
        return v;
    }
    // The generating platform: the file's own key, else the tolerance entry (D-285).
    const std::string generating = file.platform.empty() ? tolerance.hashPlatform : file.platform;
    v.status = Status::Match;
    std::vector<std::string> notes;
    for (std::size_t i = 0; i < renders.size(); ++i) {
        const detail::CaseResult r = detail::compareCase(file.cases[i], renders[i], tag, generating, tolerance);
        v.cases.push_back(r.status);
        if (static_cast<int>(r.status) > static_cast<int>(v.status)) v.status = r.status;
        const bool worse = std::isinf(r.worstAbs) ? !std::isinf(v.worstAbs) : (!std::isinf(v.worstAbs) && r.worstAbs > v.worstAbs);
        if (worse || (v.worstIndex < 0 && r.worstIndex >= 0 && r.worstAbs >= v.worstAbs)) {
            v.worstAbs = r.worstAbs;
            v.worstIndex = r.worstIndex;
        }
        if (r.status != Status::Match) {
            const std::string& name = file.cases[i].name.empty() ? renders[i].name : file.cases[i].name;
            notes.push_back("case " + std::to_string(i) + (name.empty() ? std::string() : " (" + name + ")") + ": " + r.message);
        }
    }
    if (notes.empty()) {
        v.message = goldenFile.filename().string() + ": every case matches bit for bit";
    } else {
        v.message = goldenFile.filename().string() + ": " + statusName(v.status);
        for (const auto& n : notes) v.message += "\n  " + n;
    }
    return v;
}

} // namespace km::test::golden
