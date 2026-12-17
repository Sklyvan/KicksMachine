#pragma once
// STUB (P1-DSP-009, tests-first commit): declares the API of docs/contracts/P1-DSP-009.md so the
// acceptance tests compile. process() passes the audio through. The dsp-engineer replaces this
// file and StaticEq.cpp with the real block; the public API stays.

#include "dsp/RbjBiquad.h"
#include "dsp/Realtime.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace km::dsp {

struct BandSettings {
    bool enabled = false;
    RbjType type = RbjType::Peak;
    float freqHz = 1000.0f;
    float gainDb = 0.0f;
    float q = 0.707f;
};

class StaticEq {
public:
    static constexpr std::size_t kMaxBands = 8;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;
    void setBand(std::size_t index, const BandSettings& settings) noexcept;
    void process(float* data, std::size_t n) noexcept KM_REALTIME;
    std::uint64_t coefficientUpdates() const noexcept { return updates_; }

private:
    std::uint64_t updates_ = 0; // STUB
};

} // namespace km::dsp
