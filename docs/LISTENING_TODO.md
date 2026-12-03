# Listening TODO

Things only a listener can settle, most important first. Each entry says what to render, what to
compare and what would count as a problem. Renders go to `renders/` (git-ignored); never commit audio.

## Distorted reverb tail at 44.1 kHz (D-086)
- **Claim to check:** band-limiting the distorted reverb's loop input below 48 kHz (everything above about 18 kHz removed before the loop) is inaudible under a hard-dance kick.
- **Render:** the same preset with a distorted reverb tail (drive 8 and 31.6, decay 1 s and 5 s) at 44.1 kHz and at 48 kHz, kick and tail together and tail alone, reference quality.
- **Compare:** 44.1 kHz against 48 kHz, level matched. Listen for a duller or darker tail, missing air or fizz in the decay, and for any change in the kick itself (it should be identical: the dry path is not filtered).
- **Problem if:** the 44.1 kHz tail is reliably told apart in a blind A/B on the kick in context. Then revisit P3-DSP-026C (half-bands with a 20 kHz passband) instead of the loop-input band limit.
