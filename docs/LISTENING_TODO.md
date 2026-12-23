# Listening TODO

Things only a listener can judge, most urgent first. Renders go to `renders/` (git-ignored); never commit audio.

## Milestone presets (D-412)
Six hand-written presets in `plugin/presets/`, all `"verified": false`. Each one needs a yes or no: does it sound like its style? If yes, set `"verified": true` in its metadata (or ask for it); if no, write what is wrong (punch, tail tone, length, loudness). Measured descriptors against the style targets are in the PR that added them. Common to all: none has even harmonics yet (the live DC rule of the bus clipper, BLOCKERS P4-ENG-001), and each layer has one distortion stage only, so the first 100 ms are less bright than the library median. The bus clipper is held at or below +24 dB of argument, so Zaag, Frenchcore and Euphoric are 0.7 to 1.7 LU quieter than with the harder bus clip they had first; say if one of them now sounds too soft. Re-listen after P4-ENG-001 merges: its high-pass changes every clipped waveform. Commands from the repo root after `.\scripts\build.ps1`:

1. **Euphoric** (`euphoric_01.json`, 150 BPM). Listen for a clean, warm front and a tonal tail that follows the note.
   `build\render_cli\render_cli.exe --preset plugin\presets\euphoric_01.json --note F#1 --bpm 150 --quality reference --out renders\euphoric_01_F#1.wav`
2. **Raw** (`raw_01.json`, 160 BPM). Listen for a heavier, darker tail after a long pitch drop; turn the Growl macro (300 to 900 Hz bell) in the plugin.
   `build\render_cli\render_cli.exe --preset plugin\presets\raw_01.json --note F#1 --bpm 160 --quality reference --out renders\raw_01_F#1.wav`
3. **Zaag** (`zaag_01.json`, 160 BPM). Listen for a saturated, "cutting metal" tail with little sub and a hard cut at one beat. The tail source is a square (a hard-clipped saw is close to one); judge whether it lacks the saw's edge.
   `build\render_cli\render_cli.exe --preset plugin\presets\zaag_01.json --note F#1 --bpm 160 --quality reference --out renders\zaag_01_F#1.wav`
4. **Gabber** (`gabber_01.json`, 175 BPM). Listen for one long 909-style kick overdriven towards a square, mono and bouncy.
   `build\render_cli\render_cli.exe --preset plugin\presets\gabber_01.json --note F#1 --bpm 175 --quality reference --out renders\gabber_01_F#1.wav`
5. **Frenchcore** (`frenchcore_01.json`, 200 BPM). Listen for half punch, half buzzing bass; the tail is held 1.25 beats, so it gets shorter at higher tempo (try `--bpm 190` and `--bpm 210`).
   `build\render_cli\render_cli.exe --preset plugin\presets\frenchcore_01.json --note F#1 --bpm 200 --quality reference --out renders\frenchcore_01_F#1.wav`
6. **Uptempo** (`uptempo_01.json`, 200 BPM). Played on D2 to A#2, the tail sounds an octave lower (F#2 gives an F#1 tail). Listen for a minimal, rough kick with a sine sub under the distorted tail.
   `build\render_cli\render_cli.exe --preset plugin\presets\uptempo_01.json --note F#2 --bpm 200 --quality reference --out renders\uptempo_01_F#2.wav`

## Eco quality (IIR 2x + ADAA1), D-151
Eco is outside the -60 dBFS live aliasing gate and stays out of every default; only an explicit user choice selects it. Its aliasing is measurable (worst tone of the 1 to 20 kHz sweep at 0 dBFS):
- drive 4 (+12 dB), every base shaper: HardClip -30.4, Tanh -32.6, Cubic -28.4, SineFold -25.8, Overdrive -27.2 dBFS;
- Overdrive at unity drive: -35.6 dBFS (Tanh at unity -61.2).

Listen for:
1. Eco at drive 4 against Live (IIR 4x, or LiveHq where the policy picks it) on the same preset: inharmonic whistle or grit in the tail and top end, most on high notes.
2. Overdrive at unity in eco against Live: the same, on a plain kick and on a high-pitched one.

Question to answer: is eco usable as a CPU-saving mode for hard dance kicks, or should it be hidden, renamed, or limited (for example capped drive)? Record the answer in `docs/DECISIONS.md` under D-151.

How: render_cli takes only `--quality reference|live` today; this item becomes listenable when the eco mode is wired into render_cli or the plugin (P3-ENG-AA01). Until then it stays open.

## Distorted reverb tail at 44.1 kHz (D-086)
- **Claim to check:** band-limiting the distorted reverb's loop input below 48 kHz (everything above about 18 kHz removed before the loop) is inaudible under a hard-dance kick.
- **Render:** the same preset with a distorted reverb tail (drive 8 and 31.6, decay 1 s and 5 s) at 44.1 kHz and at 48 kHz, kick and tail together and tail alone, reference quality.
- **Compare:** 44.1 kHz against 48 kHz, level matched. Listen for a duller or darker tail, missing air or fizz in the decay, and for any change in the kick itself (it should be identical: the dry path is not filtered).
- **Problem if:** the 44.1 kHz tail is reliably told apart in a blind A/B on the kick in context. Then revisit P3-DSP-026C (half-bands with a 20 kHz passband) instead of the loop-input band limit.

## Retrigger onset (PR #5, D-235)
Every overlapping retrigger fades the new kick in over the declick time (`voice.declickMs`, 2 to 5 ms, default 3 ms), so its attack is lower in the first millisecond: with the default kick the first 0.5 ms peak is 0.114 instead of 0.591 and the first 1 ms 0.228 instead of 0.842 when the old kick is still at 0.057, about 11 to 14 dB. This follows the BRIEF ("retrigger restarts the kick with a 2 to 5 ms declick crossfade"), and removes the click of a hard cut. The alternative is to fade only the old kick out and start the new one at full level from its first sample (a small step at the retrigger when the old kick is loud).

Listen for: a fast hardstyle pattern (two kicks closer than the tail of the first, around 150 to 180 BPM with an offbeat bass) with the default declick time and with 2 ms: does the second kick lose punch compared with the first? Is the click of a hard cut worse than the lost attack? Question to answer: keep the symmetric crossfade, or fade only the old kick out? Record the answer in `docs/DECISIONS.md` under D-235.

## Reference clipped-edge peak above the ceiling at high drive (D-356)
- **Claim to check:** the band-limit after the bus clipper in Reference (D-356) rings on clipped edges, so the voice peak before the true-peak limiter rises above the clip ceiling (held saw 55 Hz at +6 dB, ceiling 0 dB: 1.26 on `KM_DSP_VERSION` 5 to 1.32 at +12 dB drive; an extreme patch at +48 dB 1.68 to 2.33, while Live falls from 2.39 to 1.83). The limiter then takes more gain off (about 1 to 2.2 dB on the heavy benchmark preset), so Reference and Live of one preset can differ in level and in how hard the attack sounds.
- **Render:** `build\render_cli\render_cli.exe --preset tests\fixtures\presets\heavy_drive_chain.json --note F#1 --bpm 150 --quality reference --out renders\d356_heavy_ref_F#1.wav` and the same with `--quality live --out renders\d356_heavy_live_F#1.wav`; then both again with `--note C3` (`renders\d356_heavy_ref_C3.wav`, `renders\d356_heavy_live_C3.wav`).
- **Compare:** Reference against Live, level matched by ear. Listen for a softer or more limited attack in Reference, pumping in the first 50 ms, and any edge or fizz around 17 to 20 kHz on the clipped plateau.
- **Problem if:** Reference sounds reliably more squashed or duller in the attack than Live on the same preset. Then move the post-clipper stage to a linear-phase or lower-Q design, or count its overshoot in the ceiling (D-356).

## 44.1 kHz passband edge at 16.5 kHz (D-310)
- **Claim to check:** the bus band-limit (flat to 0.375 fs, 100 dB down from 0.4167 fs) is inaudible at 44.1 kHz, where its passband ends at 16.5 kHz and it is 100 dB down from 18.4 kHz, on kicks with noise and bright clipped tops.
- **Render:** `build\render_cli\render_cli.exe --preset tests\fixtures\presets\layer_noise_seeded.json --note F#1 --bpm 150 --sr 44100 --quality reference --out renders\d310_noise_44k.wav` and `... --sr 48000 ... --out renders\d310_noise_48k.wav`; the same pair with `--preset tests\fixtures\presets\heavy_drive_chain.json` (`renders\d310_heavy_44k.wav`, `renders\d310_heavy_48k.wav`).
- **Compare:** 44.1 kHz against 48 kHz, level matched, blind A/B. Listen for less air or sizzle on the noise burst and the clipped top.
- **Problem if:** the 44.1 kHz render is reliably told apart. Then consider a rate-dependent design (passband to 0.4 fs at 44.1 kHz) together with P3-DSP-026C.

## Formant shift on a color punch and on a gated reverb (D-504, D-508)
- **Claim to check:** the shift is audible and useful on the two styles that need it, and live playback is close enough to the reference render.
- **Render:** possible only once the formant blocks are wired into the layer graph. Then a color punch with the shift after the distortion at -7, -3, +3 and +7 semitones, and a gated reverb with the shift at -5, each in Live and Reference.
- **Compare:** each against shift 0, then Live against Reference, level matched. The first 16 ms of a live hit are never shifted. On steady vowels in Live, listen for a roughness 125 Hz beside the harmonics.
- **Problem if:** the punch sounds unshifted, or Live and Reference are told apart as different sounds. See the wiring note in `docs/BLOCKERS.md`.
