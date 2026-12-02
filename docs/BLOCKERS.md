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

## NOTE P3-DSP-010 (acceptance scope: resonator peaks within 1 cent)
- Each resonator peaks at its tuned frequency within 1 cent at every setting (tested 44.1 to 192 kHz, F1 to E7). When the whole bank sounds at once, the skirts of neighbouring resonators pull the composite spectral peaks, and the pull grows as resonators get closer together or ring shorter. Measured in the tests: within 0.38 cents for 32 harmonics of A2 (T60 1 s), 16 of F1 (2 s) and 24 of C3 (1 s at 96 kHz). A model of the same bank gives 1.6 cents for 32 harmonics of F1 at T60 1 s, and 4 to 5 cents, or peaks merging, for scale tunings a semitone or tone apart at T60 of 1 s or less. That is physics, not tuning error, so no flag hides anything.
- **Tests:** `tests/unit/test_resonator_bank.cpp`, "a single resonator peaks ..." (every setting) and "impulse response peaks ..." (whole bank, the settings above).
- **Suggested wording:** "Each resonator's impulse-response peak at its tuned frequency within 1 cent; the whole harmonic bank within 1 cent for T60 >= 1 s at A2". Pre-compensating the tuning for the composite peaks is possible (an iterative solve when parameters change) if the evaluator wants it.
