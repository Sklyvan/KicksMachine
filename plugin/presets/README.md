# Style presets

Parameter JSON files, one per style preset (BRIEF 4 and 7). Presets hold synth parameters only,
never audio (BRIEF 0, rule 1). Every file here joins the engine test corpus automatically
(`tests/PresetCorpus.h`): clean load, no graph issue, determinism, block-size independence and the
render invariants, including the live-voice DC rule.

## Milestone presets (D-412)

Hand-written from the BRIEF 4 constructions and the version 9 style targets in `data/targets/`,
in canonical form (every parameter, stable ID order). All carry `"verified": false` until Joan's
listening check (`docs/LISTENING_TODO.md`). The P6-PRE features stay open: each also needs fitted
variations and a render-against-target test.

| File | Style | Play at | Construction |
|---|---|---|---|
| `euphoric_01.json` | Euphoric, 150 BPM | F1 to C2 | sine tail carrying the pitch drop, gentle boost near 420 Hz into one tanh saturator, repitched per note; sine punch through overdrive and a tick; body bell and low cut after the saturator; bus clip |
| `raw_01.json` | Raw, 160 BPM | F1 to C2 | triangle tail, boost near 450 Hz into overdrive, low-passed; sine punch on the same long drop through a hard clipper and a static flanger used as a filter; Growl moves the boost bell 300 to 900 Hz |
| `zaag_01.json` | Zaag, 160 BPM | F1 to C2 | square tail into a hard clipper, eleven static bells and a high shelf after it, little sub; short sine punch as its own layer; hard cut at one beat |
| `gabber_01.json` | Gabber, 175 BPM | F1 to C2 | one long 909-style sine with a pitch drop, driven through overdrive towards a square and low-passed |
| `frenchcore_01.json` | Frenchcore, 200 BPM | F1 to C2 | sine punch through a tanh saturator; square tail held 1.25 beats (tempo-relative), high shelf and low cut into a hard clipper, then a mid bell, static resonant sub bell and a cut near 300 Hz; bus clip last |
| `uptempo_01.json` | Uptempo, 200 BPM | D2 to A#2 (tail sounds an octave lower) | sine sub, sine punch and triangle tail layers; maximum bass boost at the kick frequency into a hard clipper; mid bell after it; bus clip last |

Authoring rules (plan section 4, D-412, D-414, D-415): no automation lanes; no pass-through or
unwired block (vocoder, formant, multiband, transient, gated or distorted reverb, shaper bias and
shape, drawn curves, phaser spread, reverb size and mod, notch and band-pass bells); at most one
distorting shaper group per layer plus the bus clipper; every nonlinear argument at most 16
(+24 dB): each shaper group's by the graph's level walk (no `kWarnLiveQualityReduced`), and the bus
clipper's as its measured input peak (a live render with the clipper off, over the play range)
times `busClip.drive`. Both hold at the saved state and with each macro alone at either end of its
travel, so a level or boost macro stops where the next stage reaches 16. At most 32 disperser
stages; `out.normalise` off. Each macro's saved knob value maps its targets onto the saved
parameter values (to float rounding): applying the macros at load changes nothing.

Until P4-ENG-001 fixes the live DC after the bus clipper, a preset that drives the bus clipper
keeps its layers free of even harmonics (sine, square, triangle, symmetric shapers, a flanger with
negative feedback), so the strict live DC case holds with margin. Re-read these presets after that
fix merges: its high-pass changes every clipped waveform.
