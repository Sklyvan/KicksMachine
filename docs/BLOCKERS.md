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

## BLOCKED P3-DSP-021/022 (live repitch worst case at 48 kHz, p99)
- **What fails:** `BM_KickVoiceWorstCase` at 48 kHz live (5 tonal layers repitched +24 st, 8 punch retriggers, 150 BPM) has p99 per-block thread time 5.05 to 6.2% of the block period against the BRIEF 9b 5% live budget (D-083). p50 is 2.2 to 3.3%; the p99 blocks are the crossfade after a note-on (two cores) and the note-on block itself. 192 kHz passes its 50% dropout gate (p99 18 to 23%).
- **What was tried (Opus 5.5):** polyphase Repitcher (5x to 8x faster); live upward varispeed limited to +12 st (halved the worst case, from p99 10 to 12%).
- **Flag that hides it:** none; ordinary presets are far below it (default kick 13.6 us per 64-sample block at 48 kHz, 1.0%).
- **What would unblock it:** a cheaper crossfade when both cores carry many instances, or an orchestrator decision that the 5% live budget applies to representative presets with this worst case gated on dropout headroom only.
