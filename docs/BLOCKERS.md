# Blockers

Format: `BLOCKED <feature id>`: what failed, what was tried (models, efforts), flag that hides it, what would unblock it.

## BLOCKED P1-DSP-019 (live 4x at high drive)
- **What fails:** the live default (IIR 4x + ADAA1) cannot keep sweep aliasing below -60 dBFS when a shaper is driven hard. At +12 dB drive the worst tones read hard clip -55.5, cubic -47.9 and tanh -59.9 dBFS (sine fold passes at -61.1); only fundamentals of 10 kHz and up fail (2, 3 and 1 of 27 tones). The literal 0 dBFS gate (unity drive) passes for every shaper (worst -74.8 dBFS, cubic) and is in CI.
- **What was tried (Opus 5.5, high effort):** stronger 4x filters (6 + 4 coefficients, 96 / 132 dB): no change, so the limit is ADAA1 aliasing at 192 kHz, not filtering. 8x IIR + ADAA1 with an 80 dB first stage reaches -71.4 dBFS worst (tested, `RenderQuality::LiveHq`, 4.18 samples latency). 16x gets to -75.8 at +20 dB drive. ADAA2 is reference-only by rule (BRIEF 6.2). Python simulation and C++ agree within 0.1 dB.
- **Flag that hides it:** `RenderQuality::LiveHq` (IIR 8x + ADAA1) passes at +12 dB drive and is available to the live renderer.
- **What would unblock it:** a P3 live-renderer policy decision: either select `LiveHq` for shaper groups driven above about +3 dB (costs about 1.9x the 4x CPU: 22.7 vs 12.2 us per 128-sample block for one tanh stage, and 4.18 vs 2.99 samples latency), or accept the shortfall for fundamentals of 10 kHz and up (kick fundamentals are below 200 Hz). The cache-miss-only role of the live renderer (BRIEF 9b) makes the first option affordable.

- **Orchestrator decision (D-018):** take the first option. Tracked as feature P3-ENG-AA01; this blocker closes when that feature passes.

## NOTE P3-DSP-026B (chained nonlinear stages: the unprotected 20 to 24 kHz band at 48 kHz)
- **What happens:** every half-band stage protects 0 to 20 kHz only (D-015), so the 20 to 24 kHz band is unprotected in both directions. On the way down, the stage-1 decimator folds 24 to 28 kHz into it: -26 to -35 dBFS at +12 dB drive in every mode, reference included. On the way up, a following group's interpolator images it above 24 kHz, and that group's nonlinearity mixes it into the audio band. One shaper alone passes its gate because the sweep analyses up to 20 kHz only (D-017); no contract lists the chained case.
- **Measured (PR #3 DSP review):** aliased energy up to 20 kHz, hard clip at +12 dB then hard clip at +6 dB; one shaper / both in one group / two groups in series. Reference -87.3 / -57.0 / -26.7 dBFS (limit -80). Live HQ -71.4 / -46.1 / -18.9; Live 4x -55.5 / -31.1 / -21.5 (limit -60). Kick-body tones (55 and 150 Hz at +24 dB) stay below -78 dBFS even through two groups. The exposure is bright material: tok, click, noise, reprocess, and a master clipper after a layer group.
- **Proposed tracking feature:** P3-DSP-026B (added to `feature_list.json`, `passes: false`, depends on P3-DSP-026): the aliasing sweep through a multi-stage group and through two groups in series, in every render quality, below -80 dBFS reference and -60 dBFS live.
- **Redesign options (later, none decided):** one final decimation per voice chain (groups hand over at the high rate); a stage-1 stopband that starts at Nyquist (24 kHz) for groups that feed another nonlinear group; a band-limiter between stages.

## NOTE P3-DSP-026C (44.1 kHz: the unprotected band moves into the sweep)
- **What happens:** the half-band designs are normalised (D-015), so at 44.1 kHz the passband ends at 18.4 kHz and the unprotected band is 18.4 to 22.05 kHz, inside the 1 to 20 kHz sweep. The CI gate runs at 48 kHz only.
- **Measured (PR #3 DSP review):** reference at +12 dB hard clip: 3.5 kHz tone -74.7 dBFS, 20 kHz tone -36.0; reference cubic at unity -41.8 (limit -80). Live 4x at unity: cubic -36.6, tanh -44.7 (limit -60). FIR round trip -0.45 dB at 20 kHz.
- **Tracking feature:** P3-DSP-026C (in `feature_list.json`, `passes: false`): the aliasing sweep gate and passband flatness to 20 kHz at 44.1 kHz in every render quality. Options: designs with a 20 kHz passband at every rate (steeper stage 1 at 44.1 kHz, more latency), or a logged decision on a rate-dependent analysis band.

## NOTE P3-DSP-026D (+24 dB drive misses the 1 to 20 kHz gate)
- **Measured (PR #3 DSP review), 1 to 20 kHz sweep at +24 dB drive:** Live HQ hard clip -53.7, tanh -57.1, cubic -52.1, sine fold -55.5 dBFS (limit -60); reference hard clip -76.7, tanh -79.3, cubic -75.8 (limit -80).
- **Why it matters:** D-018 justifies LiveHq with "hard-dance kicks are driven far above +12 dB", but LiveHq only meets the gate up to +12 dB, so that reason does not hold at +24 dB. PR #7 (D-019, not merged here) switches to 16x only above drive 16 (+24.08 dB), so +24 dB itself (drive 15.85) still runs at 8x; that branch logs the same shortfall for the P3 shapers and adds a kick-band gate (20 Hz to 5 kHz) that passes at every drive.
- **Tracking feature:** P3-DSP-026D (in `feature_list.json`, `passes: false`, depends on P3-ENG-AA01): the 1 to 20 kHz sweep at +24 dB drive for every shaper in the reference and live renderers, or a logged decision that limits the 20 kHz gate to +12 dB and relies on the kick-band gate above it.

## NOTE P1-DSP-016 (acceptance wording)
- **Resolved by D-025 (Joan approved): the clause is judged by P1-DSP-016B.** The criterion "energy before peak below -80 dB" cannot be met by any causal filter band-limited to 20 kHz at 48 kHz: the main lobe itself spans about 3 samples, so its rising edge already holds about 5 to 34% of the energy (2x to 4x). The implemented test checks what pre-ringing means: before the peak the round-trip impulse response is non-negative and rises monotonically (no oscillation), and all zeros are on the unit circle (minimum phase). The evaluator or planner should reword the criterion, for example "no sign change before the main peak".
