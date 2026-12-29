#pragma once
// The kick that the window shows (P7-UI-005, D-688). No JUCE. A client of the render pool that all
// instances share, beside the one of the engine: it has no renderer of its own, and a kick that some
// instance holds already comes without a render, the very samples that are played.
//
//   message thread: want() -> the pool, when nobody waits for a kick that is played -> take()
//
// The newest wish wins, one render at a time, with a pause between two while a knob turns. Everything but the
// constructor and the destructor is cheap enough for each refresh of the display. Never the audio thread.

#include "engine/ParamValues.h"
#include "engine/RenderCache.h"
#include "engine/RenderExecutor.h"
#include "engine/RenderHandoff.h"
#include "engine/RenderJob.h"
#include "ui/KickPicture.h"

#include <chrono>
#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>

namespace km::ui {

class KickSource final : private engine::RenderClient {
public:
    /// The most a kick may take in memory; the same as for the stored renders of the engine: 9.5 s at 48 kHz.
    static constexpr std::size_t kMaxBytes = std::size_t{7} * 256 * 1024;
    static constexpr double kShownRate = 48000.0; ///< for hosts above it
    static constexpr std::chrono::milliseconds kPause{100};

    /// columns: of the pictures.
    explicit KickSource(std::size_t columns, std::unique_ptr<engine::RenderExecutor>);
    ~KickSource() override; ///< does not wait for a render under way
    KickSource(const KickSource&) = delete;
    KickSource& operator=(const KickSource&) = delete;

    /// The kick to show: values with the macros applied, as KickEngine::playedValues() makes them. Does
    /// nothing when it is the one asked for already.
    void want(const engine::ParamValues& effective, int note, double bpm, double sampleRate);
    /// A picture that has arrived since the last call. A kick over kMaxBytes has a length and no waveform.
    [[nodiscard]] std::optional<KickPicture> take();

private:
    engine::CachedRender* renderNext() noexcept override { return nullptr; } ///< the pool renders
    bool takeWarmJob(engine::RenderJob& job) noexcept override;
    void jobDone(bool made) noexcept override;
    engine::RenderHandoff& handoff() noexcept override { return handoff_; }
    engine::RenderCache& cache() noexcept override { return cache_; }

    const std::size_t columns_;
    const std::unique_ptr<engine::RenderExecutor> executor_;
    engine::RenderCache cache_{2 * kMaxBytes}; ///< holds one render, from its arrival to its picture
    engine::RenderHandoff handoff_{2, 4};
    engine::RenderKey key_; ///< makes the next one; the message thread's
    std::optional<KickPicture> tooLong_;

    std::mutex mutex_; ///< guards what follows; held for a copy at most
    engine::RenderJob wanted_, made_;
    bool waiting_ = false;  ///< wanted_ was not taken yet
    bool underWay_ = false; ///< made_ is with the pool or has not been fetched
    std::chrono::steady_clock::time_point next_{}; ///< no job before
};

} // namespace km::ui
