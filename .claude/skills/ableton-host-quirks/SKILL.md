---
name: ableton-host-quirks
description: Ableton Live specifics for VST3 instruments (offline flag, latency, parameter count, rescans, freeze). Use when working on the plugin wrapper, cache, state or the manual Ableton checklist.
---
# Ableton Live host quirks

- **No reliable offline flag.** Live's VST3 hosting reportedly reports realtime while rendering to disk, and `prepareToPlay` cannot see the flag. Correctness must never depend on `isNonRealtime()`: read it every block; when true, skip the render queue and render reference quality synchronously (done: `playOffline()`, P4-CCH-009), otherwise the cache and live renderer must still produce correct audio.
- **Constant latency.** Report the IIR oversampling latency once via `setLatencySamples` and keep it constant across quality modes (pad lower modes). Changing latency at runtime causes Live to recompute delay compensation and can glitch.
- **Parameter count.** Keep automatable parameters at 256 or fewer, stable IDs never renumbered; Live shows the first parameters in the device's Configure list.
- **Rescan.** Live only sees a new build after Preferences, Plug-Ins, Rescan. The system folder `C:\Program Files\Common Files\VST3` needs admin (scripts/install_vst3.ps1).
- **Freeze and flatten** render offline; test that frozen audio equals realtime playback.
- **Buffer sizes** change between playback and export; sound must be buffer-size independent (32-sample sub-blocks).
- **Editor-less instances** exist during freeze and export; never require the editor to have been opened.
- **No CLAP** in Live; VST3 only (plus AU on macOS later).
- Manual checklist: `docs/03_ableton_checklist.md` (Live 12 and the Live 13 beta).
