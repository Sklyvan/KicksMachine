---
name: adaa-and-oversampling-rules
description: Decision table for anti-aliasing (ADAA order, oversampling factor and filter type) per block and renderer (BRIEF 6.2). Use when writing or reviewing any nonlinear DSP.
---
# Anti-aliasing decision table

| Situation | Live renderer | Reference renderer |
|---|---|---|
| Memoryless shaper outside feedback (clip, fold, inflator, bitcrusher pre-quantiser) | ADAA1 + oversampling | ADAA2 + oversampling |
| Shaper inside a feedback loop (saturating resonator, drive in filter, distortion in reverb loop) | oversampling only, NO ADAA | oversampling only, NO ADAA |
| Drawn or fitted curve | LUT-integrated ADAA1, table pre-integrated off the audio thread | LUT-integrated ADAA2 |
| Linear blocks (EQ, allpass) between nonlinear stages | run at the oversampled rate inside the same up/down pair | same |

Oversampling factors: eco 2x, default 4x, HQ 8x, 16x offline only.

Filters:
- Live: polyphase IIR half-band cascades, minimum phase (no pre-ringing before the tok), 1 to 3 samples latency. Report the latency in whole samples, constant across modes (pad lower modes).
- Reference: linear-phase FIR half-bands, stopband >= 100 dB; trim the leading delay exactly.

Grouping: consecutive nonlinear stages of one layer share one up/down pair.

Ill-conditioning: when |x[n] - x[n-1]| < 1e-5 * max(1, |x[n]|, |x[n-1]|), evaluate f at the midpoint. Compute antiderivative differences in double. Unit-test identical and nearly identical consecutive inputs.

Tests (CI gate): sine sweep 1 kHz to 20 kHz at 0 dBFS through each nonlinear block; aliased (non-harmonic) energy below -80 dBFS in the reference renderer and below -60 dBFS live. Use `km::test::aliasingDb` from tests/TestUtils.h for single tones; sweeps compare against the known harmonic trajectory.

Implemented so far: `Adaa1<Fn>` and `Adaa2<Fn>` in `dsp/Shapers.h` with HardClip, Tanh, Cubic, SineFold (each has f, F, F2); `Oversampler` in `dsp/Oversampler.h` (coefficients from `tools/dsp_design/design_halfbands.py`, DECISIONS D-010); `NonlinearStage<...>` and `RenderQuality` in `dsp/NonlinearStage.h` for the grouping rule. Sweep gate: `tests/unit/test_aliasing.cpp` (method in D-012). Live 4x at high drive misses -60 dBFS (BLOCKERS); `RenderQuality::LiveHq` passes.
