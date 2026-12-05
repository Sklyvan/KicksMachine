# Analysis report (BRIEF 5)

Phase 2 analysis of the private reference library (MILESTONE 2). Everything below is statistics over anonymised ids; no file, folder or pack names appear here. Per-style numbers come from `data/targets/<style>.json` (`kicklab targets`); the generated tables and plots at the end come from `kicklab report`.

## Summary

- 20548 unique kick contents analysed (6691 full kicks, 11349 kick parts, 1199 kick FX, 1309 loops and rolls), 4 failures (silent files). The selection is the first run (21692 contents) regrouped under D-161: bare natural letters now group with their sharps (187 pitched-copy groups), so fewer copies count as separate samples. Corpus-wide percentages quoted in this summary and in the findings below come from the first run and were not recomputed; the per-style rows, tables and figures were regenerated (D-172). Wall time 30 minutes at 11.95 files per second with 11 worker processes on the reference machine (i5-12400F). Pitched copies count once, with the weight of their group.
- 29 of 41 styles have library samples, 28 with at least 20 full kicks. Helicopter has one full kick, microwave 30. The 41 style ids include `reverse_bass_techno` (D-160; 99 library kicks) and `color_zaag` (no library kicks, brief-only).
- Five styles without library kicks are measured from kicks extracted from the drops of private song sources (D-037): barrel, klaplong, krach, downtempo and hardtek (hardtekk reads the hardtek data). 23 accepted estimates from 13 of 15 tracks average 657 kick hits. They are flagged `"source": "mix_extracted"`, `"verified_by_data": "partial"` and count at half weight. Speedcore and terrorcore are derived from hardcore by tempo rescaling, industrial hardcore from hardcore plus industrial textures (D-039). Mainstream has 210 library kicks from a private folder override (D-038, D-039 update). Crossbreed and screech stay brief-only (screech by request).
- **Tail pitch is the most reliable measurement.** 79 percent of full kicks have a confident tail pitch; 71 percent of those sit between F1 and C2 (median G1, about 49 Hz), and 84 percent of the 1194 files with a key token have their tail on the root or the fifth of that key (median deviation 11 cents).
- **The tail usually does not sweep.** In layered hardstyle and rawstyle kicks the tail is already within 1 semitone of its note at the first trackable frame (median 110 ms after the onset): a pitch drop is tracked in only 8 percent of euphoric and 17 percent of raw kicks. The high content of the first 100 ms is a separate punch layer (noise-like, or a steady tone between 300 and 700 Hz), not a continuous sweep of the tail oscillator. Single-oscillator styles do sweep: laser (drop tracked in 71 percent, about 31 semitones), gabber (64), hard techno (55), hardcore and gated (53).
- **Where a drop is tracked it settles in 130 to 170 ms** in 16 of the 23 styles with fits (tonal 176 ms; laser 421 ms; gated, uptempo zaag and piep about 256 ms). This confirms the BRIEF "100 to 200 ms" rule for the punch sweep. The shape is steeper than exponential (median curvature 1.3 to 3), with median time constants of 50 to 140 ms.
- Labels separate weakly: leave-one-out nearest-centroid accuracy is 33 percent over 28 styles (chance 18) and 50 percent over 5 families (chance 39). Styles overlap heavily inside a family, so presets are fitted to medoids and ranges, not to one style mean.

## Method

Files are opened read-only, decoded and resampled to 48 kHz in memory (at most 3 s per one-shot, 16 s per loop); nothing is written to the library or copied elsewhere. Per-file features (BRIEF 5.1 to 5.10, definitions in D-030 to D-034):

1. Loudness: integrated, short-term and momentary maximum LUFS (BS.1770), 4x true peak, crest (true peak minus momentary maximum).
2. RMS envelope on a 1 ms grid for the first 50 ms, then 5 ms.
3. Segmentation: onset, tok length and contrast, punch/tail boundary (median of spectral flux, envelope knee and pitch settle), hold, release, gate type.
4. Pitch: three-way consensus of pYIN, subharmonic summation and PESTO (neural, CPU, pinned), frames rejected when trackers disagree by more than 50 cents, first 5 to 30 ms skipped, zero-crossing extension backwards through the drop, stretched-exponential fit (start, end, time constant, curvature) with validity rules and fit error.
5. Spectrum over time: centroid, roll-off and flatness of tok, punch and tail; centroid at 50, 100, 200 and 400 ms; average log-mel image.
6. Harmonics and resonance: harmonic-to-inharmonic ratio, odd/even balance, harmonics within 30 dB, 16-harmonic profile; persistent spectral-envelope peaks ("bells") every 25 ms; residual long-term spectrum after harmonic removal and its peaks; cepstral comb detection.
7. Time structure: secondary onsets (retriggers), offbeat bounce and tail length in beats where a BPM token exists; loop hits and inter-onset intervals.
8. AM and FM of the tail fundamental over the hold region.
9. Stereo: side/mid per octave band and a mono crossover estimate. Key consistency of the tail against the key token.
10. PANN Cnn14 embeddings, for clustering only (never in a fitting loss).

Pitch tracker agreement on full kicks: where at least two trackers are voiced, all voiced trackers agree on a median of 88 percent of tail frames (70 percent frame-weighted); all three agree on a median of 33 percent of tail frames (PESTO abstains above 450 Hz and on dense spectra). Median fit error is 11 cents. The trackers were checked on synthetic kicks (sine, tanh, saw and square sweeps) before the run: start within 2 semitones, end within 25 cents, time constant within 25 percent.

Mix-extracted kicks (D-037): song audio is decoded in memory from a private, git-ignored folder. The low-band onset envelope gives the tempo and a beat grid; drops are runs of at least 12 beats with a kick on the grid and a low-band level within 6 dB of the loudest run. One-beat windows are aligned on each kick by cross-correlation, grouped by tail note (tails are repitched per chord) and averaged; leads, vocals and noise not locked to the beat fall by 10 log10(N) dB. An estimate is accepted when the expected residual of the average (the per-hit residual minus 10 log10(N)) is -12 dB or lower and at least 12 hits were averaged. On synthetic mixes (a known kick under random leads at -6 dB and noise) the average recovers the tail pitch within 0.2 semitones, the hold within 15 ms and the -6 to -18 dB fall time within 15 percent. What a mix cannot give: absolute level and crest (the master), stereo (the rest of the mix), the transient (alignment jitter, hats), length and gate (the window ends at the next kick) and retriggers (beat-locked offbeat percussion survives the average). Those features are left out of mix-sourced targets; high-frequency features count at a quarter of a library kick.

Limitations: BPM tokens exist for only 631 full kicks, so tempo-relative measures (tail length in beats, retrigger offset in beats, offbeat bounce) rest on few files for most styles. The mono crossover estimate reacts to low-level side energy in the lowest bands; the per-band side/mid ratios are more useful and are used in the overview. The cepstral comb peak sits at exactly one fundamental period in most styles (residual harmonic structure), so it is no evidence of a separate comb filter. Style labels come from names (D-013); a private list of likely mislabelled files exists for review by ear. Where a style has no samples its hypothesis is kept unchanged and its presets stay `"verified": false`.

## Universal anatomy against the data

| BRIEF 4 hypothesis | Verdict | Evidence (full kicks) |
|---|---|---|
| Tail falls to F1 to C2 and holds on the track key | Confirmed | 71 percent of tails between F1 and C2, median G1; 84 percent on the key token's root or fifth, median deviation 11 cents |
| Tail starts around C4 to C5 and falls within 100 to 200 ms | Refined | Only 20 percent of full kicks show a tracked drop; where they do it settles in 130 to 170 ms. Fitted starts lie between D3 and A4 for most styles (F5 laser, G5 piep). Layered kicks start the tail on its note; the high start belongs to the punch layer |
| Tok 5 to 15 ms | Refined | Median 18 ms, only 45 percent at 15 ms or shorter; industrial, piep, uptempo bounce and color reach the 30 ms measurement cap |
| Everything below about 200 Hz mono | Confirmed for most styles | Side/mid in 60 to 120 Hz between -25 and -69 dB in hardstyle, raw, hardcore and techno styles. Exceptions: uptempo bounce (-5 dB), microwave (-3 dB), zaag (-17 dB), piep (-22 dB) |
| Hard cut at the end | Refined | 56 percent hard cuts overall; 66 to 85 percent in raw, frenchcore, zaag, reverse bass and hardpsy; under 5 percent in kloenk and color (natural or faded tails) |
| Loud, clipped masters | Confirmed | Momentary maximum between -11 and +1.7 LUFS per style (median about -4), true peak +1.5 dBTP; crest 0.7 to 1.4 dB in uptempo bounce, microwave and piep (very hard clipping), 9 to 13 dB in laser, tonal, hardstyle and color |

## Per-style findings and verdicts

Numbers are weighted medians of full kicks unless stated. "Drop" = share of kicks whose first tracked frame is at least 3 semitones above the tail, with the median settle time of those.

### Hardstyle family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Euphoric | 574 | Confirmed, refined | Cleanest of the big styles (harmonic-to-inharmonic 16.4 dB versus 14.8 for raw), short tok (19 ms versus 28), punch centroid 328 Hz. The tail holds its note (drop in 13 percent): "pitch the tail only" matches a separate punch plus a flat repitched tail. Tail A#1, 640 ms, 50 percent hard cut |
| Reverse bass | 85 | Confirmed | Darkest tail (85 percent roll-off 80 Hz, centroid 147 Hz) as with a 250 to 400 Hz low-pass; secondary onsets in 65 percent of one-shots (kick plus offbeat bass hit), mono below 120 Hz (-37 dB) |
| Mid-intro | 32 | Confirmed | Clean (harmonic-to-inharmonic 17.5 dB), drop in 38 percent, settle 169 ms; few files |
| Laser | 92 | Confirmed, refined | Strongest sweep in the library: drop in 71 percent, 31 semitones above the tail at 40 ms, fitted start F5, time constant 139 ms, curvature 1.0 (plain exponential), settle 421 ms. Hypothesis "more linear" refined to "plain exponential with a long time constant" |
| Hardpsy | 132 | Confirmed | Secondary onsets in 83 percent (notes in a pattern), short 390 ms notes, strongest AM in the family (5.6 dB) |
| Screech | 0 full | Not measured (by request) | Brief-only; hypothesis kept |
| Early hardstyle | 92 | Confirmed | Least distorted: harmonic-to-inharmonic 22.3 dB, AM 0.4 dB, FM 11 cents, mono, long 827 ms tails, tail centroid 72 Hz |
| Hardstyle (unspecified) | 638 | n/a | Mixed bag (63 percent flagged as closer to another style); used only as a family reference |

### Rawstyle family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Raw | 1161 | Confirmed, refined | Long 455 ms tails, BPM 160 (191 files with a token), tail G1, odd harmonics dominate (+4.4 dB), tok 28 ms, punch peaks ("bells") around 370 Hz and residual resonance around 650 Hz, inside the predicted 300 to 900 Hz growl band. The tail rarely sweeps (drop 17 percent): the punch is a separate layer, as the construction describes |
| Gated | 304 | Confirmed | Atonal, wide punch: side/mid -2 dB above 500 Hz and only 71 percent with a confident tail pitch; drop tracked in 53 percent with a slow settle (256 ms). The "abrupt cut" is refined: 44 percent hard cut, 40 percent gated fade |
| Industrial | 540 | Confirmed | Noisiest raw style (harmonic-to-inharmonic 9.8 dB), long tok (30 ms cap), strongest tail FM in the family (131 cents), wide (side/mid -12 dB overall), 525 ms |
| Kloenk / PVC | 120 | Confirmed, refined | Monotone (drop 10 percent), long 1.5 s natural or faded tails (natural 40 percent, gated fade 56 percent), very wide (side about equal to mid above 250 Hz), fast tail modulation (FM 38 Hz), the reverb, flanger and ring-mod construction. The dominant measured pitch is a resonance around F#4 (370 Hz), not the bass note |
| Zaag | 123 | Confirmed | No transient sweep (drop 2 percent, tracked from 45 ms), rich harmonics (20 within 30 dB versus 10 for raw), most residual resonance peaks (5, tied with uptempo zaag) as from bell hunting, brightness rises from 253 Hz at 100 ms to 662 Hz at 400 ms, 85 percent hard cut |
| Color | 66 | Confirmed | Gated: 145 ms long, almost never a hard cut (3 percent), no single pitch (21 percent with a tail pitch), high resonance around 1.5 kHz, wide (side/mid -3.6 dB), even harmonics dominate (-4.3 dB) |
| Color zaag | 0 | No samples | Brief-only (D-172): a color kick with a zaag tail; hypothesis kept, see color and zaag |
| Tonal | 224 | Confirmed, refined | One of the two steadiest tails (with early hardstyle): AM 0.5 dB, FM 15 cents; harmonic-to-inharmonic 15.9 dB (raw 14.8); 640 ms tails; less clipped (crest 8.9 dB). "Rumblier bass" is not visible in the spectrum: the tail centroid is higher than raw (192 versus 141 Hz) because harmonics sustain |
| Klaplong / pingpong | 7 mix estimates (4 tracks, 151 hits) | Partly confirmed (mix) | At 160 BPM, 4 of 7 estimates show a secondary onset at 0.49 to 0.51 beat (185 to 191 ms), the 1/8 offset; the library supports it too (of 131 secondary onsets with a BPM token, 61 fall between 0.35 and 0.65 beats). Unlike raw (drop 17 percent), all 5 estimates with a tail pitch show a tracked drop: 14 semitones, time constant 56 ms, settle 81 ms. Tail F1 (E1 to A#1 across tracks), hold through the beat. Caution: offbeat percussion locked to the beat also survives the average, so the retrigger level and pitch offset are not taken from mixes |
| Barrel | 3 mix estimates (1 track, 202 hits) | Refined, weak (one track) | Cleanest extraction (average residual -28 dB). The tail sits on F#1 from the first tracked frame (no sweep), holds the whole beat, and is rough: harmonic-to-inharmonic 5.5 dB (raw 14.8), 46 harmonics within 30 dB, fast FM (13 to 15 Hz, 205 to 694 cents). The tail centroid falls from 330 Hz at 50 ms to 76 Hz at 200 ms, so a "bright tail end" is not seen in this track (the window ends at 375 ms). No comb independent of the harmonic series. Comb or tube resonator stays a hypothesis |

### Hardcore and uptempo family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Gabber | 124 | Confirmed | Strongest odd-harmonic dominance in the library (+6.5 dB, near-square overdrive), mono (side/mid -38 dB), 909-like sweep (drop 64 percent, start F#3, time constant 63 ms) |
| Hardcore (unspecified) | 203 | Confirmed | Drop 53 percent, settle 136 ms, mono (-35 dB), BPM 155 (80 tokens) |
| Millennium | 55 | Refined | The most mono style (side/mid -69 dB, 60 percent fully mono) with a short 365 ms tail; "heavy reverb" is not visible as length or width |
| Frenchcore | 108 | Confirmed | BPM 200 (225 tokens), steady monotone tail (FM 18 cents, AM 0.9 dB), rich harmonics (43 within 30 dB) and the strongest harmonic comb (12.6), 77 percent hard cut |
| Uptempo (general) | 591 | Confirmed, refuted on the notes | Long 600 ms tails (412 ms hold), hard clipped (crest 5.8 dB), bright tails (centroid 451 Hz), the most tail modulation of the big styles (AM 3.6 dB, FM 104 cents). The tail notes are refuted: median G1, 65 percent between F1 and C2 and only about 4 percent between D2 and A#2. Before the mainstream folder left it (801 kicks, earlier analysis rules) the medians were 900 ms, crest 3.8 dB, AM 2.5 dB and FM 56 cents: that folder held the long, hard-clipped, steady one-shots |
| Uptempo bounce | 64 | Confirmed | Tail AM 5.7 dB at 6.8 Hz, which is a 1/8-note LFO at about 205 BPM; the hardest clipping in the library (crest 0.6 dB); wide even in the bass (side/mid -4 dB at 60 to 120 Hz), so the "mono sub" step is not universal |
| Uptempo zaag | 87 | Confirmed | Little sweep (drop 19 percent), bright tail (556 Hz), hard clipped (crest 2.6 dB), 4 residual resonance peaks |
| Piep | 75 | Confirmed | Resonant punch around 1 kHz (strongest bell 1044 Hz, residual resonance 1.1 kHz, centroid 682 Hz at 100 ms), BPM 210, crest 1.4 dB |
| Microwave | 30 | Partly confirmed, refuted on the bell | Very hard clipping (crest 1.2 dB), buzzy bright tail (centroid 946 Hz, harmonic comb 12.7), slow pulsating modulation (AM 4.8 Hz, the slowest of all styles; FM 75 cents at 9.3 Hz), long 1.15 s tails, wide (side/mid -3 dB at 60 to 120 Hz). No 2 to 3 kHz presence bell: the residual spectrum dips 2.3 dB there against its neighbours |
| Helicopter | 1 | Not enough data | One full kick; hypothesis kept |
| Krach | 4 mix estimates (3 tracks, 79 hits) | Partly confirmed (mix, lowest quality) | BPM 150 to 169 (median 160). Tail A1 (F#1 to D2), holding the whole beat. In 3 of 4 estimates the tail pitch becomes trackable only 125 to 245 ms after the onset, consistent with a short knock before the bass rolls in (the sub-knock lane), not proof of it. Pitch fits disagree (drop tracked in 2 of 4), so the punch sweep is not taken from these. Tail AM 2 to 8 dB at 13 to 22 Hz |
| Downtempo / slowtempo | 2 mix estimates (2 tracks, 99 hits) | Confirmed on tail length, refined on tempo | The two tracks run at 100 and 80 BPM, below the brief's 100 to 140. The tail holds 506 and 596 ms, 0.84 and 0.79 beats: the tail fills a fixed share of the beat, which supports tail length in beats. Tails E1 and G#1; one sweeps 22 semitones (settle 113 ms), the other is flat. The library supports the same rule (useful length 1.0 beats at 150 to 165 BPM, 1.3 beats at 185 to 215 BPM, 1.1 beats above 215 BPM, without the 210 mainstream one-shots, which run about 1.4 s whatever their BPM token) |
| Mainstream | 210 | Partly confirmed, refuted on tempo | One library folder (private override, D-039 update). Intense and buzzy: momentary maximum -0.9 LUFS, crest 2.5 dB (hard clipped), 45 harmonics within 30 dB (uptempo 19), the strongest harmonic comb of the family (16.0), flat harmonic profile (2nd to 16th harmonic 13 to 22 dB below the fundamental; uptempo 15 to 28). Steady: AM 1.0 dB, FM 19 cents, the tail on its note from the first tracked frame (drop in 11 percent; where tracked: 32 semitones, tau 90 ms, settle 139 ms). Tail F#1, 83 percent between F1 and C2. Long one-shots (1.4 s useful, 1.27 s hold, 68 percent hard cut). Not very wide: side/mid -28 dB at 60 to 120 Hz, -15 dB at 1 to 2 kHz. BPM tokens 190 to 240 (median 200), above the brief's 165 to 180: the measured range is kept and flagged, the brief is unchanged |
| Speedcore, terrorcore | 0 | Derived (D-039) | Hardcore targets rescaled from 155 BPM to 300 (x0.52) and 245 BPM (x0.63): time constant 33 and 40 ms, settle 66 and 81 ms, hold capped at one beat (200 and 245 ms). Not measured |
| Industrial hardcore | 0 | Derived (D-039) | Hardcore body, pitch and envelope with the industrial noise and modulation features (harmonic-to-inharmonic 9.8 dB, FM 131 cents), 150 to 200 BPM. Not measured |
| Crossbreed | 0 | No samples | Hypothesis kept |

### Adjacent

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Hard techno | 609 | Confirmed | Mono low end (side/mid -52 dB at 60 to 120 Hz), dark tail (centroid 79 Hz), drop 55 percent (start F#3, settle 140 ms), 588 loops |
| Reverse bass techno | 99 | Confirmed | Dark, mono techno kick with the reverse bass of its sibling: tail on F1 (median MIDI note 29.2), tail centroid 97 Hz, roll-off 98 Hz, side/mid -36 dB at 60 to 120 Hz, 450 ms long, a median of 2 secondary onsets (reverse bass 1) and 63 percent hard cuts (reverse bass 89), loud (momentary maximum -5.3 LUFS, crest 5.3 dB), drop tracked in 25 percent |
| Schranz | 115 | Confirmed | Drop 41 percent, 180 loops, odd harmonics +4.4 dB |
| Jumpstyle | 21 | Confirmed | Clean 909 (harmonic-to-inharmonic 19.8 dB), secondary onsets in 67 percent (kick plus clap or bounce), 800 ms |
| Hardtek | 7 mix estimates (3 tracks, 126 hits) | Measured (mix), adjacent | BPM 180 to 200 (median 190). Flat tail on F#1 (drop tracked in 1 of 5 with a tail pitch), holding almost the whole beat (306 ms of 316). Bright (tail centroid about 1.2 kHz, partly hats: down-weighted) |
| Hardtekk | 0 | Uses the hardtek data | No separate source; flagged `"data_from": "hardtek"` |

## MILESTONE 2: DSP blocks per style

Chosen from the measurements above and logged as D-035. Common to all styles: a separate Punch layer and a Tail layer that holds the note (render and repitch), tail note range F1 to C2 following the key, tail length in beats, true-peak safety clipper, mono below the crossover (except where noted).

| Style | Punch | Tail and processing | Measured anchor |
|---|---|---|---|
| Euphoric | sine punch with a fast pitch envelope (start about A4, settle about 130 ms), clean | flat repitched tail, EQ, 2 to 3 reprocess passes with soft distortion | drop 13 percent, harmonic-to-inharmonic 16.4 dB |
| Reverse bass | plain kick punch | saw or square bass, distortion then 250 to 400 Hz low-pass, retrigger on the offbeat | roll-off 80 Hz, secondary onsets 65 percent |
| Mid-intro, laser | sine with a long exponential pitch envelope (laser: tau about 140 ms, curvature 1, start about F5) | allpass disperser for laser bounce | laser drop 71 percent, settle 421 ms |
| Hardpsy | as euphoric | gated short notes from a pattern (retrigger) | secondary onsets 83 percent |
| Early hardstyle | sine punch | long clean tail, light saturation | harmonic-to-inharmonic 22.3 dB |
| Raw | sine punch with diode distortion and static flanger | triangle or sine tail, 400 to 500 Hz boost before distortion, growl band-pass lane 300 to 900 Hz, upward multiband, 3 to 5 reprocess passes | bells about 370 Hz, residual resonance about 650 Hz, odd harmonics +4.4 dB |
| Gated | distorted wide punch | 100 percent wet reverb with gain lane, formant-lowered second reverb, hard clip, stereo widener above 250 Hz | side/mid -2 dB above 500 Hz, slow settle 256 ms |
| Industrial | sine click plus club-kick rumble, wavefolder | static phaser hollowing, 300 Hz cut, two distortions, late rumble, noise-friendly chain | harmonic-to-inharmonic 9.8 dB, FM 131 cents |
| Kloenk | static saw punch, diode, bass flanger, ring mod | reverb tail of about 1.5 s with high cut, inflator, soft clip, wide stereo | 1.5 s natural or faded tails, side about equal to mid |
| Zaag | no transient, saw or looped own render | hard distortion, 15 to 20 bells (bell lane for the punch), brightness rising over the tail | harmonics 20, residual peaks 5, centroid 253 to 662 Hz |
| Color | formant-shifted punch | allpass hollowing, resonator bank in a scale, gated short body (about 150 ms), no hard cut | resonance 1.5 kHz, 145 ms |
| Tonal | sine punch | static phaser, half-sine shaper, resonator bank on the note, no modulation, soft clip only | AM 0.5 dB, FM 15 cents, crest 8.9 dB |
| Klaplong | punch retrigger at 1/8 (then 1/16) with level and pitch offset; swept punch (about 14 st, tau about 56 ms) | raw tail holding the beat | secondary onsets at 0.5 beat in library and mixes |
| Barrel | hypothesis: comb or tube resonator plus bright tail end | flat tail on the note, rough (fast 13 to 15 Hz FM, low harmonic-to-inharmonic) | one mix track |
| Gabber, hardcore | 909-style sine with a fast sweep (start about F#3, tau about 60 ms) | square-ish overdrive, single layer, mono | odd harmonics +6.5 dB, drop 53 to 64 percent |
| Millennium | as gabber | reverb before distortion, fully mono | side/mid -69 dB |
| Frenchcore | punch from the same oscillator | EQ mids, distortion, resonant sub, 300 Hz cut, soft clips, monotone tail | FM 18 cents, harmonics 43 |
| Uptempo | sine sub plus osc lanes | EQ boost at the note, distortion, soft clip last, 3 to 4 reprocess passes, long tail in beats, tail AM and FM movement | crest 5.8 dB, 600 ms, FM 104 cents |
| Mainstream | sine punch on the note (little sweep) | rich, hard-clipped steady tail, harmonic comb or resonator for the buzz, mono low end, long hold | crest 2.5 dB, 45 harmonics, comb 16.0 |
| Uptempo bounce | as uptempo | 1/8 level LFO (about 5 dB), 2x square distortion, 2x soft clip, wide low end allowed | AM 5.7 dB at 6.8 Hz, crest 0.6 dB |
| Uptempo zaag, piep | as uptempo; piep adds a 1 kHz resonant layer (static phaser, octave osc) | hard distortion, peak hunting | piep bell 1 kHz, crest 1.4 dB |
| Microwave | as uptempo | slow (about 5 Hz) AM and FM movement on the tail, very hard clipping, wide, no 2 to 3 kHz bell | AM 4.8 Hz, FM 75 cents, crest 1.2 dB |
| Krach | sub-knock lane (BRIEF 4) | long saw tail holding the beat | late trackable tail pitch in 3 of 4 mix estimates |
| Downtempo | as uptempo | tail length in beats (about 0.8 beat of hold at 80 to 100 BPM) | two mix tracks |
| Helicopter | punch retrigger (BRIEF 4) | unchanged | one sample |
| Speedcore, terrorcore | as gabber, time features rescaled from hardcore | square-ish overdrive, tail capped at one beat | derived |
| Industrial hardcore | as hardcore | industrial noise-friendly chain | derived |
| Hard techno, schranz | sine punch with a sweep (start about F#3) | send into a long reverb, distortion, low-pass, mono | side/mid -52 dB, drop 55 percent |
| Hardtek, hardtekk | plain punch | flat tail on the note holding the beat, bright distortion | three mix tracks |

<!-- auto:begin -->

## Generated tables and plots

### Pitch tracker agreement

| measure | all one-shots | full kicks |
|---|---|---|
| files with a fitted pitch envelope | 46% | 65% |
| files with a confident tail pitch | 58% | 77% |
| median share of tail frames where all voiced trackers agree (2+ voiced) | 0.70 | 0.82 |
| frame-weighted agreement (2+ voiced) | 0.62 | 0.68 |
| median share of tail frames accepted (consensus) | 0.09 | 0.43 |
| median share of tail frames where all three agree | 0.00 | 0.20 |
| files where the sweep extension added frames | 21% | 28% |
| median first tracked frame (ms after onset) | 80.00 | 110.00 |
| median pitch fit error (cents) | 12.06 | 12.85 |

### Style overview (medians of full kicks)

| style | full kicks | weighted | parts | loops | hard cut | tail note | tracked from ms | first frame above tail st | drop tracked | drop settle ms | length ms | tok ms | tail centroid Hz | odd/even dB | HNR dB | AM dB | FM c | side/mid 60-120 Hz dB | side/mid 1-2 kHz dB |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| hardstyle | 638 | 638 | 1701 | 57 | 40% | G1 | 80 | 1.2 | 36% | 143 | 400 | 13 | 197 | +1.2 | 14 | 2.2 | 80 | -33 | -12 |
| euphoric | 574 | 574 | 167 | 1 | 50% | A#1 | 115 | 0.1 | 13% | 131 | 640 | 19 | 148 | +2.0 | 16 | 1.3 | 36 | -29 | -6 |
| hardpsy | 132 | 132 | 130 | 21 | 76% | G1 | 125 | 0.5 | 28% | 150 | 390 | 11 | 128 | -1.1 | 11 | 5.5 | 114 | -39 | -4 |
| early_hardstyle | 92 | 92 | 286 | 0 | 29% | G1 | 92 | 1.3 | 34% | 141 | 827 | 22 | 73 | +3.7 | 22 | 0.4 | 11 | -30 | -19 |
| laser | 92 | 92 | 97 | 0 | 27% | F1 | 50 | 26.8 | 71% | 421 | 550 | 28 | 272 | -1.3 | 9 | 1.9 | 308 | -39 | -43 |
| reverse_bass | 85 | 85 | 125 | 0 | 89% | G1 | 105 | 0.8 | 45% | 141 | 390 | 9 | 147 | +0.9 | 16 | 3.2 | 57 | -37 | -6 |
| mid_intro | 32 | 32 | 107 | 3 | 84% | G#1 | 95 | 1.2 | 38% | 169 | 390 | 10 | 208 | +2.4 | 17 | 2.4 | 37 | -35 | -6 |
| raw | 1161 | 1161 | 1660 | 93 | 66% | G1 | 135 | 0.3 | 17% | 170 | 455 | 28 | 141 | +4.4 | 15 | 2.0 | 49 | -26 | -4 |
| industrial | 540 | 540 | 2274 | 101 | 53% | F#1 | 150 | 0.9 | 35% | 167 | 525 | 30 | 204 | +1.6 | 10 | 2.2 | 130 | -23 | -4 |
| gated | 304 | 304 | 586 | 10 | 44% | G1 | 140 | 3.4 | 53% | 256 | 520 | 21 | 180 | +0.6 | 13 | 2.8 | 105 | -32 | -1 |
| tonal | 224 | 224 | 0 | 25 | 44% | F#1 | 155 | 0.1 | 16% | 176 | 640 | 14 | 195 | +2.8 | 16 | 0.6 | 14 | -35 | -7 |
| zaag | 123 | 123 | 212 | 0 | 85% | G1 | 45 | -0.1 | 2% | n/a | 390 | 11 | 296 | +1.8 | 15 | 2.4 | 44 | -17 | -8 |
| kloenk_pvc | 120 | 120 | 144 | 0 | 4% | F4 | 130 | -21.0 | 10% | 66 | 1545 | 23 | 1365 | -1.0 | 15 | 3.9 | 71 | -27 | 2 |
| color | 66 | 66 | 172 | 0 | 3% | G5 | 95 | -40.3 | 21% | n/a | 145 | 30 | 2713 | -4.3 | 12 | 2.6 | 69 | -31 | -2 |
| mainstream | 210 | 210 | 0 | 0 | 68% | F#1 | 102 | 0.4 | 11% | 139 | 1408 | 30 | 503 | +0.9 | 13 | 1.0 | 19 | -28 | -15 |
| hardcore | 203 | 203 | 699 | 100 | 62% | G1 | 80 | 3.8 | 52% | 136 | 390 | 17 | 115 | +4.4 | 14 | 2.1 | 141 | -47 | -16 |
| gabber | 124 | 124 | 79 | 13 | 55% | G#1 | 65 | 5.1 | 64% | 135 | 427 | 15 | 89 | +6.5 | 17 | 1.9 | 44 | -44 | -24 |
| frenchcore | 108 | 108 | 11 | 1 | 77% | F1 | 120 | 0.3 | 16% | 132 | 438 | 22 | 345 | +0.7 | 16 | 0.9 | 18 | -31 | -14 |
| millennium | 55 | 55 | 30 | 0 | 71% | G#1 | 100 | 1.3 | 20% | 130 | 365 | 28 | 164 | +2.0 | 17 | 2.3 | 55 | -68 | -62 |
| uptempo | 591 | 591 | 522 | 100 | 39% | G1 | 60 | 0.4 | 32% | 135 | 600 | 17 | 451 | +0.6 | 13 | 3.6 | 104 | -22 | -9 |
| uptempo_zaag | 87 | 87 | 20 | 0 | 49% | F#1 | 60 | -0.0 | 19% | 259 | 734 | 19 | 556 | +2.9 | 13 | 3.8 | 119 | -26 | -13 |
| piep | 75 | 75 | 92 | 0 | 67% | G1 | 110 | 0.3 | 6% | 258 | 1125 | 30 | 835 | +2.5 | 14 | 1.5 | 36 | -22 | -13 |
| uptempo_bounce | 64 | 64 | 42 | 0 | 62% | A1 | 80 | -0.2 | 11% | 114 | 920 | 30 | 870 | +0.3 | 15 | 5.7 | 116 | -4 | -1 |
| microwave | 30 | 30 | 0 | 0 | 73% | F#1 | 40 | 0.1 | 7% | n/a | 1152 | 4 | 946 | +3.0 | 13 | 2.7 | 76 | -3 | -2 |
| helicopter | 1 | 1 | 1 | 2 | n/a | G1 | 135 | 0.6 | 0% | n/a | 710 | 30 | 558 | -0.0 | 14 | 0.1 | 5 | -34 | -21 |
| hard_techno | 609 | 609 | 2721 | 588 | 42% | G1 | 90 | 5.4 | 55% | 140 | 375 | 10 | 79 | +0.0 | 14 | 2.1 | 73 | -52 | -14 |
| schranz | 115 | 115 | 190 | 180 | 54% | G#1 | 100 | 1.1 | 41% | 134 | 400 | 14 | 141 | +4.4 | 12 | 1.5 | 94 | -32 | -4 |
| reverse_bass_techno | 99 | 99 | 142 | 0 | 63% | F1 | 30 | 0.1 | 25% | 149 | 450 | 10 | 97 | +0.4 | 15 | 0.9 | 28 | -36 | -8 |
| jumpstyle | 21 | 21 | 39 | 0 | 76% | G#1 | 100 | 2.8 | 43% | 167 | 800 | 30 | 60 | +1.7 | 20 | 1.1 | 69 | -55 | -17 |

![Tail note, useful length and tail centroid per style](img/analysis/overview.png)

### Mix-extracted styles

Kick estimates from the drops of private song sources: beat-aligned synchronous averages (one per drop and tail note), accepted when the expected residual of the average is -12 dB or lower and at least 12 hits were averaged. They count at half weight; level, stereo, transient, beat-bounded length, gate and retrigger features are excluded and high-frequency features are down-weighted. Tracked-drop columns need at least 3 estimates with a tracked drop.

| style | tracks | drops | estimates | hits averaged | average residual dB | BPM | tail note | first frame above tail st | drop tracked | pitch drop st (tracked) | tau ms (tracked) | settle ms (tracked) | hold ms | tail centroid Hz |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| klaplong | 4 | 7 | 7 | 151 | -18.6 | 160 | F1 | 9.2 | 100% | 14.2 | 56 | 81 | 366 | 282 |
| barrel | 1 | 2 | 3 | 202 | -27.8 | 160 | F#1 | -1.8 | 0% | n/a | n/a | n/a | 356 | 393 |
| krach | 3 | 4 | 4 | 79 | -15.9 | 160 | A1 | 4.2 | 50% | n/a | n/a | n/a | 358 | 571 |
| downtempo | 2 | 2 | 2 | 99 | -19.2 | 90 | F#1 | 9.2 | 50% | n/a | n/a | n/a | 551 | 475 |
| hardtek | 3 | 6 | 7 | 126 | -15.3 | 190 | F#1 | -0.1 | 20% | n/a | n/a | n/a | 306 | 1172 |

### Derived styles

| style | derived from | BPM range | tempo scale |
|---|---|---|---|
| industrial_hardcore | hardcore + industrial | 150 to 200 | n/a |
| speedcore | hardcore | 280 to 320 | 0.517 |
| terrorcore | hardcore | 230 to 260 | 0.633 |

### Clustering and separability

Full kicks of the 28 styles with at least 20 files (6574 files). Leave-one-out nearest-centroid accuracy of the label from each feature space (chance is the weighted share of the largest class).

| space | style accuracy | family accuracy |
|---|---|---|
| handcrafted | 28% | 47% |
| embedding | 24% | 46% |
| combined | 33% | 50% |
| chance | 18% | 39% |

K-means (10 clusters, combined space): family share per cluster, two largest styles.

| cluster | weighted files | adjacent | hardcore | hardstyle | rawstyle | uptempo | largest styles |
|---|---|---|---|---|---|---|---|
| 0 | 614 | 17% | 4% | 41% | 26% | 12% | hardpsy 14%, raw 13% |
| 1 | 1210 | 4% | 7% | 36% | 49% | 3% | euphoric 29%, raw 23% |
| 2 | 692 | 1% | 20% | 8% | 31% | 40% | uptempo 19%, mainstream 17% |
| 3 | 451 | 15% | 30% | 25% | 8% | 21% | uptempo 18%, hardcore 12% |
| 4 | 1882 | 14% | 8% | 15% | 59% | 4% | raw 33%, industrial 10% |
| 5 | 612 | 54% | 7% | 22% | 9% | 8% | hard_techno 53%, hardstyle 16% |
| 6 | 537 | 3% | 0% | 50% | 28% | 18% | hardstyle 47%, uptempo 18% |
| 7 | 215 | 0% | 3% | 20% | 50% | 27% | kloenk_pvc 20%, euphoric 20% |
| 8 | 118 | 0% | 26% | 11% | 47% | 16% | industrial 40%, uptempo 15% |
| 9 | 243 | 2% | 27% | 18% | 25% | 29% | uptempo 21%, raw 21% |

Likely mislabelled files (combined space: much closer to another style's centroid than to their own, margin above 1.0): 1530 of 6574. Share per style:

| style | share flagged |
|---|---|
| hardstyle | 63% |
| uptempo | 59% |
| kloenk_pvc | 46% |
| hardcore | 44% |
| hard_techno | 32% |
| laser | 29% |
| color | 24% |
| millennium | 20% |
| industrial | 19% |
| reverse_bass_techno | 17% |
| uptempo_zaag | 16% |
| schranz | 16% |

Strongest candidates (anonymised): ref_c2cd72a9ce, ref_7628ba8521, ref_7848341fdc, ref_4f07e66097, ref_4c2aa050c2, ref_6c17321a3f, ref_b13118bacc, ref_52f790e149, ref_c60f8a5b25, ref_11e33c0c42, ref_e2fcbd37a2, ref_8f068c85bb, ref_d06bda2aa3, ref_7c0f562efc, ref_355f3d2b6c, ref_ad5e759c8b, ref_cce52b6308, ref_cbb9037005, ref_8e330190bd, ref_949a4e221a.

![PCA of full kicks coloured by family](img/analysis/clusters.png)

### Per style

#### hardstyle

638 full kicks (638 weighted). Hypothesis: Universal anatomy: tok 5 to 15 ms, punch with a fast pitch envelope, tail from C4 to C5 down to F1 to C2 within 100 to 200 ms, then on the key.

![hardstyle: tracked pitch curves and average spectrogram](img/analysis/hardstyle.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -10.9 | -14.6 to -6.1 | -17.9 to -2.5 | 638 |
| true peak dBTP | 0.7 | 0.0 to 2.1 | -1.7 to 3.9 | 638 |
| true peak minus momentary dB | 10.8 | 6.9 to 15.7 | 4.7 to 19.2 | 638 |
| tok length ms | 13.0 | 8.0 to 23.0 | 4.0 to 30.0 | 638 |
| tok contrast dB | 18.5 | 11.5 to 31.1 | 5.1 to 64.4 | 638 |
| punch/tail boundary ms | 65 | 24 to 187 | 14 to 400 | 638 |
| useful length ms | 400 | 155 to 715 | 75 to 2988 | 638 |
| gate hold ms | 155 | 60 to 400 | 30 to 1260 | 638 |
| gate release ms | 70 | 25 to 205 | 5 to 1045 | 638 |
| pitch tracked from ms | 80 | 35 to 130 | 15 to 235 | 419 |
| first tracked frame above tail st | 1.2 | 0.0 to 8.3 | -0.3 to 29.4 | 379 |
| fitted start Hz (extrapolated to onset) | 136 | 56 to 661 | 44 to 3517 | 292 |
| pitch end Hz | 48.6 | 43.0 to 55.7 | 32.3 to 682.0 | 292 |
| pitch time constant ms | 94 | 55 to 156 | 17 to 578 | 292 |
| pitch curvature | 3.00 | 1.62 to 3.00 | 0.80 to 3.00 | 292 |
| pitch settle ms (within 1 st) | 104 | 30 to 157 | 0 to 299 | 292 |
| pitch fit error cents | 14 | 7 to 25 | 3 to 73 | 292 |
| punch centroid Hz | 614 | 213 to 1387 | 94 to 2910 | 638 |
| tail centroid Hz | 197 | 95 to 1003 | 39 to 2218 | 638 |
| tail rolloff 85 % Hz | 220 | 91 to 1140 | 49 to 3911 | 638 |
| tail flatness | 0.000 | 0.000 to 0.003 | 0.000 to 0.010 | 638 |
| harmonic to inharmonic dB | 13.8 | 8.6 to 18.9 | 2.9 to 27.1 | 347 |
| odd/even harmonics dB | +1.2 | -2.2 to +4.5 | -7.2 to +8.2 | 347 |
| harmonics within 30 dB | 8 | 4 to 17 | 2 to 33 | 347 |
| strongest bell Hz | 512 | 305 to 905 | 204 to 3485 | 628 |
| strongest residual resonance Hz | 803 | 480 to 1869 | 240 to 9418 | 622 |
| comb cepstral strength | 5.0 | 3.6 to 8.7 | 2.8 to 30.4 | 638 |
| comb delay ms | 2.58 | 1.42 to 8.54 | 0.94 to 21.56 | 638 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 3.0 | 638 |
| tail AM rate Hz | 9.3 | 5.5 to 17.1 | 4.0 to 64.0 | 465 |
| tail AM depth dB | 2.2 | 0.9 to 5.6 | 0.2 to 11.9 | 465 |
| tail FM rate Hz | 9.8 | 6.0 to 16.4 | 4.0 to 69.7 | 302 |
| tail FM depth cents | 80 | 27 to 261 | 6 to 900 | 302 |
| side/mid dB | -20.7 | -49.6 to -14.6 | -83.9 to -3.8 | 627 |
| side/mid 60 to 120 Hz dB | -32.9 | -54.4 to -22.0 | -117.6 to -6.4 | 627 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 63 | 25 to 200 | 25 to 1008 | 457 |
| tail vs key token cents | +4 | -5 to +8 | -21 to +61 | 57 |

Pitch drop tracked in 36% of the full kicks (100 with a valid fit). Medians of those: tracked from 35 ms at 14.1 st above the tail, fitted start G#3, time constant 72 ms, curvature 1.62, within 1 st of the tail after 143 ms.

Medoids: ref_a179358930, ref_32f0abc451, ref_1b74375be1, ref_81af9e4861, ref_deed3689d2. Outliers: 0.

#### euphoric

574 full kicks (574 weighted). Hypothesis: About 150 BPM, cleaner and warmer, softer front; sine or 909 source, EQ before distortion, resample, pitch the tail only.

![euphoric: tracked pitch curves and average spectrogram](img/analysis/euphoric.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.5 | -5.9 to -2.8 | -7.7 to -0.9 | 574 |
| true peak dBTP | 0.7 | -0.9 to 2.7 | -1.6 to 5.3 | 574 |
| true peak minus momentary dB | 5.5 | 4.5 to 6.5 | 2.7 to 8.3 | 574 |
| tok length ms | 19.0 | 13.0 to 30.0 | 8.0 to 30.0 | 574 |
| tok contrast dB | 10.7 | 5.3 to 17.4 | 2.0 to 19.8 | 574 |
| punch/tail boundary ms | 275 | 150 to 379 | 30 to 480 | 574 |
| useful length ms | 640 | 565 to 775 | 390 to 845 | 574 |
| gate hold ms | 450 | 400 to 550 | 385 to 770 | 574 |
| gate release ms | 140 | 35 to 220 | 5 to 325 | 574 |
| pitch tracked from ms | 115 | 95 to 130 | 20 to 150 | 573 |
| first tracked frame above tail st | 0.1 | -0.2 to 0.7 | -2.1 to 27.9 | 564 |
| fitted start Hz (extrapolated to onset) | 62 | 49 to 125 | 29 to 3718 | 487 |
| pitch end Hz | 57.6 | 46.0 to 67.7 | 36.5 to 103.1 | 487 |
| pitch time constant ms | 101 | 75 to 233 | 7 to 842 | 487 |
| pitch curvature | 3.00 | 2.93 to 3.00 | 0.57 to 3.00 | 487 |
| pitch settle ms (within 1 st) | 95 | 0 to 127 | 0 to 351 | 487 |
| pitch fit error cents | 8 | 5 to 15 | 3 to 78 | 487 |
| punch centroid Hz | 328 | 221 to 522 | 144 to 1254 | 574 |
| tail centroid Hz | 148 | 105 to 237 | 61 to 675 | 574 |
| tail rolloff 85 % Hz | 142 | 86 to 264 | 68 to 1128 | 574 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 574 |
| harmonic to inharmonic dB | 16.4 | 11.6 to 20.9 | 5.2 to 27.7 | 558 |
| odd/even harmonics dB | +2.0 | -0.6 to +4.8 | -4.4 to +8.3 | 558 |
| harmonics within 30 dB | 15 | 10 to 21 | 5 to 43 | 558 |
| strongest bell Hz | 280 | 229 to 353 | 183 to 560 | 574 |
| strongest residual resonance Hz | 574 | 376 to 885 | 182 to 2071 | 571 |
| comb cepstral strength | 5.7 | 4.0 to 9.8 | 3.1 to 18.8 | 574 |
| comb delay ms | 13.65 | 6.90 to 17.31 | 1.38 to 22.92 | 574 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 3.0 | 574 |
| tail AM rate Hz | 9.8 | 6.6 to 13.7 | 4.2 to 23.9 | 528 |
| tail AM depth dB | 1.3 | 0.6 to 3.8 | 0.2 to 7.9 | 528 |
| tail FM rate Hz | 10.2 | 6.6 to 16.6 | 4.0 to 25.4 | 520 |
| tail FM depth cents | 36 | 13 to 235 | 4 to 712 | 520 |
| side/mid dB | -18.4 | -23.0 to -14.8 | -28.4 to -11.1 | 555 |
| side/mid 60 to 120 Hz dB | -29.4 | -38.1 to -23.0 | -46.8 to -12.5 | 555 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 63 | 25 to 159 | 25 to 504 | 551 |
| tail vs key token cents | +4 | -7 to +18 | -39 to +200 | 261 |

Pitch drop tracked in 13% of the full kicks (73 with a valid fit). Medians of those: tracked from 35 ms at 21.1 st above the tail, fitted start A4, time constant 86 ms, curvature 3.00, within 1 st of the tail after 131 ms.

Medoids: ref_8184f97b3c, ref_1a56598a42, ref_3b06872eca, ref_ade02d54df, ref_6b29485f74. Outliers: 1.

#### hardpsy

132 full kicks (132 weighted). Hypothesis: Hardstyle tail in a psytrance 1/16 or triplet pattern, short gated notes.

![hardpsy: tracked pitch curves and average spectrogram](img/analysis/hardpsy.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -5.2 | -6.2 to -4.2 | -8.3 to -1.3 | 132 |
| true peak dBTP | 2.9 | 1.2 to 3.5 | -0.1 to 5.1 | 132 |
| true peak minus momentary dB | 7.9 | 6.8 to 9.2 | 3.4 to 11.0 | 132 |
| tok length ms | 11.0 | 8.0 to 18.0 | 5.0 to 30.0 | 132 |
| tok contrast dB | 24.2 | 17.5 to 45.2 | 9.2 to 63.1 | 132 |
| punch/tail boundary ms | 222 | 185 to 299 | 100 to 344 | 132 |
| useful length ms | 390 | 390 to 478 | 375 to 754 | 132 |
| gate hold ms | 375 | 365 to 390 | 355 to 435 | 132 |
| gate release ms | 20 | 5 to 52 | 5 to 265 | 132 |
| pitch tracked from ms | 125 | 95 to 160 | 30 to 230 | 127 |
| first tracked frame above tail st | 0.5 | 0.0 to 4.0 | -0.3 to 24.3 | 116 |
| fitted start Hz (extrapolated to onset) | 137 | 50 to 2185 | 40 to 3704 | 107 |
| pitch end Hz | 48.7 | 43.7 to 52.5 | 38.2 to 63.7 | 107 |
| pitch time constant ms | 108 | 80 to 157 | 19 to 406 | 107 |
| pitch curvature | 3.00 | 3.00 to 3.00 | 0.58 to 3.00 | 107 |
| pitch settle ms (within 1 st) | 127 | 87 to 182 | 0 to 274 | 107 |
| pitch fit error cents | 17 | 10 to 30 | 6 to 71 | 107 |
| punch centroid Hz | 170 | 129 to 295 | 93 to 575 | 132 |
| tail centroid Hz | 128 | 98 to 188 | 58 to 568 | 132 |
| tail rolloff 85 % Hz | 101 | 75 to 162 | 64 to 551 | 132 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 132 |
| harmonic to inharmonic dB | 11.2 | 8.4 to 14.1 | 4.8 to 17.6 | 115 |
| odd/even harmonics dB | -1.1 | -4.7 to +1.5 | -7.7 to +5.0 | 115 |
| harmonics within 30 dB | 12 | 7 to 20 | 4 to 41 | 115 |
| strongest bell Hz | 396 | 250 to 800 | 184 to 7829 | 132 |
| strongest residual resonance Hz | 530 | 343 to 914 | 190 to 8947 | 132 |
| comb cepstral strength | 7.0 | 4.1 to 12.3 | 3.2 to 21.7 | 132 |
| comb delay ms | 8.12 | 1.82 to 17.15 | 0.96 to 21.95 | 132 |
| secondary onsets | 2.0 | 1.0 to 3.0 | 0.0 to 4.0 | 132 |
| tail AM rate Hz | 11.7 | 10.1 to 14.2 | 5.9 to 21.5 | 91 |
| tail AM depth dB | 5.5 | 3.1 to 7.7 | 1.0 to 12.2 | 91 |
| tail FM rate Hz | 15.6 | 10.7 to 19.6 | 5.8 to 22.9 | 85 |
| tail FM depth cents | 114 | 67 to 282 | 31 to 575 | 85 |
| side/mid dB | -19.4 | -27.0 to -15.0 | -45.2 to -9.9 | 132 |
| side/mid 60 to 120 Hz dB | -38.6 | -48.5 to -30.4 | -74.2 to -21.8 | 132 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 200 | 126 to 318 | 25 to 800 | 123 |
| tail vs key token cents | -8 | -27 to +14 | -36 to +48 | 45 |

Pitch drop tracked in 28% of the full kicks (33 with a valid fit). Medians of those: tracked from 60 ms at 9.9 st above the tail, fitted start G3, time constant 85 ms, curvature 3.00, within 1 st of the tail after 150 ms.

Medoids: ref_909b955149, ref_8de16b5b7a, ref_68f6bd4213, ref_9659ded54c, ref_994cd923ce. Outliers: 0.

#### early_hardstyle

92 full kicks (92 weighted). Hypothesis: About 140 BPM, bouncier and minimal, less distortion.

![early_hardstyle: tracked pitch curves and average spectrogram](img/analysis/early_hardstyle.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -5.5 | -7.2 to -2.5 | -10.4 to -2.0 | 92 |
| true peak dBTP | 0.1 | -0.3 to 0.7 | -1.9 to 1.4 | 92 |
| true peak minus momentary dB | 5.3 | 3.3 to 6.8 | 2.3 to 9.1 | 92 |
| tok length ms | 22.0 | 11.0 to 30.0 | 7.0 to 30.0 | 92 |
| tok contrast dB | 12.1 | 8.7 to 20.4 | 4.2 to 56.9 | 92 |
| punch/tail boundary ms | 140 | 63 to 270 | 30 to 465 | 92 |
| useful length ms | 827 | 800 to 1818 | 624 to 2431 | 92 |
| gate hold ms | 650 | 495 to 890 | 333 to 1395 | 92 |
| gate release ms | 288 | 132 to 578 | 65 to 1094 | 92 |
| pitch tracked from ms | 92 | 50 to 112 | 20 to 159 | 92 |
| first tracked frame above tail st | 1.3 | 0.5 to 6.3 | -0.2 to 17.9 | 92 |
| fitted start Hz (extrapolated to onset) | 83 | 55 to 481 | 42 to 3316 | 90 |
| pitch end Hz | 48.5 | 44.4 to 51.0 | 41.1 to 55.3 | 90 |
| pitch time constant ms | 71 | 38 to 129 | 7 to 1000 | 90 |
| pitch curvature | 1.87 | 0.97 to 3.00 | 0.32 to 3.00 | 90 |
| pitch settle ms (within 1 st) | 94 | 54 to 167 | 0 to 235 | 90 |
| pitch fit error cents | 14 | 7 to 21 | 4 to 33 | 90 |
| punch centroid Hz | 204 | 132 to 489 | 94 to 1141 | 92 |
| tail centroid Hz | 73 | 56 to 98 | 45 to 134 | 92 |
| tail rolloff 85 % Hz | 86 | 70 to 137 | 48 to 192 | 92 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.000 | 92 |
| harmonic to inharmonic dB | 22.3 | 16.8 to 27.4 | 9.1 to 32.5 | 92 |
| odd/even harmonics dB | +3.7 | -1.8 to +9.0 | -9.7 to +15.6 | 92 |
| harmonics within 30 dB | 6 | 4 to 8 | 2 to 20 | 92 |
| strongest bell Hz | 258 | 225 to 319 | 186 to 509 | 92 |
| strongest residual resonance Hz | 522 | 363 to 891 | 281 to 6791 | 90 |
| comb cepstral strength | 5.5 | 3.6 to 10.7 | 2.9 to 30.2 | 92 |
| comb delay ms | 9.55 | 2.28 to 18.59 | 1.07 to 21.82 | 92 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 3.9 | 92 |
| tail AM rate Hz | 5.9 | 4.2 to 8.7 | 4.0 to 17.6 | 91 |
| tail AM depth dB | 0.4 | 0.2 to 1.0 | 0.1 to 3.0 | 91 |
| tail FM rate Hz | 8.1 | 5.4 to 14.7 | 4.0 to 20.5 | 91 |
| tail FM depth cents | 11 | 6 to 26 | 3 to 81 | 91 |
| side/mid dB | -41.1 | -55.9 to -24.8 | -90.1 to -15.0 | 90 |
| side/mid 60 to 120 Hz dB | -30.1 | -48.8 to -23.3 | -94.4 to -14.1 | 90 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 63 | 25 to 1319 | 47 |
| tail vs key token cents | -12 | -34 to -1 | -98 to +10 | 33 |

Pitch drop tracked in 34% of the full kicks (31 with a valid fit). Medians of those: tracked from 35 ms at 10.9 st above the tail, fitted start D3, time constant 50 ms, curvature 1.45, within 1 st of the tail after 141 ms.

Medoids: ref_33abb631a8, ref_84fe706670, ref_e71b07d525, ref_897d1dd722, ref_6e939f855d. Outliers: 0.

#### laser

92 full kicks (92 weighted). Hypothesis: Like mid-intro with a more linear pitch envelope; open pitch decay; allpass dispersion around 380 Hz.

![laser: tracked pitch curves and average spectrogram](img/analysis/laser.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -8.4 | -10.8 to -4.6 | -14.1 to 0.1 | 92 |
| true peak dBTP | 0.7 | 0.1 to 2.8 | -0.1 to 5.1 | 92 |
| true peak minus momentary dB | 9.3 | 5.8 to 12.1 | 3.4 to 15.8 | 92 |
| tok length ms | 28.0 | 13.0 to 30.0 | 6.1 to 30.0 | 92 |
| tok contrast dB | 17.8 | 4.5 to 41.8 | -0.5 to 59.8 | 92 |
| punch/tail boundary ms | 76 | 37 to 255 | 24 to 450 | 92 |
| useful length ms | 550 | 249 to 808 | 60 to 1525 | 92 |
| gate hold ms | 260 | 108 to 390 | 35 to 584 | 92 |
| gate release ms | 165 | 35 to 412 | 15 to 1000 | 92 |
| pitch tracked from ms | 50 | 35 to 185 | 30 to 257 | 46 |
| first tracked frame above tail st | 26.8 | 0.0 to 35.0 | -3.3 to 45.4 | 38 |
| fitted start Hz (extrapolated to onset) | 360 | 52 to 1137 | 21 to 2979 | 25 |
| pitch end Hz | 44.3 | 40.3 to 49.5 | 32.5 to 116.1 | 25 |
| pitch time constant ms | 152 | 108 to 198 | 34 to 589 | 25 |
| pitch curvature | 2.32 | 1.02 to 3.00 | 0.68 to 3.00 | 25 |
| pitch settle ms (within 1 st) | 301 | 221 to 437 | 24 to 562 | 25 |
| pitch fit error cents | 29 | 11 to 44 | 6 to 495 | 25 |
| punch centroid Hz | 786 | 426 to 1767 | 96 to 4730 | 92 |
| tail centroid Hz | 272 | 100 to 1224 | 47 to 3353 | 92 |
| tail rolloff 85 % Hz | 301 | 110 to 1813 | 50 to 5759 | 92 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.010 | 92 |
| harmonic to inharmonic dB | 9.1 | 6.8 to 16.9 | 3.7 to 25.5 | 37 |
| odd/even harmonics dB | -1.3 | -11.0 to +3.6 | -16.6 to +9.7 | 37 |
| harmonics within 30 dB | 2 | 1 to 4 | 1 to 57 | 37 |
| strongest bell Hz | 527 | 400 to 1495 | 251 to 9049 | 89 |
| strongest residual resonance Hz | 961 | 457 to 2701 | 287 to 11051 | 90 |
| comb cepstral strength | 5.4 | 3.5 to 9.1 | 2.9 to 44.1 | 92 |
| comb delay ms | 3.32 | 1.49 to 10.14 | 0.83 to 21.03 | 92 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 92 |
| tail AM rate Hz | 11.2 | 6.6 to 17.1 | 4.0 to 32.4 | 66 |
| tail AM depth dB | 1.9 | 1.0 to 5.4 | 0.3 to 10.6 | 66 |
| tail FM rate Hz | 9.3 | 6.0 to 11.6 | 4.9 to 17.6 | 31 |
| tail FM depth cents | 308 | 76 to 398 | 39 to 538 | 31 |
| side/mid dB | -51.6 | -69.5 to -30.7 | -77.3 to -6.4 | 91 |
| side/mid 60 to 120 Hz dB | -39.1 | -75.4 to -32.0 | -116.4 to -19.5 | 91 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 159 | 75 to 268 | 25 to 803 | 41 |

Pitch drop tracked in 71% of the full kicks (13 with a valid fit). Medians of those: tracked from 40 ms at 31.2 st above the tail, fitted start F5, time constant 139 ms, curvature 1.02, within 1 st of the tail after 421 ms.

Medoids: ref_2f6b9e8467, ref_37d8d437f6, ref_0999370350, ref_616a169bc2, ref_e3da296bc1. Outliers: 0.

#### reverse_bass

85 full kicks (85 weighted). Hypothesis: Kick on the beat, woofy offbeat bass; saw or square, low-pass 250 to 400 Hz, distortion before the filter, mono.

![reverse_bass: tracked pitch curves and average spectrogram](img/analysis/reverse_bass.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.9 | -4.8 to -3.2 | -6.2 to -1.6 | 85 |
| true peak dBTP | 2.6 | 1.5 to 3.4 | 0.3 to 4.9 | 85 |
| true peak minus momentary dB | 6.9 | 5.2 to 7.6 | 3.8 to 9.0 | 85 |
| tok length ms | 9.0 | 6.0 to 11.2 | 4.0 to 25.8 | 85 |
| tok contrast dB | 36.5 | 23.7 to 47.4 | 13.4 to 74.6 | 85 |
| punch/tail boundary ms | 209 | 172 to 229 | 40 to 370 | 85 |
| useful length ms | 390 | 390 to 390 | 390 to 464 | 85 |
| gate hold ms | 390 | 385 to 390 | 351 to 409 | 85 |
| gate release ms | 5 | 5 to 6 | 5 to 66 | 85 |
| pitch tracked from ms | 105 | 40 to 172 | 20 to 221 | 85 |
| first tracked frame above tail st | 0.8 | -0.1 to 13.7 | -0.6 to 21.8 | 84 |
| fitted start Hz (extrapolated to onset) | 131 | 48 to 288 | 26 to 3232 | 79 |
| pitch end Hz | 49.4 | 43.3 to 55.2 | 39.0 to 65.1 | 79 |
| pitch time constant ms | 94 | 68 to 134 | 11 to 391 | 79 |
| pitch curvature | 3.00 | 1.83 to 3.00 | 0.71 to 3.00 | 79 |
| pitch settle ms (within 1 st) | 135 | 89 to 167 | 0 to 224 | 79 |
| pitch fit error cents | 15 | 6 to 38 | 3 to 80 | 79 |
| punch centroid Hz | 133 | 111 to 188 | 80 to 757 | 85 |
| tail centroid Hz | 147 | 93 to 214 | 64 to 441 | 85 |
| tail rolloff 85 % Hz | 80 | 70 to 146 | 52 to 654 | 85 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 85 |
| harmonic to inharmonic dB | 15.9 | 13.2 to 18.1 | 7.3 to 21.4 | 83 |
| odd/even harmonics dB | +0.9 | -1.3 to +3.4 | -5.5 to +7.2 | 83 |
| harmonics within 30 dB | 14 | 9 to 21 | 5 to 34 | 83 |
| strongest bell Hz | 258 | 220 to 403 | 176 to 689 | 85 |
| strongest residual resonance Hz | 650 | 404 to 902 | 261 to 4033 | 85 |
| comb cepstral strength | 7.5 | 4.7 to 14.2 | 3.6 to 31.8 | 85 |
| comb delay ms | 17.38 | 8.88 to 20.52 | 0.95 to 23.23 | 85 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 4.0 | 85 |
| tail AM rate Hz | 11.2 | 10.2 to 12.7 | 6.3 to 16.0 | 75 |
| tail AM depth dB | 3.2 | 2.4 to 3.9 | 0.7 to 5.8 | 75 |
| tail FM rate Hz | 12.2 | 10.7 to 15.6 | 6.7 to 22.3 | 75 |
| tail FM depth cents | 57 | 39 to 100 | 14 to 256 | 75 |
| side/mid dB | -21.5 | -27.5 to -17.1 | -34.8 to -13.4 | 85 |
| side/mid 60 to 120 Hz dB | -37.2 | -47.8 to -26.8 | -60.3 to -20.5 | 85 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 200 | 100 to 252 | 25 to 635 | 84 |
| tail vs key token cents | +3 | -2 to +14 | -46 to +62 | 36 |

Pitch drop tracked in 45% of the full kicks (37 with a valid fit). Medians of those: tracked from 40 ms at 14.2 st above the tail, fitted start D#3, time constant 82 ms, curvature 2.60, within 1 st of the tail after 141 ms.

Medoids: ref_9f501dde69, ref_b6dc009968, ref_76ddbd7127, ref_450adeaf78, ref_5cc3026643. Outliers: 0.

#### mid_intro

32 full kicks (32 weighted). Hypothesis: Punch only: sine through a very fast pitch envelope; some use a saw tail.

![mid_intro: tracked pitch curves and average spectrogram](img/analysis/mid_intro.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.1 | -4.7 to -3.2 | -5.3 to -2.0 | 32 |
| true peak dBTP | 3.3 | 2.1 to 4.1 | 0.9 to 5.4 | 32 |
| true peak minus momentary dB | 6.9 | 5.9 to 8.5 | 4.1 to 9.6 | 32 |
| tok length ms | 10.5 | 7.0 to 14.0 | 4.1 to 21.9 | 32 |
| tok contrast dB | 35.8 | 24.4 to 59.1 | 12.5 to 66.6 | 32 |
| punch/tail boundary ms | 167 | 69 to 220 | 32 to 360 | 32 |
| useful length ms | 390 | 390 to 390 | 390 to 1352 | 32 |
| gate hold ms | 385 | 375 to 390 | 345 to 408 | 32 |
| gate release ms | 5 | 5 to 15 | 5 to 667 | 32 |
| pitch tracked from ms | 95 | 46 to 151 | 20 to 250 | 31 |
| first tracked frame above tail st | 1.2 | -0.0 to 7.4 | -0.4 to 26.6 | 29 |
| fitted start Hz (extrapolated to onset) | 137 | 49 to 418 | 41 to 3585 | 24 |
| pitch end Hz | 52.8 | 47.5 to 55.0 | 40.3 to 66.5 | 24 |
| pitch time constant ms | 101 | 65 to 147 | 40 to 568 | 24 |
| pitch curvature | 3.00 | 2.07 to 3.00 | 0.72 to 3.00 | 24 |
| pitch settle ms (within 1 st) | 147 | 57 to 176 | 0 to 276 | 24 |
| pitch fit error cents | 26 | 7 to 50 | 2 to 73 | 24 |
| punch centroid Hz | 258 | 174 to 349 | 86 to 1034 | 32 |
| tail centroid Hz | 208 | 123 to 443 | 51 to 824 | 32 |
| tail rolloff 85 % Hz | 91 | 71 to 243 | 69 to 1295 | 32 |
| tail flatness | 0.001 | 0.000 to 0.002 | 0.000 to 0.005 | 32 |
| harmonic to inharmonic dB | 17.5 | 14.2 to 21.6 | 8.0 to 26.4 | 29 |
| odd/even harmonics dB | +2.4 | -0.9 to +4.0 | -3.2 to +10.2 | 29 |
| harmonics within 30 dB | 19 | 9 to 33 | 2 to 60 | 29 |
| strongest bell Hz | 310 | 256 to 505 | 191 to 1122 | 32 |
| strongest residual resonance Hz | 902 | 560 to 1307 | 260 to 8136 | 32 |
| comb cepstral strength | 8.5 | 4.5 to 21.2 | 3.2 to 52.0 | 32 |
| comb delay ms | 17.18 | 2.99 to 18.72 | 0.75 to 22.81 | 32 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 3.9 | 32 |
| tail AM rate Hz | 10.2 | 6.6 to 15.6 | 5.8 to 23.5 | 28 |
| tail AM depth dB | 2.4 | 1.2 to 2.9 | 0.2 to 4.7 | 28 |
| tail FM rate Hz | 16.4 | 7.3 to 20.0 | 5.8 to 22.9 | 26 |
| tail FM depth cents | 37 | 21 to 99 | 5 to 216 | 26 |
| side/mid dB | -20.1 | -25.3 to -16.8 | -30.6 to -11.9 | 32 |
| side/mid 60 to 120 Hz dB | -35.4 | -43.2 to -24.6 | -48.8 to -12.4 | 32 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 179 | 44 to 318 | 25 to 770 | 32 |
| tail vs key token cents | +2 | +1 to +5 | -3 to +16 | 6 |

Pitch drop tracked in 38% of the full kicks (10 with a valid fit). Medians of those: tracked from 38 ms at 16.5 st above the tail, fitted start A3, time constant 84 ms, curvature 2.24, within 1 st of the tail after 169 ms.

Medoids: ref_b2ec7973f7, ref_353a28ddcb, ref_a763e48749, ref_bf02b4d3d3, ref_a189048eff. Outliers: 0.

#### screech

No samples. Brief-only by request: screech kicks are not measured. Hypothesis kept from BRIEF 4: Kick pushed into a tonal scream: peak EQ 400 to 1000 Hz, heavy distortion or resonant band-pass, reverb.

#### raw

1161 full kicks (1161 weighted). Hypothesis: Heavier distortion, long dissonant tails, growl; triangle or sine tail, boost around 400 to 500 Hz before distortion, growl band-pass 300 to 900 Hz, diode punch, static flanger, upward multiband, side-mono bus.

![raw: tracked pitch curves and average spectrogram](img/analysis/raw.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.0 | -4.5 to -1.6 | -11.5 to 0.8 | 1161 |
| true peak dBTP | 3.6 | 1.0 to 5.1 | -0.2 to 6.7 | 1161 |
| true peak minus momentary dB | 6.5 | 5.0 to 8.3 | 3.0 to 11.1 | 1161 |
| tok length ms | 28.0 | 13.0 to 30.0 | 7.0 to 30.0 | 1161 |
| tok contrast dB | 9.5 | 5.9 to 13.0 | 0.6 to 20.4 | 1160 |
| punch/tail boundary ms | 250 | 169 to 364 | 30 to 463 | 1161 |
| useful length ms | 455 | 395 to 760 | 385 to 2050 | 1161 |
| gate hold ms | 400 | 390 to 510 | 370 to 1142 | 1161 |
| gate release ms | 35 | 5 to 130 | 5 to 672 | 1161 |
| pitch tracked from ms | 135 | 110 to 160 | 30 to 305 | 1049 |
| first tracked frame above tail st | 0.3 | -0.0 to 1.3 | -0.7 to 23.4 | 865 |
| fitted start Hz (extrapolated to onset) | 65 | 49 to 444 | 29 to 3432 | 755 |
| pitch end Hz | 49.3 | 44.0 to 55.0 | 40.7 to 178.2 | 755 |
| pitch time constant ms | 124 | 88 to 202 | 17 to 644 | 755 |
| pitch curvature | 3.00 | 2.95 to 3.00 | 0.74 to 3.00 | 755 |
| pitch settle ms (within 1 st) | 125 | 0 to 167 | 0 to 283 | 755 |
| pitch fit error cents | 12 | 7 to 21 | 4 to 115 | 755 |
| punch centroid Hz | 428 | 253 to 743 | 138 to 1831 | 1160 |
| tail centroid Hz | 141 | 85 to 292 | 48 to 1350 | 1161 |
| tail rolloff 85 % Hz | 99 | 70 to 379 | 48 to 2197 | 1161 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.008 | 1161 |
| harmonic to inharmonic dB | 15.1 | 11.5 to 19.0 | 6.4 to 24.1 | 828 |
| odd/even harmonics dB | +4.4 | +0.6 to +7.4 | -5.1 to +12.2 | 828 |
| harmonics within 30 dB | 10 | 6 to 17 | 3 to 47 | 828 |
| strongest bell Hz | 366 | 256 to 672 | 199 to 1673 | 1161 |
| strongest residual resonance Hz | 656 | 445 to 1031 | 234 to 3904 | 1148 |
| comb cepstral strength | 4.5 | 3.5 to 7.2 | 2.8 to 17.6 | 1161 |
| comb delay ms | 7.52 | 1.94 to 15.27 | 1.06 to 22.90 | 1161 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 3.0 | 1161 |
| tail AM rate Hz | 10.7 | 7.3 to 16.6 | 4.0 to 31.7 | 915 |
| tail AM depth dB | 2.0 | 0.8 to 3.6 | 0.4 to 7.8 | 915 |
| tail FM rate Hz | 12.2 | 8.3 to 17.6 | 4.2 to 26.4 | 732 |
| tail FM depth cents | 49 | 24 to 140 | 7 to 483 | 732 |
| side/mid dB | -16.2 | -20.7 to -12.4 | -31.9 to -5.6 | 1148 |
| side/mid 60 to 120 Hz dB | -25.5 | -35.2 to -17.2 | -48.6 to -5.0 | 1148 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 50 | 25 to 200 | 25 to 400 | 1105 |
| tail vs key token cents | +1 | -7 to +19 | -30 to +207 | 139 |

Pitch drop tracked in 17% of the full kicks (125 with a valid fit). Medians of those: tracked from 85 ms at 7.9 st above the tail, fitted start A4, time constant 100 ms, curvature 3.00, within 1 st of the tail after 170 ms.

Medoids: ref_1989bc7401, ref_d080323314, ref_65ef86c74f, ref_1be461bbaf, ref_fec007c50b. Outliers: 0.

#### industrial

540 full kicks (540 weighted). Hypothesis: Mechanical, noisy, blunt punch and late rumble; static phaser and a 12 dB cut near 300 Hz (hollowing), two distortions, wavefolder.

![industrial: tracked pitch curves and average spectrogram](img/analysis/industrial.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.1 | -9.2 to -0.8 | -14.1 to 0.4 | 540 |
| true peak dBTP | 1.4 | -0.2 to 4.5 | -5.2 to 6.1 | 540 |
| true peak minus momentary dB | 5.7 | 4.0 to 7.2 | 2.3 to 14.1 | 540 |
| tok length ms | 30.0 | 15.0 to 30.0 | 6.5 to 30.0 | 540 |
| tok contrast dB | 8.3 | 5.0 to 14.1 | 1.5 to 48.5 | 540 |
| punch/tail boundary ms | 276 | 165 to 370 | 14 to 454 | 540 |
| useful length ms | 525 | 400 to 1495 | 85 to 3000 | 540 |
| gate hold ms | 400 | 380 to 660 | 45 to 2938 | 540 |
| gate release ms | 55 | 30 to 315 | 5 to 1270 | 540 |
| pitch tracked from ms | 150 | 70 to 225 | 25 to 350 | 423 |
| first tracked frame above tail st | 0.9 | -0.0 to 11.2 | -1.0 to 41.2 | 305 |
| fitted start Hz (extrapolated to onset) | 86 | 46 to 539 | 26 to 3330 | 268 |
| pitch end Hz | 48.1 | 43.2 to 52.4 | 39.4 to 63.1 | 268 |
| pitch time constant ms | 136 | 84 to 237 | 32 to 553 | 268 |
| pitch curvature | 3.00 | 2.13 to 3.00 | 1.12 to 3.00 | 268 |
| pitch settle ms (within 1 st) | 169 | 81 to 242 | 0 to 428 | 268 |
| pitch fit error cents | 24 | 12 to 45 | 4 to 264 | 268 |
| punch centroid Hz | 402 | 258 to 669 | 92 to 1228 | 540 |
| tail centroid Hz | 204 | 100 to 424 | 58 to 970 | 540 |
| tail rolloff 85 % Hz | 254 | 103 to 646 | 62 to 1414 | 540 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.003 | 540 |
| harmonic to inharmonic dB | 9.7 | 6.6 to 13.7 | 3.7 to 22.5 | 272 |
| odd/even harmonics dB | +1.6 | -0.5 to +4.9 | -6.1 to +10.6 | 272 |
| harmonics within 30 dB | 14 | 4 to 26 | 2 to 62 | 272 |
| strongest bell Hz | 556 | 396 to 909 | 246 to 4026 | 535 |
| strongest residual resonance Hz | 680 | 444 to 1573 | 217 to 7641 | 537 |
| comb cepstral strength | 3.8 | 3.2 to 6.1 | 2.7 to 16.0 | 540 |
| comb delay ms | 4.29 | 1.79 to 10.68 | 1.01 to 19.94 | 540 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 7.0 | 540 |
| tail AM rate Hz | 11.2 | 6.8 to 18.1 | 4.1 to 32.1 | 411 |
| tail AM depth dB | 2.2 | 1.1 to 5.1 | 0.5 to 13.9 | 411 |
| tail FM rate Hz | 11.1 | 7.2 to 15.4 | 4.7 to 22.9 | 252 |
| tail FM depth cents | 130 | 48 to 285 | 13 to 578 | 252 |
| side/mid dB | -12.1 | -23.5 to -6.7 | -54.0 to -3.1 | 535 |
| side/mid 60 to 120 Hz dB | -22.6 | -35.8 to -13.8 | -59.5 to -3.5 | 535 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 126 | 25 to 821 | 468 |
| tail vs key token cents | +9 | -5 to +35 | -309 to +212 | 32 |

Pitch drop tracked in 35% of the full kicks (89 with a valid fit). Medians of those: tracked from 35 ms at 21.4 st above the tail, fitted start F4, time constant 94 ms, curvature 3.00, within 1 st of the tail after 167 ms.

Medoids: ref_d720d7286b, ref_57668a1fe7, ref_4fbd93a5f2, ref_5015758aa3, ref_26c15c5c82. Outliers: 0.

#### gated

304 full kicks (304 weighted). Hypothesis: No pitched tail; rumble under a wide atonal punch with an abrupt cut; 100 % wet reverb gated by gain, hard clip.

![gated: tracked pitch curves and average spectrogram](img/analysis/gated.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.2 | -6.1 to -3.2 | -10.8 to -1.3 | 304 |
| true peak dBTP | 2.3 | 0.7 to 3.3 | -0.4 to 4.8 | 304 |
| true peak minus momentary dB | 6.8 | 5.3 to 8.1 | 4.0 to 10.0 | 304 |
| tok length ms | 21.0 | 13.0 to 30.0 | 6.0 to 30.0 | 304 |
| tok contrast dB | 11.2 | 8.3 to 14.9 | 3.8 to 31.8 | 304 |
| punch/tail boundary ms | 265 | 179 to 379 | 30 to 450 | 304 |
| useful length ms | 520 | 400 to 755 | 390 to 1550 | 304 |
| gate hold ms | 400 | 390 to 510 | 354 to 1344 | 304 |
| gate release ms | 60 | 10 to 182 | 5 to 1110 | 304 |
| pitch tracked from ms | 140 | 89 to 175 | 29 to 285 | 285 |
| first tracked frame above tail st | 3.4 | 0.0 to 9.4 | -47.9 to 32.4 | 215 |
| fitted start Hz (extrapolated to onset) | 155 | 72 to 571 | 46 to 3108 | 152 |
| pitch end Hz | 47.7 | 43.4 to 53.9 | 37.5 to 834.3 | 152 |
| pitch time constant ms | 123 | 81 to 203 | 1 to 324 | 152 |
| pitch curvature | 3.00 | 1.92 to 3.00 | 0.96 to 3.00 | 152 |
| pitch settle ms (within 1 st) | 213 | 142 to 304 | 0 to 442 | 152 |
| pitch fit error cents | 39 | 20 to 97 | 6 to 2175 | 152 |
| punch centroid Hz | 252 | 159 to 410 | 99 to 1684 | 304 |
| tail centroid Hz | 180 | 89 to 431 | 59 to 1563 | 304 |
| tail rolloff 85 % Hz | 137 | 74 to 600 | 60 to 2310 | 304 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.002 | 304 |
| harmonic to inharmonic dB | 13.2 | 10.3 to 15.8 | 5.9 to 21.2 | 200 |
| odd/even harmonics dB | +0.6 | -2.6 to +3.5 | -12.3 to +10.1 | 200 |
| harmonics within 30 dB | 6 | 4 to 10 | 2 to 23 | 200 |
| strongest bell Hz | 568 | 367 to 982 | 250 to 2760 | 304 |
| strongest residual resonance Hz | 873 | 539 to 1408 | 264 to 5297 | 297 |
| comb cepstral strength | 3.8 | 3.1 to 4.9 | 2.7 to 10.3 | 304 |
| comb delay ms | 3.18 | 1.56 to 8.84 | 0.79 to 20.42 | 304 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 304 |
| tail AM rate Hz | 12.1 | 8.8 to 17.6 | 4.8 to 70.3 | 254 |
| tail AM depth dB | 2.8 | 1.6 to 4.3 | 0.3 to 8.1 | 254 |
| tail FM rate Hz | 12.7 | 9.3 to 18.1 | 5.6 to 81.5 | 188 |
| tail FM depth cents | 105 | 47 to 223 | 16 to 612 | 188 |
| side/mid dB | -16.2 | -20.9 to -10.0 | -30.8 to -3.8 | 288 |
| side/mid 60 to 120 Hz dB | -32.0 | -40.9 to -22.7 | -54.3 to -9.4 | 288 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 126 | 25 to 252 | 25 to 447 | 281 |
| tail vs key token cents | -19 | -47 to +9 | -337 to +166 | 12 |

Pitch drop tracked in 53% of the full kicks (71 with a valid fit). Medians of those: tracked from 110 ms at 9.9 st above the tail, fitted start E3, time constant 130 ms, curvature 2.33, within 1 st of the tail after 256 ms.

Medoids: ref_e6b81ca5dd, ref_364aff6c3c, ref_7fb9c2c5f9, ref_2d0982b148, ref_eaef6e0d8a. Outliers: 1.

#### tonal

224 full kicks (224 weighted). Hypothesis: Tonality, less noise, rumblier bass: static phaser, sine and half-sine shapers, resonator bank tuned to the note.

![tonal: tracked pitch curves and average spectrogram](img/analysis/tonal.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -7.3 | -8.0 to -6.5 | -10.6 to -4.9 | 224 |
| true peak dBTP | 1.4 | 0.3 to 2.2 | 0.0 to 3.8 | 224 |
| true peak minus momentary dB | 8.9 | 7.9 to 9.6 | 6.1 to 11.1 | 224 |
| tok length ms | 14.0 | 10.0 to 28.0 | 6.0 to 30.0 | 224 |
| tok contrast dB | 12.9 | 10.4 to 15.3 | 7.2 to 21.6 | 224 |
| punch/tail boundary ms | 196 | 160 to 245 | 23 to 396 | 224 |
| useful length ms | 640 | 400 to 718 | 400 to 800 | 224 |
| gate hold ms | 505 | 400 to 575 | 395 to 686 | 224 |
| gate release ms | 60 | 5 to 102 | 5 to 150 | 224 |
| pitch tracked from ms | 155 | 135 to 170 | 25 to 190 | 222 |
| first tracked frame above tail st | 0.1 | -0.2 to 0.7 | -0.5 to 38.9 | 222 |
| fitted start Hz (extrapolated to onset) | 52 | 44 to 785 | 23 to 3323 | 198 |
| pitch end Hz | 46.4 | 43.7 to 51.9 | 41.2 to 55.2 | 198 |
| pitch time constant ms | 119 | 98 to 169 | 27 to 975 | 198 |
| pitch curvature | 3.00 | 3.00 to 3.00 | 0.85 to 3.00 | 198 |
| pitch settle ms (within 1 st) | 136 | 60 to 167 | 0 to 281 | 198 |
| pitch fit error cents | 7 | 4 to 12 | 2 to 65 | 198 |
| punch centroid Hz | 461 | 285 to 690 | 127 to 1440 | 224 |
| tail centroid Hz | 195 | 132 to 279 | 60 to 471 | 224 |
| tail rolloff 85 % Hz | 74 | 70 to 152 | 54 to 460 | 224 |
| tail flatness | 0.001 | 0.000 to 0.001 | 0.000 to 0.002 | 224 |
| harmonic to inharmonic dB | 16.0 | 13.1 to 20.0 | 10.0 to 29.6 | 220 |
| odd/even harmonics dB | +2.8 | +0.6 to +5.2 | -2.6 to +8.8 | 220 |
| harmonics within 30 dB | 8 | 4 to 17 | 3 to 32 | 220 |
| strongest bell Hz | 246 | 211 to 368 | 176 to 790 | 224 |
| strongest residual resonance Hz | 504 | 328 to 750 | 186 to 1696 | 219 |
| comb cepstral strength | 4.6 | 3.6 to 6.2 | 2.8 to 15.9 | 224 |
| comb delay ms | 11.93 | 3.30 to 21.21 | 1.23 to 24.15 | 224 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 2.0 | 224 |
| tail AM rate Hz | 8.3 | 5.6 to 10.7 | 4.2 to 16.5 | 212 |
| tail AM depth dB | 0.6 | 0.4 to 2.6 | 0.2 to 4.0 | 212 |
| tail FM rate Hz | 9.8 | 6.3 to 16.6 | 4.3 to 20.5 | 210 |
| tail FM depth cents | 14 | 7 to 39 | 3 to 174 | 210 |
| side/mid dB | -19.6 | -24.5 to -17.4 | -36.6 to -13.0 | 222 |
| side/mid 60 to 120 Hz dB | -35.2 | -44.9 to -26.8 | -63.4 to -18.0 | 222 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 200 | 100 to 318 | 25 to 504 | 213 |
| tail vs key token cents | +2 | -0 to +5 | -4 to +11 | 77 |

Pitch drop tracked in 16% of the full kicks (35 with a valid fit). Medians of those: tracked from 75 ms at 38.1 st above the tail, fitted start C#6, time constant 111 ms, curvature 3.00, within 1 st of the tail after 176 ms.

Medoids: ref_9c1fd29ff7, ref_afdc64cc8e, ref_3c899efcf5, ref_848dcddde0, ref_c7742f5ac0. Outliers: 6.

#### zaag

123 full kicks (123 weighted). Hypothesis: Saturated saw tail, often no transient; saw or looped own render, hard distortion, 15 to 20 narrow bells hunting harmonics, mono below 200 Hz.

![zaag: tracked pitch curves and average spectrogram](img/analysis/zaag.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -2.3 | -3.2 to -1.6 | -9.1 to -0.1 | 123 |
| true peak dBTP | 2.2 | 1.6 to 3.4 | 0.8 to 4.9 | 123 |
| true peak minus momentary dB | 4.7 | 3.6 to 6.6 | 2.5 to 8.1 | 123 |
| tok length ms | 11.0 | 6.0 to 21.0 | 4.7 to 30.0 | 123 |
| tok contrast dB | 9.6 | 4.7 to 15.1 | 1.7 to 37.8 | 123 |
| punch/tail boundary ms | 169 | 52 to 269 | 19 to 384 | 123 |
| useful length ms | 390 | 390 to 400 | 390 to 750 | 123 |
| gate hold ms | 390 | 390 to 400 | 380 to 649 | 123 |
| gate release ms | 5 | 5 to 5 | 5 to 100 | 123 |
| pitch tracked from ms | 45 | 30 to 75 | 15 to 110 | 122 |
| first tracked frame above tail st | -0.1 | -0.5 to 0.2 | -1.2 to 1.2 | 118 |
| fitted start Hz (extrapolated to onset) | 48 | 44 to 53 | 32 to 66 | 112 |
| pitch end Hz | 48.9 | 43.7 to 52.2 | 41.0 to 59.0 | 112 |
| pitch time constant ms | 104 | 57 to 162 | 28 to 309 | 112 |
| pitch curvature | 3.00 | 3.00 to 3.00 | 0.80 to 3.00 | 112 |
| pitch settle ms (within 1 st) | 0 | 0 to 37 | 0 to 91 | 112 |
| pitch fit error cents | 10 | 5 to 15 | 3 to 28 | 112 |
| punch centroid Hz | 321 | 208 to 533 | 140 to 1842 | 123 |
| tail centroid Hz | 296 | 186 to 493 | 136 to 1267 | 123 |
| tail rolloff 85 % Hz | 246 | 86 to 594 | 64 to 1891 | 123 |
| tail flatness | 0.004 | 0.002 to 0.008 | 0.001 to 0.021 | 123 |
| harmonic to inharmonic dB | 15.3 | 11.9 to 18.8 | 6.6 to 24.6 | 113 |
| odd/even harmonics dB | +1.8 | -1.1 to +4.2 | -4.5 to +10.1 | 113 |
| harmonics within 30 dB | 20 | 13 to 32 | 5 to 59 | 113 |
| strongest bell Hz | 410 | 276 to 558 | 211 to 1160 | 123 |
| strongest residual resonance Hz | 727 | 539 to 1096 | 310 to 3125 | 122 |
| comb cepstral strength | 17.6 | 10.9 to 23.2 | 5.8 to 35.9 | 123 |
| comb delay ms | 19.27 | 18.17 to 22.90 | 1.60 to 24.27 | 123 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 3.0 | 123 |
| tail AM rate Hz | 8.1 | 5.9 to 12.2 | 5.4 to 19.0 | 101 |
| tail AM depth dB | 2.4 | 1.6 to 3.4 | 0.3 to 5.8 | 101 |
| tail FM rate Hz | 10.2 | 6.2 to 17.5 | 5.5 to 22.2 | 99 |
| tail FM depth cents | 44 | 27 to 67 | 10 to 181 | 99 |
| side/mid dB | -19.8 | -28.0 to -13.2 | -32.4 to -8.5 | 123 |
| side/mid 60 to 120 Hz dB | -16.6 | -35.1 to -6.9 | -52.9 to -1.0 | 123 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 32 | 25 to 252 | 25 to 504 | 123 |
| tail vs key token cents | -0 | -6 to +5 | -20 to +20 | 40 |

Pitch drop tracked in 2% of the full kicks (too few for statistics).

Medoids: ref_b57186612c, ref_16cbcf2b34, ref_4463f28207, ref_d70a185b93, ref_c2faf0c0b4. Outliers: 0.

#### kloenk_pvc

120 full kicks (120 weighted). Hypothesis: Monotone bassy plastic-pipe punch plus a gated rumble tail pitched to key; static saw punch, diode, bass flanger as filter, ring mod.

![kloenk_pvc: tracked pitch curves and average spectrogram](img/analysis/kloenk_pvc.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.5 | -7.9 to -2.7 | -9.5 to -1.1 | 120 |
| true peak dBTP | 4.2 | 3.6 to 4.8 | 2.7 to 5.6 | 120 |
| true peak minus momentary dB | 7.4 | 6.1 to 12.7 | 4.9 to 14.2 | 120 |
| tok length ms | 23.0 | 16.5 to 30.0 | 10.0 to 30.0 | 120 |
| tok contrast dB | 13.9 | 12.0 to 17.2 | 9.4 to 40.2 | 120 |
| punch/tail boundary ms | 260 | 39 to 394 | 21 to 462 | 120 |
| useful length ms | 1545 | 130 to 1550 | 90 to 1550 | 120 |
| gate hold ms | 410 | 50 to 1020 | 40 to 1310 | 120 |
| gate release ms | 282 | 72 to 1062 | 45 to 1140 | 120 |
| pitch tracked from ms | 130 | 61 to 164 | 16 to 324 | 75 |
| first tracked frame above tail st | -21.0 | -33.8 to 0.0 | -45.4 to 6.3 | 70 |
| fitted start Hz (extrapolated to onset) | 257 | 152 to 478 | 76 to 23630 | 51 |
| pitch end Hz | 351.8 | 253.4 to 466.1 | 46.6 to 901.4 | 51 |
| pitch time constant ms | 1 | 1 to 58 | 1 to 962 | 51 |
| pitch curvature | 3.00 | 2.92 to 3.00 | 0.75 to 3.00 | 51 |
| pitch settle ms (within 1 st) | 1 | 1 to 38 | 0 to 264 | 51 |
| pitch fit error cents | 1028 | 736 to 1488 | 11 to 2299 | 51 |
| punch centroid Hz | 471 | 273 to 2285 | 187 to 4171 | 120 |
| tail centroid Hz | 1365 | 745 to 2031 | 360 to 3530 | 120 |
| tail rolloff 85 % Hz | 2238 | 956 to 3814 | 362 to 9942 | 120 |
| tail flatness | 0.001 | 0.000 to 0.005 | 0.000 to 0.015 | 120 |
| harmonic to inharmonic dB | 14.7 | 11.4 to 18.0 | 9.6 to 28.2 | 65 |
| odd/even harmonics dB | -1.0 | -3.6 to +2.3 | -6.8 to +7.0 | 65 |
| harmonics within 30 dB | 15 | 9 to 22 | 5 to 34 | 65 |
| strongest bell Hz | 688 | 463 to 961 | 343 to 1916 | 120 |
| strongest residual resonance Hz | 744 | 494 to 1228 | 340 to 3067 | 119 |
| comb cepstral strength | 5.1 | 3.6 to 8.2 | 2.9 to 22.8 | 120 |
| comb delay ms | 3.32 | 2.02 to 6.30 | 1.31 to 13.10 | 120 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 120 |
| tail AM rate Hz | 14.7 | 7.4 to 43.1 | 4.4 to 110.4 | 90 |
| tail AM depth dB | 3.9 | 1.5 to 5.4 | 0.5 to 8.5 | 90 |
| tail FM rate Hz | 38.1 | 12.7 to 87.9 | 5.1 to 117.1 | 66 |
| tail FM depth cents | 71 | 35 to 234 | 16 to 627 | 66 |
| side/mid dB | -3.8 | -6.0 to -1.9 | -23.6 to 0.4 | 120 |
| side/mid 60 to 120 Hz dB | -26.7 | -32.1 to -21.4 | -44.0 to -13.8 | 120 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 100 | 25 to 288 | 119 |

Pitch drop tracked in 10% of the full kicks (5 with a valid fit). Medians of those: tracked from 30 ms at 6.1 st above the tail, fitted start F6, time constant 34 ms, curvature 1.69, within 1 st of the tail after 66 ms.

Medoids: ref_dcfb47c9ae, ref_c50638aaa3, ref_4ce700da01, ref_a39dd1c05e, ref_bc89a0954c. Outliers: 0.

#### color

66 full kicks (66 weighted). Hypothesis: Gated kick with chord-like resonance: allpass hollowing, formant-shifted punch, tuned resonator bank on a scale, or vocoder.

![color: tracked pitch curves and average spectrogram](img/analysis/color.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -7.5 | -8.0 to -7.2 | -8.7 to -0.8 | 66 |
| true peak dBTP | 5.3 | 4.5 to 5.5 | 3.7 to 6.6 | 66 |
| true peak minus momentary dB | 12.9 | 12.1 to 13.4 | 4.7 to 15.3 | 66 |
| tok length ms | 29.5 | 23.0 to 30.0 | 8.0 to 30.0 | 66 |
| tok contrast dB | 19.0 | 15.0 to 22.7 | 9.1 to 31.3 | 66 |
| punch/tail boundary ms | 52 | 34 to 62 | 23 to 480 | 66 |
| useful length ms | 145 | 120 to 200 | 88 to 1545 | 66 |
| gate hold ms | 60 | 45 to 80 | 39 to 887 | 66 |
| gate release ms | 75 | 60 to 105 | 40 to 682 | 66 |
| pitch tracked from ms | 95 | 50 to 115 | 26 to 148 | 16 |
| first tracked frame above tail st | -40.3 | -48.6 to 0.7 | -50.5 to 52.7 | 14 |
| fitted start Hz (extrapolated to onset) | 245 | 51 to 435 | 47 to 436 | 4 |
| pitch end Hz | 464.3 | 49.7 to 870.9 | 41.3 to 871.3 | 4 |
| pitch time constant ms | 50 | 1 to 114 | 1 to 129 | 4 |
| pitch curvature | 3.00 | 3.00 to 3.00 | 3.00 to 3.00 | 4 |
| pitch settle ms (within 1 st) | 12 | 1 to 70 | 1 to 117 | 4 |
| pitch fit error cents | 1202 | 5 to 2464 | 4 to 2530 | 4 |
| punch centroid Hz | 3497 | 1743 to 4817 | 335 to 5944 | 66 |
| tail centroid Hz | 2713 | 1895 to 3831 | 50 to 5337 | 66 |
| tail rolloff 85 % Hz | 7393 | 2972 to 9684 | 62 to 12500 | 66 |
| tail flatness | 0.007 | 0.002 to 0.011 | 0.000 to 0.017 | 66 |
| harmonic to inharmonic dB | 11.7 | 7.7 to 13.1 | 3.7 to 17.8 | 14 |
| odd/even harmonics dB | -4.3 | -6.1 to +0.0 | -9.7 to +8.5 | 14 |
| harmonics within 30 dB | 9 | 8 to 10 | 2 to 110 | 14 |
| strongest bell Hz | 1334 | 861 to 1719 | 286 to 2592 | 66 |
| strongest residual resonance Hz | 1506 | 873 to 1793 | 606 to 5798 | 64 |
| comb cepstral strength | 3.8 | 3.4 to 4.3 | 2.8 to 5.4 | 66 |
| comb delay ms | 3.92 | 2.21 to 5.65 | 1.18 to 12.98 | 66 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 66 |
| tail AM rate Hz | 21.5 | 16.9 to 24.4 | 4.1 to 65.8 | 39 |
| tail AM depth dB | 2.6 | 1.9 to 3.5 | 1.0 to 12.4 | 39 |
| tail FM rate Hz | 19.3 | 4.4 to 72.0 | 4.0 to 111.7 | 13 |
| tail FM depth cents | 69 | 56 to 302 | 44 to 1826 | 13 |
| side/mid dB | -3.6 | -5.9 to -1.1 | -13.6 to 0.8 | 63 |
| side/mid 60 to 120 Hz dB | -31.5 | -36.2 to -26.6 | -47.2 to -11.7 | 63 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 25 | 25 to 63 | 63 |
| tail vs key token cents | +294 | +80 to +295 | +9 to +295 | 3 |

Pitch drop tracked in 21% of the full kicks (too few for statistics).

Medoids: ref_879f0507a5, ref_04c9eb28af, ref_aa47d607c5, ref_1b37f304a0, ref_d834db8f1a. Outliers: 0.

#### klaplong

7 kick estimates from 7 drops of 4 private tracks (151 hits averaged; mix-extracted, half weight). Hypothesis: Loud punchy 1-2 rhythm: retrigger of the punch at a tempo-synced offset (start with 1/16 and 1/8), own level and pitch offset.

![klaplong: tracked pitch curves and average spectrogram](img/analysis/klaplong.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 181 | 127 to 188 | 111 to 201 | 7 |
| gate hold ms | 366 | 262 to 366 | 216 to 366 | 7 |
| pitch tracked from ms | 32 | 30 to 45 | 30 to 130 | 6 |
| first tracked frame above tail st | 9.2 | 7.4 to 14.4 | 6.0 to 16.2 | 5 |
| fitted start Hz (extrapolated to onset) | 111 | 96 to 122 | 78 to 129 | 5 |
| pitch end Hz | 42.8 | 41.4 to 56.7 | 40.9 to 56.8 | 5 |
| pitch time constant ms | 63 | 49 to 69 | 46 to 84 | 5 |
| pitch curvature | 2.52 | 1.91 to 2.60 | 1.63 to 2.71 | 5 |
| pitch settle ms (within 1 st) | 93 | 68 to 118 | 66 to 142 | 5 |
| pitch fit error cents | 25 | 20 to 42 | 15 to 44 | 5 |
| punch centroid Hz | 125 | 95 to 164 | 89 to 504 | 7 |
| tail centroid Hz | 282 | 148 to 692 | 144 to 841 | 7 |
| tail rolloff 85 % Hz | 287 | 111 to 923 | 88 to 1170 | 7 |
| tail flatness | 0.002 | 0.001 to 0.003 | 0.001 to 0.005 | 7 |
| harmonic to inharmonic dB | 10.9 | 8.2 to 12.2 | 6.7 to 13.9 | 5 |
| odd/even harmonics dB | +0.9 | +0.1 to +6.2 | -0.1 to +8.2 | 5 |
| harmonics within 30 dB | 17 | 14 to 23 | 10 to 30 | 5 |
| strongest bell Hz | 791 | 550 to 1068 | 284 to 1853 | 7 |
| strongest residual resonance Hz | 879 | 804 to 1077 | 568 to 1213 | 7 |
| comb cepstral strength | 5.4 | 4.4 to 5.8 | 3.7 to 7.3 | 7 |
| comb delay ms | 1.79 | 1.57 to 3.08 | 1.31 to 24.02 | 7 |
| tail AM rate Hz | 11.2 | 10.6 to 16.0 | 8.8 to 27.3 | 5 |
| tail AM depth dB | 2.3 | 1.6 to 3.9 | 0.8 to 8.3 | 5 |
| tail FM rate Hz | 22.5 | 12.2 to 22.5 | 8.8 to 22.5 | 3 |
| tail FM depth cents | 117 | 98 to 333 | 92 to 404 | 3 |

Pitch drop tracked in 100% of the full kicks (4 with a valid fit). Medians of those: tracked from 30 ms at 11.5 st above the tail, fitted start A#2, time constant 56 ms, curvature 2.54, within 1 st of the tail after 81 ms.

Medoids: mix_klaplong_1_d2_g1, mix_klaplong_3_d4_g1, mix_klaplong_3_d1_g1, mix_klaplong_1_d1_g1, mix_klaplong_2_d2_g1. Outliers: 0.

#### barrel

3 kick estimates from 2 drops of 1 private tracks (202 hits averaged; mix-extracted, half weight). Hypothesis: Deep barrel-like hits to metallic punches, very bright tail end; hypothesis: tube-like resonance (comb or resonator) plus a bright tail end.

No plots: 3 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 176 | 71 to 209 | 36 to 220 | 3 |
| gate hold ms | 356 | 352 to 356 | 351 to 356 | 3 |
| pitch tracked from ms | 110 | 106 to 215 | 105 to 250 | 3 |
| first tracked frame above tail st | -1.8 | -1.9 to -0.6 | -1.9 to -0.2 | 3 |
| fitted start Hz (extrapolated to onset) | 32 | 23 to 40 | 23 to 40 | 2 |
| pitch end Hz | 46.5 | 46.0 to 47.0 | 46.0 to 47.0 | 2 |
| pitch time constant ms | 156 | 91 to 222 | 91 to 222 | 2 |
| pitch curvature | 3.00 | 3.00 to 3.00 | 3.00 to 3.00 | 2 |
| pitch settle ms (within 1 st) | 172 | 123 to 220 | 123 to 220 | 2 |
| pitch fit error cents | 138 | 14 to 261 | 14 to 261 | 2 |
| punch centroid Hz | 166 | 162 to 222 | 161 to 241 | 3 |
| tail centroid Hz | 393 | 349 to 481 | 334 to 510 | 3 |
| tail rolloff 85 % Hz | 551 | 468 to 741 | 441 to 804 | 3 |
| tail flatness | 0.002 | 0.002 to 0.002 | 0.002 to 0.002 | 3 |
| harmonic to inharmonic dB | 5.5 | 5.5 to 5.9 | 5.4 to 6.1 | 3 |
| odd/even harmonics dB | -1.5 | -1.6 to -0.2 | -1.7 to +0.2 | 3 |
| harmonics within 30 dB | 46 | 38 to 47 | 35 to 47 | 3 |
| strongest bell Hz | 463 | 463 to 1102 | 463 to 1314 | 3 |
| strongest residual resonance Hz | 469 | 359 to 469 | 322 to 469 | 3 |
| comb cepstral strength | 2.5 | 2.4 to 2.6 | 2.3 to 2.6 | 3 |
| comb delay ms | 6.10 | 5.50 to 8.99 | 5.29 to 9.96 | 3 |
| tail AM rate Hz | 11.2 | 8.3 to 16.4 | 7.3 to 18.1 | 3 |
| tail AM depth dB | 2.3 | 2.0 to 5.9 | 1.9 to 7.1 | 3 |
| tail FM rate Hz | 13.2 | 8.2 to 14.7 | 6.6 to 15.1 | 3 |
| tail FM depth cents | 233 | 212 to 578 | 205 to 694 | 3 |

Pitch drop tracked in 0% of the full kicks (too few for statistics).

Medoids: mix_barrel_1_d1_g1, mix_barrel_1_d2_g1, mix_barrel_1_d2_g2. Outliers: 0.

#### color_zaag

No samples. Hypothesis kept from BRIEF 4: Color kick with a zaag tail: chord-like resonance (allpass hollowing, tuned resonator bank on a scale) over a saturated saw tail; see color and zaag.

#### mainstream

210 full kicks (210 weighted). Hypothesis: Very wide, intense, buzzy; separated from uptempo and frenchcore mostly by BPM.

![mainstream: tracked pitch curves and average spectrogram](img/analysis/mainstream.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -0.9 | -2.1 to 0.4 | -3.4 to 2.2 | 210 |
| true peak dBTP | 1.6 | 1.0 to 2.2 | 0.5 to 3.0 | 210 |
| true peak minus momentary dB | 2.5 | 1.7 to 3.5 | -0.2 to 4.3 | 210 |
| tok length ms | 30.0 | 21.0 to 30.0 | 11.0 to 30.0 | 210 |
| tok contrast dB | 5.9 | 3.4 to 8.7 | 0.2 to 22.3 | 210 |
| punch/tail boundary ms | 170 | 106 to 290 | 14 to 470 | 210 |
| useful length ms | 1408 | 1140 to 1700 | 735 to 2525 | 210 |
| gate hold ms | 1270 | 1005 to 1640 | 655 to 2470 | 210 |
| gate release ms | 35 | 10 to 60 | 5 to 290 | 210 |
| pitch tracked from ms | 102 | 70 to 130 | 30 to 175 | 210 |
| first tracked frame above tail st | 0.4 | 0.0 to 0.9 | -0.4 to 23.3 | 208 |
| fitted start Hz (extrapolated to onset) | 53 | 47 to 72 | 40 to 2953 | 202 |
| pitch end Hz | 46.2 | 43.2 to 49.0 | 41.0 to 57.7 | 202 |
| pitch time constant ms | 105 | 72 to 159 | 11 to 727 | 202 |
| pitch curvature | 3.00 | 3.00 to 3.00 | 0.69 to 3.00 | 202 |
| pitch settle ms (within 1 st) | 64 | 0 to 118 | 0 to 190 | 202 |
| pitch fit error cents | 7 | 5 to 12 | 3 to 599 | 202 |
| punch centroid Hz | 558 | 386 to 743 | 192 to 1220 | 210 |
| tail centroid Hz | 503 | 197 to 843 | 82 to 1265 | 210 |
| tail rolloff 85 % Hz | 737 | 258 to 1222 | 80 to 1888 | 210 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 210 |
| harmonic to inharmonic dB | 13.3 | 8.5 to 18.4 | 5.2 to 25.8 | 208 |
| odd/even harmonics dB | +0.9 | -0.6 to +4.0 | -3.2 to +13.8 | 208 |
| harmonics within 30 dB | 45 | 19 to 70 | 7 to 110 | 208 |
| strongest bell Hz | 371 | 258 to 621 | 188 to 1450 | 210 |
| strongest residual resonance Hz | 615 | 362 to 880 | 205 to 1290 | 209 |
| comb cepstral strength | 16.0 | 8.6 to 25.4 | 4.0 to 50.6 | 210 |
| comb delay ms | 20.67 | 16.27 to 22.90 | 1.00 to 24.38 | 210 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 210 |
| tail AM rate Hz | 4.5 | 4.0 to 7.8 | 4.0 to 14.9 | 208 |
| tail AM depth dB | 1.0 | 0.4 to 2.2 | 0.1 to 5.0 | 208 |
| tail FM rate Hz | 11.0 | 5.6 to 15.9 | 4.0 to 19.3 | 206 |
| tail FM depth cents | 19 | 7 to 48 | 2 to 131 | 206 |
| side/mid dB | -20.6 | -29.2 to -14.7 | -87.7 to -10.4 | 210 |
| side/mid 60 to 120 Hz dB | -27.7 | -39.2 to -20.1 | -118.6 to -12.7 | 210 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 252 | 25 to 2016 | 181 |
| tail vs key token cents | -4 | -20 to -2 | -26 to +4 | 79 |

Pitch drop tracked in 11% of the full kicks (22 with a valid fit). Medians of those: tracked from 30 ms at 16.7 st above the tail, fitted start C#4, time constant 90 ms, curvature 3.00, within 1 st of the tail after 139 ms.

Measured BPM (190 to 240, median 200, 210 kicks with a BPM) lies outside the BRIEF 4 range of 165 to 180. The measured range is kept; the brief is unchanged.

Medoids: ref_ce34d8b4ca, ref_849800682c, ref_58900819d0, ref_bba0a12627, ref_0f68a30f36. Outliers: 0.

#### hardcore

203 full kicks (203 weighted). Hypothesis: 150 to 200 BPM family: overdriven 909-style kicks, distortion chains.

![hardcore: tracked pitch curves and average spectrogram](img/analysis/hardcore.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 17.0 | 10.0 to 30.0 | 5.0 to 30.0 | 203 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -0.4 to 39.1 | 203 |
| punch/tail boundary ms | 157 | 80 to 290 | 20 to 365 | 203 |
| useful length ms | 390 | 390 to 730 | 331 to 2984 | 203 |
| gate hold ms | 385 | 292 to 390 | 115 to 2876 | 203 |
| gate release ms | 35 | 5 to 185 | 5 to 455 | 203 |
| pitch tracked from ms | 80 | 40 to 130 | 20 to 228 | 179 |
| first tracked frame above tail st | 3.8 | 0.2 to 13.1 | -0.2 to 23.2 | 158 |
| fitted start Hz (extrapolated to onset) | 191 | 59 to 900 | 41 to 3517 | 144 |
| pitch end Hz | 48.7 | 43.3 to 51.8 | 39.9 to 63.7 | 144 |
| pitch time constant ms | 63 | 40 to 121 | 14 to 263 | 144 |
| pitch curvature | 1.77 | 1.11 to 3.00 | 0.59 to 3.00 | 144 |
| pitch settle ms (within 1 st) | 128 | 93 to 159 | 0 to 273 | 144 |
| pitch fit error cents | 14 | 8 to 24 | 4 to 52 | 144 |
| punch centroid Hz | 243 | 135 to 398 | 82 to 1225 | 203 |
| tail centroid Hz | 115 | 64 to 308 | 47 to 918 | 203 |
| tail rolloff 85 % Hz | 114 | 72 to 248 | 60 to 1560 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 14.2 | 9.5 to 21.3 | 6.2 to 29.7 | 155 |
| odd/even harmonics dB | +4.4 | -1.0 to +9.6 | -8.2 to +20.6 | 155 |
| harmonics within 30 dB | 8 | 4 to 16 | 1 to 37 | 155 |
| strongest bell Hz | 366 | 258 to 562 | 200 to 4245 | 203 |
| strongest residual resonance Hz | 577 | 387 to 1119 | 182 to 6028 | 198 |
| comb cepstral strength | 4.8 | 3.5 to 7.9 | 2.8 to 29.5 | 203 |
| comb delay ms | 7.77 | 2.56 to 12.01 | 0.97 to 20.48 | 203 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 10.2 | 6.8 to 14.2 | 5.1 to 23.4 | 171 |
| tail AM depth dB | 2.1 | 0.8 to 4.3 | 0.2 to 10.2 | 171 |
| tail FM rate Hz | 10.4 | 7.3 to 14.9 | 5.2 to 19.8 | 140 |
| tail FM depth cents | 141 | 52 to 318 | 5 to 719 | 140 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.0 to -8.7 | 203 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 126 | 25 to 504 | 25 to 1468 | 118 |
| tail vs key token cents | -23 | -63 to -1 | -198 to +44 | 43 |

Pitch drop tracked in 52% of the full kicks (76 with a valid fit). Medians of those: tracked from 40 ms at 11.4 st above the tail, fitted start D#4, time constant 50 ms, curvature 1.29, within 1 st of the tail after 136 ms.

Medoids: ref_1439bbb385, ref_6349946bb7, ref_05bf231cfb, ref_213bdbfbf7, ref_7e83b493d4. Outliers: 0.

#### gabber

124 full kicks (124 weighted). Hypothesis: 909 overdriven to near square, mono, bouncy; long-decay 909 source pitched down, gain overdrive, single layer.

![gabber: tracked pitch curves and average spectrogram](img/analysis/gabber.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.6 | -6.8 to -3.2 | -12.7 to -0.9 | 124 |
| true peak dBTP | -0.0 | -0.2 to 0.4 | -4.6 to 1.6 | 124 |
| true peak minus momentary dB | 4.7 | 3.3 to 6.8 | 1.8 to 8.7 | 124 |
| tok length ms | 15.0 | 9.0 to 30.0 | 5.0 to 30.0 | 124 |
| tok contrast dB | 13.3 | 8.5 to 21.5 | 4.5 to 38.1 | 124 |
| punch/tail boundary ms | 178 | 107 to 347 | 19 to 473 | 124 |
| useful length ms | 427 | 375 to 730 | 365 to 3000 | 124 |
| gate hold ms | 375 | 305 to 492 | 0 to 2784 | 124 |
| gate release ms | 100 | 5 to 178 | 0 to 293 | 124 |
| pitch tracked from ms | 65 | 30 to 110 | 10 to 173 | 122 |
| first tracked frame above tail st | 5.1 | 1.9 to 12.9 | 0.3 to 24.3 | 108 |
| fitted start Hz (extrapolated to onset) | 174 | 81 to 2429 | 50 to 3342 | 112 |
| pitch end Hz | 50.7 | 46.5 to 54.5 | 39.0 to 63.6 | 112 |
| pitch time constant ms | 67 | 43 to 101 | 12 to 174 | 112 |
| pitch curvature | 1.49 | 1.02 to 2.84 | 0.58 to 3.00 | 112 |
| pitch settle ms (within 1 st) | 137 | 101 to 169 | 57 to 225 | 112 |
| pitch fit error cents | 15 | 7 to 25 | 3 to 99 | 112 |
| punch centroid Hz | 171 | 120 to 276 | 96 to 475 | 124 |
| tail centroid Hz | 89 | 68 to 116 | 51 to 409 | 124 |
| tail rolloff 85 % Hz | 86 | 70 to 128 | 48 to 585 | 124 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 124 |
| harmonic to inharmonic dB | 17.4 | 13.4 to 22.8 | 7.3 to 27.5 | 102 |
| odd/even harmonics dB | +6.5 | +2.3 to +10.5 | -3.2 to +17.0 | 102 |
| harmonics within 30 dB | 8 | 5 to 12 | 3 to 22 | 102 |
| strongest bell Hz | 322 | 258 to 407 | 223 to 607 | 124 |
| strongest residual resonance Hz | 650 | 435 to 1094 | 281 to 6929 | 123 |
| comb cepstral strength | 7.0 | 4.2 to 16.0 | 3.1 to 103.5 | 124 |
| comb delay ms | 7.80 | 2.63 to 12.83 | 0.92 to 20.49 | 124 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 7.0 | 124 |
| tail AM rate Hz | 9.8 | 7.3 to 15.1 | 4.5 to 21.5 | 99 |
| tail AM depth dB | 1.9 | 0.6 to 4.2 | 0.2 to 13.2 | 99 |
| tail FM rate Hz | 10.5 | 7.3 to 18.2 | 4.0 to 21.4 | 88 |
| tail FM depth cents | 44 | 19 to 188 | 7 to 474 | 88 |
| side/mid dB | -38.0 | -51.9 to -29.1 | -85.5 to -13.4 | 118 |
| side/mid 60 to 120 Hz dB | -43.9 | -64.5 to -32.6 | -90.7 to -19.7 | 118 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 126 | 25 to 1270 | 25 to 4032 | 66 |
| tail vs key token cents | -1 | -39 to +8 | -128 to +37 | 41 |

Pitch drop tracked in 64% of the full kicks (62 with a valid fit). Medians of those: tracked from 40 ms at 10.4 st above the tail, fitted start F#3, time constant 63 ms, curvature 1.48, within 1 st of the tail after 135 ms.

Medoids: ref_68fd92210f, ref_18a5c47afb, ref_ecb24d1df4, ref_e70af8ae90, ref_0819d45f0c. Outliers: 0.

#### frenchcore

108 full kicks (108 weighted). Hypothesis: About 200 BPM, half punch half bass, fully distorted buzzy monotone tail; resonant sub, cut near 300 Hz, soft clips.

![frenchcore: tracked pitch curves and average spectrogram](img/analysis/frenchcore.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.7 | -6.7 to -2.9 | -13.7 to -0.7 | 108 |
| true peak dBTP | 0.7 | 0.1 to 3.0 | -3.6 to 4.1 | 108 |
| true peak minus momentary dB | 5.0 | 4.0 to 8.3 | 3.3 to 12.5 | 108 |
| tok length ms | 22.0 | 13.0 to 30.0 | 6.8 to 30.0 | 108 |
| tok contrast dB | 10.0 | 8.3 to 15.6 | 2.4 to 32.0 | 108 |
| punch/tail boundary ms | 159 | 107 to 179 | 30 to 419 | 108 |
| useful length ms | 438 | 340 to 712 | 258 to 3000 | 108 |
| gate hold ms | 410 | 328 to 618 | 243 to 1218 | 108 |
| gate release ms | 15 | 10 to 38 | 5 to 2130 | 108 |
| pitch tracked from ms | 120 | 90 to 145 | 25 to 180 | 100 |
| first tracked frame above tail st | 0.3 | -0.0 to 1.3 | -3.0 to 35.2 | 99 |
| fitted start Hz (extrapolated to onset) | 60 | 44 to 379 | 28 to 3103 | 99 |
| pitch end Hz | 43.8 | 43.1 to 55.0 | 32.7 to 65.5 | 99 |
| pitch time constant ms | 101 | 73 to 125 | 20 to 407 | 99 |
| pitch curvature | 3.00 | 2.62 to 3.00 | 0.84 to 3.00 | 99 |
| pitch settle ms (within 1 st) | 118 | 76 to 140 | 0 to 178 | 99 |
| pitch fit error cents | 5 | 2 to 16 | 0 to 153 | 99 |
| punch centroid Hz | 308 | 236 to 446 | 171 to 1443 | 108 |
| tail centroid Hz | 345 | 234 to 485 | 94 to 1473 | 108 |
| tail rolloff 85 % Hz | 374 | 218 to 599 | 94 to 2222 | 108 |
| tail flatness | 0.001 | 0.000 to 0.004 | 0.000 to 0.009 | 108 |
| harmonic to inharmonic dB | 16.0 | 11.9 to 19.2 | 2.3 to 23.8 | 99 |
| odd/even harmonics dB | +0.7 | -1.5 to +3.2 | -5.3 to +13.5 | 99 |
| harmonics within 30 dB | 42 | 30 to 59 | 8 to 99 | 99 |
| strongest bell Hz | 387 | 293 to 514 | 211 to 1288 | 107 |
| strongest residual resonance Hz | 709 | 441 to 1228 | 228 to 4600 | 107 |
| comb cepstral strength | 12.6 | 6.5 to 20.3 | 3.5 to 27.5 | 108 |
| comb delay ms | 18.19 | 6.33 to 20.65 | 1.46 to 23.23 | 108 |
| secondary onsets | 0.0 | 0.0 to 0.5 | 0.0 to 4.0 | 108 |
| tail AM rate Hz | 7.8 | 5.4 to 12.1 | 4.0 to 21.5 | 99 |
| tail AM depth dB | 0.9 | 0.4 to 1.9 | 0.2 to 5.9 | 99 |
| tail FM rate Hz | 11.2 | 6.2 to 18.7 | 4.0 to 25.1 | 92 |
| tail FM depth cents | 18 | 9 to 64 | 4 to 210 | 92 |
| side/mid dB | -23.2 | -31.2 to -18.0 | -55.6 to -6.9 | 102 |
| side/mid 60 to 120 Hz dB | -30.5 | -44.0 to -20.7 | -84.2 to -7.4 | 102 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 126 | 32 to 400 | 25 to 3200 | 85 |
| tail vs key token cents | -2 | -5 to -0 | -5 to -0 | 2 |

Pitch drop tracked in 16% of the full kicks (16 with a valid fit). Medians of those: tracked from 32 ms at 20.1 st above the tail, fitted start A4, time constant 76 ms, curvature 3.00, within 1 st of the tail after 132 ms.

Medoids: ref_7bc57b03c8, ref_5f05bf4d0c, ref_0e50828ec1, ref_fab80b2e55, ref_1e3030b4a2. Outliers: 0.

#### millennium

55 full kicks (55 weighted). Hypothesis: Distorted with heavy reverb, harder and more defined; EQ boosts then distortion, reverb as part of the kick.

![millennium: tracked pitch curves and average spectrogram](img/analysis/millennium.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.0 | -6.3 to -1.0 | -15.8 to -0.2 | 55 |
| true peak dBTP | 0.3 | -0.1 to 1.2 | -6.7 to 1.2 | 55 |
| true peak minus momentary dB | 3.1 | 1.9 to 6.6 | 1.1 to 10.8 | 55 |
| tok length ms | 28.0 | 12.2 to 30.0 | 5.2 to 30.0 | 55 |
| tok contrast dB | 9.0 | 6.2 to 15.1 | 3.0 to 41.3 | 55 |
| punch/tail boundary ms | 239 | 106 to 338 | 50 to 355 | 55 |
| useful length ms | 365 | 365 to 610 | 365 to 3000 | 55 |
| gate hold ms | 365 | 365 to 390 | 274 to 3000 | 55 |
| gate release ms | 5 | 5 to 99 | 5 to 205 | 55 |
| pitch tracked from ms | 100 | 71 to 115 | 18 to 140 | 55 |
| first tracked frame above tail st | 1.3 | 0.7 to 2.6 | 0.1 to 18.8 | 54 |
| fitted start Hz (extrapolated to onset) | 88 | 59 to 846 | 51 to 3490 | 55 |
| pitch end Hz | 52.2 | 48.8 to 55.3 | 43.7 to 64.8 | 55 |
| pitch time constant ms | 69 | 20 to 103 | 5 to 165 | 55 |
| pitch curvature | 1.83 | 0.88 to 3.00 | 0.46 to 3.00 | 55 |
| pitch settle ms (within 1 st) | 97 | 71 to 141 | 5 to 187 | 55 |
| pitch fit error cents | 9 | 4 to 19 | 2 to 73 | 55 |
| punch centroid Hz | 264 | 194 to 350 | 91 to 654 | 55 |
| tail centroid Hz | 164 | 124 to 233 | 68 to 387 | 55 |
| tail rolloff 85 % Hz | 199 | 116 to 397 | 70 to 715 | 55 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 55 |
| harmonic to inharmonic dB | 17.0 | 13.0 to 21.2 | 6.8 to 25.7 | 54 |
| odd/even harmonics dB | +2.0 | -0.3 to +6.0 | -7.8 to +21.7 | 54 |
| harmonics within 30 dB | 18 | 6 to 26 | 3 to 48 | 54 |
| strongest bell Hz | 323 | 259 to 393 | 213 to 697 | 55 |
| strongest residual resonance Hz | 656 | 479 to 1081 | 256 to 4181 | 55 |
| comb cepstral strength | 9.3 | 5.1 to 16.0 | 3.3 to 26.3 | 55 |
| comb delay ms | 9.73 | 3.17 to 18.41 | 1.13 to 21.62 | 55 |
| secondary onsets | 0.0 | 0.0 to 0.8 | 0.0 to 9.0 | 55 |
| tail AM rate Hz | 7.8 | 5.5 to 9.3 | 5.4 to 17.6 | 43 |
| tail AM depth dB | 2.3 | 1.3 to 7.0 | 0.5 to 18.5 | 43 |
| tail FM rate Hz | 10.7 | 7.6 to 16.5 | 5.5 to 24.5 | 43 |
| tail FM depth cents | 55 | 22 to 260 | 9 to 658 | 43 |
| side/mid dB | -69.1 | -92.2 to -26.6 | -94.1 to -18.8 | 53 |
| side/mid 60 to 120 Hz dB | -67.7 | -89.7 to -36.3 | -100.8 to -21.3 | 53 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 602 | 25 to 726 | 19 |
| tail vs key token cents | -1 | -5 to +4 | -164 to +10 | 14 |

Pitch drop tracked in 20% of the full kicks (11 with a valid fit). Medians of those: tracked from 35 ms at 6.4 st above the tail, fitted start D3, time constant 67 ms, curvature 1.62, within 1 st of the tail after 130 ms.

Medoids: ref_6d81adbbdf, ref_28f27d7c65, ref_f74287e9c7, ref_17a9cf8ed9, ref_75d32117f8. Outliers: 0.

#### crossbreed

No samples. Hypothesis kept from BRIEF 4: About 175 BPM: hard distorted kick over DnB, strict sub ownership; industrial hardcore design.

#### industrial_hardcore

Derived: body, pitch and envelope from hardcore (203 library kicks); harmonic, noise, modulation and resonance features from industrial (540). Not measured. Hypothesis: Gabber kick plus industrial noise textures; see industrial.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 17.0 | 10.0 to 30.0 | 5.0 to 30.0 | 203 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -0.4 to 39.1 | 203 |
| punch/tail boundary ms | 157 | 80 to 290 | 20 to 365 | 203 |
| useful length ms | 390 | 390 to 730 | 331 to 2984 | 203 |
| gate hold ms | 385 | 292 to 390 | 115 to 2876 | 203 |
| gate release ms | 35 | 5 to 185 | 5 to 455 | 203 |
| pitch tracked from ms | 80 | 40 to 130 | 20 to 228 | 179 |
| first tracked frame above tail st | 3.8 | 0.2 to 13.1 | -0.2 to 23.2 | 158 |
| fitted start Hz (extrapolated to onset) | 191 | 59 to 900 | 41 to 3517 | 144 |
| pitch end Hz | 48.7 | 43.3 to 51.8 | 39.9 to 63.7 | 144 |
| pitch time constant ms | 63 | 40 to 121 | 14 to 263 | 144 |
| pitch curvature | 1.77 | 1.11 to 3.00 | 0.59 to 3.00 | 144 |
| pitch settle ms (within 1 st) | 128 | 93 to 159 | 0 to 273 | 144 |
| pitch fit error cents | 14 | 8 to 24 | 4 to 52 | 144 |
| punch centroid Hz | 243 | 135 to 398 | 82 to 1225 | 203 |
| tail centroid Hz | 204 | 100 to 424 | 58 to 970 | 540 |
| tail rolloff 85 % Hz | 254 | 103 to 646 | 62 to 1414 | 540 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.003 | 540 |
| harmonic to inharmonic dB | 9.7 | 6.6 to 13.7 | 3.7 to 22.5 | 272 |
| odd/even harmonics dB | +1.6 | -0.5 to +4.9 | -6.1 to +10.6 | 272 |
| harmonics within 30 dB | 14 | 4 to 26 | 2 to 62 | 272 |
| strongest bell Hz | 556 | 396 to 909 | 246 to 4026 | 535 |
| strongest residual resonance Hz | 680 | 444 to 1573 | 217 to 7641 | 537 |
| comb cepstral strength | 3.8 | 3.2 to 6.1 | 2.7 to 16.0 | 540 |
| comb delay ms | 4.29 | 1.79 to 10.68 | 1.01 to 19.94 | 540 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 11.2 | 6.8 to 18.1 | 4.1 to 32.1 | 411 |
| tail AM depth dB | 2.2 | 1.1 to 5.1 | 0.5 to 13.9 | 411 |
| tail FM rate Hz | 11.1 | 7.2 to 15.4 | 4.7 to 22.9 | 252 |
| tail FM depth cents | 130 | 48 to 285 | 13 to 578 | 252 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.0 to -8.7 | 203 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 126 | 25 to 504 | 25 to 1468 | 118 |
| tail vs key token cents | -23 | -63 to -1 | -198 to +44 | 43 |

#### speedcore

Derived from hardcore (203 library kicks) by tempo rescaling: time features and curve time axes x0.517, lengths clamped to one beat (200 ms). Not measured. Hypothesis: About 300 BPM: near-square overdrive, rolls become buzz.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 17.0 | 10.0 to 30.0 | 5.0 to 30.0 | 203 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -0.4 to 39.1 | 203 |
| punch/tail boundary ms | 81 | 41 to 150 | 10 to 189 | 203 |
| useful length ms | 200 | 200 to 200 | 171 to 200 | 203 |
| gate hold ms | 199 | 151 to 200 | 59 to 200 | 203 |
| gate release ms | 18 | 3 to 96 | 3 to 235 | 203 |
| pitch tracked from ms | 80 | 40 to 130 | 20 to 228 | 179 |
| first tracked frame above tail st | 3.8 | 0.2 to 13.1 | -0.2 to 23.2 | 158 |
| fitted start Hz (extrapolated to onset) | 191 | 59 to 900 | 41 to 3517 | 144 |
| pitch end Hz | 48.7 | 43.3 to 51.8 | 39.9 to 63.7 | 144 |
| pitch time constant ms | 33 | 20 to 63 | 7 to 136 | 144 |
| pitch curvature | 1.77 | 1.11 to 3.00 | 0.59 to 3.00 | 144 |
| pitch settle ms (within 1 st) | 66 | 48 to 82 | 0 to 141 | 144 |
| pitch fit error cents | 14 | 8 to 24 | 4 to 52 | 144 |
| punch centroid Hz | 243 | 135 to 398 | 82 to 1225 | 203 |
| tail centroid Hz | 115 | 64 to 308 | 47 to 918 | 203 |
| tail rolloff 85 % Hz | 114 | 72 to 248 | 60 to 1560 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 14.2 | 9.5 to 21.3 | 6.2 to 29.7 | 155 |
| odd/even harmonics dB | +4.4 | -1.0 to +9.6 | -8.2 to +20.6 | 155 |
| harmonics within 30 dB | 8 | 4 to 16 | 1 to 37 | 155 |
| strongest bell Hz | 366 | 258 to 562 | 200 to 4245 | 203 |
| strongest residual resonance Hz | 577 | 387 to 1119 | 182 to 6028 | 198 |
| comb cepstral strength | 4.8 | 3.5 to 7.9 | 2.8 to 29.5 | 203 |
| comb delay ms | 7.77 | 2.56 to 12.01 | 0.97 to 20.48 | 203 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 10.2 | 6.8 to 14.2 | 5.1 to 23.4 | 171 |
| tail AM depth dB | 2.1 | 0.8 to 4.3 | 0.2 to 10.2 | 171 |
| tail FM rate Hz | 10.4 | 7.3 to 14.9 | 5.2 to 19.8 | 140 |
| tail FM depth cents | 141 | 52 to 318 | 5 to 719 | 140 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.0 to -8.7 | 203 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 126 | 25 to 504 | 25 to 1468 | 118 |
| tail vs key token cents | -23 | -63 to -1 | -198 to +44 | 43 |

#### terrorcore

Derived from hardcore (203 library kicks) by tempo rescaling: time features and curve time axes x0.633, lengths clamped to one beat (245 ms). Not measured. Hypothesis: Above 230 BPM: near-square overdrive, often bitcrushed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 17.0 | 10.0 to 30.0 | 5.0 to 30.0 | 203 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -0.4 to 39.1 | 203 |
| punch/tail boundary ms | 99 | 50 to 184 | 12 to 231 | 203 |
| useful length ms | 245 | 245 to 245 | 210 to 245 | 203 |
| gate hold ms | 244 | 185 to 245 | 73 to 245 | 203 |
| gate release ms | 22 | 3 to 117 | 3 to 288 | 203 |
| pitch tracked from ms | 80 | 40 to 130 | 20 to 228 | 179 |
| first tracked frame above tail st | 3.8 | 0.2 to 13.1 | -0.2 to 23.2 | 158 |
| fitted start Hz (extrapolated to onset) | 191 | 59 to 900 | 41 to 3517 | 144 |
| pitch end Hz | 48.7 | 43.3 to 51.8 | 39.9 to 63.7 | 144 |
| pitch time constant ms | 40 | 25 to 77 | 9 to 166 | 144 |
| pitch curvature | 1.77 | 1.11 to 3.00 | 0.59 to 3.00 | 144 |
| pitch settle ms (within 1 st) | 81 | 59 to 100 | 0 to 173 | 144 |
| pitch fit error cents | 14 | 8 to 24 | 4 to 52 | 144 |
| punch centroid Hz | 243 | 135 to 398 | 82 to 1225 | 203 |
| tail centroid Hz | 115 | 64 to 308 | 47 to 918 | 203 |
| tail rolloff 85 % Hz | 114 | 72 to 248 | 60 to 1560 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 14.2 | 9.5 to 21.3 | 6.2 to 29.7 | 155 |
| odd/even harmonics dB | +4.4 | -1.0 to +9.6 | -8.2 to +20.6 | 155 |
| harmonics within 30 dB | 8 | 4 to 16 | 1 to 37 | 155 |
| strongest bell Hz | 366 | 258 to 562 | 200 to 4245 | 203 |
| strongest residual resonance Hz | 577 | 387 to 1119 | 182 to 6028 | 198 |
| comb cepstral strength | 4.8 | 3.5 to 7.9 | 2.8 to 29.5 | 203 |
| comb delay ms | 7.77 | 2.56 to 12.01 | 0.97 to 20.48 | 203 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 10.2 | 6.8 to 14.2 | 5.1 to 23.4 | 171 |
| tail AM depth dB | 2.1 | 0.8 to 4.3 | 0.2 to 10.2 | 171 |
| tail FM rate Hz | 10.4 | 7.3 to 14.9 | 5.2 to 19.8 | 140 |
| tail FM depth cents | 141 | 52 to 318 | 5 to 719 | 140 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.0 to -8.7 | 203 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 126 | 25 to 504 | 25 to 1468 | 118 |
| tail vs key token cents | -23 | -63 to -1 | -198 to +44 | 43 |

#### uptempo

591 full kicks (591 weighted). Hypothesis: 190 to 260 BPM, minimal and rough; notes D2 to A#2, sine sub, osc levels as punch and tail lanes, max bass EQ boost then distortion, soft clip last.

![uptempo: tracked pitch curves and average spectrogram](img/analysis/uptempo.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.2 | -9.6 to -0.3 | -16.2 to 2.6 | 591 |
| true peak dBTP | 1.3 | 0.2 to 2.6 | -0.2 to 3.5 | 591 |
| true peak minus momentary dB | 5.8 | 2.2 to 9.9 | 0.0 to 17.6 | 591 |
| tok length ms | 17.0 | 8.0 to 30.0 | 3.0 to 30.0 | 591 |
| tok contrast dB | 11.6 | 4.8 to 28.3 | -3.1 to 53.9 | 591 |
| punch/tail boundary ms | 104 | 29 to 264 | 12 to 460 | 591 |
| useful length ms | 600 | 335 to 1200 | 110 to 2979 | 591 |
| gate hold ms | 413 | 256 to 725 | 40 to 2784 | 591 |
| gate release ms | 65 | 5 to 135 | 5 to 575 | 591 |
| pitch tracked from ms | 60 | 30 to 105 | 15 to 157 | 486 |
| first tracked frame above tail st | 0.4 | -0.1 to 8.8 | -26.6 to 37.7 | 457 |
| fitted start Hz (extrapolated to onset) | 70 | 48 to 478 | 38 to 2924 | 356 |
| pitch end Hz | 48.9 | 43.6 to 55.2 | 39.1 to 631.2 | 356 |
| pitch time constant ms | 87 | 53 to 137 | 5 to 588 | 356 |
| pitch curvature | 3.00 | 2.45 to 3.00 | 0.77 to 3.00 | 356 |
| pitch settle ms (within 1 st) | 74 | 0 to 132 | 0 to 438 | 356 |
| pitch fit error cents | 17 | 9 to 41 | 4 to 1281 | 356 |
| punch centroid Hz | 487 | 226 to 1123 | 118 to 2020 | 591 |
| tail centroid Hz | 451 | 143 to 1020 | 62 to 1793 | 591 |
| tail rolloff 85 % Hz | 472 | 131 to 1294 | 70 to 3046 | 591 |
| tail flatness | 0.001 | 0.000 to 0.003 | 0.000 to 0.008 | 591 |
| harmonic to inharmonic dB | 13.2 | 9.6 to 16.7 | 5.3 to 24.3 | 443 |
| odd/even harmonics dB | +0.6 | -2.2 to +3.7 | -6.1 to +10.3 | 443 |
| harmonics within 30 dB | 18 | 8 to 34 | 3 to 84 | 443 |
| strongest bell Hz | 548 | 377 to 801 | 231 to 3075 | 587 |
| strongest residual resonance Hz | 674 | 457 to 1156 | 240 to 6036 | 581 |
| comb cepstral strength | 8.1 | 4.7 to 13.4 | 3.1 to 26.8 | 591 |
| comb delay ms | 6.21 | 1.77 to 19.27 | 0.98 to 22.92 | 591 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 4.0 | 591 |
| tail AM rate Hz | 8.3 | 5.6 to 13.7 | 4.0 to 54.4 | 510 |
| tail AM depth dB | 3.6 | 1.4 to 6.9 | 0.4 to 15.8 | 510 |
| tail FM rate Hz | 10.2 | 6.7 to 17.1 | 4.0 to 90.8 | 410 |
| tail FM depth cents | 104 | 41 to 239 | 12 to 547 | 410 |
| side/mid dB | -17.9 | -40.8 to -5.6 | -83.2 to 0.6 | 556 |
| side/mid 60 to 120 Hz dB | -22.4 | -42.2 to -8.6 | -121.0 to -2.3 | 556 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 63 | 25 to 1008 | 408 |
| tail vs key token cents | +5 | -1 to +19 | -416 to +379 | 102 |

Pitch drop tracked in 32% of the full kicks (103 with a valid fit). Medians of those: tracked from 30 ms at 14.4 st above the tail, fitted start C4, time constant 67 ms, curvature 2.61, within 1 st of the tail after 135 ms.

Medoids: ref_800b70733d, ref_4e14519416, ref_82a43f9b83, ref_3c0e699d5a, ref_8d03017b6f. Outliers: 0.

#### uptempo_zaag

87 full kicks (87 weighted). Hypothesis: Saw-like, little sub, very fast attack; bounce chain with a shorter, lower LFO.

![uptempo_zaag: tracked pitch curves and average spectrogram](img/analysis/uptempo_zaag.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -1.0 | -3.8 to 1.0 | -7.4 to 1.8 | 87 |
| true peak dBTP | 1.6 | 0.7 to 2.3 | 0.0 to 3.2 | 87 |
| true peak minus momentary dB | 2.6 | 1.3 to 4.5 | 0.3 to 8.2 | 87 |
| tok length ms | 19.0 | 6.0 to 30.0 | 2.0 to 30.0 | 87 |
| tok contrast dB | 3.9 | 2.1 to 8.3 | -0.1 to 45.3 | 87 |
| punch/tail boundary ms | 194 | 71 to 349 | 18 to 432 | 87 |
| useful length ms | 734 | 605 to 1200 | 600 to 1296 | 87 |
| gate hold ms | 595 | 395 to 792 | 340 to 1200 | 87 |
| gate release ms | 120 | 5 to 225 | 5 to 323 | 87 |
| pitch tracked from ms | 60 | 30 to 100 | 14 to 146 | 85 |
| first tracked frame above tail st | -0.0 | -0.4 to 0.6 | -30.2 to 42.9 | 79 |
| fitted start Hz (extrapolated to onset) | 49 | 43 to 98 | 35 to 746 | 59 |
| pitch end Hz | 46.0 | 41.2 to 52.1 | 38.5 to 288.3 | 59 |
| pitch time constant ms | 133 | 66 to 386 | 10 to 701 | 59 |
| pitch curvature | 3.00 | 2.90 to 3.00 | 0.91 to 3.00 | 59 |
| pitch settle ms (within 1 st) | 49 | 0 to 145 | 0 to 522 | 59 |
| pitch fit error cents | 20 | 8 to 104 | 2 to 1449 | 59 |
| punch centroid Hz | 480 | 268 to 740 | 95 to 1638 | 87 |
| tail centroid Hz | 556 | 180 to 836 | 73 to 1621 | 87 |
| tail rolloff 85 % Hz | 664 | 233 to 1251 | 70 to 2397 | 87 |
| tail flatness | 0.001 | 0.000 to 0.002 | 0.000 to 0.005 | 87 |
| harmonic to inharmonic dB | 12.6 | 9.8 to 17.0 | 6.5 to 32.8 | 78 |
| odd/even harmonics dB | +2.9 | -1.0 to +8.6 | -5.2 to +25.3 | 78 |
| harmonics within 30 dB | 15 | 6 to 33 | 2 to 68 | 78 |
| strongest bell Hz | 571 | 370 to 692 | 244 to 1208 | 87 |
| strongest residual resonance Hz | 650 | 470 to 832 | 330 to 1943 | 87 |
| comb cepstral strength | 9.2 | 5.3 to 16.1 | 3.4 to 24.6 | 87 |
| comb delay ms | 8.58 | 1.62 to 18.96 | 1.23 to 24.15 | 87 |
| secondary onsets | 0.0 | 0.0 to 1.8 | 0.0 to 3.1 | 87 |
| tail AM rate Hz | 6.8 | 4.5 to 11.2 | 4.0 to 43.1 | 83 |
| tail AM depth dB | 3.8 | 2.1 to 6.1 | 0.5 to 12.5 | 83 |
| tail FM rate Hz | 9.3 | 6.7 to 15.6 | 4.0 to 56.5 | 75 |
| tail FM depth cents | 119 | 39 to 280 | 9 to 930 | 75 |
| side/mid dB | -18.6 | -27.4 to -7.0 | -79.2 to -1.9 | 87 |
| side/mid 60 to 120 Hz dB | -25.5 | -46.7 to -7.4 | -87.2 to 0.3 | 87 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 444 | 25 to 4032 | 76 |
| tail vs key token cents | +5 | -0 to +31 | -72 to +566 | 31 |

Pitch drop tracked in 19% of the full kicks (14 with a valid fit). Medians of those: tracked from 30 ms at 35.5 st above the tail, fitted start G4, time constant 116 ms, curvature 3.00, within 1 st of the tail after 259 ms.

Medoids: ref_d663293189, ref_97d967df2d, ref_39ed7ed0a4, ref_ad04950504, ref_abc3696c09. Outliers: 0.

#### piep

75 full kicks (75 weighted). Hypothesis: High-pitched resonant punch bleeding through: static phaser as filter, third osc octaves up with an LFO on its level.

![piep: tracked pitch curves and average spectrogram](img/analysis/piep.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | 1.2 | 0.2 to 2.3 | -1.6 to 3.6 | 75 |
| true peak dBTP | 2.5 | 1.8 to 2.7 | 0.7 to 3.2 | 75 |
| true peak minus momentary dB | 1.4 | 0.2 to 2.1 | -1.1 to 3.0 | 75 |
| tok length ms | 30.0 | 30.0 to 30.0 | 11.0 to 30.0 | 75 |
| tok contrast dB | 1.7 | 0.6 to 3.5 | -0.9 to 7.3 | 75 |
| punch/tail boundary ms | 260 | 96 to 349 | 29 to 463 | 75 |
| useful length ms | 1125 | 805 to 1295 | 560 to 1772 | 75 |
| gate hold ms | 980 | 666 to 1205 | 538 to 1718 | 75 |
| gate release ms | 20 | 5 to 105 | 5 to 250 | 75 |
| pitch tracked from ms | 110 | 85 to 125 | 32 to 370 | 74 |
| first tracked frame above tail st | 0.3 | -0.2 to 0.6 | -7.2 to 13.3 | 66 |
| fitted start Hz (extrapolated to onset) | 51 | 46 to 58 | 26 to 2752 | 66 |
| pitch end Hz | 48.4 | 43.7 to 52.5 | 41.1 to 58.0 | 66 |
| pitch time constant ms | 114 | 71 to 174 | 1 to 505 | 66 |
| pitch curvature | 3.00 | 2.98 to 3.00 | 0.93 to 3.00 | 66 |
| pitch settle ms (within 1 st) | 37 | 0 to 115 | 0 to 252 | 66 |
| pitch fit error cents | 9 | 6 to 25 | 4 to 138 | 66 |
| punch centroid Hz | 1026 | 747 to 1344 | 508 to 2595 | 75 |
| tail centroid Hz | 835 | 359 to 1540 | 169 to 2292 | 75 |
| tail rolloff 85 % Hz | 1200 | 518 to 2080 | 140 to 3908 | 75 |
| tail flatness | 0.002 | 0.000 to 0.003 | 0.000 to 0.007 | 75 |
| harmonic to inharmonic dB | 14.4 | 8.3 to 17.1 | 6.1 to 32.0 | 66 |
| odd/even harmonics dB | +2.5 | +0.2 to +7.7 | -2.2 to +13.2 | 66 |
| harmonics within 30 dB | 31 | 14 to 59 | 6 to 132 | 66 |
| strongest bell Hz | 1044 | 344 to 2023 | 225 to 3178 | 75 |
| strongest residual resonance Hz | 1107 | 752 to 1551 | 315 to 2993 | 75 |
| comb cepstral strength | 12.5 | 8.3 to 20.7 | 5.5 to 52.3 | 75 |
| comb delay ms | 18.21 | 1.12 to 20.69 | 0.75 to 23.21 | 75 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 4.8 | 75 |
| tail AM rate Hz | 4.9 | 4.0 to 10.2 | 4.0 to 23.5 | 74 |
| tail AM depth dB | 1.5 | 0.8 to 4.5 | 0.2 to 12.5 | 74 |
| tail FM rate Hz | 9.0 | 5.4 to 14.7 | 4.0 to 19.4 | 65 |
| tail FM depth cents | 36 | 14 to 83 | 1 to 286 | 65 |
| side/mid dB | -14.2 | -24.8 to -7.3 | -88.5 to -2.4 | 75 |
| side/mid 60 to 120 Hz dB | -21.8 | -31.3 to -10.1 | -114.2 to -2.3 | 75 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 126 | 25 to 504 | 64 |
| tail vs key token cents | +10 | -20 to +77 | -53 to +530 | 21 |

Pitch drop tracked in 6% of the full kicks (4 with a valid fit). Medians of those: tracked from 30 ms at 44.5 st above the tail, fitted start G5, time constant 165 ms, curvature 3.00, within 1 st of the tail after 258 ms.

Medoids: ref_15fa0504b1, ref_0aafa94f9a, ref_2601e9304e, ref_ed8a781bc1, ref_e901be912d. Outliers: 0.

#### uptempo_bounce

64 full kicks (64 weighted). Hypothesis: Tail bounces on the offbeat: two detuned oscs two octaves down, square distortion, LFO on an EQ gain so the mids take over as the bass drops.

![uptempo_bounce: tracked pitch curves and average spectrogram](img/analysis/uptempo_bounce.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | 1.7 | 1.3 to 2.3 | -1.1 to 2.9 | 64 |
| true peak dBTP | 2.5 | 2.1 to 2.6 | 1.0 to 3.0 | 64 |
| true peak minus momentary dB | 0.6 | 0.1 to 1.2 | -0.4 to 2.7 | 64 |
| tok length ms | 30.0 | 4.0 to 30.0 | 3.0 to 30.0 | 64 |
| tok contrast dB | 3.8 | 2.2 to 5.9 | 0.2 to 8.9 | 64 |
| punch/tail boundary ms | 194 | 83 to 332 | 4 to 461 | 64 |
| useful length ms | 920 | 600 to 1200 | 550 to 1200 | 64 |
| gate hold ms | 720 | 600 to 1200 | 448 to 1200 | 64 |
| gate release ms | 5 | 5 to 130 | 5 to 212 | 64 |
| pitch tracked from ms | 80 | 35 to 100 | 18 to 293 | 62 |
| first tracked frame above tail st | -0.2 | -0.9 to 0.1 | -43.0 to 43.4 | 57 |
| fitted start Hz (extrapolated to onset) | 58 | 46 to 307 | 27 to 1256 | 47 |
| pitch end Hz | 58.5 | 49.1 to 113.3 | 41.9 to 826.8 | 47 |
| pitch time constant ms | 95 | 54 to 176 | 1 to 711 | 47 |
| pitch curvature | 3.00 | 3.00 to 3.00 | 0.99 to 3.00 | 47 |
| pitch settle ms (within 1 st) | 1 | 0 to 82 | 0 to 484 | 47 |
| pitch fit error cents | 15 | 8 to 178 | 1 to 1370 | 47 |
| punch centroid Hz | 777 | 432 to 987 | 266 to 1309 | 64 |
| tail centroid Hz | 870 | 734 to 1124 | 316 to 1401 | 64 |
| tail rolloff 85 % Hz | 1107 | 740 to 1431 | 336 to 1831 | 64 |
| tail flatness | 0.002 | 0.002 to 0.002 | 0.001 to 0.003 | 64 |
| harmonic to inharmonic dB | 15.2 | 10.9 to 20.9 | 4.8 to 25.9 | 55 |
| odd/even harmonics dB | +0.3 | -3.0 to +2.6 | -5.7 to +5.2 | 55 |
| harmonics within 30 dB | 43 | 21 to 57 | 6 to 103 | 55 |
| strongest bell Hz | 585 | 467 to 782 | 289 to 995 | 64 |
| strongest residual resonance Hz | 618 | 539 to 832 | 362 to 1627 | 64 |
| comb cepstral strength | 9.4 | 5.2 to 16.0 | 3.2 to 26.3 | 64 |
| comb delay ms | 18.18 | 10.21 to 20.42 | 1.54 to 24.26 | 64 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.3 | 64 |
| tail AM rate Hz | 6.8 | 4.4 to 14.2 | 4.0 to 81.1 | 63 |
| tail AM depth dB | 5.7 | 2.7 to 9.3 | 0.5 to 11.7 | 63 |
| tail FM rate Hz | 13.7 | 7.1 to 23.3 | 4.3 to 100.0 | 57 |
| tail FM depth cents | 116 | 61 to 263 | 8 to 404 | 57 |
| side/mid dB | -3.5 | -5.7 to -1.4 | -14.3 to 0.3 | 64 |
| side/mid 60 to 120 Hz dB | -4.1 | -7.3 to -1.4 | -19.5 to 1.1 | 64 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 25 | 25 to 25 | 64 |
| tail vs key token cents | +0 | +0 to +5 | -383 to +388 | 19 |

Pitch drop tracked in 11% of the full kicks (3 with a valid fit). Medians of those: tracked from 25 ms at 43.7 st above the tail, fitted start E5, time constant 73 ms, curvature 3.00, within 1 st of the tail after 114 ms.

Medoids: ref_35148a257f, ref_110ef8d302, ref_d5d8963180, ref_841d61ba89, ref_32dbf03e16. Outliers: 0.

#### microwave

30 full kicks (30 weighted). Hypothesis: Buzzy, digital, robotic, pulsating: fast wavetable or FM movement on the tail, 2 to 3 kHz presence bell, very hard clipping.

![microwave: tracked pitch curves and average spectrogram](img/analysis/microwave.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | 1.4 | -0.6 to 2.6 | -1.2 to 3.5 | 30 |
| true peak dBTP | 2.8 | 2.6 to 2.9 | 2.2 to 3.0 | 30 |
| true peak minus momentary dB | 1.2 | 0.0 to 3.3 | -0.9 to 4.0 | 30 |
| tok length ms | 4.5 | 3.0 to 16.0 | 2.0 to 30.0 | 30 |
| tok contrast dB | 3.0 | 0.0 to 6.7 | -4.2 to 28.2 | 30 |
| punch/tail boundary ms | 128 | 43 to 319 | 15 to 345 | 30 |
| useful length ms | 1152 | 600 to 1200 | 600 to 1200 | 30 |
| gate hold ms | 1012 | 600 to 1200 | 600 to 1200 | 30 |
| gate release ms | 5 | 5 to 110 | 5 to 145 | 30 |
| pitch tracked from ms | 40 | 29 to 71 | 10 to 374 | 29 |
| first tracked frame above tail st | 0.1 | 0.0 to 1.0 | -1.1 to 15.2 | 28 |
| fitted start Hz (extrapolated to onset) | 47 | 44 to 54 | 43 to 3145 | 23 |
| pitch end Hz | 43.3 | 43.0 to 48.3 | 39.6 to 64.6 | 23 |
| pitch time constant ms | 127 | 40 to 343 | 20 to 900 | 23 |
| pitch curvature | 3.00 | 3.00 to 3.00 | 1.89 to 3.00 | 23 |
| pitch settle ms (within 1 st) | 53 | 0 to 272 | 0 to 589 | 23 |
| pitch fit error cents | 32 | 11 to 52 | 3 to 1023 | 23 |
| punch centroid Hz | 441 | 251 to 752 | 108 to 2303 | 30 |
| tail centroid Hz | 946 | 416 to 1397 | 150 to 2204 | 30 |
| tail rolloff 85 % Hz | 1089 | 215 to 2015 | 117 to 3527 | 30 |
| tail flatness | 0.003 | 0.001 to 0.005 | 0.000 to 0.007 | 30 |
| harmonic to inharmonic dB | 13.3 | 11.3 to 16.3 | 8.7 to 18.3 | 27 |
| odd/even harmonics dB | +3.0 | -0.4 to +9.9 | -2.4 to +20.6 | 27 |
| harmonics within 30 dB | 28 | 6 to 88 | 6 to 126 | 27 |
| strongest bell Hz | 553 | 309 to 642 | 305 to 1735 | 30 |
| strongest residual resonance Hz | 656 | 562 to 978 | 445 to 1717 | 30 |
| comb cepstral strength | 12.7 | 7.9 to 16.9 | 3.2 to 25.1 | 30 |
| comb delay ms | 21.60 | 19.25 to 24.25 | 1.19 to 24.27 | 30 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 0.0 | 30 |
| tail AM rate Hz | 4.6 | 4.0 to 6.8 | 4.0 to 13.7 | 30 |
| tail AM depth dB | 2.7 | 1.8 to 4.0 | 0.4 to 6.4 | 30 |
| tail FM rate Hz | 9.3 | 5.5 to 15.0 | 4.0 to 20.1 | 28 |
| tail FM depth cents | 76 | 51 to 119 | 16 to 318 | 28 |
| side/mid dB | -6.4 | -10.7 to -3.3 | -13.4 to -1.2 | 30 |
| side/mid 60 to 120 Hz dB | -3.0 | -6.3 to -1.8 | -11.2 to 1.8 | 30 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 25 | 25 to 25 | 25 to 25 | 30 |
| tail vs key token cents | +1 | -4 to +5 | -112 to +302 | 12 |

Pitch drop tracked in 7% of the full kicks (too few for statistics).

Medoids: ref_50e9ecc899, ref_7fe24a8701, ref_7aed507734, ref_6ef96efd03, ref_39582a0291. Outliers: 0.

#### krach

4 kick estimates from 4 drops of 3 private tracks (79 hits averaged; mix-extracted, half weight). Hypothesis: Saw-based, very short hard knock, extremely long tail: sub-knock lane (bell cut 6 to 24 dB for 5 to 40 ms), saw tail with long hold.

No plots: 4 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 238 | 222 to 253 | 219 to 256 | 4 |
| gate hold ms | 358 | 348 to 378 | 341 to 396 | 4 |
| pitch tracked from ms | 182 | 88 to 242 | 50 to 245 | 4 |
| first tracked frame above tail st | 4.2 | -2.4 to 14.0 | -4.8 to 19.6 | 4 |
| fitted start Hz (extrapolated to onset) | 611 | 181 to 2824 | 37 to 3562 | 3 |
| pitch end Hz | 55.7 | 48.5 to 68.2 | 46.0 to 72.4 | 3 |
| pitch time constant ms | 59 | 16 to 65 | 2 to 66 | 3 |
| pitch curvature | 1.22 | 1.19 to 2.47 | 1.19 to 2.88 | 3 |
| pitch settle ms (within 1 st) | 182 | 48 to 210 | 3 to 219 | 3 |
| pitch fit error cents | 45 | 26 to 224 | 19 to 284 | 3 |
| punch centroid Hz | 150 | 127 to 195 | 121 to 224 | 4 |
| tail centroid Hz | 571 | 131 to 1110 | 131 to 1209 | 4 |
| tail rolloff 85 % Hz | 994 | 74 to 2199 | 70 to 2488 | 4 |
| tail flatness | 0.003 | 0.000 to 0.007 | 0.000 to 0.008 | 4 |
| harmonic to inharmonic dB | 10.7 | 8.1 to 14.3 | 8.1 to 15.3 | 4 |
| odd/even harmonics dB | -1.6 | -2.4 to +2.0 | -3.2 to +5.6 | 4 |
| harmonics within 30 dB | 18 | 13 to 29 | 10 to 38 | 4 |
| strongest bell Hz | 862 | 628 to 1585 | 515 to 2188 | 4 |
| strongest residual resonance Hz | 604 | 480 to 1400 | 375 to 2180 | 4 |
| comb cepstral strength | 4.3 | 3.9 to 6.9 | 3.7 to 9.3 | 4 |
| comb delay ms | 3.31 | 1.70 to 6.38 | 1.38 to 8.17 | 4 |
| tail AM rate Hz | 20.0 | 15.1 to 22.5 | 12.7 to 22.5 | 4 |
| tail AM depth dB | 3.7 | 2.5 to 6.4 | 2.0 to 8.5 | 4 |
| tail FM rate Hz | 18.1 | 15.4 to 19.5 | 13.2 to 20.5 | 4 |
| tail FM depth cents | 198 | 35 to 387 | 31 to 417 | 4 |

Pitch drop tracked in 50% of the full kicks (too few for statistics).

Medoids: mix_krach_4_d2_g1, mix_krach_4_d1_g1, mix_krach_1_d2_g1, mix_krach_2_d2_g1. Outliers: 0.

#### downtempo

2 kick estimates from 2 drops of 2 private tracks (99 hits averaged; mix-extracted, half weight). Hypothesis: 100 to 140 BPM, bigger and heavier: uptempo chain with a longer tail hold; tail length is tempo-relative (beats).

No plots: 2 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 271 | 171 to 371 | 171 to 371 | 2 |
| gate hold ms | 551 | 506 to 596 | 506 to 596 | 2 |
| pitch tracked from ms | 25 | 20 to 30 | 20 to 30 | 2 |
| first tracked frame above tail st | 9.2 | 0.3 to 18.1 | 0.3 to 18.1 | 2 |
| fitted start Hz (extrapolated to onset) | 115 | 42 to 187 | 42 to 187 | 2 |
| pitch end Hz | 46.9 | 41.1 to 52.6 | 41.1 to 52.6 | 2 |
| pitch time constant ms | 65 | 53 to 77 | 53 to 77 | 2 |
| pitch curvature | 2.25 | 1.49 to 3.00 | 1.49 to 3.00 | 2 |
| pitch settle ms (within 1 st) | 56 | 0 to 113 | 0 to 113 | 2 |
| pitch fit error cents | 34 | 4 to 64 | 4 to 64 | 2 |
| punch centroid Hz | 442 | 71 to 812 | 71 to 812 | 2 |
| tail centroid Hz | 475 | 96 to 855 | 96 to 855 | 2 |
| tail rolloff 85 % Hz | 909 | 98 to 1720 | 98 to 1720 | 2 |
| tail flatness | 0.003 | 0.000 to 0.007 | 0.000 to 0.007 | 2 |
| harmonic to inharmonic dB | 14.1 | 8.8 to 19.4 | 8.8 to 19.4 | 2 |
| odd/even harmonics dB | +1.7 | -1.8 to +5.2 | -1.8 to +5.2 | 2 |
| harmonics within 30 dB | 16 | 14 to 19 | 14 to 19 | 2 |
| strongest bell Hz | 627 | 369 to 884 | 369 to 884 | 2 |
| strongest residual resonance Hz | 671 | 457 to 885 | 457 to 885 | 2 |
| comb cepstral strength | 4.9 | 3.7 to 6.1 | 3.7 to 6.1 | 2 |
| comb delay ms | 12.66 | 1.04 to 24.27 | 1.04 to 24.27 | 2 |
| tail AM rate Hz | 7.7 | 6.1 to 9.3 | 6.1 to 9.3 | 2 |
| tail AM depth dB | 2.4 | 0.1 to 4.7 | 0.1 to 4.7 | 2 |
| tail FM rate Hz | 11.3 | 9.3 to 13.4 | 9.3 to 13.4 | 2 |
| tail FM depth cents | 126 | 8 to 243 | 8 to 243 | 2 |

Pitch drop tracked in 50% of the full kicks (too few for statistics).

Medoids: mix_downtempo_1_d1_g1, mix_downtempo_2_d1_g1. Outliers: 0.

#### helicopter

1 full kicks (1 weighted). Hypothesis: Transient-less zaag whose punch retriggers several times per beat.

No plots: 1 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.2 | -3.2 to -3.2 | -3.2 to -3.2 | 1 |
| true peak dBTP | 0.4 | 0.4 to 0.4 | 0.4 to 0.4 | 1 |
| true peak minus momentary dB | 3.7 | 3.7 to 3.7 | 3.7 to 3.7 | 1 |
| tok length ms | 30.0 | 30.0 to 30.0 | 30.0 to 30.0 | 1 |
| tok contrast dB | 10.2 | 10.2 to 10.2 | 10.2 to 10.2 | 1 |
| punch/tail boundary ms | 300 | 300 to 300 | 300 to 300 | 1 |
| useful length ms | 710 | 710 to 710 | 710 to 710 | 1 |
| gate hold ms | 585 | 585 to 585 | 585 to 585 | 1 |
| gate release ms | 125 | 125 to 125 | 125 to 125 | 1 |
| pitch tracked from ms | 135 | 135 to 135 | 135 to 135 | 1 |
| first tracked frame above tail st | 0.6 | 0.6 to 0.6 | 0.6 to 0.6 | 1 |
| fitted start Hz (extrapolated to onset) | 132 | 132 to 132 | 132 to 132 | 1 |
| pitch end Hz | 48.6 | 48.6 to 48.6 | 48.6 to 48.6 | 1 |
| pitch time constant ms | 91 | 91 to 91 | 91 to 91 | 1 |
| pitch curvature | 3.00 | 3.00 to 3.00 | 3.00 to 3.00 | 1 |
| pitch settle ms (within 1 st) | 128 | 128 to 128 | 128 to 128 | 1 |
| pitch fit error cents | 4 | 4 to 4 | 4 to 4 | 1 |
| punch centroid Hz | 348 | 348 to 348 | 348 to 348 | 1 |
| tail centroid Hz | 558 | 558 to 558 | 558 to 558 | 1 |
| tail rolloff 85 % Hz | 662 | 662 to 662 | 662 to 662 | 1 |
| tail flatness | 0.002 | 0.002 to 0.002 | 0.002 to 0.002 | 1 |
| harmonic to inharmonic dB | 13.9 | 13.9 to 13.9 | 13.9 to 13.9 | 1 |
| odd/even harmonics dB | -0.0 | -0.0 to -0.0 | -0.0 to -0.0 | 1 |
| harmonics within 30 dB | 58 | 58 to 58 | 58 to 58 | 1 |
| strongest bell Hz | 292 | 292 to 292 | 292 to 292 | 1 |
| strongest residual resonance Hz | 768 | 768 to 768 | 768 to 768 | 1 |
| comb cepstral strength | 29.8 | 29.8 to 29.8 | 29.8 to 29.8 | 1 |
| comb delay ms | 20.62 | 20.62 to 20.62 | 20.62 to 20.62 | 1 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 0.0 | 1 |
| tail AM rate Hz | 7.1 | 7.1 to 7.1 | 7.1 to 7.1 | 1 |
| tail AM depth dB | 0.1 | 0.1 to 0.1 | 0.1 to 0.1 | 1 |
| tail FM rate Hz | 19.3 | 19.3 to 19.3 | 19.3 to 19.3 | 1 |
| tail FM depth cents | 5 | 5 to 5 | 5 to 5 | 1 |
| side/mid dB | -24.7 | -24.7 to -24.7 | -24.7 to -24.7 | 1 |
| side/mid 60 to 120 Hz dB | -33.7 | -33.7 to -33.7 | -33.7 to -33.7 | 1 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 635 | 635 to 635 | 635 to 635 | 1 |

Pitch drop tracked in 0% of the full kicks (too few for statistics).

Medoids: ref_192273dfd5. Outliers: 0.

#### hard_techno

609 full kicks (609 weighted). Hypothesis: Main kick plus rumble: kick into a 3 to 5 s reverb, heavy distortion after, low-pass, sidechain, mono.

![hard_techno: tracked pitch curves and average spectrogram](img/analysis/hard_techno.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -7.1 | -8.7 to -4.6 | -12.0 to -2.3 | 609 |
| true peak dBTP | 0.0 | -0.0 to 0.5 | -1.2 to 3.7 | 609 |
| true peak minus momentary dB | 7.4 | 5.4 to 9.0 | 2.6 to 11.7 | 609 |
| tok length ms | 10.0 | 6.0 to 18.0 | 4.0 to 30.0 | 609 |
| tok contrast dB | 33.5 | 19.4 to 51.9 | 6.0 to 71.2 | 609 |
| punch/tail boundary ms | 104 | 30 to 191 | 19 to 320 | 609 |
| useful length ms | 375 | 250 to 400 | 175 to 750 | 609 |
| gate hold ms | 235 | 140 to 380 | 95 to 425 | 609 |
| gate release ms | 55 | 10 to 115 | 5 to 255 | 609 |
| pitch tracked from ms | 90 | 35 to 155 | 20 to 230 | 492 |
| first tracked frame above tail st | 5.4 | 0.1 to 15.0 | -0.4 to 26.5 | 465 |
| fitted start Hz (extrapolated to onset) | 138 | 58 to 303 | 28 to 3197 | 325 |
| pitch end Hz | 48.7 | 43.6 to 52.1 | 38.4 to 58.1 | 325 |
| pitch time constant ms | 86 | 57 to 136 | 21 to 277 | 325 |
| pitch curvature | 2.71 | 1.61 to 3.00 | 0.68 to 3.00 | 325 |
| pitch settle ms (within 1 st) | 140 | 93 to 180 | 0 to 256 | 325 |
| pitch fit error cents | 19 | 9 to 33 | 3 to 70 | 325 |
| punch centroid Hz | 200 | 126 to 349 | 81 to 970 | 609 |
| tail centroid Hz | 79 | 58 to 101 | 47 to 254 | 609 |
| tail rolloff 85 % Hz | 79 | 70 to 104 | 53 to 192 | 609 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 609 |
| harmonic to inharmonic dB | 13.7 | 9.2 to 18.3 | 5.3 to 26.5 | 432 |
| odd/even harmonics dB | +0.0 | -5.3 to +5.3 | -13.3 to +14.9 | 432 |
| harmonics within 30 dB | 4 | 2 to 8 | 1 to 16 | 432 |
| strongest bell Hz | 456 | 293 to 943 | 211 to 5927 | 602 |
| strongest residual resonance Hz | 826 | 444 to 3504 | 246 to 9961 | 577 |
| comb cepstral strength | 6.8 | 4.0 to 14.9 | 3.0 to 51.0 | 609 |
| comb delay ms | 5.94 | 1.71 to 11.96 | 0.98 to 20.50 | 609 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 609 |
| tail AM rate Hz | 13.2 | 9.8 to 17.6 | 5.6 to 29.0 | 477 |
| tail AM depth dB | 2.1 | 0.9 to 3.8 | 0.3 to 8.3 | 477 |
| tail FM rate Hz | 13.2 | 9.8 to 17.6 | 5.6 to 21.8 | 359 |
| tail FM depth cents | 73 | 28 to 211 | 7 to 607 | 359 |
| side/mid dB | -40.8 | -87.7 to -22.1 | -136.2 to -11.5 | 602 |
| side/mid 60 to 120 Hz dB | -52.0 | -107.6 to -30.8 | -147.0 to -14.3 | 602 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 159 | 25 to 318 | 25 to 1008 | 315 |
| tail vs key token cents | +0 | -19 to +17 | -117 to +171 | 45 |

Pitch drop tracked in 55% of the full kicks (191 with a valid fit). Medians of those: tracked from 40 ms at 12.5 st above the tail, fitted start F#3, time constant 69 ms, curvature 2.00, within 1 st of the tail after 140 ms.

Medoids: ref_c97c29966d, ref_536f774ff2, ref_4631368cfb, ref_7555a3d409, ref_d7e9fcb583. Outliers: 8.

#### schranz

115 full kicks (115 weighted). Hypothesis: Attack, body and rumble; dense hard techno.

![schranz: tracked pitch curves and average spectrogram](img/analysis/schranz.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.7 | -7.7 to -3.6 | -16.4 to -2.2 | 115 |
| true peak dBTP | -0.1 | -0.7 to 0.3 | -0.9 to 2.7 | 115 |
| true peak minus momentary dB | 4.9 | 4.0 to 7.3 | 3.1 to 16.1 | 115 |
| tok length ms | 14.0 | 10.0 to 24.0 | 4.2 to 30.0 | 115 |
| tok contrast dB | 15.4 | 10.9 to 21.3 | 4.2 to 27.1 | 115 |
| punch/tail boundary ms | 185 | 110 to 285 | 19 to 353 | 115 |
| useful length ms | 400 | 375 to 425 | 209 to 750 | 115 |
| gate hold ms | 375 | 324 to 400 | 127 to 415 | 115 |
| gate release ms | 15 | 5 to 60 | 5 to 346 | 115 |
| pitch tracked from ms | 100 | 45 to 190 | 25 to 280 | 90 |
| first tracked frame above tail st | 1.1 | 0.0 to 11.3 | -0.9 to 22.4 | 69 |
| fitted start Hz (extrapolated to onset) | 173 | 61 to 828 | 28 to 3264 | 57 |
| pitch end Hz | 51.7 | 47.5 to 55.6 | 40.3 to 62.6 | 57 |
| pitch time constant ms | 77 | 55 to 139 | 12 to 304 | 57 |
| pitch curvature | 2.70 | 1.48 to 3.00 | 0.65 to 3.00 | 57 |
| pitch settle ms (within 1 st) | 138 | 102 to 189 | 0 to 282 | 57 |
| pitch fit error cents | 19 | 9 to 32 | 3 to 82 | 57 |
| punch centroid Hz | 165 | 121 to 238 | 76 to 710 | 115 |
| tail centroid Hz | 141 | 77 to 260 | 50 to 585 | 115 |
| tail rolloff 85 % Hz | 105 | 72 to 242 | 63 to 860 | 115 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 115 |
| harmonic to inharmonic dB | 12.4 | 8.7 to 18.4 | 6.5 to 28.5 | 65 |
| odd/even harmonics dB | +4.4 | -0.5 to +9.5 | -3.1 to +20.6 | 65 |
| harmonics within 30 dB | 6 | 4 to 14 | 2 to 34 | 65 |
| strongest bell Hz | 510 | 351 to 1007 | 190 to 7929 | 115 |
| strongest residual resonance Hz | 867 | 476 to 4377 | 223 to 8987 | 115 |
| comb cepstral strength | 4.0 | 3.1 to 6.8 | 2.6 to 16.8 | 115 |
| comb delay ms | 5.21 | 1.95 to 9.58 | 1.11 to 19.09 | 115 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 115 |
| tail AM rate Hz | 13.7 | 9.3 to 19.5 | 5.6 to 29.2 | 92 |
| tail AM depth dB | 1.5 | 0.8 to 3.4 | 0.3 to 6.9 | 92 |
| tail FM rate Hz | 13.2 | 9.5 to 17.6 | 6.4 to 23.4 | 57 |
| tail FM depth cents | 94 | 23 to 204 | 5 to 424 | 57 |
| side/mid dB | -18.8 | -21.4 to -16.0 | -65.7 to -5.0 | 98 |
| side/mid 60 to 120 Hz dB | -31.9 | -41.5 to -18.6 | -75.2 to -3.0 | 98 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 40 | 25 to 200 | 25 to 318 | 91 |

Pitch drop tracked in 41% of the full kicks (26 with a valid fit). Medians of those: tracked from 38 ms at 15.7 st above the tail, fitted start B3, time constant 64 ms, curvature 1.84, within 1 st of the tail after 134 ms.

Medoids: ref_38aed11cd4, ref_313de7c492, ref_05c25cb358, ref_940de6ffc6, ref_ee84c326d0. Outliers: 0.

#### reverse_bass_techno

99 full kicks (99 weighted). Hypothesis: Hard techno kick with a reverse bass: offbeat woofy bass under the kick, low-pass, distortion before the filter, mono; see reverse_bass and hard_techno.

![reverse_bass_techno: tracked pitch curves and average spectrogram](img/analysis/reverse_bass_techno.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -5.3 | -6.9 to -3.8 | -9.0 to -2.2 | 99 |
| true peak dBTP | -0.0 | -0.2 to 0.4 | -0.4 to 3.7 | 99 |
| true peak minus momentary dB | 5.3 | 4.1 to 7.3 | 2.7 to 9.7 | 99 |
| tok length ms | 10.0 | 6.0 to 15.0 | 2.0 to 30.0 | 99 |
| tok contrast dB | 14.2 | -3.8 to 33.1 | -20.2 to 64.0 | 99 |
| punch/tail boundary ms | 199 | 144 to 239 | 89 to 325 | 99 |
| useful length ms | 450 | 390 to 515 | 375 to 811 | 99 |
| gate hold ms | 378 | 372 to 420 | 346 to 433 | 99 |
| gate release ms | 35 | 11 to 75 | 5 to 236 | 99 |
| pitch tracked from ms | 30 | 15 to 150 | 10 to 226 | 98 |
| first tracked frame above tail st | 0.1 | -0.0 to 1.5 | -0.4 to 21.8 | 97 |
| fitted start Hz (extrapolated to onset) | 48 | 43 to 110 | 39 to 1546 | 84 |
| pitch end Hz | 45.3 | 43.4 to 49.1 | 37.8 to 58.7 | 84 |
| pitch time constant ms | 112 | 72 to 209 | 14 to 743 | 84 |
| pitch curvature | 3.00 | 2.52 to 3.00 | 0.53 to 3.00 | 84 |
| pitch settle ms (within 1 st) | 0 | 0 to 151 | 0 to 228 | 84 |
| pitch fit error cents | 9 | 5 to 23 | 1 to 49 | 84 |
| punch centroid Hz | 113 | 82 to 166 | 51 to 461 | 99 |
| tail centroid Hz | 97 | 72 to 145 | 53 to 398 | 99 |
| tail rolloff 85 % Hz | 98 | 70 to 162 | 60 to 346 | 99 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.002 | 99 |
| harmonic to inharmonic dB | 15.3 | 12.0 to 19.1 | 5.8 to 27.6 | 97 |
| odd/even harmonics dB | +0.4 | -2.7 to +5.2 | -6.5 to +10.7 | 97 |
| harmonics within 30 dB | 13 | 7 to 22 | 4 to 37 | 97 |
| strongest bell Hz | 348 | 246 to 480 | 176 to 1202 | 99 |
| strongest residual resonance Hz | 536 | 387 to 885 | 246 to 5650 | 98 |
| comb cepstral strength | 13.8 | 7.6 to 30.3 | 4.0 to 73.6 | 99 |
| comb delay ms | 20.40 | 15.51 to 22.89 | 1.34 to 24.29 | 99 |
| secondary onsets | 2.0 | 0.0 to 3.0 | 0.0 to 6.0 | 99 |
| tail AM rate Hz | 10.7 | 8.8 to 13.2 | 6.8 to 18.6 | 85 |
| tail AM depth dB | 0.9 | 0.5 to 2.8 | 0.3 to 5.3 | 85 |
| tail FM rate Hz | 10.7 | 8.8 to 15.1 | 7.3 to 19.8 | 84 |
| tail FM depth cents | 28 | 15 to 64 | 5 to 180 | 84 |
| side/mid dB | -24.6 | -29.8 to -18.8 | -51.4 to -11.5 | 95 |
| side/mid 60 to 120 Hz dB | -36.3 | -52.6 to -25.3 | -81.2 to -14.7 | 95 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 200 | 32 to 252 | 25 to 504 | 80 |
| tail vs key token cents | -1 | -1 to -0 | -2 to -0 | 6 |

Pitch drop tracked in 25% of the full kicks (20 with a valid fit). Medians of those: tracked from 58 ms at 16.4 st above the tail, fitted start D3, time constant 88 ms, curvature 2.54, within 1 st of the tail after 149 ms.

Medoids: ref_a4825af62e, ref_c145775d7d, ref_e6c2996b24, ref_d206927e93, ref_36db73221c. Outliers: 0.

#### jumpstyle

21 full kicks (21 weighted). Hypothesis: Bouncy 909 kick plus clap.

![jumpstyle: tracked pitch curves and average spectrogram](img/analysis/jumpstyle.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -5.0 | -6.2 to -4.5 | -7.0 to -3.8 | 21 |
| true peak dBTP | 0.0 | -0.1 to 0.6 | -0.2 to 2.2 | 21 |
| true peak minus momentary dB | 5.3 | 4.8 to 6.4 | 4.3 to 7.7 | 21 |
| tok length ms | 30.0 | 28.0 to 30.0 | 13.3 to 30.0 | 21 |
| tok contrast dB | 9.7 | 7.3 to 11.7 | 5.0 to 14.7 | 21 |
| punch/tail boundary ms | 335 | 191 to 370 | 136 to 410 | 21 |
| useful length ms | 800 | 800 to 800 | 800 to 800 | 21 |
| gate hold ms | 430 | 404 to 458 | 280 to 501 | 21 |
| gate release ms | 165 | 129 to 206 | 109 to 238 | 21 |
| pitch tracked from ms | 100 | 70 to 125 | 53 to 240 | 21 |
| first tracked frame above tail st | 2.8 | 0.8 to 10.7 | -0.9 to 15.1 | 21 |
| fitted start Hz (extrapolated to onset) | 134 | 72 to 348 | 33 to 3586 | 17 |
| pitch end Hz | 51.3 | 48.1 to 54.6 | 43.6 to 57.4 | 17 |
| pitch time constant ms | 84 | 56 to 113 | 12 to 175 | 17 |
| pitch curvature | 2.77 | 1.52 to 3.00 | 0.83 to 3.00 | 17 |
| pitch settle ms (within 1 st) | 149 | 115 to 170 | 38 to 191 | 17 |
| pitch fit error cents | 34 | 26 to 52 | 10 to 109 | 17 |
| punch centroid Hz | 136 | 113 to 210 | 82 to 298 | 21 |
| tail centroid Hz | 60 | 55 to 64 | 52 to 75 | 21 |
| tail rolloff 85 % Hz | 70 | 70 to 73 | 68 to 100 | 21 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.000 | 21 |
| harmonic to inharmonic dB | 19.8 | 13.6 to 24.0 | 3.8 to 36.3 | 21 |
| odd/even harmonics dB | +1.7 | -5.2 to +4.9 | -20.6 to +9.6 | 21 |
| harmonics within 30 dB | 4 | 3 to 5 | 2 to 6 | 21 |
| strongest bell Hz | 293 | 258 to 466 | 220 to 990 | 21 |
| strongest residual resonance Hz | 445 | 322 to 845 | 275 to 2700 | 21 |
| comb cepstral strength | 4.1 | 3.3 to 5.1 | 2.8 to 16.5 | 21 |
| comb delay ms | 10.83 | 2.14 to 17.79 | 1.12 to 21.30 | 21 |
| secondary onsets | 1.0 | 0.0 to 1.0 | 0.0 to 1.0 | 21 |
| tail AM rate Hz | 9.0 | 5.9 to 11.2 | 4.3 to 20.7 | 18 |
| tail AM depth dB | 1.1 | 0.3 to 8.0 | 0.2 to 11.7 | 18 |
| tail FM rate Hz | 9.8 | 5.6 to 18.1 | 4.4 to 20.3 | 18 |
| tail FM depth cents | 69 | 15 to 957 | 8 to 1275 | 18 |
| side/mid dB | -44.9 | -48.6 to -36.8 | -55.8 to -30.5 | 21 |
| side/mid 60 to 120 Hz dB | -55.3 | -64.5 to -47.8 | -71.6 to -41.2 | 21 |
| mono crossover Hz (lowest band with side/mid above -20 dB) | 800 | 504 to 1008 | 126 to 1534 | 14 |
| tail vs key token cents | -11 | -32 to +114 | -211 to +339 | 12 |

Pitch drop tracked in 43% of the full kicks (8 with a valid fit). Medians of those: tracked from 75 ms at 10.7 st above the tail, fitted start A3, time constant 84 ms, curvature 1.78, within 1 st of the tail after 167 ms.

Medoids: ref_efb1d8b3e4, ref_9ab4bb18b3, ref_5926c52bdc, ref_10504aecc4, ref_92a07b2e89. Outliers: 0.

#### hardtek

7 kick estimates from 6 drops of 3 private tracks (126 hits averaged; mix-extracted, half weight). Hypothesis: French free-party kick (adjacent, low priority).

![hardtek: tracked pitch curves and average spectrogram](img/analysis/hardtek.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 206 | 147 to 223 | 91 to 316 | 7 |
| gate hold ms | 306 | 296 to 324 | 196 to 331 | 7 |
| pitch tracked from ms | 40 | 25 to 55 | 20 to 75 | 6 |
| first tracked frame above tail st | -0.1 | -0.4 to 1.0 | -0.4 to 3.8 | 5 |
| fitted start Hz (extrapolated to onset) | 47 | 46 to 47 | 46 to 49 | 5 |
| pitch end Hz | 47.4 | 45.0 to 47.5 | 39.0 to 47.7 | 5 |
| pitch time constant ms | 155 | 124 to 176 | 47 to 177 | 5 |
| pitch curvature | 3.00 | 2.80 to 3.00 | 2.64 to 3.00 | 5 |
| pitch settle ms (within 1 st) | 0 | 0 to 49 | 0 to 196 | 5 |
| pitch fit error cents | 26 | 10 to 32 | 9 to 37 | 5 |
| punch centroid Hz | 320 | 72 to 469 | 68 to 1052 | 7 |
| tail centroid Hz | 1172 | 123 to 1297 | 109 to 2929 | 7 |
| tail rolloff 85 % Hz | 1252 | 142 to 1795 | 122 to 5448 | 7 |
| tail flatness | 0.002 | 0.000 to 0.009 | 0.000 to 0.023 | 7 |
| harmonic to inharmonic dB | 8.6 | 8.0 to 9.8 | 7.4 to 11.8 | 5 |
| odd/even harmonics dB | +3.1 | -2.1 to +6.5 | -4.7 to +10.8 | 5 |
| harmonics within 30 dB | 14 | 12 to 16 | 10 to 17 | 5 |
| strongest bell Hz | 568 | 234 to 857 | 234 to 885 | 7 |
| strongest residual resonance Hz | 873 | 829 to 1146 | 480 to 1230 | 7 |
| comb cepstral strength | 4.2 | 3.5 to 5.9 | 3.0 to 8.7 | 7 |
| comb delay ms | 2.42 | 1.43 to 4.03 | 1.17 to 4.48 | 7 |
| tail AM rate Hz | 15.1 | 10.7 to 19.5 | 10.7 to 19.5 | 2 |
| tail AM depth dB | 1.5 | 0.5 to 2.6 | 0.5 to 2.6 | 2 |
| tail FM rate Hz | 10.7 | 10.7 to 10.7 | 10.7 to 10.7 | 1 |
| tail FM depth cents | 81 | 81 to 81 | 81 to 81 | 1 |

Pitch drop tracked in 20% of the full kicks (too few for statistics).

Medoids: mix_hardtek_4_d1_g2, mix_hardtek_1_d3_g1, mix_hardtek_4_d2_g1, mix_hardtek_4_d1_g1, mix_hardtek_1_d2_g1. Outliers: 0.

#### hardtekk

Uses the hardtek data (see there). Hypothesis: German hardtekk kick (adjacent, low priority).

<!-- auto:end -->
