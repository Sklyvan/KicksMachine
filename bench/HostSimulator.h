#pragma once
// Host simulator (P4-PRF-001, D-570 to D-572, docs/contracts/P4-PRF-001.md): plays a MIDI pattern through one
// plugin instance without JUCE and measures the thread time of every block. Bench and test code only,
// free of Google Benchmark. Everything runs on the calling thread: the background render of a cached
// run is made before the first measured block.

#include "ThreadTime.h"

#include "engine/BundledPresets.h"
#include "engine/HostParams.h"
#include "engine/KickEngine.h"
#include "engine/ParamRegistry.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"
#include "engine/RenderExecutor.h"
#include "engine/SessionController.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace km::bench {

/// Thread time of one call in microseconds, one clock reading included.
template <typename F>
double timedUs(F&& f) {
    const std::uint64_t t0 = threadTicks();
    std::forward<F>(f)();
    const std::uint64_t t1 = threadTicks();
    return ticksToMicroseconds(t0, t1);
}

/// What timedUs() reads for a call that does nothing (median).
inline double timerCostUs() {
    std::vector<double> v(1001);
    for (double& us : v) us = timedUs([] {});
    return percentile(std::move(v), 50.0);
}

enum class HostMode {
    Live,   ///< every note misses and posts its render job, which nobody serves
    Cached, ///< every note plays a stored render
    Idle,   ///< preset loaded, a kick has been played and has ended, no more notes
};
constexpr std::string_view modeName(HostMode mode) noexcept {
    return mode == HostMode::Live ? "live" : mode == HostMode::Cached ? "cached" : "idle";
}

/// The pattern: phrases of 16 beats at 160 BPM and 48 kHz, a kick on each beat and sixteenths on the last.
struct NoteTimeline {
    struct Kick {
        std::uint8_t note, velocity;
    };
    static constexpr std::int64_t kBeat = 18000;
    static constexpr std::int64_t kPhrase = 16 * kBeat;
    static constexpr std::int64_t kNotesPerPhrase = 19;
    static constexpr std::int64_t kFirst = 37; ///< no note starts exactly on a block
    /// In turn, so two neighbours never share a render.
    static constexpr std::array<Kick, 4> kKicks{{{29, 127}, {31, 100}, {27, 115}, {34, 85}}};

    static constexpr std::int64_t sampleOf(std::int64_t k) noexcept {
        const std::int64_t i = k % kNotesPerPhrase;
        const std::int64_t inPhrase = i < 15 ? i * kBeat : 15 * kBeat + (i - 15) * (kBeat / 4);
        return kFirst + k / kNotesPerPhrase * kPhrase + inPhrase;
    }
    static constexpr Kick kick(std::int64_t k) noexcept { return kKicks[static_cast<std::size_t>(k) % kKicks.size()]; }
};

class HostSimulator {
public:
    static constexpr double kSampleRate = 48000.0;
    static constexpr double kBpm = 160.0;

    enum class Warmup { Full, WithoutRenders }; ///< WithoutRenders: a planted defect for the tests

    struct Block {
        double us = 0.0;       ///< thread time
        bool sounding = false; ///< the engine was not idle all through it
        bool noteOn = false;   ///< a note starts in it
    };

    /// Loads the preset and plays the kicks that come before the measurement. Check problem() before step().
    HostSimulator(std::string_view presetId, HostMode mode, std::size_t block, Warmup warmup = Warmup::Full)
        : mode_(mode), left_(block), right_(block) {
        const auto params = km::engine::hostParams();
        paramCount_ = params.size();
        for (std::size_t i = 0; i < paramCount_; ++i)
            host_[i].store(km::engine::ParamRegistry::instance()[params[i].index].def, std::memory_order_relaxed);
        if (!engine_.prepare(kSampleRate, static_cast<int>(block)) || !controller_.loadPreset(presetId)) {
            setupProblem_ = "the preset cannot be loaded";
            return;
        }
        // Each kick once, to its end. That also touches the memory a block uses.
        for (const auto& kick : NoteTimeline::kKicks) {
            const km::engine::MidiEvent on{0, 0x90, kick.note, kick.velocity};
            process(&on, 1);
            if (mode == HostMode::Cached && warmup == Warmup::Full && !executor_.serve())
                setupProblem_ = "a kick got no stored render";
            for (std::int64_t n = 0; !engine_.isIdle(); n += static_cast<std::int64_t>(block)) {
                if (n > kLongestKick) {
                    setupProblem_ = "a kick does not end";
                    return;
                }
                process(nullptr, 0);
            }
        }
        hits0_ = engine_.cacheHits();
        misses0_ = engine_.cacheMisses();
        jobs0_ = engine_.jobsPosted();
    }

    static constexpr std::size_t blocksFor(int phrases, std::size_t block) noexcept {
        return static_cast<std::size_t>(phrases * NoteTimeline::kPhrase) / block;
    }

    /// Plays and measures the next block of the stream.
    Block step() {
        const auto n = static_cast<std::int64_t>(left_.size());
        km::engine::MidiEvent on{};
        Block b;
        if (const std::int64_t at = NoteTimeline::sampleOf(notes_); mode_ != HostMode::Idle && at < position_ + n) {
            const auto kick = NoteTimeline::kick(notes_++);
            on = {static_cast<std::int32_t>(at - position_), 0x90, kick.note, kick.velocity};
            b.noteOn = true;
        }
        const bool wasIdle = engine_.isIdle();
        b.us = timedUs([&] { process(&on, b.noteOn ? 1 : 0); });
        b.sounding = !wasIdle || !engine_.isIdle();
        for (const float x : right_) peak_ = std::max(peak_, std::fabs(x));
        position_ += n;
        return b;
    }

    /// Empty while the run measures what its mode says.
    [[nodiscard]] std::string problem() const {
        if (!setupProblem_.empty()) return setupProblem_;
        const auto notes = static_cast<std::uint64_t>(notes_);
        if (engine_.droppedNoteOns() != 0) return "a note was dropped";
        if (mode_ == HostMode::Live && (hits() != 0 || misses() != notes || jobs() != notes))
            return "a note was not a miss with a job";
        if (mode_ == HostMode::Cached && (hits() != notes || misses() != 0)) return "a note was not a hit";
        if (mode_ == HostMode::Idle && (!engine_.isIdle() || peak_ != 0.0f)) return "not idle";
        return {};
    }

    // Since the measurement began.
    [[nodiscard]] std::uint64_t hits() const noexcept { return engine_.cacheHits() - hits0_; }
    [[nodiscard]] std::uint64_t misses() const noexcept { return engine_.cacheMisses() - misses0_; }
    [[nodiscard]] std::uint64_t jobs() const noexcept { return engine_.jobsPosted() - jobs0_; }
    [[nodiscard]] float peak() const noexcept { return peak_; }

private:
    static constexpr std::int64_t kLongestKick = 30 * 48000;

    /// Renders when it is told to, on the calling thread; never told to, it is a worker that is late.
    class StepExecutor final : public km::engine::RenderExecutor {
    public:
        bool start(km::engine::RenderClient& client) noexcept override {
            client_ = &client;
            return true;
        }
        void stop(km::engine::RenderClient& client) noexcept override {
            client.handoff().releaseAll(client.cache());
            client_ = nullptr;
        }
        /// One job; the engine takes the render at its next block. False when there was none.
        bool serve() {
            client_->handoff().freeRetired();
            auto* render = client_->renderNext();
            if (render == nullptr) return false;
            if (client_->handoff().tryDeliver(render)) return true;
            km::engine::CachedRender::destroy(render);
            return false;
        }

    private:
        km::engine::RenderClient* client_ = nullptr;
    };

    /// KicksMachineProcessor::processBlock() without JUCE.
    void process(const km::engine::MidiEvent* events, std::size_t count) noexcept {
        loader_.beginBlock();
        for (std::size_t i = 0; i < paramCount_; ++i) values_[i] = host_[i].load(std::memory_order_relaxed);
        loader_.processBlock(left_.data(), left_.size(), values_.data(), kBpm, events, count);
        std::copy(left_.begin(), left_.end(), right_.begin());
    }

    static const km::engine::PresetCatalog& catalogue() {
        static const km::engine::PresetCatalog shared(km::engine::bundledPresets());
        return shared;
    }

    using HostValues = std::array<float, km::engine::kMaxAutomatable>;

    HostMode mode_;
    std::vector<float> left_, right_;
    std::array<std::atomic<float>, km::engine::kMaxAutomatable> host_{}; ///< the host's parameters
    HostValues values_{};
    std::size_t paramCount_ = 0;
    StepExecutor executor_;
    std::unique_ptr<km::engine::KickEngine> enginePtr_ = std::make_unique<km::engine::KickEngine>(&executor_);
    km::engine::KickEngine& engine_ = *enginePtr_;
    km::engine::PresetLoader loader_{engine_};
    km::engine::SessionController controller_{
        loader_, catalogue(),
        {[this](float* v) {
             for (std::size_t i = 0; i < paramCount_; ++i) v[i] = host_[i].load(std::memory_order_relaxed);
         },
         [this](const float* v, km::engine::SessionController::Write) {
             for (std::size_t i = 0; i < paramCount_; ++i) host_[i].store(v[i], std::memory_order_relaxed);
         }}};

    std::int64_t position_ = 0; ///< samples since the measurement began
    std::int64_t notes_ = 0;    ///< notes played since then
    std::uint64_t hits0_ = 0, misses0_ = 0, jobs0_ = 0;
    float peak_ = 0.0f;
    std::string setupProblem_;
};

} // namespace km::bench
