// Full-chain aliasing gate (P3-DSP-026, contract section 2, D-311): saw, square, triangle, sine and
// sine-plus-octave layers at every fundamental up to 21.6 kHz through the voice's bus clipper.
// This is BLOCKERS "rich layers at high notes": layer content between 20 and 24 kHz passes the
// half-band transition, is clipped as if it were in band and comes back as inharmonic tones.
//
// Method: held layers read through processTimbre (16384 samples of settling, then a 65536-sample
// Kaiser frame); aliased energy is every bin that is not on a harmonic of the fundamental, up to
// 20 kHz (VoiceProbe.h). Gates: Live below -60 dBFS (the quality the voice picks), Reference below
// -80 dBFS. Every case also requires the fundamental to sound, so silence cannot pass it.
// 44.1 kHz: gated up to 0.4167 fs (18.4 kHz), the half-band passband there; the readings up to
// 20 kHz are reported only, because clipper harmonics fold into 18.4 to 20 kHz at that rate
// whatever the layers do (docs/BLOCKERS.md NOTE P3-DSP-026C).
//
// Tagged [sweep]: ctest label "aliasing".
#include "TestUtils.h"
#include "VoiceProbe.h"
#include "engine/KickVoice.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <string>
#include <thread>
#include <vector>

using namespace km::test::probe;

namespace {

constexpr std::size_t kSettle = 16384, kFrame = 65536;
constexpr int kGridSize = 232;
constexpr double kLiveGate = -60.0, kReferenceGate = -80.0;
/// Sine, triangle, saw, square (Waveform 0 to 3), then sine plus its octave on two layers.
constexpr std::array<const char*, 5> kSignals{"sine", "triangle", "saw", "square", "sine plus octave"};
constexpr int kSineOctave = 4;

double gridHz(int i, double sr) {
    return std::min(65.0 * std::pow(21600.0 / 65.0, static_cast<double>(i) / (kGridSize - 1)), 0.45 * sr);
}

struct Point {
    int signal;
    float levelDb;
    float driveDb;
    int step; ///< grid index
};

struct Reading {
    bool used = false;
    double f0 = 0.0;
    double energy = -400.0;  ///< aliased energy up to the gated band
    double to20k = -400.0;   ///< aliased energy up to 20 kHz (differs from energy at 44.1 kHz only)
    double fundamental = -400.0;
};

/// A tanh +12 dB group on the tok route (the chain cell of the contract).
void addTokGroup(ParamValues& v) {
    v.set(pid::shaper(0, pid::ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(0, pid::ShaperSlot::Route), 0.0f); // tok
    v.set(pid::shaper(0, pid::ShaperSlot::Type), 1.0f);  // tanh
    v.set(pid::shaper(0, pid::ShaperSlot::Drive), 12.0f);
}

Reading measure(const Point& p, double sr, RenderQuality q, bool tokChain, const std::vector<double>& window) {
    Reading r;
    double f0 = gridHz(p.step, sr);
    ParamValues v = silentPatch();
    setClip(v, true, p.driveDb);
    const Layer first = tokChain ? Layer::Tok : Layer::Tail;
    if (p.signal == kSineOctave) {
        // Both tones must run at their own frequency (the voice clamps at 0.45 sr), or their
        // intermodulation would be counted as aliasing.
        if (2.0 * f0 > 0.449 * sr) return r;
        setHeld(v, first, f0, 0, p.levelDb);
        setHeld(v, Layer::Punch, 2.0 * f0, 0, p.levelDb);
    } else {
        setHeld(v, first, f0, p.signal, p.levelDb);
    }
    if (tokChain) addTokGroup(v);
    f0 = probeHz(v, first);
    const auto x = render(v, sr, q, kSettle + kFrame);
    const NonHarmonic all = nonHarmonic(x.data() + kSettle, window, f0, sr, 20000.0);
    const double band = sr < 47000.0 ? 0.4167 * sr : 20000.0;
    r.used = true;
    r.f0 = f0;
    r.to20k = all.energyDbfs;
    r.energy = band < 20000.0 ? nonHarmonic(x.data() + kSettle, window, f0, sr, band).energyDbfs : all.energyDbfs;
    r.fundamental = toneDbfs(x.data() + kSettle, kFrame, f0, sr);
    return r;
}

/// Renders every point on a few worker threads (no Catch macros there).
std::vector<Reading> measureAll(const std::vector<Point>& points, double sr, RenderQuality q, bool tokChain) {
    const auto window = kaiser(kFrame);
    std::vector<Reading> out(points.size());
    std::atomic<std::size_t> next{0};
    auto work = [&] {
        for (std::size_t i = next.fetch_add(1); i < points.size(); i = next.fetch_add(1))
            out[i] = measure(points[i], sr, q, tokChain, window);
    };
    const unsigned threads = std::clamp(std::thread::hardware_concurrency(), 1u, 4u);
    std::vector<std::thread> pool;
    for (unsigned t = 1; t < threads; ++t) pool.emplace_back(work);
    work();
    for (auto& t : pool) t.join();
    return out;
}

/// Grid of one drive: every `stride`-th fundamental, both levels, the signals [0, signals).
std::vector<Point> grid(float driveDb, int stride, int signals) {
    std::vector<Point> p;
    for (int s = 0; s < signals; ++s)
        for (float level : {0.0f, 6.0f})
            for (int i = 0; i < kGridSize; i += stride) p.push_back({s, level, driveDb, i});
    return p;
}

/// Measures, reports one row per signal and level, and gates the worst of each.
void gate(const std::string& block, double sr, RenderQuality q, const std::vector<Point>& points, bool tokChain) {
    const double limit = q == RenderQuality::Reference ? kReferenceGate : kLiveGate;
    const auto readings = measureAll(points, sr, q, tokChain);
    for (std::size_t begin = 0; begin < points.size();) {
        const Point& head = points[begin];
        std::size_t end = begin;
        double worst = -400.0, worstHz = 0.0, worst20k = -400.0, quietest = 400.0;
        for (; end < points.size() && points[end].signal == head.signal && points[end].levelDb == head.levelDb; ++end) {
            const Reading& r = readings[end];
            if (!r.used) continue;
            if (r.energy > worst) {
                worst = r.energy;
                worstHz = r.f0;
            }
            worst20k = std::max(worst20k, r.to20k);
            if (r.f0 <= 0.35 * sr) quietest = std::min(quietest, r.fundamental);
        }
        begin = end;
        const std::string name = block + ", " + kSignals[static_cast<std::size_t>(head.signal)] + " " +
                                 std::to_string(static_cast<int>(head.levelDb)) + " dB";
        const std::string mode = std::string(qualityName(q)) + " " + std::to_string(static_cast<int>(sr)) + " Hz";
        km::test::reportAliasing(name, mode, head.driveDb, worst, limit);
        if (sr < 47000.0)
            km::test::reportAliasing(name, mode + ", to 20 kHz (not gated, P3-DSP-026C)", head.driveDb, worst20k, limit);
        INFO(name << ", " << mode << ", bus drive " << head.driveDb << " dB: worst " << worst << " dBFS at f0 " << worstHz
                  << " Hz (limit " << limit << ")");
        CHECK(quietest > -12.0); // the layer sounds
        CHECK(worst < limit);
    }
}

void gateLive(double sr) {
    auto points = grid(3.0f, 1, 5);
    const auto driven = grid(12.0f, 4, 5);
    points.insert(points.end(), driven.begin(), driven.end());
    gate("voice rich layers", sr, RenderQuality::Live, points, false);
}

void gateReference(double sr) {
    auto points = grid(3.0f, 4, 5);
    const auto driven = grid(12.0f, 4, 5);
    points.insert(points.end(), driven.begin(), driven.end());
    gate("voice rich layers", sr, RenderQuality::Reference, points, false);
}

} // namespace

TEST_CASE("rich layers at every fundamental stay under the Live aliasing gate at 48 kHz", "[voice][sweep][rich]") {
    gateLive(48000.0);
}

TEST_CASE("rich layers at every fundamental stay under the Live aliasing gate at 96 kHz", "[voice][sweep][rich]") {
    gateLive(96000.0);
}

TEST_CASE("rich layers stay under the Live aliasing gate at 44.1 kHz up to 0.4167 fs", "[voice][sweep][rich]") {
    gateLive(44100.0);
}

TEST_CASE("rich layers stay under the Reference aliasing gate at 48 kHz", "[voice][sweep][rich]") {
    gateReference(48000.0);
}

TEST_CASE("rich layers stay under the Reference aliasing gate at 96 kHz", "[voice][sweep][rich]") {
    gateReference(96000.0);
}

TEST_CASE("rich layers stay under the Reference aliasing gate at 44.1 kHz up to 0.4167 fs", "[voice][sweep][rich]") {
    gateReference(44100.0);
}

TEST_CASE("rich layers through a tanh group on the tok chain stay under both aliasing gates", "[voice][sweep][rich]") {
    // A layer-chain group sees the raw layer: a band-limit on the bus alone does not protect it
    // (contract section 1, fallback). Sine plus octave has one tone outside the chain, so it is
    // covered by the cases above and left out here.
    const auto points = grid(3.0f, 8, kSineOctave);
    gate("voice tok chain tanh +12 dB", 48000.0, RenderQuality::Live, points, true);
    gate("voice tok chain tanh +12 dB", 48000.0, RenderQuality::Reference, points, true);
}

TEST_CASE("rich layer harness control: a bare tanh clipper without a band-limit reads the defect",
          "[voice][sweep][rich]") {
    // The same held square layer, rendered with the bus clipper off and clipped by a bare stage:
    // the harness must see the BLOCKERS defect (its worst fundamental on the grid, 8.1 kHz), so a pass
    // above is real.
    ParamValues v = silentPatch();
    setClip(v, false, 0.0f);
    setHeld(v, Layer::Tail, 8104.6, 3, 6.0f);
    const double f0 = probeHz(v, Layer::Tail);
    const auto window = kaiser(kFrame);
    for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
        auto x = render(v, 48000.0, q, kSettle + kFrame);
        bareClipper(x, 48000.0, q, 3.0);
        const NonHarmonic r = nonHarmonic(x.data() + kSettle, window, f0, 48000.0);
        INFO(qualityName(q) << ": " << r.energyDbfs << " dBFS aliased, worst " << r.worstDbfs << " at " << r.worstHz << " Hz");
        CHECK(r.energyDbfs > kLiveGate);
    }
}
