#pragma once
// Samples that several instances may hold (P4-CCH-008, D-604). One heap block: this header with the key,
// and the samples behind it. Written by the thread that made it, before share(); never again.
//
// A CachedRender holds one reference (CachedRender::create(SharedSamples&)). References are taken and given
// back where entries are made and destroyed, so never on the audio thread. SampleTable finds the block of a
// key for as long as anybody holds it; it holds none itself. Every block keeps its table alive.

#include "engine/RenderKey.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>

namespace km::engine {

class SampleTable;

class alignas(16) SharedSamples {
public:
    /// Mono, zeroed, with one reference that belongs to the caller. nullptr when there is no memory.
    static SharedSamples* create(std::shared_ptr<SampleTable> table, const RenderKey& key, std::size_t frames) noexcept;
    SharedSamples(const SharedSamples&) = delete;
    SharedSamples& operator=(const SharedSamples&) = delete;

    void retain() noexcept; ///< by a caller that holds a reference already
    void release() noexcept; ///< the last one takes the block out of the table and frees it

    [[nodiscard]] const RenderKey& key() const noexcept { return key_; }
    [[nodiscard]] std::size_t frames() const noexcept { return frames_; }
    [[nodiscard]] std::size_t soundingFrames() const noexcept { return soundingFrames_; }
    void setSoundingFrames(std::size_t n) noexcept { soundingFrames_ = n < frames_ ? n : frames_; } ///< before share()
    [[nodiscard]] float* samples() noexcept { return reinterpret_cast<float*>(this + 1); }

private:
    friend class SampleTable;
    SharedSamples(std::shared_ptr<SampleTable> table, const RenderKey& key, std::size_t frames) noexcept;
    ~SharedSamples() = default;

    std::shared_ptr<SampleTable> table_;
    std::atomic<std::uint32_t> references_{1};
    bool listed_ = false; ///< under the lock of the table, as the links
    SharedSamples* previous_ = nullptr;
    SharedSamples* next_ = nullptr;
    std::size_t frames_, soundingFrames_;
    RenderKey key_;
};

class SampleTable {
public:
    /// From now on holdListed() gives this block. The caller holds a reference.
    void share(SharedSamples& block) noexcept;
    /// The block with exactly this key, with a reference for the caller; nullptr when nobody holds one.
    [[nodiscard]] SharedSamples* holdListed(const RenderKey& key) noexcept;
    [[nodiscard]] std::size_t listedBlocks() noexcept;

private:
    friend class SharedSamples;
    void remove(SharedSamples& block) noexcept;

    std::mutex mutex_;
    SharedSamples* first_ = nullptr;
    std::size_t size_ = 0;
};

} // namespace km::engine
