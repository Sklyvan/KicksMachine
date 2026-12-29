#pragma once
// LayerGraph (P1-ENG-003, docs/contracts/P1-ENG-003.md, D-253).
//
// Tests: tests/unit/test_layer_graph.cpp ([p1-eng-003]). KickVoice owns one LayerGraph per render
// core and runs it when the description has an active block (an empty description keeps the
// voice's original summing path, bit for bit).
//
// Block pool (contract section 7, D-253): prepare() allocates every block that can exist: per
// shaper group the eleven shaper types x five reprocess passes at the oversampled rate (Main, and
// Hq where the quality switches), the twenty bells at the base rate and at the Main and Hq high
// rates, four segment oversampler pairs, the five colour effects, both reverb types for reverb A
// and B, and the alignment delay lines. A description only selects, orders and configures them.
// Shaper types are selected at runtime (one switch per group and sub-block, never per sample).
//
// What it is: the routing of the registry's chain blocks. Every shaper group, EQ bell and routable
// effect has a `route` (tok, tick, punch, tail, rumble, noise, bus) and a `position` (D-061). A
// GraphDesc is that routing, sorted, validated and capped: one ordered chain per route. A layer is
// its source (the voice's oscillator or noise instance, with level and envelope) followed by its
// chain; the bus sums the six layer outputs in a fixed order, runs the bus chain, and hands the
// result to the voice's bus clipper and DC blocker.

#include "dsp/NonlinearStage.h"
#include "dsp/Realtime.h"
#include "engine/Curves.h"
#include "engine/ParamValues.h"
#include "engine/Preset.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace km::engine {

/// Same order as the registry's route choice list: "tok", "tick", "punch", "tail", "rumble", "noise", "bus".
enum class Route : std::uint8_t { Tok = 0, Tick, Punch, Tail, Rumble, Noise, Bus };
inline constexpr std::size_t kNumRoutes = 7;
inline constexpr std::size_t kNumSources = 6; ///< routes Tok..Noise carry a source; Bus does not
/// Longest chain of one route. A route that receives more blocks keeps the first kMaxChainBlocks in
/// chain order (GraphIssue::ChainTooLong).
inline constexpr std::size_t kMaxChainBlocks = 16;

/// Declaration order is the tie-break of D-061: equal positions run in ascending stable ID, and the
/// IDs sort shaper groups (2000..), EQ bells (3000..), then effects by pid::Fx (5000 + 50 * Fx).
enum class BlockKind : std::uint8_t {
    ShaperGroup = 0, ///< index 0..3 (shpA..shpD)
    EqBell,          ///< index 0..19 (eq01..eq20)
    Flanger,
    RingMod,
    Disperser,
    Phaser,
    Resonator,
    Vocoder,
    Formant,
    ReverbA,
    ReverbB,
    Multiband,
    Transient,
};

struct GraphBlock {
    BlockKind kind = BlockKind::ShaperGroup;
    std::uint8_t index = 0; ///< shaper group or bell number; 0 for an effect
    /// False for a block kept in the chain but not run: a reserved block whose DSP has not landed
    /// (vocoder, formant, multiband, transient: bit-exact pass-through, latency 0) or a shaper
    /// group dropped by the layout rule. An inactive block adds no latency and no processing.
    bool active = true;
    /// Shaper group: the reprocess passes that run. Every pass counts as a shaper in the layout rule
    /// (D-254); passes the rule rejects are dropped from the end (kIssueLayoutRejected). 1 otherwise.
    std::uint8_t passes = 1;
    /// Peak bound of the block for ANY input bounded by 1 (D-254 round 2): the L1 norm of its
    /// impulse response, or an upper envelope of it. Gain-only group: its output gain, with
    /// lanes the highest one they reach (D-563). Bell: the L1
    /// norm of its biquad, the largest over kBoundRates; with lanes, the largest on their way and a margin for
    /// the movement (D-696). Flanger, phaser, disperser: envelopes
    /// fitted to the measured L1 norm with a margin. Resonator and reverbs: kUnboundedLevel (no
    /// finite bound is claimed). Ring modulator: 1. Shaper groups that run are bounded by the
    /// segment walk instead. 1 for an inactive block. Rounded up when narrowed to float, so it is
    /// never below the double bound (D-445). A disperser's bound here is for the requested stages
    /// (Reference), and the layout rule is judged with it; a live graph takes its segment tiers and
    /// output bound from its own copy at the stages it runs, on the chain described here (D-446).
    float bound = 1.0f;

    friend bool operator==(const GraphBlock&, const GraphBlock&) = default;
};

/// Bit set in GraphDesc::issues.
enum GraphIssue : std::uint32_t {
    kIssueNone = 0,
    kIssueChainTooLong = 1u << 0,        ///< a route had more than kMaxChainBlocks enabled blocks; the last were dropped
    kIssueLayoutRejected = 1u << 1,      ///< a run of shaper groups failed the layout rule; the last groups of it are inactive
    kIssueReservedBlock = 1u << 2,       ///< an enabled reserved block is passed through
    /// A bias would make a clipper clip that does not without it, and the layout rule would not take that one
    /// more shaper (D-646): the whole kick plays as at Bias 0. Every block keeps its place.
    kIssueBiasRejected = 1u << 3,
    kIssueLaneTarget = 1u << 4, ///< an enabled lane points at a parameter that no lane can move (D-427); it does nothing
};

/// Bit set in GraphDesc::warnings: notes on how a render runs the chain. Unlike an issue, a warning
/// changes nothing in the chain (every block keeps its place and runs).
enum GraphWarning : std::uint32_t {
    kWarnNone = 0,
    /// A segment's shaper argument is above 16, where D-019 asks for 16x. 16x is offline only
    /// (BRIEF 6.2): a Live render runs the segment at IIR 8x and its aliasing may exceed the Live
    /// gate (D-254 round 2). Reference renders are unaffected.
    /// Judged with Bias too, also when the Bias is refused (kIssueBiasRejected): then it can be set although the
    /// kick that plays, the one without Bias, stays under 16.
    kWarnLiveQualityReduced = 1u << 0,
    /// An enabled disperser asks for more than dsp::AllpassDisperser::kMaxLiveStages (32) stages: a
    /// live render (Eco, Live, LiveHq) runs 32, a Reference render all of them (BRIEF 6.1, D-415).
    /// The layout rule stays on the requested stages: kIssueLayoutRejected can drop shaper passes
    /// that a request for 32 stages keeps, in every quality (D-446).
    kWarnLiveStagesReduced = 1u << 1,
};

/// Level the walk carries after a block with no finite peak bound (resonator, reverbs): far above
/// any finite bound, so the segments after it get the top Live tier and the layout rule is judged
/// at the worst level (D-254 round 2). Finite, so a single shaper is still supported.
inline constexpr double kUnboundedLevel = 1.0e6;
/// The voice keeps a graph core alive while its output is above this (-120 dBFS) and for
/// LayerGraph::holdSamples() after (D-254 round 2).
inline constexpr float kGraphHoldFloor = 1.0e-6f;
/// Upper bound of the time from a reverb's input to its first output above kGraphHoldFloor at
/// predelay 0, for both types and every rate (pinned by a test; D-254 round 2).
inline constexpr double kReverbFirstArrivalSeconds = 0.25;

/// The sorted, validated routing. Trivially copyable (plain arrays), no allocation.
struct GraphDesc {
    std::array<std::uint8_t, kNumRoutes> count{};
    std::array<std::array<GraphBlock, kMaxChainBlocks>, kNumRoutes> blocks{};
    std::uint32_t issues = kIssueNone;
    std::uint32_t warnings = kWarnNone;

    [[nodiscard]] std::size_t size(Route r) const noexcept { return count[static_cast<std::size_t>(r)]; }
    [[nodiscard]] const GraphBlock& at(Route r, std::size_t i) const noexcept {
        return blocks[static_cast<std::size_t>(r)][i];
    }
    /// Blocks of the route that are run (active).
    [[nodiscard]] std::size_t activeCount(Route r) const noexcept {
        std::size_t n = 0;
        for (std::size_t i = 0; i < size(r); ++i) n += at(r, i).active ? 1u : 0u;
        return n;
    }
};

/// Pure function of the snapshot: the enabled blocks of each
/// route, sorted by (position, stable ID), capped, validated. No allocation, no locks, no I/O.
[[nodiscard]] GraphDesc describeGraph(const ParamValues& values, const CurveSet& curves) noexcept KM_REALTIME;

/// Bell bounds of the last snapshots a describeGraph caller passed (D-417, D-445). A bell's bound is
/// a function of type, Q and the reach of frequency and gain (D-696), and costs a walk over eleven sample rates;
/// everything else in a description is cheap. Caller owned, no heap, trivially copyable: a copy is an
/// independent cache. A default constructed cache is empty.
struct BellBoundCache {
    std::uint32_t lastEvaluated = 0; ///< bit b: the last describeGraph call evaluated bell b's bound
    std::uint32_t valid = 0;         ///< bit b: entry b holds a bound
    struct Entry {
        std::int32_t type = 0;
        std::uint32_t freq = 0, gain = 0, q = 0; ///< bits of the floats: an exact key
        std::array<std::uint32_t, 4> reach{};    ///< the same of what lanes reach (0 without)
        std::uint32_t lanes = 0;                 ///< how many lanes move it
        float bound = 1.0f;                      ///< GraphBlock::bound, already rounded up
    };
    std::array<Entry, pid::kNumEqBells> entries{};
};

/// The same result as the pure overload, bit for bit, with the bounds of unchanged bells taken from
/// the cache. A bell that is off or of a reserved type is neither evaluated nor stored. Allocation
/// free on every call, the first included.
[[nodiscard]] GraphDesc describeGraph(const ParamValues& values, const CurveSet& curves,
                                      BellBoundCache& cache) noexcept KM_REALTIME;

struct GraphLoadResult {
    bool ok = false;
    std::string error;
    std::vector<std::string> warnings;
};

/// Loads a preset-format JSON description (D-064, tolerant) and its graph. On failure
/// `preset` and `desc` are unchanged. Control side only (allocates).
GraphLoadResult loadGraphJson(std::string_view json, Preset& preset, GraphDesc& desc);

class LevelLanes;

/// The runtime graph.
class LayerGraph {
public:
    /// Internal processing grid: every call is cut at multiples of kChunk samples of graph time.
    static constexpr std::size_t kChunk = 32;
    /// Longest alignment delay in samples (whole part); larger differences are clamped.
    static constexpr std::size_t kMaxAlign = 4096;

    LayerGraph();
    ~LayerGraph();
    LayerGraph(const LayerGraph&) = delete;
    LayerGraph& operator=(const LayerGraph&) = delete;

    /// Control side: allocates the block pool, the delay lines and the oversamplers.
    void prepare(double sampleRate, int maxBlock, dsp::RenderQuality quality);
    void reset() noexcept KM_REALTIME;

    /// Audio side, between sub-blocks or at note-on: takes the description and the block settings
    /// from a snapshot already quantised to display resolution (ParamValues::quantised()).
    /// Allocation-free. Blocks whose membership or settings changed restart from a zero state.
    /// `lanes`: the started lanes of the note, which must outlive its processing. The graph takes those of
    /// the output gains and drives of the groups that run (D-563, D-696), of the bells and of the reverbs' Mix.
    /// Without them the parameters stay where they are.
    void configure(const ParamValues& quantised, const CurveSet& curves, const GraphDesc& desc, int midiNote,
                   LevelLanes* lanes = nullptr) noexcept KM_REALTIME;

    /// Exact latency of the route's own chain in samples (sum of its active blocks; 0 for an empty
    /// chain), before alignment.
    [[nodiscard]] double chainLatency(Route r) const noexcept KM_REALTIME;
    /// Exact latency of the whole graph in samples: the largest layer chain latency of the enabled
    /// layers plus the bus chain latency. Every layer reaches the bus output this many samples late.
    [[nodiscard]] double latency() const noexcept KM_REALTIME;
    /// Samples after the last sounding source during which the graph may still hold delayed signal
    /// (latency, reverb predelay and first arrivals, flanger delay; D-254). The voice does not go
    /// idle before they have passed. 0 for an empty description.
    [[nodiscard]] double holdSamples() const noexcept KM_REALTIME;
    /// Peak bound of the bus output for the configured note (D-254 round 2): the level walk from
    /// the layer source gains through every enabled layer chain, their sum, and the bus chain.
    /// The voice's bus clipper judges its Live quality from it. 0 before configure().
    [[nodiscard]] double outputBound() const noexcept KM_REALTIME;

    /// One block of `n` samples. `sources[r]` is layer r's source (level and envelope applied) or
    /// nullptr for a layer that is off. `out` receives the bus chain output: sample k of `out` is
    /// the result of input sample k - latency(). Sources and out may not alias.
    void process(const std::array<const float*, kNumSources>& sources, float* out, std::size_t n) noexcept KM_REALTIME;

    /// Diagnostics and tests: one route's chain alone, no alignment delay, no sum. `in` and `out`
    /// may alias. Routes Tok..Bus.
    void processChain(Route r, const float* in, float* out, std::size_t n) noexcept KM_REALTIME;

    /// Number of active blocks of the route in the current description.
    [[nodiscard]] std::size_t activeBlocks(Route r) const noexcept;

    /// True when the current description runs at least one block (the voice skips the graph otherwise).
    [[nodiscard]] bool hasActiveBlocks() const noexcept;
    /// Heap bytes held by the prepared pool (diagnostics, the memory report of the PR).
    [[nodiscard]] std::size_t heapBytes() const noexcept;
    /// Oversampling factor of the route's first segment (0 if none), for tests and diagnostics.
    [[nodiscard]] int segmentFactor(Route r) const noexcept;

    /// Whether a layer's chain may be skipped while its input and all its states are exactly zero (the
    /// same bits, docs/contracts/note-on-cost.md). Off for the comparison in the tests.
    void setRestSkip(bool on) noexcept { restSkip_ = on; }
    /// Samples skipped that way since prepare(), summed over the layer chains.
    [[nodiscard]] std::uint64_t restSkippedSamples() const noexcept { return restSkip_ ? restSkipped_ : 0; }

    struct Pool; ///< the block pool, defined in LayerGraph.cpp

private:
    void runRoute(std::size_t r, float* data, std::size_t n) noexcept KM_REALTIME;
    [[nodiscard]] bool routeAtRest(std::size_t r) const noexcept KM_REALTIME;
    void skipRoute(std::size_t r, std::size_t n) noexcept KM_REALTIME;

    std::unique_ptr<Pool> pool_;
    double sampleRate_ = 48000.0;
    dsp::RenderQuality quality_ = dsp::RenderQuality::Live;
    GraphDesc desc_{};
    bool restSkip_ = true;
    std::uint64_t restSkipped_ = 0;
};

} // namespace km::engine
