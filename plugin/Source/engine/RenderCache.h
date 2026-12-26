#pragma once
// Render cache storage (P4-CCH-002, contract docs/contracts/P4-CCH-002.md, D-419, D-490): finished
// kick renders under their full RenderKey, least recently used out first, a hard byte cap.
//
// CachedRender is one heap block: the header (key, sizes, pin count, list link) and the samples right
// behind it, or the header alone when the samples are shared (SharedSamples.h). create() and destroy() are
// the only allocation and free; both run off the audio thread.
// RenderCache has a single owner thread (the audio thread in the plugin) and is not thread-safe by
// design. find, insert, pin, unpin and clear neither allocate nor free, take no lock and are bounded
// by the kMaxEntries slots: whatever leaves the cache is linked onto a RetiredList for the caller to
// free elsewhere (RenderHandoff, P4-CCH-007). A hit needs the full key to be equal; the hash alone
// never selects an entry. No behaviour depends on pointer values.

#include "dsp/Realtime.h"
#include "engine/RenderKey.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace km::engine {

class SharedSamples;

/// One finished render. Made by create(), freed by destroy(), never copied or moved. The samples lie behind
/// the header, or in a block that other instances hold too (P4-CCH-008); all else here is one instance's own.
class alignas(16) CachedRender {
public:
    /// One block of bytesFor(frames, channels) bytes, samples zeroed, sampleRate taken from the key.
    /// nullptr when channels is not 1 or 2, the size does not fit in std::size_t, or the allocation
    /// fails (never throws). Not real-time safe.
    static CachedRender* create(const RenderKey& key, std::size_t frames, int channels) noexcept;
    /// An entry for these mono samples, under their key, holding a reference of its own to them. nullptr when
    /// there is no memory. bytes() counts them in full, whoever else holds them. Not real-time safe.
    static CachedRender* create(SharedSamples& samples) noexcept;
    /// Frees an entry; nullptr is a no-op. Not real-time safe.
    static void destroy(CachedRender* entry) noexcept;
    /// Header size plus frames x channels x sizeof(float); 0 when channels or the size is invalid.
    static std::size_t bytesFor(std::size_t frames, int channels) noexcept KM_REALTIME;

    CachedRender(const CachedRender&) = delete;
    CachedRender& operator=(const CachedRender&) = delete;

    [[nodiscard]] const RenderKey& key() const noexcept KM_REALTIME { return key_; }
    [[nodiscard]] std::size_t frames() const noexcept KM_REALTIME { return frames_; }
    [[nodiscard]] int channels() const noexcept KM_REALTIME { return channels_; }
    /// Frames until the kick has ended for a note that follows it (D-534); frames() unless set. Set by
    /// the worker before it delivers the entry.
    [[nodiscard]] std::size_t soundingFrames() const noexcept KM_REALTIME { return soundingFrames_; }
    void setSoundingFrames(std::size_t n) noexcept { soundingFrames_ = n < frames_ ? n : frames_; }
    [[nodiscard]] double sampleRate() const noexcept KM_REALTIME { return sampleRate_; }
    [[nodiscard]] std::size_t bytes() const noexcept KM_REALTIME { return bytes_; }
    /// Voice cores playing this entry (RenderCache::pin and unpin).
    [[nodiscard]] std::uint32_t pins() const noexcept KM_REALTIME { return pins_; }
    /// frames() x channels() floats, one channel after the other. They end at the end of the block.
    [[nodiscard]] float* samples() noexcept KM_REALTIME { return samples_; }
    [[nodiscard]] const float* samples() const noexcept KM_REALTIME { return samples_; }

private:
    friend class RetiredList;
    friend class RenderCache;
    CachedRender(const RenderKey& key, std::size_t frames, int channels, std::size_t bytes, double sampleRate,
                 SharedSamples* shared, float* samples) noexcept
        : key_(key), frames_(frames), soundingFrames_(frames), bytes_(bytes), sampleRate_(sampleRate),
          shared_(shared), samples_(samples), channels_(channels) {}
    ~CachedRender() = default;

    RenderKey key_;
    std::size_t frames_;
    std::size_t soundingFrames_;
    std::size_t bytes_; ///< bytesFor(frames_, channels_)
    double sampleRate_;
    SharedSamples* const shared_; ///< nullptr: the samples are this entry's own
    float* const samples_;        ///< behind the header, or of shared_
    CachedRender* next_ = nullptr; ///< RetiredList link; nullptr while the entry is not on a list
    int channels_;
    std::uint32_t pins_ = 0;
};

/// First in, first out list of entries waiting to be freed, linked through the entries themselves.
/// It does not own them: whoever empties it frees them. Single thread at a time.
class RetiredList {
public:
    RetiredList() noexcept = default;
    RetiredList(const RetiredList&) = delete;
    RetiredList& operator=(const RetiredList&) = delete;

    void pushBack(CachedRender* entry) noexcept KM_REALTIME; ///< entry: not null, on no list
    [[nodiscard]] CachedRender* front() const noexcept KM_REALTIME { return head_; }
    CachedRender* popFront() noexcept KM_REALTIME; ///< nullptr when empty
    [[nodiscard]] bool empty() const noexcept KM_REALTIME { return head_ == nullptr; }
    [[nodiscard]] std::size_t size() const noexcept KM_REALTIME { return size_; }

private:
    CachedRender* head_ = nullptr;
    CachedRender* tail_ = nullptr;
    std::size_t size_ = 0;
};

class RenderCache {
public:
    static constexpr std::size_t kMaxEntries = 256;
    static constexpr std::size_t kDefaultCapBytes = std::size_t{32} * 1024 * 1024; ///< headers included

    enum class InsertResult : std::uint8_t {
        Stored,    ///< in the cache; evicted entries are on `retired`, least recently used first
        Duplicate, ///< the key was present: the stored entry stays and is refreshed, the new one is retired
        TooLarge,  ///< larger than the cap alone: the new entry is retired, the cache is unchanged
        NoRoom,    ///< fits only by evicting a pinned entry: the new one is retired, the cache is unchanged
    };

    explicit RenderCache(std::size_t capBytes = kDefaultCapBytes) noexcept;
    /// Frees whatever is still stored, pinned or not (D-490). Off the audio thread, after audio stopped.
    ~RenderCache();
    RenderCache(const RenderCache&) = delete;
    RenderCache& operator=(const RenderCache&) = delete;

    /// The entry stored under exactly this key, made most recently used; nullptr on a miss. The pointer
    /// is valid until the next insert or clear, or for as long as the caller holds a pin.
    [[nodiscard]] CachedRender* find(const RenderKey& key) noexcept KM_REALTIME;
    /// Takes ownership of `entry` (not null, not pinned, on no list). An entry that is already stored
    /// is a Duplicate and stays where it is.
    InsertResult insert(CachedRender* entry, RetiredList& retired) noexcept KM_REALTIME;
    /// Counted: one pin per voice core that plays the entry. A pinned entry is never retired.
    void pin(CachedRender* entry) noexcept KM_REALTIME;
    void unpin(CachedRender* entry) noexcept KM_REALTIME;
    /// Retires every unpinned entry, least recently used first.
    void clear(RetiredList& retired) noexcept KM_REALTIME;

    [[nodiscard]] std::size_t bytesUsed() const noexcept KM_REALTIME { return bytesUsed_; }
    [[nodiscard]] std::size_t size() const noexcept KM_REALTIME { return size_; }
    [[nodiscard]] std::size_t capBytes() const noexcept KM_REALTIME { return capBytes_; }

private:
    struct Slot {
        std::uint64_t hash = 0; ///< entry->key().hash, so a scan does not touch the entries
        CachedRender* entry = nullptr;
    };
    void retireUnpinned(std::size_t end, RetiredList& retired) noexcept KM_REALTIME;

    /// The first size_ slots are in use, in recency order: slot 0 is the least recently used. Eviction
    /// and clear() are then one pass from the front, and there is no counter that could wrap.
    std::array<Slot, kMaxEntries> slots_{};
    std::size_t size_ = 0;
    std::size_t bytesUsed_ = 0;
    std::size_t capBytes_;
};

} // namespace km::engine
