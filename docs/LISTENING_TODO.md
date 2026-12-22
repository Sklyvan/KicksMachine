# Listening TODO

Things only a listener can judge, most urgent first. Renders go to `renders/` (git-ignored); never commit audio.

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

Skip proof for D-390, not to be merged.
