// LayerGraph (P1-ENG-003): description, JSON loader and the runtime graph. See LayerGraph.h,
// docs/contracts/P1-ENG-003.md and DECISIONS D-253.
#include "engine/LayerGraph.h"

#include "dsp/AllpassDisperser.h"
#include "dsp/BusBandLimit.h"
#include "dsp/CombFilter.h"
#include "dsp/Denormals.h"
#include "dsp/FdnReverb.h"
#include "dsp/MovingBell.h"
#include "dsp/Oversampler.h"
#include "dsp/Phaser.h"
#include "dsp/PlateReverb.h"
#include "dsp/ResonatorBank.h"
#include "dsp/RingModulator.h"
#include "dsp/StaticEq.h"
#include "dsp/Waveshapers.h"
#include "engine/LevelLanes.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <span>
#include <tuple>

namespace km::engine {

namespace {

using dsp::RenderQuality;
namespace sh = dsp::shape;

constexpr std::size_t kNumShaperTypes = 11;
constexpr std::size_t kMaxPasses = 5;
constexpr std::size_t kMaxSegments = pid::kNumShaperGroups; // a segment holds at least one group
/// Hold-off after the last sounding source (D-254): reverb first arrivals after the predelay, and a
/// margin after a flanger's delay.
constexpr double kHoldMarginSeconds = 0.01;

/// Registry order of `shpX.type` (ParamRegistry.cpp kShaperTypes).
using ShaperTypes = std::tuple<sh::HardClip, sh::Tanh, sh::Cubic, sh::SineFold, sh::Overdrive, sh::Diode,
                               sh::Waveshaper, sh::Inflator, sh::HalfSine, sh::Wavefolder, sh::Bitcrusher>;
static_assert(std::tuple_size_v<ShaperTypes> == kNumShaperTypes);

/// Calls f(std::integral_constant<std::size_t, I>) for the runtime index `type`.
template <typename F, std::size_t... I>
void dispatchType(std::size_t type, F&& f, std::index_sequence<I...>) noexcept {
    ((type == I ? (f(std::integral_constant<std::size_t, I>{}), 0) : 0), ...);
}
template <typename F>
void withShaperType(std::size_t type, F&& f) noexcept {
    dispatchType(std::min(type, kNumShaperTypes - 1), f, std::make_index_sequence<kNumShaperTypes>{});
}
template <std::size_t I>
using StageOf = dsp::ShaperStage<std::tuple_element_t<I, ShaperTypes>>;

/// Drive of a group in dB, with lanes the highest one they reach (D-696). What is judged by the drive takes this one.
float highestDriveDb(const ParamValues& v, std::uint32_t group) noexcept KM_REALTIME {
    return highestLevelDb(v, pid::shaper(group, pid::ShaperSlot::Drive));
}

/// Character (`shpX.shape`, 0 to 1, D-645): higher is more overtones, 0.5 is the shape's own default.
/// Diode: how much further the negative half reaches. Inflator: the curve, -50 to +50 %. Wavefolder:
/// the corners, round to sharp. Waveshaper: the curve, one per quarter from the softest knee to the
/// hardest: atan, algebraic, tanh, cubic, hard clip (D-676). The other shapes do not read it: the bitcrusher plays 8 bits whatever it says (D-673), and
/// the rest have nothing to set. Above +36 dB of drive the diode's
/// upper half closes, from 1 at +36 dB to 0.5 at +44 dB: a more lopsided diode aliases over -60 dBFS there.
/// The graph reads both once per note, so neither moves under a sounding one.
template <typename Fn>
void setCharacter(dsp::ShaperStage<Fn>& stage, const ParamValues& v, std::uint32_t group) noexcept KM_REALTIME {
    const float character = v.get(pid::shaper(group, pid::ShaperSlot::Shape));
    const double c = std::clamp(static_cast<double>(character), 0.0, 1.0);
    Fn fn = stage.shaper();
    if constexpr (std::is_same_v<Fn, sh::Diode>) {
        const double driveDb = static_cast<double>(highestDriveDb(v, group));
        fn.setAsymmetry(std::min(c, std::clamp(1.0 - (driveDb - 36.0) / 16.0, 0.5, 1.0)));
    } else if constexpr (std::is_same_v<Fn, sh::Inflator>) fn.setCurve(c - 0.5);
    else if constexpr (std::is_same_v<Fn, sh::Wavefolder>) fn.setSoftness(c <= 0.5 ? 1.0 - c : 0.75 - 0.5 * c);
    else if constexpr (std::is_same_v<Fn, sh::Waveshaper>) {
        using C = sh::Waveshaper::Curve;
        constexpr std::array<C, 5> kSoftToHard{C::Atan, C::Algebraic, C::Tanh, C::Cubic, C::HardClip};
        fn.setCurve(kSoftToHard[static_cast<std::size_t>(c * 4.0 + 0.5)]);
    } else return;
    stage.setShaper(fn);
}

/// Bias of a shaper group (`shpX.bias`, D-646): what is added to the shape's argument, after the drive.
/// Its range closes from 1 at +30 dB of drive to 0 at +44 dB: beyond, a live overdrive, diode or inflator
/// would alias over -60 dBFS, and a loud signal hardly feels an offset of 1 on an argument of 60 anyway.
float groupBias(const ParamValues& v, std::uint32_t group) noexcept KM_REALTIME {
    const float most = std::clamp(1.0f - (highestDriveDb(v, group) - 30.0f) / 14.0f, 0.0f, 1.0f);
    return std::clamp(v.get(pid::shaper(group, pid::ShaperSlot::Bias)), -most, most);
}

/// Reverb Damping (`revX.damping`, D-674): the loop's shelf at it aims the highs at decay time x Damping / this. From
/// here up, the default included, they decay as slowly as the lows, which is what every kick had before.
constexpr float kUndampedHz = 8000.0f;

/// Reverb modulation (`revX.mod`, D-675): how far the delays of the reverb move, in ms. At the default, 0.2,
/// it is what every kick had before: none in the FDN, 0.5 ms in the plate. The plate goes down to none at 0,
/// the FDN has nothing below the default. The rates are the blocks' own.
constexpr float kModDefault = 0.2f, kPlateModMs = 0.5f, kFdnModRateHz = 0.7f, kPlateModRateHz = 1.0f;
float reverbModMs(float mod, bool plate) noexcept {
    const float atDefault = plate ? kPlateModMs : 0.0f;
    if (mod <= kModDefault) return atDefault * (mod / kModDefault);
    const float most = plate ? dsp::PlateReverb::kMaxModDepthMs : dsp::FdnCore::kMaxModDepthMs;
    return atDefault + (most - atDefault) * ((mod - kModDefault) / (1.0f - kModDefault));
}

/// Reverb Size (`revX.size`, D-678): the factor on the reverb's delays, 0.5 at 0, exactly 1 at the default of 0.5,
/// and at 1 the largest that fits, for the plate at 192 kHz, into the memory that both types of a reverb share.
/// A polynomial and no pow(): the factor picks whole delay lengths, so its last bit must not depend on the platform.
constexpr float reverbSize(float size) noexcept { return (5.0f + size * (7.0f + 6.0f * size)) / 10.0f; }
constexpr float kMaxReverbSize = reverbSize(1.0f);
static_assert(reverbSize(0.5f) == 1.0f && reverbSize(0.0f) == 0.5f);

float dbToGain(float db) noexcept { return static_cast<float>(std::pow(10.0, static_cast<double>(db) / 20.0)); }

/// Linear drive of a shaper group for its drive in dB, with the voice clipper's tie rule at the
/// 4x / 8x switch (D-232, D-357): the float nearest to 10^(3/20) is 3e-8 above the double
/// threshold kLiveHqGainThreshold, so up to and including +3 dB the drive is the largest float that
/// does not exceed it. A change of at most one float step at the tie; a slope-1 group at +3.0 dB
/// fed full scale then stays at the low tier, as the bus clipper does.
float groupDrive(float db) noexcept {
    float g = dbToGain(db);
    if (static_cast<double>(db) <= 3.0 && static_cast<double>(g) > dsp::kLiveHqGainThreshold)
        g = std::nextafter(g, 0.0f);
    return g;
}

/// Bell types (ParamRegistry.cpp kBellTypes): bell, lowCut, highCut, lowShelf, highShelf, notch, bandPass.
dsp::RbjType rbjTypeFor(int type) noexcept {
    switch (type) {
    case 1: return dsp::RbjType::LowCut;
    case 2: return dsp::RbjType::HighCut;
    case 3: return dsp::RbjType::LowShelf;
    case 4: return dsp::RbjType::HighShelf;
    case 5: return dsp::RbjType::Notch;
    case 6: return dsp::RbjType::BandPass;
    default: return dsp::RbjType::Peak;
    }
}

bool kindReserved(BlockKind k) noexcept {
    return k == BlockKind::Vocoder || k == BlockKind::Formant || k == BlockKind::Multiband || k == BlockKind::Transient;
}

pid::Fx fxOf(BlockKind k) noexcept {
    return static_cast<pid::Fx>(static_cast<int>(k) - static_cast<int>(BlockKind::Flanger));
}

/// Registry parameter of a block's route and position.
struct BlockKeys {
    ParamId enabled, route, position;
};
BlockKeys keysOf(BlockKind k, std::uint32_t index) noexcept {
    if (k == BlockKind::ShaperGroup)
        return {pid::shaper(index, pid::ShaperSlot::Enabled), pid::shaper(index, pid::ShaperSlot::Route),
                pid::shaper(index, pid::ShaperSlot::Position)};
    if (k == BlockKind::EqBell)
        return {pid::bell(index, pid::BellSlot::Enabled), pid::bell(index, pid::BellSlot::Route),
                pid::bell(index, pid::BellSlot::Position)};
    const auto f = fxOf(k);
    return {pid::fx(f, pid::kFxEnabled), pid::fx(f, pid::kFxRoute), pid::fx(f, pid::kFxPosition)};
}

/// A shaper group that runs inside an oversampling segment: active and mix above 0.
bool runShaper(const ParamValues& v, const GraphBlock& b) noexcept {
    return b.kind == BlockKind::ShaperGroup && b.active && v.get(pid::shaper(b.index, pid::ShaperSlot::Mix)) > 0.0f;
}
/// Blocks that may sit inside a segment between two shaper groups: bells and inactive groups.
bool insideRun(const ParamValues& v, const GraphBlock& b) noexcept {
    return runShaper(v, b) || b.kind == BlockKind::EqBell || (b.kind == BlockKind::ShaperGroup && !b.active);
}
/// Segments of one chain (contract section 2): calls f(first, last) for every maximal run that
/// starts and ends at a running shaper group with only bells and inactive groups between.
template <typename F>
void forEachSegment(const ParamValues& v, const GraphBlock* blocks, std::size_t count, F&& f) noexcept {
    std::size_t i = 0;
    while (i < count) {
        if (!runShaper(v, blocks[i])) {
            ++i;
            continue;
        }
        std::size_t last = i, k = i + 1;
        while (k < count && insideRun(v, blocks[k])) {
            if (runShaper(v, blocks[k])) last = k;
            ++k;
        }
        f(i, last);
        i = last + 1;
    }
}

// ------------------------------------------------------------------ the stage walk (D-190, D-232)
// NonlinearStage's walk (walkStages, visitLevel) evaluated on runtime-selected stages: the shaper
// type of a group is a runtime value here, so the walk dispatches per stage and reads the
// compile-time traits (monotone saturator) of the selected type. Same formulas, same thresholds.
struct Walk {
    double level = 1.0, composite = 1.0;
    bool hq = false, over16 = false, overDrive3dB = false, nonFinite = false;
    int outside = 0, unpairable = 0, corners = 0;
    std::array<std::uint8_t, pid::kNumShaperGroups> outsideOf{}; ///< passes of each group in `outside` (walkSegment)
    double maxArg = 0.0;
};

void noteArgument(double arg, double& maxArg) noexcept {
    if (!(arg <= maxArg)) maxArg = arg != arg ? std::numeric_limits<double>::infinity() : arg;
}

template <typename S>
void walkShaper(const S& s, Walk& w, bool countIt, double bias = 0.0) noexcept {
    constexpr double kMax = std::numeric_limits<double>::max();
    if (bias != 0.0) { // The bias shifts the argument: every rule is judged at an input peak that much higher.
        const double shift = s.biasAtInput(bias), peak = s.biasedOutputPeak(w.level, bias);
        w.level += shift;
        w.composite += shift;
        walkShaper(s, w, countIt);
        w.level = peak;
        return;
    }
    if (countIt) {
        const double drive = std::abs(static_cast<double>(s.nominalDrive()));
        const double arg = w.level * drive;
        if (!(arg <= kMax)) w.nonFinite = true;
        if (!(arg <= dsp::kSixteenXAboveDrive)) w.over16 = true;
        const double lv = w.level < 1.0 ? 1.0 : w.level;
        const double weighted = lv * s.compositeGain(lv);
        if (!(weighted <= kMax)) w.nonFinite = true;
        noteArgument(weighted, w.maxArg);
        const bool linear = s.linearOver(w.level);
        if (!linear) {
            ++w.outside;
            const bool pairable = dsp::stageIsMonotoneSaturator<S>() &&
                                  !(s.presetsKeepOrder() && s.requestedOrder() != dsp::AdaaOrder::Second);
            if (!pairable) ++w.unpairable;
            else if (s.hasCorner() && ++w.corners > 1) ++w.unpairable;
        }
        if (!(arg <= dsp::kLiveHqAboveDrive)) w.overDrive3dB = true;
    }
    const double g = s.smallSignalGain();
    const double gc = s.compositeGain(w.level);
    if (s.argumentOver(w.level)) w.hq = true;
    if (dsp::liveQualityForGain(w.level * g, s.liveHqSwitchLevel()) == RenderQuality::LiveHq) w.hq = true;
    if (dsp::liveQualityForGain(w.composite * gc, dsp::kLiveHqGainThreshold) == RenderQuality::LiveHq) w.hq = true;
    w.level = s.outputPeak(w.level);
    w.composite *= gc * std::abs(static_cast<double>(s.outputGain()));
}

/// Rates the bell bound covers: every host rate from 32 to 384 kHz and the oversampled rates of
/// the segments (up to 8x 192 kHz), where a bell inside a segment runs.
constexpr std::array<double, 11> kBoundRates = {32000.0,  44100.0,  48000.0,  88200.0,  96000.0,  176400.0,
                                                192000.0, 352800.0, 384000.0, 768000.0, 1536000.0};
constexpr std::size_t kNumBoundRates = kBoundRates.size();

/// L1 norm (sum of |h[n]|) of a biquad's impulse response: the largest output peak for any input
/// bounded by 1. The first kHead (32) samples exactly, then a closed-form bound of the tail from the
/// poles: the free response of the recursion from the state at kHead. For complex poles r e^(+-jt)
/// the tail is 2 Re(w p^n), at most 2 |w| / (1 - r); for real poles u1 p1^n + u2 p2^n, at most
/// |u1| / (1 - |p1|) + |u2| / (1 - |p2|); always also at most (|y[m]| + |a2 y[m-1]|) times the L1
/// norm of the all-pole response, which is at most 1 / ((1 - |p1|)(1 - |p2|)). The smaller is taken.
/// This part is the tail: `y` and `yPrev` are the last two of the kHead samples.
double biquadL1Tail(const dsp::RbjCoefs& c, double y, double yPrev) noexcept {
    // From n = kHead on the input is 0: y[n] = -a1 y[n-1] - a2 y[n-2], started from y[kHead-1] = y
    // and y[kHead-2] = yPrev. Next value and the one after, to solve the modes.
    const double y0 = -c.a1 * y - c.a2 * yPrev; // y[kHead]
    const double y1 = -c.a1 * y0 - c.a2 * y;    // y[kHead+1]
    const double disc = c.a1 * c.a1 - 4.0 * c.a2;
    double tail = std::numeric_limits<double>::infinity();
    double rho1 = 0.0, rho2 = 0.0;
    if (disc < 0.0) {
        const double r = std::sqrt(c.a2), re = -0.5 * c.a1, im = 0.5 * std::sqrt(-disc);
        rho1 = rho2 = r;
        if (r < 1.0 && im > 0.0) {
            // y[m] = 2 Re(w), y[m+1] = 2 Re(w p): Re w = y0 / 2, Im w = (Re w re - y1 / 2) / im.
            const double wr = 0.5 * y0, wi = (wr * re - 0.5 * y1) / im;
            tail = 2.0 * std::hypot(wr, wi) / (1.0 - r);
        }
    } else {
        const double sq = std::sqrt(disc);
        const double p1 = 0.5 * (-c.a1 + sq), p2 = 0.5 * (-c.a1 - sq);
        rho1 = std::abs(p1);
        rho2 = std::abs(p2);
        if (rho1 < 1.0 && rho2 < 1.0 && p1 != p2) {
            const double u1 = (y1 - p2 * y0) / (p1 - p2), u2 = y0 - u1;
            tail = std::abs(u1) / (1.0 - rho1) + std::abs(u2) / (1.0 - rho2);
        }
    }
    if (rho1 < 1.0 && rho2 < 1.0) {
        // y[m+k] = y[m] g[k] - a2 y[m-1] g[k-1], g the all-pole response.
        const double alt = (std::abs(y0) + std::abs(c.a2 * y)) / ((1.0 - rho1) * (1.0 - rho2));
        tail = std::min(tail, alt);
    }
    return tail;
}

/// The largest L1 norm over the bound rates, at least 1. The kHead samples of the eleven responses
/// run side by side (one plain loop per sample over the rates, padded to an even lane count): each
/// rate does the same operations in the same order as alone, so the values are the same bits, but
/// the recursions vectorise instead of waiting for one another (D-445).
double worstL1(const std::array<dsp::RbjCoefs, kNumBoundRates>& c) noexcept {
    constexpr int kHead = 32;
    constexpr std::size_t kLanes = kNumBoundRates + 1; // the last lane repeats the last rate, unused
    using Lanes = std::array<double, kLanes>;
    alignas(32) Lanes a1, a2, s1, s2, sum, y, yPrev{};
    for (std::size_t r = 0; r < kLanes; ++r) {
        // Sample 0, the impulse: y = b0, s1 = b1 - a1 y, s2 = b2 - a2 y.
        const dsp::RbjCoefs& k = c[std::min(r, kNumBoundRates - 1)];
        a1[r] = k.a1;
        a2[r] = k.a2;
        y[r] = k.b0;
        s1[r] = k.b1 - k.a1 * k.b0;
        s2[r] = k.b2 - k.a2 * k.b0;
        sum[r] = std::abs(k.b0);
    }
    for (int n = 1; n < kHead; ++n) {
        for (std::size_t r = 0; r < kLanes; ++r) {
            const double out = s1[r], next = s2[r];
            yPrev[r] = y[r];
            y[r] = out;
            s1[r] = next - a1[r] * out;
            s2[r] = -(a2[r] * out);
            sum[r] += std::abs(out);
        }
    }
    double worst = 1.0;
    for (std::size_t r = 0; r < kNumBoundRates; ++r) worst = std::max(worst, sum[r] + biquadL1Tail(c[r], y[r], yPrev[r]));
    return worst;
}

/// Narrowing that never goes below the double value: the nearest float, or the next one up (D-445).
float roundUp(double x) noexcept {
    const float f = static_cast<float>(x);
    return static_cast<double>(f) < x ? std::nextafter(f, std::numeric_limits<float>::infinity()) : f;
}

/// A bell's bound: its biquad's L1 norm with StaticEq's sanitising, the largest over kBoundRates.
/// The bound depends on these four fields only.
double bellBound(int type, float freqHz, float gainDb, float qValue) noexcept {
    const dsp::RbjType t = rbjTypeFor(type);
    const bool hasGain = t == dsp::RbjType::Peak || t == dsp::RbjType::LowShelf || t == dsp::RbjType::HighShelf;
    const double q = std::clamp(static_cast<double>(qValue), 0.1, 40.0);
    const double gain = hasGain ? std::clamp(static_cast<double>(gainDb), -36.0, 36.0) : 0.0;
    const double hz = static_cast<double>(freqHz);
    std::array<dsp::RbjCoefs, kNumBoundRates> c;
    for (std::size_t r = 0; r < kNumBoundRates; ++r)
        c[r] = dsp::rbjCoefs(t, kBoundRates[r], std::clamp(hz, 10.0, 0.49 * kBoundRates[r]), gain, q);
    return worstL1(c);
}

/// True for a type that reads the gain (the cuts, the notch and the band-pass do not).
bool bellHasGain(int type) noexcept {
    const dsp::RbjType t = rbjTypeFor(type);
    return t == dsp::RbjType::Peak || t == dsp::RbjType::LowShelf || t == dsp::RbjType::HighShelf;
}

/// Bell b's stored bound, from the cache when all it was computed for is the same.
float bellBoundStored(const ParamValues& v, std::uint32_t b, BellBoundCache* cache) noexcept {
    const ParamId freqId = pid::bell(b, pid::BellSlot::Freq), gainId = pid::bell(b, pid::BellSlot::Gain);
    const int type = v.getInt(pid::bell(b, pid::BellSlot::Type));
    const float freq = v.get(freqId), gain = v.get(gainId), q = v.get(pid::bell(b, pid::BellSlot::Q));
    // What lanes reach: octaves for the frequency, dB for the gain.
    std::uint32_t freqLanes = 0, gainLanes = 0;
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) {
        if (laneMoves(v, i, freqId)) ++freqLanes;
        else if (bellHasGain(type) && laneMoves(v, i, gainId)) ++gainLanes;
    }
    std::uint32_t lanes = 0; // that move this bell
    std::array<float, 4> reach{};
    bool moves = false;
    if (freqLanes + gainLanes > 0) {
        const LaneReach f = laneReach(v, freqId), g = gainLanes > 0 ? laneReach(v, gainId) : LaneReach{gain, gain};
        const float base = std::log2(freq);
        moves = f.lowest != base || f.highest != base || g.lowest != gain || g.highest != gain;
        if (moves) {
            reach = {f.lowest, f.highest, g.lowest, g.highest};
            lanes = freqLanes + gainLanes;
        }
    }
    const auto evaluate = [&]() noexcept {
        double worst = bellBound(type, freq, gain, q);
        if (!moves) return roundUp(worst);
        for (const float f : {reach[0], reach[1]})
            for (const float g : {reach[2], reach[3]}) worst = std::max(worst, bellBound(type, std::exp2(f), g, q));
        const double octaves = static_cast<double>(std::max(reach[1], std::log2(freq)) - std::min(reach[0], std::log2(freq)));
        const double db = static_cast<double>(std::max(reach[3], gain) - std::min(reach[2], gain));
        return roundUp(dsp::MovingBell::peakGrowth(rbjTypeFor(type), octaves, db, lanes) * worst);
    };
    if (cache == nullptr) return evaluate();
    // The key is the bits of the fields, so equal keys mean equal arguments whatever the values are.
    BellBoundCache::Entry now{type, std::bit_cast<std::uint32_t>(freq), std::bit_cast<std::uint32_t>(gain), std::bit_cast<std::uint32_t>(q),
                              std::bit_cast<std::array<std::uint32_t, 4>>(reach), lanes};
    const std::uint32_t bit = 1u << b;
    BellBoundCache::Entry& e = cache->entries[b];
    if ((cache->valid & bit) != 0u && e.type == now.type && e.freq == now.freq && e.gain == now.gain && e.q == now.q && e.reach == now.reach && e.lanes == now.lanes)
        return e.bound;
    now.bound = evaluate();
    e = now;
    cache->valid |= bit;
    cache->lastEvaluated |= bit;
    return e.bound;
}

/// Envelope constants of the measured L1 norms (D-254 round 2; probe over 44.1, 48 and 192 kHz,
/// every parameter at its ends and between, worst case times a 1.1 margin):
/// flanger wet part at most kFlangerWetL1 / (1 - g)^1.5 (measured 1.316 at g 0, 0.999 at g 0.95);
/// phaser at most kPhaserL1 / (1 - r) for any mix above 0 (measured 9.78 at r 0, 5.45 at r 0.98), and
/// kPhaserSpreadL1 more per octave of spread (measured 10.05 at 2, 10.64 at 4 and 11.26 at 6 octaves, D-677);
/// disperser wet part at most kDisperserL1 stages^kDisperserExp (measured 3.63 at 1 stage, 12.25
/// at 16, 32.98 at 128).
constexpr double kFlangerWetL1 = 1.45, kPhaserL1 = 10.8, kPhaserSpreadL1 = 0.3, kDisperserL1 = 4.0, kDisperserExp = 0.46;

/// Disperser stages a render runs: the registry value, at most kMaxLiveStages at the live qualities
/// (BRIEF 6.1, D-415). The one place the cap is applied; the block, its bound and the warning use it.
int disperserStages(const ParamValues& v, int cap) noexcept {
    return std::clamp(v.getInt(pid::fx(pid::Fx::Disperser, 4)), 0, cap);
}
constexpr int disperserCap(RenderQuality q) noexcept {
    return q == RenderQuality::Reference ? dsp::AllpassDisperser::kMaxStages : dsp::AllpassDisperser::kMaxLiveStages;
}

/// Bound of a disperser of `stages` stages at the snapshot's mix. Grows with the stages.
double disperserBound(const ParamValues& v, int stages) noexcept {
    const double mix = std::clamp(static_cast<double>(v.get(pid::fx(pid::Fx::Disperser, 5))), 0.0, 1.0);
    if (stages == 0) return 1.0;
    return (1.0 - mix) + mix * kDisperserL1 * std::pow(static_cast<double>(stages), kDisperserExp);
}

/// Octaves from the phaser's first stage to its last (`phaser.spread`, D-677). None up to the middle of the
/// knob, the phaser every kick had before: identical stages already have the closest notches.
float phaserSpread(const ParamValues& v) noexcept {
    return 2.0f * dsp::Phaser::kMaxSpreadOctaves * std::max(0.0f, v.get(pid::fx(pid::Fx::Phaser, 5)) - 0.5f);
}

/// Peak bound of a base-rate block other than a bell (bellBoundStored) for any input bounded by 1
/// (GraphBlock::bound, D-254 round 2). A disperser is bounded at the stages Reference runs.
double blockBound(const ParamValues& v, const GraphBlock& b) noexcept {
    using pid::Fx;
    using pid::fx;
    if (!b.active) return 1.0;
    switch (b.kind) {
    case BlockKind::ShaperGroup:
        return static_cast<double>(dbToGain(highestLevelDb(v, pid::shaper(b.index, pid::ShaperSlot::OutGain))));
    case BlockKind::Flanger: {
        const double mix = std::clamp(static_cast<double>(v.get(fx(Fx::Flanger, 7))), 0.0, 1.0);
        const double g = std::clamp(static_cast<double>(v.get(fx(Fx::Flanger, 5))), 0.0, 0.95);
        return (1.0 - mix) + mix * kFlangerWetL1 / std::pow(1.0 - g, 1.5);
    }
    case BlockKind::Phaser: {
        const double mix = std::clamp(static_cast<double>(v.get(fx(Fx::Phaser, 6))), 0.0, 1.0);
        const double r = std::clamp(static_cast<double>(v.get(fx(Fx::Phaser, 3))), 0.0, 0.98);
        return mix > 0.0 ? (kPhaserL1 + kPhaserSpreadL1 * static_cast<double>(phaserSpread(v))) / (1.0 - r) : 1.0;
    }
    case BlockKind::Disperser: return disperserBound(v, disperserStages(v, disperserCap(RenderQuality::Reference)));
    case BlockKind::RingMod: return 1.0; // (1 - mix) x + mix x cos: |y| <= |x|
    case BlockKind::Resonator: return v.get(fx(Fx::Resonator, 7)) > 0.0f ? kUnboundedLevel : 1.0;
    case BlockKind::ReverbA: return laneReach(v, fx(Fx::ReverbA, 8)).highest > 0.0f ? kUnboundedLevel : 1.0;
    case BlockKind::ReverbB: return laneReach(v, fx(Fx::ReverbB, 8)).highest > 0.0f ? kUnboundedLevel : 1.0;
    default: return 1.0;
    }
}

/// Walks one segment of a chain from `inputLevel`. `stageFor(g, I)` is not needed: the walk builds
/// a stage of the group's type with the group's drive (control side and note-on, no allocation).
Walk walkSegment(const ParamValues& v, const GraphBlock* blocks, std::size_t first, std::size_t last,
                 double inputLevel, bool withBias) noexcept {
    Walk w;
    w.level = w.composite = std::abs(inputLevel);
    for (std::size_t i = first; i <= last; ++i) {
        const GraphBlock& b = blocks[i];
        if (b.kind == BlockKind::EqBell) {
            if (!b.active) continue;
            const double pg = static_cast<double>(b.bound);
            w.level *= pg;
            w.composite *= pg;
            continue;
        }
        if (!runShaper(v, b)) continue;
        const std::uint32_t g = b.index;
        const float drive = groupDrive(highestDriveDb(v, g));
        const int passes = std::clamp(static_cast<int>(b.passes), 1, static_cast<int>(kMaxPasses));
        const double mix = std::clamp(static_cast<double>(v.get(pid::shaper(g, pid::ShaperSlot::Mix))), 0.0, 1.0);
        const double out = static_cast<double>(dbToGain(highestLevelDb(v, pid::shaper(g, pid::ShaperSlot::OutGain))));
        const double in = w.level, bias = withBias ? static_cast<double>(groupBias(v, g)) : 0.0;
        withShaperType(static_cast<std::size_t>(v.getInt(pid::shaper(g, pid::ShaperSlot::Type))), [&](auto I) {
            StageOf<decltype(I)::value> s;
            s.setDrive(drive);
            setCharacter(s, v, g);
            // Every reprocess pass is a shaper in series (D-254): each counts in the layout rule.
            const int outside = w.outside;
            for (int p = 0; p < passes; ++p) walkShaper(s, w, true, bias);
            w.outsideOf[g] = static_cast<std::uint8_t>(w.outside - outside);
        });
        w.level = out * (mix * w.level + (1.0 - mix) * in);
        w.composite *= out;
    }
    constexpr double kMax = std::numeric_limits<double>::max();
    if (!(w.level <= kMax) || !(w.composite <= kMax)) w.nonFinite = true;
    if (w.nonFinite) {
        w.hq = w.over16 = true;
        w.maxArg = std::numeric_limits<double>::infinity();
    }
    return w;
}

/// The level walk of one chain (D-254): carries an upper bound of the peak level from `inLevel`
/// through every block (gain groups, bells, effects, the output bound of each segment). With
/// `issues`, applies the layout rule to each segment at the level that reaches it: a rejected
/// segment loses the last pass of its last running group, then the group (kIssueLayoutRejected).
/// The rule leaves every Bias out (D-646), here and in the level it hands on, so turning Bias up changes no
/// chain. A clipper that starts to clip only because of a bias can still be one shaper too many: then the
/// kick plays without bias (kIssueBiasRejected). For that the level with bias goes along in `biased` (in and
/// out, null: not judged). With `issues` the walk is the one without bias, else `withBias` decides.
/// `segWalk` receives each segment's walk from its judged input level (at least 1). Returns the
/// chain's output bound.
double walkRoute(const ParamValues& v, GraphBlock* blocks, std::size_t count, double inLevel, std::uint32_t* issues,
                 double* biased, bool withBias, std::array<Walk, kMaxSegments>* segWalk,
                 std::uint32_t* warnings = nullptr) noexcept {
    double level = std::abs(inLevel), levelBiased = biased ? *biased : 0.0;
    std::size_t seg = 0, i = 0;
    while (i < count) {
        if (!runShaper(v, blocks[i])) {
            level *= std::abs(static_cast<double>(blocks[i].bound));
            levelBiased *= std::abs(static_cast<double>(blocks[i].bound));
            ++i;
            continue;
        }
        std::size_t last = i, k = i + 1;
        while (k < count && insideRun(v, blocks[k])) {
            if (runShaper(v, blocks[k])) last = k;
            ++k;
        }
        const double judged = std::max(1.0, level);
        const Walk w = walkSegment(v, blocks, i, last, judged, withBias && issues == nullptr);
        if (issues && !dsp::groupLayoutSupported(w.maxArg, w.outside, w.nonFinite, w.unpairable).supported()) {
            GraphBlock& L = blocks[last];
            if (L.passes > 1) --L.passes;
            else L.active = false;
            *issues |= kIssueLayoutRejected;
            continue; // walk the shortened segment again
        }
        if (issues && biased) {
            const Walk b = walkSegment(v, blocks, i, last, std::max(1.0, levelBiased), true);
            const bool woken = b.outsideOf != w.outsideOf; // more passes leave their linear range than without bias
            if (woken && !dsp::groupLayoutSupported(w.maxArg, b.outside, b.nonFinite, b.unpairable).supported())
                *issues |= kIssueBiasRejected;
            if (warnings && b.over16) *warnings |= kWarnLiveQualityReduced;
            levelBiased = b.level;
        }
        if (warnings && w.over16) *warnings |= kWarnLiveQualityReduced;
        if (segWalk && seg < kMaxSegments) (*segWalk)[seg] = w;
        ++seg;
        level = w.level;
        i = last + 1;
    }
    if (biased) *biased = levelBiased;
    return level;
}

/// Peak bound of each layer's source: the layer gain, plus the retrigger hits on the punch. A layer
/// that is off is still judged at its gain (its chain runs as soon as it is switched on); only the
/// bus sum leaves it out. A lane counts at the highest value it reaches (D-563).
std::array<double, kNumSources> sourceLevels(const ParamValues& v) noexcept {
    std::array<double, kNumSources> level{};
    for (std::size_t l = 0; l < kNumSources; ++l)
        level[l] = static_cast<double>(dbToGain(highestLevelDb(v, pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Level))));
    const auto punch = static_cast<std::size_t>(pid::Layer::Punch);
    if (v.getBool(pid::retrig(pid::RetrigSlot::Enabled))) {
        // The hits follow a lane on the punch: above 0 dB their sum grows with it.
        bool moved = false;
        for (std::uint32_t i = 0; i < pid::kNumLanes; ++i)
            moved = moved || laneMoves(v, i, pid::layer(pid::Layer::Punch, pid::LayerSlot::Level));
        const double lift = moved ? std::max(1.0, level[punch]) : 1.0;
        level[punch] += lift * static_cast<double>(dbToGain(v.get(pid::retrig(pid::RetrigSlot::Level)))) *
                        std::clamp(v.getInt(pid::retrig(pid::RetrigSlot::Count)), 1, 8);
    }
    return level;
}

struct Candidate {
    std::int32_t position;
    std::uint16_t stableId;
    GraphBlock block;
};

/// Both describeGraph overloads; `cache` may be null (the pure one).
GraphDesc describeWith(const ParamValues& v, BellBoundCache* cache) noexcept KM_REALTIME {
    GraphDesc d;
    std::array<std::array<Candidate, 40>, kNumRoutes> cand{};
    std::array<std::size_t, kNumRoutes> n{};
    auto consider = [&](BlockKind k, std::uint32_t index, std::uint16_t stableId) {
        const BlockKeys keys = keysOf(k, index);
        if (!v.getBool(keys.enabled)) return;
        const auto r = static_cast<std::size_t>(std::clamp(v.getInt(keys.route), 0, static_cast<int>(kNumRoutes - 1)));
        GraphBlock b{k, static_cast<std::uint8_t>(k == BlockKind::ShaperGroup || k == BlockKind::EqBell ? index : 0), true, 1};
        if (k == BlockKind::ShaperGroup)
            b.passes = static_cast<std::uint8_t>(
                std::clamp(v.getInt(pid::shaper(index, pid::ShaperSlot::Passes)), 1, static_cast<int>(kMaxPasses)));
        if (kindReserved(k)) b.active = false;
        if (!b.active) d.issues |= kIssueReservedBlock;
        b.bound = k == BlockKind::EqBell ? bellBoundStored(v, index, cache) : roundUp(blockBound(v, b));
        // The description does not know the quality: the bit says what a live render does.
        if (k == BlockKind::Disperser &&
            v.getInt(pid::fx(pid::Fx::Disperser, 4)) > dsp::AllpassDisperser::kMaxLiveStages)
            d.warnings |= kWarnLiveStagesReduced;
        cand[r][n[r]++] = Candidate{v.getInt(keys.position), stableId, b};
    };
    std::uint16_t id = 0;
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) consider(BlockKind::ShaperGroup, g, id++);
    for (std::uint32_t b = 0; b < pid::kNumEqBells; ++b) consider(BlockKind::EqBell, b, id++);
    for (int k = static_cast<int>(BlockKind::Flanger); k <= static_cast<int>(BlockKind::Transient); ++k)
        consider(static_cast<BlockKind>(k), 0, id++);

    for (std::size_t r = 0; r < kNumRoutes; ++r) {
        auto* c = cand[r].data();
        // Insertion sort by (position, stable ID): allocation-free, at most 35 entries.
        for (std::size_t i = 1; i < n[r]; ++i) {
            const Candidate x = c[i];
            std::size_t j = i;
            while (j > 0 && (c[j - 1].position > x.position ||
                             (c[j - 1].position == x.position && c[j - 1].stableId > x.stableId))) {
                c[j] = c[j - 1];
                --j;
            }
            c[j] = x;
        }
        std::size_t take = n[r];
        if (take > kMaxChainBlocks) {
            take = kMaxChainBlocks;
            d.issues |= kIssueChainTooLong;
        }
        d.count[r] = static_cast<std::uint8_t>(take);
        for (std::size_t i = 0; i < take; ++i) d.blocks[r][i] = c[i].block;
    }
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) {
        const auto target = static_cast<ParamId>(v.getInt(pid::lane(i, pid::LaneSlot::Target)));
        if (target != 0 && laneMoves(v, i, target) && !isLevelTarget(target) && !isEffectTarget(target)) d.issues |= kIssueLaneTarget; // D-427
    }
    // Layout rule (D-233, D-254) at the level that reaches each segment: layers from their source
    // gains, the bus from the summed output bounds of the layer chains.
    const auto src = sourceLevels(v);
    double busIn = 0.0, busInBiased = 0.0;
    bool anyBias = false;
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) anyBias = anyBias || groupBias(v, g) != 0.0f;
    for (std::size_t r = 0; r < kNumRoutes; ++r) {
        const bool bus = r == static_cast<std::size_t>(Route::Bus);
        const double in = bus ? busIn : src[r];
        const bool heard = bus || v.getBool(pid::layer(static_cast<pid::Layer>(r), pid::LayerSlot::Enabled));
        double biased = bus ? busInBiased : in; // a layer that is off must not take the bias from the others
        const double out = walkRoute(v, d.blocks[r].data(), d.count[r], in, &d.issues, anyBias && heard ? &biased : nullptr, true,
                                     nullptr, &d.warnings);
        if (!bus && heard) {
            busIn += out;
            busInBiased += biased;
        }
    }
    return d;
}

} // namespace

// ================================================================== description

GraphDesc describeGraph(const ParamValues& v, const CurveSet&) noexcept KM_REALTIME { return describeWith(v, nullptr); }

GraphDesc describeGraph(const ParamValues& v, const CurveSet&, BellBoundCache& cache) noexcept KM_REALTIME {
    cache.lastEvaluated = 0;
    return describeWith(v, &cache);
}

GraphLoadResult loadGraphJson(std::string_view json, Preset& preset, GraphDesc& desc) {
    GraphLoadResult r;
    Preset tmp;
    const PresetResult p = loadPreset(json, tmp);
    r.ok = p.ok;
    r.error = p.error;
    r.warnings = p.warnings;
    if (!p.ok) return r;
    desc = describeGraph(tmp.values, tmp.curves);
    preset = std::move(tmp);
    return r;
}

// ================================================================== the pool

namespace {

/// One shaper group's stages for one rate: every type, every reprocess pass.
struct ShaperBank {
    template <typename Tuple>
    struct Arrays;
    template <typename... Fn>
    struct Arrays<std::tuple<Fn...>> {
        using type = std::tuple<std::array<dsp::ShaperStage<Fn>, kMaxPasses>...>;
    };
    Arrays<ShaperTypes>::type stages;

    template <std::size_t I>
    auto& passes() noexcept { return std::get<I>(stages); }

    void prepare(double highRate, int highBlock, dsp::AdaaOrder order) noexcept {
        std::apply([&](auto&... arr) {
            ((void)[&] {
                for (auto& s : arr) {
                    s.setOrder(order);
                    s.prepare(highRate, highBlock);
                }
            }(), ...);
        }, stages);
    }
};

/// A shaper group's settings for the current note.
struct GroupState {
    std::uint8_t type = 1;
    bool moved = false; ///< a lane moves the gain (D-563)
    int passes = 1;
    float mix = 1.0f, gain = 1.0f;
    int halves = 0; ///< ADAA delay of all passes, in half samples at the high rate
    float bias = 0.0f;
    std::array<dsp::BiasDcBlocker, kMaxPasses> dc{}; ///< one per pass, used with a bias
    float lastFactor = -1.0f; ///< its factor on the previous base-rate sample; below 0: none yet
    /// A lane moves the drive (D-696): the stages run at the highest drive it reaches, `topDb`, and their input is
    /// turned down by what is missing to it. So nothing in them moves, and Bias and Character stay with that drive.
    bool driveMoved = false;
    float topDb = 0.0f;
    float lastDrive = -1.0f; ///< as lastFactor
    std::array<float, 16> dryHist{};
    std::uint32_t dryPos = 0;
};

/// One processing step of a route's chain.
struct Op {
    enum class Kind : std::uint8_t { Gain, Segment, Bell, Fx } kind = Kind::Gain;
    std::uint8_t index = 0; ///< group, segment slot, bell, or BlockKind of the effect
    std::uint8_t first = 0, last = 0; ///< Segment: range in the route's block list
};

/// Oversampling tiers of a segment: 0 the quality's own (Main), 1 Live HQ (IIR 8x), the top Live
/// tier: 16x is offline only (BRIEF 6.2, D-254 round 2). Eco and Live build tier 1: Eco follows the
/// same switch as Live (2x below it, 8x above; D-018, D-357). LiveHq and Reference build tier 0 only.
constexpr std::size_t kNumTiers = 2;

struct Segment {
    std::uint8_t tier = 0;
    /// The base-rate input runs through a dsp::BusBandLimit before the upsampler. The route's first
    /// segment sees the raw layer (or the raw bus sum) with content up to Nyquist (D-355), a later
    /// one what the previous segment's decimator leaves above the band (P3-DSP-026B).
    bool band = false;
    double latency = 0.0; ///< includes the band-limit's DC delay when `band`
    std::size_t route = 0;
    std::uint8_t first = 0, last = 0;
};

/// A bell with lanes (D-696): it runs in `filter` in place of its StaticEq.
struct BellLanes {
    bool freq = false, gain = false;
    float log2Hz = 0.0f, gainDb = 0.0f; ///< the values without a lane
    dsp::MovingBell filter;
    [[nodiscard]] bool moved() const noexcept { return freq || gain; }
};

struct Align {
    bool on = false;
    std::size_t whole = 0, pos = 0;
    bool fracOn = false;
    float a = 0.0f, x1 = 0.0f, y1 = 0.0f;
};

/// Zeroes what a delay line starting at pos 0 can read before it has written it: the last `whole`
/// samples of the ring. The rest is written before it is read (D-445).
void clearAlign(const Align& a, std::vector<float>& ring) noexcept {
    std::fill(ring.end() - static_cast<std::ptrdiff_t>(std::min(a.whole, ring.size())), ring.end(), 0.0f);
}

} // namespace

struct LayerGraph::Pool {
    bool switches = false; ///< both tiers per segment (Eco and Live); otherwise Main only
    std::array<dsp::QualitySettings, kNumTiers> tierQ{};
    std::array<double, kNumTiers> dcShare{}; ///< BiasDcBlocker::shareFor() of the tier's rate
    std::array<std::array<ShaperBank, pid::kNumShaperGroups>, kNumTiers> shp{};
    std::array<GroupState, pid::kNumShaperGroups> groups{};
    std::array<dsp::StaticEq, pid::kNumEqBells> bellBase{};
    std::array<std::array<dsp::StaticEq, pid::kNumEqBells>, kNumTiers> bellHi{};
    std::array<BellLanes, pid::kNumEqBells> bellLanes{};
    std::array<std::array<dsp::Oversampler, kMaxSegments>, kNumTiers> os{};
    std::array<dsp::BusBandLimit, kMaxSegments> band{}; ///< per segment slot, used when Segment::band
    std::array<Segment, kMaxSegments> segs{};
    std::size_t numSegs = 0;
    dsp::CombFilter flanger;
    dsp::RingModulator ring;
    dsp::AllpassDisperser disperser;
    float disperserMix = 1.0f;
    dsp::Phaser phaser;
    dsp::ResonatorBank resonator;
    dsp::ResonatorDesign resonatorDesign{};
    std::array<std::vector<dsp::simd::FdnFrame>, 2> reverbMemory{}; // of fdn[k] or plate[k], whichever plays
    std::array<dsp::FdnReverb, 2> fdn{};
    std::array<dsp::PlateReverb, 2> plate{};
    std::array<bool, 2> isPlate{};
    std::array<bool, 2> mixMoved{}; ///< a lane moves the Mix (D-696): the reverb runs fully wet and is mixed behind it
    std::array<std::array<Op, kMaxChainBlocks>, kNumRoutes> ops{};
    std::array<std::size_t, kNumRoutes> numOps{};
    std::array<double, kNumRoutes> latency{};
    std::array<bool, kNumSources> layerOn{};
    double totalLatency = 0.0;
    std::array<Align, kNumSources> align{};
    std::array<std::vector<float>, kNumSources> alignBuf{};
    std::array<float, kChunk> layerBuf{}, dryBuf{};
    std::array<float, kChunk * 8> hiDry{}, hiGain{};
    std::array<bool, kNumSources> asleep{}; ///< the chain was found at rest and nothing has come in since
    std::uint64_t pos = 0;
    double holdSamples = 0.0;
    double outBound = 0.0;
    LevelLanes* lanes = nullptr; ///< the note's, for the moved groups; nullptr without lanes
};

LayerGraph::LayerGraph() = default;
LayerGraph::~LayerGraph() = default;

void LayerGraph::prepare(double sampleRate, int, dsp::RenderQuality quality) {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    quality_ = quality;
    if (!pool_) pool_ = std::make_unique<Pool>();
    Pool& P = *pool_;
    restSkipped_ = 0;
    constexpr int sub = static_cast<int>(kChunk);
    P.switches = quality == RenderQuality::Live || quality == RenderQuality::Eco;
    P.tierQ[0] = dsp::qualitySettings(quality);
    P.tierQ[1] = dsp::qualitySettings(RenderQuality::LiveHq);
    const std::size_t tiers = P.switches ? kNumTiers : 1;
    for (std::size_t t = 0; t < tiers; ++t) {
        const dsp::QualitySettings& q = P.tierQ[t];
        const double rate = sampleRate_ * q.factor;
        P.dcShare[t] = dsp::BiasDcBlocker::shareFor(rate);
        for (std::size_t g = 0; g < pid::kNumShaperGroups; ++g) P.shp[t][g].prepare(rate, sub * q.factor, q.order);
        for (std::size_t b = 0; b < pid::kNumEqBells; ++b) P.bellHi[t][b].prepare(rate, sub * q.factor);
        for (std::size_t s = 0; s < kMaxSegments; ++s) P.os[t][s].prepare(sampleRate_, sub, q.factor, q.filter, 0);
    }
    for (std::size_t b = 0; b < pid::kNumEqBells; ++b) P.bellBase[b].prepare(sampleRate_, sub);
    P.flanger.prepare(sampleRate_, sub);
    P.ring.prepare(sampleRate_, sub);
    P.disperser.prepare(sampleRate_, sub);
    P.phaser.prepare(sampleRate_, sub);
    P.resonator.prepare(sampleRate_, sub);
    for (std::size_t k = 0; k < 2; ++k) {
        constexpr double most = kMaxReverbSize;
        constexpr std::size_t perFrame = sizeof(dsp::simd::FdnFrame) / sizeof(float);
        static_assert(perFrame == 8 && sizeof(dsp::simd::FdnFrame::v) == sizeof(dsp::simd::FdnFrame)); // the plate reads the frames as one row
        auto& memory = P.reverbMemory[k];
        memory.assign(std::max(dsp::FdnCore::framesFor(sampleRate_, most), dsp::PlateReverb::samplesFor(sampleRate_, most) / perFrame), {});
        P.fdn[k].prepare(sampleRate_, sub, most, memory);
        P.plate[k].prepare(sampleRate_, sub, most, {memory.data()->v, memory.size() * perFrame});
    }
    for (auto& b : P.alignBuf) b.assign(kMaxAlign, 0.0f);
    desc_ = GraphDesc{};
    for (auto& n : P.numOps) n = 0;
    P.numSegs = 0;
    P.latency.fill(0.0);
    P.totalLatency = 0.0;
    reset();
}

std::size_t LayerGraph::heapBytes() const noexcept {
    if (!pool_) return 0;
    // The pool object itself plus what its members allocate. The members' own buffers are not
    // visible through their APIs; the PR measures them with the allocation counter (D-253).
    return sizeof(Pool) + kNumSources * kMaxAlign * sizeof(float);
}

void LayerGraph::reset() noexcept KM_REALTIME {
    if (!pool_) return;
    Pool& P = *pool_;
    P.pos = 0;
    P.asleep.fill(false);
    for (std::size_t r = 0; r < kNumRoutes; ++r) {
        for (std::size_t i = 0; i < P.numOps[r]; ++i) {
            const Op& op = P.ops[r][i];
            switch (op.kind) {
            case Op::Kind::Gain: break;
            case Op::Kind::Bell:
                P.bellBase[op.index].reset();
                P.bellLanes[op.index].filter.reset();
                break;
            case Op::Kind::Segment: {
                const Segment& s = P.segs[op.index];
                P.os[s.tier][op.index].reset();
                P.band[op.index].reset();
                for (std::size_t k = s.first; k <= s.last; ++k) {
                    const GraphBlock& b = desc_.blocks[r][k];
                    if (!b.active) continue;
                    if (b.kind == BlockKind::EqBell) {
                        P.bellHi[s.tier][b.index].reset();
                        P.bellLanes[b.index].filter.reset();
                    } else {
                        GroupState& G = P.groups[b.index];
                        G.dryHist.fill(0.0f);
                        G.dryPos = 0;
                        G.dc.fill({});
                        ShaperBank& bank = P.shp[s.tier][b.index];
                        withShaperType(G.type, [&](auto I) {
                            for (auto& st : bank.template passes<decltype(I)::value>()) {
                                if (G.bias != 0.0f) st.resetBiased(static_cast<double>(G.bias));
                                else st.reset();
                            }
                        });
                    }
                }
                break;
            }
            case Op::Kind::Fx:
                switch (static_cast<BlockKind>(op.index)) {
                case BlockKind::Flanger: P.flanger.reset(); break;
                case BlockKind::RingMod: P.ring.reset(); break;
                case BlockKind::Disperser: P.disperser.reset(); break;
                case BlockKind::Phaser: P.phaser.reset(); break;
                case BlockKind::Resonator: P.resonator.reset(); break;
                case BlockKind::ReverbA:
                case BlockKind::ReverbB: {
                    const std::size_t k = op.index == static_cast<std::uint8_t>(BlockKind::ReverbA) ? 0 : 1;
                    if (P.isPlate[k]) P.plate[k].reset();
                    else P.fdn[k].reset();
                    break;
                }
                default: break;
                }
                break;
            }
        }
    }
    for (std::size_t l = 0; l < kNumSources; ++l) {
        Align& A = P.align[l];
        A.pos = 0;
        A.x1 = A.y1 = 0.0f;
        if (A.on) clearAlign(A, P.alignBuf[l]);
    }
}

void LayerGraph::configure(const ParamValues& v, const CurveSet&, const GraphDesc& desc, int midiNote,
                           LevelLanes* lanes) noexcept KM_REALTIME {
    if (!pool_) return;
    const dsp::ScopedNoDenormals noDenormals;
    Pool& P = *pool_;
    desc_ = desc;
    P.lanes = lanes;
    const int stageCap = disperserCap(quality_);
    if (quality_ != RenderQuality::Reference) {
        // The description bounds a disperser at the stages Reference runs. Judge this graph's
        // levels (segment tiers, outputBound()) at the stages it runs (D-415, D-446). The chain is
        // the description's: passes its layout rule dropped at the requested stages stay dropped.
        for (std::size_t r = 0; r < kNumRoutes; ++r)
            for (std::size_t i = 0; i < desc_.count[r]; ++i) {
                GraphBlock& b = desc_.blocks[r][i];
                if (b.kind == BlockKind::Disperser && b.active) b.bound = roundUp(disperserBound(v, disperserStages(v, stageCap)));
            }
    }
    P.numSegs = 0;
    const float noteHz = static_cast<float>(440.0 * std::exp2((midiNote - 69) / 12.0));
    const float fixedHz = static_cast<float>(440.0 * std::exp2((41 - 69) / 12.0));

    // The walk of each segment at the level that reaches it (D-254): the same as describeGraph, from the
    // layer source gains; the bus from the summed output bounds of the layer chains.
    const bool biasOn = (desc_.issues & kIssueBiasRejected) == 0u; // D-646
    std::array<std::array<Walk, kMaxSegments>, kNumRoutes> segWalk{};
    {
        const auto src = sourceLevels(v);
        double busIn = 0.0;
        for (std::size_t r = 0; r < kNumRoutes; ++r) {
            if (r < kNumSources) P.layerOn[r] = v.getBool(pid::layer(static_cast<pid::Layer>(r), pid::LayerSlot::Enabled));
            const double in = r == static_cast<std::size_t>(Route::Bus) ? busIn : src[r];
            const double out = walkRoute(v, desc_.blocks[r].data(), desc_.count[r], in, nullptr, nullptr, biasOn, &segWalk[r]);
            if (r < kNumSources && P.layerOn[r]) busIn += out;
            if (r == static_cast<std::size_t>(Route::Bus)) P.outBound = out;
        }
    }
    double hold = 0.0; // samples of delayed signal the chains can hold beyond their latency
    // Asks for the lanes of group g's output gain, `delay` samples behind the note's time.
    const auto useLanes = [&](std::uint32_t g, bool sounds, double delay) {
        GroupState& G = P.groups[g];
        G.moved = lanes != nullptr && sounds && lanes->use(pid::shaper(g, pid::ShaperSlot::OutGain), delay);
        G.lastFactor = -1.0f;
    };
    // The same for bell e, which runs at `rate`.
    const auto useBellLanes = [&](std::uint32_t e, bool sounds, double delay, double rate) {
        BellLanes& B = P.bellLanes[e];
        const int type = v.getInt(pid::bell(e, pid::BellSlot::Type));
        const ParamId freq = pid::bell(e, pid::BellSlot::Freq), gain = pid::bell(e, pid::BellSlot::Gain);
        B.freq = lanes != nullptr && sounds && lanes->use(freq, delay);
        B.gain = lanes != nullptr && sounds && bellHasGain(type) && lanes->use(gain, delay);
        if (!B.moved()) {
            B.filter.reset(); // the last note may have moved it: routeAtRest() asks every bell
            return;
        }
        B.log2Hz = std::log2(v.get(freq));
        B.gainDb = v.get(gain);
        B.filter.start(rate, rbjTypeFor(type), static_cast<double>(v.get(pid::bell(e, pid::BellSlot::Q))));
    };

    for (std::size_t r = 0; r < kNumRoutes; ++r) {
        const auto* blocks = desc_.blocks[r].data();
        const std::size_t count = desc_.count[r];
        // A disabled layer's chain never receives signal: its delays hold nothing.
        const bool holds = r >= kNumSources || P.layerOn[r];
        std::size_t nOps = 0;
        double lat = 0.0;
        double before = 0.0; // the bus hears the note behind the longest layer chain
        if (r == static_cast<std::size_t>(Route::Bus))
            for (std::size_t l = 0; l < kNumSources; ++l)
                if (P.layerOn[l]) before = std::max(before, P.latency[l]);
        std::size_t i = 0, routeSeg = 0;
        while (i < count) {
            const GraphBlock& b = blocks[i];
            if (runShaper(v, b) && P.numSegs < kMaxSegments) {
                std::size_t last = i, k = i + 1;
                while (k < count && insideRun(v, blocks[k])) {
                    if (runShaper(v, blocks[k])) last = k;
                    ++k;
                }
                const std::size_t s = P.numSegs++;
                Segment& S = P.segs[s];
                S.band = true;
                const Walk& w = segWalk[r][std::min(routeSeg++, kMaxSegments - 1)];
                S.tier = !P.switches ? 0 : (w.hq || w.overDrive3dB || w.over16) ? 1 : 0;
                S.route = r;
                S.first = static_cast<std::uint8_t>(i);
                S.last = static_cast<std::uint8_t>(last);
                const dsp::QualitySettings& q = P.tierQ[S.tier];
                int halves = 0;
                // Up to here: the band-limit, half the round trip and the passes so far. A value is
                // interpolated towards the next base-rate one, which is one sample more (moveGain, MovingBell).
                const auto delayHere = [&] {
                    return before + lat + (S.band ? dsp::BusBandLimit::latencyExact() : 0.0) + 0.5 * P.os[S.tier][s].latencyExact() +
                           0.5 * static_cast<double>(halves) / static_cast<double>(q.factor) - 1.0;
                };
                for (std::size_t j = i; j <= last; ++j) {
                    const GraphBlock& x = blocks[j];
                    if (!x.active) continue;
                    if (x.kind == BlockKind::EqBell) {
                        const std::uint32_t e = x.index;
                        dsp::BandSettings bs{true, rbjTypeFor(v.getInt(pid::bell(e, pid::BellSlot::Type))),
                                             v.get(pid::bell(e, pid::BellSlot::Freq)), v.get(pid::bell(e, pid::BellSlot::Gain)),
                                             v.get(pid::bell(e, pid::BellSlot::Q))};
                        auto& eq = P.bellHi[S.tier][e];
                        eq.setBand(0, bs);
                        eq.reset();
                        useBellLanes(e, holds, delayHere(), sampleRate_ * q.factor);
                        continue;
                    }
                    if (!runShaper(v, x)) continue;
                    const std::uint32_t g = x.index;
                    GroupState& G = P.groups[g];
                    G.type = static_cast<std::uint8_t>(std::clamp(v.getInt(pid::shaper(g, pid::ShaperSlot::Type)), 0,
                                                                 static_cast<int>(kNumShaperTypes - 1)));
                    G.passes = std::clamp(static_cast<int>(x.passes), 1, static_cast<int>(kMaxPasses));
                    G.mix = std::clamp(v.get(pid::shaper(g, pid::ShaperSlot::Mix)), 0.0f, 1.0f);
                    G.gain = dbToGain(v.get(pid::shaper(g, pid::ShaperSlot::OutGain)));
                    G.dryHist.fill(0.0f);
                    G.dryPos = 0;
                    const ParamId driveId = pid::shaper(g, pid::ShaperSlot::Drive);
                    G.driveMoved = lanes != nullptr && holds && lanes->use(driveId, delayHere());
                    G.topDb = highestDriveDb(v, g);
                    G.lastDrive = -1.0f;
                    const float drive = groupDrive(G.driveMoved ? G.topDb : v.get(driveId));
                    ShaperBank& bank = P.shp[S.tier][g];
                    G.bias = biasOn ? groupBias(v, g) : 0.0f;
                    G.dc.fill({});
                    int gh = 0;
                    withShaperType(G.type, [&](auto I) {
                        auto& arr = bank.template passes<decltype(I)::value>();
                        for (int p = 0; p < G.passes; ++p) {
                            auto& st = arr[static_cast<std::size_t>(p)];
                            st.setDrive(drive);
                            setCharacter(st, v, g);
                            if (G.bias != 0.0f) st.resetBiased(static_cast<double>(G.bias));
                            else st.reset();
                            gh += st.delayHalfSamples();
                        }
                    });
                    G.halves = gh;
                    halves += gh;
                    useLanes(g, holds, delayHere());
                }
                auto& os = P.os[S.tier][s];
                os.reset();
                P.band[s].reset();
                S.latency = os.latencyExact() + 0.5 * static_cast<double>(halves) / static_cast<double>(q.factor) +
                            (S.band ? dsp::BusBandLimit::latencyExact() : 0.0);
                lat += S.latency;
                P.ops[r][nOps++] = Op{Op::Kind::Segment, static_cast<std::uint8_t>(s), S.first, S.last};
                i = last + 1;
                continue;
            }
            if (b.active) {
                if (b.kind == BlockKind::ShaperGroup) {
                    if (runShaper(v, b)) { // more segments than slots cannot happen (one group each)
                        ++i;
                        continue;
                    }
                    P.groups[b.index].gain = dbToGain(v.get(pid::shaper(b.index, pid::ShaperSlot::OutGain)));
                    P.groups[b.index].driveMoved = false; // Mix 0: nothing hears the drive
                    useLanes(b.index, holds, before + lat);
                    P.ops[r][nOps++] = Op{Op::Kind::Gain, b.index, 0, 0};
                } else if (b.kind == BlockKind::EqBell) {
                    const std::uint32_t e = b.index;
                    dsp::BandSettings bs{true, rbjTypeFor(v.getInt(pid::bell(e, pid::BellSlot::Type))),
                                         v.get(pid::bell(e, pid::BellSlot::Freq)), v.get(pid::bell(e, pid::BellSlot::Gain)),
                                         v.get(pid::bell(e, pid::BellSlot::Q))};
                    P.bellBase[e].setBand(0, bs);
                    P.bellBase[e].reset();
                    useBellLanes(e, holds, before + lat, sampleRate_);
                    P.ops[r][nOps++] = Op{Op::Kind::Bell, b.index, 0, 0};
                } else {
                    using pid::Fx;
                    using pid::fx;
                    switch (b.kind) {
                    case BlockKind::Flanger: {
                        auto& f = P.flanger;
                        if (v.getBool(fx(Fx::Flanger, 2))) {
                            f.setNoteHz(noteHz);
                            f.setDelayRatio(v.get(fx(Fx::Flanger, 3)));
                        } else {
                            f.setDelaySamples(static_cast<double>(v.get(fx(Fx::Flanger, 4))) * 1e-3 * sampleRate_);
                        }
                        f.setFeedback(v.get(fx(Fx::Flanger, 5)));
                        f.setNegativePolarity(v.getInt(fx(Fx::Flanger, 6)) == 1);
                        f.setMix(v.get(fx(Fx::Flanger, 7)));
                        f.reset();
                        const double delay = v.getBool(fx(Fx::Flanger, 2))
                                                 ? sampleRate_ * static_cast<double>(v.get(fx(Fx::Flanger, 3))) / static_cast<double>(noteHz)
                                                 : static_cast<double>(v.get(fx(Fx::Flanger, 4))) * 1e-3 * sampleRate_;
                        if (holds) hold = std::max(hold, delay + kHoldMarginSeconds * sampleRate_);
                        break;
                    }
                    case BlockKind::RingMod: {
                        auto& m = P.ring;
                        m.setNoteHz(v.getBool(fx(Fx::RingMod, 4)) ? noteHz : fixedHz);
                        m.setRatio(v.get(fx(Fx::RingMod, 2)));
                        m.setMix(v.get(fx(Fx::RingMod, 3)));
                        m.setStartPhase(0.0);
                        m.reset();
                        break;
                    }
                    case BlockKind::Disperser: {
                        auto& a = P.disperser;
                        a.setFrequency(v.get(fx(Fx::Disperser, 2)));
                        a.setSpread(v.get(fx(Fx::Disperser, 3)));
                        a.setStages(disperserStages(v, stageCap));
                        P.disperserMix = std::clamp(v.get(fx(Fx::Disperser, 5)), 0.0f, 1.0f);
                        a.reset();
                        break;
                    }
                    case BlockKind::Phaser: {
                        auto& ph = P.phaser;
                        ph.setFrequency(v.get(fx(Fx::Phaser, 2)));
                        ph.setResonance(v.get(fx(Fx::Phaser, 3)));
                        ph.setStages(v.getInt(fx(Fx::Phaser, 4)));
                        ph.setSpread(phaserSpread(v));
                        ph.setMix(v.get(fx(Fx::Phaser, 6)));
                        ph.reset();
                        break;
                    }
                    case BlockKind::Resonator: {
                        auto& rb = P.resonator;
                        const float root = static_cast<float>(std::exp2(v.getInt(fx(Fx::Resonator, 4)) / 12.0));
                        rb.setNoteHz((v.getBool(fx(Fx::Resonator, 8)) ? noteHz : fixedHz) * root);
                        rb.setCount(v.getInt(fx(Fx::Resonator, 2)));
                        const int scale = v.getInt(fx(Fx::Resonator, 3));
                        rb.setTuning(scale == 0 ? dsp::ResonatorTuning::Harmonic : dsp::ResonatorTuning::Scale);
                        constexpr dsp::ResonatorScale kScales[] = {
                            dsp::ResonatorScale::Chromatic, dsp::ResonatorScale::Chromatic, dsp::ResonatorScale::Major,
                            dsp::ResonatorScale::NaturalMinor, dsp::ResonatorScale::HarmonicMinor,
                            dsp::ResonatorScale::MinorPentatonic};
                        rb.setScale(kScales[std::clamp(scale, 0, 5)]);
                        rb.setDecay(v.get(fx(Fx::Resonator, 5)) * 1e-3f);
                        rb.setTilt((v.get(fx(Fx::Resonator, 6)) - 0.5f) * 12.0f);
                        rb.setMix(v.get(fx(Fx::Resonator, 7)));
                        // Plain tuning at note-on: the whole-bank solve costs milliseconds (D-176),
                        // too slow for the audio thread; the offline renderer may solve (D-253).
                        dsp::ResonatorBank::design(rb.settings(), sampleRate_, P.resonatorDesign, false);
                        rb.publishDesign(P.resonatorDesign);
                        rb.reset();
                        break;
                    }
                    case BlockKind::ReverbA:
                    case BlockKind::ReverbB: {
                        const Fx f = b.kind == BlockKind::ReverbA ? Fx::ReverbA : Fx::ReverbB;
                        const std::size_t k = b.kind == BlockKind::ReverbA ? 0 : 1;
                        P.isPlate[k] = v.getInt(fx(f, 2)) == 1;
                        P.mixMoved[k] = lanes != nullptr && holds && lanes->use(fx(f, 8), before + lat);
                        auto setup = [&](auto& rv) {
                            rv.setSize(reverbSize(v.get(fx(f, 6))));
                            rv.setDecay(v.get(fx(f, 3)));
                            rv.setDampingFrequency(v.get(fx(f, 4)));
                            rv.setHfDamping(v.get(fx(f, 4)) / kUndampedHz); // the block holds it to at most 1
                            rv.setModulation(reverbModMs(v.get(fx(f, 7)), P.isPlate[k]), P.isPlate[k] ? kPlateModRateHz : kFdnModRateHz);
                            rv.setPreDelayMs(v.get(fx(f, 5)));
                            rv.setMix(P.mixMoved[k] ? 1.0f : v.get(fx(f, 8)));
                            rv.reset();
                        };
                        if (P.isPlate[k]) setup(P.plate[k]);
                        else setup(P.fdn[k]);
                        // Predelay plus the reverb's first arrivals (its delay lines stay under
                        // kReverbFirstArrivalSeconds): the voice may not idle before they sound.
                        if (holds)
                            hold = std::max(hold, (static_cast<double>(v.get(fx(f, 5))) * 1e-3 + kReverbFirstArrivalSeconds) * sampleRate_);
                        break;
                    }
                    default: break;
                    }
                    P.ops[r][nOps++] = Op{Op::Kind::Fx, static_cast<std::uint8_t>(b.kind), 0, 0};
                }
            }
            ++i;
        }
        P.numOps[r] = nOps;
        P.latency[r] = lat;
    }

    // Alignment at the bus (contract section 5).
    double maxLayer = 0.0;
    for (std::size_t l = 0; l < kNumSources; ++l)
        if (P.layerOn[l]) maxLayer = std::max(maxLayer, P.latency[l]);
    P.totalLatency = maxLayer + P.latency[static_cast<std::size_t>(Route::Bus)];
    P.holdSamples = hasActiveBlocks() ? std::ceil(P.totalLatency + hold) + static_cast<double>(kChunk) : 0.0;
    for (std::size_t l = 0; l < kNumSources; ++l) {
        Align& A = P.align[l];
        const double diff = P.layerOn[l] ? maxLayer - P.latency[l] : 0.0;
        A = Align{};
        if (diff <= 0.0) continue;
        A.on = true;
        const double whole = std::round(diff);
        if (std::abs(diff - whole) < 1e-9) {
            A.whole = static_cast<std::size_t>(whole);
        } else {
            const double k = std::max(0.0, std::floor(diff - 0.5));
            const double d = diff - k;
            A.whole = static_cast<std::size_t>(k);
            A.fracOn = true;
            A.a = static_cast<float>((1.0 - d) / (1.0 + d));
        }
        A.whole = std::min(A.whole, kMaxAlign - 1);
        clearAlign(A, P.alignBuf[l]);
    }
    P.pos = 0;
    P.asleep.fill(false);
}

double LayerGraph::chainLatency(Route r) const noexcept KM_REALTIME {
    return pool_ ? pool_->latency[static_cast<std::size_t>(r)] : 0.0;
}

double LayerGraph::latency() const noexcept KM_REALTIME { return pool_ ? pool_->totalLatency : 0.0; }

double LayerGraph::holdSamples() const noexcept KM_REALTIME { return pool_ ? pool_->holdSamples : 0.0; }

double LayerGraph::outputBound() const noexcept KM_REALTIME { return pool_ ? pool_->outBound : 0.0; }

std::size_t LayerGraph::activeBlocks(Route r) const noexcept { return desc_.activeCount(r); }

bool LayerGraph::hasActiveBlocks() const noexcept {
    for (std::size_t r = 0; r < kNumRoutes; ++r)
        if (desc_.activeCount(static_cast<Route>(r)) > 0) return true;
    return false;
}

int LayerGraph::segmentFactor(Route r) const noexcept {
    if (!pool_) return 0;
    const Pool& P = *pool_;
    for (std::size_t s = 0; s < P.numSegs; ++s)
        if (P.segs[s].route == static_cast<std::size_t>(r)) return P.tierQ[P.segs[s].tier].factor;
    return 0;
}

/// Joins n base-rate values by lines so that they have no steps at the high rate: `each(sample, value)` for every
/// high-rate sample. `last` is the value before, below 0 when there is none yet.
template <typename F>
static void joinByLines(const float* f, std::size_t n, std::size_t factor, float& last, F&& each) noexcept KM_REALTIME {
    float from = last < 0.0f ? f[0] : last;
    const float inv = 1.0f / static_cast<float>(factor);
    for (std::size_t i = 0; i < n; ++i) {
        const float step = (f[i] - from) * inv;
        for (std::size_t k = 0; k < factor; ++k) each(i * factor + k, from + step * static_cast<float>(k));
        from = f[i];
    }
    last = from;
}

/// Applies the lanes of a group's output gain to m high-rate samples.
static void moveGain(LevelLanes& lanes, std::uint8_t group, GroupState& G, float* h, std::size_t m, std::size_t factor) noexcept KM_REALTIME {
    std::array<float, LayerGraph::kChunk> f;
    const std::size_t n = m / factor;
    lanes.factors(pid::shaper(group, pid::ShaperSlot::OutGain), f.data(), n);
    joinByLines(f.data(), n, factor, G.lastFactor, [h](std::size_t i, float g) { h[i] *= g; });
}

/// n base-rate values of a moving drive as factors on the highest one, which the stages run at (GroupState::topDb).
static void driveFactors(LevelLanes& lanes, std::uint8_t group, const GroupState& G, float* f, std::size_t n) noexcept KM_REALTIME {
    constexpr float kOctavesPerDb = 0.166096404744368f; // log2(10) / 20
    lanes.values(pid::shaper(group, pid::ShaperSlot::Drive), f, n);
    for (std::size_t i = 0; i < n; ++i) f[i] = (f[i] - G.topDb) * kOctavesPerDb;
    dsp::fastmath::exp2(f, f, n);
    withShaperType(G.type, [&](auto I) { // a folder's effective drive bends (D-019): the factor is between effective drives
        using Fn = std::tuple_element_t<decltype(I)::value, ShaperTypes>;
        const double top = static_cast<double>(groupDrive(G.topDb)), whole = dsp::effectiveDrive<Fn>(top);
        for (std::size_t i = 0; i < n; ++i) f[i] = static_cast<float>(dsp::effectiveDrive<Fn>(top * static_cast<double>(f[i])) / whole);
    });
}

/// n base-rate values of bell e's frequency (octaves) and gain (dB).
struct BellValues {
    std::array<float, LayerGraph::kChunk> log2Hz, gainDb;
    BellValues(LevelLanes& lanes, std::uint8_t e, const BellLanes& B, std::size_t n) noexcept KM_REALTIME {
        if (B.freq) lanes.values(pid::bell(e, pid::BellSlot::Freq), log2Hz.data(), n);
        else std::fill_n(log2Hz.data(), n, B.log2Hz);
        if (B.gain) lanes.values(pid::bell(e, pid::BellSlot::Gain), gainDb.data(), n);
        else std::fill_n(gainDb.data(), n, B.gainDb);
    }
};
static void moveBell(LevelLanes& lanes, std::uint8_t e, BellLanes& B, float* x, std::size_t n, std::size_t factor) noexcept KM_REALTIME {
    const BellValues to(lanes, e, B, n);
    B.filter.process(x, to.log2Hz.data(), to.gainDb.data(), n, factor);
}

void LayerGraph::runRoute(std::size_t r, float* data, std::size_t n) noexcept KM_REALTIME {
    Pool& P = *pool_;
    for (std::size_t i = 0; i < P.numOps[r]; ++i) {
        const Op& op = P.ops[r][i];
        switch (op.kind) {
        case Op::Kind::Gain: {
            const float g = P.groups[op.index].gain;
            for (std::size_t k = 0; k < n; ++k) data[k] *= g;
            if (P.groups[op.index].moved) {
                std::array<float, kChunk> f;
                P.lanes->factors(pid::shaper(op.index, pid::ShaperSlot::OutGain), f.data(), n);
                for (std::size_t k = 0; k < n; ++k) data[k] *= f[k];
            }
            break;
        }
        case Op::Kind::Bell:
            if (P.bellLanes[op.index].moved()) moveBell(*P.lanes, op.index, P.bellLanes[op.index], data, n, 1);
            else P.bellBase[op.index].process(data, n);
            break;
        case Op::Kind::Segment: {
            const Segment& S = P.segs[op.index];
            auto& os = P.os[S.tier][op.index];
            if (S.band) P.band[op.index].process(data, n); // D-355: before the upsampler
            const GraphBlock* blocks = desc_.blocks[r].data();
            os.process(data, n, [&](std::span<float> hi) noexcept {
                float* h = hi.data();
                const std::size_t m = hi.size();
                for (std::size_t j = S.first; j <= S.last; ++j) {
                    const GraphBlock& b = blocks[j];
                    if (!b.active) continue;
                    if (b.kind == BlockKind::EqBell) {
                        const auto factor = static_cast<std::size_t>(P.tierQ[S.tier].factor);
                        if (P.bellLanes[b.index].moved()) moveBell(*P.lanes, b.index, P.bellLanes[b.index], h, m / factor, factor);
                        else P.bellHi[S.tier][b.index].process(h, m);
                        continue;
                    }
                    GroupState& G = P.groups[b.index];
                    const bool wet = G.mix >= 1.0f;
                    if (!wet) {
                        // Dry path delayed by the passes' ADAA delay: whole high-rate samples plus a
                        // half-sample average, the ADAA response to a linear input.
                        const std::size_t whole = static_cast<std::size_t>(G.halves / 2);
                        const bool half = (G.halves & 1) != 0;
                        constexpr std::size_t mask = 15;
                        for (std::size_t k = 0; k < m; ++k) {
                            G.dryHist[G.dryPos & mask] = h[k];
                            const float a = G.dryHist[(G.dryPos - whole) & mask];
                            P.hiDry[k] = half ? 0.5f * (a + G.dryHist[(G.dryPos - whole - 1) & mask]) : a;
                            ++G.dryPos;
                        }
                    }
                    if (G.driveMoved) {
                        const auto factor = static_cast<std::size_t>(P.tierQ[S.tier].factor);
                        std::array<float, kChunk> f;
                        driveFactors(*P.lanes, b.index, G, f.data(), m / factor);
                        joinByLines(f.data(), m / factor, factor, G.lastDrive, [&](std::size_t k, float x) { P.hiGain[k] = x; });
                    }
                    ShaperBank& bank = P.shp[S.tier][b.index];
                    const double bias = static_cast<double>(G.bias), dcShare = P.dcShare[S.tier];
                    withShaperType(G.type, [&](auto I) {
                        auto& arr = bank.template passes<decltype(I)::value>();
                        for (std::size_t p = 0; p < static_cast<std::size_t>(G.passes); ++p) {
                            if (G.driveMoved)
                                for (std::size_t k = 0; k < m; ++k) h[k] *= P.hiGain[k];
                            if (bias != 0.0) arr[p].processBiased(h, m, bias, G.dc[p], dcShare);
                            else arr[p].process(h, m);
                        }
                    });
                    const float g = G.gain;
                    if (wet) {
                        if (g != 1.0f)
                            for (std::size_t k = 0; k < m; ++k) h[k] *= g;
                    } else {
                        const float mx = G.mix, dry = 1.0f - G.mix;
                        for (std::size_t k = 0; k < m; ++k) h[k] = g * (mx * h[k] + dry * P.hiDry[k]);
                    }
                    if (G.moved) moveGain(*P.lanes, b.index, G, h, m, static_cast<std::size_t>(P.tierQ[S.tier].factor));
                }
            });
            break;
        }
        case Op::Kind::Fx:
            switch (static_cast<BlockKind>(op.index)) {
            case BlockKind::Flanger: P.flanger.process(data, n); break;
            case BlockKind::RingMod: P.ring.process(data, n); break;
            case BlockKind::Disperser: {
                const float mx = P.disperserMix;
                if (mx >= 1.0f) {
                    P.disperser.process(data, n);
                } else {
                    std::copy_n(data, n, P.dryBuf.data());
                    P.disperser.process(data, n);
                    for (std::size_t k = 0; k < n; ++k) data[k] = mx * data[k] + (1.0f - mx) * P.dryBuf[k];
                }
                break;
            }
            case BlockKind::Phaser: P.phaser.process(data, n); break;
            case BlockKind::Resonator: P.resonator.process(data, n); break;
            case BlockKind::ReverbA:
            case BlockKind::ReverbB: {
                const std::size_t k = op.index == static_cast<std::uint8_t>(BlockKind::ReverbA) ? 0 : 1;
                if (P.mixMoved[k]) std::copy_n(data, n, P.dryBuf.data());
                if (P.isPlate[k]) P.plate[k].process(data, n);
                else P.fdn[k].process(data, n);
                if (P.mixMoved[k]) {
                    std::array<float, kChunk> mix;
                    P.lanes->values(pid::fx(k == 0 ? pid::Fx::ReverbA : pid::Fx::ReverbB, 8), mix.data(), n);
                    for (std::size_t j = 0; j < n; ++j) data[j] = (1.0f - mix[j]) * P.dryBuf[j] + mix[j] * data[j];
                }
                break;
            }
            default: break;
            }
            break;
        }
    }
}

/// The lanes of a group go on while its chain sleeps: n (at most kChunk) samples, as the running group or the Gain
/// step would take them.
static void skipGroup(LevelLanes* lanes, std::uint8_t group, GroupState& G, std::size_t n) noexcept KM_REALTIME {
    std::array<float, LayerGraph::kChunk> f;
    if (G.driveMoved) {
        driveFactors(*lanes, group, G, f.data(), n);
        G.lastDrive = f[n - 1];
    }
    if (!G.moved) return;
    lanes->factors(pid::shaper(group, pid::ShaperSlot::OutGain), f.data(), n);
    G.lastFactor = f[n - 1];
}

static void skipBell(LevelLanes* lanes, std::uint8_t e, BellLanes& B, std::size_t n) noexcept KM_REALTIME {
    if (!B.moved()) return;
    const BellValues to(*lanes, e, B, n);
    B.filter.skip(to.log2Hz.data(), to.gainDb.data(), n);
}

bool LayerGraph::routeAtRest(std::size_t r) const noexcept KM_REALTIME {
    Pool& P = *pool_;
    if (P.numOps[r] == 0) return false; // nothing to save
    for (std::size_t i = 0; i < P.numOps[r]; ++i) {
        const Op& op = P.ops[r][i];
        switch (op.kind) {
        case Op::Kind::Gain: break;
        case Op::Kind::Bell:
            if (!P.bellBase[op.index].atRest() || !P.bellLanes[op.index].filter.atRest()) return false;
            break;
        case Op::Kind::Segment: {
            const Segment& S = P.segs[op.index];
            if ((S.band && !P.band[op.index].atRest()) || !P.os[S.tier][op.index].atRest()) return false;
            for (std::size_t j = S.first; j <= S.last; ++j) {
                const GraphBlock& b = desc_.blocks[r][j];
                if (!b.active) continue;
                if (b.kind == BlockKind::EqBell) {
                    if (!P.bellHi[S.tier][b.index].atRest() || !P.bellLanes[b.index].filter.atRest()) return false;
                    continue;
                }
                const GroupState& G = P.groups[b.index];
                if (G.mix < 1.0f && !std::all_of(G.dryHist.begin(), G.dryHist.end(), [](float x) { return x == 0.0f; }))
                    return false;
                bool rest = true;
                withShaperType(G.type, [&](auto I) {
                    auto& arr = P.shp[S.tier][b.index].template passes<decltype(I)::value>();
                    for (std::size_t p = 0; p < static_cast<std::size_t>(G.passes); ++p)
                        rest = rest && (G.bias != 0.0f ? arr[p].atRestBiased(static_cast<double>(G.bias), G.dc[p]) : arr[p].atRest());
                });
                if (!rest) return false;
            }
            break;
        }
        case Op::Kind::Fx: return false; // an effect may hold signal, or move on its own
        }
    }
    return true;
}

void LayerGraph::skipRoute(std::size_t r, std::size_t n) noexcept KM_REALTIME {
    Pool& P = *pool_;
    for (std::size_t i = 0; i < P.numOps[r]; ++i) {
        const Op& op = P.ops[r][i];
        if (op.kind == Op::Kind::Gain) skipGroup(P.lanes, op.index, P.groups[op.index], n);
        if (op.kind == Op::Kind::Bell) skipBell(P.lanes, op.index, P.bellLanes[op.index], n);
        if (op.kind != Op::Kind::Segment) continue;
        const Segment& S = P.segs[op.index];
        if (S.band) P.band[op.index].skip(n);
        P.os[S.tier][op.index].skip(n);
        for (std::size_t j = S.first; j <= S.last; ++j) {
            const GraphBlock& b = desc_.blocks[r][j];
            if (b.active && b.kind == BlockKind::ShaperGroup) skipGroup(P.lanes, b.index, P.groups[b.index], n);
            if (b.active && b.kind == BlockKind::EqBell) skipBell(P.lanes, b.index, P.bellLanes[b.index], n);
        }
    }
}

void LayerGraph::process(const std::array<const float*, kNumSources>& sources, float* out, std::size_t n) noexcept KM_REALTIME {
    if (!pool_) {
        std::fill(out, out + n, 0.0f);
        for (const float* s : sources)
            if (s)
                for (std::size_t i = 0; i < n; ++i) out[i] += s[i];
        return;
    }
    const dsp::ScopedNoDenormals noDenormals;
    Pool& P = *pool_;
    std::size_t done = 0;
    while (done < n) {
        const std::size_t len = std::min(n - done, kChunk - static_cast<std::size_t>(P.pos % kChunk));
        float* o = out + done;
        std::fill(o, o + len, 0.0f);
        for (std::size_t l = 0; l < kNumSources; ++l) {
            if (!sources[l]) continue;
            float* buf = P.layerBuf.data();
            std::copy_n(sources[l] + done, len, buf);
            const bool quiet = restSkip_ && std::all_of(buf, buf + len, [](float x) { return x == 0.0f; });
            if (quiet && (P.asleep[l] || routeAtRest(l))) {
                P.asleep[l] = true;
                skipRoute(l, len);
                restSkipped_ += len;
            } else {
                P.asleep[l] = false;
                runRoute(l, buf, len);
            }
            Align& A = P.align[l];
            if (A.on) {
                float* ring = P.alignBuf[l].data();
                constexpr std::size_t mask = kMaxAlign - 1;
                for (std::size_t k = 0; k < len; ++k) {
                    ring[A.pos & mask] = buf[k];
                    float y = ring[(A.pos - A.whole) & mask];
                    ++A.pos;
                    if (A.fracOn) {
                        const float x = y;
                        y = A.a * x + A.x1 - A.a * A.y1;
                        A.x1 = x;
                        A.y1 = y;
                    }
                    buf[k] = y;
                }
            }
            for (std::size_t k = 0; k < len; ++k) o[k] += buf[k];
        }
        runRoute(static_cast<std::size_t>(Route::Bus), o, len);
        P.pos += len;
        done += len;
    }
}

void LayerGraph::processChain(Route r, const float* in, float* out, std::size_t n) noexcept KM_REALTIME {
    if (in != out) std::memmove(out, in, n * sizeof(float));
    if (!pool_) return;
    const dsp::ScopedNoDenormals noDenormals;
    Pool& P = *pool_;
    if (static_cast<std::size_t>(r) < kNumSources) P.asleep[static_cast<std::size_t>(r)] = false;
    std::size_t done = 0;
    while (done < n) {
        const std::size_t len = std::min(n - done, kChunk - static_cast<std::size_t>(P.pos % kChunk));
        runRoute(static_cast<std::size_t>(r), out + done, len);
        P.pos += len;
        done += len;
    }
}

} // namespace km::engine
