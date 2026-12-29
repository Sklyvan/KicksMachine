# How the kicks are made: what we know

Written on 29 December 2026, after the listening rounds on Zaag and Uptempo. It collects what worked, what failed and why, so that the next style does not start from zero. Read it before making or changing a preset.

**How sure is each statement?**
- **Heard:** Joan judged it by ear. This decides.
- **Measured:** read from our presets or renders, or from private reference kicks (figures only, nothing that names them).
- **Likely:** fits what we know, not proven.

**For any reader, human or LLM.** You need nothing else from this repository to use the ideas here: "The recipe without our plugin" gives them in plain synthesis terms. If you do work in this repository, the preset files hold every exact value.

**This file grows.** Whoever learns something about how a kick is made writes it here in the same piece of work, see "Keep taking notes" at the end.

**Words used**
| Word | Meaning |
|---|---|
| Sub | the clean bass of the kick, roughly under 120 Hz |
| Crunch | the distorted, saw-like sound over the bass, roughly 250 Hz to 8 kHz ("mids") |
| Hit or punch | the first 50 to 100 ms |
| Gap or hollow | the moment after the hit when the crunch drops and the sub is almost alone |
| Return or swell | the crunch getting louder again after the gap |
| Tail | everything after the hit |
| Clipper | distortion that cuts off everything above a level; "driven by 30 dB" means turned up 30 dB before the cut |
| Live, stored | the plugin first plays a quick live version, then a finished stored one |
| DC offset | the wave sits off its centre line |
| Lane | a level curve over the length of the kick |

Notes are MIDI numbers. Ableton Live calls 29 F0, 30 F#0 and 60 C3; `render_cli` and most older documents call 29 F1 and 60 C4.

## In short
1. **Copy the structure of one real kick.** Presets built by hand from style averages failed by ear twice. Every kick accepted so far except Gabber came from a search against one real kick.
2. **Zaag and Uptempo are the same machine:** a clean sine sub, a saw crunch through two hard clippers in a row, a second, quieter crunch an octave up, a short punch and a little noise, all into one last clipper.
3. **Movement makes the kick.** Hit, gap with almost only sub, crunch comes back. A sound that stays the same from start to end was heard as noise, or as a simple wave.
4. **The crunch has to change a little from cycle to cycle.** Standing still sounds like a simple wave, changing at random sounds dirty.
5. **Ears over numbers.** The distance to the reference guides the search. It missed most of what Joan heard.

## What was heard
| Kick | Joan's verdict | Lesson |
|---|---|---|
| Euphoric 01, Raw 01 | "basically like a normal kick, nothing special" | static tail with little above 800 Hz |
| Zaag 01 | interesting distortion, "basically no punch, feels like noise" | same level from the first 15 ms to the end; leaves the kick list |
| Gabber 01 | "quite close to the expected" | one long driven sine is enough for this style |
| Frenchcore 01 | sounds "more like a Uptempo Kick" | needs its own reference |
| Uptempo 01 | sounds "like a Gabber kick" | darker and steadier than its style |
| First fits to real Zaag kicks | "much more better", "like 60%", then "too dirty" | right structure, crunch changed at random |
| Second round | "like a simple wave, they got worse" | crunch locked exactly to the sub |
| Fifth round, with level curves | "THOSE ARE GOOD ZAAG KICKS" | gap, swell and slow change all there |
| Zaag 02 on high notes, a version before the final one | "missing transient" | the attack was only checked on one note; it was up to 7 dB weaker higher up |
| Zaag 02 on 45 | "fake drop kick with no bass" | ten notes above any real Zaag kick we had: a wrong test, not a bad kick |
| Uptempo, first full set | "awesome and perfectly usable" | the Zaag machine carries over |
| Five of that set, on one note | "they sound really similar" | their references were near twins; three kept, made more different |
| First random rolls | "exactly the same, all of them", Zaag "not usable" | see "Making variations" |

## The machine behind Zaag 02, 03 and Uptempo 02 to 11
Measured on the twelve bundled files. A range is lowest to highest, with the middle value in brackets.

### The five parts
| Part | Layer in the preset | Source | What it does |
|---|---|---|---|
| Sub | `rumble` | sine on the note, held to the end | the bass. After the hit it is the loudest part in all twelve |
| Main crunch | `tail` | saw on the note | the character, and in most Uptempo kicks also most of the hit |
| Second crunch | `tok` | saw one octave up, detuned by 1 to 31 cents | roughness and movement, 9 to 42 dB under the whole kick |
| Punch | `punch` | square with a pitch drop, 9 to 118 ms of hold | the hit. Clearly there in Zaag 02, Uptempo 03 and 06; 14 dB or more under the kick in the other nine |
| Noise | `noise` | filtered noise, 1 to 27 ms of hold | a little air in the first moment; next to nothing in some |

The layer names are historical: `tok` is not a click here and `rumble` is not a late rumble.

### The main crunch, step by step
1. **Saw**, fade-in 0 to 100 ms (100), with a slow slide down of 0 to 3 semitones over 130 to 1190 ms. That slide makes it change from cycle to cycle.
2. **Boost before the clipper:** one bell at 150 to 420 Hz, +4 to +24 dB. It decides which harmonics the clipper feeds on.
3. **First hard clipper,** driven by 20 to 36 dB (31).
4. **Shape the result:** a low cut at 60 to 870 Hz takes the bass away from the crunch, so that the bass comes from the clean sine. Then bells, often one at 200 to 360 Hz of more than +20 dB in Uptempo or near 1 kHz in Zaag, and a high shelf, up or down.
5. **Ring modulator at mix 0.** It changes no sound, but separates the two clippers. **Without it the engine drops the second clipper without a message** (D-560).
6. **Second hard clipper,** driven by 20 to 30 dB (29).
7. **Flanger that follows the note,** positive feedback, mix 0 to 0.42.
8. **One wide cut** in most of them, mostly at 150 to 500 Hz, down to -24 dB. It makes room for the sub.

The second crunch goes through one bell, one hard clipper (0 to 36 dB) and a low cut at 100 to 990 Hz. The punch goes through one bell, one hard clipper (1 to 35 dB), bells, a low cut at 60 to 860 Hz and a phaser that stands still and works as a filter.

Everything then meets in the **bus clipper**: drive 0 to 15 dB (11), ceiling -1 dB. It glues the parts together and makes the kick dense. It is also the source of the live DC offset, below.

### Level curves: hit, gap, return
Three curves of 380 ms move the output of the second main clipper, of the second crunch and of the punch.

| Main crunch | Zaag 02, 03 | Uptempo 02 to 11 |
|---|---|---|
| Fully open | up to about 115 ms | at 40 to 110 ms in most, right at the start in 11 |
| Lowest | -7 and -10 dB at about 240 ms | -25 to -36 dB at 80 to 280 ms |
| Back | full at the end | within 5 dB at the end, already at 230 ms in 08; 03 stays 11 dB down |

- **Turn down after the distortion, not before it.** 20 dB less in front of two hard clippers moved the mids by 0.6 dB. 20 dB less behind them moved them by 9.4 dB.
- **An attack time ends at 100 ms.** A slower swell needs a curve.
- **The second crunch may fill the gap or leave it empty.** In several Uptempo kicks it is open while the main crunch is down.

### What comes out
Final quality, on the home note, mids are 250 Hz to 8 kHz. Levels in dB against the whole kick.

| Kick | Note, BPM | Mids at the hit | Mids in the gap (at) | Mids at the return | Tail: odd against even harmonics |
|---|---|---|---|---|---|
| Zaag 02 | 32, 150 | -3 | -12 (130 ms) | -7 | +4 dB |
| Zaag 03 | 29, 150 | -4 | -15 (190 ms) | -7 | +6 |
| Uptempo 02 | 29, 200 | -5 | -26 (210 ms) | -8 | +16 |
| Uptempo 03 | 29, 200 | -2 | -22 (200 ms) | -9 | +5 |
| Uptempo 04 | 29, 200 | -6 | -24 (140 ms) | -11 | +5 |
| Uptempo 05 | 29, 200 | -6 | -20 (180 ms) | -10 | +14 |
| Uptempo 06 | 29, 200 | -3 | -21 (280 ms) | -11 | +22 |
| Uptempo 07 | 28, 160 | -4 | -22 (110 ms) | -5 | +3 |
| Uptempo 08 | 28, 160 | -5 | -22 (110 ms) | -5 | 0 |
| Uptempo 09 | 30, 180 | -8 | -21 (110 ms) | -9 | -3 |
| Uptempo 10 | 30, 180 | -7 | -23 (150 ms) | -8 | -4 |
| Uptempo 11 | 30, 180 | -6 | -24 (90 ms) | -10 | -1 |
| *Zaag 01* | 30, 160 | -4 | -8 | -7 | +51 |
| *Frenchcore 01* | 30, 200 | +2 | -8 | -6 | +53 |
| *Uptempo 01* | 42, 200 | 0 | -9 | -8 | +54 |
| *Raw 01* | 30, 160 | +1 | -14 | -12 | +36 |
| *Euphoric 01* | 30, 150 | -1 | -13 | -10 | +52 |
| *Gabber 01* | 30, 175 | -5 | -17 | -17 | +43 |

The last six are the older, hand-made presets. Two differences stand out:
- **The return.** The accepted kicks rise again by 5 to 18 dB after the gap. The older ones rise by 0 to 3.
- **Even harmonics.** The older six have practically none in the tail, because a rule against live DC forbade them (square, triangle, symmetric shapers). The accepted twelve have both kinds, as a saw does. Five of the six without them were rejected. Gabber, a near-square kick by nature, was not. **Likely:** that rule cost the older kicks much of their character. Not tested alone: no one heard one kick with and without even harmonics.

## The recipe without our plugin
Enough to build a Zaag or Uptempo kick in any synth, language or plugin. The figures are those of Zaag 02 on MIDI note 32 (51.9 Hz), rounded; the ranges above say how far they may move. Everything starts at the same phase on every hit, so each hit sounds the same.

```
length  = 400 ms, everything fades out in the last 20 ms
sub     = sine(note), falls 6 semitones in the first 10 ms, +7 dB
crunch1 = saw(note), 41 ms fade-in, falls about half a semitone over 234 ms, -5 dB
          -> bell 420 Hz +24 dB
          -> hard clip, driven 34 dB, output +6 dB
          -> low cut 870 Hz, bell 1060 Hz +24 dB, bell 5.7 kHz -24 dB, high shelf 8 kHz +16 dB
          -> hard clip, driven 29 dB, output +4.3 dB
          -> flanger as an echo: 15.6 periods of the note (300 ms), feedback 0.29, mix 0.33
          -> wide cut at 160 Hz, -16 dB
          -> level curve: open until 115 ms, about -7 dB at 240 ms, open again at 380 ms
crunch2 = saw(note + 12 semitones + 23 cents), 63 ms fade-in, -16 dB
          -> bell 3 kHz +21 dB -> hard clip, driven 36 dB, output -12.4 dB -> low cut 400 Hz
          -> level curve: open, -10 dB at 230 ms, open again
punch   = square, falls 48 semitones within 350 ms, 13 ms hold, 79 ms decay, -4 dB
          -> bell 230 Hz +19 dB -> hard clip, driven 23 dB, output +6 dB
          -> low cut 710 Hz, bell 1055 Hz +19 dB -> static phaser, a little
noise   = 100 Hz to 2.6 kHz, 21 ms hold, 35 ms decay, -22 dB
out     = hard clip(sub + crunch1 + crunch2 + punch + noise), ceiling -1 dB
```

The last clipper works hard even without any drive of its own: the sub alone goes in 8 dB over its ceiling. Clip at a high internal sample rate (8 times here), or the overtones fold back as haze.

**A version that runs:** `docs/examples/zaag_recipe.py`, plain Python without the plugin's code. It leaves out the noise and the phaser. Compared with the real Zaag 02 in six bands and steps of 30 ms on the same note it is 2.2 dB off on average (Zaag 01: 7.0, Uptempo 03: 4.1). The deepest differences are between 120 and 250 Hz. Joan has not heard it.

**From Zaag to Uptempo:** make the gap much deeper (-25 to -36 dB on the curve of crunch 1, at 80 to 280 ms), let the sub fade in over about 50 ms, turn the punch layer down and let crunch 1 be the hit, drive the last clipper by about 10 dB, and cut the length to one beat if the kicks follow each other. Add width only above a few kHz.

**Build it in this order,** and listen after each step:
1. Sub alone: clean, on the note, full length.
2. Crunch 1 beside it. Take the bass out of the crunch until the sub is clear again.
3. The level curve: hit, gap, return. This is where it starts to sound like the style.
4. The last clipper, until the parts sound like one kick.
5. Punch, second crunch and noise, only as much as is missing.
6. Other notes of the style, then a pattern at the real tempo.

**Mistakes that cost us rounds:** only averages as a guide, bass left in the crunch, volume moved before the distortion instead of behind it, a crunch that stands still, a crunch that changes at random, an attack checked on one note only.

## What separates Zaag from Uptempo here
| | Zaag 02, 03 | Uptempo 02 to 11 |
|---|---|---|
| Gap | shallow, 9 and 11 dB under the hit | deep, 13 to 21 dB under it |
| Feel after the hit | crunch dips and rises again | a moment of almost pure sub, then the crunch |
| Length | 400 ms | 400 ms (02 to 06), 375 (07, 08), 333 (09 to 11): the last two are one beat at 160 and 180 BPM |
| Width | mono | wide in the highs, except 05 |
| Real notes seen | 27 to 35 | 28 to 30 |

Joan's own words: "the Uptempo kicks are quite close to Zaag Kicks".

**Characters inside Uptempo**
- 02: long gritty hit, then the gap, crunch at the end. 04: short tight hit, early gap, the crunch builds up; the deepest.
- 03: the brightest, with a sharp clipped hit, a short gap and an early crunch.
- 05: mono, hard hit, works on one speaker.
- 06: long hit, the longest gap, crunch only at the very end. Its sharp start was the hardest to match.
- 07, 08: loudest and densest, the crunch comes back at full force.
- 09: dark, long stretch of sub. 10: harder hit, brighter crunch, early return. 11: sub leads, crunch stays behind it.

## Rules of thumb
**Sub**
- Clean sine, never through the crunch's clippers. Cut the bass out of the crunch and the punch.
- It may come in slowly (2 to 60 ms), because the hit covers it.
- Judge a kick only on notes its style really uses. Far above that, every kick loses its bass.

**Punch**
- A separate punch layer is not required. In most Uptempo kicks the hit is the main crunch, wide open for the first 40 to 110 ms.
- A knob that turns the level in front of a full clipper does nothing (under 0.5 dB). Move the output behind it.
- Check the attack on every note of the range: 150 Hz to 1 kHz within 3 dB of the preset's middle, 1 to 4 kHz not more than 4 dB under it. A test holds the Zaag and Uptempo presets to it.

**Crunch**
- Two hard clippers in a row, with equalising in between, beat one.
- How alike the mids of 50 real Zaag kicks still are after 1, 2, 3, 5 and 7 bass cycles: 0.91, 0.82, 0.69, 0.49, 0.34 (middle values). Around 0.3 from the first cycle on was heard as dirty, 0.99 throughout as a simple wave.

**Width**
- Added after the finished kick, only in the highs, bass in the middle. The sum of left and right stays the mono kick.
- 02, 03, 04 and 06 to 08 are wide only at the very top (from about 6 to 16 kHz), 09 to 11 already from 1.4 to 2.4 kHz.
- A wide kick needs headroom. Lower the master by 3 to 6 dB, and compare at equal loudness.

**Tempo and length**
- The BPM does not change these kicks. It decides how long they may be: 400 ms is longer than a beat at 200 BPM (300 ms), so the next kick cuts the end off.
- Other styles may need a tail in beats (Frenchcore, about 1.2 beats).

**Knobs**
- The accepted kicks have four: Punch, Crunch, Sub, Length. A stronger Punch and Length for Zaag 02 and 03 were tried; Joan preferred the present ones (D-626).
- Drive, Growl and Hollow are out for Zaag 02 and 03, because they raise the live DC to 43 and 55 times the limit. Hollow is the one worth bringing back first.

## The live DC offset
- **What:** while a kick plays live, its wave can sit off centre. The stored version and exports do not have it.
- **Where from:** the bus clipper, when sub and saw crunch meet in it. The clipper presses one side harder than the other. It depends on how the crunch sits on the wave of the sub, so it changes from note to note.
- **Heard:** no one has pointed it out. Joan compared live and stored versions of kicks that reach up to 5.7 percent and heard no difference, and accepted Uptempo 08, which reaches 20 on its worst note. They were heard on a few notes, not on every worst one.
- **The price of avoiding it:** forcing a kick under the limit costs closeness to the real one (from 3.5 to 4.6 in one Uptempo case).
- **Tried without success:** one fixed bias, another start phase, less clipper drive, a high-pass behind the clipper, taking off the mean of one cycle behind the clipper (goes over the ceiling), the same as a bias in front of it (changes healthy kicks). See D-440, D-601, D-622 and `docs/drafts/P4-ENG-001_live_dc_study.md`.
- **Open:** a correction that leaves healthy kicks bit-identical. It would help almost every accepted kick.
- A preset over the limit needs Joan's yes, with its figures.

## How to make a kick of a new style
1. **Ask for 5 to 10 real kicks** with note and BPM, and which are the favourites. Two or three are enough to start. They stay private.
2. **Measure them first:** level of sub, mids and highs over time, gap and return, pitch, length, width, similarity from cycle to cycle, notes used. Near twins become one kick.
3. **Choose the construction,** then search. `kicklab fit-reference` does it. Starting from an accepted preset beat starting from nothing (loss 3.2 to 4.4 against 4.5 to 4.9, gap 30 to 42 dB against 20 to 24, on a made-up test kick).
4. **What the score has to contain:** spectrum over time (the shortest window only in the first 40 ms), level of the mids every 20 ms, similarity from cycle to cycle, and the attack on all notes, not only on the fitted one.
5. **Several short rounds,** each from the best result so far, beat one long one. Five rounds were enough for twelve Uptempo kicks; after that the gain was small.
6. **Let Joan listen** (below), and change what was heard, not what the score says.
7. **Then the product checks:** attack over the range, live DC at all sample rates and with turned knobs, tail on the note, aliasing, cost, width.

**Reading the distance.** In the rounds of the lead session the old Zaag was 10.5 from the real kick, the "60 percent" version 3.6, the accepted ones 3.2 to 4.7. Two different real kicks on the same note are about 6.7 apart. So under 5 is a candidate, but the "simple wave" that was heard as worse also scored 3.3. This score is not the loss that `kicklab` prints.

## How to ask for a verdict
- One file per kick: real twice, ours twice, same loudness, on a note the style uses.
- Play what the plugin plays. Say whether it is live or stored.
- Ask one question. "Which sound the same?" works better than a percentage.
- Send a new round soon after the last: comparing with memory is hard.
- Vague words are exact clues. "Dirty", "simple wave", "missing transient" and "no bass" each had one cause we could measure.

## Making variations
- **Moving many settings a little gives the same kick again.** The first rolls did that.
- **A bad start gives bad rolls.** The first Zaag rolls came from Zaag 01.
- **Change a few big things clearly:** length, kind of punch, clipper type, rhythm of the crunch, second crunch on or off. The second set of rolls does this. Joan's verdict is still open.
- **Staying within the start preset's accepted offset** (250 rolls each): 94 and 147 for two Uptempo starts, 116 for Gabber, only 2 and 1 for Zaag.
- A measure of variety exists that reads how the bands move in time (branch `experiment/wide-rolls`). It is not proven.

## Other styles: what we have
| Style | State | Starting point |
|---|---|---|
| Gabber | close by ear, no real kick compared | one sine falling 36 semitones in 260 ms, overdrive +20 dB, high cut at 500 Hz, bus clip |
| Frenchcore | rejected | library: tail about 1.2 beats, many harmonics (39 within 30 dB), bright tail (345 Hz) |
| Euphoric | rejected | clean, warm, tail on the melody; needs a reference to show the direction |
| Raw | rejected | growl between 300 and 900 Hz, triangle or sine tail; upward multiband and transient shaper do nothing in the engine yet |
| All others | no kick by ear | tables in `docs/BRIEF.md` section 4, figures in `data/targets/` |

`docs/P6_NEXT_STYLES.md` goes into detail for Raw, Euphoric and Frenchcore.

**Hard for the engine so far** (made-up test kicks): a filter that closes during the kick, a moving resonance (growl), a room sound that is cut off with the kick.

## Where the details are
- A kick in plain Python: `docs/examples/zaag_recipe.py`
- Exact settings and their limits: `plugin/presets/*.json`, `plugin/presets/README.md`
- Listening rounds and the fitter: D-458, D-559 to D-563, D-587 to D-593, D-599, D-600, D-620 to D-626
- Uptempo: D-658 to D-666, `docs/contracts/uptempo-bundled.md`
- Library figures per style: `docs/02_analysis_report.md`, `data/targets/`

## Keep taking notes
This is a standing order from Joan (29 December 2026): the repository has to teach other people and other LLMs how these kicks are made, so everything we learn is written down.

**Write here, in the same pull request, whenever**
- Joan judges a sound. Their words in quotes, what we measured, and the lesson.
- a setting, a chain or a way of searching turns out to help, or not to. Failures count as much as successes.
- a new style, preset or engine block changes how a kick can be built.
- something written here proves wrong. Correct it and say so in the log.

**How**
- Put the lesson in the section where a reader would look for it, then one line in the log.
- Say how sure it is: heard, measured or likely.
- Explain it so that it also works outside this plugin: the sound, the cause, the figures.
- Never name or describe a private reference in a way that identifies its pack or file. Figures only, no audio.
- Figures about presets come from version 2e2f396. Read them again when a preset or `KM_DSP_VERSION` changes.

### Log
| Date | Learned | Where |
|---|---|---|
| 23 Dec 2026 | presets made from style averages fail by ear | In short, 1 |
| 24 Dec 2026 | a second clipper was dropped without a message; crunch must change slowly from cycle to cycle; gap and return need level curves behind the distortion | main crunch, level curves |
| 25 Dec 2026 | the attack has to be checked on every note, and only notes of the style count | Rules of thumb |
| 26 Dec 2026 | the Zaag machine makes Uptempo kicks; near-twin references give near-twin kicks | What was heard |
| 27 Dec 2026 | width only in the highs is good enough by ear | Rules of thumb, width |
| 29 Dec 2026 | many small random changes give the same kick; the rejected presets had no even harmonics, the accepted ones have | Making variations, What comes out |
