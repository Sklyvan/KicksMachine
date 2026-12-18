# P1-DSP-016B: no pre-ringing means a causal, monotone rise to the peak

Retroactive contract: the implementation exists on `feat/dsp-oversampling` (PR #3). Test-first order is not attested by this file.

## Scope
- In: the impulse-response shape of the live IIR up/down pair (`Oversampler`, `OversamplingFilter::LiveIir`) at 2x, 4x and 8x: causal, non-negative and monotonically rising before the main peak, peak within 6 base-rate samples.
- Out: the original P1-DSP-016 wording (kept, judged separately), latency and stopband figures (P1-DSP-016), the FIR family (symmetric pre-ringing is expected there and trimmed, P1-DSP-015).

## Acceptance tests
Carries the ctest label `fast`. Run: `ctest --test-dir build-clang -L fast -R "IIR round trip has no pre-ringing" --output-on-failure`.

| Acceptance text (feature_list.json) | Catch2 test case | File | Threshold |
|---|---|---|---|
| Impulse through the live IIR up/down pair at 2x, 4x and 8x: zero output before the input impulse, non-negative and monotonically rising samples before the peak, peak within 6 base-rate samples | "IIR round trip has no pre-ringing" | tests/unit/test_oversampler.cpp | factors 2, 4, 8 and 16, unit impulse at index 0, one 64-sample block: peak index <= 6; for every i before the peak, y[i] >= -1e-6 and y[i + 1] >= y[i]. The "zero output before the input impulse" clause is NOT asserted (see Gaps) |
| No oscillation (sign change) before the main peak | "IIR round trip has no pre-ringing" | tests/unit/test_oversampler.cpp | same loop: y[i] >= -1e-6 before the peak |

## Budgets
None of its own. CPU and latency budgets of the same code are in `docs/contracts/P1-DSP-016.md`.

## Constraints
- Same real-time constraints as P1-DSP-016: `noexcept`, no allocation, locks or I/O in `upsample()` and `downsample()`.
- The shape must hold for every live factor offered to the renderer (2x, 4x, 8x) and at every supported sample rate; the designs are normalised, so the base-rate response does not depend on the sample rate.
- Determinism: the impulse response is identical after `reset()`.
- Privacy: synthetic signals only.

## Risks and decisions
- The reading "monotone rise" replaces an energy figure that no causal 20 kHz filter can meet (BLOCKERS, NOTE P1-DSP-016). The original text stays in P1-DSP-016, as BRIEF 13.1 forbids weakening acceptance text.
- A kick's tok is the first sound of the note: any pre-echo ahead of it is the audible failure this feature guards against (BRIEF 6.2).

## Gaps
- "Zero output before the input impulse" has no assertion. The test places the impulse at index 0, so there are no earlier output samples to inspect. The implementation is causal by construction, but the clause needs a case with the impulse at an index above 0, not aligned to a block edge, asserting exact zeros before it. Fix: add that case to `tests/unit/test_oversampler.cpp` (adding a test, not changing one).
- Non-negativity is checked with a tolerance of -1e-6, not strictly. A sign change smaller than 1e-6 (-120 dB relative to a unit impulse) would pass.
- The shape is tested on the bare oversampler only, not through a `NonlinearStage` with ADAA1 shapers (ADAA1 is a two-tap average at the top rate, so the rise should stay monotone, but nothing asserts it).
- Dependency order: P1-DSP-016B depends on P1-DSP-016, whose second acceptance test cannot be met as written. If the evaluator keeps P1-DSP-016 at `passes: false`, this feature cannot be picked by the rule in CLAUDE.md even though its own tests pass. The orchestrator has to resolve that with the evaluator.
- `dsp-architect-reviewer` approval is pending.
