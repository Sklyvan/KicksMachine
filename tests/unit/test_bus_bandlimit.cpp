// Bus band-limiter in front of the bus clipper (P3-DSP-026, contract section 1, D-310).
//
// Spec: elliptic low-pass at the base rate, coefficients as fractions of fs: ripple at most 0.1 dB
// to 0.375 fs, at least 90 dB down from 0.4167 fs, minimum phase, double-precision biquads; in the
// voice only when the bus clipper is on, after the DC blocker and BEFORE the clipper, its DC group
// delay compensated so the onset stays on sample 0.
//
// Two layers of tests:
//  - the block: km::dsp::BusBandLimit in dsp/BusBandLimit.h (dsp-block-template interface:
//    prepare(sampleRate, maxBlock), reset(), process(float*, n), latencyExact() = DC group delay
//    in base-rate samples). The cases fail while that header does not exist;
//  - the voice, black box (VoiceProbe.h): response of the clipper path, position of the filter
//    relative to the clipper, latency compensation, block independence.
#include "AllocCounter.h"
#include "TestUtils.h"
#include "VoiceProbe.h"
#include "dsp/Denormals.h"
#include "engine/KickVoice.h"
#include "engine/RenderKey.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

#if __has_include("dsp/BusBandLimit.h")
#include "dsp/BusBandLimit.h"
#define KM_HAS_BUS_BANDLIMIT 1
#else
#define KM_HAS_BUS_BANDLIMIT 0
#endif

using namespace km::test::probe;

namespace {

#if KM_HAS_BUS_BANDLIMIT
constexpr std::array<double, 6> kRates{44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};

std::vector<float> impulseResponse(double sr, std::size_t n) {
    km::dsp::BusBandLimit f;
    f.prepare(sr, static_cast<int>(n));
    std::vector<float> x(n, 0.0f);
    x[0] = 1.0f;
    f.process(x.data(), x.size());
    return x;
}

std::vector<float> noise(std::size_t n, std::uint32_t seed) {
    std::vector<float> x(n);
    for (auto& v : x) {
        seed = seed * 1664525u + 1013904223u;
        v = static_cast<float>(seed >> 8) / static_cast<float>(1u << 23) - 1.0f;
    }
    return x;
}
#else
constexpr const char* kMissing = "dsp/BusBandLimit.h does not exist: km::dsp::BusBandLimit (prepare, reset, process, "
                                 "latencyExact) is not implemented (P3-DSP-026, D-310)";
#endif

/// The clipper path must really contain the filter before a property of that path means anything.
void requireBandLimited(double sr, RenderQuality q) {
    const double att = stopbandAttenuationDb(sr, q);
    INFO("no band-limiter in the bus clipper path: a 0.4375 fs tone is only " << att << " dB down at " << sr << " Hz, "
                                                                              << qualityName(q));
    REQUIRE(att > 60.0);
}

struct Response {
    double passDb = 0.0;  ///< largest |gain| deviation from 0 dB up to 0.374 fs, against a bare clipper
    double passHz = 0.0;
    double stopDb = -400.0; ///< largest gain from 0.4170 fs to Nyquist, against the clipper-off render
    double stopHz = 0.0;
};

/// Gain of the clipper path for the voice's noise layer at -60 dBFS, where the tanh is linear.
Response clipperPathResponse(double sr, RenderQuality q) {
    ParamValues v = silentPatch();
    setNoise(v, -60.0f);
    setClip(v, true, 0.0f);
    const std::size_t n = std::size_t{1} << 17;
    const auto on = render(v, sr, q, n);
    setClip(v, false, 0.0f);
    const auto off = render(v, sr, q, n);
    auto bare = off;
    bareClipper(bare, sr, q, 0.0);

    constexpr std::size_t frame = 8192, band = 8;
    const auto pOn = averagePower(on, frame, frame);
    const auto pOff = averagePower(off, frame, frame);
    const auto pBare = averagePower(bare, frame, frame);
    const double binHz = sr / static_cast<double>(frame);
    Response r;
    for (std::size_t b = 4; b + band <= pOn.size(); b += band) {
        double num = 0.0, denOff = 0.0, denBare = 0.0;
        for (std::size_t k = b; k < b + band; ++k) {
            num += pOn[k];
            denOff += pOff[k];
            denBare += pBare[k];
        }
        const double lo = static_cast<double>(b) * binHz, hi = static_cast<double>(b + band - 1) * binHz;
        if (lo >= 100.0 && hi <= 0.374 * sr) {
            const double db = 10.0 * std::log10(num / denBare + 1e-40);
            if (std::abs(db) > std::abs(r.passDb)) {
                r.passDb = db;
                r.passHz = lo;
            }
        }
        if (lo >= 0.4170 * sr) {
            const double db = 10.0 * std::log10(num / denOff + 1e-40);
            if (db > r.stopDb) {
                r.stopDb = db;
                r.stopHz = lo;
            }
        }
    }
    return r;
}

/// First sample at or above a quarter of the peak of the first 5 ms.
long onset(const std::vector<float>& x, double sr) {
    const auto n = std::min(x.size(), static_cast<std::size_t>(0.005 * sr));
    float peak = 0.0f;
    for (std::size_t i = 0; i < n; ++i) peak = std::max(peak, std::abs(x[i]));
    for (std::size_t i = 0; i < n; ++i)
        if (std::abs(x[i]) >= 0.25f * peak) return static_cast<long>(i);
    return -1;
}

/// Delay of `a` against `b` at `hz`, in samples (positive: a is later).
double delaySamples(const std::vector<float>& a, const std::vector<float>& b, std::size_t from, std::size_t n, double hz,
                    double sr) {
    const std::complex<double> ra = dftAt(a.data() + from, n, hz, sr), rb = dftAt(b.data() + from, n, hz, sr);
    return -std::arg(ra * std::conj(rb)) * sr / (2.0 * std::numbers::pi * hz);
}

} // namespace

// ---- The block ----

TEST_CASE("bus band-limit: 0.1 dB to 0.375 fs and at least 90 dB down from 0.4167 fs at every rate",
          "[p3-dsp-026][bandlimit]") {
#if KM_HAS_BUS_BANDLIMIT
    constexpr std::size_t n = std::size_t{1} << 16;
    for (const double sr : kRates) {
        const auto h = impulseResponse(sr, n);
        std::vector<std::complex<double>> a(h.begin(), h.end());
        km::test::fftInPlace(a);
        double passLo = 400.0, passHi = -400.0, stop = -400.0;
        std::size_t stopBin = 0;
        for (std::size_t k = 0; k <= n / 2; ++k) {
            const double f = static_cast<double>(k) / static_cast<double>(n); // fraction of fs
            const double db = 20.0 * std::log10(std::abs(a[k]) + 1e-40);
            if (f <= 0.375) {
                passLo = std::min(passLo, db);
                passHi = std::max(passHi, db);
            }
            if (f >= 0.4167 && db > stop) {
                stop = db;
                stopBin = k;
            }
        }
        INFO(sr << " Hz: passband " << passLo << " to " << passHi << " dB, stopband worst " << stop << " dB at "
                << static_cast<double>(stopBin) / n << " fs");
        CHECK(passLo >= -0.101);
        CHECK(passHi <= 0.101);
        CHECK(stop <= -90.0);
    }
#else
    FAIL(kMissing);
#endif
}

TEST_CASE("bus band-limit: minimum phase, short and truthful delay, stable poles", "[p3-dsp-026][bandlimit]") {
#if KM_HAS_BUS_BANDLIMIT
    constexpr std::size_t n = std::size_t{1} << 16;
    double atFirstRate = 0.0;
    for (const double sr : kRates) {
        const auto h = impulseResponse(sr, n);
        double sum = 0.0, moment = 0.0, total = 0.0, tail = 0.0;
        std::size_t peak = 0;
        for (std::size_t i = 0; i < n; ++i) {
            const double v = h[i];
            sum += v;
            moment += static_cast<double>(i) * v;
            total += v * v;
            if (i >= 4096) tail += v * v;
            if (std::abs(h[i]) > std::abs(h[peak])) peak = i;
        }
        const double dcDelay = moment / sum; // first moment over sum: the group delay at DC
        km::dsp::BusBandLimit f;
        f.prepare(sr, 512);
        INFO(sr << " Hz: DC delay " << dcDelay << " samples, latencyExact " << f.latencyExact() << ", peak at " << peak);
        CHECK(peak <= 6); // a minimum-phase filter has its energy up front: no pre-ringing
        CHECK(dcDelay > 0.0);
        CHECK(dcDelay <= 16.0); // contract: above that the passband edge moves and is logged
        CHECK(std::abs(f.latencyExact() - dcDelay) < 0.05);
        CHECK(tail < 1e-20 * total); // every pole inside the unit circle, ringing dies
        if (atFirstRate == 0.0) atFirstRate = dcDelay;
        CHECK(std::abs(dcDelay - atFirstRate) < 0.01); // one coefficient set as fractions of fs
    }
#else
    FAIL(kMissing);
#endif
}

TEST_CASE("bus band-limit: NaN, infinity, 1e30 and denormals do not stick", "[p3-dsp-026][bandlimit]") {
#if KM_HAS_BUS_BANDLIMIT
    const km::dsp::ScopedNoDenormals noDenormals; // as inside the voice (D-154)
    const auto probe = noise(512, 7u);
    km::dsp::BusBandLimit f;
    f.prepare(48000.0, 512);
    auto fresh = probe;
    f.process(fresh.data(), fresh.size());

    std::vector<float> huge(512, 0.0f);
    huge[0] = 1e30f;
    huge[1] = -1e30f;
    f.reset();
    f.process(huge.data(), huge.size());
    CHECK(km::test::allFinite(huge));

    for (const float bad : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                            -std::numeric_limits<float>::infinity(), 1e-42f}) {
        std::vector<float> x(512, 0.25f);
        x[3] = bad;
        f.reset();
        f.process(x.data(), x.size());
        f.reset(); // a note-on clears whatever got into the state
        auto again = probe;
        f.process(again.data(), again.size());
        INFO("after " << bad);
        CHECK(again == fresh);
    }

    // A burst, then silence: the tail decays to nothing.
    f.reset();
    auto burst = noise(4096, 9u);
    f.process(burst.data(), burst.size());
    std::vector<float> silence(48000, 0.0f);
    f.process(silence.data(), silence.size());
    CHECK(km::test::allFinite(silence));
    float late = 0.0f;
    for (std::size_t i = 24000; i < silence.size(); ++i) late = std::max(late, std::abs(silence[i]));
    CHECK(late < 1e-20f);
#else
    FAIL(kMissing);
#endif
}

TEST_CASE("bus band-limit: block sizes and reset leave the output bit-identical", "[p3-dsp-026][bandlimit]") {
#if KM_HAS_BUS_BANDLIMIT
    const auto in = noise(10000, 11u);
    km::dsp::BusBandLimit f;
    f.prepare(48000.0, 4096);
    auto whole = in;
    f.process(whole.data(), whole.size());
    for (const std::size_t block : {std::size_t{1}, std::size_t{7}, std::size_t{32}, std::size_t{33}, std::size_t{509},
                                    std::size_t{4096}}) {
        f.reset();
        auto x = in;
        for (std::size_t i = 0; i < x.size(); i += block) f.process(x.data() + i, std::min(block, x.size() - i));
        INFO("block " << block);
        CHECK(x == whole);
    }
#else
    FAIL(kMissing);
#endif
}

// ---- The voice ----

TEST_CASE("the bus clipper path is band-limited to 0.4167 fs and flat to 0.375 fs", "[p3-dsp-026][bandlimit][voice]") {
    struct Cell {
        double sr;
        RenderQuality q;
    };
    for (const Cell c : {Cell{44100.0, RenderQuality::Live}, Cell{44100.0, RenderQuality::Reference},
                         Cell{48000.0, RenderQuality::Eco}, Cell{48000.0, RenderQuality::Live},
                         Cell{48000.0, RenderQuality::LiveHq}, Cell{48000.0, RenderQuality::Reference},
                         Cell{96000.0, RenderQuality::Live}, Cell{96000.0, RenderQuality::Reference},
                         Cell{192000.0, RenderQuality::Live}}) {
        const Response r = clipperPathResponse(c.sr, c.q);
        INFO(qualityName(c.q) << " at " << c.sr << " Hz: passband " << r.passDb << " dB at " << r.passHz
                              << " Hz, stopband " << r.stopDb << " dB at " << r.stopHz << " Hz");
        CHECK(std::abs(r.passDb) <= 0.15);
        CHECK(r.stopDb <= -90.0);
    }
}

TEST_CASE("the band-limit sits before the bus clipper: a tone above 0.4167 fs makes no difference tones",
          "[p3-dsp-026][bandlimit][voice]") {
    // A low tone and a tone above 0.4167 fs into a +12 dB clipper. Without the filter, or with it
    // behind the clipper, the odd nonlinearity puts f_hi - 2k f_lo into the passband.
    constexpr std::size_t settle = 16384, frame = 32768;
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const double highFraction : {0.41875, 0.4375, 0.448}) { // just past the edge to near the clamp
            for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
                ParamValues lowOnly = silentPatch();
                setClip(lowOnly, true, 12.0f);
                setHeld(lowOnly, Layer::Tail, 0.020771 * sr, 0, 0.0f);
                ParamValues both = lowOnly;
                setHeld(both, Layer::Tok, highFraction * sr, 0, 0.0f);
                const double fLo = probeHz(both, Layer::Tail), fHi = probeHz(both, Layer::Tok);
                const auto a = render(lowOnly, sr, q, settle + frame);
                const auto b = render(both, sr, q, settle + frame);
                int checked = 0;
                for (int k = 1; k <= 6; ++k) {
                    const double f = fHi - 2.0 * k * fLo;
                    if (f <= 200.0 || f >= 0.374 * sr) continue;
                    if (std::abs(f - std::round(f / fLo) * fLo) < 30.0) continue; // on a harmonic of the low tone
                    const double control = toneDbfs(a.data() + settle, frame, f, sr);
                    const double with = toneDbfs(b.data() + settle, frame, f, sr);
                    INFO(qualityName(q) << " at " << sr << " Hz, high tone " << fHi << " Hz: " << with << " dBFS at " << f
                                        << " Hz (low tone alone " << control << ")");
                    CHECK(with < std::max(control + 6.0, -80.0));
                    ++checked;
                }
                CHECK(checked >= 3);
            }
        }
    }
}

TEST_CASE("with the bus clipper off nothing is band-limited", "[p3-dsp-026][bandlimit][voice][guard]") {
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
            ParamValues v = silentPatch();
            setClip(v, false, 0.0f);
            setHeld(v, Layer::Tail, 0.4375 * sr, 0, 0.0f);
            const auto x = render(v, sr, q, 32768);
            const double db = toneDbfs(x.data() + 8192, 16384, probeHz(v, Layer::Tail), sr);
            INFO(qualityName(q) << " at " << sr << " Hz: " << db << " dBFS");
            CHECK(std::abs(db) < 0.01);
        }
    }
}

TEST_CASE("the band-limit delay is compensated: the tok onset stays on sample 0", "[p3-dsp-026][bandlimit][voice][latency]") {
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const RenderQuality q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::Reference}) {
            requireBandLimited(sr, q);
            for (const float drive : {0.0f, 12.0f}) {
                for (const int note : {30, 41, 60}) {
                    ParamValues v; // the default tok, started at its peak: an impulse-like onset
                    for (const Layer l : kAllLayers)
                        v.set(pid::layer(l, LayerSlot::Enabled), l == Layer::Tok ? 1.0f : 0.0f);
                    v.set(pid::layer(Layer::Tok, LayerSlot::StartPhase), 0.25f);
                    v.set(pid::layer(Layer::Tok, LayerSlot::AmpAttack), 0.0f);
                    setClip(v, true, drive);
                    const long on = onset(render(v, sr, q, 4096, note), sr);
                    setClip(v, false, drive);
                    const long off = onset(render(v, sr, q, 4096, note), sr);
                    INFO(qualityName(q) << " at " << sr << " Hz, drive " << drive << ", note " << note << ": onset " << on
                                        << " (clipper off " << off << ")");
                    CHECK(off == 0);
                    CHECK(on >= 0);
                    CHECK(on <= 1);
                }
            }
        }
    }
}

TEST_CASE("the band-limit delay is compensated: 50 and 150 Hz align with the clipper-off render",
          "[p3-dsp-026][bandlimit][voice][latency]") {
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const RenderQuality q : {RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
            requireBandLimited(sr, q);
            for (const double hz : {50.0, 150.0}) {
                // -40 dBFS into 0 dB of drive: the tanh is linear. Two layer chains: the tail runs
                // through a 0 dB tanh group (a band-limit there counts in the graph latency), the
                // rumble goes straight to the bus.
                for (const Layer layer : {Layer::Tail, Layer::Rumble}) {
                    ParamValues v = silentPatch();
                    setHeld(v, layer, hz, 0, -40.0f);
                    if (layer == Layer::Tail) {
                        v.set(pid::shaper(0, pid::ShaperSlot::Enabled), 1.0f);
                        v.set(pid::shaper(0, pid::ShaperSlot::Route), 3.0f); // tail
                        v.set(pid::shaper(0, pid::ShaperSlot::Drive), 0.0f);
                    }
                    const std::size_t from = 16384, n = 65536;
                    const auto on = render(v, sr, q, from + n);
                    ParamValues ref = silentPatch();
                    setHeld(ref, layer, hz, 0, -40.0f);
                    setClip(ref, false, 0.0f);
                    const auto off = render(ref, sr, q, from + n);
                    const double d = delaySamples(on, off, from, n, probeHz(v, layer), sr);
                    INFO(qualityName(q) << " at " << sr << " Hz, " << hz << " Hz on "
                                        << (layer == Layer::Tail ? "the grouped tail" : "the rumble") << ": " << d
                                        << " samples late");
                    CHECK(std::abs(d) < 0.1);
                }
            }
        }
    }
}

TEST_CASE("the band-limited voice is block independent, reuses cleanly and allocates nothing",
          "[p3-dsp-026][bandlimit][voice][rt]") {
    for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
        requireBandLimited(48000.0, q);
        ParamValues v;
        setNoise(v, -12.0f);
        v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 9.0f);
        constexpr std::size_t n = 24000;
        auto pull = [&](KickVoice& voice, std::size_t block, int note) {
            voice.noteOn(note, 127);
            std::vector<float> x(n);
            for (std::size_t i = 0; i < n; i += block) voice.process(x.data() + i, std::min(block, n - i));
            return x;
        };
        auto first = makeVoice(v, 48000.0, q);
        const auto whole = pull(*first, n, 41);
        for (const std::size_t block : {std::size_t{1}, std::size_t{32}, std::size_t{33}, std::size_t{509}, std::size_t{4096}}) {
            auto voice = makeVoice(v, 48000.0, q);
            INFO(qualityName(q) << ", block " << block);
            CHECK(pull(*voice, block, 41) == whole);
        }
        // A voice that played another note to the end is as good as a new one.
        auto reused = makeVoice(v, 48000.0, q);
        (void)pull(*reused, 64, 60);
        reused->reset();
        CHECK(pull(*reused, 64, 41) == whole);

        if (!km::test::allocCounterActive()) SKIP("allocation counting is compiled out under sanitizers");
        std::vector<float> out(256);
        const long before = km::test::audioThreadAllocations();
        {
            const km::test::AudioThreadScope audio;
            for (int i = 0; i < 9; ++i) {
                reused->noteOn(30 + 4 * i, 100);
                for (int b = 0; b < 4; ++b) reused->process(out.data(), out.size());
            }
        }
        CHECK(km::test::audioThreadAllocations() == before);
    }
}

TEST_CASE("the band-limit changes the sound of every clipped kick: KM_DSP_VERSION is at least 6",
          "[p3-dsp-026][bandlimit]") {
    CHECK(km::engine::kDspVersion >= 6);
}
