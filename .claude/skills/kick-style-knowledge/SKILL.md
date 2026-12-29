---
name: kick-style-knowledge
description: Hard-dance kick anatomy and per-style construction (BRIEF section 4) plus analysis findings. Use when designing presets, choosing DSP blocks per style, or interpreting analysis results.
---
# Kick style knowledge

**Read `docs/KICK_KNOWLEDGE.md` first:** how the accepted Zaag and Uptempo kicks are built, what Joan heard, what failed, and how to start a new style. Where it differs from the tables below, it wins: it was judged by ear. Add what you learn there, in the same PR (its section "Keep taking notes").

Source of truth: `docs/BRIEF.md` section 4 (style tables with confidence H/M/L). Measured findings are added below after MILESTONE 2 (`docs/02_analysis_report.md`, `data/targets/<style>.json`).

## Universal anatomy
- Layers: Tok (+ optional Tick), Punch (909-style), Tail, Rumble, Bus.
- Tok 5 to 15 ms, around 100 to 200 Hz, clean, low cut.
- Punch: sine or saw with a fast pitch envelope (0.5 ms attack, about 290 ms to coarse pitch). Longer decay sounds laser-like, shorter sounds tonal. Raw punches: low cut about 60 Hz, boost 350 to 700 Hz.
- Tail pitch: starts C4 to C5, falls to F1 to C2 within 100 to 200 ms, holds on the track key. The tail is the bassline.
- Pre-distortion EQ: low cut 30 to 50 Hz, resonant boost +8 to +15 dB between 400 Hz and 1 kHz; re-add bass after distortion.
- Reprocess passes (EQ, distortion) 3 to 5 times until tonal. Reverb often before distortion. Below about 200 Hz mono.
- No randomness: phase reset on every note-on.

## Block choice by style (initial; refined in D-035)
| Style | Key blocks |
|---|---|
| Euphoric | sine punch, EQ, reprocess, repitch tail |
| Raw | triangle/sine tail, 400 to 500 Hz boost, growl band-pass lane (300 to 900 Hz), diode clip, static flanger, upward multiband |
| Gated | distorted punch, 100% wet reverb with gain lane, formant-lowered second reverb, hard clip |
| Industrial | phaser hollowing, 300 Hz cut, two distortions, wavefolder, late rumble |
| Kloenk | static saw punch, diode, bass flanger, ring mod, gated reverb tail |
| Zaag | saw or looped own-render slice, hard distortion, 15 to 20 bells, bell lane for the punch |
| Color | allpass hollowing, resonator bank in a scale, vocoder, formant shift |
| Tonal | phaser, half-sine shaper, resonator bank on the note |
| Klaplong | punch retrigger at 1/16 or 1/8 with level and pitch offset |
| Uptempo, bounce, zaag, piep | multi-osc levels via lanes, square distortion, soft clip, EQ gain LFO lane |
| Krach | sub-knock lane (bell cut 6 to 24 dB, 5 to 40 ms), long saw tail |
| Frenchcore | mid EQ, distortion, resonant sub, cut 300 Hz, soft clips |
| Downtempo | uptempo chain; tail length in beats, not ms |

## Measured findings
From MILESTONE 2 (`docs/02_analysis_report.md`, per-style numbers in `data/targets/<style>.json`, 6691 full kicks after the D-161 regrouping (corpus-wide percentages below are from the first run, 7543 full kicks), weighted medians). Blocks per style: D-035.
- Tail: 71 percent of tails between F1 and C2 (median G1, 49 Hz); 84 percent on the key token's root or fifth (median 11 cents off). Uptempo tails are also F1 to C2, not D2 to A#2.
- Tail start: in layered hardstyle and rawstyle kicks the tail is on its note at the first trackable frame (about 110 ms); the high start is a separate punch layer. A tracked sweep exists in 20 percent of full kicks (laser 71, gabber 64, hard techno 55, hardcore and gated 53, euphoric 13, raw 17, zaag 2 percent). Where tracked it settles within 1 semitone in 130 to 170 ms (laser 421 ms), starts D3 to A4 (laser F5), curvature 1.3 to 3 (laser 1.0), time constant 50 to 140 ms.
- Tok: median 18 ms (only 45 percent at 15 ms or less).
- Length and gate: 375 to 455 ms for most hardstyle, raw and hardcore styles; uptempo 600 ms, mainstream 1.4 s one-shots, microwave 1.15 s, kloenk 1.5 s, color 145 ms. Hard cut 56 percent overall (zaag 85, frenchcore 77), kloenk and color almost never.
- Stereo below 120 Hz: mono (side/mid -25 to -71 dB) except uptempo bounce (-5 dB), microwave (-3 dB) and zaag (-17 dB). Kloenk, color and gated punches are wide above 250 to 500 Hz (side about equal to mid).
- Clipping (true peak minus momentary loudness): 0.7 to 1.4 dB in uptempo bounce, microwave and piep; 9 to 13 dB in laser, tonal, hardstyle and color.
- Harmonics: gabber has the strongest odd dominance (+6.5 dB, near square), raw +4.4 dB, color even-heavy (-4.3 dB); frenchcore (43) and zaag (20) have the most harmonics within 30 dB; industrial is the noisiest (harmonic-to-inharmonic 9.8 dB), early hardstyle the cleanest (22.3 dB).
- Resonances: raw punch bells about 370 Hz with residual resonance about 650 Hz (inside the 300 to 900 Hz growl band); piep about 1 kHz; color about 1.5 kHz. No style shows a comb separate from its harmonic series (barrel stays a hypothesis). Microwave has no 2 to 3 kHz bell.
- Modulation: tonal and early hardstyle have the steadiest tails (tonal AM 0.5 dB, FM 15 cents); uptempo bounce has 5.2 dB AM at 6.8 Hz (1/8 note at about 205 BPM); microwave the slowest AM (4.8 Hz) with 75 cents FM; industrial the widest FM (131 cents).
- Retriggers: secondary onsets cluster at 0.5 beat (61 of 131 with a BPM token), then 0.25 beat: start klaplong at 1/8. Hardpsy (83 percent), reverse bass (65 percent) and jumpstyle (67 percent) have second hits.
- Tail length versus tempo: about 1.1 to 1.3 beats from 150 to 260 BPM, so keep tail length in beats.
- Mix-extracted (synchronous averages from private song drops, D-037; half weight, `"verified_by_data": "partial"`; no level, stereo, transient, length or retrigger values): klaplong sweeps its punch (about 14 st, tau 56 ms, settle 81 ms) and shows a second hit at 0.5 beat; barrel (one track) holds a flat, rough F#1 tail with fast 13 to 15 Hz FM; krach's tail pitch becomes trackable late (125 to 245 ms), consistent with the sub-knock; downtempo tracks run at 80 and 100 BPM with about 0.8 beat of hold; hardtek (hardtekk uses it) is a flat F#1 tail at about 190 BPM holding the beat.
- Derived (D-039, not measured): speedcore and terrorcore from hardcore with time features scaled to tempo; industrial hardcore from hardcore plus industrial textures.
- Mainstream (210 library kicks from one folder, private override, D-039 update): intense and steady, not swept: tail F#1 on its note from the first tracked frame (drop in 11 percent), crest 2.5 dB, 45 harmonics within 30 dB and a flat harmonic profile, harmonic comb 16, AM 1.0 dB, FM 19 cents, mono low end, long hard-cut one-shots. Its BPM tokens say 190 to 240, not the brief's 165 to 180 (kept as measured, flagged). Without that folder uptempo is 600 ms long with more tail movement (AM 3.6 dB, FM 104 cents).
- Brief-only: crossbreed, screech (ignored by request); helicopter has one file. Presets without library data stay `"verified": false`.
