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

## BLOCKED P3-DSP-004 (bitcrusher below 8 bits)
- **What fails:** the bitcrusher pre-quantiser misses the aliasing gate below 8 bits. Worst dBFS at 0 dBFS (drive 1): 7 bits reference -80.6 (passes narrowly), 6 bits reference -74.5 (live -61.2 passes), 4 bits reference -61.2 and live -47.5. From 8 bits up every gate passes (8 bits: reference -89.6 / -87.3, live -75.7, live HQ -71.4; 12 bits: -118.0 / -87.3, -105.5, -71.4). Every other P3 shaper passes at its full parameter range (wavefolder after D-042).
- **What was tried (Opus 5.5, high effort):** exact closed-form F and F2 of the staircase (ADAA1 and ADAA2 are exact, tested); reference FIR 8x + ADAA2; offline FIR 16x + ADAA2 (4 bits -85.0, 6 bits -78.9, 7 bits -83.6: not monotone and still short at 6 bits). The limit is the quantiser itself: a coarse staircase is dense high-order distortion by design.
- **Flag that hides it:** the gate test (`tests/unit/test_aliasing_p3.cpp`) covers 8 and 12 bits; `shape::Bitcrusher::setBits` still accepts 1 to 24 bits. The engine or parameter registry should limit the bit-depth parameter to 8 to 24 until this is resolved, or mark lower values as a lo-fi mode outside the gate.
- **What would unblock it:** a product decision: either restrict the parameter to 8 bits and up, or accept aliasing below 8 bits as part of the lo-fi effect (the reference render at 16x reaches about -79 to -85 dBFS there). A higher-order ADAA (third order) for the reference renderer is a possible technical route, not tried.
- **Orchestrator decision (D-020):** the registry has no bit-depth parameter; the generic Character parameter (0 to 1) maps to 8 to 16 bits (`shape::Bitcrusher::bitsForCharacter`). The parameter range therefore excludes depths below 8 bits, and every reachable depth passes the gate (Character 0, 0.3 and 1 are in the gate test). `setBits` still accepts 1 to 24 bits for internal and offline use; a lo-fi mode below 8 bits would reopen this entry.

## NOTE P3-DSP-005 (drawn curves with sharp corners at live 4x)
- A drawn curve with slope breaks of about 2.6 mid-range reads -53.5 dBFS at live 4x for a 16 kHz fundamental (same ADAA1-at-4x limit as BLOCKERS P1-DSP-019). Decided in D-044: groups with drawn curves run in LiveHq, where it passes (-67.5 / -68.9 dBFS); `CurveTable::maxSlopeBreak()` lets the live policy keep smooth curves at 4x (a smooth drawn soft clip passes the full 4x gate at -67.5 dBFS). Depends on the live renderer policy feature P3-ENG-AA01.
