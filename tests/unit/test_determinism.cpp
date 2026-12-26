// P1-ENG-005: determinism rule (threads, processes, uninitialised memory, FP control state).
// Contract docs/contracts/P1-ENG-005.md, decisions D-258 (memory evidence) and D-259 (the corpus).
// Written before any implementation (D-226): the helpers it needs (Sha256.h, ProcessRunner.h,
// PresetCorpus.h, the heap-fill hook of alloc_counter.cpp) are part of the same change.
//
// What is new compared with test_kick_renderer.cpp ([p1-eng-004] covers two runs, fresh against
// reused, 8 block sizes) and test_fp_determinism.cpp (pinned hashes): threads, processes, poisoned
// memory, FP control state, the live qualities across threads and a corpus instead of 6 inline presets.
//
// Never call Catch2 macros on a worker thread: workers return their bytes, the main thread checks.

#include "AllocCounter.h"
#include "CaseParts.h"
#include "PresetCorpus.h"
#include "ProcessRunner.h"
#include "RenderHelpers.h"
#include "Sha256.h"
#include "WavRead.h"

#include "dsp/Denormals.h"
#include "dsp/TruePeak.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <new>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifndef KM_RENDER_CLI_PATH
#error "KM_RENDER_CLI_PATH is defined by tests/CMakeLists.txt"
#endif
#ifndef KM_FIXTURE_COUNT
#error "KM_FIXTURE_COUNT is defined by tests/CMakeLists.txt"
#endif

using namespace km::test;
namespace fs = std::filesystem;

namespace {

constexpr int kF1 = 29, kG2 = 43, kC2 = 36;

const CorpusEntry& entryNamed(const char* name) {
    const CorpusEntry* e = findEntry(name);
    REQUIRE(e != nullptr);
    return *e;
}

ParamValues withNoiseSeed(ParamValues v, int seed) {
    const auto* spec = km::engine::ParamRegistry::instance().find("noise.seed");
    REQUIRE(spec != nullptr);
    v.set(spec->id, static_cast<float>(seed));
    return v;
}

fs::path tempWav(const std::string& tag, int index) {
    return fs::temp_directory_path() / ("km_det_" + tag + "_" + std::to_string(index) + ".wav");
}

} // namespace

// ------------------------------------------------------------------------------------------------ SHA-256

TEST_CASE("SHA-256 helper matches the FIPS 180 vectors", "[p1-eng-005][fast][sha]") {
    CHECK(sha256Hex("", 0) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256Hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const std::string m448 = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    REQUIRE(m448.size() == 56);
    CHECK(sha256Hex(m448.data(), m448.size()) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    // One million 'a', fed in uneven pieces (exercises the block buffer boundary handling).
    Sha256 h;
    const std::string chunk(997, 'a');
    std::size_t left = 1000000;
    while (left > 0) {
        const std::size_t n = std::min(left, chunk.size());
        h.update(chunk.data(), n);
        left -= n;
    }
    CHECK(toHex(h.finish()) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    // A one-bit change moves the digest (the helper hashes bytes, not a checksum of the length).
    CHECK(sha256Hex("abd", 3) != sha256Hex("abc", 3));
}

// ------------------------------------------------------------------------------------------------ corpus

TEST_CASE("the corpus has every fixture, unique names and clean loads", "[p1-eng-005][fast][corpus]") {
    const auto& all = corpus();
    std::size_t fixtures = 0;
    std::vector<std::string> names;
    for (const auto& e : all) {
        INFO("entry " << e.name << " (" << e.path.string() << ")");
        fixtures += e.fixture ? 1u : 0u;
        names.push_back(e.name);
        CHECK(e.load.ok);
        CHECK(e.load.error.empty());
        std::string warnings;
        for (const auto& w : e.load.warnings) warnings += w + "; ";
        INFO("warnings: " << warnings);
        // A warning means a key was ignored: the file would test the default kick, not what it says.
        CHECK(e.load.warnings.empty());
        if (!e.load.ok) continue;
        // The layout rule keeps every shaper group and every chain block: no issue flag.
        const auto desc = km::engine::describeGraph(e.effective.quantised(), e.preset.curves);
        CHECK(desc.issues == km::engine::kIssueNone);
    }
    CHECK(fixtures == kExpectedFixtureCount);
    // The CMake glob (CONFIGURE_DEPENDS) saw as many files as the run-time directory scan: a wrong
    // path define cannot give an empty corpus that passes everything.
    CHECK(static_cast<std::size_t>(KM_FIXTURE_COUNT) == kExpectedFixtureCount);
    CHECK(fixtures == static_cast<std::size_t>(KM_FIXTURE_COUNT));
    std::sort(names.begin(), names.end());
    CHECK(std::adjacent_find(names.begin(), names.end()) == names.end());
    // The names the other tests single out must exist.
    for (const char* n : {"all_layers_default", "heavy_drive_chain", "retrig_hits_repitch", "layer_noise_seeded",
                          "layer_tail_sine_beats", "silent_layers_off", "normalise_silent", "decay_short_sine",
                          "decay_short_clipped", "asym_diode_dc", "eq_stack_extreme", "reverb_fdn_long",
                          "reverb_plate_wet", "effects_all_on", "normalise_boost", "layer_rumble_fixed_c1"})
        CHECK(findEntry(n) != nullptr);
}

// ------------------------------------------------------------------------------------------------ 20 renders

namespace {

struct ThreadJob {
    const ParamValues* values = nullptr;
    std::size_t block = 512;
    std::string hashFresh, hashReused;
    std::vector<float> fresh, reused;
};

} // namespace

TEST_CASE("20 renders across threads and processes give one SHA-256", "[p1-eng-005][fast][sha][threads]") {
    constexpr double kSr = 48000.0;
    constexpr int kVelocity = 100;
    constexpr double kBpm = 150.0;
    const fs::path cli = fs::path(KM_RENDER_CLI_PATH);
    REQUIRE(fs::exists(cli));
    const std::array<std::size_t, 4> blocks{1, 32, 512, 4096};

    for (const char* name : {"all_layers_default", "heavy_drive_chain", "retrig_hits_repitch"}) {
        const CorpusEntry& e = entryNamed(name);
        INFO("fixture " << name);

        // 8 in-process renders: 4 threads, own renderer each, two renders per thread (the second reuses the renderer).
        std::array<ThreadJob, 4> jobs;
        {
            std::vector<std::thread> threads;
            for (std::size_t t = 0; t < jobs.size(); ++t) {
                jobs[t].values = &e.effective;
                jobs[t].block = blocks[t];
                threads.emplace_back([&jobs, t] {
                    ReferenceRenderer rr;
                    auto& j = jobs[t];
                    j.fresh = renderReference(rr, *j.values, kF1, kVelocity, kBpm, kSr, true, -0.1, j.block).x;
                    j.reused = renderReference(rr, *j.values, kF1, kVelocity, kBpm, kSr, true, -0.1, j.block).x;
                });
            }
            for (auto& th : threads) th.join();
        }
        std::vector<std::string> digests;
        for (auto& j : jobs) {
            digests.push_back(sha256OfFloats(j.fresh));
            digests.push_back(sha256OfFloats(j.reused));
        }
        REQUIRE(digests.size() == 8);
        const std::vector<float>& reference = jobs[0].fresh;
        REQUIRE(!reference.empty());
        CHECK(km::test::sha256OfFloats(reference) == digests[0]);
        // Not vacuous: a silent buffer would hash the same everywhere.
        float peak = 0.0f;
        for (const float v : reference) peak = std::max(peak, std::abs(v));
        CHECK(peak > 1e-3f);

        // 12 render_cli processes, 4 in flight; the digest is the SHA-256 of the WAV data chunk.
        constexpr int kProcesses = 12, kInFlight = 4;
        std::deque<std::pair<int, Process>> running;
        int launched = 0;
        auto reap = [&] {
            auto& [idx, proc] = running.front();
            const ProcessResult r = proc.wait();
            const fs::path wav = tempWav(name, idx);
            INFO("process " << idx << " output: " << r.output);
            CHECK(r.started);
            CHECK(r.exitCode == 0);
            const WavFile w = readWav(wav);
            INFO("wav error: " << w.error);
            CHECK(w.ok);
            if (w.ok) {
                CHECK(w.formatTag == 3);
                CHECK(w.channels == 1);
                CHECK(w.sampleRate == 48000u);
                CHECK(w.bitsPerSample == 32);
                digests.push_back(sha256Hex(w.data.data(), w.data.size()));
            }
            std::error_code ec;
            fs::remove(wav, ec);
            running.pop_front();
        };
        while (launched < kProcesses || !running.empty()) {
            while (launched < kProcesses && static_cast<int>(running.size()) < kInFlight) {
                running.emplace_back(launched, Process::spawn(cli, {"--preset", e.path.string(), "--note", "F1", "--velocity",
                                                                    std::to_string(kVelocity), "--bpm", "150", "--out",
                                                                    tempWav(name, launched).string()}));
                ++launched;
            }
            reap();
        }
        REQUIRE(digests.size() == 20);
        for (std::size_t i = 1; i < digests.size(); ++i) {
            INFO("digest " << i << " " << digests[i] << " against " << digests[0]);
            CHECK(digests[i] == digests[0]);
        }

        // Controls: the comparison can fail.
        const auto other = renderReference(e.effective, 30, kVelocity, kBpm, kSr, true).x;
        CHECK(sha256OfFloats(other) != digests[0]); // another note is another kick
        std::vector<float> nudged = reference;
        std::size_t at = 0;
        for (std::size_t i = nudged.size() / 8; i < nudged.size(); ++i)
            if (std::abs(nudged[i]) > 1e-4f) {
                at = i;
                break;
            }
        REQUIRE(at != 0);
        nudged[at] = std::nextafter(nudged[at], 10.0f); // one ulp
        CHECK(sha256OfFloats(nudged) != digests[0]);
    }

    // The noise seed is the only random source: another seed is another kick, the same seed the same.
    const CorpusEntry& noise = entryNamed("layer_noise_seeded");
    const auto base = sha256OfFloats(renderReference(noise.effective, kF1, kVelocity, kBpm, kSr, true).x);
    CHECK(sha256OfFloats(renderReference(noise.effective, kF1, kVelocity, kBpm, kSr, true).x) == base);
    const ParamValues other = withNoiseSeed(noise.effective, 65534);
    CHECK(sha256OfFloats(renderReference(other, kF1, kVelocity, kBpm, kSr, true).x) != base);
}

// ------------------------------------------------------------------------------------------------ threads

namespace {

struct Combo {
    double sr;
    int note;
};

/// One render of an entry at a quality, wherever it runs. Reference goes through the renderer (delivered
/// kick, playback gain, ceiling -0.1), the live qualities through KickVoice::process at block 64.
std::vector<float> renderOne(const ParamValues& v, RenderQuality q, const Combo& c) {
    if (q == RenderQuality::Reference) return renderReference(v, c.note, 100, 150.0, c.sr, true).x;
    return renderLive(v, q, c.note, 100, 150.0, c.sr, 64);
}

enum class Fp { Leave, FlushOff, FlushOn };

void forceFp(Fp mode) {
    if constexpr (km::dsp::fpenv::kAvailable) {
        const auto w = km::dsp::fpenv::read();
        if (mode == Fp::FlushOff) km::dsp::fpenv::write(w & ~km::dsp::fpenv::kFlushBits);
        if (mode == Fp::FlushOn) km::dsp::fpenv::write(w | km::dsp::fpenv::kFlushBits);
    }
}

} // namespace

namespace {

void checkFourThreads(const Part& part) {
    const std::array<Combo, 3> combos{{{48000.0, kF1}, {48000.0, kG2}, {44100.0, kC2}}};
    const std::array<RenderQuality, 4> qualities{RenderQuality::Reference, RenderQuality::Eco, RenderQuality::Live,
                                                 RenderQuality::LiveHq};
    std::size_t index = 0;
    for (const auto& e : corpus()) {
        if (!part.has(index++)) continue;
        for (const auto& c : combos) {
            for (const auto q : qualities) {
                INFO("entry " << e.name << " quality " << qualityName(q) << " note " << c.note << " rate " << c.sr);
                const std::vector<float> main = renderOne(e.effective, q, c);
                REQUIRE(!main.empty());
                std::array<std::vector<float>, 4> got;
                std::mutex m;
                std::condition_variable cv;
                bool go = false;
                std::vector<std::thread> workers;
                for (std::size_t t = 0; t < got.size(); ++t) {
                    workers.emplace_back([&, t] {
                        const Fp fp = t < 2 ? Fp::FlushOff : Fp::FlushOn; // workers 0 and 1 off, 2 and 3 on
                        forceFp(fp);
                        {
                            std::unique_lock lk(m);
                            cv.wait(lk, [&] { return go; });
                        }
                        got[t] = renderOne(e.effective, q, c);
                    });
                }
                {
                    const std::lock_guard lk(m);
                    go = true;
                }
                cv.notify_all();
                for (auto& w : workers) w.join();
                for (std::size_t t = 0; t < got.size(); ++t) {
                    INFO("worker " << t << " first difference " << firstDifference(main, got[t]));
                    CHECK(sameBytes(main, got[t]));
                }
            }
        }
    }

    if (part.index != 0) return;
    // Control: the equality can fail. Another seed gives another kick through the same path.
    const CorpusEntry& noise = entryNamed("layer_noise_seeded");
    const ParamValues other = withNoiseSeed(noise.effective, 65534);
    CHECK(!sameBytes(renderOne(noise.effective, RenderQuality::Live, combos[0]), renderOne(other, RenderQuality::Live, combos[0])));
    CHECK(!sameBytes(renderOne(noise.effective, RenderQuality::Reference, combos[0]),
                     renderOne(other, RenderQuality::Reference, combos[0])));
}

} // namespace

TEST_CASE("every corpus entry renders identically on four threads under both FP states, part 1 of 2", "[p1-eng-005][fast][threads]") { checkFourThreads(thisPart()); }
TEST_CASE("every corpus entry renders identically on four threads under both FP states, part 2 of 2", "[p1-eng-005][fast][threads]") { checkFourThreads(thisPart()); }

// ------------------------------------------------------------------------------------------------ poison

#if defined(_MSC_VER) && !defined(__clang__)
#define KM_TEST_NOINLINE __declspec(noinline)
#else
#define KM_TEST_NOINLINE __attribute__((noinline))
#endif

namespace {

/// Writes `pattern` over 256 KiB of the stack just below the caller, so the frames of the call that
/// follows sit on dirty memory.
KM_TEST_NOINLINE void dirtyStack(unsigned char pattern) {
    volatile unsigned char buf[256 * 1024];
    for (std::size_t i = 0; i < sizeof buf; ++i) buf[i] = pattern;
}

/// Heap fill for a scope.
struct HeapFill {
    explicit HeapFill(std::uint8_t b) { setHeapFill(b); }
    ~HeapFill() { clearHeapFill(); }
};

} // namespace

namespace {

void checkPoison(const Part& part) {
    if (!heapFillActive()) WARN("heap fill is compiled out in this build (sanitizer replaces operator new): the heap legs are off, the stack leg runs");
    const Combo c{48000.0, kF1};
    std::size_t index = 0;
    for (const auto& e : corpus()) {
        if (!part.has(index++)) continue;
        for (const auto q : {RenderQuality::Reference, RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
            INFO("entry " << e.name << " quality " << qualityName(q));
            const std::vector<float> clean = renderOne(e.effective, q, c);
            REQUIRE(!clean.empty());
            {
                HeapFill fill(0xFF); // 0xFFFFFFFF is a NaN float
                CHECK(sameBytes(clean, renderOne(e.effective, q, c)));
            }
            {
                HeapFill fill(0x5A);
                const auto x = renderOne(e.effective, q, c);
                INFO("heap 0x5A first difference " << firstDifference(clean, x));
                CHECK(sameBytes(clean, x));
            }
            for (const unsigned char pattern : {static_cast<unsigned char>(0xFF), static_cast<unsigned char>(0xA5)}) {
                dirtyStack(pattern);
                const auto x = renderOne(e.effective, q, c);
                INFO("stack pattern " << static_cast<int>(pattern) << " first difference " << firstDifference(clean, x));
                CHECK(sameBytes(clean, x));
            }
        }
    }
}

} // namespace

TEST_CASE("uninitialised heap and stack memory cannot reach the sound, part 1 of 2", "[p1-eng-005][fast][poison]") { checkPoison(thisPart()); }
TEST_CASE("uninitialised heap and stack memory cannot reach the sound, part 2 of 2", "[p1-eng-005][fast][poison]") { checkPoison(thisPart()); }

TEST_CASE("the poison hook fills new blocks and can be turned off", "[p1-eng-005][fast][poison]") {
    if (!heapFillActive()) {
        WARN("heap fill is compiled out in this build: nothing to test");
        return;
    }
    {
        // Each pointer escapes through a volatile sink, so the compiler cannot elide the scoped
        // new/delete pairs ([expr.new]/14) and the bytes read below really come from the hooked
        // operator new (Apple clang elided them and the reads saw unfilled memory).
        [[maybe_unused]] static void* volatile sink = nullptr;
        HeapFill fill(0xFF);
        auto* a = new float[64];
        sink = a;
        auto* b = new float;
        sink = b;
        struct alignas(64) Wide {
            float v[16];
        };
        auto* c = new Wide;
        sink = c;
        // Volatile byte reads: the optimiser may not fold a load from fresh memory to an arbitrary value.
        const auto load4 = [](const void* p) {
            const auto* bytes = static_cast<const volatile unsigned char*>(p);
            std::uint32_t w = 0;
            for (int i = 0; i < 4; ++i)
                w |= static_cast<std::uint32_t>(bytes[i]) << (8 * i);
            return w;
        };
        const std::uint32_t wa = load4(&a[63]);
        const std::uint32_t wb = load4(b);
        const std::uint32_t wc = load4(&c->v[15]);
        CHECK(wa == 0xFFFFFFFFu);
        CHECK(wb == 0xFFFFFFFFu);
        CHECK(wc == 0xFFFFFFFFu);
        const std::uint32_t w0 = load4(a);
        float a0 = 0.0f;
        std::memcpy(&a0, &w0, sizeof(float));
        CHECK(std::isnan(a0));
        delete[] a;
        delete b;
        delete c;
        sink = nullptr;
    }
    SUCCEED();
}

// ------------------------------------------------------------------------------------------------ reset

TEST_CASE("a voice reset in the middle of a loud kick leaves no state behind", "[p1-eng-005][fast][reset]") {
    // The reference renderer calls voice.reset() before every render and the plugin resets on transport
    // stop and on a sample rate change. A delay line, ring or filter that reset() forgets would carry the
    // end of the cut kick into the next one. The first note is cut at 3001 samples (inside the loud part).
    const double sr = 48000.0;
    for (const auto& e : corpus()) {
        for (const auto q : {RenderQuality::Reference, RenderQuality::Live}) {
            INFO("entry " << e.name << " quality " << qualityName(q));
            auto fresh = makeVoice(e.effective, q, kG2, 100, 150.0, sr);
            const auto n = static_cast<std::size_t>(fresh->lengthSamples());
            std::vector<float> want(n, 0.0f);
            fresh->process(want.data(), n);

            auto used = makeVoice(e.effective, q, kF1, 127, 150.0, sr);
            std::vector<float> scrap(3001, 0.0f);
            used->process(scrap.data(), scrap.size());
            used->reset();
            used->setParams(e.effective);
            used->setTempo(150.0);
            used->noteOn(kG2, 100);
            std::vector<float> got(n, 0.0f);
            used->process(got.data(), n);
            INFO("first difference " << firstDifference(want, got));
            CHECK(sameBytes(want, got));
        }
    }
}
