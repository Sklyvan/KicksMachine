// P1-HAR-001: the golden test harness (contract docs/contracts/P1-HAR-001.md, D-284 to D-286).
//
// Written before the implementation (D-226) against the declared API in tests/GoldenHarness.h, whose
// functions throw "not implemented" until the implementer fills them: every case here fails at run
// time for that reason, and each assertion states what the finished harness must do.
//
// Everything runs on synthetic data in a scratch directory. The committed golden files are read
// only (the pin, the well-formedness and the existing-golden cases); nothing here writes under
// KM_GOLDEN_DIR, and the writer case checks that the directory listing did not change.
//
// Probe positions: the synthetic render has exact zeros at kProbe (a stride sample) and kBetween
// (a sample between two stride samples), so a moved value is also the exact difference, and the
// tolerance edge (<=) is tested without float rounding noise.

#include "AllocCounter.h"
#include "GoldenHarness.h"
#include "TestScratch.h"

#include "engine/Json.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#ifndef KM_GOLDEN_DIR
#error "KM_GOLDEN_DIR is defined by tests/CMakeLists.txt"
#endif

namespace fs = std::filesystem;
using namespace km::test::golden;
using Catch::Approx;

namespace {

const std::string kGen = "testos-x64-gen";     // the tag the files are "generated" on
const std::string kForeign = "testos-x64-other"; // any other platform

constexpr std::size_t kLen = 4000;
constexpr std::size_t kStride = 64;
constexpr std::size_t kProbe = 5 * kStride;      // a stride sample, exactly 0.0f in the base render
constexpr std::size_t kBetween = 5 * kStride + 3; // between two stride samples, exactly 0.0f
constexpr float kTolF = 5e-4f;
const double kTol = static_cast<double>(kTolF);

using Scratch = km::test::ScratchDir;
using km::test::EnvGuard;

Render makeRender(const std::string& name = "synthetic", std::size_t n = kLen, std::size_t stride = kStride) {
    Render r;
    r.name = name;
    r.rate = 48000.0;
    r.quality = "live";
    r.note = 41;
    r.latency = 75;
    r.stride = stride;
    r.samples.resize(n);
    for (std::size_t i = 0; i < n; ++i)
        r.samples[i] = 0.3f * std::sin(0.013f * static_cast<float>(i)) + 0.05f * std::sin(0.31f * static_cast<float>(i));
    if (kProbe < n) r.samples[kProbe] = 0.0f;
    if (kBetween < n) r.samples[kBetween] = 0.0f;
    return r;
}

Render with(Render r, std::size_t index, float value) {
    r.samples.at(index) = value;
    return r;
}

std::string readText(const fs::path& p) { return km::test::readFileBytes(p); }

void writeText(const fs::path& p, const std::string& text) { km::test::writeFileBytes(p, text); }

std::string num(double v) {
    char b[48];
    std::snprintf(b, sizeof b, "%.9g", v);
    return b;
}

/// Renders the stored form of one case as v1 JSON text, by hand (independent of the writer), with
/// overrides for the malformed variants. An empty override string keeps the honest value.
struct TextOptions {
    std::string hash;        // override of the hash string (without quotes); "" honest
    std::string samples;     // override of the samples JSON value; "" honest decimated array
    std::string rate;        // override of the rate JSON value
    bool length = true;
    bool latency = true;
    bool quality = true;
    bool note = true;
    bool name = true;
};

std::string caseText(const Render& r, const TextOptions& o = {}) {
    std::string dec = "[";
    for (std::size_t i = 0; i < r.samples.size(); i += r.stride) dec += (i ? "," : "") + num(static_cast<double>(r.samples[i]));
    dec += "]";
    std::string s = "{";
    if (o.name && !r.name.empty()) s += "\"name\":\"" + r.name + "\",";
    s += "\"rate\":" + (o.rate.empty() ? num(r.rate) : o.rate) + ",";
    if (o.length) s += "\"length\":" + std::to_string(r.samples.size()) + ",";
    if (o.latency && r.latency >= 0) s += "\"latency\":" + std::to_string(r.latency) + ",";
    if (o.quality && !r.quality.empty()) s += "\"quality\":\"" + r.quality + "\",";
    if (o.note && r.note >= 0) s += "\"note\":" + std::to_string(r.note) + ",";
    s += "\"hash\":" + (o.hash.empty() ? "\"" + fnv1a64Hex(r.samples) + "\"" : o.hash) + ",";
    s += "\"samples\":" + (o.samples.empty() ? dec : o.samples) + "}";
    return s;
}

std::string fileText(const std::vector<std::string>& cases, const std::string& platform = kGen) {
    std::string s = "{\"description\":\"synthetic\",";
    if (!platform.empty()) s += "\"platform\":\"" + platform + "\",";
    s += "\"cases\":[";
    for (std::size_t i = 0; i < cases.size(); ++i) s += (i ? "," : "") + cases[i];
    return s + "]}";
}

/// A v1 file by hand, then through compareGolden.
fs::path v1File(const Scratch& d, const std::vector<Render>& renders, const std::string& platform = kGen, const std::string& name = "g.json") {
    std::vector<std::string> cases;
    for (const auto& r : renders) cases.push_back(caseText(r));
    writeText(d / name, fileText(cases, platform));
    return d / name;
}

/// A v2 file through the harness's own writer (makeGoldenCase and writeGoldenFile).
fs::path v2File(const Scratch& d, const std::vector<Render>& renders, const std::string& platform = kGen, const std::string& name = "g2.json") {
    GoldenFile f;
    f.description = "synthetic v2";
    f.platform = platform;
    for (const auto& r : renders) f.cases.push_back(makeGoldenCase(r, 2));
    const std::string err = writeGoldenFile(d / name, f);
    INFO("writeGoldenFile: " << err);
    REQUIRE(err.empty());
    return d / name;
}

Verdict cmp(const fs::path& file, const std::vector<Render>& renders, const std::string& tag, double tol = kTol) {
    Tolerance t;
    t.maxAbs = tol;
    return compareGolden(file, renders, tag, t);
}

#define REQUIRE_STATUS(verdict, expected)                                                                           \
    do {                                                                                                           \
        const Verdict v_ = (verdict);                                                                              \
        INFO("verdict " << statusName(v_.status) << " worstAbs " << v_.worstAbs << " index " << v_.worstIndex     \
                        << " message: " << v_.message);                                                            \
        REQUIRE(v_.status == (expected));                                                                          \
    } while (0)

} // namespace

// ------------------------------------------------------------------------------------------ hash

TEST_CASE("FNV-1a 64 matches the published vectors and hashes the little-endian float bytes", "[p1-har-001][fast]") {
    // The published vectors pin the algorithm (the same loop, from the standard offset basis).
    CHECK(fnv1a64Hex("", 0, kFnvStandardBasis) == "cbf29ce484222325");
    CHECK(fnv1a64Hex("a", 1, kFnvStandardBasis) == "af63dc4c8601ec8c");
    CHECK(fnv1a64Hex("foobar", 6, kFnvStandardBasis) == "85944171f73967e8");
    // The golden hash starts from the basis the committed files were made with, 1469598103934665603
    // (the standard one with its last digit lost, D-300): with the standard basis no committed hash
    // would ever match. The empty input is the basis itself.
    CHECK(kFnvStandardBasis == 0xcbf29ce484222325ull);
    CHECK(kFnvGoldenBasis == 1469598103934665603ull);
    CHECK(fnv1a64Hex("", 0) == "14650fb0739d0383");
    CHECK(fnv1a64Hex(std::vector<float>{}) == "14650fb0739d0383");
    CHECK(fnv1a64Hex("a", 1) != fnv1a64Hex("a", 1, kFnvStandardBasis));

    // The float form is the byte form of the same memory, and the committed files depend on it: an
    // independent FNV loop over the 4 bytes of each float (the loop the existing tests used).
    const std::vector<float> x{0.0f, -0.0f, 1.0f, 0.1f, 123456.789f, std::numeric_limits<float>::denorm_min()};
    std::uint64_t h = 1469598103934665603ull;
    for (const float f : x) {
        std::uint32_t b = 0;
        std::memcpy(&b, &f, 4);
        for (int i = 0; i < 4; ++i) {
            h ^= (b >> (8 * i)) & 0xFFu;
            h *= 1099511628211ull;
        }
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
    CHECK(fnv1a64Hex(x) == text);
    CHECK(fnv1a64Hex(x.data(), x.size() * sizeof(float)) == text);
    // Bit level: +0.0 and -0.0 are different inputs.
    CHECK(fnv1a64Hex(std::vector<float>{0.0f}) != fnv1a64Hex(std::vector<float>{-0.0f}));
}

TEST_CASE("platformTag names the OS, the architecture and the compiler of this build", "[p1-har-001][fast]") {
#if defined(_WIN32)
    const char* os = "windows";
#elif defined(__APPLE__)
    const char* os = "macos";
#else
    const char* os = "linux";
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
    const char* arch = "arm64";
#else
    const char* arch = "x64";
#endif
#if defined(__clang__)
    const char* cc = "clang";
#elif defined(_MSC_VER)
    const char* cc = "msvc";
#else
    const char* cc = "gcc";
#endif
    CHECK(platformTag() == std::string(os) + "-" + arch + "-" + cc);
}

// ------------------------------------------------------------------- the comparison rules

TEST_CASE("an identical render is a Match on every tag, before the tolerance is consulted", "[p1-har-001][fast]") {
    Scratch d;
    const Render r = makeRender();
    for (const bool v2 : {false, true}) {
        INFO("file " << (v2 ? "v2" : "v1"));
        const fs::path f = v2 ? v2File(d, {r}) : v1File(d, {r});
        for (const std::string& tag : {kGen, kForeign}) {
            INFO("tag " << tag);
            // Even a tolerance of exactly nothing: a hash that matches never looks at it.
            const Verdict v = cmp(f, {r}, tag, 0.0);
            REQUIRE_STATUS(v, Status::Match);
            CHECK(v.passed());
            CHECK(v.worstAbs == 0.0);
            REQUIRE(v.cases.size() == 1);
            CHECK(v.cases[0] == Status::Match);
        }
    }
}

TEST_CASE("on another platform a mismatch passes only inside the tolerance", "[p1-har-001][fast]") {
    Scratch d;
    const Render base = makeRender();
    const fs::path f = v1File(d, {base});

    SECTION("a stride sample moved by 0.5, 1.0 and 1.01 times the tolerance, both signs") {
        struct Step {
            float factor;
            Status expected;
        };
        const Step steps[] = {{0.5f, Status::ToleranceOnly}, {1.0f, Status::ToleranceOnly}, {1.01f, Status::OutOfTolerance}};
        for (const float sign : {1.0f, -1.0f})
            for (const auto& s : steps) {
                const float moved = sign * kTolF * s.factor;
                INFO("moved by " << moved << " (factor " << s.factor << ")");
                const Verdict v = cmp(f, {with(base, kProbe, moved)}, kForeign);
                REQUIRE_STATUS(v, s.expected);
                CHECK(v.passed() == (s.expected == Status::ToleranceOnly));
                CHECK(v.worstAbs == Approx(std::fabs(static_cast<double>(moved))).margin(1e-12));
                CHECK(v.worstIndex == static_cast<std::int64_t>(kProbe));
            }
    }
    SECTION("a ToleranceOnly pass names both platforms in its message") {
        const Verdict v = cmp(f, {with(base, kProbe, kTolF * 0.5f)}, kForeign);
        REQUIRE_STATUS(v, Status::ToleranceOnly);
        CHECK(v.message.find(kForeign) != std::string::npos);
        CHECK(v.message.find(kGen) != std::string::npos);
    }
    SECTION("a one ulp edit at a stride sample") {
        const float up = std::nextafter(base.samples[3 * kStride], 1.0f);
        const Verdict v = cmp(f, {with(base, 3 * kStride, up)}, kForeign);
        REQUIRE_STATUS(v, Status::ToleranceOnly);
        CHECK(v.worstAbs > 0.0);
        CHECK(v.worstAbs < 1e-6);
        const float down = std::nextafter(base.samples[3 * kStride], -1.0f);
        REQUIRE_STATUS(cmp(f, {with(base, 3 * kStride, down)}, kForeign), Status::ToleranceOnly);
    }
    SECTION("a one ulp edit between stride samples: only the hash sees it, and the tolerance forgives it") {
        const float up = std::nextafter(base.samples[kBetween + 1], 1.0f);
        const Verdict v = cmp(f, {with(base, kBetween + 1, up)}, kForeign);
        REQUIRE_STATUS(v, Status::ToleranceOnly);
        CHECK(v.worstAbs == 0.0);
    }
    SECTION("-0.0 for +0.0 is a different hash but the same value: ToleranceOnly") {
        const Verdict v = cmp(f, {with(base, kProbe, -0.0f)}, kForeign);
        REQUIRE_STATUS(v, Status::ToleranceOnly);
        CHECK(v.worstAbs == 0.0);
    }
    SECTION("the comparison reads the whole decimated array, not a prefix") {
        const std::size_t last = ((kLen - 1) / kStride) * kStride; // the last stride sample
        const Verdict v = cmp(f, {with(base, last, base.samples[last] + 1.0f)}, kForeign);
        REQUIRE_STATUS(v, Status::OutOfTolerance);
        CHECK(v.worstIndex == static_cast<std::int64_t>(last));
        const Verdict first = cmp(f, {with(base, 0, base.samples[0] + 1.0f)}, kForeign);
        REQUIRE_STATUS(first, Status::OutOfTolerance);
        CHECK(first.worstIndex == 0);
    }
    SECTION("the worst of several differences is reported") {
        Render r = base;
        r.samples[2 * kStride] += 1e-4f;
        r.samples[9 * kStride] += 4e-4f;
        r.samples[20 * kStride] += 2e-4f;
        const Verdict v = cmp(f, {r}, kForeign);
        REQUIRE_STATUS(v, Status::ToleranceOnly);
        CHECK(v.worstIndex == static_cast<std::int64_t>(9 * kStride));
        CHECK(v.worstAbs == Approx(4e-4).margin(2e-8));
    }
}

TEST_CASE("on the generating platform any mismatch fails, even inside the tolerance", "[p1-har-001][fast]") {
    Scratch d;
    const Render base = makeRender();
    const fs::path f = v1File(d, {base});
    const double generous = kToleranceCap; // as loose as tolerances.json may ever be: still a failure

    SECTION("a one ulp edit at a stride sample, with the index in the message") {
        const std::size_t at = 3 * kStride;
        const float up = std::nextafter(base.samples[at], 1.0f);
        const Verdict v = cmp(f, {with(base, at, up)}, kGen, generous);
        REQUIRE_STATUS(v, Status::SameBuildMismatch);
        CHECK(!v.passed());
        CHECK(v.message.find(std::to_string(at)) != std::string::npos);
        CHECK(v.worstAbs < 1e-6); // still measured and reported
    }
    SECTION("-0.0 for +0.0") {
        const Verdict v = cmp(f, {with(base, kProbe, -0.0f)}, kGen, generous);
        REQUIRE_STATUS(v, Status::SameBuildMismatch);
        CHECK(v.message.find(std::to_string(kProbe)) != std::string::npos);
    }
    SECTION("one sample at 1e-9") {
        const Verdict v = cmp(f, {with(base, kProbe, 1e-9f)}, kGen, generous);
        REQUIRE_STATUS(v, Status::SameBuildMismatch);
        CHECK(v.message.find(std::to_string(kProbe)) != std::string::npos);
        CHECK(v.worstAbs == Approx(1e-9).margin(1e-12));
    }
    SECTION("an edit the decimated samples do not hold is still caught, by the full-render hash") {
        const float up = std::nextafter(base.samples[kBetween + 1], 1.0f);
        REQUIRE_STATUS(cmp(f, {with(base, kBetween + 1, up)}, kGen, generous), Status::SameBuildMismatch);
        REQUIRE_STATUS(cmp(f, {with(base, kLen - 1, base.samples[kLen - 1] + 1e-7f)}, kGen, generous), Status::SameBuildMismatch);
    }
    SECTION("a v2 file is the same") {
        const fs::path f2 = v2File(d, {base});
        REQUIRE_STATUS(cmp(f2, {with(base, kProbe, 1e-9f)}, kGen, generous), Status::SameBuildMismatch);
        REQUIRE_STATUS(cmp(f2, {base}, kGen, generous), Status::Match);
    }
}

TEST_CASE("the generating tag comes from the file, else from the tolerance entry", "[p1-har-001][fast]") {
    Scratch d;
    const Render base = makeRender();
    const Render edited = with(base, kProbe, 1e-9f);

    SECTION("a file with no platform key and no hash_platform: every mismatch is judged by the tolerance") {
        const fs::path f = v1File(d, {base}, "");
        REQUIRE_STATUS(cmp(f, {edited}, kGen), Status::ToleranceOnly);
        REQUIRE_STATUS(cmp(f, {edited}, kForeign), Status::ToleranceOnly);
        REQUIRE_STATUS(cmp(f, {with(base, kProbe, 0.01f)}, kGen), Status::OutOfTolerance);
        REQUIRE_STATUS(cmp(f, {base}, kGen), Status::Match);
    }
    SECTION("hash_platform fills in for a file with no platform key") {
        const fs::path f = v1File(d, {base}, "");
        Tolerance t;
        t.maxAbs = kTol;
        t.hashPlatform = kGen;
        REQUIRE_STATUS(compareGolden(f, {edited}, kGen, t), Status::SameBuildMismatch);
        REQUIRE_STATUS(compareGolden(f, {edited}, kForeign, t), Status::ToleranceOnly);
    }
    SECTION("the file's own platform key wins over hash_platform") {
        const fs::path f = v1File(d, {base}, kGen);
        Tolerance t;
        t.maxAbs = kTol;
        t.hashPlatform = kForeign; // ignored: the file says it was generated on kGen
        REQUIRE_STATUS(compareGolden(f, {edited}, kForeign, t), Status::ToleranceOnly);
        REQUIRE_STATUS(compareGolden(f, {edited}, kGen, t), Status::SameBuildMismatch);
    }
    SECTION("tags are compared exactly") {
        const fs::path f = v1File(d, {base}, kGen);
        REQUIRE_STATUS(cmp(f, {edited}, kGen + " "), Status::ToleranceOnly);
        std::string upper = kGen;
        for (auto& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        REQUIRE_STATUS(cmp(f, {edited}, upper), Status::ToleranceOnly);
        REQUIRE_STATUS(cmp(f, {edited}, ""), Status::ToleranceOnly);
    }
}

TEST_CASE("values and files that are not shaped like the design", "[p1-har-001][fast]") {
    Scratch d;
    const Render base = makeRender();
    const fs::path v1 = v1File(d, {base});
    const fs::path v2 = v2File(d, {base});
    const float inf = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();

    SECTION("NaN, +inf and -inf fail on another platform, at a stride sample and between two of them") {
        for (const std::size_t at : {kProbe, kBetween})
            for (const float bad : {nan, inf, -inf}) {
                INFO("value " << bad << " at " << at);
                for (const fs::path& f : {v1, v2}) {
                    const Verdict v = cmp(f, {with(base, at, bad)}, kForeign, kToleranceCap);
                    REQUIRE_STATUS(v, Status::OutOfTolerance);
                    CHECK(!v.passed());
                    CHECK(std::isinf(v.worstAbs)); // a non-finite sample is an infinite difference
                    CHECK(v.worstIndex == static_cast<std::int64_t>(at));
                }
            }
    }
    SECTION("an all-NaN render does not slip through (the old max() ignored NaN)") {
        Render r = base;
        std::fill(r.samples.begin(), r.samples.end(), nan);
        for (const fs::path& f : {v1, v2}) REQUIRE_STATUS(cmp(f, {r}, kForeign, kToleranceCap), Status::OutOfTolerance);
        REQUIRE_STATUS(cmp(v1, {r}, kGen, kToleranceCap), Status::SameBuildMismatch);
    }
    SECTION("a non-finite value on the generating platform is a SameBuildMismatch (the hash differs)") {
        REQUIRE_STATUS(cmp(v1, {with(base, kProbe, nan)}, kGen), Status::SameBuildMismatch);
        REQUIRE_STATUS(cmp(v1, {with(base, kBetween, inf)}, kGen), Status::SameBuildMismatch);
    }
    SECTION("a 0.5 spike between stride samples: a v1 file cannot see it (documented limit), a v2 file can") {
        const Render spiked = with(base, kBetween, 0.5f);
        const Verdict old = cmp(v1, {spiked}, kForeign);
        REQUIRE_STATUS(old, Status::ToleranceOnly);
        CHECK(old.worstAbs == 0.0);
        const Verdict now = cmp(v2, {spiked}, kForeign);
        REQUIRE_STATUS(now, Status::OutOfTolerance);
        CHECK(now.worstAbs > 0.1);
        REQUIRE_STATUS(cmp(v2, {with(base, kBetween, -0.5f)}, kForeign), Status::OutOfTolerance);
    }
    SECTION("v2 peaks do not turn a harmless edit into a failure") {
        const float up = std::nextafter(base.samples[kBetween + 1], 1.0f);
        REQUIRE_STATUS(cmp(v2, {with(base, kBetween + 1, up)}, kForeign), Status::ToleranceOnly);
        // A change below the tolerance on the sample that holds the window peak is still inside it.
        std::size_t peakAt = 0;
        for (std::size_t i = 0; i < 256; ++i)
            if (std::fabs(base.samples[i]) > std::fabs(base.samples[peakAt])) peakAt = i;
        const float sign = base.samples[peakAt] < 0.0f ? -1.0f : 1.0f;
        REQUIRE_STATUS(cmp(v2, {with(base, peakAt, base.samples[peakAt] + sign * 1e-4f)}, kForeign), Status::ToleranceOnly);
        REQUIRE_STATUS(cmp(v2, {with(base, peakAt, base.samples[peakAt] + sign * 1e-2f)}, kForeign), Status::OutOfTolerance);
    }
    SECTION("an empty render against a non-empty file") {
        Render r = base;
        r.samples.clear();
        for (const std::string& tag : {kGen, kForeign}) REQUIRE_STATUS(cmp(v1, {r}, tag), Status::StructureMismatch);
    }
}

TEST_CASE("the structure must agree exactly, on any tag", "[p1-har-001][fast]") {
    Scratch d;
    const Render base = makeRender();
    const fs::path v1 = v1File(d, {base});
    const fs::path v2 = v2File(d, {base});

    struct Change {
        const char* what;
        Render render;
    };
    std::vector<Change> changes;
    {
        Render r = base;
        r.rate = 44100.0;
        changes.push_back({"rate", r});
        r = base;
        r.latency = 76;
        changes.push_back({"latency", r});
        r = base;
        r.quality = "reference";
        changes.push_back({"quality", r});
        r = base;
        r.note = 42;
        changes.push_back({"note", r});
        r = base;
        r.name = "synthetiC";
        changes.push_back({"name", r});
        r = base;
        r.samples.push_back(0.0f);
        changes.push_back({"length plus one", r});
        r = base;
        r.samples.pop_back();
        changes.push_back({"length minus one", r});
        r = base;
        r.samples.resize(kLen + kStride, 0.0f);
        changes.push_back({"length plus a stride", r});
        r = base;
        r.stride = kStride / 2;
        changes.push_back({"stride (decimated count differs)", r});
        r = base;
        r.samples.clear();
        changes.push_back({"empty render", r});
    }
    for (const auto& c : changes)
        for (const std::string& tag : {kGen, kForeign})
            for (const fs::path& f : {v1, v2}) {
                INFO("change: " << c.what << ", tag " << tag << ", file " << f.filename().string());
                const Verdict v = cmp(f, {c.render}, tag, kToleranceCap);
                REQUIRE_STATUS(v, Status::StructureMismatch);
                CHECK(!v.passed());
                CHECK(!v.message.empty());
            }

    SECTION("a file without length still ties the decimated count to the render length") {
        TextOptions o;
        o.length = false;
        o.latency = false;
        writeText(d / "nolen.json", fileText({caseText(base, o)}));
        REQUIRE_STATUS(cmp(d / "nolen.json", {base}, kForeign), Status::Match);
        Render longer = base;
        longer.samples.resize(kLen + 2 * kStride, 0.0f); // two more stride samples
        REQUIRE_STATUS(cmp(d / "nolen.json", {longer}, kForeign), Status::StructureMismatch);
        REQUIRE_STATUS(cmp(d / "nolen.json", {longer}, kGen), Status::StructureMismatch);
    }
    SECTION("a file without quality, note or name accepts a render that states them (and the reverse is not required)") {
        TextOptions o;
        o.quality = o.note = o.name = false;
        writeText(d / "bare.json", fileText({caseText(base, o)}));
        REQUIRE_STATUS(cmp(d / "bare.json", {base}, kForeign), Status::Match);
    }
    SECTION("case count: one case fewer, one more, none") {
        const Render a = makeRender("a");
        const Render b = makeRender("b");
        const fs::path two = v1File(d, {a, b}, kGen, "two.json");
        REQUIRE_STATUS(cmp(two, {a, b}, kForeign), Status::Match);
        REQUIRE_STATUS(cmp(two, {a}, kForeign), Status::StructureMismatch);
        REQUIRE_STATUS(cmp(two, {a, b, makeRender("c")}, kForeign), Status::StructureMismatch);
        REQUIRE_STATUS(cmp(two, {b, a}, kForeign), Status::StructureMismatch); // names swapped
        REQUIRE_STATUS(cmp(two, {}, kForeign), Status::StructureMismatch);
        const fs::path one = v1File(d, {a}, kGen, "one.json");
        REQUIRE_STATUS(cmp(one, {}, kGen), Status::StructureMismatch);
        writeText(d / "zero.json", fileText({}));
        REQUIRE_STATUS(cmp(d / "zero.json", {a}, kForeign), Status::StructureMismatch);
        REQUIRE_STATUS(cmp(d / "zero.json", {}, kForeign), Status::StructureMismatch); // nothing to compare is not a pass
    }
    SECTION("a mismatch in one case of two is reported per case, the file verdict is the most severe") {
        const Render a = makeRender("a");
        const Render b = makeRender("b");
        const fs::path two = v1File(d, {a, b}, kGen, "two.json");
        const Verdict v = cmp(two, {a, with(b, kProbe, 1e-9f)}, kGen);
        REQUIRE_STATUS(v, Status::SameBuildMismatch);
        REQUIRE(v.cases.size() == 2);
        CHECK(v.cases[0] == Status::Match);
        CHECK(v.cases[1] == Status::SameBuildMismatch);
    }
    SECTION("a missing file, a directory, a file that is not JSON") {
        REQUIRE_STATUS(cmp(d / "absent.json", {base}, kForeign), Status::StructureMismatch);
        REQUIRE_STATUS(cmp(d.path(), {base}, kForeign), Status::StructureMismatch);
        writeText(d / "junk.json", "not json at all");
        REQUIRE_STATUS(cmp(d / "junk.json", {base}, kGen), Status::StructureMismatch);
        writeText(d / "arr.json", "[1,2,3]");
        REQUIRE_STATUS(cmp(d / "arr.json", {base}, kGen), Status::StructureMismatch);
        writeText(d / "nocases.json", "{\"description\":\"x\",\"platform\":\"" + kGen + "\"}");
        REQUIRE_STATUS(cmp(d / "nocases.json", {base}, kGen), Status::StructureMismatch);
        writeText(d / "objcases.json", "{\"cases\":{}}");
        REQUIRE_STATUS(cmp(d / "objcases.json", {base}, kGen), Status::StructureMismatch);
        writeText(d / "trail.json", fileText({caseText(base)}) + " trailing");
        REQUIRE_STATUS(cmp(d / "trail.json", {base}, kGen), Status::StructureMismatch);
        writeText(d / "case_not_object.json", fileText({"7"}));
        REQUIRE_STATUS(cmp(d / "case_not_object.json", {base}, kGen), Status::StructureMismatch);
    }
}

TEST_CASE("a malformed hash or sample array is a StructureMismatch, never a pass", "[p1-har-001][fast]") {
    Scratch d;
    const Render base = makeRender();
    const std::string honest = fnv1a64Hex(base.samples);
    std::string upper = honest;
    for (auto& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    // Make sure the uppercase probe is really different (a hash with no letter would not be).
    const std::string upperProbe = (upper == honest) ? std::string("ABCDEF0123456789") : upper;

    struct Bad {
        const char* what;
        TextOptions options;
    };
    std::vector<Bad> bad;
    auto hash = [&](const char* what, const std::string& json) {
        TextOptions o;
        o.hash = json;
        bad.push_back({what, o});
    };
    auto samples = [&](const char* what, const std::string& json) {
        TextOptions o;
        o.samples = json;
        bad.push_back({what, o});
    };
    hash("15 digits", "\"" + honest.substr(0, 15) + "\"");
    hash("17 digits", "\"" + honest + "0\"");
    hash("uppercase", "\"" + upperProbe + "\"");
    hash("not hex", "\"zzzzzzzzzzzzzzzz\"");
    hash("a number", "1234567890123456");
    hash("null", "null");
    hash("empty", "\"\"");
    hash("0x prefix", "\"0x" + honest.substr(0, 14) + "\"");
    samples("a string", "\"0.1,0.2\"");
    samples("null", "null");
    samples("an object", "{}");
    samples("a number", "0.5");
    samples("empty array", "[]");
    samples("a null element", "[0.0,null,0.1]");
    samples("a string element", "[0.0,\"0.5\",0.1]");
    samples("a boolean element", "[0.0,true,0.1]");
    samples("a nested array", "[[0.0],[0.1]]");
    {
        TextOptions o;
        o.rate = "\"48000\"";
        bad.push_back({"rate as a string", o});
        o.rate = "null";
        bad.push_back({"rate null", o});
        o.rate = "0";
        bad.push_back({"rate zero", o});
        o.rate = "-48000";
        bad.push_back({"rate negative", o});
    }
    for (const auto& b : bad)
        for (const std::string& tag : {kGen, kForeign}) {
            INFO("malformed: " << b.what << ", tag " << tag);
            writeText(d / "bad.json", fileText({caseText(base, b.options)}));
            REQUIRE_STATUS(cmp(d / "bad.json", {base}, tag, kToleranceCap), Status::StructureMismatch);
        }

    SECTION("the control: the honest text is a Match") {
        writeText(d / "ok.json", fileText({caseText(base)}));
        REQUIRE_STATUS(cmp(d / "ok.json", {base}, kForeign), Status::Match);
        REQUIRE_STATUS(cmp(d / "ok.json", {base}, kGen), Status::Match);
    }
}

// ------------------------------------------------------------------------------ tolerances.json

namespace {
std::string tolText(const std::string& defaultBody, const std::string& filesBody = "", const std::string& extraTop = "",
                    const std::string& version = "1", const std::string& format = "\"kicksmachine.golden_tolerances\"") {
    std::string s = "{\"format\":" + format + ",\"version\":" + version + ",\"default\":{" + defaultBody + "}";
    s += ",\"files\":{" + filesBody + "}";
    if (!extraTop.empty()) s += "," + extraTop;
    return s + "}";
}
} // namespace

TEST_CASE("tolerances.json is parsed strictly", "[p1-har-001][fast]") {
    SECTION("a good file") {
        const Tolerances t = parseTolerances(tolText("\"max_abs\":1e-4", "\"a.json\":{\"max_abs\":5e-4},\"b.json\":{\"max_abs\":2e-4,\"hash_platform\":\"windows-x64-clang\"}"));
        INFO(t.error);
        REQUIRE(t.ok);
        CHECK(t.error.empty());
        CHECK(t.forFile("a.json").maxAbs == 5e-4);
        CHECK(t.forFile("a.json").hashPlatform.empty());
        CHECK(t.forFile("b.json").maxAbs == 2e-4);
        CHECK(t.forFile("b.json").hashPlatform == "windows-x64-clang");
        CHECK(t.forFile("other.json").maxAbs == 1e-4);
        CHECK(t.forFile("A.json").maxAbs == 1e-4); // names are exact
        CHECK(t.forFile("sub/a.json").maxAbs == 1e-4);
    }
    SECTION("the cap is inclusive: 1e-3 exactly is accepted") {
        REQUIRE(parseTolerances(tolText("\"max_abs\":1e-3")).ok);
        REQUIRE(parseTolerances(tolText("\"max_abs\":1e-4", "\"a.json\":{\"max_abs\":0.001}")).ok);
        CHECK(parseTolerances(tolText("\"max_abs\":0.001")).defaults.maxAbs == 1e-3);
        CHECK(kToleranceCap == 1e-3);
    }
    SECTION("an empty files object is fine") {
        const Tolerances t = parseTolerances(tolText("\"max_abs\":1e-4"));
        REQUIRE(t.ok);
        CHECK(t.files.empty());
    }
    SECTION("refused") {
        struct Bad {
            const char* what;
            std::string text;
        };
        const std::vector<Bad> bad = {
            {"empty text", ""},
            {"not JSON", "tolerances"},
            {"an array", "[]"},
            {"version 2", tolText("\"max_abs\":1e-4", "", "", "2")},
            {"version 0", tolText("\"max_abs\":1e-4", "", "", "0")},
            {"version as string", tolText("\"max_abs\":1e-4", "", "", "\"1\"")},
            {"wrong format", tolText("\"max_abs\":1e-4", "", "", "1", "\"kicksmachine.preset\"")},
            {"format missing", "{\"version\":1,\"default\":{\"max_abs\":1e-4},\"files\":{}}"},
            {"unknown top level key", tolText("\"max_abs\":1e-4", "", "\"extra\":1")},
            {"unknown key in default", tolText("\"max_abs\":1e-4,\"extra\":1")},
            {"unknown key in an entry", tolText("\"max_abs\":1e-4", "\"a.json\":{\"max_abs\":1e-4,\"relative\":0.1}")},
            {"max_abs as a string", tolText("\"max_abs\":\"5e-4\"")},
            {"max_abs zero", tolText("\"max_abs\":0")},
            {"max_abs negative", tolText("\"max_abs\":-1e-4")},
            {"max_abs 2e-3", tolText("\"max_abs\":2e-3")},
            {"max_abs 1.0001e-3", tolText("\"max_abs\":1.0001e-3")},
            {"max_abs 1e999", tolText("\"max_abs\":1e999")},
            {"max_abs -1e999", tolText("\"max_abs\":-1e999")},
            {"max_abs null", tolText("\"max_abs\":null")},
            {"max_abs true", tolText("\"max_abs\":true")},
            {"max_abs array", tolText("\"max_abs\":[1e-4]")},
            {"max_abs missing in default", tolText("")},
            {"duplicate max_abs", tolText("\"max_abs\":1e-4,\"max_abs\":2e-4")},
            {"duplicate file entry", tolText("\"max_abs\":1e-4", "\"a.json\":{\"max_abs\":1e-4},\"a.json\":{\"max_abs\":2e-4}")},
            {"duplicate top level key", tolText("\"max_abs\":1e-4", "", "\"version\":1")},
            {"a files entry with a bad value", tolText("\"max_abs\":1e-4", "\"a.json\":{\"max_abs\":2e-3}")},
            {"a files entry with a string value", tolText("\"max_abs\":1e-4", "\"a.json\":{\"max_abs\":\"1e-4\"}")},
            {"a files entry that is a number", tolText("\"max_abs\":1e-4", "\"a.json\":1e-4")},
            {"hash_platform a number", tolText("\"max_abs\":1e-4", "\"a.json\":{\"max_abs\":1e-4,\"hash_platform\":5}")},
            {"files not an object", "{\"format\":\"kicksmachine.golden_tolerances\",\"version\":1,\"default\":{\"max_abs\":1e-4},\"files\":[]}"},
            {"default not an object", "{\"format\":\"kicksmachine.golden_tolerances\",\"version\":1,\"default\":1e-4,\"files\":{}}"},
            {"trailing text", tolText("\"max_abs\":1e-4") + " x"},
            {"truncated", tolText("\"max_abs\":1e-4").substr(0, 60)},
        };
        for (const auto& b : bad) {
            INFO("refused: " << b.what);
            const Tolerances t = parseTolerances(b.text);
            CHECK(!t.ok);
            CHECK(!t.error.empty());
        }
    }
    SECTION("a missing file is refused, a present one is read") {
        Scratch d;
        const Tolerances missing = loadTolerancesFile(d / "absent.json");
        CHECK(!missing.ok);
        CHECK(!missing.error.empty());
        const Tolerances directory = loadTolerancesFile(d.path());
        CHECK(!directory.ok);
        writeText(d / "t.json", tolText("\"max_abs\":3e-4"));
        const Tolerances t = loadTolerancesFile(d / "t.json");
        INFO(t.error);
        REQUIRE(t.ok);
        CHECK(t.defaults.maxAbs == 3e-4);
        writeText(d / "bad.json", tolText("\"max_abs\":3e-3"));
        CHECK(!loadTolerancesFile(d / "bad.json").ok);
    }
}

TEST_CASE("the committed tolerances.json holds the existing thresholds and a tighter default", "[p1-har-001][fast]") {
    const fs::path file = fs::path(KM_GOLDEN_DIR) / "tolerances.json";
    INFO("tests/golden/tolerances.json must exist (created once by the implementer, D-285)");
    REQUIRE(fs::exists(file));
    const Tolerances t = loadTolerancesFile(file);
    INFO(t.error);
    REQUIRE(t.ok);

    const Tolerance ref = t.forFile("reference_renderer_default.json");
    const Tolerance lg = t.forFile("layer_graph_default_voice.json");
    const Tolerance fresh = t.forFile("a_golden_file_nobody_listed.json");
    // Never loosened (rule 8): at most the constants the two tests carry today.
    CHECK(ref.maxAbs <= 5e-4);
    CHECK(lg.maxAbs <= 2e-4);
    CHECK(ref.maxAbs > 0.0);
    CHECK(lg.maxAbs > 0.0);
    // The values the contract writes down, so a tightening is a visible edit of this test too.
    CHECK(ref.maxAbs == 5e-4);
    CHECK(lg.maxAbs == 2e-4);
    // A new golden file arrives tighter than both and takes the default.
    CHECK(fresh.maxAbs == 1e-4);
    CHECK(fresh.maxAbs < lg.maxAbs);
    CHECK(fresh.maxAbs < ref.maxAbs);
    // The layer graph file has no platform key: the entry may name the platform its hash was made on,
    // and only that one (the implementer records it after the hash matched there, else omits it).
    CHECK((lg.hashPlatform.empty() || lg.hashPlatform == "windows-x64-clang"));
    CHECK(ref.hashPlatform.empty()); // the reference file carries its own platform key
    for (const auto& [name, tol] : t.files) {
        INFO("entry " << name);
        CHECK(tol.maxAbs > 0.0);
        CHECK(tol.maxAbs <= kToleranceCap);
        CHECK(name.find('/') == std::string::npos);
        CHECK(name.find('\\') == std::string::npos);
        CHECK(fs::exists(fs::path(KM_GOLDEN_DIR) / name)); // no entry for a file that does not exist
    }
}

TEST_CASE("thresholds are per file: no global constant", "[p1-har-001][fast]") {
    const Tolerances t = loadTolerancesFile(fs::path(KM_GOLDEN_DIR) / "tolerances.json");
    INFO(t.error);
    REQUIRE(t.ok);
    Scratch d;
    const Render base = makeRender();
    const fs::path f = v1File(d, {base});
    const Render off = with(base, kProbe, 3e-4f);

    // 3e-4 passes against the reference renderer file (5e-4), fails against the layer graph file (2e-4).
    const Verdict a = compareGolden(f, {off}, kForeign, t.forFile("reference_renderer_default.json"));
    REQUIRE_STATUS(a, Status::ToleranceOnly);
    const Verdict b = compareGolden(f, {off}, kForeign, t.forFile("layer_graph_default_voice.json"));
    REQUIRE_STATUS(b, Status::OutOfTolerance);
    // A file with no entry: 1e-4 passes, 1.5e-4 fails.
    REQUIRE_STATUS(compareGolden(f, {with(base, kProbe, 0.9e-4f)}, kForeign, t.forFile("new_file.json")), Status::ToleranceOnly);
    REQUIRE_STATUS(compareGolden(f, {with(base, kProbe, 1.5e-4f)}, kForeign, t.forFile("new_file.json")), Status::OutOfTolerance);
}

TEST_CASE("compareGolden refuses a hand-built tolerance above the cap: no test can bypass tolerances.json", "[p1-har-001][fast]") {
    // Review round 1 of PR #49 (D-334): the loader caps max_abs at kToleranceCap, and so does the
    // comparison itself. A tolerance above the cap (or NaN) is a StructureMismatch on every tag, for an
    // identical render too: the test is misconfigured, whatever the render.
    Scratch d;
    const Render base = makeRender();
    const fs::path f = v1File(d, {base});
    const Render off = with(base, kProbe, 3e-4f);
    // Control: the cap itself is a valid tolerance.
    REQUIRE_STATUS(cmp(f, {off}, kForeign, kToleranceCap), Status::ToleranceOnly);
    REQUIRE_STATUS(cmp(f, {base}, kGen, kToleranceCap), Status::Match);
    for (const double tol : {std::nextafter(kToleranceCap, 1.0), 2e-3, 1.0, std::numeric_limits<double>::infinity(),
                             std::numeric_limits<double>::quiet_NaN()}) {
        INFO("max_abs " << tol);
        for (const std::string& tag : {kGen, kForeign})
            for (const Render& r : {base, off}) {
                const Verdict v = cmp(f, {r}, tag, tol);
                REQUIRE_STATUS(v, Status::StructureMismatch);
                CHECK(!v.passed());
                CHECK(v.message.find("cap") != std::string::npos);
            }
    }
}

// --------------------------------------------------------------------- writer, reader, structure check

TEST_CASE("the writer and reader round trip v1 and v2 files", "[p1-har-001][fast]") {
    Scratch d;
    const Render r = makeRender("round trip");
    // What the files must hold, computed here, not by the harness.
    std::vector<float> decimated;
    for (std::size_t i = 0; i < r.samples.size(); i += r.stride) decimated.push_back(r.samples[i]);
    std::vector<float> peaks;
    for (std::size_t i = 0; i < r.samples.size(); i += r.peakStride) {
        float m = 0.0f;
        for (std::size_t k = i; k < std::min(i + r.peakStride, r.samples.size()); ++k) m = std::max(m, std::fabs(r.samples[k]));
        peaks.push_back(m);
    }

    for (const int version : {1, 2}) {
        INFO("version " << version);
        GoldenFile f;
        f.description = "round trip test";
        f.platform = kGen;
        f.cases.push_back(makeGoldenCase(r, version));
        f.cases.push_back(makeGoldenCase(makeRender("second", 1000, 32), version));

        const GoldenCase& c = f.cases[0];
        CHECK(c.name == "round trip");
        CHECK(c.rate == 48000.0);
        CHECK(c.length == static_cast<std::int64_t>(kLen));
        CHECK(c.latency == 75);
        CHECK(c.quality == "live");
        CHECK(c.note == 41);
        CHECK(c.hash == fnv1a64Hex(r.samples));
        CHECK(c.samples == decimated);
        if (version == 1) {
            CHECK(c.stride == 0);
            CHECK(c.peakStride == 0);
            CHECK(c.peaks.empty());
        } else {
            CHECK(c.stride == kStride);
            CHECK(c.peakStride == kDefaultPeakStride);
            CHECK(c.peaks == peaks);
        }

        const fs::path path = d / ("rt" + std::to_string(version) + ".json");
        const std::string werr = writeGoldenFile(path, f);
        INFO("write: " << werr);
        REQUIRE(werr.empty());
        REQUIRE(fs::exists(path));
        GoldenFile back;
        const std::string rerr = readGoldenFile(path, back);
        INFO("read: " << rerr);
        REQUIRE(rerr.empty());
        CHECK(back.description == f.description);
        CHECK(back.platform == f.platform);
        REQUIRE(back.cases.size() == 2);
        for (std::size_t i = 0; i < 2; ++i) {
            const GoldenCase& a = f.cases[i];
            const GoldenCase& b = back.cases[i];
            CHECK(b.name == a.name);
            CHECK(b.rate == a.rate);
            CHECK(b.length == a.length);
            CHECK(b.latency == a.latency);
            CHECK(b.quality == a.quality);
            CHECK(b.note == a.note);
            CHECK(b.hash == a.hash);
            CHECK(b.samples == a.samples); // shortest round-trip floats: bit exact
            CHECK(b.stride == a.stride);
            CHECK(b.peakStride == a.peakStride);
            CHECK(b.peaks == a.peaks);
        }
        // The file the writer made is accepted by the structure check and compares as a Match.
        CHECK(validateGoldenFile(path).empty());
        REQUIRE_STATUS(cmp(path, {r, makeRender("second", 1000, 32)}, kForeign), Status::Match);
        // A v1 file holds none of the v2 keys.
        const std::string text = readText(path);
        if (version == 1) {
            CHECK(text.find("peaks") == std::string::npos);
            CHECK(text.find("peak_stride") == std::string::npos);
            CHECK(text.find("\"stride\"") == std::string::npos);
        } else {
            CHECK(text.find("\"peaks\"") != std::string::npos);
            CHECK(text.find("\"peak_stride\"") != std::string::npos);
        }
    }
    SECTION("a case with only the required fields") {
        Render bare;
        bare.rate = 44100.0;
        bare.stride = 10;
        bare.samples.assign(95, 0.25f);
        GoldenFile f;
        f.cases.push_back(makeGoldenCase(bare, 1));
        REQUIRE(writeGoldenFile(d / "bare.json", f).empty());
        GoldenFile back;
        REQUIRE(readGoldenFile(d / "bare.json", back).empty());
        REQUIRE(back.cases.size() == 1);
        CHECK(back.cases[0].name.empty());
        CHECK(back.cases[0].latency == -1);
        CHECK(back.cases[0].quality.empty());
        CHECK(back.cases[0].note == -1);
        CHECK(back.cases[0].samples.size() == 10);
        CHECK(back.platform.empty());
        REQUIRE_STATUS(cmp(d / "bare.json", {bare}, kGen), Status::Match);
    }
}

TEST_CASE("the writer never replaces an existing file unless a KM_REGEN variable is set", "[p1-har-001][fast]") {
    Scratch d;
    // Listing of the protected folder before: names and sizes. Nothing in this binary may change it.
    auto listing = [] {
        std::set<std::string> s;
        for (const auto& e : fs::directory_iterator(fs::path(KM_GOLDEN_DIR)))
            s.insert(e.path().filename().string() + ":" + (e.is_regular_file() ? std::to_string(e.file_size()) : std::string("dir")));
        return s;
    };
    const auto before = listing();

    GoldenFile one;
    one.platform = kGen;
    one.cases.push_back(makeGoldenCase(makeRender("one"), 2));
    GoldenFile other;
    other.platform = kForeign;
    other.cases.push_back(makeGoldenCase(makeRender("two"), 2));
    const fs::path path = d / "w.json";

    REQUIRE(writeGoldenFile(path, one).empty());
    const std::string firstBytes = readText(path);
    REQUIRE(!firstBytes.empty());

    SECTION("no variable named") {
        const std::string err = writeGoldenFile(path, other);
        CHECK(!err.empty());
        CHECK(readText(path) == firstBytes);
    }
    SECTION("a variable that is not set") {
        EnvGuard unset("KM_REGEN_HARNESS_SELFTEST", nullptr);
        const std::string err = writeGoldenFile(path, other, "KM_REGEN_HARNESS_SELFTEST");
        CHECK(!err.empty());
        CHECK(readText(path) == firstBytes);
    }
    SECTION("a variable set to the empty string does not count") {
        EnvGuard empty("KM_REGEN_HARNESS_SELFTEST", "");
        CHECK(!writeGoldenFile(path, other, "KM_REGEN_HARNESS_SELFTEST").empty());
        CHECK(readText(path) == firstBytes);
    }
    SECTION("the variable is set: the file is replaced, whole") {
        EnvGuard set("KM_REGEN_HARNESS_SELFTEST", "1");
        const std::string err = writeGoldenFile(path, other, "KM_REGEN_HARNESS_SELFTEST");
        INFO(err);
        REQUIRE(err.empty());
        GoldenFile back;
        REQUIRE(readGoldenFile(path, back).empty());
        CHECK(back.platform == kForeign);
        CHECK(back.cases.at(0).name == "two");
    }
    SECTION("a new path needs no variable, an unwritable one reports a reason") {
        CHECK(writeGoldenFile(d / "fresh.json", other).empty());
        CHECK(!writeGoldenFile(d / "no_such_dir" / "x.json", other).empty());
        CHECK(!fs::exists(d / "no_such_dir"));
    }
    // No temporary file is left behind in any of the cases above.
    for (const auto& e : fs::directory_iterator(d.path())) {
        INFO("left over: " << e.path().filename().string());
        CHECK(e.path().extension() == ".json");
    }
    CHECK(listing() == before); // nothing under KM_GOLDEN_DIR was written by this binary
}

TEST_CASE("every committed golden file with cases is well formed", "[p1-har-001][fast]") {
    namespace json = km::engine::json;
    std::vector<std::string> seen;
    for (const auto& e : fs::directory_iterator(fs::path(KM_GOLDEN_DIR))) {
        if (!e.is_regular_file() || e.path().extension() != ".json") continue;
        json::Value root;
        if (!json::parse(readText(e.path()), root).ok || !root.isObject() || !root.get("cases")) continue; // schema snapshots and tolerances
        seen.push_back(e.path().filename().string());
        INFO("golden file " << e.path().filename().string());
        const std::string why = validateGoldenFile(e.path());
        CHECK(why.empty());
        if (!why.empty()) UNSCOPED_INFO(why);
    }
    // The two files that exist today are checked (a renamed or emptied directory cannot pass vacuously).
    CHECK(std::count(seen.begin(), seen.end(), "reference_renderer_default.json") == 1);
    CHECK(std::count(seen.begin(), seen.end(), "layer_graph_default_voice.json") == 1);
}

TEST_CASE("the structure check rejects malformed golden files", "[p1-har-001][fast]") {
    Scratch d;
    const Render base = makeRender();
    auto check = [&](const std::string& text) {
        writeText(d / "s.json", text);
        return validateGoldenFile(d / "s.json");
    };
    SECTION("the control is accepted") {
        CHECK(check(fileText({caseText(base)})).empty());
        const fs::path f2 = v2File(d, {base});
        CHECK(validateGoldenFile(f2).empty());
    }
    SECTION("refused") {
        const std::string honest = fnv1a64Hex(base.samples);
        TextOptions o;
        o.hash = "\"" + honest.substr(0, 15) + "\"";
        CHECK(!check(fileText({caseText(base, o)})).empty());
        o = {};
        o.hash = "\"0123456789ABCDEF\"";
        CHECK(!check(fileText({caseText(base, o)})).empty());
        o = {};
        o.samples = "[]";
        CHECK(!check(fileText({caseText(base, o)})).empty());
        o = {};
        o.samples = "[0.0,\"x\"]";
        CHECK(!check(fileText({caseText(base, o)})).empty());
        o = {};
        o.rate = "0";
        CHECK(!check(fileText({caseText(base, o)})).empty());
        CHECK(!check(fileText({})).empty());                            // no cases
        CHECK(!check("{\"description\":\"no cases key\"}").empty());
        CHECK(!check("not json").empty());
        CHECK(!check(fileText({caseText(base)}).replace(fileText({caseText(base)}).find("0."), 2, "NaN")).empty()); // a bare NaN is not JSON
        // The count of decimated samples must fit the length: 4000 samples at some stride cannot be 3.
        o = {};
        o.samples = "[0.0,0.1,0.2]";
        CHECK(!check(fileText({caseText(base, o)})).empty());
    }
    SECTION("a v2 case whose stored stride and length disagree with the sample count, or whose peaks are wrong") {
        GoldenFile f;
        f.cases.push_back(makeGoldenCase(base, 2));
        {
            GoldenFile g = f;
            g.cases[0].samples.pop_back();
            REQUIRE(writeGoldenFile(d / "a.json", g).empty());
            CHECK(!validateGoldenFile(d / "a.json").empty());
        }
        {
            GoldenFile g = f;
            g.cases[0].peaks.pop_back();
            REQUIRE(writeGoldenFile(d / "b.json", g).empty());
            CHECK(!validateGoldenFile(d / "b.json").empty());
        }
        {
            GoldenFile g = f;
            g.cases[0].peaks[0] = std::numeric_limits<float>::infinity();
            REQUIRE(writeGoldenFile(d / "c.json", g).empty());
            CHECK(!validateGoldenFile(d / "c.json").empty());
        }
        {
            GoldenFile g = f;
            g.cases[0].length += static_cast<std::int64_t>(kStride) * 3; // three more stride samples than stored
            REQUIRE(writeGoldenFile(d / "e.json", g).empty());
            CHECK(!validateGoldenFile(d / "e.json").empty());
        }
    }
    SECTION("a missing file") { CHECK(!validateGoldenFile(d / "absent.json").empty()); }
}

// ------------------------------------------------------------------------------------ budget

TEST_CASE("comparing four 96000 sample cases takes under 50 ms", "[p1-har-001][perf]") {
    Scratch d;
    std::vector<Render> renders;
    for (int i = 0; i < 4; ++i) {
        Render r = makeRender("case " + std::to_string(i), 96000, 128);
        renders.push_back(r);
    }
    const fs::path f = v1File(d, renders);
    // The hard path: a mismatch on another platform reads every sample (the hash and the scan for non-finite values).
    auto edited = renders;
    for (auto& r : edited) r.samples[1280] += 1e-5f;
    double best = 1e9;
    for (int rep = 0; rep < 5; ++rep) {
        const auto t0 = std::chrono::steady_clock::now();
        const Verdict v = cmp(f, edited, kForeign, kTol);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        REQUIRE_STATUS(v, Status::ToleranceOnly);
        best = std::min(best, ms);
    }
    INFO("best of 5: " << best << " ms");
    // Hard in normal builds, report-only where the allocation counter is compiled out (sanitizers run slow).
    if (km::test::allocCounterActive()) CHECK(best < 50.0);
    else WARN("timing gate is report-only in this build: " << best << " ms");
}
