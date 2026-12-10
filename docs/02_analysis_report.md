# Analysis report (BRIEF 5)

Phase 2 analysis of the private reference library (MILESTONE 2). Everything below is statistics over anonymised ids; no file, folder or pack names appear here. Per-style numbers come from `data/targets/<style>.json` (`kicklab targets`); the generated tables and plots at the end come from `kicklab report`.

## Summary

- **Re-run in the PR #19 fix round (D-178 to D-185).** The pitch tracker, segmentation, retrigger, modulation, stereo and spectral analyzers were rewritten after the acceptance review, and the whole feature cache (20548 contents, feature version 6) was recomputed, the 41 targets and the generated part of this report regenerated. Every number in this hand-written part was re-read from that run, not carried over; the verdicts were re-judged against it and several moved (see the verdict tables and D-184). Where an earlier claim could not be reproduced it was changed or dropped, and the places where a result became uncertain are listed in the last bullet of this summary.
- 20548 unique kick contents analysed (6691 full kicks, 11349 kick parts, 1199 kick FX, 1309 loops and rolls), 4 failures (silent files, D-185). The selection is the first run's (21692 contents) regrouped under D-161: bare natural letters group with their sharps (187 pitched-copy groups), so fewer copies count as separate samples. Pitched copies count once, with the weight of their group; every full kick therefore has weight 1 here, and the corpus-wide percentages below are shares of the 6688 analysed library full kicks (the three failed full kicks and the mix estimates are not in them). Wall time 61 minutes at 5.64 files per second with 11 worker processes on the reference machine (i5-12400F); the first run took 30 minutes because the pitch tracker now works on a time-warped copy of each kick (about 0.7 s per kick).
- 29 of 41 styles have library samples, 28 with at least 20 full kicks. Helicopter has one full kick, microwave 30. The 41 style ids include `reverse_bass_techno` (D-160; 99 library kicks) and `color_zaag` (no library kicks, brief-only). Stubs carry `"no_samples": true` (D-182): three brief-only (screech by request, color zaag, crossbreed) and three derived (speedcore, terrorcore, industrial hardcore).
- Five styles without library kicks are measured from kicks extracted from the drops of private song sources (D-037): barrel, klaplong, krach, downtempo and hardtek (hardtekk reads the hardtek data). 23 accepted estimates from 13 of 15 tracks average 657 kick hits in total (barrel 3 estimates, klaplong 7, krach 4, downtempo 2, hardtek 7). They are flagged `"source": "mix_extracted"`, `"verified_by_data": "partial"` and count at half weight, so each of these styles rests on 2 to 7 estimates from 1 to 4 tracks. Speedcore and terrorcore are derived from hardcore by tempo rescaling, industrial hardcore from hardcore plus industrial textures (D-039). Mainstream has 210 library kicks from a private folder override (D-038, D-039 update). Crossbreed and screech stay brief-only (screech by request).
- **Tail pitch is the most reliable measurement.** 85 percent of full kicks have a confident tail pitch (5662 of 6688); 70 percent of those sit between F1 and C2 (median G1, about 49 Hz), and 78 percent of the 1187 files with a key token have their tail on the root or the fifth of that key within 50 cents (76 percent on the root alone, so the fifth adds little; median deviation 12 cents). The voiced trackers agree on a median of 96 percent of tail frames.
- **The tail sweeps in about half of the kicks, and how often depends on the construction.** A drop is a first tracked frame at least 3 semitones above the tail: it is seen in 54 percent of the 5662 full kicks with a tail pitch. Single-oscillator and sample-style kicks mostly sweep: laser 91 percent, gabber, hard techno and reverse bass 89, hardpsy 85, schranz 82, jumpstyle 81, hardcore 78. Layered hardstyle and rawstyle kicks mostly do not: euphoric 28 percent, raw 42, tonal 47, zaag 7. In those the first trackable frame comes late (median 105 ms for euphoric, 115 ms for raw) and in 47 percent of euphoric and 32 percent of raw kicks the tail is already within 1 semitone of its note there. The high content before that is read as a separate punch layer (noise-like, or a steady tone), not a continuous sweep of the tail oscillator. That reading is an inference: nothing before 30 ms is ever tracked (D-178), so a sweep that ends before the first trackable frame cannot be told from no sweep.
- **Where a drop is tracked it settles in a median 154 ms** (IQR 119 to 216; 56 percent of the 2606 fitted drops settle between 100 and 200 ms, 70 percent within 200 ms). Style medians run from 115 to 324 ms over the 23 styles with at least 10 fitted drops: 14 of them between 130 and 170 ms, laser 324 ms, gated 230, industrial 217, uptempo zaag 178, tonal 177; millennium (115) and early hardstyle (123) are fastest. The BRIEF "100 to 200 ms" rule for the punch sweep is therefore a typical range, not a universal one. The fall is mostly a plain exponential: corpus median curvature 1.0 (IQR 1.0 to 2.3), median time constant 61 ms (style medians 34 to 108 ms). A stretched fall (style median curvature 1.5 or more) appears in 6 of the 23 styles (reverse bass, raw, euphoric, frenchcore, mainstream, tonal). The curvature numbers say little about shape: the fit tries curvature 1 first and keeps a free curvature only where it clearly helps (D-178), and a fast stretched fall is not observable after 30 ms (D-179). The fitted start is an extrapolation back to the onset: of the fitted drops 52 percent start above C5, 14 percent between C4 and C5, 34 percent below C4.
- Pitch fits are of mixed quality: 72 percent of full kicks have a fitted envelope, with a median fit error of 26 cents (IQR 7 to 173 cents), so a quarter of the fits are poor and the per-style start, end and time constant rest on the better half. A median of 6 percent of the frames with two voiced trackers is rejected for disagreement (mean 13 percent).
- Labels separate weakly: leave-one-out nearest-centroid accuracy of the combined feature space is 32 percent over 28 styles (chance 18) and 49 percent over 5 families (chance 39); handcrafted features alone reach 27 and 45 percent, the embedding alone 24 and 46. Styles overlap heavily inside a family, so presets are fitted to medoids and ranges, not to one style mean.
- **Uncertain or not judgeable.** (1) Styles with few files: helicopter (one full kick: no verdict possible), jumpstyle 21, microwave 30, mid-intro 32; most of the per-style pitch-drop statistics of kloenk (9 fits), zaag (7), color (1), uptempo bounce (3) and microwave (4) rest on a handful of fits. (2) The five mix-only styles rest on half-weight estimates from 1 to 4 tracks: klaplong, krach, downtempo and hardtek on 2 to 7 estimates, barrel on one track, and the level, stereo, transient, length, gate and retrigger features are excluded; their verdicts are weak. (3) Derived styles (speedcore, terrorcore, industrial hardcore) and hardtekk (which reads hardtek) have no data of their own: their hypotheses are kept unchanged and only the derivation is shown. (4) Screech, color zaag and crossbreed have no samples: hypotheses kept, presets stay `"verified": false`. (5) The "tail starts around C4 to C5" claim cannot be observed (nothing before 30 ms is tracked); only the extrapolated fit speaks to it. (6) Tail pitch is confident in only 51 percent of laser, 62 percent of unspecified hardstyle and 20 percent of color kicks, so their pitch statistics describe a subset. (7) Tail AM and FM rates are searched from 4 Hz upward; medians near 4.6 to 4.9 Hz (mainstream, microwave, piep) sit close to that floor. (8) Mono files enter the stereo statistics at a -120 dB side/mid floor and the mono crossover sentinel of 20000 Hz (D-180), so quartiles of side/mid and crossover include them (13 percent of full kicks are fully mono); this report quotes medians and quartiles, never means.

## Method

Files are opened read-only, decoded and resampled to 48 kHz in memory (at most 3 s per one-shot, 16 s per loop); nothing is written to the library or copied elsewhere. Per-file features (BRIEF 5.1 to 5.10, definitions in D-030 to D-034, revised by D-178 to D-181):

1. Loudness: integrated, short-term and momentary maximum LUFS (BS.1770), 4x true peak, crest (true peak minus momentary maximum). Non-finite samples count as silence and the maxima are clamped at the floor (D-180).
2. RMS envelope on a 1 ms grid for the first 50 ms, then 5 ms; the decay time constant is a line through the dB envelope between 3 and 30 dB below the peak (D-180).
3. Segmentation: onset, tok length and contrast, punch/tail boundary (median of spectral flux, envelope knee and pitch settle; a clear broken-stick knee, found by a two-line least-squares fit, wins, D-180), hold, release, gate type.
4. Pitch (D-178): nothing before 30 ms after the onset is ever tracked, output or fitted, whatever the tok length. Each kick gets one pitch model from a first pYIN pass and a robust exponential fit refined from the instantaneous frequency; the signal is then resampled along that model so its pitch is constant (a time-warped copy), and pYIN (on a 1 kHz low-passed copy), subharmonic summation and PESTO (neural, CPU, pinned) all measure that steady copy. A frame counts when at least two voiced trackers agree within 50 cents (25 cents for the two-tracker fallback); the reported pitch is the pYIN value. Frames with two voiced trackers that disagree are rejected and counted (`pitch_rejected_ratio`). The fit is a pure exponential in semitones (curvature 1) first; a free curvature is kept only if it cuts the RMS error to 0.75 of it and by at least 3 cents. Start, end, time constant, settle time and fit error come from that fit; the start is extrapolated to the onset. A "drop" is a first tracked frame at least 3 semitones above the tail pitch.
5. Spectrum over time: centroid, roll-off and flatness of tok, punch and tail; centroid at 50, 100, 200 and 400 ms; average log-mel image.
6. Harmonics and resonance: harmonic-to-inharmonic ratio, odd/even balance, harmonics within 30 dB, 16-harmonic profile; persistent spectral-envelope peaks ("bells") every 25 ms, with the kick's own harmonic partials masked and a frequency reported only if it is a peak in at least two frames (D-181); residual long-term spectrum after harmonic removal and its peaks; cepstral comb detection with a parabola-interpolated delay.
7. Time structure: secondary onsets (retriggers, refined to the rise of the high band, offset error under 0.3 ms on synthetic fixtures, D-180), offbeat bounce and tail length in beats where a BPM token exists; loop hits and inter-onset intervals.
8. AM and FM of the tail fundamental over the hold region (D-181): the carrier is demodulated by a sliding sinusoid fit over one period, then rate and depth are fitted jointly. AM depth is given in dB (`am_depth_db`, peak to peak of the envelope) and as a modulation index in percent (`am_depth_pct`); FM depth in cents. A scattering-transform experiment checks AM and FM rates on synthetic fixtures outside the fitting loop.
9. Stereo: side/mid per octave band and a mono crossover (interpolated in log frequency). A mono file reads -120 dB side/mid in every band and the crossover sentinel 20000 Hz (D-180), so mono files stay in the statistics instead of dropping out. Key consistency of the tail against the key token.
10. PANN Cnn14 embeddings, for clustering only (never in a fitting loss).

Pitch tracker agreement on full kicks (generated table below): where at least two trackers are voiced, all voiced trackers agree on a median of 96 percent of tail frames (83 percent frame-weighted); all three agree on a median of 45 percent (PESTO abstains above 450 Hz and on dense spectra); 70 percent of tail frames are accepted by the consensus. The median first tracked frame is 70 ms after the onset (60 ms over all one-shots), and the median fit error is 26 cents. On synthetic kicks (sine, tanh and saw sweeps, tau 20 to 100 ms) the shipped tracker was measured before the run: fitted start within 5 percent, end within 0.1 percent, time constant within 1.5 percent and fit error below 3 cents in the acceptance fixtures (D-178, D-179).

Mix-extracted kicks (D-037): song audio is decoded in memory from a private, git-ignored folder. The low-band onset envelope gives the tempo and a beat grid; drops are runs of at least 12 beats with a kick on the grid and a low-band level within 6 dB of the loudest run. One-beat windows are aligned on each kick by cross-correlation, grouped by tail note (tails are repitched per chord) and averaged; leads, vocals and noise not locked to the beat fall by 10 log10(N) dB. An estimate is accepted when the expected residual of the average (the per-hit residual minus 10 log10(N)) is -12 dB or lower and at least 12 hits were averaged. On synthetic mixes (a known kick under random leads at -6 dB and noise) the average recovers the tail pitch within 0.2 semitones, the hold within 15 ms and the -6 to -18 dB fall time within 15 percent. What a mix cannot give: absolute level and crest (the master), stereo (the rest of the mix), the transient (alignment jitter, hats), length and gate (the window ends at the next kick) and retriggers (beat-locked offbeat percussion survives the average). Those features are left out of mix-sourced targets; high-frequency features count at a quarter of a library kick. The mix kicks were re-extracted after the pitch rewrite.

Limitations: BPM tokens exist for only 699 full kicks, so tempo-relative measures (tail length in beats, retrigger offset in beats, offbeat bounce) rest on few files for most styles (uptempo, piep and laser have 5 or fewer). The mono crossover estimate reacts to low-level side energy in the lowest bands; the per-band side/mid ratios are more useful and are used in the overview. The cepstral comb delay is a fraction of the fundamental period in most styles (median 0.27 periods over all full kicks) and sits at about one period only in 7 of 29 styles (zaag, kloenk, mid-intro, reverse bass techno, uptempo bounce, frenchcore, microwave), where it is residual harmonic structure rather than evidence of a separate comb filter; the comb strength therefore says little about a comb in the other styles. Style labels come from names (D-013); a private list of likely mislabelled files exists for review by ear. Where a style has no samples its hypothesis is kept unchanged and its presets stay `"verified": false`.

## Universal anatomy against the data

| BRIEF 4 hypothesis | Verdict | Evidence (full kicks) |
|---|---|---|
| Tail falls to F1 to C2 and holds on the track key | Confirmed | 70 percent of confident tails between F1 and C2, median G1; 78 percent on the key token's root or fifth within 50 cents (76 percent on the root), median deviation 12 cents |
| Tail starts around C4 to C5 and falls within 100 to 200 ms | Refined | A drop is tracked in 54 percent of full kicks (85 to 91 percent in single-oscillator styles, 28 percent euphoric, 42 percent raw). Where it is, the fall settles in a median 154 ms (IQR 119 to 216; 56 percent between 100 and 200 ms). The start cannot be observed (nothing before 30 ms is tracked): at the median first tracked frame (45 ms) the pitch of those kicks is already about A2, and the extrapolated start is above C5 in 52 percent of the fits and between C4 and C5 in 14 percent. Layered kicks start the tail on its note; the high start belongs to the punch layer |
| Tok 5 to 15 ms | Refined | Median 18 ms, only 44 percent at 15 ms or shorter; 36 percent reach the 30 ms measurement cap (industrial, piep, uptempo bounce, mainstream, jumpstyle, color) |
| Everything below about 200 Hz mono | Confirmed for most styles | Side/mid in 60 to 120 Hz: median -31 dB, below -20 dB in 75 percent of full kicks; 13 percent are fully mono. Between -25 and -69 dB in hardstyle, raw, hardcore and techno styles (hardstyle -33, raw -26, hardcore -47, hard techno -53, millennium -69). Exceptions: uptempo bounce (-4 dB), microwave (-3), zaag (-17), piep (-22), industrial (-23) |
| Hard cut at the end | Refined | 51 percent hard cuts overall (37 percent gated fade, 11 percent natural decay); 66 to 89 percent in raw, frenchcore, zaag, reverse bass, mid-intro and hardpsy; under 5 percent in kloenk and color (natural or faded tails) |
| Loud, clipped masters | Confirmed | Momentary maximum between -10.9 and +1.7 LUFS per style (median -4.4), true peak median +1.3 dBTP; crest 0.6 to 1.4 dB in uptempo bounce, microwave and piep (very hard clipping), 9 to 13 dB in laser, tonal, hardstyle and color |

## Per-style findings and verdicts

Numbers are medians of full kicks (each counts once, see the Summary) unless stated. "Drop" = share of kicks whose first tracked frame is at least 3 semitones above the tail, with the median settle time of those. The verdict word is the first word of the cell (two words for "No samples" and "Not judged") and is the one logged for the style in D-184. The vocabulary is Confirmed, Refuted, Refined, No samples (brief-only, nothing measured) and Not judged: the derived styles (not measured, numbers scaled from another style) and helicopter (one kick) are Not judged, their hypotheses are kept and nothing is claimed about them.

### Hardstyle family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Euphoric | 574 | Confirmed, refined | Cleanest of the big styles (harmonic-to-inharmonic 16.5 dB versus 13.4 for raw), short tok (19 ms versus 28), punch centroid 331 Hz. The tail mostly holds its note (drop in 28 percent, first trackable frame at 105 ms, within 1 semitone of the tail in 47 percent): "pitch the tail only" matches a separate punch plus a flat repitched tail, with a sweeping minority. Tail A#1, 640 ms, 50 percent hard cut |
| Reverse bass | 85 | Confirmed | Darkest tail of the family (85 percent roll-off 79 Hz, centroid 149 Hz) as with a 250 to 400 Hz low-pass; secondary onsets in 67 percent of full kicks (kick plus offbeat bass hit), mono below 120 Hz (-37 dB), 89 percent hard cut |
| Mid-intro | 32 | Confirmed | Clean (harmonic-to-inharmonic 15.3 dB), drop in 68 percent, settle 166 ms, secondary onsets in 66 percent; few files |
| Laser | 92 | Confirmed, refined | Strongest and slowest sweep in the library: drop in 91 percent (of the 51 percent of kicks with a tail pitch), 31 semitones above the tail at the first tracked frame (40 ms), fitted start A5, time constant 108 ms, curvature 1.0 (plain exponential), settle 324 ms. The "open pitch decay" holds (settle 2 times mid-intro's 166 ms). "More linear" is not separable from a plain exponential with a long time constant: mid-intro fits the same curvature. The 380 Hz allpass dispersion is not visible (strongest bell 508 Hz, residual resonance 791 Hz) |
| Hardpsy | 132 | Confirmed | Secondary onsets in 89 percent (notes in a pattern), short 390 ms notes, strongest AM in the family (6.2 dB, next laser 3.1 dB) |
| Screech | 0 full | No samples | Brief-only (by request); hypothesis kept |
| Early hardstyle | 92 | Confirmed | Least distorted: harmonic-to-inharmonic 23.2 dB (highest), AM 0.9 dB, FM 15 cents (lowest), narrow (side/mid -45 dB overall, crossover about 2 kHz), long 827 ms tails, tail centroid 72 Hz |
| Hardstyle (unspecified) | 638 | Refined | Mixed bag (62 percent flagged as closer to another style); used as the family reference. The universal anatomy refines on it: tail pitch confident in only 62 percent, drop in 64 percent (settle 154 ms), tok 13 ms, tail G1, 36 percent hard cut |

### Rawstyle family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Raw | 1161 | Confirmed, refined | Long 455 ms tails, BPM 160 (191 files with a token), tail G1, odd harmonics dominate (+2.6 dB, weaker than gabber's +5.2), tok 28 ms, punch peaks ("bells") around 580 Hz and residual resonance around 730 Hz, inside the predicted 300 to 900 Hz growl band (60 and 52 percent of raw kicks have their strongest peak there). The tail often does not sweep (drop 42 percent, first trackable frame at 115 ms): the punch is a separate layer, as the construction describes |
| Gated | 304 | Refined | Wide punch: side/mid -3 dB at 500 to 1000 Hz and -2 dB at 1 to 2 kHz; drop tracked in 67 percent with a slow settle (230 ms); 44 percent hard cut, 40 percent gated fade. "No pitched tail" is refuted: 84 percent have a confident tail pitch (G1), as often as raw |
| Industrial | 540 | Confirmed | Noisiest raw style (harmonic-to-inharmonic 8.2 dB), long tok (30 ms cap), strongest tail FM in the family (257 cents), wide (side/mid -12 dB overall), 525 ms |
| Kloenk / PVC | 120 | Refined | Monotone (drop 12 percent), long 1.5 s natural or faded tails (natural 40 percent, gated fade 56 percent), very wide (side about equal to mid above 250 Hz), fast tail modulation (FM 27 Hz), the reverb, flanger and ring-mod construction. "Bassy" is not seen: the dominant measured pitch is a resonance around D#4 (311 Hz, tail centroid 1.4 kHz), only 23 percent of the tails fall between F1 and C2, and 27 percent have no confident tail pitch; pitch fits exist for 9 kicks only |
| Zaag | 123 | Confirmed | No transient sweep (drop 7 percent, tracked from 70 ms), rich harmonics (21 within 30 dB versus 10 for raw), brightness rises from 253 Hz at 100 ms to 662 Hz at 400 ms, 85 percent hard cut. The "narrow bells hunting harmonics" are not supported by the residual peak count (median 2 versus 1 for raw), and mono below 200 Hz holds only partly (side/mid -17 dB at 60 to 120 Hz) |
| Color | 66 | Confirmed | Gated: 145 ms long, almost never a hard cut (3 percent), no single pitch (20 percent with a tail pitch), high resonance around 1.4 kHz, wide (side/mid -3.7 dB), even harmonics dominate (-3.2 dB) |
| Color zaag | 0 | No samples | Brief-only (D-172): a color kick with a zaag tail; hypothesis kept, see color and zaag |
| Tonal | 224 | Confirmed, refined | One of the two steadiest tails (with early hardstyle): AM 0.7 dB, FM 23 cents; harmonic-to-inharmonic 15.5 dB (raw 13.4); 640 ms tails; less clipped (crest 8.9 dB). "Rumblier bass" is not visible in the spectrum: the tail centroid is higher than raw (188 versus 144 Hz) because harmonics sustain |
| Klaplong / pingpong | 7 mix estimates (4 tracks, 151 hits) | Refined, weak (mix) | At 160 BPM, 3 of 7 estimates show their first secondary onset at 0.50 beat (187 ms), the 1/8 offset; two more show one at 0.32 and 0.88 beat and two none. The library supports the 1/8 too (of 238 full-kick secondary onsets with a BPM token, 101 fall between 0.35 and 0.65 beats); a 1/16 offset (0.25 beat) is not seen. Unlike raw (drop 42 percent), all 7 estimates show a tracked drop (first frame 4 to 13 semitones above the tail at 35 to 80 ms; 6 usable fits: time constant 25 ms, settle 85 ms). Tail F#1 (E1 to A#1 across tracks), hold through the beat. Caution: offbeat percussion locked to the beat also survives the average, so the retrigger level and pitch offset are not taken from mixes |
| Barrel | 3 mix estimates (1 track, 202 hits) | Refined, weak (one track) | Cleanest extraction (average residual -28 dB for the two large estimates). The tail sits on G#1 with no downward sweep (the first tracked frame, at 140 ms, reads 2 to 6 semitones below the tail in all 3 estimates: not interpreted), holds the whole beat, and is only a little rougher than raw (harmonic-to-inharmonic 11.7 dB versus 13.4, 12 harmonics within 30 dB, fast FM at 14 Hz, 416 cents). The tail centroid falls from 327 Hz at 50 ms to 76 Hz at 200 ms, so a "bright tail end" is not seen in this track (the window ends at 356 ms and cannot show the end of a longer tail). The comb strength is the lowest of all styles (2.6, raw 5.0): no sign of a comb. Comb or tube resonator stays a hypothesis |

### Hardcore and uptempo family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Gabber | 124 | Confirmed | Strongest odd-harmonic dominance in the library (+5.2 dB, near-square overdrive), mono (side/mid -45 dB), 909-like sweep (drop 89 percent, fitted start D4, time constant 50 ms, settle 135 ms) |
| Hardcore (unspecified) | 203 | Confirmed | Drop 78 percent, settle 141 ms, mono (-47 dB), BPM 155 (80 tokens) |
| Millennium | 55 | Refined | The most mono style (side/mid -69 dB, 60 percent fully mono) with a short 365 ms tail and a low crest (3.1 dB against hardcore's 4.6: harder); "heavy reverb" is not visible as length or width |
| Frenchcore | 108 | Confirmed | BPM 200 (83 tokens), steady monotone tail (FM 30 cents, AM 0.9 dB), rich harmonics (40 within 30 dB versus 13 for uptempo), 77 percent hard cut |
| Uptempo (general) | 591 | Refined | Long 600 ms tails (426 ms hold), hard clipped (crest 5.8 dB), bright tails (centroid 440 Hz), strong tail modulation (AM 4.4 dB, FM 152 cents: as much AM as industrial, less FM). The tail notes are refuted: median G1, 64 percent between F1 and C2 and only 4 percent between D2 and A#2; the BPM claim rests on 5 tokens (all 200). The mainstream folder is a separate style (D-038) |
| Uptempo bounce | 64 | Confirmed | Tail AM 7.9 dB (43 percent index) at 6.6 Hz, which is a 1/8-note LFO at about 197 BPM; the hardest clipping in the library (crest 0.6 dB); wide even in the bass (side/mid -4 dB at 60 to 120 Hz), so the "mono sub" step is not universal |
| Uptempo zaag | 87 | Confirmed | Little sweep (drop 26 percent), bright tail (556 Hz), hard clipped (crest 2.6 dB), 4 residual resonance peaks; the bounce chain is weaker than bounce's (AM 5.1 dB against 7.9) but its rate is the same (6.7 Hz), so "lower" holds for depth and "shorter" does not show for rate |
| Piep | 75 | Confirmed | Resonant punch around 1.2 to 1.3 kHz (strongest bell 1290 Hz, residual resonance 1.2 kHz, centroid 682 Hz at 100 ms), BPM 210 (5 tokens), crest 1.4 dB |
| Microwave | 30 | Refined | Very hard clipping (crest 1.2 dB), buzzy bright tail (centroid 837 Hz), slow pulsating modulation (AM 4.8 Hz, close to the 4 Hz floor of the search band, depth 2.7 dB; FM 89 cents at 9.2 Hz), long 1.15 s tails, wide (side/mid -3 dB at 60 to 120 Hz). The 2 to 3 kHz presence bell is refuted: 17 percent of microwave kicks have a residual peak in that band, about the corpus norm (10 to 37 percent per style); drop in 14 percent from 4 fits |
| Helicopter | 1 | Not judged (one kick) | One full kick (no secondary onset in it, which a one-shot cannot test); hypothesis kept |
| Krach | 4 mix estimates (3 tracks, 79 hits) | Refined, weak (mix, lowest quality) | BPM 150 to 169 (median 160). Tail F#1 and A1 in the 2 estimates with a tail pitch (median G#1), holding the whole beat (hold 341 to 396 ms). The tail pitch is trackable from 35 to 50 ms in all 4 estimates and the first frame sits 17 to 19 semitones above the tail where a tail pitch exists, so the earlier reading (tail pitch only trackable 125 to 245 ms after the onset, as with a short knock) is not reproduced. The 5 to 40 ms sub-knock lane cannot be seen at all (nothing before 30 ms is tracked) and the "extremely long tail" is cut by the window. Tail AM 1 to 2 dB at 15 to 22 Hz |
| Downtempo / slowtempo | 2 mix estimates (2 tracks, 99 hits) | Refined, weak (mix) | The two tracks run at 100 and 80 BPM, below the brief's 100 to 140. The tail holds 506 and 596 ms, 0.84 and 0.79 beats: the tail fills a fixed share of the beat, which supports tail length in beats (two estimates only). Tails E1 and G1; one is flat, the other starts 13 semitones above its tail at 40 ms (settle 130 ms). The library supports the same rule (useful length 1.1 beats at 150 to 165 BPM, 1.3 beats at 185 to 215 BPM and 1.8 beats above 215 BPM, without the mainstream one-shots, which run about 1.4 s whatever their BPM token) |
| Mainstream | 210 | Refuted | One library folder (private override, D-039 update). Intense and buzzy: momentary maximum -0.9 LUFS, crest 2.5 dB (hard clipped), 35 harmonics within 30 dB (uptempo 13), flat harmonic profile (2nd to 16th harmonic 13 to 24 dB below the fundamental; uptempo 17 to 31). Steady: AM 1.6 dB, FM 27 cents (uptempo 4.4 dB and 152 cents). "Very wide" is refuted: side/mid -28 dB at 60 to 120 Hz and -15 dB at 1 to 2 kHz, no wider than uptempo (-25 and -10). "Separated from uptempo and frenchcore mostly by BPM" is refuted too: the 210 tokens (190 to 240, median 200) match frenchcore's 200 and uptempo's 200, and lie above the brief's 165 to 180; the measured range is kept and flagged, the brief is unchanged. Tail F#1, 78 percent between F1 and C2, drop in 42 percent (12 semitones, settle 133 ms), long one-shots (1.4 s useful, 1.27 s hold, 68 percent hard cut) |
| Speedcore, terrorcore | 0 | Not judged (derived, D-039, not measured) | Hardcore targets rescaled from 155 BPM to 300 (x0.52) and 245 BPM (x0.63): time constant 23 and 29 ms, settle 73 and 89 ms, hold capped at one beat (200 and 245 ms). Hypothesis kept |
| Industrial hardcore | 0 | Not judged (derived, D-039, not measured) | Hardcore body, pitch and envelope with the industrial noise and modulation features (harmonic-to-inharmonic 8.2 dB, FM 257 cents), 150 to 200 BPM. Hypothesis kept |
| Crossbreed | 0 | No samples | Hypothesis kept |

### Adjacent

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Hard techno | 609 | Confirmed | Mono low end (side/mid -53 dB at 60 to 120 Hz), dark tail (centroid 71 Hz), drop 89 percent (fitted start D#4, settle 163 ms), 588 loops |
| Reverse bass techno | 99 | Confirmed | Dark, mono techno kick with the reverse bass of its sibling: tail on F#1 (median MIDI note 30.1), tail centroid 97 Hz, roll-off 98 Hz, side/mid -37 dB at 60 to 120 Hz, 450 ms long, a median of 2 secondary onsets (reverse bass 1) and 63 percent hard cuts (reverse bass 89), loud (momentary maximum -5.3 LUFS, crest 5.3 dB), drop tracked in 51 percent |
| Schranz | 115 | Confirmed | Denser than hard techno (harmonic-to-inharmonic 9.3 dB against 10.8, 8 harmonics within 30 dB against 4, tail centroid 140 Hz against 71), drop 82 percent, 180 loops; the rumble part is not tested. Odd harmonics are not strong (+0.3 dB) |
| Jumpstyle | 21 | Confirmed | Clean 909 (harmonic-to-inharmonic 17.8 dB), secondary onsets in 67 percent (kick plus clap or bounce), 800 ms; few files |
| Hardtek | 7 mix estimates (3 tracks, 126 hits) | Refined, weak (mix), adjacent | BPM 180 to 200 (median 190). Flat tail on F#1 (drop tracked in 1 of 6 with a tail pitch), holding almost the whole beat (306 ms of 316). Bright (tail centroid about 1.2 kHz, partly hats: down-weighted) |
| Hardtekk | 0 | Refined, weak (hardtek data) | No separate source; flagged `"data_from": "hardtek"`, so it carries hardtek's verdict and numbers |

## MILESTONE 2: DSP blocks per style

Chosen from the measurements above and logged as D-035; revised where the re-run contradicted a choice, with the reasons in D-184. Common to all styles: a separate Punch layer and a Tail layer that holds the note (render and repitch), tail note range F1 to C2 following the key, tail length in beats, true-peak safety clipper, mono below the crossover (except where noted).

| Style | Punch | Tail and processing | Measured anchor |
|---|---|---|---|
| Euphoric | sine punch with a fast pitch envelope (about 10 semitones above the tail at 60 ms, settle about 130 ms), clean | flat repitched tail, EQ, 2 to 3 reprocess passes with soft distortion | drop 28 percent, settle 130 ms, harmonic-to-inharmonic 16.5 dB |
| Reverse bass | plain kick punch | saw or square bass, distortion then 250 to 400 Hz low-pass, retrigger on the offbeat | roll-off 79 Hz, secondary onsets 67 percent |
| Mid-intro, laser | sine with a long exponential pitch envelope (laser: tau about 108 ms, curvature 1, start about A5, settle 324 ms; mid-intro: tau 66 ms, settle 166 ms) | allpass disperser for laser bounce | laser drop 91 percent, settle 324 ms |
| Hardpsy | as euphoric | gated short notes from a pattern (retrigger) | secondary onsets 89 percent |
| Early hardstyle | sine punch | long clean tail, light saturation | harmonic-to-inharmonic 23.2 dB |
| Raw | sine punch with diode distortion and static flanger | triangle or sine tail, 400 to 500 Hz boost before distortion, growl band-pass lane 300 to 900 Hz, upward multiband, 3 to 5 reprocess passes | bells about 580 Hz, residual resonance about 730 Hz, odd harmonics +2.6 dB |
| Gated | distorted wide punch | pitched rumble on the key note (G1, as raw: 84 percent have a tail pitch), 100 percent wet reverb with gain lane, formant-lowered second reverb, hard clip, stereo widener above 250 Hz | side/mid -2 dB at 1 to 2 kHz, tail pitch 84 percent, settle 230 ms |
| Industrial | sine click plus club-kick rumble, wavefolder | static phaser hollowing, 300 Hz cut, two distortions, late rumble, noise-friendly chain | harmonic-to-inharmonic 8.2 dB, FM 257 cents |
| Kloenk | static saw punch, diode, bass flanger, ring mod | reverb tail of about 1.5 s whose high cut stays above the measured roll-off (2.2 kHz), inflator, soft clip, wide stereo | 1.5 s natural or faded tails, side about equal to mid, tail centroid 1.4 kHz |
| Zaag | no transient, saw or looped own render | hard distortion, bells kept from BRIEF 4 (15 to 20; the residual peak count of 2 does not support them), brightness rising over the tail | harmonics 21, centroid 253 to 662 Hz |
| Color | formant-shifted punch | allpass hollowing, resonator bank in a scale, gated short body (about 150 ms), no hard cut | resonance 1.4 kHz, 145 ms |
| Tonal | sine punch | static phaser, half-sine shaper, resonator bank on the note, no modulation, soft clip only | AM 0.7 dB, FM 23 cents, crest 8.9 dB |
| Klaplong | punch retrigger at 1/8 with level and pitch offset (1/16 stays an option, not seen in the data); swept punch (about 7 semitones above the tail at 40 ms, tau about 25 ms, settle 85 ms) | raw tail holding the beat | secondary onsets at 0.5 beat in 3 of 7 mix estimates and in 101 of 238 library onsets |
| Barrel | hypothesis: tube resonator (a comb is not supported) plus bright tail end | flat tail on the note, a little rough (fast 14 Hz FM, 416 cents) | one mix track, comb strength 2.6 |
| Gabber, hardcore | 909-style sine with a fast sweep (fitted start about D4 to C5, tau about 45 to 50 ms, settle 135 to 141 ms) | square-ish overdrive, single layer, mono | odd harmonics +5.2 dB, drop 78 to 89 percent |
| Millennium | as gabber | reverb before distortion, fully mono | side/mid -69 dB, 60 percent fully mono |
| Frenchcore | punch from the same oscillator | EQ mids, distortion, resonant sub, 300 Hz cut, soft clips, monotone tail | FM 30 cents, harmonics 40 |
| Uptempo | sine sub plus osc lanes | EQ boost at the note (tail note range F1 to C2, not D2 to A#2), distortion, soft clip last, 3 to 4 reprocess passes, long tail in beats, tail AM and FM movement | crest 5.8 dB, 600 ms, AM 4.4 dB, FM 152 cents |
| Mainstream | sine punch on the note with a short sweep (drop in 42 percent, 12 semitones at 55 ms) | rich, hard-clipped steady tail, harmonic comb or resonator for the buzz, mono low end, narrow rather than wide, long hold | crest 2.5 dB, 35 harmonics, side/mid -21 dB |
| Uptempo bounce | as uptempo | 1/8 level LFO (about 8 dB), 2x square distortion, 2x soft clip, wide low end allowed | AM 7.9 dB at 6.6 Hz, crest 0.6 dB |
| Uptempo zaag, piep | as uptempo; piep adds a 1.2 to 1.3 kHz resonant layer (static phaser, octave osc) | hard distortion, peak hunting; zaag LFO depth about 5 dB | piep bell 1.3 kHz, crest 1.4 dB, zaag AM 5.1 dB |
| Microwave | as uptempo | slow (about 5 Hz) AM and FM movement on the tail (about 3 dB, 90 cents), very hard clipping, wide, no 2 to 3 kHz bell | AM 4.8 Hz, FM 89 cents, crest 1.2 dB |
| Krach | sub-knock lane (BRIEF 4, not testable: nothing before 30 ms is tracked) | long saw tail holding the beat | tail pitch from 35 to 50 ms in 4 of 4 mix estimates, swept start |
| Downtempo | as uptempo | tail length in beats (about 0.8 beat of hold at 80 to 100 BPM) | two mix tracks |
| Helicopter | punch retrigger (BRIEF 4) | unchanged | one sample |
| Speedcore, terrorcore | as gabber, time features rescaled from hardcore | square-ish overdrive, tail capped at one beat | derived |
| Industrial hardcore | as hardcore | industrial noise-friendly chain | derived |
| Hard techno, schranz | sine punch with a sweep (fitted start about D#4 to C5, settle 144 to 163 ms) | send into a long reverb, distortion, low-pass, mono | side/mid -53 dB, drop 82 to 89 percent |
| Hardtek, hardtekk | plain punch | flat tail on the note holding the beat, bright distortion | three mix tracks |

<!-- auto:begin -->

## Generated tables and plots

### Pitch tracker agreement

| measure | all one-shots | full kicks |
|---|---|---|
| files with a fitted pitch envelope | 55% | 72% |
| files with a confident tail pitch | 68% | 85% |
| median share of tail frames where all voiced trackers agree (2+ voiced) | 0.93 | 0.96 |
| frame-weighted agreement (2+ voiced) | 0.77 | 0.83 |
| median share of tail frames accepted (consensus) | 0.42 | 0.70 |
| median share of tail frames where all three agree | 0.02 | 0.45 |
| files where the sweep extension added frames | 0% | 0% |
| median first tracked frame (ms after onset) | 60.00 | 70.00 |
| median pitch fit error (cents) | 22.80 | 25.75 |

### Style overview (medians of full kicks)

| style | full kicks | weighted | parts | loops | hard cut | tail note | tracked from ms | first frame above tail st | drop tracked | drop settle ms | length ms | tok ms | tail centroid Hz | odd/even dB | HNR dB | AM dB | FM c | side/mid 60-120 Hz dB | side/mid 1-2 kHz dB |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| hardstyle | 638 | 638 | 1701 | 57 | 36% | G1 | 45 | 7.1 | 64% | 154 | 400 | 13 | 161 | +0.2 | 11 | 2.4 | 104 | -33 | -13 |
| euphoric | 574 | 574 | 167 | 1 | 50% | A#1 | 105 | 0.4 | 28% | 130 | 640 | 19 | 145 | +1.9 | 16 | 1.2 | 39 | -30 | -7 |
| hardpsy | 132 | 132 | 130 | 21 | 76% | G1 | 45 | 14.5 | 85% | 159 | 390 | 11 | 127 | -1.0 | 10 | 6.2 | 162 | -39 | -4 |
| early_hardstyle | 92 | 92 | 286 | 0 | 29% | G1 | 62 | 5.5 | 63% | 123 | 827 | 22 | 72 | +4.6 | 23 | 0.9 | 15 | -31 | -19 |
| laser | 92 | 92 | 97 | 0 | 27% | G1 | 40 | 30.6 | 91% | 324 | 550 | 28 | 205 | -3.4 | 9 | 3.1 | 484 | -39 | -44 |
| reverse_bass | 85 | 85 | 125 | 0 | 89% | G1 | 45 | 13.5 | 89% | 140 | 390 | 9 | 149 | +1.0 | 16 | 1.0 | 76 | -37 | -6 |
| mid_intro | 32 | 32 | 107 | 3 | 84% | G#1 | 40 | 14.4 | 68% | 166 | 390 | 10 | 207 | +1.6 | 15 | 1.1 | 50 | -35 | -6 |
| raw | 1161 | 1161 | 1660 | 93 | 66% | G1 | 115 | 1.6 | 42% | 162 | 455 | 28 | 144 | +2.6 | 13 | 2.1 | 84 | -26 | -4 |
| industrial | 540 | 540 | 2274 | 101 | 53% | G1 | 110 | 3.8 | 54% | 216 | 525 | 30 | 208 | +0.1 | 8 | 4.2 | 257 | -23 | -4 |
| gated | 304 | 304 | 586 | 10 | 44% | G1 | 90 | 6.6 | 67% | 230 | 520 | 21 | 179 | -0.5 | 11 | 4.7 | 202 | -33 | -2 |
| tonal | 224 | 224 | 0 | 25 | 44% | F#1 | 110 | 2.0 | 47% | 177 | 640 | 14 | 188 | +2.4 | 16 | 0.7 | 23 | -35 | -7 |
| zaag | 123 | 123 | 212 | 0 | 85% | G1 | 70 | -0.0 | 7% | 121 | 390 | 11 | 294 | +1.4 | 17 | 0.8 | 58 | -17 | -8 |
| kloenk_pvc | 120 | 120 | 144 | 0 | 4% | D#4 | 130 | -19.5 | 12% | 132 | 1545 | 23 | 1437 | -2.6 | 15 | 5.1 | 106 | -27 | 2 |
| color | 66 | 66 | 172 | 0 | 3% | F#5 | 55 | -40.3 | 31% | 128 | 145 | 30 | 1957 | -3.2 | 12 | 6.2 | 104 | -32 | -3 |
| mainstream | 210 | 210 | 0 | 0 | 68% | F#1 | 75 | 1.1 | 42% | 133 | 1408 | 30 | 503 | +1.3 | 15 | 1.6 | 28 | -28 | -15 |
| hardcore | 203 | 203 | 699 | 100 | 62% | G1 | 50 | 11.0 | 78% | 141 | 390 | 17 | 112 | +2.3 | 13 | 2.7 | 178 | -47 | -16 |
| gabber | 124 | 124 | 79 | 13 | 55% | G#1 | 40 | 11.5 | 89% | 135 | 427 | 15 | 88 | +5.2 | 16 | 1.5 | 70 | -45 | -26 |
| frenchcore | 108 | 108 | 11 | 1 | 77% | G1 | 55 | 7.8 | 70% | 130 | 438 | 22 | 345 | +0.5 | 15 | 0.9 | 30 | -34 | -15 |
| millennium | 55 | 55 | 30 | 0 | 71% | G#1 | 75 | 3.9 | 59% | 115 | 365 | 28 | 160 | +1.7 | 16 | 0.9 | 60 | -69 | -67 |
| uptempo | 591 | 591 | 522 | 100 | 39% | G1 | 50 | 3.5 | 52% | 137 | 600 | 17 | 440 | -0.1 | 12 | 4.4 | 152 | -25 | -10 |
| uptempo_zaag | 87 | 87 | 20 | 0 | 49% | G1 | 55 | 0.2 | 26% | 178 | 734 | 19 | 556 | +1.6 | 13 | 5.1 | 143 | -26 | -13 |
| piep | 75 | 75 | 92 | 0 | 67% | G1 | 85 | 0.3 | 32% | 161 | 1125 | 30 | 827 | +1.9 | 14 | 2.8 | 49 | -22 | -13 |
| uptempo_bounce | 64 | 64 | 42 | 0 | 62% | A#1 | 98 | -0.1 | 16% | 199 | 920 | 30 | 881 | -0.5 | 15 | 7.9 | 152 | -4 | -1 |
| microwave | 30 | 30 | 0 | 0 | 73% | F1 | 60 | 0.2 | 14% | 465 | 1152 | 4 | 837 | +3.0 | 12 | 2.7 | 89 | -3 | -2 |
| helicopter | 1 | 1 | 1 | 2 | n/a | G1 | 100 | 3.9 | 100% | n/a | 710 | 30 | 558 | -0.0 | 18 | 0.4 | 6 | -34 | -21 |
| hard_techno | 609 | 609 | 2721 | 588 | 42% | G1 | 40 | 14.2 | 89% | 163 | 375 | 10 | 71 | -1.5 | 11 | 3.4 | 136 | -53 | -14 |
| schranz | 115 | 115 | 190 | 180 | 54% | A1 | 45 | 10.5 | 82% | 144 | 400 | 14 | 140 | +0.3 | 9 | 4.8 | 198 | -34 | -6 |
| reverse_bass_techno | 99 | 99 | 142 | 0 | 63% | F#1 | 40 | 4.1 | 51% | 171 | 450 | 10 | 97 | -0.2 | 15 | 1.4 | 45 | -37 | -8 |
| jumpstyle | 21 | 21 | 39 | 0 | 76% | G#1 | 75 | 6.9 | 81% | 165 | 800 | 30 | 60 | -0.3 | 18 | 1.9 | 84 | -55 | -17 |

![Tail note, useful length and tail centroid per style](img/analysis/overview.png)

### Mix-extracted styles

Kick estimates from the drops of private song sources: beat-aligned synchronous averages (one per drop and tail note), accepted when the expected residual of the average is -12 dB or lower and at least 12 hits were averaged. They count at half weight; level, stereo, transient, beat-bounded length, gate and retrigger features are excluded and high-frequency features are down-weighted. Tracked-drop columns need at least 3 estimates with a tracked drop.

| style | tracks | drops | estimates | hits averaged | average residual dB | BPM | tail note | first frame above tail st | drop tracked | pitch drop st (tracked) | tau ms (tracked) | settle ms (tracked) | hold ms | tail centroid Hz |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| klaplong | 4 | 7 | 7 | 151 | -18.6 | 160 | F#1 | 7.2 | 100% | 57.0 | 25 | 85 | 366 | 282 |
| barrel | 1 | 2 | 3 | 202 | -27.8 | 160 | G#1 | -6.2 | 0% | n/a | n/a | n/a | 356 | 393 |
| krach | 3 | 4 | 4 | 79 | -15.9 | 160 | G#1 | 18.0 | 100% | n/a | n/a | n/a | 358 | 572 |
| downtempo | 2 | 2 | 2 | 99 | -19.2 | 90 | F1 | 6.6 | 50% | n/a | n/a | n/a | 551 | 475 |
| hardtek | 3 | 6 | 7 | 126 | -15.3 | 190 | F#1 | 0.4 | 17% | n/a | n/a | n/a | 306 | 1172 |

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
| handcrafted | 27% | 45% |
| embedding | 24% | 46% |
| combined | 32% | 49% |
| chance | 18% | 39% |

K-means (10 clusters, combined space): family share per cluster, two largest styles.

| cluster | weighted files | adjacent | hardcore | hardstyle | rawstyle | uptempo | largest styles |
|---|---|---|---|---|---|---|---|
| 0 | 1003 | 2% | 7% | 34% | 48% | 9% | euphoric 26%, raw 19% |
| 1 | 467 | 2% | 0% | 47% | 33% | 18% | hardstyle 43%, uptempo 18% |
| 2 | 596 | 56% | 7% | 20% | 7% | 9% | hard_techno 55%, hardstyle 15% |
| 3 | 555 | 17% | 4% | 39% | 30% | 10% | raw 16%, hardpsy 14% |
| 4 | 658 | 11% | 8% | 28% | 44% | 9% | raw 19%, euphoric 13% |
| 5 | 301 | 1% | 8% | 18% | 42% | 32% | uptempo 20%, kloenk_pvc 17% |
| 6 | 168 | 1% | 18% | 14% | 38% | 30% | industrial 30%, uptempo 27% |
| 7 | 592 | 1% | 30% | 9% | 27% | 33% | mainstream 25%, uptempo 13% |
| 8 | 1718 | 13% | 8% | 17% | 58% | 3% | raw 34%, industrial 10% |
| 9 | 516 | 15% | 27% | 25% | 12% | 21% | uptempo 19%, hardstyle 10% |

Likely mislabelled files (combined space: much closer to another style's centroid than to their own, margin above 1.0): 1585 of 6574. Share per style:

| style | share flagged |
|---|---|
| uptempo | 62% |
| hardstyle | 62% |
| kloenk_pvc | 42% |
| laser | 36% |
| hard_techno | 33% |
| hardcore | 30% |
| color | 24% |
| millennium | 24% |
| uptempo_zaag | 21% |
| industrial | 19% |
| mid_intro | 19% |
| schranz | 18% |

Strongest candidates (anonymised): ref_7628ba8521, ref_1c99678b7f, ref_c2cd72a9ce, ref_7848341fdc, ref_52f790e149, ref_f78c9e02de, ref_8f068c85bb, ref_6c17321a3f, ref_56db3475d8, ref_d06bda2aa3, ref_4f07e66097, ref_26c356292a, ref_cce52b6308, ref_e2fcbd37a2, ref_cbb9037005, ref_08942ec9de, ref_27e1ae883c, ref_d94c90fabe, ref_7c0f562efc, ref_c60f8a5b25.

Outliers within a style (distance to the style median above Q3 + 3 IQR of that style's distances): 30 of 6574. Farthest (anonymised): ref_f22c99f682, ref_63593a980d, ref_a8ece0e0e4, ref_7e289f7f55, ref_c9f99b399a, ref_53767b0a40, ref_237b7dff1b, ref_d2f4a0ae00, ref_fe53d1800c, ref_dae261fb36, ref_e5538bbace, ref_6e3d2f3a14, ref_6805cce65d, ref_d30ab5d2d4, ref_5650554c71, ref_2360fa9580, ref_a6e651accb, ref_bf4c786e2b, ref_01055b902a, ref_a11e9740fe.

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
| punch/tail boundary ms | 94 | 29 to 229 | 14 to 406 | 638 |
| useful length ms | 400 | 155 to 715 | 75 to 2988 | 638 |
| gate hold ms | 368 | 70 to 405 | 30 to 1260 | 638 |
| gate release ms | 55 | 10 to 145 | 5 to 1045 | 638 |
| pitch tracked from ms | 45 | 35 to 90 | 30 to 160 | 455 |
| first tracked frame above tail st | 7.1 | 0.7 to 15.8 | -0.3 to 39.7 | 393 |
| fitted start Hz (extrapolated to onset) | 292 | 123 to 1211 | 44 to 3936 | 359 |
| pitch end Hz | 46.5 | 41.0 to 54.7 | 31.8 to 435.2 | 359 |
| pitch time constant ms | 60 | 35 to 99 | 15 to 831 | 359 |
| pitch curvature | 1.00 | 1.00 to 1.64 | 1.00 to 3.00 | 359 |
| pitch settle ms (within 1 st) | 132 | 81 to 204 | 0 to 396 | 359 |
| pitch fit error cents | 14 | 5 to 100 | 2 to 414 | 359 |
| punch centroid Hz | 553 | 195 to 1303 | 93 to 2910 | 638 |
| tail centroid Hz | 161 | 74 to 832 | 13 to 2094 | 615 |
| tail rolloff 85 % Hz | 163 | 71 to 982 | 23 to 3530 | 615 |
| tail flatness | 0.000 | 0.000 to 0.002 | 0.000 to 0.009 | 615 |
| harmonic to inharmonic dB | 10.7 | 5.7 to 17.7 | 2.7 to 25.3 | 368 |
| odd/even harmonics dB | +0.2 | -2.3 to +3.7 | -10.0 to +7.6 | 368 |
| harmonics within 30 dB | 8 | 4 to 16 | 2 to 35 | 368 |
| strongest bell Hz | 560 | 354 to 920 | 188 to 3893 | 549 |
| strongest residual resonance Hz | 896 | 551 to 2219 | 228 to 8736 | 611 |
| comb cepstral strength | 5.3 | 3.9 to 8.2 | 3.0 to 25.0 | 638 |
| comb delay ms | 2.58 | 1.42 to 6.73 | 0.94 to 18.19 | 638 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 3.0 | 638 |
| tail AM rate Hz | 9.6 | 5.4 to 16.1 | 4.0 to 28.4 | 454 |
| tail AM depth dB | 2.4 | 0.6 to 5.9 | 0.0 to 26.3 | 454 |
| tail AM depth % | 14 | 3 to 33 | 0 to 91 | 454 |
| tail FM rate Hz | 9.9 | 5.6 to 16.6 | 4.0 to 58.0 | 308 |
| tail FM depth cents | 104 | 36 to 417 | 9 to 1209 | 308 |
| side/mid dB | -20.8 | -52.1 to -14.6 | -86.0 to -3.8 | 638 |
| side/mid 60 to 120 Hz dB | -33.2 | -57.6 to -22.2 | -120.0 to -6.7 | 638 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 159 | 25 to 20000 | 25 to 20000 | 638 |
| tail vs key token cents | +1 | -10 to +8 | -128 to +75 | 56 |

Pitch drop tracked in 64% of the full kicks (211 with a valid fit). Medians of those: tracked from 35 ms at 12.9 st above the tail, fitted start F#4, time constant 60 ms, curvature 1.15, within 1 st of the tail after 154 ms.

Medoids: ref_a179358930, ref_32f0abc451, ref_10669ff930, ref_6e0a601679, ref_b0872c9a16. Outliers: 0.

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
| punch/tail boundary ms | 267 | 155 to 379 | 65 to 480 | 574 |
| useful length ms | 640 | 565 to 775 | 390 to 845 | 574 |
| gate hold ms | 450 | 400 to 550 | 385 to 770 | 574 |
| gate release ms | 140 | 35 to 220 | 5 to 325 | 574 |
| pitch tracked from ms | 105 | 65 to 130 | 35 to 154 | 573 |
| first tracked frame above tail st | 0.4 | -0.2 to 3.8 | -5.1 to 40.3 | 557 |
| fitted start Hz (extrapolated to onset) | 84 | 50 to 1798 | 29 to 3728 | 490 |
| pitch end Hz | 57.4 | 46.0 to 66.5 | 36.6 to 103.5 | 490 |
| pitch time constant ms | 71 | 37 to 257 | 21 to 1000 | 490 |
| pitch curvature | 1.00 | 1.00 to 1.37 | 1.00 to 3.00 | 490 |
| pitch settle ms (within 1 st) | 114 | 61 to 149 | 0 to 481 | 490 |
| pitch fit error cents | 12 | 6 to 51 | 3 to 185 | 490 |
| punch centroid Hz | 331 | 221 to 485 | 143 to 976 | 574 |
| tail centroid Hz | 145 | 103 to 234 | 61 to 712 | 574 |
| tail rolloff 85 % Hz | 138 | 84 to 255 | 68 to 1189 | 574 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 574 |
| harmonic to inharmonic dB | 16.5 | 11.1 to 21.2 | 4.7 to 28.3 | 547 |
| odd/even harmonics dB | +1.9 | -0.7 to +4.1 | -4.2 to +8.1 | 547 |
| harmonics within 30 dB | 14 | 9 to 21 | 5 to 46 | 547 |
| strongest bell Hz | 305 | 224 to 462 | 176 to 825 | 574 |
| strongest residual resonance Hz | 633 | 398 to 1017 | 176 to 3261 | 565 |
| comb cepstral strength | 5.5 | 4.5 to 7.9 | 3.4 to 15.2 | 574 |
| comb delay ms | 9.06 | 2.05 to 15.32 | 1.16 to 20.42 | 574 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 3.0 | 574 |
| tail AM rate Hz | 7.7 | 5.4 to 13.2 | 4.0 to 27.0 | 543 |
| tail AM depth dB | 1.2 | 0.6 to 5.8 | 0.2 to 14.9 | 543 |
| tail AM depth % | 7 | 4 to 32 | 1 to 69 | 543 |
| tail FM rate Hz | 10.5 | 6.3 to 17.2 | 4.0 to 24.9 | 524 |
| tail FM depth cents | 39 | 16 to 216 | 7 to 1148 | 524 |
| side/mid dB | -18.8 | -23.2 to -15.1 | -32.7 to -11.1 | 574 |
| side/mid 60 to 120 Hz dB | -29.8 | -38.8 to -23.3 | -65.8 to -12.6 | 574 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 72 | 25 to 186 | 25 to 866 | 574 |
| tail vs key token cents | +2 | -8 to +14 | -59 to +224 | 260 |

Pitch drop tracked in 28% of the full kicks (135 with a valid fit). Medians of those: tracked from 60 ms at 10.2 st above the tail, fitted start D6, time constant 63 ms, curvature 2.13, within 1 st of the tail after 130 ms.

Medoids: ref_d8769c0b29, ref_ade02d54df, ref_1a56598a42, ref_8184f97b3c, ref_6b29485f74. Outliers: 10.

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
| punch/tail boundary ms | 220 | 185 to 299 | 125 to 354 | 132 |
| useful length ms | 390 | 390 to 478 | 375 to 754 | 132 |
| gate hold ms | 375 | 365 to 390 | 355 to 435 | 132 |
| gate release ms | 20 | 5 to 52 | 5 to 265 | 132 |
| pitch tracked from ms | 45 | 35 to 69 | 30 to 130 | 131 |
| first tracked frame above tail st | 14.5 | 8.0 to 20.7 | -0.0 to 34.0 | 123 |
| fitted start Hz (extrapolated to onset) | 743 | 225 to 2674 | 52 to 3525 | 117 |
| pitch end Hz | 48.3 | 43.4 to 52.3 | 38.2 to 63.0 | 117 |
| pitch time constant ms | 44 | 34 to 68 | 21 to 108 | 117 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 117 |
| pitch settle ms (within 1 st) | 151 | 118 to 185 | 88 to 312 | 117 |
| pitch fit error cents | 172 | 41 to 246 | 6 to 300 | 117 |
| punch centroid Hz | 170 | 129 to 273 | 91 to 537 | 132 |
| tail centroid Hz | 127 | 101 to 187 | 60 to 569 | 131 |
| tail rolloff 85 % Hz | 101 | 76 to 159 | 64 to 538 | 131 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 131 |
| harmonic to inharmonic dB | 10.4 | 7.4 to 12.8 | 3.7 to 17.0 | 120 |
| odd/even harmonics dB | -1.0 | -4.3 to +1.2 | -7.5 to +4.7 | 120 |
| harmonics within 30 dB | 11 | 8 to 18 | 4 to 36 | 120 |
| strongest bell Hz | 616 | 357 to 1474 | 223 to 8355 | 132 |
| strongest residual resonance Hz | 727 | 410 to 1705 | 210 to 8435 | 126 |
| comb cepstral strength | 6.8 | 4.8 to 11.7 | 3.5 to 25.4 | 132 |
| comb delay ms | 4.46 | 1.54 to 11.48 | 1.02 to 20.43 | 132 |
| secondary onsets | 2.0 | 1.0 to 3.0 | 0.0 to 4.0 | 132 |
| tail AM rate Hz | 10.3 | 8.6 to 16.3 | 4.8 to 24.8 | 108 |
| tail AM depth dB | 6.2 | 2.6 to 12.1 | 1.1 to 29.3 | 108 |
| tail AM depth % | 34 | 15 to 60 | 7 to 93 | 108 |
| tail FM rate Hz | 15.2 | 9.6 to 18.8 | 5.1 to 22.5 | 100 |
| tail FM depth cents | 162 | 75 to 388 | 34 to 1091 | 100 |
| side/mid dB | -19.4 | -27.0 to -15.0 | -45.2 to -9.9 | 132 |
| side/mid 60 to 120 Hz dB | -38.6 | -48.5 to -30.4 | -74.2 to -21.8 | 132 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 183 | 118 to 339 | 25 to 20000 | 132 |
| tail vs key token cents | -11 | -35 to +12 | -85 to +96 | 43 |

Pitch drop tracked in 85% of the full kicks (97 with a valid fit). Medians of those: tracked from 40 ms at 17.4 st above the tail, fitted start F#5, time constant 46 ms, curvature 1.00, within 1 st of the tail after 159 ms.

Medoids: ref_86ee8fcf87, ref_909b955149, ref_0befd92078, ref_8de16b5b7a, ref_f8ccca64e1. Outliers: 0.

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
| punch/tail boundary ms | 135 | 64 to 270 | 25 to 465 | 92 |
| useful length ms | 827 | 800 to 1818 | 624 to 2431 | 92 |
| gate hold ms | 650 | 495 to 890 | 333 to 1395 | 92 |
| gate release ms | 288 | 132 to 578 | 65 to 1094 | 92 |
| pitch tracked from ms | 62 | 40 to 88 | 30 to 140 | 92 |
| first tracked frame above tail st | 5.5 | 1.4 to 12.6 | -0.0 to 18.2 | 91 |
| fitted start Hz (extrapolated to onset) | 184 | 86 to 830 | 44 to 3155 | 89 |
| pitch end Hz | 48.4 | 44.5 to 51.2 | 41.1 to 55.5 | 89 |
| pitch time constant ms | 59 | 36 to 78 | 18 to 697 | 89 |
| pitch curvature | 1.00 | 1.00 to 1.62 | 1.00 to 3.00 | 89 |
| pitch settle ms (within 1 st) | 100 | 68 to 164 | 0 to 232 | 89 |
| pitch fit error cents | 8 | 4 to 16 | 3 to 28 | 89 |
| punch centroid Hz | 211 | 138 to 509 | 94 to 1138 | 92 |
| tail centroid Hz | 72 | 56 to 97 | 46 to 134 | 92 |
| tail rolloff 85 % Hz | 85 | 70 to 129 | 51 to 194 | 92 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.000 | 92 |
| harmonic to inharmonic dB | 23.2 | 16.4 to 27.7 | 9.9 to 33.1 | 92 |
| odd/even harmonics dB | +4.6 | -1.7 to +9.4 | -9.7 to +15.7 | 92 |
| harmonics within 30 dB | 6 | 4 to 8 | 2 to 21 | 92 |
| strongest bell Hz | 349 | 247 to 499 | 165 to 3660 | 92 |
| strongest residual resonance Hz | 583 | 384 to 1146 | 240 to 6064 | 88 |
| comb cepstral strength | 5.8 | 4.0 to 8.8 | 3.3 to 22.2 | 92 |
| comb delay ms | 2.91 | 1.53 to 9.67 | 0.98 to 19.42 | 92 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 4.9 | 92 |
| tail AM rate Hz | 4.7 | 4.1 to 5.9 | 4.0 to 14.4 | 92 |
| tail AM depth dB | 0.9 | 0.6 to 1.6 | 0.2 to 3.8 | 92 |
| tail AM depth % | 5 | 3 to 9 | 1 to 22 | 92 |
| tail FM rate Hz | 9.8 | 4.9 to 15.4 | 4.0 to 19.1 | 90 |
| tail FM depth cents | 15 | 8 to 32 | 6 to 84 | 90 |
| side/mid dB | -45.2 | -56.1 to -24.8 | -96.7 to -15.3 | 92 |
| side/mid 60 to 120 Hz dB | -30.7 | -55.0 to -23.6 | -101.4 to -14.3 | 92 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 1976 | 25 to 20000 | 25 to 20000 | 92 |
| tail vs key token cents | -16 | -35 to -1 | -98 to +5 | 32 |

Pitch drop tracked in 63% of the full kicks (54 with a valid fit). Medians of those: tracked from 45 ms at 11.1 st above the tail, fitted start A#3, time constant 56 ms, curvature 1.40, within 1 st of the tail after 123 ms.

Medoids: ref_8a1492b7db, ref_7cc2a6d9bf, ref_33abb631a8, ref_84fe706670, ref_915b2d7e7c. Outliers: 0.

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
| punch/tail boundary ms | 123 | 39 to 270 | 27 to 448 | 92 |
| useful length ms | 550 | 249 to 808 | 60 to 1525 | 92 |
| gate hold ms | 302 | 149 to 404 | 35 to 790 | 92 |
| gate release ms | 98 | 30 to 395 | 5 to 946 | 92 |
| pitch tracked from ms | 40 | 30 to 95 | 30 to 168 | 60 |
| first tracked frame above tail st | 30.6 | 15.5 to 34.6 | -4.9 to 47.2 | 47 |
| fitted start Hz (extrapolated to onset) | 803 | 354 to 1365 | 79 to 3342 | 38 |
| pitch end Hz | 39.5 | 35.6 to 53.4 | 30.4 to 266.2 | 38 |
| pitch time constant ms | 105 | 68 to 164 | 48 to 225 | 38 |
| pitch curvature | 1.00 | 1.00 to 1.80 | 0.69 to 3.00 | 38 |
| pitch settle ms (within 1 st) | 286 | 233 to 475 | 109 to 604 | 38 |
| pitch fit error cents | 36 | 20 to 91 | 6 to 261 | 38 |
| punch centroid Hz | 707 | 363 to 1767 | 98 to 4730 | 92 |
| tail centroid Hz | 205 | 72 to 1224 | 30 to 3414 | 88 |
| tail rolloff 85 % Hz | 260 | 94 to 1811 | 47 to 6001 | 88 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.011 | 88 |
| harmonic to inharmonic dB | 8.9 | 5.6 to 13.8 | 2.2 to 25.4 | 43 |
| odd/even harmonics dB | -3.4 | -11.0 to +1.0 | -18.8 to +8.8 | 43 |
| harmonics within 30 dB | 2 | 2 to 5 | 1 to 48 | 43 |
| strongest bell Hz | 508 | 456 to 1380 | 257 to 10762 | 77 |
| strongest residual resonance Hz | 791 | 485 to 2017 | 258 to 10027 | 89 |
| comb cepstral strength | 5.2 | 3.6 to 7.5 | 2.8 to 29.6 | 92 |
| comb delay ms | 4.14 | 1.69 to 10.71 | 0.96 to 21.14 | 92 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 92 |
| tail AM rate Hz | 11.3 | 5.0 to 19.1 | 4.0 to 34.9 | 66 |
| tail AM depth dB | 3.1 | 1.4 to 7.7 | 0.3 to 14.9 | 66 |
| tail AM depth % | 18 | 8 to 41 | 2 to 69 | 66 |
| tail FM rate Hz | 8.8 | 5.1 to 13.8 | 4.0 to 19.5 | 35 |
| tail FM depth cents | 484 | 230 to 684 | 33 to 996 | 35 |
| side/mid dB | -52.0 | -69.6 to -31.2 | -77.8 to -6.5 | 92 |
| side/mid 60 to 120 Hz dB | -39.3 | -77.0 to -32.1 | -118.5 to -19.5 | 92 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 20000 | 164 to 20000 | 25 to 20000 | 92 |
| tail vs key token cents | -86 | -86 to -86 | -86 to -86 | 1 |

Pitch drop tracked in 91% of the full kicks (29 with a valid fit). Medians of those: tracked from 40 ms at 31.5 st above the tail, fitted start A5, time constant 108 ms, curvature 1.00, within 1 st of the tail after 324 ms.

Medoids: ref_37d8d437f6, ref_b266be06f0, ref_4ea17d68cb, ref_2f6b9e8467, ref_5ee8b3a9f5. Outliers: 0.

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
| punch/tail boundary ms | 214 | 172 to 236 | 99 to 370 | 85 |
| useful length ms | 390 | 390 to 390 | 390 to 464 | 85 |
| gate hold ms | 390 | 385 to 390 | 351 to 409 | 85 |
| gate release ms | 5 | 5 to 6 | 5 to 66 | 85 |
| pitch tracked from ms | 45 | 35 to 55 | 30 to 110 | 85 |
| first tracked frame above tail st | 13.5 | 9.6 to 17.1 | -0.4 to 22.0 | 82 |
| fitted start Hz (extrapolated to onset) | 169 | 138 to 399 | 53 to 3469 | 84 |
| pitch end Hz | 49.0 | 43.4 to 54.5 | 37.0 to 62.8 | 84 |
| pitch time constant ms | 73 | 49 to 94 | 21 to 125 | 84 |
| pitch curvature | 1.78 | 1.00 to 2.49 | 1.00 to 3.00 | 84 |
| pitch settle ms (within 1 st) | 137 | 106 to 181 | 80 to 288 | 84 |
| pitch fit error cents | 13 | 8 to 43 | 4 to 280 | 84 |
| punch centroid Hz | 133 | 111 to 194 | 79 to 373 | 85 |
| tail centroid Hz | 149 | 91 to 212 | 66 to 441 | 85 |
| tail rolloff 85 % Hz | 79 | 70 to 146 | 51 to 634 | 85 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 85 |
| harmonic to inharmonic dB | 15.6 | 12.6 to 17.8 | 6.1 to 21.7 | 81 |
| odd/even harmonics dB | +1.0 | -1.3 to +3.4 | -5.3 to +7.0 | 81 |
| harmonics within 30 dB | 14 | 8 to 20 | 5 to 32 | 81 |
| strongest bell Hz | 444 | 258 to 566 | 176 to 1862 | 82 |
| strongest residual resonance Hz | 797 | 475 to 1399 | 291 to 8223 | 83 |
| comb cepstral strength | 7.2 | 5.4 to 11.2 | 4.1 to 24.7 | 85 |
| comb delay ms | 6.83 | 1.49 to 17.54 | 0.90 to 21.92 | 85 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 4.0 | 85 |
| tail AM rate Hz | 9.3 | 7.8 to 12.2 | 5.7 to 18.3 | 75 |
| tail AM depth dB | 1.0 | 0.5 to 3.0 | 0.1 to 8.6 | 75 |
| tail AM depth % | 6 | 3 to 17 | 1 to 46 | 75 |
| tail FM rate Hz | 10.7 | 8.2 to 17.6 | 6.0 to 23.8 | 74 |
| tail FM depth cents | 76 | 47 to 163 | 19 to 452 | 74 |
| side/mid dB | -21.5 | -27.5 to -17.1 | -34.8 to -13.4 | 85 |
| side/mid 60 to 120 Hz dB | -37.2 | -47.8 to -26.8 | -60.3 to -20.5 | 85 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 179 | 97 to 250 | 25 to 699 | 85 |
| tail vs key token cents | +3 | -3 to +11 | -82 to +59 | 36 |

Pitch drop tracked in 89% of the full kicks (73 with a valid fit). Medians of those: tracked from 40 ms at 14.1 st above the tail, fitted start E3, time constant 76 ms, curvature 1.84, within 1 st of the tail after 140 ms.

Medoids: ref_9f501dde69, ref_76ddbd7127, ref_b6dc009968, ref_450adeaf78, ref_6535b18aa8. Outliers: 0.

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
| punch/tail boundary ms | 169 | 99 to 224 | 56 to 360 | 32 |
| useful length ms | 390 | 390 to 390 | 390 to 1352 | 32 |
| gate hold ms | 385 | 375 to 390 | 345 to 408 | 32 |
| gate release ms | 5 | 5 to 15 | 5 to 667 | 32 |
| pitch tracked from ms | 40 | 35 to 55 | 30 to 104 | 32 |
| first tracked frame above tail st | 14.4 | 1.2 to 20.9 | -0.4 to 25.2 | 31 |
| fitted start Hz (extrapolated to onset) | 237 | 127 to 1860 | 27 to 3629 | 29 |
| pitch end Hz | 50.2 | 46.0 to 54.8 | 42.9 to 58.5 | 29 |
| pitch time constant ms | 57 | 26 to 71 | 16 to 109 | 29 |
| pitch curvature | 1.00 | 1.00 to 2.02 | 1.00 to 3.00 | 29 |
| pitch settle ms (within 1 st) | 154 | 78 to 184 | 36 to 259 | 29 |
| pitch fit error cents | 18 | 5 to 192 | 1 to 317 | 29 |
| punch centroid Hz | 250 | 163 to 330 | 86 to 810 | 32 |
| tail centroid Hz | 207 | 105 to 446 | 52 to 770 | 32 |
| tail rolloff 85 % Hz | 86 | 71 to 241 | 69 to 1198 | 32 |
| tail flatness | 0.001 | 0.000 to 0.002 | 0.000 to 0.005 | 32 |
| harmonic to inharmonic dB | 15.3 | 10.5 to 20.1 | 3.6 to 26.0 | 31 |
| odd/even harmonics dB | +1.6 | -1.0 to +3.4 | -2.9 to +9.0 | 31 |
| harmonics within 30 dB | 19 | 9 to 28 | 3 to 55 | 31 |
| strongest bell Hz | 516 | 292 to 684 | 191 to 4733 | 32 |
| strongest residual resonance Hz | 984 | 577 to 1749 | 247 to 6203 | 32 |
| comb cepstral strength | 8.4 | 5.5 to 15.5 | 3.7 to 29.8 | 32 |
| comb delay ms | 12.05 | 1.68 to 18.17 | 0.70 to 19.25 | 32 |
| secondary onsets | 1.0 | 0.0 to 2.5 | 0.0 to 4.9 | 32 |
| tail AM rate Hz | 9.4 | 6.0 to 18.6 | 4.7 to 31.8 | 28 |
| tail AM depth dB | 1.1 | 0.6 to 4.3 | 0.2 to 9.5 | 28 |
| tail AM depth % | 6 | 3 to 24 | 1 to 50 | 28 |
| tail FM rate Hz | 14.5 | 6.5 to 19.4 | 4.7 to 23.4 | 28 |
| tail FM depth cents | 50 | 31 to 145 | 10 to 448 | 28 |
| side/mid dB | -20.1 | -25.3 to -16.8 | -30.6 to -11.9 | 32 |
| side/mid 60 to 120 Hz dB | -35.4 | -43.2 to -24.6 | -48.8 to -12.4 | 32 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 167 | 38 to 296 | 25 to 761 | 32 |
| tail vs key token cents | +2 | +0 to +7 | -7 to +10 | 6 |

Pitch drop tracked in 68% of the full kicks (20 with a valid fit). Medians of those: tracked from 35 ms at 18.4 st above the tail, fitted start D4, time constant 66 ms, curvature 1.00, within 1 st of the tail after 166 ms.

Medoids: ref_a763e48749, ref_353a28ddcb, ref_b417bc5ccf, ref_8486ddaa01, ref_b2ec7973f7. Outliers: 0.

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
| punch/tail boundary ms | 270 | 175 to 369 | 30 to 471 | 1161 |
| useful length ms | 455 | 395 to 760 | 385 to 2050 | 1161 |
| gate hold ms | 400 | 390 to 510 | 370 to 1142 | 1161 |
| gate release ms | 35 | 5 to 130 | 5 to 659 | 1161 |
| pitch tracked from ms | 115 | 65 to 150 | 35 to 230 | 1127 |
| first tracked frame above tail st | 1.6 | -0.1 to 7.8 | -6.7 to 42.9 | 980 |
| fitted start Hz (extrapolated to onset) | 215 | 52 to 2451 | 26 to 3583 | 817 |
| pitch end Hz | 49.3 | 43.8 to 55.0 | 39.3 to 143.1 | 817 |
| pitch time constant ms | 78 | 42 to 124 | 23 to 1000 | 817 |
| pitch curvature | 1.00 | 1.00 to 2.35 | 1.00 to 3.00 | 817 |
| pitch settle ms (within 1 st) | 146 | 100 to 207 | 0 to 400 | 817 |
| pitch fit error cents | 39 | 9 to 183 | 4 to 455 | 817 |
| punch centroid Hz | 418 | 242 to 698 | 138 to 1787 | 1160 |
| tail centroid Hz | 144 | 85 to 283 | 47 to 1388 | 1160 |
| tail rolloff 85 % Hz | 100 | 70 to 375 | 48 to 2197 | 1160 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.008 | 1160 |
| harmonic to inharmonic dB | 13.4 | 8.9 to 17.6 | 4.4 to 23.3 | 943 |
| odd/even harmonics dB | +2.6 | -0.8 to +6.2 | -6.5 to +11.5 | 943 |
| harmonics within 30 dB | 10 | 6 to 17 | 3 to 42 | 943 |
| strongest bell Hz | 577 | 371 to 931 | 204 to 2780 | 1154 |
| strongest residual resonance Hz | 727 | 472 to 1207 | 233 to 4564 | 1144 |
| comb cepstral strength | 5.0 | 3.9 to 7.2 | 3.0 to 14.9 | 1161 |
| comb delay ms | 3.28 | 1.65 to 9.54 | 1.02 to 20.41 | 1161 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 3.0 | 1161 |
| tail AM rate Hz | 9.8 | 5.9 to 16.3 | 4.0 to 31.9 | 942 |
| tail AM depth dB | 2.1 | 0.8 to 5.8 | 0.2 to 13.2 | 942 |
| tail AM depth % | 12 | 5 to 32 | 1 to 64 | 942 |
| tail FM rate Hz | 13.2 | 7.7 to 18.1 | 4.5 to 28.1 | 810 |
| tail FM depth cents | 84 | 37 to 248 | 11 to 957 | 810 |
| side/mid dB | -16.2 | -20.9 to -12.5 | -36.2 to -5.9 | 1161 |
| side/mid 60 to 120 Hz dB | -25.7 | -35.5 to -17.3 | -50.8 to -5.2 | 1161 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 63 | 25 to 197 | 25 to 8306 | 1161 |
| tail vs key token cents | +3 | -8 to +22 | -70 to +286 | 143 |

Pitch drop tracked in 42% of the full kicks (331 with a valid fit). Medians of those: tracked from 60 ms at 11.6 st above the tail, fitted start G#5, time constant 81 ms, curvature 1.66, within 1 st of the tail after 162 ms.

Medoids: ref_fec007c50b, ref_67a8093a0b, ref_d080323314, ref_65ef86c74f, ref_236a4badd1. Outliers: 0.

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
| punch/tail boundary ms | 299 | 185 to 374 | 14 to 466 | 540 |
| useful length ms | 525 | 400 to 1495 | 85 to 3000 | 540 |
| gate hold ms | 400 | 380 to 660 | 45 to 2938 | 540 |
| gate release ms | 55 | 30 to 315 | 5 to 1270 | 540 |
| pitch tracked from ms | 110 | 45 to 190 | 30 to 292 | 483 |
| first tracked frame above tail st | 3.8 | 0.1 to 12.7 | -6.0 to 45.2 | 392 |
| fitted start Hz (extrapolated to onset) | 684 | 82 to 2604 | 27 to 3705 | 316 |
| pitch end Hz | 48.1 | 42.0 to 54.4 | 35.4 to 78.5 | 316 |
| pitch time constant ms | 75 | 38 to 153 | 21 to 625 | 316 |
| pitch curvature | 1.00 | 1.00 to 1.50 | 1.00 to 3.00 | 316 |
| pitch settle ms (within 1 st) | 205 | 126 to 304 | 53 to 545 | 316 |
| pitch fit error cents | 191 | 52 to 343 | 4 to 579 | 316 |
| punch centroid Hz | 386 | 242 to 619 | 93 to 1252 | 540 |
| tail centroid Hz | 208 | 101 to 451 | 55 to 970 | 538 |
| tail rolloff 85 % Hz | 255 | 97 to 677 | 60 to 1432 | 538 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.003 | 538 |
| harmonic to inharmonic dB | 8.2 | 5.1 to 10.6 | 2.4 to 18.2 | 366 |
| odd/even harmonics dB | +0.1 | -2.8 to +2.3 | -7.6 to +6.8 | 366 |
| harmonics within 30 dB | 13 | 5 to 24 | 2 to 51 | 366 |
| strongest bell Hz | 584 | 412 to 1010 | 274 to 4538 | 514 |
| strongest residual resonance Hz | 785 | 467 to 1660 | 217 to 7816 | 533 |
| comb cepstral strength | 4.3 | 3.4 to 6.2 | 2.8 to 16.6 | 540 |
| comb delay ms | 3.32 | 1.70 to 8.25 | 0.95 to 17.69 | 540 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 7.0 | 540 |
| tail AM rate Hz | 10.7 | 5.6 to 18.4 | 4.0 to 32.5 | 416 |
| tail AM depth dB | 4.2 | 1.9 to 8.6 | 0.7 to 39.9 | 416 |
| tail AM depth % | 24 | 11 to 46 | 4 to 98 | 416 |
| tail FM rate Hz | 10.6 | 7.0 to 15.8 | 4.6 to 26.9 | 319 |
| tail FM depth cents | 257 | 96 to 414 | 21 to 977 | 319 |
| side/mid dB | -12.2 | -24.1 to -6.7 | -62.0 to -3.1 | 540 |
| side/mid 60 to 120 Hz dB | -22.7 | -36.4 to -14.0 | -62.7 to -3.5 | 540 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 221 | 25 to 20000 | 540 |
| tail vs key token cents | +0 | -114 to +30 | -435 to +354 | 41 |

Pitch drop tracked in 54% of the full kicks (175 with a valid fit). Medians of those: tracked from 45 ms at 13.4 st above the tail, fitted start C6, time constant 70 ms, curvature 1.00, within 1 st of the tail after 216 ms.

Medoids: ref_5015758aa3, ref_0ee8ad8772, ref_d7b5cb4ff0, ref_76e73f00e2, ref_4fbd93a5f2. Outliers: 0.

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
| punch/tail boundary ms | 304 | 185 to 391 | 77 to 466 | 304 |
| useful length ms | 520 | 400 to 755 | 390 to 1550 | 304 |
| gate hold ms | 400 | 390 to 510 | 354 to 1344 | 304 |
| gate release ms | 60 | 10 to 182 | 5 to 1110 | 304 |
| pitch tracked from ms | 90 | 50 to 135 | 30 to 206 | 297 |
| first tracked frame above tail st | 6.6 | 0.4 to 14.4 | -42.5 to 37.6 | 256 |
| fitted start Hz (extrapolated to onset) | 436 | 135 to 2014 | 32 to 3641 | 192 |
| pitch end Hz | 47.9 | 42.0 to 54.7 | 34.8 to 315.0 | 192 |
| pitch time constant ms | 83 | 43 to 130 | 24 to 479 | 192 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 192 |
| pitch settle ms (within 1 st) | 226 | 147 to 363 | 82 to 1119 | 192 |
| pitch fit error cents | 191 | 52 to 320 | 7 to 1341 | 192 |
| punch centroid Hz | 247 | 159 to 391 | 98 to 1176 | 304 |
| tail centroid Hz | 179 | 88 to 483 | 56 to 1582 | 304 |
| tail rolloff 85 % Hz | 134 | 74 to 667 | 54 to 2257 | 304 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.002 | 304 |
| harmonic to inharmonic dB | 10.7 | 7.2 to 14.0 | 4.1 to 19.0 | 245 |
| odd/even harmonics dB | -0.5 | -3.2 to +1.9 | -11.4 to +7.3 | 245 |
| harmonics within 30 dB | 7 | 4 to 13 | 2 to 32 | 245 |
| strongest bell Hz | 700 | 452 to 1012 | 274 to 3862 | 297 |
| strongest residual resonance Hz | 967 | 598 to 1591 | 316 to 6714 | 296 |
| comb cepstral strength | 4.4 | 3.5 to 5.9 | 2.8 to 11.6 | 304 |
| comb delay ms | 2.66 | 1.51 to 6.13 | 0.92 to 12.84 | 304 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 304 |
| tail AM rate Hz | 11.6 | 7.4 to 19.3 | 4.5 to 47.5 | 262 |
| tail AM depth dB | 4.7 | 1.8 to 7.1 | 0.4 to 15.9 | 262 |
| tail AM depth % | 26 | 10 to 39 | 2 to 72 | 262 |
| tail FM rate Hz | 13.0 | 8.2 to 17.1 | 4.7 to 75.2 | 223 |
| tail FM depth cents | 202 | 77 to 394 | 27 to 1136 | 223 |
| side/mid dB | -16.9 | -22.6 to -10.7 | -120.0 to -3.9 | 304 |
| side/mid 60 to 120 Hz dB | -33.2 | -42.0 to -23.0 | -120.0 to -9.9 | 304 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 136 | 25 to 248 | 25 to 20000 | 304 |
| tail vs key token cents | -29 | -80 to +43 | -512 to +302 | 16 |

Pitch drop tracked in 67% of the full kicks (126 with a valid fit). Medians of those: tracked from 60 ms at 13.4 st above the tail, fitted start C#5, time constant 83 ms, curvature 1.00, within 1 st of the tail after 230 ms.

Medoids: ref_e6b81ca5dd, ref_364aff6c3c, ref_1aa1909ae2, ref_7fb9c2c5f9, ref_d2e64a8a84. Outliers: 0.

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
| punch/tail boundary ms | 200 | 162 to 248 | 30 to 395 | 224 |
| useful length ms | 640 | 400 to 718 | 400 to 800 | 224 |
| gate hold ms | 505 | 400 to 575 | 395 to 686 | 224 |
| gate release ms | 60 | 5 to 102 | 5 to 150 | 224 |
| pitch tracked from ms | 110 | 55 to 160 | 30 to 190 | 223 |
| first tracked frame above tail st | 2.0 | 0.1 to 14.7 | -0.5 to 48.4 | 223 |
| fitted start Hz (extrapolated to onset) | 544 | 49 to 2633 | 22 to 3268 | 196 |
| pitch end Hz | 46.3 | 43.5 to 51.1 | 41.0 to 55.0 | 196 |
| pitch time constant ms | 83 | 44 to 119 | 29 to 1000 | 196 |
| pitch curvature | 1.00 | 1.00 to 3.00 | 1.00 to 3.00 | 196 |
| pitch settle ms (within 1 st) | 154 | 116 to 188 | 0 to 267 | 196 |
| pitch fit error cents | 13 | 6 to 111 | 2 to 325 | 196 |
| punch centroid Hz | 455 | 269 to 678 | 127 to 1384 | 224 |
| tail centroid Hz | 188 | 130 to 278 | 60 to 410 | 224 |
| tail rolloff 85 % Hz | 74 | 70 to 148 | 57 to 408 | 224 |
| tail flatness | 0.001 | 0.000 to 0.001 | 0.000 to 0.002 | 224 |
| harmonic to inharmonic dB | 15.5 | 12.3 to 19.9 | 8.3 to 29.5 | 223 |
| odd/even harmonics dB | +2.4 | +0.3 to +5.0 | -3.2 to +8.9 | 223 |
| harmonics within 30 dB | 7 | 4 to 16 | 3 to 33 | 223 |
| strongest bell Hz | 422 | 272 to 582 | 177 to 932 | 221 |
| strongest residual resonance Hz | 691 | 416 to 1008 | 222 to 2769 | 206 |
| comb cepstral strength | 5.0 | 4.2 to 6.3 | 3.5 to 10.7 | 224 |
| comb delay ms | 3.45 | 1.69 to 10.39 | 1.13 to 20.25 | 224 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 2.0 | 224 |
| tail AM rate Hz | 6.4 | 4.8 to 9.2 | 4.0 to 15.0 | 215 |
| tail AM depth dB | 0.7 | 0.4 to 2.0 | 0.1 to 6.1 | 215 |
| tail AM depth % | 4 | 2 to 11 | 1 to 33 | 215 |
| tail FM rate Hz | 11.7 | 5.9 to 16.5 | 4.0 to 20.1 | 214 |
| tail FM depth cents | 23 | 11 to 60 | 5 to 250 | 214 |
| side/mid dB | -19.6 | -24.9 to -17.4 | -62.4 to -13.0 | 224 |
| side/mid 60 to 120 Hz dB | -35.3 | -45.4 to -26.9 | -76.6 to -18.0 | 224 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 198 | 85 to 285 | 25 to 6885 | 224 |
| tail vs key token cents | +0 | -1 to +2 | -10 to +10 | 78 |

Pitch drop tracked in 47% of the full kicks (94 with a valid fit). Medians of those: tracked from 60 ms at 29.3 st above the tail, fitted start C6, time constant 90 ms, curvature 2.92, within 1 st of the tail after 177 ms.

Medoids: ref_9c1fd29ff7, ref_698fe10827, ref_6810d9fcc1, ref_890a6a3d94, ref_c7742f5ac0. Outliers: 4.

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
| punch/tail boundary ms | 170 | 60 to 272 | 19 to 384 | 123 |
| useful length ms | 390 | 390 to 400 | 390 to 750 | 123 |
| gate hold ms | 390 | 390 to 400 | 380 to 649 | 123 |
| gate release ms | 5 | 5 to 5 | 5 to 100 | 123 |
| pitch tracked from ms | 70 | 55 to 80 | 30 to 122 | 122 |
| first tracked frame above tail st | -0.0 | -0.3 to 0.3 | -2.5 to 3.7 | 119 |
| fitted start Hz (extrapolated to onset) | 49 | 36 to 59 | 22 to 3315 | 110 |
| pitch end Hz | 49.0 | 43.7 to 53.5 | 41.2 to 61.6 | 110 |
| pitch time constant ms | 44 | 25 to 82 | 13 to 1000 | 110 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 110 |
| pitch settle ms (within 1 st) | 43 | 0 to 72 | 0 to 153 | 110 |
| pitch fit error cents | 5 | 2 to 16 | 1 to 137 | 110 |
| punch centroid Hz | 321 | 208 to 540 | 142 to 1422 | 123 |
| tail centroid Hz | 294 | 185 to 504 | 130 to 1430 | 123 |
| tail rolloff 85 % Hz | 247 | 84 to 594 | 64 to 2034 | 123 |
| tail flatness | 0.004 | 0.002 to 0.008 | 0.001 to 0.021 | 123 |
| harmonic to inharmonic dB | 16.7 | 12.1 to 20.1 | 6.4 to 25.1 | 114 |
| odd/even harmonics dB | +1.4 | -1.1 to +4.0 | -4.5 to +9.9 | 114 |
| harmonics within 30 dB | 21 | 13 to 34 | 5 to 58 | 114 |
| strongest bell Hz | 522 | 419 to 735 | 254 to 3999 | 123 |
| strongest residual resonance Hz | 770 | 522 to 1260 | 275 to 3664 | 122 |
| comb cepstral strength | 8.7 | 5.9 to 14.7 | 4.2 to 22.9 | 123 |
| comb delay ms | 18.17 | 3.85 to 20.40 | 1.19 to 23.40 | 123 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 3.0 | 123 |
| tail AM rate Hz | 7.2 | 4.9 to 12.4 | 4.0 to 24.2 | 105 |
| tail AM depth dB | 0.8 | 0.3 to 1.8 | 0.1 to 6.5 | 105 |
| tail AM depth % | 5 | 2 to 10 | 1 to 36 | 105 |
| tail FM rate Hz | 13.2 | 6.7 to 18.4 | 4.1 to 22.2 | 103 |
| tail FM depth cents | 58 | 38 to 94 | 19 to 318 | 103 |
| side/mid dB | -19.8 | -28.0 to -13.2 | -32.4 to -8.5 | 123 |
| side/mid 60 to 120 Hz dB | -16.6 | -35.1 to -6.9 | -52.9 to -1.0 | 123 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 32 | 25 to 236 | 25 to 417 | 123 |
| tail vs key token cents | +0 | -2 to +2 | -20 to +30 | 41 |

Pitch drop tracked in 7% of the full kicks (7 with a valid fit). Medians of those: tracked from 55 ms at 6.1 st above the tail, fitted start B5, time constant 67 ms, curvature 2.73, within 1 st of the tail after 121 ms.

Medoids: ref_16cbcf2b34, ref_075fda6ec9, ref_d1d966e0be, ref_2c74cb2f51, ref_6928de2e5f. Outliers: 0.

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
| punch/tail boundary ms | 289 | 41 to 457 | 23 to 499 | 120 |
| useful length ms | 1545 | 130 to 1550 | 90 to 1550 | 120 |
| gate hold ms | 410 | 50 to 1020 | 40 to 1310 | 120 |
| gate release ms | 282 | 72 to 1062 | 45 to 1140 | 120 |
| pitch tracked from ms | 130 | 75 to 160 | 40 to 230 | 91 |
| first tracked frame above tail st | -19.5 | -35.6 to 0.5 | -46.7 to 5.7 | 88 |
| fitted start Hz (extrapolated to onset) | 167 | 120 to 282 | 72 to 2953 | 70 |
| pitch end Hz | 253.3 | 53.5 to 354.9 | 34.1 to 615.7 | 70 |
| pitch time constant ms | 462 | 77 to 538 | 33 to 602 | 70 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 2.80 | 70 |
| pitch settle ms (within 1 st) | 1125 | 151 to 1329 | 56 to 1483 | 70 |
| pitch fit error cents | 799 | 27 to 1244 | 4 to 1960 | 70 |
| punch centroid Hz | 475 | 279 to 2272 | 186 to 4171 | 120 |
| tail centroid Hz | 1437 | 788 to 2042 | 281 to 3645 | 116 |
| tail rolloff 85 % Hz | 2238 | 984 to 3773 | 171 to 8529 | 116 |
| tail flatness | 0.001 | 0.000 to 0.004 | 0.000 to 0.015 | 116 |
| harmonic to inharmonic dB | 15.3 | 9.4 to 19.1 | 0.9 to 26.5 | 68 |
| odd/even harmonics dB | -2.6 | -5.5 to +1.0 | -11.4 to +6.7 | 68 |
| harmonics within 30 dB | 15 | 10 to 25 | 7 to 112 | 68 |
| strongest bell Hz | 688 | 463 to 983 | 344 to 1938 | 118 |
| strongest residual resonance Hz | 779 | 504 to 1260 | 330 to 2861 | 119 |
| comb cepstral strength | 5.4 | 3.8 to 8.7 | 3.0 to 22.0 | 120 |
| comb delay ms | 3.31 | 2.02 to 5.71 | 1.31 to 12.81 | 120 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 120 |
| tail AM rate Hz | 12.0 | 7.7 to 21.6 | 4.3 to 82.7 | 74 |
| tail AM depth dB | 5.1 | 4.0 to 7.0 | 1.5 to 9.8 | 74 |
| tail AM depth % | 28 | 23 to 38 | 9 to 51 | 74 |
| tail FM rate Hz | 27.5 | 13.8 to 74.3 | 4.7 to 113.0 | 65 |
| tail FM depth cents | 106 | 51 to 203 | 22 to 903 | 65 |
| side/mid dB | -3.8 | -6.0 to -1.9 | -23.6 to 0.4 | 120 |
| side/mid 60 to 120 Hz dB | -26.7 | -32.1 to -21.4 | -44.0 to -13.8 | 120 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 94 | 25 to 260 | 120 |

Pitch drop tracked in 12% of the full kicks (9 with a valid fit). Medians of those: tracked from 65 ms at 5.4 st above the tail, fitted start C#3, time constant 72 ms, curvature 2.01, within 1 st of the tail after 132 ms.

Medoids: ref_5b21072cfb, ref_458b749a8f, ref_dfe49233ba, ref_5faba86076, ref_a65514b7b5. Outliers: 0.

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
| punch/tail boundary ms | 57 | 34 to 94 | 23 to 499 | 66 |
| useful length ms | 145 | 120 to 200 | 88 to 1545 | 66 |
| gate hold ms | 65 | 45 to 135 | 39 to 887 | 66 |
| gate release ms | 65 | 50 to 85 | 34 to 682 | 66 |
| pitch tracked from ms | 55 | 44 to 101 | 30 to 154 | 17 |
| first tracked frame above tail st | -40.3 | -49.9 to 13.0 | -51.0 to 42.2 | 13 |
| fitted start Hz (extrapolated to onset) | 173 | 115 to 247 | 97 to 262 | 10 |
| pitch end Hz | 217.0 | 57.9 to 310.6 | 41.1 to 523.0 | 10 |
| pitch time constant ms | 490 | 65 to 513 | 55 to 553 | 10 |
| pitch curvature | 1.00 | 1.00 to 1.83 | 1.00 to 3.00 | 10 |
| pitch settle ms (within 1 st) | 1217 | 128 to 1275 | 81 to 1375 | 10 |
| pitch fit error cents | 1981 | 12 to 2168 | 0 to 2234 | 10 |
| punch centroid Hz | 3485 | 1743 to 4817 | 356 to 5889 | 66 |
| tail centroid Hz | 1957 | 60 to 3129 | 13 to 5271 | 66 |
| tail rolloff 85 % Hz | 3254 | 27 to 8857 | 23 to 11890 | 66 |
| tail flatness | 0.003 | 0.000 to 0.009 | 0.000 to 0.016 | 66 |
| harmonic to inharmonic dB | 12.3 | 7.9 to 15.3 | 1.6 to 16.3 | 13 |
| odd/even harmonics dB | -3.2 | -5.9 to +0.5 | -8.8 to +8.8 | 13 |
| harmonics within 30 dB | 9 | 7 to 11 | 2 to 130 | 13 |
| strongest bell Hz | 1254 | 828 to 1623 | 281 to 2204 | 63 |
| strongest residual resonance Hz | 1368 | 856 to 1699 | 615 to 6833 | 64 |
| comb cepstral strength | 3.9 | 3.6 to 4.6 | 2.8 to 8.1 | 66 |
| comb delay ms | 3.20 | 1.84 to 5.47 | 1.08 to 12.99 | 66 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 66 |
| tail AM rate Hz | 15.2 | 10.4 to 16.7 | 4.0 to 41.1 | 28 |
| tail AM depth dB | 6.2 | 5.2 to 7.5 | 1.9 to 8.9 | 28 |
| tail AM depth % | 34 | 29 to 41 | 11 to 47 | 28 |
| tail FM rate Hz | 19.8 | 5.4 to 104.8 | 4.1 to 118.9 | 12 |
| tail FM depth cents | 104 | 94 to 318 | 74 to 1038 | 12 |
| side/mid dB | -3.7 | -6.4 to -1.2 | -61.4 to 0.8 | 66 |
| side/mid 60 to 120 Hz dB | -32.0 | -36.9 to -27.0 | -63.5 to -11.8 | 66 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 25 | 25 to 4700 | 66 |
| tail vs key token cents | +253 | +55 to +287 | -10 to +298 | 3 |

Pitch drop tracked in 31% of the full kicks (1 with a valid fit). Medians of those: tracked from 65 ms at 11.7 st above the tail, fitted start B3, time constant 65 ms, curvature 1.83, within 1 st of the tail after 128 ms.

Medoids: ref_a4db25af90, ref_879f0507a5, ref_0acf8e6d42, ref_aa47d607c5, ref_ff68e9fb97. Outliers: 0.

#### klaplong

7 kick estimates from 7 drops of 4 private tracks (151 hits averaged; mix-extracted, half weight). Hypothesis: Loud punchy 1-2 rhythm: retrigger of the punch at a tempo-synced offset (start with 1/16 and 1/8), own level and pitch offset.

![klaplong: tracked pitch curves and average spectrogram](img/analysis/klaplong.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 181 | 127 to 188 | 111 to 201 | 7 |
| gate hold ms | 366 | 262 to 366 | 216 to 366 | 7 |
| pitch tracked from ms | 45 | 40 to 52 | 35 to 80 | 7 |
| first tracked frame above tail st | 7.2 | 4.8 to 9.5 | 4.2 to 13.2 | 7 |
| fitted start Hz (extrapolated to onset) | 1546 | 110 to 2856 | 94 to 3293 | 6 |
| pitch end Hz | 48.0 | 41.3 to 54.7 | 41.0 to 54.8 | 6 |
| pitch time constant ms | 25 | 19 to 65 | 10 to 68 | 6 |
| pitch curvature | 1.00 | 1.00 to 2.49 | 1.00 to 2.87 | 6 |
| pitch settle ms (within 1 st) | 85 | 76 to 103 | 43 to 131 | 6 |
| pitch fit error cents | 92 | 8 to 298 | 8 to 354 | 6 |
| punch centroid Hz | 125 | 95 to 164 | 89 to 504 | 7 |
| tail centroid Hz | 282 | 148 to 692 | 144 to 841 | 7 |
| tail rolloff 85 % Hz | 287 | 111 to 923 | 88 to 1170 | 7 |
| tail flatness | 0.002 | 0.001 to 0.003 | 0.001 to 0.005 | 7 |
| harmonic to inharmonic dB | 6.8 | 6.5 to 12.0 | 2.2 to 13.4 | 7 |
| odd/even harmonics dB | -0.5 | -3.2 to +4.7 | -4.0 to +7.2 | 7 |
| harmonics within 30 dB | 12 | 11 to 22 | 9 to 30 | 7 |
| strongest bell Hz | 1132 | 710 to 1671 | 281 to 1857 | 7 |
| strongest residual resonance Hz | 1143 | 936 to 1206 | 879 to 1512 | 7 |
| comb cepstral strength | 6.8 | 5.4 to 7.3 | 4.0 to 8.7 | 7 |
| comb delay ms | 1.79 | 1.37 to 3.06 | 0.93 to 3.09 | 7 |
| tail AM rate Hz | 8.9 | 8.4 to 14.2 | 6.5 to 15.5 | 7 |
| tail AM depth dB | 2.2 | 0.7 to 7.6 | 0.1 to 12.5 | 7 |
| tail AM depth % | 13 | 4 to 41 | 1 to 62 | 7 |
| tail FM rate Hz | 14.4 | 10.4 to 15.2 | 6.5 to 22.2 | 7 |
| tail FM depth cents | 116 | 50 to 715 | 21 to 1383 | 7 |

Pitch drop tracked in 100% of the full kicks (6 with a valid fit). Medians of those: tracked from 42 ms at 6.8 st above the tail, fitted start F#6, time constant 25 ms, curvature 1.00, within 1 st of the tail after 85 ms.

Medoids: mix_klaplong_3_d4_g1, mix_klaplong_3_d1_g1, mix_klaplong_4_d3_g1, mix_klaplong_1_d2_g1, mix_klaplong_1_d1_g1. Outliers: 0.

#### barrel

3 kick estimates from 2 drops of 1 private tracks (202 hits averaged; mix-extracted, half weight). Hypothesis: Deep barrel-like hits to metallic punches, very bright tail end; hypothesis: tube-like resonance (comb or resonator) plus a bright tail end.

No plots: 3 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 176 | 71 to 176 | 36 to 176 | 3 |
| gate hold ms | 356 | 352 to 356 | 351 to 356 | 3 |
| pitch tracked from ms | 140 | 140 to 181 | 140 to 195 | 3 |
| first tracked frame above tail st | -6.2 | -6.2 to -2.9 | -6.2 to -1.8 | 3 |
| fitted start Hz (extrapolated to onset) | 28 | 28 to 28 | 28 to 28 | 2 |
| pitch end Hz | 56.1 | 56.0 to 56.2 | 56.0 to 56.2 | 2 |
| pitch time constant ms | 68 | 67 to 69 | 67 to 69 | 2 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 1.00 | 2 |
| pitch settle ms (within 1 st) | 170 | 168 to 172 | 168 to 172 | 2 |
| pitch fit error cents | 295 | 295 to 295 | 295 to 295 | 2 |
| punch centroid Hz | 161 | 161 to 221 | 161 to 241 | 3 |
| tail centroid Hz | 393 | 349 to 395 | 334 to 396 | 3 |
| tail rolloff 85 % Hz | 550 | 468 to 551 | 441 to 551 | 3 |
| tail flatness | 0.002 | 0.002 to 0.002 | 0.002 to 0.002 | 3 |
| harmonic to inharmonic dB | 11.7 | 6.0 to 11.8 | 4.0 to 11.9 | 3 |
| odd/even harmonics dB | -1.7 | -2.2 to -1.5 | -2.3 to -1.4 | 3 |
| harmonics within 30 dB | 12 | 12 to 28 | 12 to 33 | 3 |
| strongest bell Hz | 463 | 462 to 476 | 462 to 480 | 3 |
| strongest residual resonance Hz | 322 | 322 to 1074 | 322 to 1324 | 3 |
| comb cepstral strength | 2.6 | 2.6 to 2.6 | 2.5 to 2.6 | 3 |
| comb delay ms | 2.77 | 2.51 to 4.67 | 2.42 to 5.30 | 3 |
| tail AM rate Hz | 8.6 | 6.0 to 8.6 | 5.1 to 8.6 | 3 |
| tail AM depth dB | 3.7 | 3.2 to 14.0 | 3.0 to 17.4 | 3 |
| tail AM depth % | 21 | 18 to 62 | 17 to 76 | 3 |
| tail FM rate Hz | 14.4 | 7.2 to 14.4 | 4.8 to 14.4 | 3 |
| tail FM depth cents | 416 | 409 to 678 | 407 to 766 | 3 |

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
| punch/tail boundary ms | 187 | 126 to 355 | 19 to 480 | 210 |
| useful length ms | 1408 | 1140 to 1700 | 735 to 2525 | 210 |
| gate hold ms | 1270 | 1005 to 1640 | 655 to 2470 | 210 |
| gate release ms | 35 | 10 to 60 | 5 to 290 | 210 |
| pitch tracked from ms | 75 | 50 to 90 | 30 to 155 | 210 |
| first tracked frame above tail st | 1.1 | 0.0 to 10.0 | -19.0 to 49.5 | 208 |
| fitted start Hz (extrapolated to onset) | 195 | 50 to 2625 | 30 to 3382 | 186 |
| pitch end Hz | 48.2 | 43.2 to 51.4 | 40.8 to 253.9 | 186 |
| pitch time constant ms | 70 | 36 to 130 | 16 to 867 | 186 |
| pitch curvature | 1.00 | 1.00 to 2.33 | 1.00 to 3.00 | 186 |
| pitch settle ms (within 1 st) | 113 | 57 to 154 | 0 to 1090 | 186 |
| pitch fit error cents | 7 | 3 to 48 | 1 to 1958 | 186 |
| punch centroid Hz | 566 | 399 to 744 | 192 to 1189 | 210 |
| tail centroid Hz | 503 | 194 to 856 | 77 to 1316 | 210 |
| tail rolloff 85 % Hz | 743 | 249 to 1222 | 80 to 1899 | 210 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 210 |
| harmonic to inharmonic dB | 14.9 | 9.0 to 19.9 | 5.3 to 29.1 | 203 |
| odd/even harmonics dB | +1.3 | -0.6 to +4.1 | -3.1 to +13.6 | 203 |
| harmonics within 30 dB | 35 | 14 to 63 | 5 to 102 | 203 |
| strongest bell Hz | 565 | 362 to 924 | 209 to 3115 | 210 |
| strongest residual resonance Hz | 562 | 314 to 911 | 205 to 2649 | 208 |
| comb cepstral strength | 9.2 | 5.5 to 17.0 | 3.7 to 37.6 | 210 |
| comb delay ms | 8.20 | 1.42 to 20.71 | 0.91 to 24.34 | 210 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 8.0 | 210 |
| tail AM rate Hz | 4.6 | 4.1 to 7.8 | 4.0 to 41.5 | 205 |
| tail AM depth dB | 1.6 | 0.9 to 3.2 | 0.3 to 7.3 | 205 |
| tail AM depth % | 9 | 5 to 18 | 2 to 40 | 205 |
| tail FM rate Hz | 12.5 | 5.9 to 16.4 | 4.1 to 50.5 | 203 |
| tail FM depth cents | 28 | 11 to 69 | 5 to 220 | 203 |
| side/mid dB | -20.6 | -29.2 to -14.7 | -87.7 to -10.4 | 210 |
| side/mid 60 to 120 Hz dB | -27.7 | -39.2 to -20.1 | -118.6 to -12.7 | 210 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 32 | 25 to 851 | 25 to 20000 | 210 |
| tail vs key token cents | -4 | -19 to -0 | -163 to +157 | 79 |

Pitch drop tracked in 42% of the full kicks (80 with a valid fit). Medians of those: tracked from 55 ms at 12.2 st above the tail, fitted start B5, time constant 71 ms, curvature 2.27, within 1 st of the tail after 133 ms.

Measured BPM (190 to 240, median 200, 210 kicks with a BPM) lies outside the BRIEF 4 range of 165 to 180. The measured range is kept; the brief is unchanged.

Medoids: ref_5d6cf1b4bb, ref_58900819d0, ref_ce34d8b4ca, ref_826ec335da, ref_b3de8507fc. Outliers: 0.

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
| punch/tail boundary ms | 175 | 108 to 299 | 30 to 382 | 203 |
| useful length ms | 390 | 390 to 730 | 331 to 2984 | 203 |
| gate hold ms | 385 | 301 to 390 | 115 to 2876 | 203 |
| gate release ms | 35 | 5 to 185 | 5 to 455 | 203 |
| pitch tracked from ms | 50 | 35 to 90 | 30 to 204 | 196 |
| first tracked frame above tail st | 11.0 | 4.3 to 16.5 | -0.5 to 28.1 | 184 |
| fitted start Hz (extrapolated to onset) | 478 | 201 to 2241 | 51 to 3573 | 172 |
| pitch end Hz | 48.5 | 43.4 to 51.7 | 38.0 to 67.9 | 172 |
| pitch time constant ms | 46 | 33 to 65 | 21 to 180 | 172 |
| pitch curvature | 1.00 | 1.00 to 1.24 | 0.91 to 3.00 | 172 |
| pitch settle ms (within 1 st) | 140 | 111 to 185 | 71 to 346 | 172 |
| pitch fit error cents | 14 | 5 to 174 | 2 to 382 | 172 |
| punch centroid Hz | 217 | 131 to 396 | 84 to 1225 | 203 |
| tail centroid Hz | 112 | 61 to 306 | 45 to 1000 | 203 |
| tail rolloff 85 % Hz | 104 | 70 to 235 | 51 to 1447 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 12.5 | 7.3 to 19.8 | 4.5 to 28.3 | 174 |
| odd/even harmonics dB | +2.3 | -1.9 to +7.7 | -9.3 to +18.1 | 174 |
| harmonics within 30 dB | 8 | 4 to 18 | 1 to 38 | 174 |
| strongest bell Hz | 564 | 390 to 802 | 231 to 6772 | 195 |
| strongest residual resonance Hz | 724 | 422 to 1324 | 222 to 5041 | 198 |
| comb cepstral strength | 5.3 | 4.0 to 7.9 | 3.0 to 21.9 | 203 |
| comb delay ms | 5.85 | 1.71 to 9.46 | 0.79 to 19.98 | 203 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 9.3 | 6.2 to 14.8 | 4.2 to 27.8 | 178 |
| tail AM depth dB | 2.7 | 0.9 to 6.6 | 0.1 to 16.3 | 178 |
| tail AM depth % | 15 | 5 to 36 | 1 to 73 | 178 |
| tail FM rate Hz | 12.5 | 7.2 to 17.1 | 4.9 to 20.8 | 167 |
| tail FM depth cents | 178 | 74 to 458 | 8 to 1148 | 167 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.0 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -27 | -90 to -12 | -293 to +122 | 45 |

Pitch drop tracked in 78% of the full kicks (136 with a valid fit). Medians of those: tracked from 40 ms at 14.4 st above the tail, fitted start C5, time constant 45 ms, curvature 1.00, within 1 st of the tail after 141 ms.

Medoids: ref_f4602558a2, ref_78dcd1b7c7, ref_379f0618d2, ref_c75497128c, ref_05bf231cfb. Outliers: 0.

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
| punch/tail boundary ms | 180 | 105 to 350 | 21 to 473 | 124 |
| useful length ms | 427 | 375 to 730 | 365 to 3000 | 124 |
| gate hold ms | 375 | 305 to 492 | 0 to 2784 | 124 |
| gate release ms | 100 | 5 to 178 | 0 to 293 | 124 |
| pitch tracked from ms | 40 | 35 to 55 | 30 to 96 | 124 |
| first tracked frame above tail st | 11.5 | 6.8 to 14.2 | 0.6 to 20.4 | 110 |
| fitted start Hz (extrapolated to onset) | 303 | 147 to 1079 | 88 to 3531 | 114 |
| pitch end Hz | 50.9 | 47.0 to 54.9 | 39.7 to 64.2 | 114 |
| pitch time constant ms | 46 | 29 to 69 | 16 to 96 | 114 |
| pitch curvature | 1.00 | 1.00 to 1.41 | 1.00 to 2.37 | 114 |
| pitch settle ms (within 1 st) | 132 | 98 to 163 | 51 to 233 | 114 |
| pitch fit error cents | 8 | 4 to 65 | 2 to 467 | 114 |
| punch centroid Hz | 172 | 123 to 247 | 96 to 493 | 124 |
| tail centroid Hz | 88 | 68 to 115 | 53 to 404 | 124 |
| tail rolloff 85 % Hz | 84 | 70 to 128 | 50 to 585 | 124 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 124 |
| harmonic to inharmonic dB | 16.1 | 11.5 to 22.3 | 6.3 to 26.7 | 107 |
| odd/even harmonics dB | +5.2 | +0.9 to +10.0 | -6.9 to +15.8 | 107 |
| harmonics within 30 dB | 8 | 4 to 12 | 2 to 22 | 107 |
| strongest bell Hz | 390 | 281 to 656 | 188 to 2337 | 118 |
| strongest residual resonance Hz | 697 | 410 to 1295 | 205 to 5928 | 121 |
| comb cepstral strength | 7.2 | 4.4 to 13.3 | 3.3 to 100.1 | 124 |
| comb delay ms | 5.84 | 2.02 to 10.15 | 0.92 to 17.54 | 124 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 7.0 | 124 |
| tail AM rate Hz | 7.6 | 5.6 to 14.0 | 5.0 to 24.4 | 108 |
| tail AM depth dB | 1.5 | 0.6 to 7.7 | 0.1 to 30.8 | 108 |
| tail AM depth % | 9 | 4 to 42 | 1 to 94 | 108 |
| tail FM rate Hz | 12.8 | 6.2 to 18.4 | 4.3 to 21.3 | 99 |
| tail FM depth cents | 70 | 25 to 293 | 12 to 880 | 99 |
| side/mid dB | -38.6 | -56.6 to -29.4 | -120.0 to -13.7 | 124 |
| side/mid 60 to 120 Hz dB | -45.4 | -69.7 to -33.2 | -120.0 to -20.0 | 124 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 3272 | 117 to 20000 | 25 to 20000 | 124 |
| tail vs key token cents | -8 | -49 to +6 | -201 to +72 | 41 |

Pitch drop tracked in 89% of the full kicks (90 with a valid fit). Medians of those: tracked from 40 ms at 12.4 st above the tail, fitted start D4, time constant 50 ms, curvature 1.00, within 1 st of the tail after 135 ms.

Medoids: ref_18a5c47afb, ref_adaa36b0fc, ref_ecb24d1df4, ref_e70af8ae90, ref_230136058c. Outliers: 1.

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
| punch/tail boundary ms | 161 | 110 to 193 | 30 to 426 | 108 |
| useful length ms | 438 | 340 to 712 | 258 to 3000 | 108 |
| gate hold ms | 410 | 328 to 618 | 243 to 1218 | 108 |
| gate release ms | 15 | 10 to 38 | 5 to 2130 | 108 |
| pitch tracked from ms | 55 | 35 to 98 | 30 to 184 | 104 |
| first tracked frame above tail st | 7.8 | 1.9 to 20.1 | -0.3 to 46.4 | 104 |
| fitted start Hz (extrapolated to onset) | 357 | 127 to 1590 | 43 to 3657 | 95 |
| pitch end Hz | 46.3 | 43.0 to 54.3 | 32.4 to 65.4 | 95 |
| pitch time constant ms | 64 | 49 to 95 | 23 to 871 | 95 |
| pitch curvature | 1.80 | 1.00 to 3.00 | 1.00 to 3.00 | 95 |
| pitch settle ms (within 1 st) | 129 | 90 to 154 | 0 to 251 | 95 |
| pitch fit error cents | 10 | 4 to 131 | 2 to 297 | 95 |
| punch centroid Hz | 312 | 234 to 418 | 172 to 1502 | 108 |
| tail centroid Hz | 345 | 230 to 481 | 80 to 1480 | 108 |
| tail rolloff 85 % Hz | 381 | 230 to 592 | 89 to 2222 | 108 |
| tail flatness | 0.001 | 0.000 to 0.005 | 0.000 to 0.008 | 108 |
| harmonic to inharmonic dB | 14.6 | 9.9 to 18.6 | 1.8 to 23.7 | 103 |
| odd/even harmonics dB | +0.5 | -1.6 to +2.5 | -6.0 to +13.5 | 103 |
| harmonics within 30 dB | 40 | 24 to 55 | 6 to 80 | 103 |
| strongest bell Hz | 434 | 328 to 660 | 205 to 1432 | 105 |
| strongest residual resonance Hz | 677 | 457 to 1154 | 216 to 4934 | 106 |
| comb cepstral strength | 9.5 | 5.4 to 15.6 | 3.6 to 25.4 | 108 |
| comb delay ms | 12.58 | 3.09 to 18.43 | 1.45 to 23.19 | 108 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 4.0 | 108 |
| tail AM rate Hz | 6.8 | 4.7 to 9.4 | 4.0 to 17.0 | 98 |
| tail AM depth dB | 0.9 | 0.5 to 2.1 | 0.3 to 5.8 | 98 |
| tail AM depth % | 5 | 3 to 12 | 1 to 32 | 98 |
| tail FM rate Hz | 16.1 | 8.6 to 18.9 | 4.7 to 26.2 | 93 |
| tail FM depth cents | 30 | 14 to 102 | 7 to 249 | 93 |
| side/mid dB | -23.5 | -33.2 to -18.5 | -120.0 to -6.9 | 108 |
| side/mid 60 to 120 Hz dB | -34.2 | -51.0 to -20.8 | -120.0 to -7.5 | 108 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 238 | 32 to 2749 | 25 to 20000 | 108 |
| tail vs key token cents | -3 | -6 to -1 | -6 to -1 | 2 |

Pitch drop tracked in 70% of the full kicks (70 with a valid fit). Medians of those: tracked from 42 ms at 16.2 st above the tail, fitted start C5, time constant 63 ms, curvature 2.07, within 1 st of the tail after 130 ms.

Medoids: ref_7bc57b03c8, ref_e01acc1f22, ref_fab80b2e55, ref_cefa03a6c1, ref_af8f197bb1. Outliers: 0.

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
| punch/tail boundary ms | 239 | 115 to 343 | 50 to 355 | 55 |
| useful length ms | 365 | 365 to 610 | 365 to 3000 | 55 |
| gate hold ms | 365 | 365 to 390 | 274 to 3000 | 55 |
| gate release ms | 5 | 5 to 99 | 5 to 205 | 55 |
| pitch tracked from ms | 75 | 51 to 104 | 31 to 139 | 55 |
| first tracked frame above tail st | 3.9 | 0.9 to 7.5 | 0.1 to 13.7 | 54 |
| fitted start Hz (extrapolated to onset) | 651 | 102 to 1966 | 49 to 3502 | 50 |
| pitch end Hz | 52.1 | 48.9 to 57.0 | 43.7 to 63.0 | 50 |
| pitch time constant ms | 36 | 28 to 65 | 14 to 1000 | 50 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 50 |
| pitch settle ms (within 1 st) | 102 | 81 to 140 | 0 to 238 | 50 |
| pitch fit error cents | 8 | 5 to 22 | 2 to 317 | 50 |
| punch centroid Hz | 265 | 192 to 345 | 91 to 663 | 55 |
| tail centroid Hz | 160 | 119 to 233 | 65 to 387 | 55 |
| tail rolloff 85 % Hz | 190 | 105 to 386 | 70 to 715 | 55 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 55 |
| harmonic to inharmonic dB | 15.8 | 12.0 to 21.5 | 6.3 to 25.1 | 54 |
| odd/even harmonics dB | +1.7 | -0.4 to +5.8 | -7.9 to +21.6 | 54 |
| harmonics within 30 dB | 18 | 6 to 26 | 3 to 48 | 54 |
| strongest bell Hz | 504 | 343 to 615 | 189 to 2520 | 55 |
| strongest residual resonance Hz | 765 | 510 to 1553 | 194 to 7223 | 54 |
| comb cepstral strength | 7.1 | 5.2 to 8.9 | 3.6 to 20.5 | 55 |
| comb delay ms | 5.58 | 1.53 to 10.09 | 0.97 to 20.62 | 55 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 9.0 | 55 |
| tail AM rate Hz | 6.5 | 5.5 to 9.6 | 4.3 to 24.5 | 47 |
| tail AM depth dB | 0.9 | 0.2 to 7.5 | 0.0 to 39.9 | 47 |
| tail AM depth % | 5 | 1 to 41 | 0 to 98 | 47 |
| tail FM rate Hz | 9.4 | 5.5 to 16.3 | 5.0 to 21.6 | 47 |
| tail FM depth cents | 60 | 29 to 242 | 15 to 871 | 47 |
| side/mid dB | -72.5 | -92.4 to -26.6 | -115.6 to -18.8 | 55 |
| side/mid 60 to 120 Hz dB | -69.3 | -92.5 to -38.0 | -119.0 to -21.7 | 55 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 20000 | 475 to 20000 | 25 to 20000 | 55 |
| tail vs key token cents | -0 | -16 to +2 | -253 to +6 | 14 |

Pitch drop tracked in 59% of the full kicks (29 with a valid fit). Medians of those: tracked from 55 ms at 7.0 st above the tail, fitted start E5, time constant 34 ms, curvature 1.00, within 1 st of the tail after 115 ms.

Medoids: ref_3ae5bde85b, ref_ffd59874f3, ref_f74287e9c7, ref_af197747b9, ref_84a692a5ee. Outliers: 0.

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
| punch/tail boundary ms | 175 | 108 to 299 | 30 to 382 | 203 |
| useful length ms | 390 | 390 to 730 | 331 to 2984 | 203 |
| gate hold ms | 385 | 301 to 390 | 115 to 2876 | 203 |
| gate release ms | 35 | 5 to 185 | 5 to 455 | 203 |
| pitch tracked from ms | 50 | 35 to 90 | 30 to 204 | 196 |
| first tracked frame above tail st | 11.0 | 4.3 to 16.5 | -0.5 to 28.1 | 184 |
| fitted start Hz (extrapolated to onset) | 478 | 201 to 2241 | 51 to 3573 | 172 |
| pitch end Hz | 48.5 | 43.4 to 51.7 | 38.0 to 67.9 | 172 |
| pitch time constant ms | 46 | 33 to 65 | 21 to 180 | 172 |
| pitch curvature | 1.00 | 1.00 to 1.24 | 0.91 to 3.00 | 172 |
| pitch settle ms (within 1 st) | 140 | 111 to 185 | 71 to 346 | 172 |
| pitch fit error cents | 14 | 5 to 174 | 2 to 382 | 172 |
| punch centroid Hz | 217 | 131 to 396 | 84 to 1225 | 203 |
| tail centroid Hz | 208 | 101 to 451 | 55 to 970 | 538 |
| tail rolloff 85 % Hz | 255 | 97 to 677 | 60 to 1432 | 538 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.003 | 538 |
| harmonic to inharmonic dB | 8.2 | 5.1 to 10.6 | 2.4 to 18.2 | 366 |
| odd/even harmonics dB | +0.1 | -2.8 to +2.3 | -7.6 to +6.8 | 366 |
| harmonics within 30 dB | 13 | 5 to 24 | 2 to 51 | 366 |
| strongest bell Hz | 584 | 412 to 1010 | 274 to 4538 | 514 |
| strongest residual resonance Hz | 785 | 467 to 1660 | 217 to 7816 | 533 |
| comb cepstral strength | 4.3 | 3.4 to 6.2 | 2.8 to 16.6 | 540 |
| comb delay ms | 3.32 | 1.70 to 8.25 | 0.95 to 17.69 | 540 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 10.7 | 5.6 to 18.4 | 4.0 to 32.5 | 416 |
| tail AM depth dB | 4.2 | 1.9 to 8.6 | 0.7 to 39.9 | 416 |
| tail AM depth % | 24 | 11 to 46 | 4 to 98 | 416 |
| tail FM rate Hz | 10.6 | 7.0 to 15.8 | 4.6 to 26.9 | 319 |
| tail FM depth cents | 257 | 96 to 414 | 21 to 977 | 319 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.0 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -27 | -90 to -12 | -293 to +122 | 45 |

#### speedcore

Derived from hardcore (203 library kicks) by tempo rescaling: time features and curve time axes x0.517, lengths clamped to one beat (200 ms). Not measured. Hypothesis: About 300 BPM: near-square overdrive, rolls become buzz.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 17.0 | 10.0 to 30.0 | 5.0 to 30.0 | 203 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -0.4 to 39.1 | 203 |
| punch/tail boundary ms | 90 | 56 to 154 | 16 to 198 | 203 |
| useful length ms | 200 | 200 to 200 | 171 to 200 | 203 |
| gate hold ms | 199 | 156 to 200 | 59 to 200 | 203 |
| gate release ms | 18 | 3 to 96 | 3 to 235 | 203 |
| pitch tracked from ms | 50 | 35 to 90 | 30 to 204 | 196 |
| first tracked frame above tail st | 11.0 | 4.3 to 16.5 | -0.5 to 28.1 | 184 |
| fitted start Hz (extrapolated to onset) | 478 | 201 to 2241 | 51 to 3573 | 172 |
| pitch end Hz | 48.5 | 43.4 to 51.7 | 38.0 to 67.9 | 172 |
| pitch time constant ms | 24 | 17 to 34 | 11 to 93 | 172 |
| pitch curvature | 1.00 | 1.00 to 1.24 | 0.91 to 3.00 | 172 |
| pitch settle ms (within 1 st) | 72 | 58 to 95 | 37 to 179 | 172 |
| pitch fit error cents | 14 | 5 to 174 | 2 to 382 | 172 |
| punch centroid Hz | 217 | 131 to 396 | 84 to 1225 | 203 |
| tail centroid Hz | 112 | 61 to 306 | 45 to 1000 | 203 |
| tail rolloff 85 % Hz | 104 | 70 to 235 | 51 to 1447 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 12.5 | 7.3 to 19.8 | 4.5 to 28.3 | 174 |
| odd/even harmonics dB | +2.3 | -1.9 to +7.7 | -9.3 to +18.1 | 174 |
| harmonics within 30 dB | 8 | 4 to 18 | 1 to 38 | 174 |
| strongest bell Hz | 564 | 390 to 802 | 231 to 6772 | 195 |
| strongest residual resonance Hz | 724 | 422 to 1324 | 222 to 5041 | 198 |
| comb cepstral strength | 5.3 | 4.0 to 7.9 | 3.0 to 21.9 | 203 |
| comb delay ms | 5.85 | 1.71 to 9.46 | 0.79 to 19.98 | 203 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 9.3 | 6.2 to 14.8 | 4.2 to 27.8 | 178 |
| tail AM depth dB | 2.7 | 0.9 to 6.6 | 0.1 to 16.3 | 178 |
| tail AM depth % | 15 | 5 to 36 | 1 to 73 | 178 |
| tail FM rate Hz | 12.5 | 7.2 to 17.1 | 4.9 to 20.8 | 167 |
| tail FM depth cents | 178 | 74 to 458 | 8 to 1148 | 167 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.0 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -27 | -90 to -12 | -293 to +122 | 45 |

#### terrorcore

Derived from hardcore (203 library kicks) by tempo rescaling: time features and curve time axes x0.633, lengths clamped to one beat (245 ms). Not measured. Hypothesis: Above 230 BPM: near-square overdrive, often bitcrushed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 17.0 | 10.0 to 30.0 | 5.0 to 30.0 | 203 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -0.4 to 39.1 | 203 |
| punch/tail boundary ms | 111 | 68 to 189 | 19 to 242 | 203 |
| useful length ms | 245 | 245 to 245 | 210 to 245 | 203 |
| gate hold ms | 244 | 191 to 245 | 73 to 245 | 203 |
| gate release ms | 22 | 3 to 117 | 3 to 288 | 203 |
| pitch tracked from ms | 50 | 35 to 90 | 30 to 204 | 196 |
| first tracked frame above tail st | 11.0 | 4.3 to 16.5 | -0.5 to 28.1 | 184 |
| fitted start Hz (extrapolated to onset) | 478 | 201 to 2241 | 51 to 3573 | 172 |
| pitch end Hz | 48.5 | 43.4 to 51.7 | 38.0 to 67.9 | 172 |
| pitch time constant ms | 29 | 21 to 41 | 13 to 114 | 172 |
| pitch curvature | 1.00 | 1.00 to 1.24 | 0.91 to 3.00 | 172 |
| pitch settle ms (within 1 st) | 89 | 70 to 117 | 45 to 219 | 172 |
| pitch fit error cents | 14 | 5 to 174 | 2 to 382 | 172 |
| punch centroid Hz | 217 | 131 to 396 | 84 to 1225 | 203 |
| tail centroid Hz | 112 | 61 to 306 | 45 to 1000 | 203 |
| tail rolloff 85 % Hz | 104 | 70 to 235 | 51 to 1447 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 12.5 | 7.3 to 19.8 | 4.5 to 28.3 | 174 |
| odd/even harmonics dB | +2.3 | -1.9 to +7.7 | -9.3 to +18.1 | 174 |
| harmonics within 30 dB | 8 | 4 to 18 | 1 to 38 | 174 |
| strongest bell Hz | 564 | 390 to 802 | 231 to 6772 | 195 |
| strongest residual resonance Hz | 724 | 422 to 1324 | 222 to 5041 | 198 |
| comb cepstral strength | 5.3 | 4.0 to 7.9 | 3.0 to 21.9 | 203 |
| comb delay ms | 5.85 | 1.71 to 9.46 | 0.79 to 19.98 | 203 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 9.3 | 6.2 to 14.8 | 4.2 to 27.8 | 178 |
| tail AM depth dB | 2.7 | 0.9 to 6.6 | 0.1 to 16.3 | 178 |
| tail AM depth % | 15 | 5 to 36 | 1 to 73 | 178 |
| tail FM rate Hz | 12.5 | 7.2 to 17.1 | 4.9 to 20.8 | 167 |
| tail FM depth cents | 178 | 74 to 458 | 8 to 1148 | 167 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.0 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -27 | -90 to -12 | -293 to +122 | 45 |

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
| punch/tail boundary ms | 132 | 34 to 295 | 14 to 464 | 591 |
| useful length ms | 600 | 335 to 1200 | 110 to 2979 | 591 |
| gate hold ms | 426 | 300 to 725 | 45 to 2784 | 591 |
| gate release ms | 65 | 5 to 130 | 5 to 570 | 591 |
| pitch tracked from ms | 50 | 35 to 85 | 30 to 155 | 512 |
| first tracked frame above tail st | 3.5 | -0.0 to 14.5 | -30.7 to 42.8 | 486 |
| fitted start Hz (extrapolated to onset) | 271 | 75 to 1667 | 31 to 6416 | 367 |
| pitch end Hz | 49.1 | 43.6 to 61.7 | 35.6 to 478.8 | 367 |
| pitch time constant ms | 57 | 31 to 123 | 14 to 945 | 367 |
| pitch curvature | 1.00 | 1.00 to 1.25 | 1.00 to 3.00 | 367 |
| pitch settle ms (within 1 st) | 122 | 69 to 196 | 0 to 738 | 367 |
| pitch fit error cents | 32 | 7 to 216 | 2 to 1705 | 367 |
| punch centroid Hz | 479 | 195 to 1063 | 101 to 1987 | 591 |
| tail centroid Hz | 440 | 142 to 1022 | 48 to 1752 | 582 |
| tail rolloff 85 % Hz | 454 | 125 to 1308 | 64 to 2810 | 582 |
| tail flatness | 0.001 | 0.000 to 0.003 | 0.000 to 0.008 | 582 |
| harmonic to inharmonic dB | 12.5 | 8.6 to 16.6 | 3.7 to 24.0 | 458 |
| odd/even harmonics dB | -0.1 | -3.0 to +3.2 | -10.4 to +9.8 | 458 |
| harmonics within 30 dB | 13 | 6 to 28 | 2 to 79 | 458 |
| strongest bell Hz | 573 | 438 to 820 | 252 to 3396 | 564 |
| strongest residual resonance Hz | 732 | 482 to 1358 | 268 to 6036 | 583 |
| comb cepstral strength | 7.1 | 4.5 to 11.1 | 3.2 to 24.2 | 591 |
| comb delay ms | 3.65 | 1.62 to 12.61 | 0.97 to 22.91 | 591 |
| secondary onsets | 0.0 | 0.0 to 2.0 | 0.0 to 5.0 | 591 |
| tail AM rate Hz | 7.1 | 5.3 to 13.4 | 4.0 to 38.4 | 504 |
| tail AM depth dB | 4.4 | 1.5 to 9.3 | 0.4 to 39.9 | 504 |
| tail AM depth % | 25 | 9 to 49 | 2 to 98 | 504 |
| tail FM rate Hz | 8.5 | 5.8 to 15.7 | 4.0 to 87.8 | 430 |
| tail FM depth cents | 152 | 62 to 385 | 16 to 1208 | 430 |
| side/mid dB | -19.1 | -54.9 to -6.2 | -120.0 to 0.2 | 591 |
| side/mid 60 to 120 Hz dB | -25.3 | -56.1 to -9.2 | -120.0 to -2.6 | 591 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 40 | 25 to 20000 | 25 to 20000 | 591 |
| tail vs key token cents | +3 | -13 to +36 | -510 to +389 | 101 |

Pitch drop tracked in 52% of the full kicks (204 with a valid fit). Medians of those: tracked from 35 ms at 13.5 st above the tail, fitted start C#5, time constant 52 ms, curvature 1.00, within 1 st of the tail after 137 ms.

Medoids: ref_4eac3c6429, ref_c843d16d78, ref_daebbbc50a, ref_2e6fb724f6, ref_57b361dc43. Outliers: 0.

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
| punch/tail boundary ms | 214 | 99 to 349 | 24 to 430 | 87 |
| useful length ms | 734 | 605 to 1200 | 600 to 1296 | 87 |
| gate hold ms | 595 | 395 to 792 | 340 to 1200 | 87 |
| gate release ms | 120 | 5 to 225 | 5 to 323 | 87 |
| pitch tracked from ms | 55 | 35 to 85 | 30 to 246 | 86 |
| first tracked frame above tail st | 0.2 | -0.1 to 3.7 | -29.8 to 44.7 | 78 |
| fitted start Hz (extrapolated to onset) | 91 | 44 to 3662 | 25 to 7340 | 64 |
| pitch end Hz | 51.6 | 44.0 to 89.8 | 38.1 to 286.5 | 64 |
| pitch time constant ms | 68 | 41 to 313 | 22 to 1000 | 64 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 64 |
| pitch settle ms (within 1 st) | 128 | 41 to 243 | 0 to 763 | 64 |
| pitch fit error cents | 89 | 13 to 1342 | 3 to 1924 | 64 |
| punch centroid Hz | 475 | 273 to 719 | 95 to 1594 | 87 |
| tail centroid Hz | 556 | 180 to 865 | 71 to 1621 | 87 |
| tail rolloff 85 % Hz | 633 | 235 to 1210 | 69 to 2397 | 87 |
| tail flatness | 0.001 | 0.000 to 0.002 | 0.000 to 0.005 | 87 |
| harmonic to inharmonic dB | 13.0 | 9.6 to 19.5 | 4.9 to 32.9 | 78 |
| odd/even harmonics dB | +1.6 | -1.9 to +7.1 | -7.1 to +29.2 | 78 |
| harmonics within 30 dB | 10 | 6 to 30 | 2 to 83 | 78 |
| strongest bell Hz | 626 | 452 to 798 | 350 to 2106 | 87 |
| strongest residual resonance Hz | 674 | 458 to 1043 | 332 to 2861 | 87 |
| comb cepstral strength | 9.5 | 6.8 to 15.0 | 3.7 to 23.0 | 87 |
| comb delay ms | 4.96 | 1.50 to 17.16 | 1.04 to 22.91 | 87 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 5.2 | 87 |
| tail AM rate Hz | 6.7 | 4.8 to 13.4 | 4.0 to 80.0 | 86 |
| tail AM depth dB | 5.1 | 2.3 to 11.6 | 0.8 to 25.0 | 86 |
| tail AM depth % | 29 | 13 to 58 | 5 to 89 | 86 |
| tail FM rate Hz | 9.0 | 6.5 to 16.7 | 4.6 to 86.7 | 74 |
| tail FM depth cents | 143 | 53 to 340 | 13 to 1596 | 74 |
| side/mid dB | -18.6 | -27.4 to -7.0 | -79.2 to -1.9 | 87 |
| side/mid 60 to 120 Hz dB | -25.5 | -46.7 to -7.4 | -87.2 to 0.3 | 87 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 55 | 25 to 1696 | 25 to 20000 | 87 |
| tail vs key token cents | -0 | -45 to +27 | -577 to +453 | 30 |

Pitch drop tracked in 26% of the full kicks (16 with a valid fit). Medians of those: tracked from 35 ms at 41.8 st above the tail, fitted start G6, time constant 61 ms, curvature 1.00, within 1 st of the tail after 178 ms.

Medoids: ref_217105ff64, ref_f370968f91, ref_4e175b89c6, ref_ba6432509d, ref_d663293189. Outliers: 0.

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
| punch/tail boundary ms | 295 | 142 to 371 | 30 to 460 | 75 |
| useful length ms | 1125 | 805 to 1295 | 560 to 1772 | 75 |
| gate hold ms | 980 | 666 to 1205 | 538 to 1718 | 75 |
| gate release ms | 20 | 5 to 105 | 5 to 250 | 75 |
| pitch tracked from ms | 85 | 70 to 115 | 30 to 284 | 74 |
| first tracked frame above tail st | 0.3 | -0.5 to 4.3 | -7.2 to 53.3 | 68 |
| fitted start Hz (extrapolated to onset) | 69 | 46 to 2556 | 35 to 3396 | 62 |
| pitch end Hz | 48.5 | 46.2 to 53.6 | 41.9 to 96.8 | 62 |
| pitch time constant ms | 89 | 39 to 218 | 22 to 1000 | 62 |
| pitch curvature | 1.00 | 1.00 to 1.38 | 1.00 to 3.00 | 62 |
| pitch settle ms (within 1 st) | 116 | 52 to 245 | 0 to 703 | 62 |
| pitch fit error cents | 34 | 4 to 136 | 2 to 2132 | 62 |
| punch centroid Hz | 976 | 730 to 1255 | 569 to 2398 | 75 |
| tail centroid Hz | 827 | 317 to 1540 | 168 to 2292 | 75 |
| tail rolloff 85 % Hz | 1200 | 467 to 2075 | 140 to 3908 | 75 |
| tail flatness | 0.001 | 0.000 to 0.003 | 0.000 to 0.007 | 75 |
| harmonic to inharmonic dB | 13.6 | 7.8 to 18.8 | 2.6 to 32.2 | 68 |
| odd/even harmonics dB | +1.9 | +0.2 to +7.3 | -4.1 to +11.7 | 68 |
| harmonics within 30 dB | 26 | 14 to 57 | 6 to 130 | 68 |
| strongest bell Hz | 1290 | 846 to 2049 | 449 to 3335 | 75 |
| strongest residual resonance Hz | 1189 | 817 to 2033 | 476 to 3456 | 75 |
| comb cepstral strength | 9.4 | 6.8 to 17.7 | 4.2 to 29.2 | 75 |
| comb delay ms | 1.50 | 0.92 to 18.19 | 0.69 to 23.14 | 75 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 5.8 | 75 |
| tail AM rate Hz | 4.9 | 4.0 to 9.3 | 4.0 to 18.8 | 73 |
| tail AM depth dB | 2.8 | 0.8 to 7.0 | 0.5 to 35.3 | 73 |
| tail AM depth % | 16 | 5 to 38 | 3 to 95 | 73 |
| tail FM rate Hz | 13.1 | 7.3 to 18.3 | 4.2 to 21.5 | 66 |
| tail FM depth cents | 49 | 17 to 143 | 3 to 478 | 66 |
| side/mid dB | -14.2 | -24.8 to -7.3 | -88.5 to -2.4 | 75 |
| side/mid 60 to 120 Hz dB | -21.8 | -31.3 to -10.1 | -114.2 to -2.3 | 75 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 65 | 25 to 196 | 25 to 20000 | 75 |
| tail vs key token cents | +15 | -20 to +203 | -85 to +518 | 22 |

Pitch drop tracked in 32% of the full kicks (20 with a valid fit). Medians of those: tracked from 52 ms at 6.4 st above the tail, fitted start B6, time constant 68 ms, curvature 1.36, within 1 st of the tail after 161 ms.

Medoids: ref_b10fde8e85, ref_c6c0281599, ref_e455b59652, ref_15fa0504b1, ref_84a14c5909. Outliers: 0.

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
| punch/tail boundary ms | 194 | 100 to 338 | 4 to 479 | 64 |
| useful length ms | 920 | 600 to 1200 | 550 to 1200 | 64 |
| gate hold ms | 720 | 600 to 1200 | 448 to 1200 | 64 |
| gate release ms | 5 | 5 to 130 | 5 to 212 | 64 |
| pitch tracked from ms | 98 | 60 to 130 | 30 to 456 | 64 |
| first tracked frame above tail st | -0.1 | -1.0 to 0.5 | -47.6 to 44.4 | 55 |
| fitted start Hz (extrapolated to onset) | 54 | 41 to 279 | 25 to 4244 | 30 |
| pitch end Hz | 75.8 | 49.5 to 197.7 | 46.7 to 830.7 | 30 |
| pitch time constant ms | 97 | 42 to 379 | 21 to 1000 | 30 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 1.00 | 30 |
| pitch settle ms (within 1 st) | 72 | 0 to 238 | 0 to 906 | 30 |
| pitch fit error cents | 57 | 14 to 345 | 3 to 2141 | 30 |
| punch centroid Hz | 760 | 432 to 958 | 266 to 1333 | 64 |
| tail centroid Hz | 881 | 734 to 1113 | 260 to 1401 | 64 |
| tail rolloff 85 % Hz | 1134 | 726 to 1479 | 257 to 1942 | 64 |
| tail flatness | 0.002 | 0.002 to 0.002 | 0.001 to 0.003 | 64 |
| harmonic to inharmonic dB | 15.2 | 10.7 to 20.1 | 4.9 to 25.6 | 54 |
| odd/even harmonics dB | -0.5 | -2.4 to +2.4 | -6.2 to +9.1 | 54 |
| harmonics within 30 dB | 32 | 11 to 46 | 5 to 67 | 54 |
| strongest bell Hz | 588 | 540 to 784 | 291 to 996 | 64 |
| strongest residual resonance Hz | 618 | 554 to 832 | 386 to 1628 | 64 |
| comb cepstral strength | 9.0 | 5.6 to 15.1 | 3.2 to 25.3 | 64 |
| comb delay ms | 15.31 | 8.58 to 19.83 | 1.20 to 22.03 | 64 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 2.6 | 64 |
| tail AM rate Hz | 6.6 | 4.6 to 13.4 | 4.0 to 82.4 | 62 |
| tail AM depth dB | 7.9 | 2.3 to 11.9 | 0.9 to 26.9 | 62 |
| tail AM depth % | 43 | 13 to 59 | 5 to 90 | 62 |
| tail FM rate Hz | 14.9 | 6.7 to 30.9 | 4.0 to 97.3 | 54 |
| tail FM depth cents | 152 | 72 to 316 | 9 to 538 | 54 |
| side/mid dB | -3.5 | -5.7 to -1.4 | -14.3 to 0.3 | 64 |
| side/mid 60 to 120 Hz dB | -4.1 | -7.3 to -1.4 | -19.5 to 1.1 | 64 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 25 | 25 to 25 | 64 |
| tail vs key token cents | +2 | -2 to +33 | -294 to +446 | 19 |

Pitch drop tracked in 16% of the full kicks (3 with a valid fit). Medians of those: tracked from 55 ms at 42.8 st above the tail, fitted start C8, time constant 47 ms, curvature 1.00, within 1 st of the tail after 199 ms.

Medoids: ref_110ef8d302, ref_5184af39f5, ref_32dbf03e16, ref_d5d8963180, ref_f3dee58459. Outliers: 3.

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
| punch/tail boundary ms | 245 | 69 to 350 | 35 to 460 | 30 |
| useful length ms | 1152 | 600 to 1200 | 600 to 1200 | 30 |
| gate hold ms | 1012 | 600 to 1200 | 600 to 1200 | 30 |
| gate release ms | 5 | 5 to 110 | 5 to 145 | 30 |
| pitch tracked from ms | 60 | 45 to 80 | 35 to 665 | 30 |
| first tracked frame above tail st | 0.2 | -0.5 to 1.6 | -9.3 to 40.0 | 29 |
| fitted start Hz (extrapolated to onset) | 50 | 40 to 481 | 23 to 2841 | 25 |
| pitch end Hz | 44.7 | 43.1 to 47.4 | 39.6 to 377.3 | 25 |
| pitch time constant ms | 322 | 41 to 396 | 10 to 849 | 25 |
| pitch curvature | 1.00 | 1.00 to 3.00 | 1.00 to 3.00 | 25 |
| pitch settle ms (within 1 st) | 261 | 66 to 541 | 0 to 862 | 25 |
| pitch fit error cents | 37 | 18 to 174 | 5 to 1912 | 25 |
| punch centroid Hz | 532 | 266 to 1035 | 132 to 2303 | 30 |
| tail centroid Hz | 837 | 386 to 1399 | 131 to 2220 | 30 |
| tail rolloff 85 % Hz | 1048 | 217 to 2220 | 117 to 3527 | 30 |
| tail flatness | 0.003 | 0.001 to 0.005 | 0.000 to 0.007 | 30 |
| harmonic to inharmonic dB | 12.3 | 9.6 to 16.9 | 3.5 to 19.3 | 29 |
| odd/even harmonics dB | +3.0 | +0.1 to +11.6 | -4.6 to +21.2 | 29 |
| harmonics within 30 dB | 27 | 6 to 69 | 5 to 116 | 29 |
| strongest bell Hz | 569 | 439 to 657 | 326 to 1765 | 30 |
| strongest residual resonance Hz | 644 | 557 to 990 | 440 to 2027 | 30 |
| comb cepstral strength | 9.2 | 6.6 to 11.2 | 3.8 to 19.5 | 30 |
| comb delay ms | 13.37 | 1.68 to 21.62 | 1.10 to 24.28 | 30 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 30 |
| tail AM rate Hz | 4.8 | 4.1 to 12.0 | 4.0 to 53.2 | 29 |
| tail AM depth dB | 2.7 | 0.7 to 4.9 | 0.1 to 7.9 | 29 |
| tail AM depth % | 16 | 4 to 28 | 0 to 43 | 29 |
| tail FM rate Hz | 9.2 | 5.9 to 13.2 | 4.9 to 18.9 | 28 |
| tail FM depth cents | 89 | 45 to 126 | 19 to 786 | 28 |
| side/mid dB | -6.4 | -10.7 to -3.3 | -13.4 to -1.2 | 30 |
| side/mid 60 to 120 Hz dB | -3.0 | -6.3 to -1.8 | -11.2 to 1.8 | 30 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 25 | 25 to 25 | 30 |
| tail vs key token cents | +0 | -82 to +1 | -137 to +302 | 11 |

Pitch drop tracked in 14% of the full kicks (4 with a valid fit). Medians of those: tracked from 108 ms at 25.9 st above the tail, fitted start C#6, time constant 311 ms, curvature 3.00, within 1 st of the tail after 465 ms.

Medoids: ref_857c8a3eba, ref_7fe24a8701, ref_6ef96efd03, ref_2a52dd78cf, ref_23720ec73e. Outliers: 0.

#### krach

4 kick estimates from 4 drops of 3 private tracks (79 hits averaged; mix-extracted, half weight). Hypothesis: Saw-based, very short hard knock, extremely long tail: sub-knock lane (bell cut 6 to 24 dB for 5 to 40 ms), saw tail with long hold.

No plots: 4 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 244 | 233 to 253 | 229 to 256 | 4 |
| gate hold ms | 358 | 348 to 378 | 341 to 396 | 4 |
| pitch tracked from ms | 45 | 38 to 50 | 35 to 50 | 4 |
| first tracked frame above tail st | 18.0 | 16.6 to 19.3 | 16.6 to 19.3 | 2 |
| fitted start Hz (extrapolated to onset) | 2117 | 356 to 3781 | 202 to 3839 | 4 |
| pitch end Hz | 56.5 | 49.7 to 59.1 | 44.6 to 60.0 | 4 |
| pitch time constant ms | 44 | 25 to 87 | 22 to 113 | 4 |
| pitch curvature | 1.00 | 1.00 to 1.27 | 1.00 to 1.53 | 4 |
| pitch settle ms (within 1 st) | 173 | 106 to 233 | 94 to 237 | 4 |
| pitch fit error cents | 203 | 83 to 286 | 5 to 326 | 4 |
| punch centroid Hz | 150 | 127 to 190 | 121 to 214 | 4 |
| tail centroid Hz | 572 | 132 to 1110 | 132 to 1209 | 4 |
| tail rolloff 85 % Hz | 994 | 74 to 2199 | 70 to 2488 | 4 |
| tail flatness | 0.003 | 0.000 to 0.007 | 0.000 to 0.008 | 4 |
| harmonic to inharmonic dB | 12.6 | 12.6 to 14.5 | 12.6 to 15.2 | 3 |
| odd/even harmonics dB | +3.2 | -0.4 to +5.0 | -1.6 to +5.6 | 3 |
| harmonics within 30 dB | 16 | 12 to 18 | 10 to 19 | 3 |
| strongest bell Hz | 864 | 629 to 1590 | 515 to 2193 | 4 |
| strongest residual resonance Hz | 683 | 606 to 1462 | 586 to 2186 | 4 |
| comb cepstral strength | 4.5 | 4.3 to 8.5 | 4.2 to 12.4 | 4 |
| comb delay ms | 3.27 | 1.69 to 6.35 | 1.37 to 8.16 | 4 |
| tail AM rate Hz | 18.9 | 16.0 to 21.3 | 14.6 to 22.2 | 4 |
| tail AM depth dB | 1.3 | 0.9 to 1.7 | 0.9 to 1.8 | 4 |
| tail AM depth % | 7 | 5 to 10 | 5 to 10 | 4 |
| tail FM rate Hz | 12.2 | 9.6 to 14.7 | 9.6 to 14.7 | 2 |
| tail FM depth cents | 82 | 52 to 111 | 52 to 111 | 2 |

Pitch drop tracked in 100% of the full kicks (too few for statistics).

Medoids: mix_krach_4_d1_g1, mix_krach_4_d2_g1, mix_krach_1_d2_g1, mix_krach_2_d2_g1. Outliers: 0.

#### downtempo

2 kick estimates from 2 drops of 2 private tracks (99 hits averaged; mix-extracted, half weight). Hypothesis: 100 to 140 BPM, bigger and heavier: uptempo chain with a longer tail hold; tail length is tempo-relative (beats).

No plots: 2 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 271 | 171 to 371 | 171 to 371 | 2 |
| gate hold ms | 551 | 506 to 596 | 506 to 596 | 2 |
| pitch tracked from ms | 50 | 40 to 60 | 40 to 60 | 2 |
| first tracked frame above tail st | 6.6 | 0.6 to 12.7 | 0.6 to 12.7 | 2 |
| fitted start Hz (extrapolated to onset) | 1613 | 595 to 2631 | 595 to 2631 | 2 |
| pitch end Hz | 44.9 | 41.1 to 48.7 | 41.1 to 48.7 | 2 |
| pitch time constant ms | 24 | 13 to 34 | 13 to 34 | 2 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 1.00 | 2 |
| pitch settle ms (within 1 st) | 92 | 55 to 130 | 55 to 130 | 2 |
| pitch fit error cents | 162 | 4 to 321 | 4 to 321 | 2 |
| punch centroid Hz | 442 | 71 to 812 | 71 to 812 | 2 |
| tail centroid Hz | 475 | 96 to 855 | 96 to 855 | 2 |
| tail rolloff 85 % Hz | 909 | 98 to 1720 | 98 to 1720 | 2 |
| tail flatness | 0.003 | 0.000 to 0.007 | 0.000 to 0.007 | 2 |
| harmonic to inharmonic dB | 13.0 | 6.6 to 19.4 | 6.6 to 19.4 | 2 |
| odd/even harmonics dB | +2.7 | +0.3 to +5.2 | +0.3 to +5.2 | 2 |
| harmonics within 30 dB | 18 | 14 to 23 | 14 to 23 | 2 |
| strongest bell Hz | 624 | 369 to 880 | 369 to 880 | 2 |
| strongest residual resonance Hz | 671 | 457 to 885 | 457 to 885 | 2 |
| comb cepstral strength | 5.7 | 4.7 to 6.8 | 4.7 to 6.8 | 2 |
| comb delay ms | 1.11 | 1.05 to 1.17 | 1.05 to 1.17 | 2 |
| tail AM rate Hz | 5.7 | 4.5 to 7.0 | 4.5 to 7.0 | 2 |
| tail AM depth dB | 2.7 | 0.3 to 5.1 | 0.3 to 5.1 | 2 |
| tail AM depth % | 15 | 2 to 29 | 2 to 29 | 2 |
| tail FM rate Hz | 5.6 | 4.5 to 6.7 | 4.5 to 6.7 | 2 |
| tail FM depth cents | 254 | 14 to 493 | 14 to 493 | 2 |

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
| pitch tracked from ms | 100 | 100 to 100 | 100 to 100 | 1 |
| first tracked frame above tail st | 3.9 | 3.9 to 3.9 | 3.9 to 3.9 | 1 |
| fitted start Hz (extrapolated to onset) | 143 | 143 to 143 | 143 to 143 | 1 |
| pitch end Hz | 48.5 | 48.5 to 48.5 | 48.5 to 48.5 | 1 |
| pitch time constant ms | 81 | 81 to 81 | 81 to 81 | 1 |
| pitch curvature | 2.15 | 2.15 to 2.15 | 2.15 to 2.15 | 1 |
| pitch settle ms (within 1 st) | 133 | 133 to 133 | 133 to 133 | 1 |
| pitch fit error cents | 3 | 3 to 3 | 3 to 3 | 1 |
| punch centroid Hz | 348 | 348 to 348 | 348 to 348 | 1 |
| tail centroid Hz | 558 | 558 to 558 | 558 to 558 | 1 |
| tail rolloff 85 % Hz | 662 | 662 to 662 | 662 to 662 | 1 |
| tail flatness | 0.002 | 0.002 to 0.002 | 0.002 to 0.002 | 1 |
| harmonic to inharmonic dB | 18.2 | 18.2 to 18.2 | 18.2 to 18.2 | 1 |
| odd/even harmonics dB | -0.0 | -0.0 to -0.0 | -0.0 to -0.0 | 1 |
| harmonics within 30 dB | 60 | 60 to 60 | 60 to 60 | 1 |
| strongest bell Hz | 783 | 783 to 783 | 783 to 783 | 1 |
| strongest residual resonance Hz | 516 | 516 to 516 | 516 to 516 | 1 |
| comb cepstral strength | 3.9 | 3.9 to 3.9 | 3.9 to 3.9 | 1 |
| comb delay ms | 6.91 | 6.91 to 6.91 | 6.91 to 6.91 | 1 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 0.0 | 1 |
| tail AM rate Hz | 5.3 | 5.3 to 5.3 | 5.3 to 5.3 | 1 |
| tail AM depth dB | 0.4 | 0.4 to 0.4 | 0.4 to 0.4 | 1 |
| tail AM depth % | 2 | 2 to 2 | 2 to 2 | 1 |
| tail FM rate Hz | 16.9 | 16.9 to 16.9 | 16.9 to 16.9 | 1 |
| tail FM depth cents | 6 | 6 to 6 | 6 to 6 | 1 |
| side/mid dB | -24.7 | -24.7 to -24.7 | -24.7 to -24.7 | 1 |
| side/mid 60 to 120 Hz dB | -33.7 | -33.7 to -33.7 | -33.7 to -33.7 | 1 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 572 | 572 to 572 | 572 to 572 | 1 |

Pitch drop tracked in 100% of the full kicks (too few for statistics).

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
| punch/tail boundary ms | 135 | 65 to 214 | 19 to 337 | 609 |
| useful length ms | 375 | 250 to 400 | 175 to 750 | 609 |
| gate hold ms | 245 | 140 to 385 | 95 to 430 | 609 |
| gate release ms | 55 | 10 to 115 | 5 to 245 | 609 |
| pitch tracked from ms | 40 | 30 to 60 | 30 to 135 | 601 |
| first tracked frame above tail st | 14.2 | 8.6 to 18.9 | -0.1 to 26.7 | 570 |
| fitted start Hz (extrapolated to onset) | 302 | 172 to 1049 | 54 to 3316 | 474 |
| pitch end Hz | 47.0 | 41.1 to 51.7 | 32.3 to 58.4 | 474 |
| pitch time constant ms | 60 | 39 to 82 | 19 to 137 | 474 |
| pitch curvature | 1.00 | 1.00 to 1.77 | 0.74 to 3.00 | 474 |
| pitch settle ms (within 1 st) | 161 | 117 to 211 | 68 to 308 | 474 |
| pitch fit error cents | 19 | 7 to 140 | 3 to 286 | 474 |
| punch centroid Hz | 165 | 112 to 276 | 78 to 750 | 609 |
| tail centroid Hz | 71 | 54 to 98 | 30 to 267 | 599 |
| tail rolloff 85 % Hz | 73 | 70 to 97 | 47 to 188 | 599 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 599 |
| harmonic to inharmonic dB | 10.8 | 6.9 to 15.8 | 2.6 to 23.9 | 512 |
| odd/even harmonics dB | -1.5 | -6.2 to +3.4 | -17.8 to +11.4 | 512 |
| harmonics within 30 dB | 4 | 2 to 7 | 1 to 17 | 512 |
| strongest bell Hz | 551 | 328 to 1229 | 205 to 7330 | 513 |
| strongest residual resonance Hz | 938 | 492 to 3930 | 252 to 10528 | 571 |
| comb cepstral strength | 6.0 | 4.3 to 11.7 | 3.0 to 42.5 | 609 |
| comb delay ms | 4.79 | 1.69 to 10.65 | 0.94 to 20.42 | 609 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 609 |
| tail AM rate Hz | 11.3 | 7.7 to 16.7 | 4.7 to 24.5 | 444 |
| tail AM depth dB | 3.4 | 1.2 to 6.3 | 0.2 to 21.4 | 444 |
| tail AM depth % | 19 | 7 to 35 | 1 to 84 | 444 |
| tail FM rate Hz | 12.9 | 8.4 to 17.4 | 4.7 to 20.8 | 400 |
| tail FM depth cents | 136 | 44 to 404 | 11 to 1026 | 400 |
| side/mid dB | -41.5 | -88.0 to -22.2 | -120.0 to -11.5 | 609 |
| side/mid 60 to 120 Hz dB | -52.6 | -108.3 to -30.9 | -120.0 to -14.4 | 609 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 931 | 126 to 20000 | 25 to 20000 | 609 |
| tail vs key token cents | -9 | -59 to +2 | -166 to +78 | 46 |

Pitch drop tracked in 89% of the full kicks (408 with a valid fit). Medians of those: tracked from 35 ms at 15.1 st above the tail, fitted start D#4, time constant 60 ms, curvature 1.09, within 1 st of the tail after 163 ms.

Medoids: ref_c1d74d803f, ref_89371d08eb, ref_536f774ff2, ref_aeda00a4b6, ref_cc1727e8a3. Outliers: 4.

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
| punch/tail boundary ms | 191 | 112 to 285 | 20 to 350 | 115 |
| useful length ms | 400 | 375 to 425 | 209 to 750 | 115 |
| gate hold ms | 375 | 324 to 400 | 127 to 415 | 115 |
| gate release ms | 15 | 5 to 60 | 5 to 346 | 115 |
| pitch tracked from ms | 45 | 36 to 65 | 30 to 134 | 111 |
| first tracked frame above tail st | 10.5 | 6.2 to 15.9 | -0.1 to 21.4 | 106 |
| fitted start Hz (extrapolated to onset) | 537 | 199 to 1749 | 66 to 3972 | 98 |
| pitch end Hz | 52.1 | 46.6 to 59.2 | 40.0 to 71.3 | 98 |
| pitch time constant ms | 47 | 34 to 67 | 20 to 138 | 98 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 98 |
| pitch settle ms (within 1 st) | 144 | 104 to 191 | 62 to 302 | 98 |
| pitch fit error cents | 174 | 19 to 260 | 2 to 376 | 98 |
| punch centroid Hz | 164 | 118 to 234 | 77 to 621 | 115 |
| tail centroid Hz | 140 | 76 to 256 | 51 to 585 | 115 |
| tail rolloff 85 % Hz | 110 | 72 to 239 | 63 to 851 | 115 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 115 |
| harmonic to inharmonic dB | 9.3 | 6.6 to 12.7 | 3.7 to 25.7 | 105 |
| odd/even harmonics dB | +0.3 | -2.1 to +5.8 | -6.1 to +17.1 | 105 |
| harmonics within 30 dB | 8 | 5 to 16 | 3 to 34 | 105 |
| strongest bell Hz | 755 | 422 to 2270 | 234 to 8803 | 110 |
| strongest residual resonance Hz | 1113 | 624 to 3954 | 268 to 9051 | 115 |
| comb cepstral strength | 4.8 | 3.6 to 7.1 | 3.0 to 14.9 | 115 |
| comb delay ms | 3.33 | 1.67 to 7.97 | 0.66 to 10.82 | 115 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 115 |
| tail AM rate Hz | 13.4 | 8.6 to 22.3 | 5.3 to 33.7 | 94 |
| tail AM depth dB | 4.8 | 1.9 to 7.5 | 0.5 to 16.0 | 94 |
| tail AM depth % | 27 | 11 to 41 | 3 to 73 | 94 |
| tail FM rate Hz | 14.2 | 10.2 to 18.7 | 5.2 to 26.2 | 88 |
| tail FM depth cents | 198 | 63 to 338 | 13 to 803 | 88 |
| side/mid dB | -19.2 | -27.6 to -16.2 | -120.0 to -5.7 | 115 |
| side/mid 60 to 120 Hz dB | -33.5 | -48.8 to -21.1 | -120.0 to -4.6 | 115 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 144 | 25 to 284 | 25 to 20000 | 115 |

Pitch drop tracked in 82% of the full kicks (81 with a valid fit). Medians of those: tracked from 40 ms at 11.3 st above the tail, fitted start C#5, time constant 46 ms, curvature 1.00, within 1 st of the tail after 144 ms.

Medoids: ref_940de6ffc6, ref_4acb0c50c4, ref_7325bbeadd, ref_d3398a00a6, ref_3d88611f0d. Outliers: 0.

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
| punch/tail boundary ms | 204 | 144 to 251 | 89 to 325 | 99 |
| useful length ms | 450 | 390 to 515 | 375 to 811 | 99 |
| gate hold ms | 378 | 372 to 420 | 346 to 433 | 99 |
| gate release ms | 35 | 11 to 75 | 5 to 236 | 99 |
| pitch tracked from ms | 40 | 30 to 50 | 30 to 110 | 99 |
| first tracked frame above tail st | 4.1 | 0.0 to 16.1 | -0.2 to 23.0 | 97 |
| fitted start Hz (extrapolated to onset) | 177 | 50 to 763 | 41 to 3513 | 80 |
| pitch end Hz | 44.1 | 42.1 to 49.5 | 38.4 to 58.3 | 80 |
| pitch time constant ms | 70 | 37 to 123 | 9 to 1000 | 80 |
| pitch curvature | 1.00 | 1.00 to 1.95 | 1.00 to 3.00 | 80 |
| pitch settle ms (within 1 st) | 123 | 22 to 191 | 0 to 293 | 80 |
| pitch fit error cents | 15 | 6 to 145 | 2 to 263 | 80 |
| punch centroid Hz | 113 | 82 to 166 | 51 to 464 | 99 |
| tail centroid Hz | 97 | 71 to 145 | 53 to 428 | 99 |
| tail rolloff 85 % Hz | 98 | 70 to 162 | 58 to 382 | 99 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.002 | 99 |
| harmonic to inharmonic dB | 14.5 | 12.3 to 18.4 | 6.8 to 28.3 | 97 |
| odd/even harmonics dB | -0.2 | -3.1 to +4.7 | -6.5 to +11.2 | 97 |
| harmonics within 30 dB | 11 | 7 to 22 | 4 to 36 | 97 |
| strongest bell Hz | 480 | 305 to 834 | 176 to 6867 | 99 |
| strongest residual resonance Hz | 604 | 375 to 1283 | 270 to 10880 | 96 |
| comb cepstral strength | 9.9 | 6.6 to 17.3 | 4.1 to 41.6 | 99 |
| comb delay ms | 18.16 | 4.53 to 20.44 | 0.92 to 23.08 | 99 |
| secondary onsets | 2.0 | 0.0 to 3.0 | 0.0 to 6.0 | 99 |
| tail AM rate Hz | 8.5 | 6.5 to 12.4 | 5.1 to 26.3 | 92 |
| tail AM depth dB | 1.4 | 0.9 to 3.9 | 0.4 to 18.1 | 92 |
| tail AM depth % | 8 | 5 to 22 | 2 to 78 | 92 |
| tail FM rate Hz | 10.0 | 6.9 to 14.0 | 5.6 to 20.5 | 92 |
| tail FM depth cents | 45 | 25 to 100 | 8 to 522 | 92 |
| side/mid dB | -24.8 | -30.2 to -19.1 | -120.0 to -11.8 | 99 |
| side/mid 60 to 120 Hz dB | -37.3 | -55.1 to -26.6 | -120.0 to -14.9 | 99 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 190 | 38 to 411 | 25 to 20000 | 99 |
| tail vs key token cents | +1 | -0 to +2 | -0 to +2 | 6 |

Pitch drop tracked in 51% of the full kicks (43 with a valid fit). Medians of those: tracked from 45 ms at 15.8 st above the tail, fitted start A#4, time constant 63 ms, curvature 1.00, within 1 st of the tail after 171 ms.

Medoids: ref_c145775d7d, ref_0dbaec47d8, ref_e6c2996b24, ref_f3169dd98a, ref_a4825af62e. Outliers: 0.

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
| punch/tail boundary ms | 330 | 204 to 370 | 134 to 410 | 21 |
| useful length ms | 800 | 800 to 800 | 800 to 800 | 21 |
| gate hold ms | 430 | 404 to 458 | 280 to 501 | 21 |
| gate release ms | 165 | 129 to 206 | 109 to 238 | 21 |
| pitch tracked from ms | 75 | 55 to 95 | 50 to 134 | 21 |
| first tracked frame above tail st | 6.9 | 3.8 to 10.8 | -1.0 to 15.7 | 21 |
| fitted start Hz (extrapolated to onset) | 3042 | 1539 to 3271 | 366 to 3658 | 20 |
| pitch end Hz | 51.0 | 48.2 to 54.0 | 45.1 to 59.2 | 20 |
| pitch time constant ms | 43 | 33 to 48 | 24 to 82 | 20 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 2.83 | 20 |
| pitch settle ms (within 1 st) | 160 | 132 to 189 | 98 to 204 | 20 |
| pitch fit error cents | 86 | 27 to 180 | 9 to 311 | 20 |
| punch centroid Hz | 135 | 113 to 200 | 82 to 310 | 21 |
| tail centroid Hz | 60 | 55 to 64 | 51 to 75 | 21 |
| tail rolloff 85 % Hz | 70 | 70 to 73 | 68 to 100 | 21 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.000 | 21 |
| harmonic to inharmonic dB | 17.9 | 13.7 to 22.5 | 6.4 to 33.2 | 20 |
| odd/even harmonics dB | -0.3 | -7.1 to +4.2 | -14.0 to +9.3 | 20 |
| harmonics within 30 dB | 4 | 3 to 5 | 2 to 6 | 20 |
| strongest bell Hz | 413 | 290 to 589 | 177 to 916 | 21 |
| strongest residual resonance Hz | 768 | 598 to 1676 | 205 to 7342 | 21 |
| comb cepstral strength | 4.5 | 3.8 to 6.6 | 3.4 to 12.8 | 21 |
| comb delay ms | 4.85 | 1.57 to 9.18 | 1.04 to 19.48 | 21 |
| secondary onsets | 1.0 | 0.0 to 1.0 | 0.0 to 1.0 | 21 |
| tail AM rate Hz | 7.2 | 5.6 to 13.0 | 4.0 to 24.5 | 21 |
| tail AM depth dB | 1.9 | 1.0 to 8.7 | 0.2 to 28.3 | 21 |
| tail AM depth % | 11 | 6 to 46 | 1 to 88 | 21 |
| tail FM rate Hz | 8.3 | 4.2 to 16.9 | 4.0 to 21.4 | 21 |
| tail FM depth cents | 84 | 34 to 1262 | 9 to 1901 | 21 |
| side/mid dB | -44.9 | -48.6 to -36.8 | -55.8 to -30.5 | 21 |
| side/mid 60 to 120 Hz dB | -55.3 | -64.5 to -47.8 | -71.6 to -41.2 | 21 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 936 | 589 to 20000 | 260 to 20000 | 21 |
| tail vs key token cents | -5 | -37 to +109 | -179 to +426 | 12 |

Pitch drop tracked in 81% of the full kicks (17 with a valid fit). Medians of those: tracked from 75 ms at 7.4 st above the tail, fitted start G7, time constant 42 ms, curvature 1.00, within 1 st of the tail after 165 ms.

Medoids: ref_efb1d8b3e4, ref_5926c52bdc, ref_0156a41ec0, ref_10504aecc4, ref_3d3b3298fd. Outliers: 0.

#### hardtek

7 kick estimates from 6 drops of 3 private tracks (126 hits averaged; mix-extracted, half weight). Hypothesis: French free-party kick (adjacent, low priority).

![hardtek: tracked pitch curves and average spectrogram](img/analysis/hardtek.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 206 | 146 to 223 | 91 to 316 | 7 |
| gate hold ms | 306 | 296 to 324 | 196 to 331 | 7 |
| pitch tracked from ms | 50 | 39 to 90 | 30 to 110 | 7 |
| first tracked frame above tail st | 0.4 | -0.0 to 1.3 | -0.2 to 7.8 | 6 |
| fitted start Hz (extrapolated to onset) | 47 | 44 to 828 | 38 to 3009 | 5 |
| pitch end Hz | 47.0 | 44.7 to 47.6 | 38.8 to 48.5 | 5 |
| pitch time constant ms | 62 | 29 to 381 | 6 to 484 | 5 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 1.00 | 5 |
| pitch settle ms (within 1 st) | 26 | 16 to 81 | 0 to 173 | 5 |
| pitch fit error cents | 11 | 6 to 40 | 6 to 91 | 5 |
| punch centroid Hz | 322 | 72 to 469 | 68 to 1052 | 7 |
| tail centroid Hz | 1172 | 123 to 1297 | 112 to 2929 | 7 |
| tail rolloff 85 % Hz | 1252 | 142 to 1795 | 125 to 5448 | 7 |
| tail flatness | 0.002 | 0.000 to 0.009 | 0.000 to 0.023 | 7 |
| harmonic to inharmonic dB | 8.5 | 6.1 to 13.9 | 5.8 to 24.0 | 5 |
| odd/even harmonics dB | +5.7 | -1.6 to +10.3 | -2.2 to +10.5 | 5 |
| harmonics within 30 dB | 15 | 13 to 23 | 7 to 38 | 5 |
| strongest bell Hz | 871 | 829 to 1148 | 324 to 1237 | 7 |
| strongest residual resonance Hz | 891 | 831 to 1230 | 480 to 9656 | 7 |
| comb cepstral strength | 4.9 | 4.1 to 6.2 | 3.6 to 10.4 | 7 |
| comb delay ms | 2.05 | 1.09 to 2.34 | 0.81 to 4.47 | 7 |
| tail AM rate Hz | 18.3 | 11.2 to 39.0 | 8.0 to 99.0 | 5 |
| tail AM depth dB | 1.5 | 0.6 to 6.2 | 0.2 to 18.1 | 5 |
| tail AM depth % | 9 | 3 to 29 | 1 to 78 | 5 |
| tail FM rate Hz | 16.8 | 12.3 to 45.5 | 9.0 to 73.1 | 4 |
| tail FM depth cents | 96 | 54 to 541 | 12 to 985 | 4 |

Pitch drop tracked in 17% of the full kicks (too few for statistics).

Medoids: mix_hardtek_1_d2_g1, mix_hardtek_1_d3_g1, mix_hardtek_4_d1_g2, mix_hardtek_1_d1_g1, mix_hardtek_4_d2_g1. Outliers: 0.

#### hardtekk

Uses the hardtek data (see there). Hypothesis: German hardtekk kick (adjacent, low priority).

<!-- auto:end -->
