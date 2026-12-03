---
name: dsp-block-template
description: Template and required tests for a new DSP block in plugin/Source/dsp. Use when adding or changing any DSP block.
---
# DSP block template

```cpp
#pragma once
// <Block>: one-line purpose. BRIEF section reference. Used by: <styles>.
#include <cstddef>

namespace km::dsp {

class Block {
public:
    void prepare(double sampleRate, int maxBlock) noexcept; // allocate here only
    void reset() noexcept;                                    // clear state, no allocation
    void setX(float x) noexcept;                              // cheap; heavy coefficient work deferred
    void process(float* data, std::size_t n) noexcept;        // in place, any n <= maxBlock
};

} // namespace km::dsp
```

## Rules
- No JUCE includes. No allocation, locks, I/O, logging or exceptions after `prepare`.
- Deterministic: same state and input give the same output. Seeded noise only. Phase resets to a stored value on note-on.
- float32 audio; double only for accumulators and coefficient maths where needed.
- Nonlinear: follow `adaa-and-oversampling-rules`. Asymmetric: add a DcBlocker after it.
- Feedback paths: add `kAntiDenormal` and rely on `ScopedNoDenormals` from the caller.
- SIMD across parallel structures (resonators, allpass sections, FDN lines) with xsimd; never AVX2 in the baseline.
- Parameter changes are smoothed or applied per 32-sample sub-block, never per sample with expensive maths.

## Required tests (tests/unit/test_<block>.cpp, label fast)
1. Impulse and sine responses against a closed form or reference.
2. No NaN/Inf for extreme inputs (1e6, 1e-30, denormals, silence).
3. Bounded output and no DC drift over 10 s.
4. Block-size independence (1, 17, 64, 1031) and sample rates 44.1 to 192 kHz.
5. Nonlinear blocks: aliasing sweep (see `adaa-and-oversampling-rules`).
6. A benchmark in `bench/` with items per second.
