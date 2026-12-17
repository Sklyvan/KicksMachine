# Analysis report (BRIEF 5)

Phase 2 analysis of the private reference library (MILESTONE 2). Everything below is statistics over anonymised ids; no file, folder or pack names appear here. Per-style numbers come from `data/targets/<style>.json` (`kicklab targets`); the generated tables and plots at the end come from `kicklab report`.

## Summary

- **Re-run in the PR #19 fix rounds (D-178 to D-185, then D-217 to D-222).** The pitch tracker, segmentation, retrigger, modulation, stereo and spectral analyzers were rewritten after the acceptance review and changed again after its second evaluation (punch/tail boundary, bells, comb, AM depth, pitch octave handling). The whole feature cache (20548 contents, feature version 7) was recomputed, the 41 targets and the generated part of this report regenerated. The third evaluation found this hand-written part still at feature version 6; every number in it was then re-read from the version 7 data (D-229) and the verdicts were re-judged against it. No verdict word moved, but many numbers did and four conclusions changed: the comb delay statistic (a comb is now reported for 9 percent of full kicks; where a tail pitch is known too, the median delay is 0.11 periods, not 0.27, and near one period in microwave only, not in 7 styles), the krach hold (no longer the whole beat in every estimate), the hardtek tail (not bright at 1.2 kHz, 450 Hz) and the uptempo zaag rate (7 percent above bounce's, not the same). Where an earlier claim could not be reproduced it was changed or dropped, and the places where a result became uncertain are listed in the last bullet of this summary.
- 20548 unique kick contents analysed (6691 full kicks, 11349 kick parts, 1199 kick FX, 1309 loops and rolls), 4 failures (silent files, D-185). The selection is the first run's (21692 contents) regrouped under D-161: bare natural letters group with their sharps (187 pitched-copy groups), so fewer copies count as separate samples. Pitched copies count once, with the weight of their group; every full kick therefore has weight 1 here, and the corpus-wide percentages below are shares of the 6688 analysed library full kicks (the three failed full kicks and the mix estimates are not in them). The version 6 run took 61 minutes at 5.64 files per second with 11 worker processes on the reference machine (i5-12400F; the first run took 30 minutes because the pitch tracker now works on a time-warped copy of each kick, about 0.7 s per kick); no wall time was recorded for the version 7 run, whose segmentation costs about 45 ms per file instead of 25 (D-219).
- 29 of 41 styles have library samples, 28 with at least 20 full kicks. Helicopter has one full kick, microwave 30. The 41 style ids include `reverse_bass_techno` (D-160; 99 library kicks) and `color_zaag` (no library kicks, brief-only). Stubs carry `"no_samples": true` (D-182): three brief-only (screech by request, color zaag, crossbreed) and three derived (speedcore, terrorcore, industrial hardcore).
- Five styles without library kicks are measured from kicks extracted from the drops of private song sources (D-037): barrel, klaplong, krach, downtempo and hardtek (hardtekk reads the hardtek data). 23 accepted estimates from 13 of 15 tracks average 657 kick hits in total (barrel 3 estimates, klaplong 7, krach 4, downtempo 2, hardtek 7). They are flagged `"source": "mix_extracted"`, `"verified_by_data": "partial"` and count at half weight, so each of these styles rests on 2 to 7 estimates from 1 to 4 tracks. Speedcore and terrorcore are derived from hardcore by tempo rescaling, industrial hardcore from hardcore plus industrial textures (D-039). Mainstream has 210 library kicks from a private folder override (D-038, D-039 update). Crossbreed and screech stay brief-only (screech by request).
- **Tail pitch is the most reliable measurement.** 85 percent of full kicks have a confident tail pitch (5702 of 6688); 70 percent of those sit between F1 and C2 (median G1, about 50 Hz), and 78 percent of the 1186 files with a key token have their tail on the root or the fifth of that key within 50 cents (77 percent on the root alone, so the fifth adds little; median deviation 13 cents). The voiced trackers agree on a median of 97 percent of tail frames.
- **The tail sweeps in about half of the kicks, and how often depends on the construction.** A drop is a first tracked frame at least 3 semitones above the tail: it is seen in 55 percent of the 5702 full kicks with a tail pitch. Single-oscillator and sample-style kicks mostly sweep: reverse bass 91 percent, gabber and hard techno 89, laser 88, hardpsy 87, schranz 83, jumpstyle 81, hardcore 80. Layered hardstyle and rawstyle kicks mostly do not: euphoric 28 percent, raw 43, tonal 48, zaag 7. In those the first trackable frame comes late (median 105 ms for euphoric, 115 ms for raw) and in 46 percent of euphoric and 31 percent of raw kicks the tail is already within 1 semitone of its note there. The high content before that is read as a separate punch layer (noise-like, or a steady tone), not a continuous sweep of the tail oscillator. That reading is an inference: nothing before 30 ms is ever tracked (D-178), so a sweep that ends before the first trackable frame cannot be told from no sweep.
- **Where a drop is tracked it settles in a median 154 ms** (IQR 118 to 216; 55 percent of the 2652 fitted drops settle between 100 and 200 ms, 70 percent within 200 ms). Style medians run from 110 to 319 ms over the 24 styles with at least 10 fitted drops: 15 of them between 130 and 170 ms, laser 319 ms, gated 235, industrial 219, uptempo zaag 207, tonal 176; millennium (110) and early hardstyle (118) are fastest. The BRIEF "100 to 200 ms" rule for the punch sweep is therefore a typical range, not a universal one. The fall is mostly a plain exponential: corpus median curvature 1.0 (IQR 1.0 to 2.4), median time constant 61 ms (style medians 34 to 101 ms). A stretched fall (style median curvature 1.5 or more) appears in 7 of the 24 styles (reverse bass, raw, euphoric, frenchcore, mainstream, kloenk, tonal). The curvature numbers say little about shape: the fit tries curvature 1 first and keeps a free curvature only where it clearly helps (D-178), and a fast stretched fall is not observable after 30 ms (D-179). The fitted start is an extrapolation back to the onset: of the fitted drops 53 percent start above C5, 14 percent between C4 and C5, 33 percent below C4.
- Pitch fits are of mixed quality: 73 percent of full kicks have a fitted envelope, with a median fit error of 27 cents (IQR 7 to 176 cents), so a quarter of the fits are poor and the per-style start, end and time constant rest on the better half. A median of 5 percent of the frames with two voiced trackers is rejected for disagreement (mean 12 percent).
- Labels separate weakly: leave-one-out nearest-centroid accuracy of the combined feature space is 32 percent over 28 styles (chance 18) and 49 percent over 5 families (chance 39); handcrafted features alone reach 27 and 45 percent, the embedding alone 24 and 46. Styles overlap heavily inside a family, so presets are fitted to medoids and ranges, not to one style mean.
- **Uncertain or not judgeable.** (1) Styles with few files: helicopter (one full kick: no verdict possible), jumpstyle 21, microwave 30, mid-intro 32; most of the per-style pitch-drop statistics of zaag (7 fits), uptempo bounce (4), microwave (3) and color (2) rest on a handful of fits (kloenk, with 11, now has enough for a median). (2) The five mix-only styles rest on half-weight estimates from 1 to 4 tracks: klaplong, krach, downtempo and hardtek on 2 to 7 estimates, barrel on one track, and the level, stereo, transient, length, gate and retrigger features are excluded; their verdicts are weak. (3) Derived styles (speedcore, terrorcore, industrial hardcore) and hardtekk (which reads hardtek) have no data of their own: their hypotheses are kept unchanged and only the derivation is shown. (4) Screech, color zaag and crossbreed have no samples: hypotheses kept, presets stay `"verified": false`. (5) The "tail starts around C4 to C5" claim cannot be observed (nothing before 30 ms is tracked); only the extrapolated fit speaks to it. (6) Tail pitch is confident in only 57 percent of laser, 66 percent of unspecified hardstyle and 24 percent of color kicks, so their pitch statistics describe a subset. (7) Tail AM and FM rates are searched from 4 Hz upward; medians near 4.6 to 5.0 Hz (mainstream, early hardstyle, microwave, piep) sit close to that floor. (8) Mono files enter the stereo statistics at a -120 dB side/mid floor and the mono crossover sentinel of 20000 Hz (D-180), so quartiles of side/mid and crossover include them (13 percent of full kicks are fully mono); this report quotes medians and quartiles, never means.

## Method

Files are opened read-only, decoded and resampled to 48 kHz in memory (at most 3 s per one-shot, 16 s per loop); nothing is written to the library or copied elsewhere. Per-file features (BRIEF 5.1 to 5.10, definitions in D-030 to D-034, revised by D-178 to D-181):

1. Loudness: integrated, short-term and momentary maximum LUFS (BS.1770), 4x true peak, crest (true peak minus momentary maximum). Non-finite samples count as silence and the maxima are clamped at the floor (D-180).
2. RMS envelope on a 1 ms grid for the first 50 ms, then 5 ms; the decay time constant is a line through the dB envelope between 3 and 30 dB below the peak (D-180).
3. Segmentation: onset, tok length and contrast, punch/tail boundary (version 7, D-219: the end of the pitch sweep read from the phase of the body's zero crossings on a cleaned, level-independent track; without a clear sweep end a level drop, a decay that slows down (broken stick, D-180) and the flux and knee rule follow), hold, release, gate type.
4. Pitch (D-178): nothing before 30 ms after the onset is ever tracked, output or fitted, whatever the tok length. Each kick gets one pitch model from a first pYIN pass and a robust exponential fit refined from the instantaneous frequency; the signal is then resampled along that model so its pitch is constant (a time-warped copy), and pYIN (on a 1 kHz low-passed copy), subharmonic summation and PESTO (neural, CPU, pinned) all measure that steady copy. A frame counts when at least two voiced trackers agree within 50 cents (25 cents for the two-tracker fallback); the reported pitch is the pYIN value. Frames with two voiced trackers that disagree are rejected and counted (`pitch_rejected_ratio`). The fit is a pure exponential in semitones (curvature 1) first; a free curvature is kept only if it cuts the RMS error to 0.75 of it and by at least 3 cents. Start, end, time constant, settle time and fit error come from that fit; the start is extrapolated to the onset. An octave check on peaks, a bounded harmonic refinement and a fold of octave jumps in the seed (D-217) were added in version 7. A "drop" is a first tracked frame at least 3 semitones above the tail pitch.
5. Spectrum over time: centroid, roll-off and flatness of tok, punch and tail; centroid at 50, 100, 200 and 400 ms; average log-mel image.
6. Harmonics and resonance: harmonic-to-inharmonic ratio, odd/even balance, harmonics within 30 dB, 16-harmonic profile; persistent spectral-envelope peaks ("bells") every 25 ms, with the kick's own harmonic partials masked and a frequency reported only if it is a peak in at least two frames (D-181; version 7, D-220: a peaking bell fitted to the partial levels of stationary frames); residual long-term spectrum after harmonic removal and its peaks; cepstral comb detection with a parabola-interpolated delay (version 7, D-220: harmonic quefrencies lifted out, a comb reported only above a ripple threshold, read from the tail only).
7. Time structure: secondary onsets (retriggers, refined to the rise of the high band, offset error under 0.3 ms on synthetic fixtures, D-180), offbeat bounce and tail length in beats where a BPM token exists; loop hits and inter-onset intervals.
8. AM and FM of the tail fundamental over the hold region (D-181): the carrier is demodulated by a sliding sinusoid fit over one period, then rate and depth are fitted jointly (version 7, D-221: a model with one amplitude per harmonic and one shared modulation, which separates the sidebands that share a spectral line). AM depth is given in dB (`am_depth_db`, peak to peak of the envelope) and as a modulation index in percent (`am_depth_pct`); FM depth in cents. A scattering-transform experiment checks AM and FM rates on synthetic fixtures outside the fitting loop.
9. Stereo: side/mid per octave band and a mono crossover (interpolated in log frequency). A mono file reads -120 dB side/mid in every band and the crossover sentinel 20000 Hz (D-180), so mono files stay in the statistics instead of dropping out. Key consistency of the tail against the key token.
10. PANN Cnn14 embeddings, for clustering only (never in a fitting loss).

Pitch tracker agreement on full kicks (generated table below): where at least two trackers are voiced, all voiced trackers agree on a median of 97 percent of tail frames (83 percent frame-weighted); all three agree on a median of 46 percent (PESTO abstains above 450 Hz and on dense spectra); 71 percent of tail frames are accepted by the consensus. The median first tracked frame is 70 ms after the onset (60 ms over all one-shots), and the median fit error is 27 cents. On synthetic kicks (sine, tanh and saw sweeps, tau 20 to 100 ms) the shipped tracker was measured before the run: fitted start within 5 percent, end within 0.1 percent, time constant within 1.5 percent and fit error below 3 cents in the acceptance fixtures (D-178, D-179).

Mix-extracted kicks (D-037): song audio is decoded in memory from a private, git-ignored folder. The low-band onset envelope gives the tempo and a beat grid; drops are runs of at least 12 beats with a kick on the grid and a low-band level within 6 dB of the loudest run. One-beat windows are aligned on each kick by cross-correlation, grouped by tail note (tails are repitched per chord) and averaged; leads, vocals and noise not locked to the beat fall by 10 log10(N) dB. An estimate is accepted when the expected residual of the average (the per-hit residual minus 10 log10(N)) is -12 dB or lower and at least 12 hits were averaged. On synthetic mixes (a known kick under random leads at -6 dB and noise) the average recovers the tail pitch within 0.2 semitones, the hold within 15 ms and the -6 to -18 dB fall time within 15 percent. What a mix cannot give: absolute level and crest (the master), stereo (the rest of the mix), the transient (alignment jitter, hats), length and gate (the window ends at the next kick) and retriggers (beat-locked offbeat percussion survives the average). Those features are left out of mix-sourced targets; high-frequency features count at a quarter of a library kick. The mix kicks were re-extracted after the pitch rewrite.

Limitations: BPM tokens exist for only 699 full kicks, so tempo-relative measures (tail length in beats, retrigger offset in beats, offbeat bounce) rest on few files for most styles (uptempo, piep and laser have 5 or fewer). The mono crossover estimate reacts to low-level side energy in the lowest bands; the per-band side/mid ratios are more useful and are used in the overview. Since D-220 the cepstral comb is reported only above a ripple threshold (a flat spectrum has none): 587 of 6688 full kicks (9 percent) have a comb delay, none in mid-intro and helicopter and 1 to 20 percent in the other styles, so the style medians of the delay rest on few kicks. Measured against the fundamental period, which needs a tail pitch (417 of the 587), the median delay is a small fraction (0.11 periods) and sits at about one period only in microwave (1.05, 4 kicks; euphoric reads 1.3 from 12 kicks), where it is residual harmonic structure rather than evidence of a separate comb filter. The comb strength (computed for every kick, style medians 3.7 to 7.4) therefore says little about a comb in any style. Style labels come from names (D-013); a private list of likely mislabelled files exists for review by ear. Where a style has no samples its hypothesis is kept unchanged and its presets stay `"verified": false`.

## Universal anatomy against the data

| BRIEF 4 hypothesis | Verdict | Evidence (full kicks) |
|---|---|---|
| Tail falls to F1 to C2 and holds on the track key | Confirmed | 70 percent of confident tails between F1 and C2, median G1; 78 percent on the key token's root or fifth within 50 cents (77 percent on the root), median deviation 13 cents |
| Tail starts around C4 to C5 and falls within 100 to 200 ms | Refined | A drop is tracked in 55 percent of full kicks (87 to 91 percent in single-oscillator styles, 28 percent euphoric, 43 percent raw). Where it is, the fall settles in a median 154 ms (IQR 118 to 216; 55 percent between 100 and 200 ms). The start cannot be observed (nothing before 30 ms is tracked): at the median first tracked frame (45 ms) the pitch of those kicks is already about A2, and the extrapolated start is above C5 in 53 percent of the fits and between C4 and C5 in 14 percent. Layered kicks start the tail on its note; the high start belongs to the punch layer |
| Tok 5 to 15 ms | Refined | Median 18 ms, only 44 percent at 15 ms or shorter; 36 percent reach the 30 ms measurement cap (industrial, piep, uptempo bounce, mainstream, jumpstyle, color) |
| Everything below about 200 Hz mono | Confirmed for most styles | Side/mid in 60 to 120 Hz: median -31 dB, below -20 dB in 75 percent of full kicks; 13 percent are fully mono. Between -25 and -69 dB in hardstyle, raw, hardcore and techno styles (hardstyle -33, raw -26, hardcore -47, hard techno -53, millennium -69). Exceptions: uptempo bounce (-4 dB), microwave (-3), zaag (-17), piep (-22), industrial (-23) |
| Hard cut at the end | Refined | 52 percent hard cuts overall (36 percent gated fade, 11 percent natural decay); 67 to 92 percent in raw, frenchcore, zaag, reverse bass, mid-intro and hardpsy; under 5 percent in kloenk and color (natural or faded tails) |
| Loud, clipped masters | Confirmed | Momentary maximum between -10.9 and +1.7 LUFS per style (median -4.4), true peak median +1.3 dBTP; crest 0.6 to 1.4 dB in uptempo bounce, microwave and piep (very hard clipping), 9 to 13 dB in laser, tonal, hardstyle and color |

## Per-style findings and verdicts

Numbers are medians of full kicks (each counts once, see the Summary) unless stated. "Drop" = share of kicks whose first tracked frame is at least 3 semitones above the tail, with the median settle time of those. The verdict word is the first word of the cell (two words for "No samples" and "Not judged") and is the one logged for the style in D-184. The vocabulary is Confirmed, Refuted, Refined, No samples (brief-only, nothing measured) and Not judged: the derived styles (not measured, numbers scaled from another style) and helicopter (one kick) are Not judged, their hypotheses are kept and nothing is claimed about them.

### Hardstyle family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Euphoric | 574 | Confirmed, refined | Cleanest of the big styles (harmonic-to-inharmonic 16.6 dB versus 13.2 for raw), short tok (19 ms versus 28), punch centroid 332 Hz. The tail mostly holds its note (drop in 28 percent, first trackable frame at 105 ms, within 1 semitone of the tail in 46 percent): "pitch the tail only" matches a separate punch plus a flat repitched tail, with a sweeping minority. Tail A#1, 635 ms, 51 percent hard cut |
| Reverse bass | 85 | Confirmed | Darkest tail of the family (85 percent roll-off 79 Hz, centroid 149 Hz) as with a 250 to 400 Hz low-pass; secondary onsets in 67 percent of full kicks (kick plus offbeat bass hit), mono below 120 Hz (-37 dB), 92 percent hard cut |
| Mid-intro | 32 | Confirmed | Clean (harmonic-to-inharmonic 15.3 dB), drop in 71 percent, settle 162 ms, secondary onsets in 66 percent; few files |
| Laser | 92 | Confirmed, refined | Strongest and slowest sweep in the library: drop in 88 percent (of the 57 percent of kicks with a tail pitch), 31 semitones above the tail at the first tracked frame (40 ms), fitted start A5, time constant 101 ms, curvature 1.0 (plain exponential), settle 319 ms. The "open pitch decay" holds (settle 2 times mid-intro's 162 ms). "More linear" is not separable from a plain exponential with a long time constant: mid-intro fits the same curvature. The 380 Hz allpass dispersion is not visible (strongest bell 619 Hz, residual resonance 926 Hz) |
| Hardpsy | 132 | Confirmed | Secondary onsets in 89 percent (notes in a pattern), short 390 ms notes, strongest AM in the family (6.1 dB, next laser 3.5 dB) |
| Screech | 0 full | No samples | Brief-only (by request); hypothesis kept |
| Early hardstyle | 92 | Confirmed | Least distorted: harmonic-to-inharmonic 22.9 dB (highest), AM 0.9 dB, FM 15 cents (lowest), narrow (side/mid -45 dB overall, crossover about 2 kHz), long 827 ms tails, tail centroid 73 Hz |
| Hardstyle (unspecified) | 638 | Refined | Mixed bag (71 percent flagged as closer to another style); used as the family reference. The universal anatomy refines on it: tail pitch confident in only 66 percent, drop in 64 percent (settle 154 ms), tok 13 ms, tail G1, 40 percent hard cut |

### Rawstyle family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Raw | 1161 | Confirmed, refined | Long 455 ms tails, BPM 160 (191 files with a token), tail G1, odd harmonics dominate (+2.5 dB, weaker than gabber's +5.2), tok 28 ms, punch peaks ("bells") around 600 Hz and residual resonance around 730 Hz, inside the predicted 300 to 900 Hz growl band (61 and 50 percent of raw kicks have their strongest peak there). The tail often does not sweep (drop 43 percent, first trackable frame at 115 ms): the punch is a separate layer, as the construction describes |
| Gated | 304 | Refined | Wide punch: side/mid -3 dB at 500 to 1000 Hz and -2 dB at 1 to 2 kHz; drop tracked in 70 percent with a slow settle (235 ms); 44 percent hard cut, 41 percent gated fade. "No pitched tail" is refuted: 86 percent have a confident tail pitch (G1), as often as raw (85) |
| Industrial | 540 | Confirmed | Noisiest raw style (harmonic-to-inharmonic 8.0 dB), long tok (30 ms cap), strongest tail FM in the family (253 cents), wide (side/mid -12 dB overall), 520 ms |
| Kloenk / PVC | 120 | Refined | Monotone (drop 12 percent), long 1.5 s natural or faded tails (natural 40 percent, gated fade 56 percent), very wide (side about equal to mid above 250 Hz), fast tail modulation (FM 27 Hz), the reverb, flanger and ring-mod construction. "Bassy" is not seen: the dominant measured pitch is a resonance around D4 (301 Hz, tail centroid 1.4 kHz), only 21 percent of the tails fall between F1 and C2, and 25 percent have no confident tail pitch; pitch fits exist for 11 kicks only |
| Zaag | 123 | Confirmed | No transient sweep (drop 7 percent, tracked from 70 ms), rich harmonics (20.5 within 30 dB versus 10 for raw), brightness rises from 253 Hz at 100 ms to 662 Hz at 400 ms, 85 percent hard cut. The "narrow bells hunting harmonics" are not supported by the residual peak count (median 2 versus 1 for raw), and mono below 200 Hz holds only partly (side/mid -17 dB at 60 to 120 Hz) |
| Color | 66 | Confirmed | Gated: 135 ms long, almost never a hard cut (2 percent), no single pitch (24 percent with a tail pitch), high resonance around 1.6 kHz, wide (side/mid -3.7 dB), even harmonics dominate (-3.2 dB) |
| Color zaag | 0 | No samples | Brief-only (D-172): a color kick with a zaag tail; hypothesis kept, see color and zaag |
| Tonal | 224 | Confirmed, refined | One of the two steadiest tails (with early hardstyle): AM 0.7 dB, FM 23 cents; harmonic-to-inharmonic 15.5 dB (raw 13.2); 640 ms tails; less clipped (crest 8.9 dB). "Rumblier bass" is not visible in the spectrum: the tail centroid is higher than raw (187 versus 143 Hz) because harmonics sustain |
| Klaplong / pingpong | 7 mix estimates (4 tracks, 151 hits) | Refined, weak (mix) | At 160 BPM, 3 of 7 estimates show their first secondary onset at 0.50 beat (187 ms), the 1/8 offset; two more show one at 0.32 and 0.88 beat and two none. The library supports the 1/8 too (of 237 full-kick secondary onsets with a BPM token, 101 fall between 0.35 and 0.65 beats); a 1/16 offset (0.25 beat) is not seen. Unlike raw (drop 43 percent), all 7 estimates show a tracked drop (first frame 4 to 13 semitones above the tail at 35 to 80 ms; 6 usable fits: time constant 25 ms, settle 85 ms). Tail F#1 (E1 to A#1 across tracks), hold through the beat in 5 of 7 estimates (the other two hold 0.58 and 0.62 beat). Caution: offbeat percussion locked to the beat also survives the average, so the retrigger level and pitch offset are not taken from mixes |
| Barrel | 3 mix estimates (1 track, 202 hits) | Refined, weak (one track) | Cleanest extraction (average residual -28 dB for the two large estimates). The tail sits on G#1 with no downward sweep (the first tracked frame, at 140 ms, reads 2 to 6 semitones below the tail in all 3 estimates: not interpreted), holds the whole beat, and is only a little rougher than raw (harmonic-to-inharmonic 11.7 dB versus 13.2, 12 harmonics within 30 dB, fast FM at 14 Hz, 416 cents). The tail centroid falls from 327 Hz at 50 ms to 76 Hz at 200 ms, so a "bright tail end" is not seen in this track (the window ends at 356 ms and cannot show the end of a longer tail). The comb strength is the lowest of all styles (2.7, raw 4.8): no sign of a comb. Comb or tube resonator stays a hypothesis |

### Hardcore and uptempo family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Gabber | 124 | Confirmed | Strongest odd-harmonic dominance in the library (+5.2 dB, near-square overdrive), mono (side/mid -45 dB), 909-like sweep (drop 89 percent, fitted start F4, time constant 47 ms, settle 135 ms) |
| Hardcore (unspecified) | 203 | Confirmed | Drop 80 percent, settle 142 ms, mono (-47 dB), BPM 155 (80 tokens) |
| Millennium | 55 | Refined | The most mono style (side/mid -69 dB, 60 percent fully mono) with a short 365 ms tail and a low crest (3.1 dB against hardcore's 4.6: harder); "heavy reverb" is not visible as length or width |
| Frenchcore | 108 | Confirmed | BPM 200 (83 tokens), steady monotone tail (FM 30 cents, AM 0.8 dB), rich harmonics (40.5 within 30 dB versus 13.5 for uptempo), 79 percent hard cut |
| Uptempo (general) | 591 | Refined | Long 600 ms tails (413 ms hold), hard clipped (crest 5.8 dB), bright tails (centroid 453 Hz), strong tail modulation (AM 4.3 dB, FM 142 cents: as much AM as industrial, less FM). The tail notes are refuted: median G1, 63 percent between F1 and C2 and only 3 percent between D2 and A#2; the BPM claim rests on 5 tokens (all 200). The mainstream folder is a separate style (D-038) |
| Uptempo bounce | 64 | Confirmed | Tail AM 7.5 dB (40 percent index) at 6.5 Hz, which is a 1/8-note LFO at about 196 BPM; the hardest clipping in the library (crest 0.6 dB); wide even in the bass (side/mid -4 dB at 60 to 120 Hz), so the "mono sub" step is not universal |
| Uptempo zaag | 87 | Confirmed | Little sweep (drop 28 percent), bright tail (502 Hz), hard clipped (crest 2.6 dB), 4 residual resonance peaks; the bounce chain is weaker than bounce's (AM 4.7 dB against 7.5) and its rate is 7 percent higher (7.0 Hz against 6.5, inside the interquartile ranges of 5.3 to 13.0 and 4.6 to 13.4 Hz), so "lower" holds for depth and "shorter" shows only as a difference the spread of the rates cannot separate |
| Piep | 75 | Confirmed | Resonant punch around 1.2 kHz (strongest bell 1185 Hz, residual resonance 1.2 kHz, centroid 682 Hz at 100 ms), BPM 210 (5 tokens), crest 1.4 dB |
| Microwave | 30 | Refined | Very hard clipping (crest 1.2 dB), buzzy bright tail (centroid 837 Hz), slow pulsating modulation (AM 4.8 Hz, close to the 4 Hz floor of the search band, depth 2.8 dB; FM 92 cents at 8.1 Hz), long 1.15 s tails, wide (side/mid -3 dB at 60 to 120 Hz). The 2 to 3 kHz presence bell is refuted: 17 percent of microwave kicks have a residual peak in that band, about the corpus norm (10 to 40 percent per style); drop in 10 percent from 3 fits |
| Helicopter | 1 | Not judged (one kick) | One full kick (no secondary onset in it, which a one-shot cannot test); hypothesis kept |
| Krach | 4 mix estimates (3 tracks, 79 hits) | Refined, weak (mix, lowest quality) | BPM 150 to 169 (median 160). Tail F#1 and A1 in the 3 estimates with a tail pitch (median A1), holding most of the beat (hold 341 to 391 ms in 3 of 4, 241 ms in the fourth). The tail pitch is trackable from 35 to 50 ms in all 4 estimates and the first frame sits 17 to 19 semitones above the tail where a tail pitch exists, so the earlier reading (tail pitch only trackable 125 to 245 ms after the onset, as with a short knock) is not reproduced. The 5 to 40 ms sub-knock lane cannot be seen at all (nothing before 30 ms is tracked) and the "extremely long tail" is cut by the window. Tail AM 1 to 2 dB at 15 to 20 Hz in 3 estimates, 12.5 dB at 12 Hz in the fourth |
| Downtempo / slowtempo | 2 mix estimates (2 tracks, 99 hits) | Refined, weak (mix) | The two tracks run at 100 and 80 BPM, below the brief's 100 to 140. The tail holds 506 and 596 ms, 0.84 and 0.79 beats: the tail fills a fixed share of the beat, which supports tail length in beats (two estimates only). Tails E1 and G1; one is flat, the other starts 13 semitones above its tail at 40 ms (settle 130 ms). The library supports the same rule (useful length 1.1 beats at 150 to 165 BPM, 1.3 beats at 185 to 215 BPM and 1.8 beats above 215 BPM, without the mainstream one-shots, which run about 1.4 s up to 220 BPM and 1.1 s above it (20 kicks)) |
| Mainstream | 210 | Refuted | One library folder (private override, D-039 update). Intense and buzzy: momentary maximum -0.9 LUFS, crest 2.5 dB (hard clipped), 38 harmonics within 30 dB (uptempo 13.5), flat harmonic profile (2nd to 16th harmonic 13 to 23 dB below the fundamental; uptempo 17 to 31). Steady: AM 1.5 dB, FM 26 cents (uptempo 4.3 dB and 142 cents). "Very wide" is refuted: side/mid -28 dB at 60 to 120 Hz and -15 dB at 1 to 2 kHz, no wider than uptempo (-26 and -10). "Separated from uptempo and frenchcore mostly by BPM" is refuted too: the 210 tokens (190 to 240, median 200) match frenchcore's 200 and uptempo's 200, and lie above the brief's 165 to 180; the measured range is kept and flagged, the brief is unchanged. Tail F#1, 77 percent between F1 and C2, drop in 43 percent (12 semitones, settle 134 ms), long one-shots (1.4 s useful, 1.27 s hold, 61 percent hard cut) |
| Speedcore, terrorcore | 0 | Not judged (derived, D-039, not measured) | Hardcore targets rescaled from 155 BPM to 300 (x0.52) and 245 BPM (x0.63): time constant 24 and 29 ms, settle 73 and 89 ms, hold capped at one beat (200 and 245 ms). Hypothesis kept |
| Industrial hardcore | 0 | Not judged (derived, D-039, not measured) | Hardcore body, pitch and envelope with the industrial noise and modulation features (harmonic-to-inharmonic 8.0 dB, FM 253 cents), 150 to 200 BPM. Hypothesis kept |
| Crossbreed | 0 | No samples | Hypothesis kept |

### Adjacent

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Hard techno | 609 | Confirmed | Mono low end (side/mid -53 dB at 60 to 120 Hz), dark tail (centroid 70 Hz), drop 89 percent (fitted start E4, settle 164 ms), 588 loops |
| Reverse bass techno | 99 | Confirmed | Dark, mono techno kick with the reverse bass of its sibling: tail on F#1 (median MIDI note 30.0), tail centroid 97 Hz, roll-off 97 Hz, side/mid -37 dB at 60 to 120 Hz, 450 ms long, a median of 2 secondary onsets (reverse bass 1) and 63 percent hard cuts (reverse bass 92), loud (momentary maximum -5.3 LUFS, crest 5.3 dB), drop tracked in 52 percent |
| Schranz | 115 | Confirmed | Denser than hard techno (harmonic-to-inharmonic 9.3 dB against 10.7, 8.5 harmonics within 30 dB against 4, tail centroid 148 Hz against 70), drop 83 percent, 180 loops; the rumble part is not tested. Odd harmonics are not strong (+0.8 dB) |
| Jumpstyle | 21 | Confirmed | Clean 909 (harmonic-to-inharmonic 17.8 dB), secondary onsets in 67 percent (kick plus clap or bounce), 800 ms; few files |
| Hardtek | 7 mix estimates (3 tracks, 126 hits) | Refined, weak (mix), adjacent | BPM 180 to 200 (median 190). Flat tail on F#1 (drop tracked in 2 of 6 with a tail pitch), holding almost the whole beat in 4 of 7 estimates (median 306 ms of 316; the other three hold 191 to 241 ms, 0.60 to 0.80 beat). Tail centroid about 450 Hz, three times raw's 143 Hz, but spread from 117 to 2930 Hz over the estimates (the high ones partly hats: down-weighted) |
| Hardtekk | 0 | Refined, weak (hardtek data) | No separate source; flagged `"data_from": "hardtek"`, so it carries hardtek's verdict and numbers |

## MILESTONE 2: DSP blocks per style

Chosen from the measurements above and logged as D-035; revised where the re-run contradicted a choice, with the reasons in D-184. Common to all styles: a separate Punch layer and a Tail layer that holds the note (render and repitch), tail note range F1 to C2 following the key, tail length in beats, true-peak safety clipper, mono below the crossover (except where noted).

| Style | Punch | Tail and processing | Measured anchor |
|---|---|---|---|
| Euphoric | sine punch with a fast pitch envelope (about 10 semitones above the tail at 55 ms, settle about 130 ms), clean | flat repitched tail, EQ, 2 to 3 reprocess passes with soft distortion | drop 28 percent, settle 128 ms, harmonic-to-inharmonic 16.6 dB |
| Reverse bass | plain kick punch | saw or square bass, distortion then 250 to 400 Hz low-pass, retrigger on the offbeat | roll-off 79 Hz, secondary onsets 67 percent |
| Mid-intro, laser | sine with a long exponential pitch envelope (laser: tau about 101 ms, curvature 1, start about A5, settle 319 ms; mid-intro: tau 65 ms, settle 162 ms) | allpass disperser for laser bounce | laser drop 88 percent, settle 319 ms |
| Hardpsy | as euphoric | gated short notes from a pattern (retrigger) | secondary onsets 89 percent |
| Early hardstyle | sine punch | long clean tail, light saturation | harmonic-to-inharmonic 22.9 dB |
| Raw | sine punch with diode distortion and static flanger | triangle or sine tail, 400 to 500 Hz boost before distortion, growl band-pass lane 300 to 900 Hz, upward multiband, 3 to 5 reprocess passes | bells about 600 Hz, residual resonance about 730 Hz, odd harmonics +2.5 dB |
| Gated | distorted wide punch | pitched rumble on the key note (G1, as raw: 86 percent have a tail pitch), 100 percent wet reverb with gain lane, formant-lowered second reverb, hard clip, stereo widener above 250 Hz | side/mid -2 dB at 1 to 2 kHz, tail pitch 86 percent, settle 235 ms |
| Industrial | sine click plus club-kick rumble, wavefolder | static phaser hollowing, 300 Hz cut, two distortions, late rumble, noise-friendly chain | harmonic-to-inharmonic 8.0 dB, FM 253 cents |
| Kloenk | static saw punch, diode, bass flanger, ring mod | reverb tail of about 1.5 s whose high cut stays above the measured roll-off (2.1 kHz), inflator, soft clip, wide stereo | 1.5 s natural or faded tails, side about equal to mid, tail centroid 1.4 kHz |
| Zaag | no transient, saw or looped own render | hard distortion, bells kept from BRIEF 4 (15 to 20; the residual peak count of 2 does not support them), brightness rising over the tail | harmonics 20.5, centroid 253 to 662 Hz |
| Color | formant-shifted punch | allpass hollowing, resonator bank in a scale, gated short body (about 135 ms), no hard cut | resonance 1.6 kHz, 135 ms |
| Tonal | sine punch | static phaser, half-sine shaper, resonator bank on the note, no modulation, soft clip only | AM 0.7 dB, FM 23 cents, crest 8.9 dB |
| Klaplong | punch retrigger at 1/8 with level and pitch offset (1/16 stays an option, not seen in the data); swept punch (about 7 semitones above the tail at 40 ms, tau about 25 ms, settle 85 ms) | raw tail holding the beat | secondary onsets at 0.5 beat in 3 of 7 mix estimates and in 101 of 237 library onsets |
| Barrel | hypothesis: tube resonator (a comb is not supported) plus bright tail end | flat tail on the note, a little rough (fast 14 Hz FM, 416 cents) | one mix track, comb strength 2.7 |
| Gabber, hardcore | 909-style sine with a fast sweep (fitted start about F4 to C#5, tau about 45 to 47 ms, settle 135 to 142 ms) | square-ish overdrive, single layer, mono | odd harmonics +5.2 dB, drop 80 to 89 percent |
| Millennium | as gabber | reverb before distortion, fully mono | side/mid -69 dB, 60 percent fully mono |
| Frenchcore | punch from the same oscillator | EQ mids, distortion, resonant sub, 300 Hz cut, soft clips, monotone tail | FM 30 cents, harmonics 40.5 |
| Uptempo | sine sub plus osc lanes | EQ boost at the note (tail note range F1 to C2, not D2 to A#2), distortion, soft clip last, 3 to 4 reprocess passes, long tail in beats, tail AM and FM movement | crest 5.8 dB, 600 ms, AM 4.3 dB, FM 142 cents |
| Mainstream | sine punch on the note with a short sweep (drop in 43 percent, 12 semitones at 55 ms) | rich, hard-clipped steady tail, harmonic comb or resonator for the buzz, mono low end, narrow rather than wide, long hold | crest 2.5 dB, 38 harmonics, side/mid -21 dB |
| Uptempo bounce | as uptempo | 1/8 level LFO (about 8 dB), 2x square distortion, 2x soft clip, wide low end allowed | AM 7.5 dB at 6.5 Hz, crest 0.6 dB |
| Uptempo zaag, piep | as uptempo; piep adds a 1.2 kHz resonant layer (static phaser, octave osc) | hard distortion, peak hunting; zaag LFO depth about 5 dB | piep bell 1.2 kHz, crest 1.4 dB, zaag AM 4.7 dB |
| Microwave | as uptempo | slow (about 5 Hz) AM and FM movement on the tail (about 3 dB, 90 cents), very hard clipping, wide, no 2 to 3 kHz bell | AM 4.8 Hz, FM 92 cents, crest 1.2 dB |
| Krach | sub-knock lane (BRIEF 4, not testable: nothing before 30 ms is tracked) | long saw tail holding the beat | tail pitch from 35 to 50 ms in 4 of 4 mix estimates, swept start |
| Downtempo | as uptempo | tail length in beats (about 0.8 beat of hold at 80 to 100 BPM) | two mix tracks |
| Helicopter | punch retrigger (BRIEF 4) | unchanged | one sample |
| Speedcore, terrorcore | as gabber, time features rescaled from hardcore | square-ish overdrive, tail capped at one beat | derived |
| Industrial hardcore | as hardcore | industrial noise-friendly chain | derived |
| Hard techno, schranz | sine punch with a sweep (fitted start about E4 to D#5, settle 144 to 164 ms) | send into a long reverb, distortion, low-pass, mono | side/mid -53 dB, drop 83 to 89 percent |
| Hardtek, hardtekk | plain punch | flat tail on the note holding the beat, bright distortion | three mix tracks |

<!-- auto:begin -->

## Generated tables and plots

### Pitch tracker agreement

| measure | all one-shots | full kicks |
|---|---|---|
| files with a fitted pitch envelope | 55% | 73% |
| files with a confident tail pitch | 70% | 85% |
| median share of tail frames where all voiced trackers agree (2+ voiced) | 0.95 | 0.97 |
| frame-weighted agreement (2+ voiced) | 0.77 | 0.83 |
| median share of tail frames accepted (consensus) | 0.47 | 0.71 |
| median share of tail frames where all three agree | 0.03 | 0.46 |
| files where the sweep extension added frames | 0% | 0% |
| median first tracked frame (ms after onset) | 60.00 | 70.00 |
| median pitch fit error (cents) | 23.06 | 26.68 |

### Style overview (medians of full kicks)

| style | full kicks | weighted | parts | loops | hard cut | tail note | tracked from ms | first frame above tail st | drop tracked | drop settle ms | length ms | tok ms | tail centroid Hz | odd/even dB | HNR dB | AM dB | FM c | side/mid 60-120 Hz dB | side/mid 1-2 kHz dB |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| hardstyle | 638 | 638 | 1701 | 57 | 40% | G1 | 45 | 7.2 | 64% | 154 | 380 | 13 | 202 | +0.0 | 11 | 2.6 | 99 | -33 | -13 |
| euphoric | 574 | 574 | 167 | 1 | 51% | A#1 | 105 | 0.4 | 28% | 128 | 635 | 19 | 145 | +1.9 | 17 | 1.2 | 39 | -30 | -7 |
| hardpsy | 132 | 132 | 130 | 21 | 75% | G1 | 40 | 14.5 | 87% | 153 | 390 | 11 | 129 | -0.9 | 10 | 6.1 | 136 | -39 | -4 |
| early_hardstyle | 92 | 92 | 286 | 0 | 29% | G1 | 62 | 6.2 | 64% | 118 | 827 | 22 | 73 | +4.6 | 23 | 0.9 | 15 | -31 | -19 |
| laser | 92 | 92 | 97 | 0 | 27% | G1 | 40 | 29.7 | 88% | 319 | 442 | 28 | 176 | -4.0 | 9 | 3.5 | 427 | -39 | -44 |
| reverse_bass | 85 | 85 | 125 | 0 | 92% | G1 | 40 | 14.0 | 91% | 140 | 390 | 9 | 149 | +0.9 | 15 | 1.2 | 84 | -37 | -6 |
| mid_intro | 32 | 32 | 107 | 3 | 84% | G#1 | 40 | 14.7 | 71% | 162 | 390 | 10 | 207 | +1.6 | 15 | 1.0 | 52 | -35 | -6 |
| raw | 1161 | 1161 | 1660 | 93 | 67% | G1 | 115 | 1.8 | 43% | 162 | 455 | 28 | 143 | +2.5 | 13 | 2.3 | 86 | -26 | -4 |
| industrial | 540 | 540 | 2274 | 101 | 54% | G1 | 110 | 3.5 | 53% | 219 | 520 | 30 | 207 | -0.3 | 8 | 4.3 | 253 | -23 | -4 |
| gated | 304 | 304 | 586 | 10 | 44% | G1 | 90 | 6.6 | 70% | 235 | 520 | 21 | 181 | -0.6 | 11 | 4.7 | 214 | -33 | -2 |
| tonal | 224 | 224 | 0 | 25 | 44% | F#1 | 110 | 2.0 | 48% | 176 | 640 | 14 | 187 | +2.5 | 16 | 0.7 | 23 | -35 | -7 |
| zaag | 123 | 123 | 212 | 0 | 85% | G1 | 70 | -0.0 | 7% | 121 | 390 | 11 | 299 | +1.3 | 17 | 0.6 | 58 | -17 | -8 |
| kloenk_pvc | 120 | 120 | 144 | 0 | 4% | D4 | 120 | -19.6 | 12% | 132 | 1545 | 23 | 1372 | -2.7 | 14 | 5.0 | 117 | -27 | 2 |
| color | 66 | 66 | 172 | 0 | 2% | G3 | 65 | -18.8 | 31% | 104 | 135 | 30 | 1725 | -3.2 | 12 | 5.6 | 105 | -32 | -3 |
| mainstream | 210 | 210 | 0 | 0 | 61% | F#1 | 75 | 1.1 | 43% | 134 | 1355 | 30 | 510 | +1.2 | 15 | 1.5 | 26 | -28 | -15 |
| hardcore | 203 | 203 | 699 | 100 | 62% | G1 | 45 | 11.3 | 80% | 142 | 390 | 17 | 112 | +2.2 | 13 | 3.2 | 196 | -47 | -16 |
| gabber | 124 | 124 | 79 | 13 | 55% | G#1 | 40 | 11.4 | 89% | 135 | 427 | 15 | 85 | +5.2 | 16 | 1.5 | 69 | -45 | -26 |
| frenchcore | 108 | 108 | 11 | 1 | 79% | G1 | 55 | 8.7 | 70% | 129 | 438 | 22 | 345 | +0.5 | 15 | 0.8 | 30 | -34 | -15 |
| millennium | 55 | 55 | 30 | 0 | 71% | G#1 | 75 | 4.0 | 61% | 110 | 365 | 28 | 159 | +1.7 | 16 | 1.2 | 89 | -69 | -67 |
| uptempo | 591 | 591 | 522 | 100 | 38% | G1 | 50 | 3.5 | 51% | 139 | 600 | 17 | 453 | -0.2 | 12 | 4.3 | 142 | -26 | -10 |
| uptempo_zaag | 87 | 87 | 20 | 0 | 54% | G1 | 58 | 0.3 | 28% | 207 | 660 | 19 | 502 | +1.1 | 13 | 4.7 | 130 | -26 | -13 |
| piep | 75 | 75 | 92 | 0 | 60% | G1 | 85 | 0.3 | 32% | 162 | 1055 | 30 | 827 | +2.0 | 15 | 2.6 | 52 | -22 | -13 |
| uptempo_bounce | 64 | 64 | 42 | 0 | 62% | A#1 | 100 | -0.1 | 15% | 228 | 920 | 30 | 881 | -0.5 | 15 | 7.5 | 126 | -4 | -1 |
| microwave | 30 | 30 | 0 | 0 | 73% | F1 | 60 | 0.1 | 10% | 526 | 1152 | 4 | 837 | +2.9 | 12 | 2.8 | 92 | -3 | -2 |
| helicopter | 1 | 1 | 1 | 2 | n/a | G1 | 100 | 3.9 | 100% | n/a | 710 | 30 | 558 | -0.0 | 18 | 0.4 | 6 | -34 | -21 |
| hard_techno | 609 | 609 | 2721 | 588 | 43% | G1 | 40 | 14.6 | 89% | 164 | 375 | 10 | 70 | -1.3 | 11 | 3.4 | 116 | -53 | -14 |
| schranz | 115 | 115 | 190 | 180 | 56% | A1 | 45 | 10.5 | 83% | 144 | 400 | 14 | 148 | +0.8 | 9 | 5.0 | 193 | -34 | -6 |
| reverse_bass_techno | 99 | 99 | 142 | 0 | 63% | F#1 | 35 | 5.1 | 52% | 164 | 450 | 10 | 97 | -0.2 | 15 | 1.4 | 46 | -37 | -8 |
| jumpstyle | 21 | 21 | 39 | 0 | 76% | G#1 | 75 | 7.4 | 81% | 165 | 800 | 30 | 60 | -0.3 | 18 | 3.8 | 84 | -55 | -17 |

![Tail note, useful length and tail centroid per style](img/analysis/overview.png)

### Mix-extracted styles

Kick estimates from the drops of private song sources: beat-aligned synchronous averages (one per drop and tail note), accepted when the expected residual of the average is -12 dB or lower and at least 12 hits were averaged. They count at half weight; level, stereo, transient, beat-bounded length, gate and retrigger features are excluded and high-frequency features are down-weighted. Tracked-drop columns need at least 3 estimates with a tracked drop.

| style | tracks | drops | estimates | hits averaged | average residual dB | BPM | tail note | first frame above tail st | drop tracked | pitch drop st (tracked) | tau ms (tracked) | settle ms (tracked) | hold ms | tail centroid Hz |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| klaplong | 4 | 7 | 7 | 151 | -18.6 | 160 | F#1 | 7.3 | 100% | 57.0 | 25 | 85 | 361 | 282 |
| barrel | 1 | 2 | 3 | 202 | -27.8 | 160 | G#1 | -6.2 | 0% | n/a | n/a | n/a | 356 | 393 |
| krach | 3 | 4 | 4 | 79 | -15.9 | 160 | A1 | 18.7 | 100% | 42.2 | 61 | 229 | 348 | 287 |
| downtempo | 2 | 2 | 2 | 99 | -19.2 | 90 | F1 | 6.6 | 50% | n/a | n/a | n/a | 551 | 475 |
| hardtek | 3 | 6 | 7 | 126 | -15.3 | 190 | F#1 | 0.4 | 33% | n/a | n/a | n/a | 306 | 447 |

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
| 0 | 306 | 0% | 8% | 15% | 42% | 34% | uptempo 21%, kloenk_pvc 16% |
| 1 | 615 | 55% | 7% | 21% | 8% | 9% | hard_techno 53%, hardstyle 15% |
| 2 | 914 | 3% | 7% | 36% | 45% | 8% | euphoric 29%, raw 21% |
| 3 | 169 | 1% | 18% | 14% | 38% | 30% | industrial 30%, uptempo 27% |
| 4 | 547 | 16% | 4% | 39% | 29% | 11% | raw 16%, hardpsy 14% |
| 5 | 1632 | 14% | 8% | 15% | 60% | 3% | raw 34%, industrial 10% |
| 6 | 544 | 3% | 0% | 51% | 28% | 17% | hardstyle 47%, uptempo 17% |
| 7 | 656 | 1% | 28% | 11% | 32% | 29% | mainstream 23%, industrial 14% |
| 8 | 690 | 10% | 8% | 26% | 47% | 9% | raw 20%, euphoric 13% |
| 9 | 501 | 14% | 27% | 24% | 12% | 23% | uptempo 20%, hardcore 9% |

Likely mislabelled files (combined space: much closer to another style's centroid than to their own, margin above 1.0): 1672 of 6574. Share per style:

| style | share flagged |
|---|---|
| hardstyle | 71% |
| uptempo | 63% |
| kloenk_pvc | 42% |
| hard_techno | 33% |
| hardcore | 33% |
| laser | 33% |
| color | 24% |
| millennium | 24% |
| uptempo_zaag | 23% |
| industrial | 20% |
| schranz | 17% |
| reverse_bass_techno | 17% |

Strongest candidates (anonymised): ref_7628ba8521, ref_c2cd72a9ce, ref_1c99678b7f, ref_7848341fdc, ref_f78c9e02de, ref_cce52b6308, ref_52f790e149, ref_56db3475d8, ref_6c17321a3f, ref_26c356292a, ref_8e330190bd, ref_e2fcbd37a2, ref_c60f8a5b25, ref_8f068c85bb, ref_d06bda2aa3, ref_355f3d2b6c, ref_11e33c0c42, ref_d94c90fabe, ref_7c0f562efc, ref_08942ec9de.

Outliers within a style (distance to the style median above Q3 + 3 IQR of that style's distances): 35 of 6574. Farthest (anonymised): ref_f22c99f682, ref_523a4d1460, ref_63593a980d, ref_a8ece0e0e4, ref_7e289f7f55, ref_c9f99b399a, ref_53767b0a40, ref_237b7dff1b, ref_d2f4a0ae00, ref_e5538bbace, ref_fe53d1800c, ref_5650554c71, ref_dae261fb36, ref_6805cce65d, ref_d30ab5d2d4, ref_a11e9740fe, ref_c4a560734a, ref_2360fa9580, ref_d073383a97, ref_c780fd1bdc.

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
| punch/tail boundary ms | 70 | 22 to 211 | 14 to 408 | 638 |
| useful length ms | 380 | 120 to 655 | 70 to 2997 | 638 |
| gate hold ms | 170 | 60 to 400 | 30 to 1260 | 638 |
| gate release ms | 60 | 20 to 150 | 5 to 1045 | 638 |
| pitch tracked from ms | 45 | 35 to 85 | 30 to 159 | 455 |
| first tracked frame above tail st | 7.2 | 0.7 to 15.3 | -0.3 to 39.4 | 422 |
| fitted start Hz (extrapolated to onset) | 282 | 118 to 1191 | 44 to 3794 | 359 |
| pitch end Hz | 46.5 | 41.2 to 54.9 | 31.4 to 435.2 | 359 |
| pitch time constant ms | 60 | 35 to 98 | 15 to 1000 | 359 |
| pitch curvature | 1.00 | 1.00 to 1.64 | 1.00 to 3.00 | 359 |
| pitch settle ms (within 1 st) | 132 | 81 to 200 | 0 to 398 | 359 |
| pitch fit error cents | 13 | 5 to 77 | 2 to 427 | 359 |
| punch centroid Hz | 576 | 196 to 1325 | 93 to 2826 | 638 |
| tail centroid Hz | 202 | 88 to 1003 | 32 to 2086 | 638 |
| tail rolloff 85 % Hz | 216 | 85 to 1159 | 47 to 3627 | 638 |
| tail flatness | 0.000 | 0.000 to 0.002 | 0.000 to 0.010 | 638 |
| harmonic to inharmonic dB | 10.6 | 5.4 to 17.6 | 2.6 to 25.2 | 387 |
| odd/even harmonics dB | +0.0 | -2.4 to +3.5 | -8.6 to +7.6 | 387 |
| harmonics within 30 dB | 8 | 4 to 17 | 2 to 34 | 387 |
| strongest bell Hz | 586 | 389 to 943 | 197 to 3221 | 523 |
| strongest residual resonance Hz | 896 | 557 to 2123 | 228 to 8566 | 611 |
| comb cepstral strength | 4.5 | 3.5 to 6.6 | 2.6 to 19.7 | 631 |
| comb delay ms | 1.65 | 1.20 to 2.81 | 0.72 to 6.97 | 60 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 3.0 | 638 |
| tail AM rate Hz | 9.9 | 5.5 to 16.7 | 4.0 to 29.7 | 409 |
| tail AM depth dB | 2.6 | 0.9 to 5.8 | 0.1 to 18.2 | 409 |
| tail AM depth % | 15 | 5 to 32 | 0 to 78 | 409 |
| tail FM rate Hz | 10.6 | 6.3 to 16.8 | 4.0 to 53.8 | 314 |
| tail FM depth cents | 99 | 35 to 398 | 10 to 1079 | 314 |
| side/mid dB | -20.8 | -52.1 to -14.6 | -86.2 to -3.8 | 638 |
| side/mid 60 to 120 Hz dB | -33.2 | -57.6 to -22.2 | -120.0 to -7.2 | 638 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 159 | 25 to 20000 | 25 to 20000 | 638 |
| tail vs key token cents | +0 | -10 to +8 | -123 to +74 | 57 |

Pitch drop tracked in 64% of the full kicks (225 with a valid fit). Medians of those: tracked from 35 ms at 12.9 st above the tail, fitted start F4, time constant 60 ms, curvature 1.19, within 1 st of the tail after 154 ms.

Medoids: ref_a179358930, ref_86042d00a7, ref_ef4b0d9821, ref_10669ff930, ref_1310f48516. Outliers: 0.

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
| punch/tail boundary ms | 262 | 155 to 379 | 70 to 483 | 574 |
| useful length ms | 635 | 565 to 775 | 390 to 845 | 574 |
| gate hold ms | 450 | 400 to 550 | 385 to 770 | 574 |
| gate release ms | 140 | 35 to 220 | 5 to 325 | 574 |
| pitch tracked from ms | 105 | 65 to 130 | 35 to 154 | 573 |
| first tracked frame above tail st | 0.4 | -0.2 to 3.9 | -4.5 to 40.3 | 556 |
| fitted start Hz (extrapolated to onset) | 88 | 51 to 1850 | 29 to 3837 | 501 |
| pitch end Hz | 57.6 | 46.1 to 66.3 | 36.6 to 102.1 | 501 |
| pitch time constant ms | 72 | 35 to 193 | 21 to 1000 | 501 |
| pitch curvature | 1.00 | 1.00 to 1.58 | 1.00 to 3.00 | 501 |
| pitch settle ms (within 1 st) | 113 | 65 to 149 | 0 to 464 | 501 |
| pitch fit error cents | 12 | 6 to 62 | 3 to 289 | 501 |
| punch centroid Hz | 332 | 224 to 488 | 143 to 919 | 574 |
| tail centroid Hz | 145 | 103 to 234 | 61 to 702 | 574 |
| tail rolloff 85 % Hz | 140 | 84 to 255 | 68 to 1179 | 574 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 574 |
| harmonic to inharmonic dB | 16.6 | 11.1 to 21.2 | 4.7 to 28.3 | 543 |
| odd/even harmonics dB | +1.9 | -0.4 to +4.1 | -4.7 to +8.4 | 543 |
| harmonics within 30 dB | 14 | 10 to 21 | 5 to 47 | 543 |
| strongest bell Hz | 401 | 250 to 556 | 184 to 989 | 574 |
| strongest residual resonance Hz | 644 | 398 to 1028 | 182 to 3113 | 564 |
| comb cepstral strength | 4.5 | 3.8 to 5.5 | 3.0 to 8.6 | 574 |
| comb delay ms | 14.48 | 7.46 to 17.25 | 1.21 to 22.46 | 14 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 3.0 | 574 |
| tail AM rate Hz | 7.7 | 5.4 to 12.9 | 4.0 to 23.4 | 543 |
| tail AM depth dB | 1.2 | 0.6 to 5.6 | 0.2 to 14.3 | 543 |
| tail AM depth % | 7 | 4 to 31 | 1 to 68 | 543 |
| tail FM rate Hz | 10.3 | 6.2 to 17.0 | 4.0 to 25.5 | 523 |
| tail FM depth cents | 39 | 16 to 203 | 7 to 1136 | 523 |
| side/mid dB | -18.8 | -23.2 to -15.1 | -32.7 to -11.1 | 574 |
| side/mid 60 to 120 Hz dB | -29.8 | -38.8 to -23.3 | -65.8 to -12.9 | 574 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 72 | 25 to 186 | 25 to 866 | 574 |
| tail vs key token cents | +1 | -10 to +13 | -59 to +210 | 259 |

Pitch drop tracked in 28% of the full kicks (143 with a valid fit). Medians of those: tracked from 55 ms at 10.2 st above the tail, fitted start D6, time constant 62 ms, curvature 1.93, within 1 st of the tail after 128 ms.

Medoids: ref_6b29485f74, ref_d8769c0b29, ref_6912480ffd, ref_1a56598a42, ref_ade02d54df. Outliers: 10.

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
| punch/tail boundary ms | 207 | 171 to 297 | 117 to 344 | 132 |
| useful length ms | 390 | 390 to 478 | 375 to 754 | 132 |
| gate hold ms | 375 | 365 to 390 | 346 to 435 | 132 |
| gate release ms | 20 | 5 to 55 | 5 to 265 | 132 |
| pitch tracked from ms | 40 | 35 to 69 | 30 to 125 | 131 |
| first tracked frame above tail st | 14.5 | 8.3 to 20.8 | -0.1 to 34.0 | 123 |
| fitted start Hz (extrapolated to onset) | 752 | 235 to 2684 | 126 to 3428 | 116 |
| pitch end Hz | 48.6 | 43.1 to 52.3 | 38.0 to 62.7 | 116 |
| pitch time constant ms | 44 | 34 to 70 | 22 to 103 | 116 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 116 |
| pitch settle ms (within 1 st) | 152 | 119 to 186 | 88 to 310 | 116 |
| pitch fit error cents | 165 | 54 to 245 | 7 to 304 | 116 |
| punch centroid Hz | 170 | 129 to 273 | 91 to 576 | 132 |
| tail centroid Hz | 129 | 101 to 190 | 62 to 535 | 131 |
| tail rolloff 85 % Hz | 103 | 76 to 159 | 64 to 501 | 131 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 131 |
| harmonic to inharmonic dB | 10.4 | 7.5 to 12.8 | 3.9 to 17.0 | 121 |
| odd/even harmonics dB | -0.9 | -4.3 to +1.3 | -7.4 to +4.6 | 121 |
| harmonics within 30 dB | 11 | 8 to 18 | 4 to 35 | 121 |
| strongest bell Hz | 602 | 355 to 1069 | 217 to 8690 | 131 |
| strongest residual resonance Hz | 697 | 410 to 1600 | 186 to 8435 | 126 |
| comb cepstral strength | 5.9 | 4.4 to 10.1 | 3.2 to 24.3 | 132 |
| comb delay ms | 4.07 | 1.86 to 11.30 | 1.06 to 23.98 | 11 |
| secondary onsets | 2.0 | 1.0 to 3.0 | 0.0 to 4.0 | 132 |
| tail AM rate Hz | 10.2 | 8.8 to 15.8 | 4.8 to 24.8 | 111 |
| tail AM depth dB | 6.1 | 2.6 to 11.7 | 1.0 to 36.3 | 111 |
| tail AM depth % | 34 | 15 to 59 | 6 to 97 | 111 |
| tail FM rate Hz | 14.8 | 9.7 to 18.6 | 5.2 to 22.0 | 103 |
| tail FM depth cents | 136 | 73 to 394 | 32 to 1067 | 103 |
| side/mid dB | -19.4 | -27.0 to -15.0 | -45.2 to -9.9 | 132 |
| side/mid 60 to 120 Hz dB | -38.6 | -48.5 to -30.4 | -74.2 to -21.8 | 132 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 183 | 118 to 339 | 25 to 20000 | 132 |
| tail vs key token cents | -11 | -34 to +12 | -84 to +96 | 43 |

Pitch drop tracked in 87% of the full kicks (100 with a valid fit). Medians of those: tracked from 38 ms at 17.1 st above the tail, fitted start F#5, time constant 47 ms, curvature 1.00, within 1 st of the tail after 153 ms.

Medoids: ref_86ee8fcf87, ref_7e78db9f97, ref_bc4c47fc22, ref_0befd92078, ref_909b955149. Outliers: 0.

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
| punch/tail boundary ms | 141 | 64 to 270 | 25 to 465 | 92 |
| useful length ms | 827 | 780 to 1818 | 602 to 2431 | 92 |
| gate hold ms | 650 | 495 to 890 | 333 to 1395 | 92 |
| gate release ms | 280 | 128 to 578 | 60 to 1094 | 92 |
| pitch tracked from ms | 62 | 40 to 88 | 30 to 140 | 92 |
| first tracked frame above tail st | 6.2 | 1.3 to 12.4 | -0.1 to 18.2 | 91 |
| fitted start Hz (extrapolated to onset) | 195 | 90 to 846 | 41 to 3289 | 90 |
| pitch end Hz | 48.5 | 45.2 to 51.3 | 41.2 to 55.4 | 90 |
| pitch time constant ms | 58 | 34 to 90 | 18 to 770 | 90 |
| pitch curvature | 1.00 | 1.00 to 1.58 | 1.00 to 3.00 | 90 |
| pitch settle ms (within 1 st) | 102 | 69 to 165 | 0 to 232 | 90 |
| pitch fit error cents | 8 | 4 to 16 | 3 to 31 | 90 |
| punch centroid Hz | 210 | 138 to 450 | 94 to 1111 | 92 |
| tail centroid Hz | 73 | 56 to 92 | 46 to 134 | 92 |
| tail rolloff 85 % Hz | 83 | 70 to 128 | 51 to 194 | 92 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.000 | 92 |
| harmonic to inharmonic dB | 22.9 | 16.3 to 27.8 | 9.5 to 32.9 | 92 |
| odd/even harmonics dB | +4.6 | -1.7 to +9.4 | -10.5 to +15.6 | 92 |
| harmonics within 30 dB | 6 | 4 to 8 | 2 to 21 | 92 |
| strongest bell Hz | 376 | 269 to 559 | 192 to 3936 | 92 |
| strongest residual resonance Hz | 586 | 396 to 1150 | 234 to 5662 | 87 |
| comb cepstral strength | 5.8 | 4.2 to 8.8 | 3.0 to 16.9 | 92 |
| comb delay ms | 1.24 | 1.04 to 1.34 | 1.01 to 11.11 | 6 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 4.9 | 92 |
| tail AM rate Hz | 4.6 | 4.1 to 5.8 | 4.0 to 14.2 | 91 |
| tail AM depth dB | 0.9 | 0.5 to 1.5 | 0.2 to 3.9 | 91 |
| tail AM depth % | 5 | 3 to 9 | 1 to 22 | 91 |
| tail FM rate Hz | 9.8 | 5.1 to 15.5 | 4.1 to 19.1 | 89 |
| tail FM depth cents | 15 | 8 to 30 | 6 to 90 | 89 |
| side/mid dB | -45.2 | -56.1 to -24.8 | -96.7 to -15.3 | 92 |
| side/mid 60 to 120 Hz dB | -30.7 | -55.0 to -23.6 | -101.4 to -14.3 | 92 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 1976 | 25 to 20000 | 25 to 20000 | 92 |
| tail vs key token cents | -16 | -34 to -1 | -98 to +5 | 32 |

Pitch drop tracked in 64% of the full kicks (56 with a valid fit). Medians of those: tracked from 45 ms at 10.6 st above the tail, fitted start A#3, time constant 54 ms, curvature 1.40, within 1 st of the tail after 118 ms.

Medoids: ref_915b2d7e7c, ref_8a1492b7db, ref_33abb631a8, ref_7cc2a6d9bf, ref_35bed903f3. Outliers: 0.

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
| punch/tail boundary ms | 92 | 30 to 274 | 27 to 448 | 92 |
| useful length ms | 442 | 205 to 788 | 60 to 1525 | 92 |
| gate hold ms | 260 | 108 to 390 | 35 to 584 | 92 |
| gate release ms | 108 | 35 to 408 | 15 to 1000 | 92 |
| pitch tracked from ms | 40 | 30 to 95 | 30 to 161 | 61 |
| first tracked frame above tail st | 29.7 | 11.2 to 34.7 | -1.4 to 46.5 | 52 |
| fitted start Hz (extrapolated to onset) | 729 | 362 to 1336 | 124 to 3162 | 39 |
| pitch end Hz | 41.5 | 36.5 to 52.9 | 30.4 to 260.4 | 39 |
| pitch time constant ms | 80 | 63 to 148 | 44 to 207 | 39 |
| pitch curvature | 1.00 | 1.00 to 1.57 | 0.69 to 3.00 | 39 |
| pitch settle ms (within 1 st) | 264 | 223 to 468 | 110 to 602 | 39 |
| pitch fit error cents | 40 | 23 to 111 | 5 to 334 | 39 |
| punch centroid Hz | 678 | 348 to 1759 | 98 to 4485 | 92 |
| tail centroid Hz | 176 | 69 to 1389 | 29 to 3744 | 92 |
| tail rolloff 85 % Hz | 218 | 91 to 2061 | 44 to 5927 | 92 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.011 | 92 |
| harmonic to inharmonic dB | 8.7 | 5.3 to 13.3 | 1.5 to 25.3 | 45 |
| odd/even harmonics dB | -4.0 | -10.9 to +0.3 | -18.2 to +8.5 | 45 |
| harmonics within 30 dB | 2 | 2 to 5 | 1 to 44 | 45 |
| strongest bell Hz | 619 | 479 to 1184 | 255 to 9063 | 74 |
| strongest residual resonance Hz | 926 | 463 to 2227 | 219 to 9349 | 91 |
| comb cepstral strength | 4.5 | 3.2 to 6.2 | 2.5 to 11.5 | 92 |
| comb delay ms | 4.73 | 1.83 to 9.35 | 1.02 to 22.36 | 11 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 92 |
| tail AM rate Hz | 11.8 | 5.4 to 18.1 | 4.1 to 32.4 | 65 |
| tail AM depth dB | 3.5 | 1.5 to 7.3 | 0.8 to 14.2 | 65 |
| tail AM depth % | 20 | 9 to 40 | 4 to 67 | 65 |
| tail FM rate Hz | 9.1 | 5.0 to 14.6 | 4.0 to 20.4 | 40 |
| tail FM depth cents | 427 | 203 to 695 | 51 to 929 | 40 |
| side/mid dB | -52.0 | -69.8 to -31.2 | -77.8 to -6.5 | 92 |
| side/mid 60 to 120 Hz dB | -39.3 | -76.8 to -32.1 | -118.5 to -19.5 | 92 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 20000 | 164 to 20000 | 25 to 20000 | 92 |
| tail vs key token cents | -82 | -82 to -82 | -82 to -82 | 1 |

Pitch drop tracked in 88% of the full kicks (33 with a valid fit). Medians of those: tracked from 40 ms at 30.6 st above the tail, fitted start A5, time constant 101 ms, curvature 1.00, within 1 st of the tail after 319 ms.

Medoids: ref_37d8d437f6, ref_5ee8b3a9f5, ref_236f6e599a, ref_2f6b9e8467, ref_b266be06f0. Outliers: 0.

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
| punch/tail boundary ms | 214 | 171 to 236 | 99 to 370 | 85 |
| useful length ms | 390 | 390 to 390 | 390 to 464 | 85 |
| gate hold ms | 390 | 385 to 390 | 351 to 411 | 85 |
| gate release ms | 5 | 5 to 6 | 5 to 66 | 85 |
| pitch tracked from ms | 40 | 35 to 55 | 30 to 100 | 85 |
| first tracked frame above tail st | 14.0 | 10.1 to 17.2 | 0.2 to 22.0 | 82 |
| fitted start Hz (extrapolated to onset) | 183 | 139 to 428 | 68 to 3745 | 84 |
| pitch end Hz | 49.0 | 43.4 to 54.5 | 37.0 to 62.5 | 84 |
| pitch time constant ms | 71 | 49 to 89 | 21 to 119 | 84 |
| pitch curvature | 1.72 | 1.00 to 2.43 | 1.00 to 3.00 | 84 |
| pitch settle ms (within 1 st) | 138 | 106 to 179 | 82 to 289 | 84 |
| pitch fit error cents | 15 | 8 to 48 | 4 to 281 | 84 |
| punch centroid Hz | 134 | 111 to 188 | 78 to 373 | 85 |
| tail centroid Hz | 149 | 91 to 212 | 66 to 441 | 85 |
| tail rolloff 85 % Hz | 79 | 70 to 146 | 51 to 634 | 85 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 85 |
| harmonic to inharmonic dB | 15.4 | 12.6 to 18.0 | 6.2 to 21.1 | 82 |
| odd/even harmonics dB | +0.9 | -1.4 to +3.4 | -5.3 to +7.1 | 82 |
| harmonics within 30 dB | 14 | 8 to 20 | 5 to 32 | 82 |
| strongest bell Hz | 448 | 258 to 551 | 176 to 2660 | 82 |
| strongest residual resonance Hz | 721 | 470 to 1260 | 303 to 8223 | 83 |
| comb cepstral strength | 5.6 | 4.4 to 7.4 | 3.7 to 14.1 | 85 |
| comb delay ms | 1.41 | 1.06 to 10.93 | 0.76 to 20.39 | 4 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 4.0 | 85 |
| tail AM rate Hz | 9.2 | 7.7 to 12.9 | 5.7 to 18.3 | 75 |
| tail AM depth dB | 1.2 | 0.5 to 3.2 | 0.1 to 8.6 | 75 |
| tail AM depth % | 7 | 3 to 18 | 1 to 46 | 75 |
| tail FM rate Hz | 13.3 | 8.2 to 17.6 | 6.3 to 23.8 | 74 |
| tail FM depth cents | 84 | 44 to 186 | 20 to 452 | 74 |
| side/mid dB | -21.5 | -27.5 to -17.1 | -34.8 to -13.4 | 85 |
| side/mid 60 to 120 Hz dB | -37.2 | -47.8 to -26.8 | -60.3 to -20.5 | 85 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 179 | 97 to 250 | 25 to 699 | 85 |
| tail vs key token cents | +4 | -3 to +11 | -79 to +59 | 36 |

Pitch drop tracked in 91% of the full kicks (75 with a valid fit). Medians of those: tracked from 40 ms at 14.6 st above the tail, fitted start F#3, time constant 73 ms, curvature 1.79, within 1 st of the tail after 140 ms.

Medoids: ref_9f501dde69, ref_76ddbd7127, ref_450adeaf78, ref_b6dc009968, ref_e81c57ff8f. Outliers: 0.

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
| punch/tail boundary ms | 168 | 101 to 224 | 56 to 360 | 32 |
| useful length ms | 390 | 390 to 390 | 390 to 1352 | 32 |
| gate hold ms | 385 | 375 to 390 | 345 to 408 | 32 |
| gate release ms | 5 | 5 to 15 | 5 to 667 | 32 |
| pitch tracked from ms | 40 | 35 to 52 | 30 to 98 | 32 |
| first tracked frame above tail st | 14.7 | 1.9 to 21.8 | -0.3 to 29.7 | 31 |
| fitted start Hz (extrapolated to onset) | 263 | 130 to 1101 | 28 to 3569 | 30 |
| pitch end Hz | 51.0 | 46.1 to 54.9 | 42.4 to 61.6 | 30 |
| pitch time constant ms | 53 | 27 to 70 | 10 to 107 | 30 |
| pitch curvature | 1.00 | 1.00 to 2.03 | 1.00 to 3.00 | 30 |
| pitch settle ms (within 1 st) | 150 | 68 to 180 | 35 to 256 | 30 |
| pitch fit error cents | 18 | 5 to 192 | 2 to 326 | 30 |
| punch centroid Hz | 250 | 163 to 330 | 86 to 491 | 32 |
| tail centroid Hz | 207 | 105 to 444 | 52 to 770 | 32 |
| tail rolloff 85 % Hz | 84 | 71 to 241 | 69 to 1198 | 32 |
| tail flatness | 0.001 | 0.000 to 0.002 | 0.000 to 0.005 | 32 |
| harmonic to inharmonic dB | 15.3 | 10.5 to 18.6 | 4.4 to 26.5 | 31 |
| odd/even harmonics dB | +1.6 | -1.2 to +3.8 | -6.4 to +9.0 | 31 |
| harmonics within 30 dB | 19 | 9 to 28 | 3 to 55 | 31 |
| strongest bell Hz | 537 | 424 to 902 | 177 to 4591 | 32 |
| strongest residual resonance Hz | 984 | 565 to 1837 | 247 to 6203 | 32 |
| comb cepstral strength | 5.2 | 4.4 to 8.1 | 3.5 to 14.8 | 32 |
| secondary onsets | 1.0 | 0.0 to 2.5 | 0.0 to 4.9 | 32 |
| tail AM rate Hz | 9.4 | 6.6 to 18.6 | 4.8 to 31.8 | 28 |
| tail AM depth dB | 1.0 | 0.5 to 4.0 | 0.2 to 9.8 | 28 |
| tail AM depth % | 6 | 3 to 23 | 1 to 51 | 28 |
| tail FM rate Hz | 14.2 | 6.5 to 19.4 | 4.7 to 23.5 | 28 |
| tail FM depth cents | 52 | 31 to 192 | 10 to 398 | 28 |
| side/mid dB | -20.1 | -25.3 to -16.8 | -30.6 to -11.9 | 32 |
| side/mid 60 to 120 Hz dB | -35.4 | -43.2 to -24.6 | -48.8 to -12.4 | 32 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 167 | 38 to 296 | 25 to 761 | 32 |
| tail vs key token cents | +2 | +0 to +7 | -6 to +10 | 6 |

Pitch drop tracked in 71% of the full kicks (21 with a valid fit). Medians of those: tracked from 35 ms at 19.6 st above the tail, fitted start D4, time constant 65 ms, curvature 1.00, within 1 st of the tail after 162 ms.

Medoids: ref_a763e48749, ref_b417bc5ccf, ref_8486ddaa01, ref_b2ec7973f7, ref_353a28ddcb. Outliers: 0.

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
| punch/tail boundary ms | 270 | 175 to 369 | 39 to 470 | 1161 |
| useful length ms | 455 | 395 to 756 | 385 to 2050 | 1161 |
| gate hold ms | 400 | 390 to 510 | 370 to 1142 | 1161 |
| gate release ms | 35 | 5 to 130 | 5 to 670 | 1161 |
| pitch tracked from ms | 115 | 65 to 145 | 30 to 230 | 1128 |
| first tracked frame above tail st | 1.8 | -0.1 to 8.1 | -6.6 to 43.0 | 984 |
| fitted start Hz (extrapolated to onset) | 224 | 53 to 2411 | 26 to 3526 | 823 |
| pitch end Hz | 49.3 | 44.0 to 55.0 | 39.4 to 140.1 | 823 |
| pitch time constant ms | 78 | 43 to 125 | 23 to 1000 | 823 |
| pitch curvature | 1.00 | 1.00 to 2.36 | 1.00 to 3.00 | 823 |
| pitch settle ms (within 1 st) | 147 | 101 to 208 | 0 to 392 | 823 |
| pitch fit error cents | 43 | 9 to 188 | 4 to 465 | 823 |
| punch centroid Hz | 414 | 243 to 698 | 138 to 1768 | 1160 |
| tail centroid Hz | 143 | 84 to 282 | 45 to 1420 | 1161 |
| tail rolloff 85 % Hz | 100 | 70 to 367 | 49 to 2197 | 1161 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.008 | 1161 |
| harmonic to inharmonic dB | 13.2 | 8.9 to 17.4 | 4.0 to 23.2 | 947 |
| odd/even harmonics dB | +2.5 | -0.8 to +6.3 | -6.7 to +11.5 | 947 |
| harmonics within 30 dB | 10 | 6 to 17 | 3 to 41 | 947 |
| strongest bell Hz | 602 | 414 to 931 | 209 to 2348 | 1150 |
| strongest residual resonance Hz | 732 | 480 to 1242 | 244 to 4888 | 1143 |
| comb cepstral strength | 4.8 | 3.7 to 6.7 | 2.8 to 13.2 | 1155 |
| comb delay ms | 1.65 | 1.30 to 2.96 | 0.98 to 13.31 | 81 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 3.0 | 1161 |
| tail AM rate Hz | 9.7 | 5.8 to 16.6 | 4.0 to 31.9 | 939 |
| tail AM depth dB | 2.3 | 0.8 to 5.7 | 0.2 to 14.0 | 939 |
| tail AM depth % | 13 | 5 to 32 | 1 to 67 | 939 |
| tail FM rate Hz | 12.8 | 7.5 to 17.9 | 4.4 to 26.7 | 812 |
| tail FM depth cents | 86 | 36 to 251 | 11 to 964 | 812 |
| side/mid dB | -16.2 | -20.9 to -12.5 | -36.2 to -5.9 | 1161 |
| side/mid 60 to 120 Hz dB | -25.7 | -35.5 to -17.3 | -50.8 to -5.2 | 1161 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 63 | 25 to 197 | 25 to 8306 | 1161 |
| tail vs key token cents | +3 | -9 to +21 | -60 to +278 | 143 |

Pitch drop tracked in 43% of the full kicks (339 with a valid fit). Medians of those: tracked from 60 ms at 11.7 st above the tail, fitted start G5, time constant 81 ms, curvature 1.66, within 1 st of the tail after 162 ms.

Medoids: ref_fec007c50b, ref_65ef86c74f, ref_236a4badd1, ref_9c4030fdd3, ref_67a8093a0b. Outliers: 0.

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
| punch/tail boundary ms | 295 | 190 to 374 | 16 to 469 | 540 |
| useful length ms | 520 | 400 to 1495 | 85 to 3000 | 540 |
| gate hold ms | 400 | 380 to 657 | 45 to 2938 | 540 |
| gate release ms | 55 | 30 to 318 | 5 to 1270 | 540 |
| pitch tracked from ms | 110 | 45 to 190 | 30 to 295 | 485 |
| first tracked frame above tail st | 3.5 | 0.0 to 13.5 | -7.7 to 45.9 | 400 |
| fitted start Hz (extrapolated to onset) | 640 | 71 to 2541 | 26 to 3790 | 323 |
| pitch end Hz | 47.8 | 42.2 to 54.7 | 35.0 to 88.7 | 323 |
| pitch time constant ms | 78 | 40 to 167 | 21 to 629 | 323 |
| pitch curvature | 1.00 | 1.00 to 2.02 | 1.00 to 3.00 | 323 |
| pitch settle ms (within 1 st) | 207 | 128 to 310 | 55 to 551 | 323 |
| pitch fit error cents | 190 | 49 to 357 | 4 to 605 | 323 |
| punch centroid Hz | 387 | 240 to 621 | 92 to 1230 | 540 |
| tail centroid Hz | 207 | 99 to 451 | 54 to 964 | 539 |
| tail rolloff 85 % Hz | 253 | 99 to 677 | 60 to 1423 | 539 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.004 | 539 |
| harmonic to inharmonic dB | 8.0 | 5.2 to 10.4 | 2.5 to 18.0 | 375 |
| odd/even harmonics dB | -0.3 | -2.9 to +2.2 | -7.6 to +6.9 | 375 |
| harmonics within 30 dB | 13 | 5 to 24 | 2 to 52 | 375 |
| strongest bell Hz | 622 | 449 to 1006 | 293 to 3893 | 511 |
| strongest residual resonance Hz | 785 | 463 to 1652 | 217 to 7812 | 533 |
| comb cepstral strength | 4.1 | 3.4 to 6.2 | 2.7 to 17.4 | 540 |
| comb delay ms | 2.16 | 1.44 to 3.67 | 0.82 to 13.78 | 60 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 7.0 | 540 |
| tail AM rate Hz | 10.7 | 5.4 to 18.1 | 4.0 to 32.6 | 414 |
| tail AM depth dB | 4.3 | 2.0 to 8.3 | 0.7 to 39.9 | 414 |
| tail AM depth % | 24 | 11 to 44 | 4 to 98 | 414 |
| tail FM rate Hz | 11.2 | 7.2 to 15.9 | 4.8 to 28.3 | 326 |
| tail FM depth cents | 253 | 95 to 416 | 24 to 1026 | 326 |
| side/mid dB | -12.2 | -24.0 to -6.7 | -62.0 to -3.1 | 540 |
| side/mid 60 to 120 Hz dB | -22.7 | -36.3 to -14.0 | -62.7 to -3.5 | 540 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 221 | 25 to 20000 | 540 |
| tail vs key token cents | +1 | -96 to +27 | -431 to +352 | 42 |

Pitch drop tracked in 53% of the full kicks (172 with a valid fit). Medians of those: tracked from 45 ms at 14.3 st above the tail, fitted start C#6, time constant 73 ms, curvature 1.00, within 1 st of the tail after 219 ms.

Medoids: ref_91ee55b35a, ref_d7b5cb4ff0, ref_76e73f00e2, ref_6795b0f644, ref_75c542aa0d. Outliers: 0.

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
| punch/tail boundary ms | 301 | 185 to 393 | 57 to 470 | 304 |
| useful length ms | 520 | 400 to 755 | 390 to 1550 | 304 |
| gate hold ms | 400 | 390 to 510 | 354 to 1344 | 304 |
| gate release ms | 60 | 10 to 182 | 5 to 1110 | 304 |
| pitch tracked from ms | 90 | 50 to 135 | 30 to 206 | 297 |
| first tracked frame above tail st | 6.6 | 1.0 to 15.5 | -44.8 to 38.5 | 260 |
| fitted start Hz (extrapolated to onset) | 409 | 129 to 2419 | 37 to 3651 | 191 |
| pitch end Hz | 47.4 | 42.0 to 54.8 | 34.4 to 329.8 | 191 |
| pitch time constant ms | 83 | 44 to 130 | 24 to 472 | 191 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 191 |
| pitch settle ms (within 1 st) | 226 | 153 to 369 | 101 to 1101 | 191 |
| pitch fit error cents | 189 | 54 to 327 | 7 to 1224 | 191 |
| punch centroid Hz | 247 | 159 to 391 | 98 to 1176 | 304 |
| tail centroid Hz | 181 | 89 to 465 | 57 to 1582 | 304 |
| tail rolloff 85 % Hz | 136 | 74 to 695 | 58 to 2257 | 304 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.003 | 304 |
| harmonic to inharmonic dB | 10.7 | 7.2 to 14.0 | 4.0 to 19.0 | 245 |
| odd/even harmonics dB | -0.6 | -3.4 to +1.9 | -11.3 to +7.5 | 245 |
| harmonics within 30 dB | 7 | 4 to 13 | 2 to 32 | 245 |
| strongest bell Hz | 701 | 471 to 998 | 259 to 2998 | 297 |
| strongest residual resonance Hz | 967 | 601 to 1589 | 289 to 5742 | 297 |
| comb cepstral strength | 4.1 | 3.3 to 5.5 | 2.6 to 11.1 | 295 |
| comb delay ms | 1.44 | 1.26 to 3.13 | 0.70 to 9.54 | 24 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 304 |
| tail AM rate Hz | 11.9 | 7.4 to 19.2 | 4.5 to 40.3 | 262 |
| tail AM depth dB | 4.7 | 1.9 to 7.2 | 0.4 to 16.8 | 262 |
| tail AM depth % | 26 | 11 to 39 | 2 to 75 | 262 |
| tail FM rate Hz | 13.5 | 8.2 to 17.2 | 4.7 to 74.9 | 225 |
| tail FM depth cents | 214 | 76 to 398 | 27 to 1095 | 225 |
| side/mid dB | -16.9 | -22.6 to -10.7 | -120.0 to -3.9 | 304 |
| side/mid 60 to 120 Hz dB | -33.2 | -42.0 to -23.0 | -120.0 to -9.9 | 304 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 136 | 25 to 248 | 25 to 20000 | 304 |
| tail vs key token cents | -29 | -87 to +42 | -512 to +369 | 16 |

Pitch drop tracked in 70% of the full kicks (129 with a valid fit). Medians of those: tracked from 60 ms at 13.7 st above the tail, fitted start D5, time constant 83 ms, curvature 1.00, within 1 st of the tail after 235 ms.

Medoids: ref_e6b81ca5dd, ref_364aff6c3c, ref_7fb9c2c5f9, ref_379f08365b, ref_fcb8d7bc24. Outliers: 0.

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
| punch/tail boundary ms | 200 | 157 to 246 | 30 to 380 | 224 |
| useful length ms | 640 | 400 to 715 | 400 to 800 | 224 |
| gate hold ms | 505 | 400 to 575 | 395 to 686 | 224 |
| gate release ms | 60 | 5 to 105 | 5 to 142 | 224 |
| pitch tracked from ms | 110 | 55 to 155 | 30 to 190 | 223 |
| first tracked frame above tail st | 2.0 | 0.1 to 15.1 | -0.5 to 48.4 | 223 |
| fitted start Hz (extrapolated to onset) | 578 | 50 to 2638 | 22 to 3221 | 196 |
| pitch end Hz | 46.3 | 43.5 to 50.9 | 41.0 to 55.0 | 196 |
| pitch time constant ms | 82 | 44 to 118 | 28 to 992 | 196 |
| pitch curvature | 1.00 | 1.00 to 3.00 | 1.00 to 3.00 | 196 |
| pitch settle ms (within 1 st) | 155 | 118 to 189 | 0 to 266 | 196 |
| pitch fit error cents | 14 | 6 to 113 | 1 to 318 | 196 |
| punch centroid Hz | 461 | 269 to 685 | 127 to 1369 | 224 |
| tail centroid Hz | 187 | 129 to 279 | 59 to 432 | 224 |
| tail rolloff 85 % Hz | 73 | 70 to 148 | 56 to 424 | 224 |
| tail flatness | 0.001 | 0.000 to 0.001 | 0.000 to 0.002 | 224 |
| harmonic to inharmonic dB | 15.5 | 12.3 to 19.9 | 9.0 to 29.5 | 223 |
| odd/even harmonics dB | +2.5 | +0.4 to +5.1 | -2.9 to +9.0 | 223 |
| harmonics within 30 dB | 7 | 4 to 16 | 3 to 33 | 223 |
| strongest bell Hz | 438 | 270 to 576 | 187 to 938 | 220 |
| strongest residual resonance Hz | 697 | 422 to 1084 | 228 to 2773 | 205 |
| comb cepstral strength | 4.8 | 4.1 to 6.1 | 3.3 to 11.1 | 224 |
| comb delay ms | 3.24 | 2.64 to 9.29 | 2.43 to 11.31 | 3 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 2.0 | 224 |
| tail AM rate Hz | 6.1 | 4.8 to 9.1 | 4.0 to 14.2 | 214 |
| tail AM depth dB | 0.7 | 0.4 to 2.2 | 0.1 to 6.1 | 214 |
| tail AM depth % | 4 | 2 to 13 | 1 to 34 | 214 |
| tail FM rate Hz | 12.2 | 6.0 to 16.5 | 4.1 to 20.4 | 213 |
| tail FM depth cents | 23 | 10 to 60 | 5 to 215 | 213 |
| side/mid dB | -19.6 | -24.9 to -17.4 | -62.4 to -13.0 | 224 |
| side/mid 60 to 120 Hz dB | -35.3 | -45.4 to -26.9 | -76.6 to -18.0 | 224 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 198 | 85 to 285 | 25 to 6885 | 224 |
| tail vs key token cents | +0 | -1 to +2 | -9 to +10 | 78 |

Pitch drop tracked in 48% of the full kicks (96 with a valid fit). Medians of those: tracked from 58 ms at 29.3 st above the tail, fitted start C6, time constant 90 ms, curvature 2.80, within 1 st of the tail after 176 ms.

Medoids: ref_9c1fd29ff7, ref_fa0796a8be, ref_698fe10827, ref_6810d9fcc1, ref_50addf48cf. Outliers: 5.

#### zaag

123 full kicks (123 weighted). Hypothesis: Saturated saw tail, often no transient; saw or looped own render, hard distortion, 15 to 20 narrow bells hunting harmonics, mono below 200 Hz.

![zaag: tracked pitch curves and average spectrogram](img/analysis/zaag.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -2.3 | -3.2 to -1.6 | -9.1 to -0.1 | 123 |
| true peak dBTP | 2.2 | 1.6 to 3.4 | 0.8 to 4.9 | 123 |
| true peak minus momentary dB | 4.7 | 3.6 to 6.6 | 2.5 to 8.1 | 123 |
| tok length ms | 11.0 | 6.0 to 21.0 | 5.0 to 30.0 | 123 |
| tok contrast dB | 9.6 | 4.7 to 15.1 | 1.7 to 37.8 | 123 |
| punch/tail boundary ms | 179 | 65 to 272 | 19 to 384 | 123 |
| useful length ms | 390 | 390 to 400 | 390 to 750 | 123 |
| gate hold ms | 390 | 390 to 400 | 380 to 649 | 123 |
| gate release ms | 5 | 5 to 5 | 5 to 100 | 123 |
| pitch tracked from ms | 70 | 55 to 80 | 30 to 122 | 122 |
| first tracked frame above tail st | -0.0 | -0.3 to 0.3 | -2.6 to 3.7 | 119 |
| fitted start Hz (extrapolated to onset) | 49 | 37 to 59 | 22 to 3315 | 111 |
| pitch end Hz | 49.0 | 43.7 to 53.5 | 41.1 to 61.6 | 111 |
| pitch time constant ms | 45 | 26 to 92 | 13 to 1000 | 111 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 111 |
| pitch settle ms (within 1 st) | 41 | 0 to 72 | 0 to 153 | 111 |
| pitch fit error cents | 5 | 2 to 16 | 1 to 134 | 111 |
| punch centroid Hz | 320 | 206 to 540 | 142 to 1276 | 123 |
| tail centroid Hz | 299 | 185 to 504 | 130 to 1430 | 123 |
| tail rolloff 85 % Hz | 249 | 84 to 555 | 64 to 2034 | 123 |
| tail flatness | 0.004 | 0.002 to 0.007 | 0.001 to 0.021 | 123 |
| harmonic to inharmonic dB | 16.7 | 12.1 to 20.0 | 6.4 to 25.4 | 114 |
| odd/even harmonics dB | +1.3 | -1.0 to +3.9 | -4.6 to +9.9 | 114 |
| harmonics within 30 dB | 20 | 13 to 34 | 5 to 58 | 114 |
| strongest bell Hz | 547 | 418 to 720 | 190 to 3087 | 123 |
| strongest residual resonance Hz | 823 | 527 to 1295 | 268 to 3870 | 122 |
| comb cepstral strength | 5.4 | 4.6 to 7.0 | 3.1 to 13.6 | 122 |
| comb delay ms | 2.11 | 1.40 to 6.03 | 0.62 to 22.43 | 12 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 3.0 | 123 |
| tail AM rate Hz | 7.5 | 5.2 to 13.2 | 4.0 to 24.2 | 106 |
| tail AM depth dB | 0.6 | 0.3 to 1.6 | 0.1 to 6.5 | 106 |
| tail AM depth % | 3 | 2 to 9 | 1 to 36 | 106 |
| tail FM rate Hz | 14.0 | 7.5 to 18.2 | 4.2 to 22.1 | 104 |
| tail FM depth cents | 58 | 38 to 85 | 19 to 300 | 104 |
| side/mid dB | -19.8 | -28.0 to -13.2 | -32.4 to -8.5 | 123 |
| side/mid 60 to 120 Hz dB | -16.6 | -35.1 to -6.9 | -52.9 to -1.0 | 123 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 32 | 25 to 236 | 25 to 417 | 123 |
| tail vs key token cents | -0 | -3 to +2 | -20 to +30 | 41 |

Pitch drop tracked in 7% of the full kicks (7 with a valid fit). Medians of those: tracked from 55 ms at 6.1 st above the tail, fitted start B5, time constant 63 ms, curvature 2.49, within 1 st of the tail after 121 ms.

Medoids: ref_16cbcf2b34, ref_075fda6ec9, ref_d1d966e0be, ref_6928de2e5f, ref_2c74cb2f51. Outliers: 0.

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
| punch/tail boundary ms | 291 | 49 to 462 | 23 to 499 | 120 |
| useful length ms | 1545 | 130 to 1550 | 90 to 1550 | 120 |
| gate hold ms | 410 | 55 to 1020 | 40 to 1310 | 120 |
| gate release ms | 282 | 72 to 1062 | 40 to 1140 | 120 |
| pitch tracked from ms | 120 | 74 to 160 | 40 to 220 | 93 |
| first tracked frame above tail st | -19.6 | -35.0 to 0.5 | -46.2 to 5.8 | 90 |
| fitted start Hz (extrapolated to onset) | 169 | 120 to 265 | 79 to 3102 | 70 |
| pitch end Hz | 253.3 | 53.5 to 352.0 | 34.1 to 569.0 | 70 |
| pitch time constant ms | 459 | 79 to 530 | 36 to 608 | 70 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 2.80 | 70 |
| pitch settle ms (within 1 st) | 1051 | 152 to 1289 | 56 to 1457 | 70 |
| pitch fit error cents | 793 | 37 to 1216 | 4 to 1964 | 70 |
| punch centroid Hz | 459 | 283 to 2178 | 186 to 4089 | 120 |
| tail centroid Hz | 1372 | 736 to 2008 | 68 to 3211 | 117 |
| tail rolloff 85 % Hz | 2133 | 861 to 3620 | 77 to 8289 | 117 |
| tail flatness | 0.001 | 0.000 to 0.003 | 0.000 to 0.013 | 117 |
| harmonic to inharmonic dB | 14.2 | 8.1 to 19.6 | 0.7 to 27.0 | 74 |
| odd/even harmonics dB | -2.7 | -5.5 to +1.0 | -10.8 to +6.3 | 74 |
| harmonics within 30 dB | 16 | 10 to 23 | 6 to 114 | 74 |
| strongest bell Hz | 694 | 469 to 926 | 347 to 1927 | 119 |
| strongest residual resonance Hz | 744 | 504 to 1257 | 340 to 3111 | 119 |
| comb cepstral strength | 3.7 | 2.9 to 5.2 | 2.3 to 11.4 | 115 |
| comb delay ms | 3.21 | 1.95 to 5.62 | 1.35 to 12.41 | 23 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 120 |
| tail AM rate Hz | 11.5 | 7.8 to 22.4 | 4.3 to 80.0 | 75 |
| tail AM depth dB | 5.0 | 4.0 to 6.8 | 1.5 to 9.7 | 75 |
| tail AM depth % | 28 | 23 to 37 | 8 to 51 | 75 |
| tail FM rate Hz | 27.0 | 9.5 to 75.6 | 5.1 to 111.3 | 66 |
| tail FM depth cents | 117 | 52 to 206 | 21 to 685 | 66 |
| side/mid dB | -3.8 | -6.0 to -1.9 | -23.6 to 0.4 | 120 |
| side/mid 60 to 120 Hz dB | -26.7 | -32.1 to -21.4 | -44.0 to -13.8 | 120 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 94 | 25 to 260 | 120 |

Pitch drop tracked in 12% of the full kicks (11 with a valid fit). Medians of those: tracked from 65 ms at 5.5 st above the tail, fitted start D3, time constant 71 ms, curvature 1.74, within 1 st of the tail after 132 ms.

Medoids: ref_5b21072cfb, ref_ba2a92b347, ref_a65514b7b5, ref_7e295fe835, ref_3805b176b7. Outliers: 0.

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
| punch/tail boundary ms | 67 | 57 to 84 | 23 to 499 | 66 |
| useful length ms | 135 | 110 to 190 | 86 to 1545 | 66 |
| gate hold ms | 85 | 65 to 120 | 39 to 879 | 66 |
| gate release ms | 50 | 40 to 70 | 30 to 702 | 66 |
| pitch tracked from ms | 65 | 45 to 99 | 30 to 152 | 19 |
| first tracked frame above tail st | -18.8 | -48.6 to 7.5 | -50.9 to 42.1 | 16 |
| fitted start Hz (extrapolated to onset) | 159 | 112 to 261 | 97 to 464 | 9 |
| pitch end Hz | 233.3 | 159.7 to 339.2 | 41.4 to 523.0 | 9 |
| pitch time constant ms | 495 | 376 to 522 | 53 to 553 | 9 |
| pitch curvature | 1.00 | 1.00 to 1.20 | 1.00 to 3.00 | 9 |
| pitch settle ms (within 1 st) | 1229 | 925 to 1296 | 80 to 1375 | 9 |
| pitch fit error cents | 2075 | 1400 to 2169 | 11 to 2237 | 9 |
| punch centroid Hz | 3541 | 1743 to 4817 | 356 to 5874 | 66 |
| tail centroid Hz | 1725 | 1090 to 2869 | 31 to 4992 | 66 |
| tail rolloff 85 % Hz | 3448 | 1797 to 7509 | 26 to 11762 | 66 |
| tail flatness | 0.004 | 0.001 to 0.008 | 0.000 to 0.013 | 66 |
| harmonic to inharmonic dB | 12.3 | 8.0 to 14.1 | 0.5 to 15.9 | 13 |
| odd/even harmonics dB | -3.2 | -5.1 to +0.8 | -8.1 to +8.8 | 13 |
| harmonics within 30 dB | 9 | 7 to 11 | 2 to 133 | 13 |
| strongest bell Hz | 1172 | 851 to 1626 | 408 to 2102 | 61 |
| strongest residual resonance Hz | 1559 | 879 to 2004 | 691 to 6773 | 65 |
| comb cepstral strength | 3.9 | 3.3 to 4.9 | 2.1 to 7.9 | 62 |
| comb delay ms | 5.09 | 2.18 to 5.91 | 1.48 to 20.79 | 9 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 66 |
| tail AM rate Hz | 11.7 | 5.7 to 18.1 | 4.0 to 58.3 | 19 |
| tail AM depth dB | 5.6 | 3.5 to 6.2 | 1.3 to 8.6 | 19 |
| tail AM depth % | 31 | 20 to 34 | 7 to 46 | 19 |
| tail FM rate Hz | 16.4 | 5.2 to 102.0 | 4.0 to 118.7 | 13 |
| tail FM depth cents | 105 | 97 to 360 | 74 to 1059 | 13 |
| side/mid dB | -3.7 | -6.4 to -1.2 | -61.4 to 0.8 | 66 |
| side/mid 60 to 120 Hz dB | -32.0 | -36.8 to -27.0 | -63.5 to -11.8 | 66 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 25 | 25 to 4700 | 66 |
| tail vs key token cents | +124 | -7 to +275 | -10 to +298 | 4 |

Pitch drop tracked in 31% of the full kicks (2 with a valid fit). Medians of those: tracked from 68 ms at 7.5 st above the tail, fitted start F4, time constant 59 ms, curvature 2.40, within 1 st of the tail after 104 ms.

Medoids: ref_879f0507a5, ref_a4db25af90, ref_ff68e9fb97, ref_160eed89b6, ref_aa47d607c5. Outliers: 0.

#### klaplong

7 kick estimates from 7 drops of 4 private tracks (151 hits averaged; mix-extracted, half weight). Hypothesis: Loud punchy 1-2 rhythm: retrigger of the punch at a tempo-synced offset (start with 1/16 and 1/8), own level and pitch offset.

![klaplong: tracked pitch curves and average spectrogram](img/analysis/klaplong.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 158 | 127 to 183 | 111 to 201 | 7 |
| gate hold ms | 361 | 262 to 366 | 216 to 366 | 7 |
| pitch tracked from ms | 45 | 40 to 52 | 35 to 80 | 7 |
| first tracked frame above tail st | 7.3 | 4.9 to 9.4 | 4.2 to 13.2 | 7 |
| fitted start Hz (extrapolated to onset) | 1548 | 111 to 2856 | 94 to 3277 | 6 |
| pitch end Hz | 47.9 | 41.3 to 54.7 | 40.9 to 54.8 | 6 |
| pitch time constant ms | 25 | 19 to 65 | 10 to 68 | 6 |
| pitch curvature | 1.00 | 1.00 to 2.47 | 1.00 to 2.88 | 6 |
| pitch settle ms (within 1 st) | 85 | 76 to 104 | 44 to 131 | 6 |
| pitch fit error cents | 92 | 8 to 297 | 4 to 357 | 6 |
| punch centroid Hz | 121 | 95 to 161 | 89 to 504 | 7 |
| tail centroid Hz | 282 | 148 to 656 | 144 to 756 | 7 |
| tail rolloff 85 % Hz | 287 | 111 to 885 | 88 to 1065 | 7 |
| tail flatness | 0.002 | 0.001 to 0.003 | 0.001 to 0.004 | 7 |
| harmonic to inharmonic dB | 6.8 | 6.1 to 11.8 | 2.2 to 13.4 | 7 |
| odd/even harmonics dB | -0.5 | -3.3 to +3.9 | -4.2 to +6.1 | 7 |
| harmonics within 30 dB | 12 | 11 to 19 | 9 to 31 | 7 |
| strongest bell Hz | 874 | 563 to 1584 | 281 to 1856 | 7 |
| strongest residual resonance Hz | 1137 | 936 to 1436 | 879 to 2297 | 7 |
| comb cepstral strength | 5.9 | 4.3 to 7.3 | 3.2 to 8.1 | 7 |
| tail AM rate Hz | 14.7 | 9.8 to 17.8 | 6.6 to 18.6 | 7 |
| tail AM depth dB | 3.0 | 1.0 to 7.6 | 0.1 to 12.0 | 7 |
| tail AM depth % | 17 | 6 to 41 | 1 to 60 | 7 |
| tail FM rate Hz | 14.4 | 10.4 to 14.8 | 6.5 to 15.4 | 7 |
| tail FM depth cents | 96 | 48 to 697 | 22 to 1383 | 7 |

Pitch drop tracked in 100% of the full kicks (6 with a valid fit). Medians of those: tracked from 42 ms at 6.9 st above the tail, fitted start F#6, time constant 25 ms, curvature 1.00, within 1 st of the tail after 85 ms.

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
| harmonic to inharmonic dB | 11.7 | 6.0 to 11.8 | 4.1 to 11.9 | 3 |
| odd/even harmonics dB | -1.7 | -2.2 to -1.5 | -2.3 to -1.4 | 3 |
| harmonics within 30 dB | 12 | 12 to 28 | 12 to 34 | 3 |
| strongest bell Hz | 466 | 466 to 471 | 466 to 472 | 3 |
| strongest residual resonance Hz | 322 | 322 to 1074 | 322 to 1324 | 3 |
| comb cepstral strength | 2.7 | 2.4 to 2.7 | 2.4 to 2.7 | 3 |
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
| punch/tail boundary ms | 206 | 139 to 350 | 30 to 487 | 210 |
| useful length ms | 1355 | 1135 to 1660 | 735 to 2495 | 210 |
| gate hold ms | 1267 | 1005 to 1640 | 655 to 2470 | 210 |
| gate release ms | 30 | 10 to 55 | 5 to 285 | 210 |
| pitch tracked from ms | 75 | 50 to 90 | 30 to 155 | 210 |
| first tracked frame above tail st | 1.1 | -0.0 to 10.2 | -19.0 to 49.8 | 208 |
| fitted start Hz (extrapolated to onset) | 228 | 51 to 2755 | 29 to 3516 | 189 |
| pitch end Hz | 48.2 | 43.3 to 51.8 | 40.9 to 245.7 | 189 |
| pitch time constant ms | 70 | 31 to 111 | 15 to 702 | 189 |
| pitch curvature | 1.00 | 1.00 to 2.31 | 1.00 to 3.00 | 189 |
| pitch settle ms (within 1 st) | 113 | 60 to 155 | 0 to 1079 | 189 |
| pitch fit error cents | 8 | 3 to 60 | 1 to 1961 | 189 |
| punch centroid Hz | 533 | 387 to 722 | 192 to 1149 | 210 |
| tail centroid Hz | 510 | 193 to 861 | 77 to 1316 | 210 |
| tail rolloff 85 % Hz | 743 | 249 to 1219 | 79 to 1888 | 210 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 210 |
| harmonic to inharmonic dB | 14.9 | 9.1 to 19.9 | 5.1 to 28.7 | 203 |
| odd/even harmonics dB | +1.2 | -0.6 to +4.1 | -3.1 to +13.9 | 203 |
| harmonics within 30 dB | 38 | 15 to 66 | 5 to 101 | 203 |
| strongest bell Hz | 577 | 408 to 865 | 195 to 1269 | 210 |
| strongest residual resonance Hz | 562 | 310 to 930 | 202 to 2566 | 207 |
| comb cepstral strength | 6.3 | 4.4 to 9.2 | 3.2 to 16.7 | 202 |
| comb delay ms | 1.24 | 0.96 to 1.54 | 0.81 to 4.27 | 11 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 8.0 | 210 |
| tail AM rate Hz | 4.6 | 4.1 to 7.8 | 4.0 to 40.4 | 203 |
| tail AM depth dB | 1.5 | 0.8 to 2.9 | 0.3 to 6.9 | 203 |
| tail AM depth % | 9 | 5 to 17 | 2 to 38 | 203 |
| tail FM rate Hz | 12.9 | 6.2 to 16.7 | 4.1 to 51.3 | 201 |
| tail FM depth cents | 26 | 10 to 65 | 4 to 202 | 201 |
| side/mid dB | -20.6 | -29.1 to -14.7 | -87.7 to -10.4 | 210 |
| side/mid 60 to 120 Hz dB | -27.7 | -39.2 to -20.1 | -118.6 to -12.7 | 210 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 32 | 25 to 851 | 25 to 20000 | 210 |
| tail vs key token cents | -4 | -19 to +1 | -88 to +158 | 79 |

Pitch drop tracked in 43% of the full kicks (82 with a valid fit). Medians of those: tracked from 55 ms at 12.4 st above the tail, fitted start B5, time constant 71 ms, curvature 2.14, within 1 st of the tail after 134 ms.

Measured BPM (190 to 240, median 200, 210 kicks with a BPM) lies outside the BRIEF 4 range of 165 to 180. The measured range is kept; the brief is unchanged.

Medoids: ref_58900819d0, ref_ce34d8b4ca, ref_5d6cf1b4bb, ref_8c3a4f5100, ref_23df7acc9b. Outliers: 0.

#### hardcore

203 full kicks (203 weighted). Hypothesis: 150 to 200 BPM family: overdriven 909-style kicks, distortion chains.

![hardcore: tracked pitch curves and average spectrogram](img/analysis/hardcore.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 17.0 | 10.0 to 30.0 | 5.0 to 30.0 | 203 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -1.4 to 39.1 | 203 |
| punch/tail boundary ms | 175 | 97 to 290 | 30 to 382 | 203 |
| useful length ms | 390 | 390 to 730 | 321 to 2984 | 203 |
| gate hold ms | 385 | 301 to 390 | 120 to 2876 | 203 |
| gate release ms | 20 | 5 to 199 | 5 to 457 | 203 |
| pitch tracked from ms | 45 | 35 to 90 | 30 to 204 | 196 |
| first tracked frame above tail st | 11.3 | 5.1 to 17.4 | -1.1 to 29.1 | 183 |
| fitted start Hz (extrapolated to onset) | 467 | 181 to 1900 | 48 to 3551 | 172 |
| pitch end Hz | 48.5 | 43.1 to 51.7 | 37.8 to 67.0 | 172 |
| pitch time constant ms | 47 | 33 to 66 | 21 to 175 | 172 |
| pitch curvature | 1.00 | 1.00 to 1.24 | 0.89 to 3.00 | 172 |
| pitch settle ms (within 1 st) | 141 | 111 to 192 | 69 to 346 | 172 |
| pitch fit error cents | 16 | 5 to 179 | 2 to 382 | 172 |
| punch centroid Hz | 217 | 133 to 410 | 84 to 1225 | 203 |
| tail centroid Hz | 112 | 62 to 308 | 46 to 1000 | 203 |
| tail rolloff 85 % Hz | 104 | 70 to 238 | 56 to 1447 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 12.5 | 7.2 to 19.8 | 3.7 to 27.9 | 176 |
| odd/even harmonics dB | +2.2 | -2.0 to +7.8 | -9.1 to +18.0 | 176 |
| harmonics within 30 dB | 8 | 4 to 17 | 1 to 38 | 176 |
| strongest bell Hz | 548 | 387 to 797 | 230 to 7442 | 197 |
| strongest residual resonance Hz | 779 | 444 to 1551 | 221 to 6754 | 197 |
| comb cepstral strength | 5.0 | 3.6 to 7.5 | 2.6 to 28.4 | 202 |
| comb delay ms | 1.96 | 1.37 to 4.99 | 0.82 to 11.63 | 13 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 9.4 | 6.3 to 16.0 | 4.1 to 28.9 | 179 |
| tail AM depth dB | 3.2 | 1.0 to 7.0 | 0.2 to 19.2 | 179 |
| tail AM depth % | 18 | 6 to 38 | 1 to 80 | 179 |
| tail FM rate Hz | 11.7 | 7.2 to 16.7 | 4.9 to 21.1 | 167 |
| tail FM depth cents | 196 | 82 to 471 | 8 to 1144 | 167 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.2 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -25 | -84 to -3 | -313 to +331 | 44 |

Pitch drop tracked in 80% of the full kicks (139 with a valid fit). Medians of those: tracked from 40 ms at 14.4 st above the tail, fitted start C#5, time constant 45 ms, curvature 1.00, within 1 st of the tail after 142 ms.

Medoids: ref_78dcd1b7c7, ref_f4602558a2, ref_379f0618d2, ref_c75497128c, ref_05bf231cfb. Outliers: 0.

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
| punch/tail boundary ms | 178 | 112 to 336 | 23 to 480 | 124 |
| useful length ms | 427 | 375 to 730 | 365 to 3000 | 124 |
| gate hold ms | 375 | 310 to 492 | 0 to 2784 | 124 |
| gate release ms | 98 | 5 to 182 | 0 to 282 | 124 |
| pitch tracked from ms | 40 | 35 to 55 | 30 to 100 | 124 |
| first tracked frame above tail st | 11.4 | 7.4 to 14.2 | 0.7 to 20.5 | 109 |
| fitted start Hz (extrapolated to onset) | 345 | 148 to 1065 | 83 to 3524 | 114 |
| pitch end Hz | 50.8 | 46.9 to 54.8 | 39.5 to 64.2 | 114 |
| pitch time constant ms | 46 | 29 to 66 | 14 to 96 | 114 |
| pitch curvature | 1.00 | 1.00 to 1.41 | 1.00 to 2.37 | 114 |
| pitch settle ms (within 1 st) | 132 | 98 to 168 | 51 to 235 | 114 |
| pitch fit error cents | 8 | 4 to 65 | 2 to 472 | 114 |
| punch centroid Hz | 172 | 124 to 250 | 96 to 486 | 124 |
| tail centroid Hz | 85 | 68 to 114 | 53 to 400 | 124 |
| tail rolloff 85 % Hz | 82 | 70 to 126 | 50 to 587 | 124 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 124 |
| harmonic to inharmonic dB | 16.1 | 10.6 to 22.5 | 5.6 to 27.0 | 107 |
| odd/even harmonics dB | +5.2 | +1.0 to +9.9 | -6.9 to +18.0 | 107 |
| harmonics within 30 dB | 8 | 4 to 12 | 2 to 22 | 107 |
| strongest bell Hz | 498 | 319 to 754 | 198 to 1814 | 115 |
| strongest residual resonance Hz | 700 | 472 to 1500 | 205 to 5930 | 120 |
| comb cepstral strength | 6.4 | 4.4 to 12.1 | 3.0 to 91.9 | 124 |
| comb delay ms | 2.18 | 1.24 to 5.97 | 0.93 to 10.82 | 17 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 7.0 | 124 |
| tail AM rate Hz | 7.5 | 5.6 to 14.2 | 5.0 to 24.4 | 109 |
| tail AM depth dB | 1.5 | 0.6 to 7.7 | 0.1 to 39.9 | 109 |
| tail AM depth % | 8 | 4 to 42 | 1 to 98 | 109 |
| tail FM rate Hz | 11.9 | 6.6 to 17.7 | 4.3 to 21.2 | 99 |
| tail FM depth cents | 69 | 26 to 356 | 11 to 778 | 99 |
| side/mid dB | -38.6 | -56.6 to -29.4 | -120.0 to -13.7 | 124 |
| side/mid 60 to 120 Hz dB | -45.4 | -69.7 to -33.2 | -120.0 to -20.0 | 124 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 3272 | 117 to 20000 | 25 to 20000 | 124 |
| tail vs key token cents | -12 | -50 to +6 | -203 to +72 | 41 |

Pitch drop tracked in 89% of the full kicks (90 with a valid fit). Medians of those: tracked from 40 ms at 12.4 st above the tail, fitted start F4, time constant 47 ms, curvature 1.00, within 1 st of the tail after 135 ms.

Medoids: ref_ecb24d1df4, ref_1e2b0bdc5f, ref_5fde29744f, ref_0819d45f0c, ref_37ac00c73f. Outliers: 4.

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
| punch/tail boundary ms | 163 | 120 to 189 | 30 to 426 | 108 |
| useful length ms | 438 | 340 to 718 | 258 to 3000 | 108 |
| gate hold ms | 410 | 328 to 618 | 243 to 1218 | 108 |
| gate release ms | 15 | 10 to 38 | 5 to 2130 | 108 |
| pitch tracked from ms | 55 | 35 to 90 | 30 to 177 | 103 |
| first tracked frame above tail st | 8.7 | 2.1 to 20.2 | -0.3 to 47.3 | 103 |
| fitted start Hz (extrapolated to onset) | 359 | 129 to 1590 | 43 to 3657 | 95 |
| pitch end Hz | 46.3 | 43.0 to 54.3 | 32.4 to 65.4 | 95 |
| pitch time constant ms | 65 | 49 to 87 | 24 to 472 | 95 |
| pitch curvature | 1.77 | 1.00 to 3.00 | 1.00 to 3.00 | 95 |
| pitch settle ms (within 1 st) | 129 | 91 to 155 | 0 to 251 | 95 |
| pitch fit error cents | 10 | 4 to 131 | 2 to 296 | 95 |
| punch centroid Hz | 307 | 234 to 418 | 172 to 1502 | 108 |
| tail centroid Hz | 345 | 230 to 503 | 80 to 1480 | 108 |
| tail rolloff 85 % Hz | 382 | 236 to 629 | 89 to 2222 | 108 |
| tail flatness | 0.001 | 0.000 to 0.005 | 0.000 to 0.009 | 108 |
| harmonic to inharmonic dB | 14.9 | 10.0 to 18.5 | 1.8 to 23.7 | 103 |
| odd/even harmonics dB | +0.5 | -1.6 to +2.4 | -6.0 to +13.5 | 103 |
| harmonics within 30 dB | 40 | 24 to 55 | 6 to 80 | 103 |
| strongest bell Hz | 479 | 334 to 762 | 190 to 1747 | 104 |
| strongest residual resonance Hz | 650 | 440 to 1072 | 216 to 4934 | 106 |
| comb cepstral strength | 5.7 | 4.1 to 8.4 | 3.2 to 17.9 | 108 |
| comb delay ms | 2.25 | 1.77 to 3.55 | 1.15 to 5.63 | 11 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 4.0 | 108 |
| tail AM rate Hz | 6.8 | 4.7 to 9.4 | 4.0 to 18.0 | 98 |
| tail AM depth dB | 0.8 | 0.5 to 2.0 | 0.3 to 6.7 | 98 |
| tail AM depth % | 5 | 3 to 12 | 1 to 37 | 98 |
| tail FM rate Hz | 16.3 | 9.9 to 19.0 | 4.8 to 26.2 | 92 |
| tail FM depth cents | 30 | 14 to 88 | 7 to 250 | 92 |
| side/mid dB | -23.5 | -33.2 to -18.5 | -120.0 to -6.9 | 108 |
| side/mid 60 to 120 Hz dB | -34.2 | -51.0 to -20.8 | -120.0 to -7.5 | 108 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 238 | 32 to 2749 | 25 to 20000 | 108 |
| tail vs key token cents | -2 | -2 to -1 | -2 to -1 | 2 |

Pitch drop tracked in 70% of the full kicks (69 with a valid fit). Medians of those: tracked from 40 ms at 16.3 st above the tail, fitted start F#4, time constant 62 ms, curvature 2.17, within 1 st of the tail after 129 ms.

Medoids: ref_7bc57b03c8, ref_fab80b2e55, ref_68665aaca2, ref_09ebbdfe4b, ref_af8f197bb1. Outliers: 0.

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
| punch/tail boundary ms | 242 | 115 to 332 | 50 to 355 | 55 |
| useful length ms | 365 | 365 to 625 | 365 to 3000 | 55 |
| gate hold ms | 365 | 365 to 390 | 274 to 3000 | 55 |
| gate release ms | 5 | 5 to 99 | 5 to 205 | 55 |
| pitch tracked from ms | 75 | 50 to 105 | 31 to 139 | 55 |
| first tracked frame above tail st | 4.0 | 0.9 to 7.5 | -0.3 to 17.5 | 54 |
| fitted start Hz (extrapolated to onset) | 593 | 96 to 1974 | 48 to 3510 | 49 |
| pitch end Hz | 52.0 | 48.9 to 57.1 | 43.7 to 63.0 | 49 |
| pitch time constant ms | 41 | 28 to 70 | 17 to 1000 | 49 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 49 |
| pitch settle ms (within 1 st) | 104 | 79 to 141 | 0 to 248 | 49 |
| pitch fit error cents | 9 | 5 to 24 | 2 to 330 | 49 |
| punch centroid Hz | 264 | 192 to 341 | 91 to 663 | 55 |
| tail centroid Hz | 159 | 119 to 228 | 64 to 387 | 55 |
| tail rolloff 85 % Hz | 190 | 105 to 380 | 70 to 715 | 55 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 55 |
| harmonic to inharmonic dB | 16.2 | 12.0 to 21.5 | 6.3 to 25.0 | 53 |
| odd/even harmonics dB | +1.7 | -0.3 to +5.8 | -8.1 to +21.8 | 53 |
| harmonics within 30 dB | 17 | 6 to 24 | 3 to 49 | 53 |
| strongest bell Hz | 504 | 328 to 621 | 188 to 2346 | 54 |
| strongest residual resonance Hz | 832 | 548 to 1573 | 248 to 7268 | 53 |
| comb cepstral strength | 7.4 | 5.4 to 9.9 | 3.6 to 18.0 | 55 |
| comb delay ms | 3.08 | 1.48 to 9.17 | 1.10 to 9.60 | 8 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 9.0 | 55 |
| tail AM rate Hz | 6.5 | 5.5 to 8.5 | 4.3 to 22.2 | 47 |
| tail AM depth dB | 1.2 | 0.2 to 7.7 | 0.0 to 39.9 | 47 |
| tail AM depth % | 7 | 1 to 42 | 0 to 98 | 47 |
| tail FM rate Hz | 8.3 | 5.5 to 16.3 | 4.5 to 21.6 | 47 |
| tail FM depth cents | 89 | 30 to 321 | 14 to 1257 | 47 |
| side/mid dB | -72.5 | -92.4 to -26.6 | -115.6 to -18.8 | 55 |
| side/mid 60 to 120 Hz dB | -69.3 | -92.5 to -38.0 | -119.0 to -21.7 | 55 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 20000 | 475 to 20000 | 25 to 20000 | 55 |
| tail vs key token cents | -0 | -16 to +1 | -251 to +6 | 14 |

Pitch drop tracked in 61% of the full kicks (30 with a valid fit). Medians of those: tracked from 55 ms at 6.6 st above the tail, fitted start F5, time constant 34 ms, curvature 1.00, within 1 st of the tail after 110 ms.

Medoids: ref_ffd59874f3, ref_f74287e9c7, ref_af197747b9, ref_84a692a5ee, ref_6d81adbbdf. Outliers: 0.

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
| tok contrast dB | 14.4 | 7.2 to 24.8 | -1.4 to 39.1 | 203 |
| punch/tail boundary ms | 175 | 97 to 290 | 30 to 382 | 203 |
| useful length ms | 390 | 390 to 730 | 321 to 2984 | 203 |
| gate hold ms | 385 | 301 to 390 | 120 to 2876 | 203 |
| gate release ms | 20 | 5 to 199 | 5 to 457 | 203 |
| pitch tracked from ms | 45 | 35 to 90 | 30 to 204 | 196 |
| first tracked frame above tail st | 11.3 | 5.1 to 17.4 | -1.1 to 29.1 | 183 |
| fitted start Hz (extrapolated to onset) | 467 | 181 to 1900 | 48 to 3551 | 172 |
| pitch end Hz | 48.5 | 43.1 to 51.7 | 37.8 to 67.0 | 172 |
| pitch time constant ms | 47 | 33 to 66 | 21 to 175 | 172 |
| pitch curvature | 1.00 | 1.00 to 1.24 | 0.89 to 3.00 | 172 |
| pitch settle ms (within 1 st) | 141 | 111 to 192 | 69 to 346 | 172 |
| pitch fit error cents | 16 | 5 to 179 | 2 to 382 | 172 |
| punch centroid Hz | 217 | 133 to 410 | 84 to 1225 | 203 |
| tail centroid Hz | 207 | 99 to 451 | 54 to 964 | 539 |
| tail rolloff 85 % Hz | 253 | 99 to 677 | 60 to 1423 | 539 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.004 | 539 |
| harmonic to inharmonic dB | 8.0 | 5.2 to 10.4 | 2.5 to 18.0 | 375 |
| odd/even harmonics dB | -0.3 | -2.9 to +2.2 | -7.6 to +6.9 | 375 |
| harmonics within 30 dB | 13 | 5 to 24 | 2 to 52 | 375 |
| strongest bell Hz | 622 | 449 to 1006 | 293 to 3893 | 511 |
| strongest residual resonance Hz | 785 | 463 to 1652 | 217 to 7812 | 533 |
| comb cepstral strength | 4.1 | 3.4 to 6.2 | 2.7 to 17.4 | 540 |
| comb delay ms | 2.16 | 1.44 to 3.67 | 0.82 to 13.78 | 60 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 10.7 | 5.4 to 18.1 | 4.0 to 32.6 | 414 |
| tail AM depth dB | 4.3 | 2.0 to 8.3 | 0.7 to 39.9 | 414 |
| tail AM depth % | 24 | 11 to 44 | 4 to 98 | 414 |
| tail FM rate Hz | 11.2 | 7.2 to 15.9 | 4.8 to 28.3 | 326 |
| tail FM depth cents | 253 | 95 to 416 | 24 to 1026 | 326 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.2 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -25 | -84 to -3 | -313 to +331 | 44 |

#### speedcore

Derived from hardcore (203 library kicks) by tempo rescaling: time features and curve time axes x0.517, lengths clamped to one beat (200 ms). Not measured. Hypothesis: About 300 BPM: near-square overdrive, rolls become buzz.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 17.0 | 10.0 to 30.0 | 5.0 to 30.0 | 203 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -1.4 to 39.1 | 203 |
| punch/tail boundary ms | 90 | 50 to 150 | 16 to 198 | 203 |
| useful length ms | 200 | 200 to 200 | 166 to 200 | 203 |
| gate hold ms | 199 | 156 to 200 | 62 to 200 | 203 |
| gate release ms | 10 | 3 to 103 | 3 to 236 | 203 |
| pitch tracked from ms | 45 | 35 to 90 | 30 to 204 | 196 |
| first tracked frame above tail st | 11.3 | 5.1 to 17.4 | -1.1 to 29.1 | 183 |
| fitted start Hz (extrapolated to onset) | 467 | 181 to 1900 | 48 to 3551 | 172 |
| pitch end Hz | 48.5 | 43.1 to 51.7 | 37.8 to 67.0 | 172 |
| pitch time constant ms | 24 | 17 to 34 | 11 to 91 | 172 |
| pitch curvature | 1.00 | 1.00 to 1.24 | 0.89 to 3.00 | 172 |
| pitch settle ms (within 1 st) | 73 | 58 to 99 | 36 to 179 | 172 |
| pitch fit error cents | 16 | 5 to 179 | 2 to 382 | 172 |
| punch centroid Hz | 217 | 133 to 410 | 84 to 1225 | 203 |
| tail centroid Hz | 112 | 62 to 308 | 46 to 1000 | 203 |
| tail rolloff 85 % Hz | 104 | 70 to 238 | 56 to 1447 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 12.5 | 7.2 to 19.8 | 3.7 to 27.9 | 176 |
| odd/even harmonics dB | +2.2 | -2.0 to +7.8 | -9.1 to +18.0 | 176 |
| harmonics within 30 dB | 8 | 4 to 17 | 1 to 38 | 176 |
| strongest bell Hz | 548 | 387 to 797 | 230 to 7442 | 197 |
| strongest residual resonance Hz | 779 | 444 to 1551 | 221 to 6754 | 197 |
| comb cepstral strength | 5.0 | 3.6 to 7.5 | 2.6 to 28.4 | 202 |
| comb delay ms | 1.96 | 1.37 to 4.99 | 0.82 to 11.63 | 13 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 9.4 | 6.3 to 16.0 | 4.1 to 28.9 | 179 |
| tail AM depth dB | 3.2 | 1.0 to 7.0 | 0.2 to 19.2 | 179 |
| tail AM depth % | 18 | 6 to 38 | 1 to 80 | 179 |
| tail FM rate Hz | 11.7 | 7.2 to 16.7 | 4.9 to 21.1 | 167 |
| tail FM depth cents | 196 | 82 to 471 | 8 to 1144 | 167 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.2 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -25 | -84 to -3 | -313 to +331 | 44 |

#### terrorcore

Derived from hardcore (203 library kicks) by tempo rescaling: time features and curve time axes x0.633, lengths clamped to one beat (245 ms). Not measured. Hypothesis: Above 230 BPM: near-square overdrive, often bitcrushed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 17.0 | 10.0 to 30.0 | 5.0 to 30.0 | 203 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -1.4 to 39.1 | 203 |
| punch/tail boundary ms | 111 | 61 to 184 | 19 to 242 | 203 |
| useful length ms | 245 | 245 to 245 | 203 to 245 | 203 |
| gate hold ms | 244 | 191 to 245 | 76 to 245 | 203 |
| gate release ms | 13 | 3 to 126 | 3 to 289 | 203 |
| pitch tracked from ms | 45 | 35 to 90 | 30 to 204 | 196 |
| first tracked frame above tail st | 11.3 | 5.1 to 17.4 | -1.1 to 29.1 | 183 |
| fitted start Hz (extrapolated to onset) | 467 | 181 to 1900 | 48 to 3551 | 172 |
| pitch end Hz | 48.5 | 43.1 to 51.7 | 37.8 to 67.0 | 172 |
| pitch time constant ms | 29 | 21 to 42 | 13 to 111 | 172 |
| pitch curvature | 1.00 | 1.00 to 1.24 | 0.89 to 3.00 | 172 |
| pitch settle ms (within 1 st) | 89 | 70 to 122 | 44 to 219 | 172 |
| pitch fit error cents | 16 | 5 to 179 | 2 to 382 | 172 |
| punch centroid Hz | 217 | 133 to 410 | 84 to 1225 | 203 |
| tail centroid Hz | 112 | 62 to 308 | 46 to 1000 | 203 |
| tail rolloff 85 % Hz | 104 | 70 to 238 | 56 to 1447 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 12.5 | 7.2 to 19.8 | 3.7 to 27.9 | 176 |
| odd/even harmonics dB | +2.2 | -2.0 to +7.8 | -9.1 to +18.0 | 176 |
| harmonics within 30 dB | 8 | 4 to 17 | 1 to 38 | 176 |
| strongest bell Hz | 548 | 387 to 797 | 230 to 7442 | 197 |
| strongest residual resonance Hz | 779 | 444 to 1551 | 221 to 6754 | 197 |
| comb cepstral strength | 5.0 | 3.6 to 7.5 | 2.6 to 28.4 | 202 |
| comb delay ms | 1.96 | 1.37 to 4.99 | 0.82 to 11.63 | 13 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 9.4 | 6.3 to 16.0 | 4.1 to 28.9 | 179 |
| tail AM depth dB | 3.2 | 1.0 to 7.0 | 0.2 to 19.2 | 179 |
| tail AM depth % | 18 | 6 to 38 | 1 to 80 | 179 |
| tail FM rate Hz | 11.7 | 7.2 to 16.7 | 4.9 to 21.1 | 167 |
| tail FM depth cents | 196 | 82 to 471 | 8 to 1144 | 167 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.2 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -25 | -84 to -3 | -313 to +331 | 44 |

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
| punch/tail boundary ms | 137 | 38 to 300 | 14 to 467 | 591 |
| useful length ms | 600 | 335 to 1200 | 110 to 2979 | 591 |
| gate hold ms | 413 | 252 to 725 | 40 to 2784 | 591 |
| gate release ms | 65 | 5 to 130 | 5 to 510 | 591 |
| pitch tracked from ms | 50 | 35 to 85 | 30 to 155 | 511 |
| first tracked frame above tail st | 3.5 | -0.0 to 14.3 | -33.3 to 42.9 | 480 |
| fitted start Hz (extrapolated to onset) | 298 | 72 to 1710 | 32 to 6435 | 379 |
| pitch end Hz | 49.1 | 43.6 to 62.0 | 36.0 to 487.2 | 379 |
| pitch time constant ms | 57 | 30 to 136 | 14 to 998 | 379 |
| pitch curvature | 1.00 | 1.00 to 1.17 | 1.00 to 3.00 | 379 |
| pitch settle ms (within 1 st) | 122 | 72 to 196 | 0 to 805 | 379 |
| pitch fit error cents | 30 | 6 to 215 | 2 to 1685 | 379 |
| punch centroid Hz | 460 | 194 to 1039 | 99 to 1944 | 591 |
| tail centroid Hz | 453 | 143 to 1038 | 50 to 1783 | 586 |
| tail rolloff 85 % Hz | 468 | 131 to 1350 | 64 to 2976 | 586 |
| tail flatness | 0.001 | 0.000 to 0.003 | 0.000 to 0.008 | 586 |
| harmonic to inharmonic dB | 12.4 | 8.3 to 16.6 | 3.6 to 24.1 | 450 |
| odd/even harmonics dB | -0.2 | -2.9 to +3.2 | -9.3 to +9.8 | 450 |
| harmonics within 30 dB | 14 | 6 to 28 | 2 to 79 | 450 |
| strongest bell Hz | 582 | 443 to 874 | 249 to 3039 | 555 |
| strongest residual resonance Hz | 715 | 480 to 1269 | 246 to 6088 | 585 |
| comb cepstral strength | 5.0 | 3.6 to 7.4 | 2.5 to 17.4 | 579 |
| comb delay ms | 2.02 | 1.35 to 9.54 | 1.02 to 22.91 | 67 |
| secondary onsets | 0.0 | 0.0 to 2.0 | 0.0 to 5.0 | 591 |
| tail AM rate Hz | 7.2 | 5.4 to 13.7 | 4.0 to 39.3 | 492 |
| tail AM depth dB | 4.3 | 1.6 to 9.2 | 0.5 to 39.9 | 492 |
| tail AM depth % | 24 | 9 to 48 | 3 to 98 | 492 |
| tail FM rate Hz | 9.1 | 6.0 to 16.0 | 4.0 to 91.2 | 420 |
| tail FM depth cents | 142 | 63 to 378 | 16 to 1083 | 420 |
| side/mid dB | -19.1 | -54.9 to -6.2 | -120.0 to 0.2 | 591 |
| side/mid 60 to 120 Hz dB | -25.5 | -56.7 to -9.3 | -120.0 to -2.6 | 591 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 43 | 25 to 20000 | 25 to 20000 | 591 |
| tail vs key token cents | +3 | -8 to +40 | -511 to +394 | 100 |

Pitch drop tracked in 51% of the full kicks (203 with a valid fit). Medians of those: tracked from 35 ms at 13.4 st above the tail, fitted start D5, time constant 50 ms, curvature 1.00, within 1 st of the tail after 139 ms.

Medoids: ref_4eac3c6429, ref_daebbbc50a, ref_833440bba8, ref_c843d16d78, ref_51a63d0d80. Outliers: 0.

#### uptempo_zaag

87 full kicks (87 weighted). Hypothesis: Saw-like, little sub, very fast attack; bounce chain with a shorter, lower LFO.

![uptempo_zaag: tracked pitch curves and average spectrogram](img/analysis/uptempo_zaag.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -1.0 | -3.8 to 1.0 | -7.4 to 1.8 | 87 |
| true peak dBTP | 1.6 | 0.7 to 2.3 | 0.0 to 3.2 | 87 |
| true peak minus momentary dB | 2.6 | 1.3 to 4.5 | 0.3 to 8.2 | 87 |
| tok length ms | 19.0 | 6.0 to 30.0 | 2.0 to 30.0 | 87 |
| tok contrast dB | 3.8 | 2.1 to 8.3 | -0.1 to 45.3 | 87 |
| punch/tail boundary ms | 214 | 84 to 314 | 24 to 452 | 87 |
| useful length ms | 660 | 600 to 1018 | 405 to 1275 | 87 |
| gate hold ms | 595 | 395 to 792 | 340 to 1200 | 87 |
| gate release ms | 85 | 5 to 175 | 5 to 271 | 87 |
| pitch tracked from ms | 58 | 35 to 85 | 30 to 246 | 86 |
| first tracked frame above tail st | 0.3 | -0.2 to 8.4 | -30.9 to 47.7 | 81 |
| fitted start Hz (extrapolated to onset) | 77 | 44 to 4071 | 26 to 7665 | 62 |
| pitch end Hz | 52.5 | 44.3 to 89.2 | 37.8 to 206.2 | 62 |
| pitch time constant ms | 68 | 41 to 320 | 23 to 1000 | 62 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 62 |
| pitch settle ms (within 1 st) | 129 | 52 to 245 | 0 to 760 | 62 |
| pitch fit error cents | 118 | 15 to 1382 | 4 to 2083 | 62 |
| punch centroid Hz | 475 | 268 to 734 | 95 to 1594 | 87 |
| tail centroid Hz | 502 | 180 to 843 | 70 to 1621 | 87 |
| tail rolloff 85 % Hz | 589 | 181 to 1240 | 69 to 2367 | 87 |
| tail flatness | 0.001 | 0.000 to 0.002 | 0.000 to 0.005 | 87 |
| harmonic to inharmonic dB | 12.8 | 9.5 to 19.2 | 5.4 to 34.1 | 81 |
| odd/even harmonics dB | +1.1 | -2.3 to +6.6 | -7.7 to +27.5 | 81 |
| harmonics within 30 dB | 12 | 6 to 26 | 2 to 87 | 81 |
| strongest bell Hz | 649 | 474 to 801 | 349 to 1406 | 87 |
| strongest residual resonance Hz | 668 | 457 to 1025 | 332 to 2653 | 87 |
| comb cepstral strength | 6.0 | 3.6 to 10.2 | 2.6 to 19.6 | 86 |
| comb delay ms | 1.77 | 1.34 to 4.37 | 1.04 to 15.38 | 17 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 5.2 | 87 |
| tail AM rate Hz | 7.0 | 5.3 to 13.2 | 4.0 to 84.5 | 86 |
| tail AM depth dB | 4.7 | 2.0 to 9.8 | 0.7 to 18.6 | 86 |
| tail AM depth % | 26 | 12 to 51 | 4 to 79 | 86 |
| tail FM rate Hz | 10.1 | 6.7 to 17.2 | 4.6 to 85.9 | 78 |
| tail FM depth cents | 130 | 52 to 322 | 13 to 1241 | 78 |
| side/mid dB | -20.3 | -27.8 to -7.0 | -80.1 to -1.9 | 87 |
| side/mid 60 to 120 Hz dB | -25.6 | -46.8 to -7.0 | -87.5 to 0.3 | 87 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 55 | 25 to 1752 | 25 to 20000 | 87 |
| tail vs key token cents | -0 | -45 to +27 | -457 to +574 | 30 |

Pitch drop tracked in 28% of the full kicks (18 with a valid fit). Medians of those: tracked from 35 ms at 42.8 st above the tail, fitted start G6, time constant 67 ms, curvature 1.00, within 1 st of the tail after 207 ms.

Medoids: ref_217105ff64, ref_ad04950504, ref_3c5c466de8, ref_abc3696c09, ref_ba6432509d. Outliers: 0.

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
| punch/tail boundary ms | 294 | 165 to 380 | 58 to 475 | 75 |
| useful length ms | 1055 | 805 to 1276 | 560 to 1772 | 75 |
| gate hold ms | 980 | 666 to 1205 | 538 to 1718 | 75 |
| gate release ms | 30 | 5 to 104 | 5 to 246 | 75 |
| pitch tracked from ms | 85 | 70 to 120 | 30 to 285 | 74 |
| first tracked frame above tail st | 0.3 | -0.8 to 4.4 | -7.2 to 53.0 | 68 |
| fitted start Hz (extrapolated to onset) | 91 | 46 to 1729 | 31 to 3239 | 62 |
| pitch end Hz | 48.5 | 46.1 to 53.8 | 41.9 to 147.6 | 62 |
| pitch time constant ms | 89 | 39 to 211 | 24 to 1000 | 62 |
| pitch curvature | 1.00 | 1.00 to 1.25 | 1.00 to 3.00 | 62 |
| pitch settle ms (within 1 st) | 123 | 82 to 248 | 0 to 838 | 62 |
| pitch fit error cents | 26 | 4 to 136 | 1 to 2278 | 62 |
| punch centroid Hz | 936 | 702 to 1172 | 506 to 2020 | 75 |
| tail centroid Hz | 827 | 330 to 1486 | 168 to 2292 | 75 |
| tail rolloff 85 % Hz | 1204 | 467 to 2033 | 140 to 3908 | 75 |
| tail flatness | 0.001 | 0.000 to 0.003 | 0.000 to 0.007 | 75 |
| harmonic to inharmonic dB | 14.5 | 8.4 to 19.3 | 2.9 to 32.2 | 68 |
| odd/even harmonics dB | +2.0 | +0.1 to +7.4 | -5.1 to +11.7 | 68 |
| harmonics within 30 dB | 26 | 13 to 56 | 6 to 126 | 68 |
| strongest bell Hz | 1185 | 811 to 1643 | 278 to 2774 | 75 |
| strongest residual resonance Hz | 1207 | 845 to 2077 | 463 to 3697 | 75 |
| comb cepstral strength | 6.9 | 5.2 to 10.5 | 3.6 to 24.9 | 73 |
| comb delay ms | 1.01 | 0.91 to 1.08 | 0.71 to 18.49 | 14 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 5.8 | 75 |
| tail AM rate Hz | 5.0 | 4.0 to 10.1 | 4.0 to 37.1 | 74 |
| tail AM depth dB | 2.6 | 0.8 to 8.2 | 0.3 to 36.2 | 74 |
| tail AM depth % | 15 | 5 to 44 | 2 to 95 | 74 |
| tail FM rate Hz | 12.9 | 6.9 to 18.6 | 4.2 to 47.7 | 67 |
| tail FM depth cents | 52 | 17 to 140 | 3 to 541 | 67 |
| side/mid dB | -14.2 | -24.8 to -7.3 | -88.5 to -2.4 | 75 |
| side/mid 60 to 120 Hz dB | -21.8 | -31.3 to -10.1 | -114.2 to -2.3 | 75 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 65 | 25 to 218 | 25 to 20000 | 75 |
| tail vs key token cents | +17 | -20 to +203 | -71 to +518 | 22 |

Pitch drop tracked in 32% of the full kicks (20 with a valid fit). Medians of those: tracked from 60 ms at 6.6 st above the tail, fitted start E6, time constant 73 ms, curvature 1.40, within 1 st of the tail after 162 ms.

Medoids: ref_b10fde8e85, ref_c6c0281599, ref_e455b59652, ref_e901be912d, ref_ee6806dba6. Outliers: 0.

#### uptempo_bounce

64 full kicks (64 weighted). Hypothesis: Tail bounces on the offbeat: two detuned oscs two octaves down, square distortion, LFO on an EQ gain so the mids take over as the bass drops.

![uptempo_bounce: tracked pitch curves and average spectrogram](img/analysis/uptempo_bounce.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | 1.7 | 1.3 to 2.3 | -1.1 to 2.9 | 64 |
| true peak dBTP | 2.5 | 2.1 to 2.6 | 1.0 to 3.0 | 64 |
| true peak minus momentary dB | 0.6 | 0.1 to 1.2 | -0.4 to 2.7 | 64 |
| tok length ms | 30.0 | 4.0 to 30.0 | 3.0 to 30.0 | 64 |
| tok contrast dB | 3.8 | 2.2 to 5.9 | 0.3 to 8.9 | 64 |
| punch/tail boundary ms | 196 | 115 to 334 | 4 to 467 | 64 |
| useful length ms | 920 | 600 to 1200 | 550 to 1200 | 64 |
| gate hold ms | 720 | 600 to 1200 | 448 to 1200 | 64 |
| gate release ms | 5 | 5 to 130 | 5 to 212 | 64 |
| pitch tracked from ms | 100 | 60 to 145 | 30 to 436 | 64 |
| first tracked frame above tail st | -0.1 | -1.2 to 0.3 | -47.5 to 39.9 | 55 |
| fitted start Hz (extrapolated to onset) | 73 | 42 to 802 | 25 to 5832 | 31 |
| pitch end Hz | 77.6 | 52.6 to 185.3 | 46.7 to 827.6 | 31 |
| pitch time constant ms | 89 | 43 to 639 | 21 to 1000 | 31 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 2.90 | 31 |
| pitch settle ms (within 1 st) | 106 | 0 to 254 | 0 to 982 | 31 |
| pitch fit error cents | 39 | 14 to 352 | 3 to 2147 | 31 |
| punch centroid Hz | 760 | 432 to 912 | 266 to 1333 | 64 |
| tail centroid Hz | 881 | 734 to 1113 | 316 to 1401 | 64 |
| tail rolloff 85 % Hz | 1120 | 741 to 1479 | 336 to 1942 | 64 |
| tail flatness | 0.002 | 0.002 to 0.002 | 0.001 to 0.003 | 64 |
| harmonic to inharmonic dB | 14.9 | 10.7 to 19.6 | 3.3 to 25.6 | 54 |
| odd/even harmonics dB | -0.5 | -2.4 to +2.4 | -6.5 to +9.1 | 54 |
| harmonics within 30 dB | 32 | 11 to 44 | 5 to 68 | 54 |
| strongest bell Hz | 592 | 482 to 770 | 364 to 1022 | 64 |
| strongest residual resonance Hz | 618 | 545 to 832 | 386 to 1451 | 64 |
| comb cepstral strength | 3.9 | 3.1 to 5.8 | 1.5 to 15.9 | 62 |
| comb delay ms | 10.20 | 10.20 to 17.86 | 10.20 to 20.41 | 3 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 2.6 | 64 |
| tail AM rate Hz | 6.5 | 4.6 to 13.4 | 4.0 to 75.5 | 63 |
| tail AM depth dB | 7.5 | 2.3 to 11.0 | 0.9 to 28.4 | 63 |
| tail AM depth % | 40 | 13 to 56 | 5 to 90 | 63 |
| tail FM rate Hz | 15.6 | 6.7 to 30.9 | 4.0 to 99.9 | 54 |
| tail FM depth cents | 126 | 61 to 272 | 9 to 618 | 54 |
| side/mid dB | -3.5 | -5.7 to -1.4 | -14.3 to 0.3 | 64 |
| side/mid 60 to 120 Hz dB | -4.1 | -7.3 to -1.4 | -19.5 to 1.1 | 64 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 25 | 25 to 25 | 64 |
| tail vs key token cents | +1 | -3 to +26 | -293 to +446 | 19 |

Pitch drop tracked in 15% of the full kicks (4 with a valid fit). Medians of those: tracked from 52 ms at 37.0 st above the tail, fitted start C8, time constant 53 ms, curvature 1.00, within 1 st of the tail after 228 ms.

Medoids: ref_110ef8d302, ref_5184af39f5, ref_32dbf03e16, ref_ffbb124956, ref_f3dee58459. Outliers: 4.

#### microwave

30 full kicks (30 weighted). Hypothesis: Buzzy, digital, robotic, pulsating: fast wavetable or FM movement on the tail, 2 to 3 kHz presence bell, very hard clipping.

![microwave: tracked pitch curves and average spectrogram](img/analysis/microwave.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | 1.4 | -0.6 to 2.6 | -1.2 to 3.5 | 30 |
| true peak dBTP | 2.8 | 2.6 to 2.9 | 2.2 to 3.0 | 30 |
| true peak minus momentary dB | 1.2 | 0.0 to 3.3 | -0.9 to 4.0 | 30 |
| tok length ms | 4.5 | 3.0 to 16.0 | 2.0 to 30.0 | 30 |
| tok contrast dB | 3.0 | -0.2 to 6.7 | -4.2 to 28.2 | 30 |
| punch/tail boundary ms | 282 | 69 to 344 | 35 to 460 | 30 |
| useful length ms | 1152 | 600 to 1200 | 600 to 1200 | 30 |
| gate hold ms | 1012 | 600 to 1200 | 600 to 1200 | 30 |
| gate release ms | 5 | 5 to 110 | 5 to 145 | 30 |
| pitch tracked from ms | 60 | 45 to 90 | 35 to 665 | 30 |
| first tracked frame above tail st | 0.1 | -0.5 to 1.3 | -9.3 to 13.9 | 29 |
| fitted start Hz (extrapolated to onset) | 47 | 40 to 185 | 23 to 1067 | 25 |
| pitch end Hz | 43.8 | 43.0 to 46.5 | 38.6 to 380.9 | 25 |
| pitch time constant ms | 315 | 50 to 393 | 10 to 1000 | 25 |
| pitch curvature | 1.00 | 1.00 to 3.00 | 1.00 to 3.00 | 25 |
| pitch settle ms (within 1 st) | 262 | 63 to 536 | 0 to 1018 | 25 |
| pitch fit error cents | 28 | 18 to 160 | 5 to 1917 | 25 |
| punch centroid Hz | 453 | 266 to 1035 | 132 to 2303 | 30 |
| tail centroid Hz | 837 | 386 to 1381 | 135 to 2220 | 30 |
| tail rolloff 85 % Hz | 1048 | 217 to 2149 | 117 to 3527 | 30 |
| tail flatness | 0.003 | 0.001 to 0.005 | 0.000 to 0.007 | 30 |
| harmonic to inharmonic dB | 12.4 | 9.7 to 16.8 | 3.5 to 19.3 | 29 |
| odd/even harmonics dB | +2.9 | -0.2 to +11.5 | -4.4 to +21.3 | 29 |
| harmonics within 30 dB | 28 | 6 to 76 | 6 to 113 | 29 |
| strongest bell Hz | 642 | 552 to 880 | 387 to 1714 | 30 |
| strongest residual resonance Hz | 627 | 557 to 984 | 451 to 1746 | 30 |
| comb cepstral strength | 6.9 | 5.5 to 9.9 | 3.1 to 16.0 | 29 |
| comb delay ms | 20.41 | 17.15 to 22.29 | 10.81 to 24.27 | 5 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 30 |
| tail AM rate Hz | 4.8 | 4.0 to 6.6 | 4.0 to 44.0 | 27 |
| tail AM depth dB | 2.8 | 1.0 to 5.3 | 0.4 to 8.2 | 27 |
| tail AM depth % | 16 | 5 to 30 | 2 to 44 | 27 |
| tail FM rate Hz | 8.1 | 5.8 to 13.1 | 4.9 to 19.4 | 26 |
| tail FM depth cents | 92 | 41 to 152 | 19 to 954 | 26 |
| side/mid dB | -6.4 | -10.7 to -3.3 | -13.4 to -1.2 | 30 |
| side/mid 60 to 120 Hz dB | -3.0 | -6.3 to -1.8 | -11.2 to 1.8 | 30 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 25 | 25 to 25 | 30 |
| tail vs key token cents | -3 | -74 to +1 | -136 to +302 | 11 |

Pitch drop tracked in 10% of the full kicks (3 with a valid fit). Medians of those: tracked from 110 ms at 12.3 st above the tail, fitted start E5, time constant 258 ms, curvature 3.00, within 1 st of the tail after 526 ms.

Medoids: ref_50e9ecc899, ref_7fe24a8701, ref_857c8a3eba, ref_46b70bbaa2, ref_2a54d74def. Outliers: 0.

#### krach

4 kick estimates from 4 drops of 3 private tracks (79 hits averaged; mix-extracted, half weight). Hypothesis: Saw-based, very short hard knock, extremely long tail: sub-knock lane (bell cut 6 to 24 dB for 5 to 40 ms), saw tail with long hold.

No plots: 4 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 233 | 225 to 246 | 222 to 256 | 4 |
| gate hold ms | 348 | 291 to 373 | 241 to 391 | 4 |
| pitch tracked from ms | 45 | 38 to 50 | 35 to 50 | 4 |
| first tracked frame above tail st | 18.7 | 17.2 to 19.1 | 16.7 to 19.3 | 3 |
| fitted start Hz (extrapolated to onset) | 2119 | 356 to 3786 | 202 to 3846 | 4 |
| pitch end Hz | 56.5 | 49.7 to 59.2 | 44.6 to 60.1 | 4 |
| pitch time constant ms | 44 | 25 to 87 | 22 to 113 | 4 |
| pitch curvature | 1.00 | 1.00 to 1.26 | 1.00 to 1.53 | 4 |
| pitch settle ms (within 1 st) | 174 | 106 to 233 | 93 to 237 | 4 |
| pitch fit error cents | 215 | 83 to 298 | 5 to 327 | 4 |
| punch centroid Hz | 149 | 126 to 190 | 121 to 214 | 4 |
| tail centroid Hz | 287 | 132 to 825 | 132 to 1209 | 4 |
| tail rolloff 85 % Hz | 400 | 74 to 1605 | 70 to 2488 | 4 |
| tail flatness | 0.002 | 0.000 to 0.005 | 0.000 to 0.008 | 4 |
| harmonic to inharmonic dB | 13.8 | 12.8 to 14.8 | 12.6 to 15.2 | 3 |
| odd/even harmonics dB | -1.6 | -2.7 to +3.8 | -3.0 to +5.5 | 3 |
| harmonics within 30 dB | 10 | 10 to 14 | 10 to 16 | 3 |
| strongest bell Hz | 1261 | 690 to 1985 | 633 to 2196 | 4 |
| strongest residual resonance Hz | 683 | 606 to 1462 | 586 to 2186 | 4 |
| comb cepstral strength | 4.5 | 3.9 to 7.8 | 3.4 to 11.0 | 4 |
| comb delay ms | 1.39 | 1.39 to 1.39 | 1.39 to 1.39 | 1 |
| tail AM rate Hz | 16.0 | 13.2 to 18.9 | 11.9 to 20.3 | 4 |
| tail AM depth dB | 1.4 | 1.0 to 7.1 | 0.9 to 12.5 | 4 |
| tail AM depth % | 8 | 5 to 36 | 5 to 62 | 4 |
| tail FM rate Hz | 14.6 | 10.9 to 14.7 | 9.6 to 14.7 | 3 |
| tail FM depth cents | 111 | 67 to 392 | 52 to 485 | 3 |

Pitch drop tracked in 100% of the full kicks (3 with a valid fit). Medians of those: tracked from 40 ms at 18.7 st above the tail, fitted start C5, time constant 61 ms, curvature 1.00, within 1 st of the tail after 229 ms.

Medoids: mix_krach_4_d2_g1, mix_krach_1_d2_g1, mix_krach_4_d1_g1, mix_krach_2_d2_g1. Outliers: 0.

#### downtempo

2 kick estimates from 2 drops of 2 private tracks (99 hits averaged; mix-extracted, half weight). Hypothesis: 100 to 140 BPM, bigger and heavier: uptempo chain with a longer tail hold; tail length is tempo-relative (beats).

No plots: 2 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 271 | 171 to 371 | 171 to 371 | 2 |
| gate hold ms | 551 | 506 to 596 | 506 to 596 | 2 |
| pitch tracked from ms | 50 | 40 to 60 | 40 to 60 | 2 |
| first tracked frame above tail st | 6.6 | 0.6 to 12.7 | 0.6 to 12.7 | 2 |
| fitted start Hz (extrapolated to onset) | 1611 | 590 to 2631 | 590 to 2631 | 2 |
| pitch end Hz | 44.7 | 41.1 to 48.4 | 41.1 to 48.4 | 2 |
| pitch time constant ms | 24 | 13 to 35 | 13 to 35 | 2 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 1.00 | 2 |
| pitch settle ms (within 1 st) | 93 | 55 to 131 | 55 to 131 | 2 |
| pitch fit error cents | 163 | 4 to 322 | 4 to 322 | 2 |
| punch centroid Hz | 442 | 71 to 812 | 71 to 812 | 2 |
| tail centroid Hz | 475 | 96 to 855 | 96 to 855 | 2 |
| tail rolloff 85 % Hz | 909 | 98 to 1720 | 98 to 1720 | 2 |
| tail flatness | 0.003 | 0.000 to 0.007 | 0.000 to 0.007 | 2 |
| harmonic to inharmonic dB | 13.0 | 6.6 to 19.4 | 6.6 to 19.4 | 2 |
| odd/even harmonics dB | +2.7 | +0.3 to +5.2 | +0.3 to +5.2 | 2 |
| harmonics within 30 dB | 18 | 14 to 23 | 14 to 23 | 2 |
| strongest bell Hz | 622 | 374 to 870 | 374 to 870 | 2 |
| strongest residual resonance Hz | 671 | 457 to 885 | 457 to 885 | 2 |
| comb cepstral strength | 5.7 | 4.8 to 6.6 | 4.8 to 6.6 | 2 |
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
| fitted start Hz (extrapolated to onset) | 156 | 156 to 156 | 156 to 156 | 1 |
| pitch end Hz | 48.5 | 48.5 to 48.5 | 48.5 to 48.5 | 1 |
| pitch time constant ms | 79 | 79 to 79 | 79 to 79 | 1 |
| pitch curvature | 2.10 | 2.10 to 2.10 | 2.10 to 2.10 | 1 |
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
| comb cepstral strength | 3.8 | 3.8 to 3.8 | 3.8 to 3.8 | 1 |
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
| punch/tail boundary ms | 136 | 69 to 214 | 20 to 349 | 609 |
| useful length ms | 375 | 250 to 400 | 175 to 626 | 609 |
| gate hold ms | 238 | 144 to 380 | 95 to 430 | 609 |
| gate release ms | 55 | 10 to 115 | 5 to 225 | 609 |
| pitch tracked from ms | 40 | 30 to 60 | 30 to 135 | 603 |
| first tracked frame above tail st | 14.6 | 9.0 to 19.0 | -0.1 to 27.0 | 565 |
| fitted start Hz (extrapolated to onset) | 302 | 169 to 1050 | 49 to 3308 | 476 |
| pitch end Hz | 46.7 | 41.0 to 51.5 | 32.3 to 58.4 | 476 |
| pitch time constant ms | 61 | 39 to 83 | 20 to 141 | 476 |
| pitch curvature | 1.00 | 1.00 to 1.77 | 0.74 to 3.00 | 476 |
| pitch settle ms (within 1 st) | 162 | 117 to 212 | 70 to 310 | 476 |
| pitch fit error cents | 17 | 7 to 139 | 3 to 284 | 476 |
| punch centroid Hz | 164 | 112 to 274 | 77 to 718 | 609 |
| tail centroid Hz | 70 | 54 to 98 | 36 to 269 | 596 |
| tail rolloff 85 % Hz | 73 | 70 to 97 | 47 to 189 | 596 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 596 |
| harmonic to inharmonic dB | 10.7 | 6.7 to 15.8 | 2.5 to 24.0 | 510 |
| odd/even harmonics dB | -1.3 | -6.3 to +3.3 | -17.1 to +11.5 | 510 |
| harmonics within 30 dB | 4 | 2 to 7 | 1 to 17 | 510 |
| strongest bell Hz | 539 | 346 to 1002 | 205 to 6914 | 500 |
| strongest residual resonance Hz | 938 | 475 to 3541 | 252 to 10537 | 569 |
| comb cepstral strength | 4.8 | 3.7 to 7.7 | 2.8 to 24.4 | 609 |
| comb delay ms | 2.27 | 1.43 to 16.68 | 0.76 to 24.22 | 53 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 609 |
| tail AM rate Hz | 12.0 | 7.9 to 17.2 | 5.0 to 27.7 | 433 |
| tail AM depth dB | 3.4 | 1.2 to 6.2 | 0.2 to 15.2 | 433 |
| tail AM depth % | 19 | 7 to 34 | 1 to 70 | 433 |
| tail FM rate Hz | 13.8 | 9.0 to 17.4 | 5.0 to 20.9 | 390 |
| tail FM depth cents | 116 | 43 to 335 | 11 to 902 | 390 |
| side/mid dB | -41.5 | -88.0 to -22.2 | -120.0 to -11.5 | 609 |
| side/mid 60 to 120 Hz dB | -52.6 | -108.3 to -30.9 | -120.0 to -14.8 | 609 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 931 | 126 to 20000 | 25 to 20000 | 609 |
| tail vs key token cents | -7 | -51 to +2 | -172 to +81 | 45 |

Pitch drop tracked in 89% of the full kicks (404 with a valid fit). Medians of those: tracked from 35 ms at 15.3 st above the tail, fitted start E4, time constant 61 ms, curvature 1.00, within 1 st of the tail after 164 ms.

Medoids: ref_c1d74d803f, ref_89371d08eb, ref_aeda00a4b6, ref_bd47bd23bb, ref_18821f82fd. Outliers: 6.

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
| punch/tail boundary ms | 190 | 109 to 286 | 19 to 350 | 115 |
| useful length ms | 400 | 375 to 425 | 209 to 728 | 115 |
| gate hold ms | 385 | 332 to 400 | 127 to 415 | 115 |
| gate release ms | 15 | 5 to 59 | 5 to 318 | 115 |
| pitch tracked from ms | 45 | 36 to 65 | 30 to 134 | 111 |
| first tracked frame above tail st | 10.5 | 6.0 to 15.9 | 0.0 to 21.5 | 105 |
| fitted start Hz (extrapolated to onset) | 567 | 209 to 2854 | 66 to 4100 | 98 |
| pitch end Hz | 52.5 | 46.9 to 59.7 | 40.1 to 70.9 | 98 |
| pitch time constant ms | 46 | 32 to 67 | 19 to 129 | 98 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 98 |
| pitch settle ms (within 1 st) | 143 | 102 to 179 | 62 to 279 | 98 |
| pitch fit error cents | 179 | 19 to 265 | 2 to 382 | 98 |
| punch centroid Hz | 163 | 118 to 238 | 76 to 713 | 115 |
| tail centroid Hz | 148 | 86 to 256 | 50 to 566 | 115 |
| tail rolloff 85 % Hz | 117 | 72 to 245 | 63 to 836 | 115 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 115 |
| harmonic to inharmonic dB | 9.3 | 6.3 to 12.4 | 3.4 to 25.4 | 105 |
| odd/even harmonics dB | +0.8 | -2.2 to +5.4 | -6.3 to +16.7 | 105 |
| harmonics within 30 dB | 8 | 5 to 16 | 3 to 34 | 105 |
| strongest bell Hz | 756 | 454 to 4479 | 254 to 8804 | 112 |
| strongest residual resonance Hz | 1043 | 598 to 3954 | 272 to 9658 | 115 |
| comb cepstral strength | 4.5 | 3.4 to 6.3 | 2.9 to 11.5 | 115 |
| comb delay ms | 1.46 | 0.98 to 4.40 | 0.52 to 10.04 | 10 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 115 |
| tail AM rate Hz | 14.4 | 8.6 to 21.6 | 5.4 to 32.4 | 93 |
| tail AM depth dB | 5.0 | 1.8 to 7.1 | 0.5 to 13.1 | 93 |
| tail AM depth % | 28 | 10 to 39 | 3 to 64 | 93 |
| tail FM rate Hz | 13.4 | 10.2 to 18.1 | 5.2 to 23.5 | 86 |
| tail FM depth cents | 193 | 76 to 331 | 13 to 602 | 86 |
| side/mid dB | -19.2 | -27.6 to -16.2 | -120.0 to -5.7 | 115 |
| side/mid 60 to 120 Hz dB | -33.5 | -48.8 to -21.1 | -120.0 to -4.6 | 115 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 144 | 25 to 304 | 25 to 20000 | 115 |

Pitch drop tracked in 83% of the full kicks (79 with a valid fit). Medians of those: tracked from 40 ms at 11.2 st above the tail, fitted start D#5, time constant 45 ms, curvature 1.00, within 1 st of the tail after 144 ms.

Medoids: ref_940de6ffc6, ref_4acb0c50c4, ref_7325bbeadd, ref_d3398a00a6, ref_2b56738da5. Outliers: 0.

#### reverse_bass_techno

99 full kicks (99 weighted). Hypothesis: Hard techno kick with a reverse bass: offbeat woofy bass under the kick, low-pass, distortion before the filter, mono; see reverse_bass and hard_techno.

![reverse_bass_techno: tracked pitch curves and average spectrogram](img/analysis/reverse_bass_techno.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -5.3 | -6.9 to -3.8 | -9.0 to -2.2 | 99 |
| true peak dBTP | -0.0 | -0.2 to 0.4 | -0.4 to 3.7 | 99 |
| true peak minus momentary dB | 5.3 | 4.1 to 7.3 | 2.7 to 9.7 | 99 |
| tok length ms | 10.0 | 6.0 to 15.0 | 2.0 to 30.0 | 99 |
| tok contrast dB | 14.2 | -3.3 to 33.1 | -20.2 to 64.0 | 99 |
| punch/tail boundary ms | 195 | 140 to 237 | 89 to 325 | 99 |
| useful length ms | 450 | 390 to 514 | 375 to 811 | 99 |
| gate hold ms | 377 | 372 to 420 | 346 to 433 | 99 |
| gate release ms | 35 | 15 to 75 | 5 to 236 | 99 |
| pitch tracked from ms | 35 | 30 to 50 | 30 to 110 | 99 |
| first tracked frame above tail st | 5.1 | 0.0 to 16.1 | -0.2 to 23.0 | 97 |
| fitted start Hz (extrapolated to onset) | 181 | 50 to 840 | 41 to 3513 | 80 |
| pitch end Hz | 44.5 | 42.6 to 50.0 | 38.2 to 62.6 | 80 |
| pitch time constant ms | 65 | 33 to 118 | 8 to 1000 | 80 |
| pitch curvature | 1.00 | 1.00 to 1.99 | 1.00 to 3.00 | 80 |
| pitch settle ms (within 1 st) | 118 | 22 to 179 | 0 to 312 | 80 |
| pitch fit error cents | 14 | 6 to 143 | 2 to 270 | 80 |
| punch centroid Hz | 114 | 82 to 165 | 50 to 449 | 99 |
| tail centroid Hz | 97 | 71 to 145 | 53 to 428 | 99 |
| tail rolloff 85 % Hz | 97 | 70 to 164 | 60 to 382 | 99 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.002 | 99 |
| harmonic to inharmonic dB | 14.7 | 12.3 to 17.9 | 6.3 to 28.4 | 96 |
| odd/even harmonics dB | -0.2 | -3.0 to +4.9 | -6.5 to +11.1 | 96 |
| harmonics within 30 dB | 12 | 7 to 21 | 4 to 37 | 96 |
| strongest bell Hz | 410 | 280 to 539 | 176 to 3202 | 98 |
| strongest residual resonance Hz | 615 | 352 to 1326 | 238 to 10873 | 97 |
| comb cepstral strength | 7.1 | 5.3 to 9.6 | 3.7 to 23.9 | 99 |
| comb delay ms | 7.51 | 2.12 to 17.74 | 1.19 to 21.93 | 11 |
| secondary onsets | 2.0 | 0.0 to 3.0 | 0.0 to 6.0 | 99 |
| tail AM rate Hz | 8.2 | 6.4 to 12.3 | 4.9 to 26.3 | 92 |
| tail AM depth dB | 1.4 | 0.9 to 3.9 | 0.4 to 17.7 | 92 |
| tail AM depth % | 8 | 5 to 22 | 2 to 77 | 92 |
| tail FM rate Hz | 9.6 | 6.8 to 14.6 | 5.4 to 19.7 | 92 |
| tail FM depth cents | 46 | 25 to 107 | 8 to 388 | 92 |
| side/mid dB | -24.8 | -30.2 to -19.1 | -120.0 to -11.8 | 99 |
| side/mid 60 to 120 Hz dB | -37.3 | -55.1 to -26.6 | -120.0 to -14.9 | 99 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 190 | 38 to 411 | 25 to 20000 | 99 |
| tail vs key token cents | +1 | -0 to +2 | -1 to +2 | 6 |

Pitch drop tracked in 52% of the full kicks (43 with a valid fit). Medians of those: tracked from 40 ms at 15.9 st above the tail, fitted start G#4, time constant 63 ms, curvature 1.00, within 1 st of the tail after 164 ms.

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
| punch/tail boundary ms | 282 | 212 to 370 | 134 to 410 | 21 |
| useful length ms | 800 | 800 to 800 | 800 to 800 | 21 |
| gate hold ms | 430 | 404 to 458 | 280 to 501 | 21 |
| gate release ms | 165 | 129 to 206 | 109 to 238 | 21 |
| pitch tracked from ms | 75 | 55 to 85 | 50 to 134 | 21 |
| first tracked frame above tail st | 7.4 | 4.0 to 11.1 | -0.3 to 15.9 | 21 |
| fitted start Hz (extrapolated to onset) | 2979 | 1395 to 3268 | 280 to 3653 | 20 |
| pitch end Hz | 50.9 | 48.1 to 54.0 | 44.9 to 59.1 | 20 |
| pitch time constant ms | 43 | 33 to 51 | 24 to 81 | 20 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 2.83 | 20 |
| pitch settle ms (within 1 st) | 160 | 133 to 188 | 98 to 215 | 20 |
| pitch fit error cents | 85 | 27 to 179 | 9 to 309 | 20 |
| punch centroid Hz | 135 | 113 to 200 | 82 to 310 | 21 |
| tail centroid Hz | 60 | 55 to 64 | 51 to 75 | 21 |
| tail rolloff 85 % Hz | 70 | 70 to 73 | 67 to 100 | 21 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.000 | 21 |
| harmonic to inharmonic dB | 17.9 | 13.7 to 22.5 | 6.4 to 29.6 | 20 |
| odd/even harmonics dB | -0.3 | -7.1 to +4.2 | -13.2 to +9.3 | 20 |
| harmonics within 30 dB | 4 | 3 to 5 | 2 to 6 | 20 |
| strongest bell Hz | 418 | 295 to 545 | 182 to 801 | 21 |
| strongest residual resonance Hz | 768 | 598 to 2263 | 205 to 7342 | 21 |
| comb cepstral strength | 6.3 | 4.7 to 10.8 | 3.8 to 222.0 | 21 |
| comb delay ms | 1.83 | 1.83 to 1.83 | 1.83 to 1.83 | 1 |
| secondary onsets | 1.0 | 0.0 to 1.0 | 0.0 to 1.0 | 21 |
| tail AM rate Hz | 6.4 | 5.6 to 13.0 | 4.0 to 24.5 | 21 |
| tail AM depth dB | 3.8 | 1.1 to 9.0 | 0.2 to 28.3 | 21 |
| tail AM depth % | 22 | 6 to 47 | 1 to 88 | 21 |
| tail FM rate Hz | 8.3 | 4.2 to 17.4 | 4.0 to 21.4 | 21 |
| tail FM depth cents | 84 | 41 to 1263 | 9 to 1901 | 21 |
| side/mid dB | -44.9 | -48.6 to -36.8 | -55.8 to -30.5 | 21 |
| side/mid 60 to 120 Hz dB | -55.3 | -64.5 to -47.8 | -71.6 to -41.2 | 21 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 936 | 589 to 20000 | 260 to 20000 | 21 |
| tail vs key token cents | -5 | -37 to +109 | -183 to +425 | 12 |

Pitch drop tracked in 81% of the full kicks (17 with a valid fit). Medians of those: tracked from 75 ms at 9.6 st above the tail, fitted start F#7, time constant 42 ms, curvature 1.00, within 1 st of the tail after 165 ms.

Medoids: ref_efb1d8b3e4, ref_0156a41ec0, ref_5926c52bdc, ref_10504aecc4, ref_3d3b3298fd. Outliers: 0.

#### hardtek

7 kick estimates from 6 drops of 3 private tracks (126 hits averaged; mix-extracted, half weight). Hypothesis: French free-party kick (adjacent, low priority).

![hardtek: tracked pitch curves and average spectrogram](img/analysis/hardtek.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 180 | 173 to 181 | 166 to 226 | 7 |
| gate hold ms | 306 | 207 to 324 | 191 to 331 | 7 |
| pitch tracked from ms | 50 | 39 to 90 | 30 to 110 | 7 |
| first tracked frame above tail st | 0.4 | -0.2 to 7.8 | -0.2 to 49.7 | 6 |
| fitted start Hz (extrapolated to onset) | 47 | 44 to 828 | 38 to 3009 | 5 |
| pitch end Hz | 47.0 | 44.9 to 47.6 | 38.8 to 48.5 | 5 |
| pitch time constant ms | 62 | 29 to 240 | 6 to 314 | 5 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 1.00 | 5 |
| pitch settle ms (within 1 st) | 30 | 20 to 82 | 0 to 173 | 5 |
| pitch fit error cents | 10 | 6 to 39 | 5 to 91 | 5 |
| punch centroid Hz | 328 | 68 to 605 | 65 to 1205 | 7 |
| tail centroid Hz | 447 | 139 to 1133 | 117 to 2929 | 7 |
| tail rolloff 85 % Hz | 542 | 200 to 1639 | 151 to 5448 | 7 |
| tail flatness | 0.001 | 0.000 to 0.012 | 0.000 to 0.023 | 7 |
| harmonic to inharmonic dB | 10.4 | 8.3 to 10.9 | 8.1 to 13.9 | 6 |
| odd/even harmonics dB | +4.6 | +2.0 to +7.7 | +0.7 to +7.8 | 6 |
| harmonics within 30 dB | 13 | 11 to 15 | 8 to 78 | 6 |
| strongest bell Hz | 890 | 862 to 1185 | 816 to 1235 | 7 |
| strongest residual resonance Hz | 879 | 829 to 1146 | 480 to 1230 | 7 |
| comb cepstral strength | 4.8 | 4.0 to 7.4 | 3.6 to 8.6 | 7 |
| tail AM rate Hz | 17.6 | 11.8 to 18.7 | 9.8 to 19.4 | 7 |
| tail AM depth dB | 2.2 | 0.9 to 14.1 | 0.4 to 18.6 | 7 |
| tail AM depth % | 13 | 5 to 67 | 2 to 79 | 7 |
| tail FM rate Hz | 14.5 | 12.7 to 18.3 | 10.9 to 18.8 | 6 |
| tail FM depth cents | 332 | 85 to 622 | 64 to 743 | 6 |

Pitch drop tracked in 33% of the full kicks (too few for statistics).

Medoids: mix_hardtek_1_d2_g1, mix_hardtek_1_d3_g1, mix_hardtek_4_d1_g1, mix_hardtek_4_d1_g2, mix_hardtek_4_d2_g1. Outliers: 0.

#### hardtekk

Uses the hardtek data (see there). Hypothesis: German hardtekk kick (adjacent, low priority).

<!-- auto:end -->
