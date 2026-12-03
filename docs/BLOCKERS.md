# Blockers

Format: `BLOCKED <feature id>`: what failed, what was tried (models, efforts), flag that hides it, what would unblock it.

## BLOCKED P1-DSP-019 (live 4x at high drive)
- **What fails:** the live default (IIR 4x + ADAA1) cannot keep sweep aliasing below -60 dBFS when a shaper is driven hard. At +12 dB drive the worst tones read hard clip -55.5, cubic -47.9 and tanh -59.9 dBFS (sine fold passes at -61.1); only fundamentals of 10 kHz and up fail (2, 3 and 1 of 27 tones). The literal 0 dBFS gate (unity drive) passes for every shaper (worst -74.8 dBFS, cubic) and is in CI.
- **What was tried (Opus 5.5, high effort):** stronger 4x filters (6 + 4 coefficients, 96 / 132 dB): no change, so the limit is ADAA1 aliasing at 192 kHz, not filtering. 8x IIR + ADAA1 with an 80 dB first stage reaches -71.4 dBFS worst (tested, `RenderQuality::LiveHq`, 4.18 samples latency). 16x gets to -75.8 at +20 dB drive. ADAA2 is reference-only by rule (BRIEF 6.2). Python simulation and C++ agree within 0.1 dB.
- **Flag that hides it:** `RenderQuality::LiveHq` (IIR 8x + ADAA1) passes at +12 dB drive and is available to the live renderer.
- **What would unblock it:** a P3 live-renderer policy decision: either select `LiveHq` for shaper groups driven above about +3 dB (costs about 1.9x the 4x CPU: 22.7 vs 12.2 us per 128-sample block for one tanh stage, and 4.18 vs 2.99 samples latency), or accept the shortfall for fundamentals of 10 kHz and up (kick fundamentals are below 200 Hz). The cache-miss-only role of the live renderer (BRIEF 9b) makes the first option affordable.

- **Orchestrator decision (D-018):** take the first option. Tracked as feature P3-ENG-AA01; this blocker closes when that feature passes.

## NOTE P1-DSP-016 (acceptance wording)
- The criterion "energy before peak below -80 dB" cannot be met by any causal filter band-limited to 20 kHz at 48 kHz: the main lobe itself spans about 3 samples, so its rising edge already holds about 5 to 34% of the energy (2x to 4x). The implemented test checks what pre-ringing means: before the peak the round-trip impulse response is non-negative and rises monotonically (no oscillation), and all zeros are on the unit circle (minimum phase). The evaluator or planner should reword the criterion, for example "no sign change before the main peak".

## NOTE P4-ENG-002 (live repitch above +12 semitones, D-083)
- Live qualities varispeed upwards by at most +12 semitones and move the base note for the rest; Reference varispeeds up to +24 (D-083). Today a repitched layer is an oscillator with envelopes, so the difference is small, but once per-layer processing sits inside the repitched render, live and reference (and a cache-miss hit against the cached render of the same note) differ by up to an octave of transposition above fixedNote + 12. The P4 equivalence set (notes F1, A1, C2, G2) stays below that range. When P4-ENG-002 is planned, add a note above fixedNote + 12 (for example fixedNote + 19 on a preset with every tonal layer repitched) to its note set, and either meet the tolerance or log the accepted difference. Tracked here until that feature's contract carries it.

## RESOLVED P3-DSP-021/022 (live repitch worst case at 48 kHz, p99)
- **Was:** `BM_KickVoiceWorstCase` at 48 kHz live (5 tonal layers repitched +24 st, 8 punch retriggers, 150 BPM) had p99 per-block thread time 5.05 to 7.2% of the block period against the BRIEF 9b 5% live budget (D-083).
- **Resolved by D-084 (Opus 5.5), no flag, same samples:** shared retrigger hits (one render, delayed copies), repitch work ahead of need, exact-length latency priming, no libm floor on the hot path. p99 at 48 kHz is now 2.8 to 4.7% (p50 1.8 to 3.1%) in all four cases, 5 repetitions each; the gate passes 20 of 20 runs. 192 kHz p99 13 to 21% (gate 50%).
- **Update (D-110):** the gate now also covers hits beyond the shared-hit history (1/2 and 1 beat apart), which render themselves per hit, and km_bench exits nonzero on a failed gate. 48 kHz p99 2.3 to 3.7% in every gated case on a quiet machine. Second re-review: the case where no hit can share (1 beat at 43.9 BPM, hold 4 s, punch decay 8 s, 12 s note interval) is gated too: clang p99 3.04 to 3.85% (64 samples) and 3.27 to 3.78% (128) over 20 repetitions, MSVC 19.44 4.06 to 4.90%, all under 5% (machine shared with another benchmark, never fully idle).
