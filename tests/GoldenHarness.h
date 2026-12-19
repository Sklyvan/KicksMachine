#pragma once
// Golden test harness (P1-HAR-001, contract docs/contracts/P1-HAR-001.md, D-284 to D-286).
//
// THIS FILE IS A TEST-FIRST STUB. It declares the API that tests/unit/test_golden_harness.cpp and the
// two existing golden cases are written against. Types, constants and statusName() are final; every
// function below throws std::logic_error until the implementer replaces its body, so the tests fail
// at runtime with "GoldenHarness: <function> not implemented" and nothing passes by accident.
// Keep the signatures (tests are the source of truth); fill the bodies.
//
// One comparison routine for golden files (compareGolden), in this order, per case:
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

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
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

[[noreturn]] inline void notImplemented(const char* what) {
    throw std::logic_error(std::string("GoldenHarness: ") + what + " not implemented (P1-HAR-001)");
}

/// "windows-x64-clang", "linux-arm64-gcc", "macos-x64-clang": OS, architecture and compiler of this
/// build. The one definition; the two existing golden tests move onto it.
inline std::string platformTag() { notImplemented("platformTag"); }

/// FNV-1a 64 as 16 lowercase hex digits. Offset basis 1469598103934665603, prime 1099511628211.
inline std::string fnv1a64Hex(const void* data, std::size_t bytes) { (void)data; (void)bytes; notImplemented("fnv1a64Hex"); }
/// The same over the little-endian bytes of the floats (what the committed files hold).
inline std::string fnv1a64Hex(const std::vector<float>& x) { (void)x; notImplemented("fnv1a64Hex(floats)"); }

/// Parses tolerances.json text. Refuses (ok false, error set): not JSON, trailing text, a duplicate
/// key at any level, a wrong "format" or "version" (only 1), an unknown key at any level, a
/// max_abs that is not a finite JSON number, at most 0 or above kToleranceCap, a hash_platform that
/// is not a string, "files" not an object.
inline Tolerances parseTolerances(std::string_view text) { (void)text; notImplemented("parseTolerances"); }
/// parseTolerances over a file; a missing or unreadable file is ok false.
inline Tolerances loadTolerancesFile(const std::filesystem::path& path) { (void)path; notImplemented("loadTolerancesFile"); }
inline Tolerance Tolerances::forFile(std::string_view fileName) const { (void)fileName; notImplemented("Tolerances::forFile"); }

/// Builds the stored form of a render: hash, every render.stride-th sample, length, rate and the
/// optional fields the render states. version 2 also fills stride, peakStride and peaks; version 1
/// leaves them empty (and the file then holds no "stride", "peak_stride" or "peaks").
inline GoldenCase makeGoldenCase(const Render& render, int version = 2) { (void)render; (void)version; notImplemented("makeGoldenCase"); }

/// Writes `file` as JSON. Returns "" on success, else the reason. Refuses an existing path (and never
/// replaces it) unless `regenVar` names an environment variable that is set (non-empty);
/// `regenVar == nullptr` means never. The write is atomic (temp file in the same directory, rename).
inline std::string writeGoldenFile(const std::filesystem::path& path, const GoldenFile& file, const char* regenVar = nullptr) {
    (void)path; (void)file; (void)regenVar;
    notImplemented("writeGoldenFile");
}
/// Reads a v1 or v2 file. Returns "" on success, else the reason (the structure rules above apply).
inline std::string readGoldenFile(const std::filesystem::path& path, GoldenFile& out) { (void)path; (void)out; notImplemented("readGoldenFile"); }

/// The render-independent structure check of one file ("" when well formed, else the first problem):
/// parses, has a non-empty "cases" array, every case has a positive "rate", a 16 lowercase hex digit
/// "hash", a non-empty array of finite numbers as "samples", "peaks" (if any) finite and consistent
/// with length and peak_stride, and when length is known the sample count fits some stride (exactly
/// ceil(length / stride) for the stored "stride" of a v2 case).
inline std::string validateGoldenFile(const std::filesystem::path& path) { (void)path; notImplemented("validateGoldenFile"); }

/// The comparison routine. `renders[i]` is compared with case i of the file at `goldenFile`; `tag` is
/// the platform tag of this run (platformTag() in the real tests, a literal in the self tests).
inline Verdict compareGolden(const std::filesystem::path& goldenFile, const std::vector<Render>& renders, const std::string& tag,
                             const Tolerance& tolerance) {
    (void)goldenFile; (void)renders; (void)tag; (void)tolerance;
    notImplemented("compareGolden");
}

} // namespace km::test::golden
