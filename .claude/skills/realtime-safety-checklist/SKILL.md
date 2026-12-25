---
name: realtime-safety-checklist
description: Checklist for code that runs on the audio thread (processBlock, renderers on cache miss, DSP blocks). Use before committing or reviewing any audio-thread change.
---
# Real-time safety checklist

On the audio thread there must be none of these:
- [ ] heap allocation (`new`, `std::vector` growth, `std::string`, `std::function` captures, `juce::String` building)
- [ ] locks, `std::mutex`, condition variables, `std::atomic` wait, blocking queue operations
- [ ] I/O, logging, `printf`, `DBG`, file or network access, syscalls
- [ ] exceptions thrown or `dynamic_cast` in hot loops
- [ ] per-sample virtual dispatch or `std::function`
- [ ] repaint or message-thread calls (use an atomic dirty flag that the UI polls via VBlank)

Required:
- [ ] `ScopedNoDenormals` at the top of every process call and on render threads
- [ ] DSP reads parameters once per block through cached `std::atomic<float>*`
- [ ] events split at sample offsets; fixed 32-sample internal sub-blocks
- [ ] buffers freed through the deferred-free queue, never on the audio thread
- [ ] cache hit only on an exact key; never play a stale render
- [ ] behaviour identical whether `isNonRealtime()` is true or false (except quality and synchronicity)
- [ ] the one exception to the list above: `playOffline()`, reached only from `processBlock` behind `isNonRealtime()`, may allocate, lock and render (P4-CCH-009, D-596); nothing else may use it, and `processBlock` itself does nothing but choose
- [ ] functions on the audio path annotated `KM_REALTIME` (maps to `[[clang::nonblocking]]` under RTSan)

Enforcement: RTSan job in `linux-quality.yml`, `KM_ALLOC_GUARD` debug builds, and `dsp-architect-reviewer`.

Known AI-plugin failure modes to check explicitly (BRIEF 13.7): allocation or locking in processBlock, denormal spikes on decaying tails, aliasing from un-oversampled shapers or ADAA inside feedback, zipper noise, data races between UI, render and audio threads, repaint storms, state not surviving reload, realtime vs offline differences, stale cache playback, buffer-size dependent sound, oscillator phase randomness.
