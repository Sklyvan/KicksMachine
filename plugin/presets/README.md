# Style presets

Parameter JSON files, one per style preset (BRIEF 4 and 7). Presets hold synth parameters only,
never audio (BRIEF 0, rule 1). Every file here joins the engine test corpus automatically
(`tests/PresetCorpus.h`, which adds the retired presets of `tests/fixtures/retired/`): clean load, no graph issue, determinism, block-size independence and the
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
| `zaag_02.json` | Zaag, 150 BPM | F1 to C2 | keyed saw tail through two hard clippers in a row, a second saw an octave up through a third, sine sub, square punch through its own clipper; three level lanes shape the crunch and the punch |
| `zaag_03.json` | Zaag, 150 BPM | F1 to C2 | the same construction; the crunch starts with the kick and dips later, the punch layer is about 44 dB under the kick until the Punch knob is turned up |
| `gabber_01.json` | Gabber, 175 BPM | F1 to C2 | one long 909-style sine with a pitch drop, driven through overdrive towards a square and low-passed |
| `frenchcore_01.json` | Frenchcore, 200 BPM | F1 to C2 | sine punch through a tanh saturator; square tail held 1.25 beats (tempo-relative), high shelf and low cut into a hard clipper, then a mid bell, static resonant sub bell and a cut near 300 Hz; bus clip last |
| `uptempo_01.json` | Uptempo, 200 BPM | D2 to A#2 (tail sounds an octave lower) | sine sub, sine punch and triangle tail layers; maximum bass boost at the kick frequency into a hard clipper; mid bell after it; bus clip last |
| `uptempo_02.json` to `uptempo_06.json` | Uptempo, 200 BPM | F1 (accepted there), ranges below | the construction of Zaag 02 and 03 around the accepted kicks: keyed saw through two hard clippers in a row, a second saw an octave up, sine sub, square punch; three level lanes; `uptempo_05` is mono, the others have width |
| `uptempo_07.json`, `uptempo_08.json` | Uptempo, 160 BPM | E1 (accepted there), ranges below | the same construction with more level into the bus clipper |
| `uptempo_09.json` to `uptempo_11.json` | Uptempo, 180 BPM | F#1 (accepted there), ranges below | the same construction, one beat long, all three with width |

17 kicks, 18 entries in the list with Init. `zaag_01` was taken off the list on 29 December 2026 (D-697): it is
older than the references and does not sound like a zaag kick. Its file is in `tests/fixtures/retired/`, where
every check still runs on it, and projects saved with it open and sound as before. Its figures stay in the
tables below, because others are compared with them.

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

## Exception: `zaag_02.json` and `zaag_03.json` (D-590)

These two files break five of the rules above. The exception is for these two files, not a new general
allowance: a third preset needs its own figures and its own decision. Joan approved the sound on F1, G#1
and B1. Higher notes lose the deep bass, because the fundamental leaves the sub range: Joan found A2 of
`zaag_02` weird and without bass. All figures are from Linux
x86_64, clang 18 Release, a shared cloud VM, notes C1 to B2 (24 to 47).

| Rule | What they do | What it costs |
|---|---|---|
| no automation lanes | three level lanes: the outputs of the last tail clipper, of the second crunch and of the punch | about 7 us a block. Live against reference is no worse than at the constant levels the lanes pass through, and live DC at 48 kHz is higher without them on 19 and 23 of the 24 notes |
| layers free of even harmonics into the bus clipper | saw tail, saw second crunch, and a flanger with positive feedback, into the bus clipper at 18.5 and 18.3 dB | live DC, below. With the bus clipper off both are inside the limit; a square wave or negative feedback alone does not cure it |
| one shaper group per layer | two hard clippers in a row on the tail | aliasing, below: the second clipper lifts what the first one leaves over |
| arguments at most 24 dB | the tail's clippers are driven far above it, so the graph warns `kWarnLiveQualityReduced` and Eco, Live and LiveHq all run them at the top live tier | the same aliasing at the three live qualities. The bus clipper sees at most 18.5 and 18.3 dB as saved, 19.9 and 23.5 dB with one macro at an end, 21.5 and 24.1 dB with several |
| no pass-through block | the ring modulator at mix 0 stands between the two clippers | needed: without it the graph drops the second clipper and the sound changes a lot |

**Live DC.** Worst note as saved, in times the limit for a shipped kick, 1e-3 x max(1, peak) (P4-ENG-001):

| Preset | 44.1 kHz | 48 kHz | 88.2 kHz | 96 kHz | 176.4 kHz | 192 kHz |
|---|---|---|---|---|---|---|
| `zaag_02` | **1.14** | 0.94 | **2.63** | **2.43** | **2.56** | **2.36** |
| `zaag_03` | 0.85 | 0.98 | 0.98 | **1.02** | **1.07** | **1.09** |

The six other presets read at most 0.67. A test holds 44.1, 88.2 and 96 kHz to a list of the notes that are
over. Under the macros it is worse: with one knob at an end up to 6.6 times (`zaag_02`, Sub at 1) and 5.7 times
(`zaag_03`, Sub at 0). With several knobs moved, a search found at most 8.1 times (`zaag_02`) and 7.8 times
(`zaag_03`), 0.81 and 0.78 percent of the peak. That is the worst found, not a proof: another position can read
more. A test holds the positions it checks to 9.0 times. The six other presets reach at most 4.9 times at the
corners of their macros. Stored renders are inside the limit at all six rates as saved, and at 48 kHz with the
knobs in any corner.

**Four knobs:** Punch, Crunch, Sub and Length. Hollow, Drive and Growl were taken out (D-600), because with them the
live DC reached 43 and 55 times the limit. They are planned to return with the offset correction after the live bus
clipper. Their parameters can still be edited. Length only shortens the end of the
kick, by up to 95 and 110 ms of hold: a shorter kick read up to 13.9 times the limit.

**Aliasing.** The kick held for 2.5 s without pitch moves, lanes, noise or detune, read from 0.6 to 2.4 s, so all
that is wanted is a multiple of the note; the energy between, in dBFS (sine = 0 dB), median and worst note:

| Preset | Live | Reference |
|---|---|---|
| `zaag_02` | -35, -23 (A2) | -37, -31 (F#1) |
| `zaag_03` | -45, -33 (D2) | -48, -40 (D#2) |
| `zaag_01`, every fifth note | -82, -66 (C1) | -77, -58 (F1) |

One tail clipper alone reads -52 to -87 dBFS live. The reference has a floor of about -50 to -65 here
without any clipper. BRIEF 6.2 asks for -60 live and -80 in the reference of a single block; no test holds a
whole preset to it. It can be heard as a haze that changes with the note.

This is the held kick. Within the real 0.4 s (read from 50 to 390 ms, 20 Hz to 18 kHz, 13 Hz either side of a
partial left out) there is more between the partials, median -29 (`zaag_02`) and -28 dBFS (`zaag_03`), and it hardly
falls with the rate (-30 both at 192 kHz). So most of it is not aliasing but the kick changing from cycle to cycle,
and more oversampling would not take it away. In `zaag_02` it goes with the flanger off, in `zaag_03` it does not.

**Live cost.** 128 samples at 48 kHz, p99 over all sounding blocks (D-573), median of three runs: 228 and 235 us,
against 133 us (5 percent of a core) in BRIEF 9b and 129 us for `zaag_01` in the same runs. So about 1.7 times
over the budget. It is paid only while a kick plays live: until its stored render is ready, and on every hit
while a macro moves (the simulator's live run is that case, sixteenths included, without the 2 to 3 us
of the macro mapping itself). From the cache they cost what every kick costs, 4.4 to 4.7 us.

**Not affected.** No graph issue at any macro end. Cache keys, cached playback and the saved state pass the
same tests as the other presets.

The cure and its price are in `docs/BLOCKERS.md` ("Zaag 02 and 03").

## Uptempo 02 to 11: where to play them (D-658 to D-666)

Accepted by ear at the home note. Like Zaag 02 and 03 they break the rules above on lanes, even harmonics, shapers per layer,
drive and pass-through blocks: the ring modulator stands at mix 0 between the two clippers in all ten, and the phaser of 03
(mix 0.001) and the flangers of 07 (0.004) and 09 (0.005) do next to nothing. Their live DC is far over the limit for a shipped kick. Joan
heard 02 to 08 and accepted that (D-661). For 09 to 11 Joan accepted the sound, and the lead session decided the figures (D-666).

While a kick plays live, a part of it sits off zero. Once its stored render is ready it does not, and an export uses stored
renders. The offset itself can not be heard, but it takes headroom and can click where a kick is cut or a limiter follows.
Percent of the peak, live at 48 kHz, as saved, notes 24 (C1) to 47 (B2):

| Preset | Home | Highest, at | Under 2 percent | Keeps its attack |
|---|---|---|---|---|
| `uptempo_02` | F1 | 2.7, A#2 | C1 to G#2, B2 | C1 to B2 |
| `uptempo_03` | F1 | 1.2, G2 | C1 to B2 | C1 to B2 |
| `uptempo_04` | F1 | 1.0, A1 | C1 to B2 | D#1 to B2 |
| `uptempo_05` | F1 | 1.9, G1 | C1 to B2 | C1 to B2 |
| `uptempo_06` | F1 | 1.4, E1 | C1 to B2 | C1 to B2 |
| `uptempo_07` | E1 | 10.3, F#2 | G1, G#1, C#2, E2, G#2, A2, B2 | C1 to B2 |
| `uptempo_08` | E1 | 20.4, E2 | D#1, F1 to G1, B1 to C#2, G#2 | C1 to B2 |
| `uptempo_09` | F#1 | 13.7, G#2 | C1 to D1, G1, A#1, B1, F2 | C1 to B2 |
| `uptempo_10` | F#1 | 8.8, D2 | C1, D#1, E1, G1, A#1 to C#2, D#2, E2, A2, B2 | C1 to B2 |
| `uptempo_11` | F#1 | 12.7, B2 | C#1, D1, E1, A1, F#2 | C1 to B2 |

- **`uptempo_08`: play it from C1 to C#2.** There it stays at or under 5.6 percent. From D2 to G2 it reads 9 to 20 percent, so
  live and stored differ most there; A#2 reads 11.
- **`uptempo_07`: no range is clean.** It reads 4 to 8 percent from C1 to F#1 and most at D#2 (8.3) and F#2 (10.3). Leave those two out.
- **`uptempo_09` to `11`: lower is cleaner.** 09 stays at or under 4.9 percent up to C2 and reads 11.7 to 13.7 from G2 to A2. 10 stays at or under 3.6 up to C#2.
  11 stays at or under 4.9 up to B1 and climbs from G2 on. The tail of 10 reads 9 to 13 cents sharp, that of 11 up to 13 cents flat on A1 and 7 sharp on F1; their sub is on the note.
- **For the final sound listen to the stored kick:** let it play once after a change, or export.
- **Knobs raise it.** Worst found by a search with several knobs moved: 02 4.3, 03 2.5, 04 3.4, 05 2.4, 06 2.4, 07 13.7, 08 22.0 percent (D-663), 09 14.9, 10 12.8, 11 15.6 (D-666).
  At 192 kHz, which no test holds, 09 to 11 read up to 15.1, 13.0 and 15.7.

**Aliasing and live cost** (D-664), since every run of shapers is band-limited (P3-DSP-026B). Aliasing in dBFS of the kick held
on its note, median and worst note. The stored figures are at the floor of that measure. Live cost is the p99 of a sounding
block against `zaag_01` in the same runs:

| Preset | Aliasing, live | Aliasing, reference | Live cost, times `zaag_01` |
|---|---|---|---|
| `uptempo_02` | -70, -66 (G#1) | -57, -52 (G#1) | 1.91 |
| `uptempo_03` | -69, -66 (F#2) | -55, -53 (C2) | 1.89 |
| `uptempo_04` | -65, -61 (C1) | -54, -51 (C2) | 2.02 |
| `uptempo_05` | -65, -61 (F#2) | -54, -50 (A1) | 1.97 |
| `uptempo_06` | -69, -67 (F1) | -56, -53 (A1) | 1.87 |
| `uptempo_07` | -70, -66 (F#2) | -57, -54 (D2) | 1.80 |
| `uptempo_08` | -67, -54 (F1) | -54, -50 (A1) | 1.75 |
| `uptempo_09` | -69, -65 (C#1) | -59, -51 (A#2) | 1.83 |
| `uptempo_10` as shipped | -57, -36 (D1) | -55, -38 (D1) | 1.85 |
| `uptempo_10`, flanger off | -69, -66 (A#2) | -56, -55 (G#2) | not read |
| `uptempo_11` | -70, -66 (F#2) | -56, -50 (D#1) | 1.87 |
| `zaag_02`, same runs | -65, -55 (D#1) | -54, -51 (F#2) | 1.77 |
| `zaag_03`, same runs | -69, -65 (E2) | -57, -52 (D#2) | 1.83 |

The cost of 09 to 11 is from later runs on the same kind of machine, with nothing else running; there `zaag_02` read 1.83 and `uptempo_05` 2.02.
The flanger of `uptempo_10` is an echo of about 14 periods. On a held tone the echoes take over a second to settle, and the measure takes that
for aliasing: that is the -36 dB on D1 of the row as shipped, and why there is a row without the flanger. With the flanger on, read once the
echoes have settled (2.0 to 3.8 s), it is as clean as `uptempo_09` read the same way: worst note -75 dB live and -54 dB reference, against -75 and -51.

All ten are over the budget of BRIEF 9b while they play live, by about as much as Zaag 02 and 03.

## Stereo width (D-606 to D-610)
`uptempo_02`, `03`, `04` and `06` to `11` are wide. All others are mono: `widener.enabled` is off. With it on, a side signal is added after the render, and left
plus right is still the mono kick.

| Parameter | Does |
|---|---|
| `widener.width` | side against mid in the highs: 1 is mono, 1.5 is 0 dB, 2 is +6 dB |
| `widener.freq` | where the width begins: the side falls 6 dB per octave below it |
| `widener.lowBypass`, `monoBelow.freq` | the side is gone below the higher of the two |

**A wide preset is quieter.** Left and right stay under -0.1 dBTP because only the side is turned down where a peak
needs it, never the mono kick. A kick that already stands at the ceiling has no room for a side, so most of the width
goes until `master.gain` comes down, and the mono sum is quieter by exactly that. Side lost at 4 kHz over the first
0.5 s in dB, note 33:

| `master.gain` lowered by | 0 | 2 | 4 | 6 dB |
|---|---|---|---|---|
| narrow (width 1.48, freq 8400) | 0 to 5.4 | 0 to 2.9 | 0 to 0.5 | none |
| wide (width 1.65, freq 1400) | 0.4 to 16.5 | 0 to 11.7 | 0 to 5.8 | 0 to 2.1 |

These are the lowest and highest of the eight older presets here. `gabber_01` has hardly any highs and needs nothing;
`raw_01` and `euphoric_01` need the most. Rule: lower `master.gain` by 3 to 4 dB for a narrow kick and by about 6 dB
for a wide one, then check with `render_cli --stereo`.

**While the side is turned down it gets some bass back.** Turning it down follows the bass period. The mono sum has none
of it. Side (half of left minus right) against the mid from 20 to 200 Hz in dB, edge 200 Hz, 48 kHz, the worst of the
notes 24 to 47:

| Preset | narrow | narrow, 6 dB lower | wide | wide, 6 dB lower | width 2, freq 500 | the same, 6 dB lower |
|---|---|---|---|---|---|---|
| `euphoric_01` | -56 | under -90 | -35 | -49 | -25 | -31 |
| `raw_01` | -63 | under -90 | -33 | -58 | -24 | -34 |
| `zaag_01` | -50 | under -90 | -30 | -57 | -22 | -19 |
| `zaag_02` | -58 | under -90 | -42 | -51 | -33 | -37 |
| `zaag_03` | -59 | under -90 | -37 | -56 | -33 | -33 |
| `gabber_01` | under -90 | under -90 | -36 | -85 | -28 | -45 |
| `frenchcore_01` | -43 | under -90 | -23 | -53 | -18 | -23 |
| `uptempo_01` | -58 | under -90 | -34 | -84 | -23 | -34 |
| `uptempo_02` | -52 | under -90 | -33 | -44 | -27 | -28 |
| `uptempo_03` | -44 | under -90 | -26 | -33 | -19 | -15 |
| `uptempo_04` | -57 | under -90 | -37 | -58 | -32 | -36 |
| `uptempo_05` | -54 | under -90 | -36 | -56 | -28 | -32 |
| `uptempo_06` | -58 | under -90 | -37 | -53 | -29 | -35 |
| `uptempo_07` | -52 | under -90 | -34 | -56 | -27 | -30 |
| `uptempo_08` | -50 | under -90 | -33 | -52 | -30 | -28 |
| `uptempo_09` | -57 | under -90 | -37 | -54 | -31 | -38 |
| `uptempo_10` | -53 | under -90 | -31 | -68 | -23 | -28 |
| `uptempo_11` | -58 | under -90 | -39 | -77 | -30 | -36 |

Note 33 alone is often much better: these are single notes. What mostly helps is `master.gain`: 6 dB less brings a wide
kick to -49 dB or better, but `uptempo_02` only to -44 and `uptempo_03` to -33, and a narrow one under -90 dB. **At width 2 with
`widener.freq` at 500 Hz it does not help reliably:** `zaag_01` gets worse, from -22 to -19 dB. Take less width there.
