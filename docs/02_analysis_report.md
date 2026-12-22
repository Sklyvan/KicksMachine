# Analysis report (BRIEF 5)

Phase 2 analysis of the private reference library (MILESTONE 2). Everything below is statistics over anonymised ids; no file, folder or pack names appear here. Per-style numbers come from `data/targets/<style>.json` (`kicklab targets`); the generated tables and plots at the end come from `kicklab report`.

## Summary

- **Version 9 re-run (D-270 to D-279 segmentation rules; D-340, D-341).** The library folders were reorganised and ids and labels were carried over (D-294, D-295); the whole feature cache (20548 contents) was recomputed under feature version 9 and the targets, tables and plots were regenerated. Every number in this hand-written part was re-read from that data and no verdict word moved (one anatomy verdict did: the tok). Styles, weights and counts of the analysed contents are unchanged (6 contents have new ids because the reorganised library holds different files), so the shifts come from the analyzers. What moved: the tok (now read against the body's own high band with a 2 dB floor: median 8 ms instead of 18, and not measured in 24 percent of full kicks), the gate type (hard cuts 57 percent instead of 52), a brighter punch spectrum where the shorter tok lets the punch window start earlier, the color pitch fits (8 fitted drops instead of 2, tail note A#1 instead of G#3), and the mix estimates of barrel, whose pitch track is too sparse to be stable.
- **Earlier re-run in the PR #19 fix rounds (D-178 to D-185, then D-217 to D-222).** The pitch tracker, segmentation, retrigger, modulation, stereo and spectral analyzers were rewritten after the acceptance review and changed again after its second evaluation (punch/tail boundary, bells, comb, AM depth, pitch octave handling). The whole feature cache (20548 contents, feature version 7) was recomputed, the 41 targets and the generated part of this report regenerated. The third evaluation found this hand-written part still at feature version 6; every number in it was then re-read from the version 7 data (D-229) and the verdicts were re-judged against it. No verdict word moved, but many numbers did and four conclusions changed: the comb delay statistic (a comb is now reported for 9 percent of full kicks; where a tail pitch is known too, the median delay is 0.11 periods, not 0.27, and near one period in microwave only, not in 7 styles), the krach hold (no longer the whole beat in every estimate), the hardtek tail (not bright at 1.2 kHz, 450 Hz) and the uptempo zaag rate (7 percent above bounce's, not the same). Where an earlier claim could not be reproduced it was changed or dropped, and the places where a result became uncertain are listed in the last bullet of this summary.
- 20548 unique kick contents analysed (6691 full kicks, 11349 kick parts, 1199 kick FX, 1309 loops and rolls), 4 failures (silent files, D-185). The selection is the first run's (21692 contents) regrouped under D-161: bare natural letters group with their sharps (187 pitched-copy groups), so fewer copies count as separate samples. Pitched copies count once, with the weight of their group; every full kick therefore has weight 1 here, and the corpus-wide percentages below are shares of the 6688 analysed library full kicks (the three failed full kicks and the mix estimates are not in them). The version 6 run took 61 minutes at 5.64 files per second with 11 worker processes on the reference machine (i5-12400F; the first run took 30 minutes because the pitch tracker now works on a time-warped copy of each kick, about 0.7 s per kick); no wall time was recorded for the version 7 run, whose segmentation costs about 45 ms per file instead of 25 (D-219). The version 9 run was split over two sessions; the second read 9298 files in 71 minutes at 2.18 files per second with 4 workers.
- 29 of 41 styles have library samples, 28 with at least 20 full kicks. Helicopter has one full kick, microwave 30. The 41 style ids include `reverse_bass_techno` (D-160; 99 library kicks) and `color_zaag` (no library kicks, brief-only). Stubs carry `"no_samples": true` (D-182): three brief-only (screech by request, color zaag, crossbreed) and three derived (speedcore, terrorcore, industrial hardcore).
- Five styles without library kicks are measured from kicks extracted from the drops of private song sources (D-037): barrel, klaplong, krach, downtempo and hardtek (hardtekk reads the hardtek data). 23 accepted estimates from 13 of 15 tracks average 657 kick hits in total (barrel 3 estimates, klaplong 7, krach 4, downtempo 2, hardtek 7). They are flagged `"source": "mix_extracted"`, `"verified_by_data": "partial"` and count at half weight, so each of these styles rests on 2 to 7 estimates from 1 to 4 tracks. Speedcore and terrorcore are derived from hardcore by tempo rescaling, industrial hardcore from hardcore plus industrial textures (D-039). Mainstream has 210 library kicks from a private folder override (D-038, D-039 update). Crossbreed and screech stay brief-only (screech by request).
- **Tail pitch is the most reliable measurement.** 86 percent of full kicks have a confident tail pitch (5721 of 6688); 70 percent of those sit between F1 and C2 (median G1, about 50 Hz), and 78 percent of the 1188 files with a key token have their tail on the root or the fifth of that key within 50 cents (77 percent on the root alone, so the fifth adds little; median deviation 13 cents). The voiced trackers agree on a median of 97 percent of tail frames.
- **The tail sweeps in about half of the kicks, and how often depends on the construction.** A drop is a first tracked frame at least 3 semitones above the tail: it is seen in 56 percent of the 5721 full kicks with a tail pitch. Single-oscillator and sample-style kicks mostly sweep: reverse bass 92 percent, gabber 91, jumpstyle 90, hard techno 89, hardpsy 87, laser 83, hardcore 81, schranz 79. Layered hardstyle and rawstyle kicks mostly do not: euphoric 28 percent, raw 45, tonal 48, zaag 8. In those the first trackable frame comes late (median 105 ms for euphoric, 110 ms for raw) and in 46 percent of euphoric and 31 percent of raw kicks the tail is already within 1 semitone of its note there. The high content before that is read as a separate punch layer (noise-like, or a steady tone), not a continuous sweep of the tail oscillator. That reading is an inference: nothing before 30 ms is ever tracked (D-178), so a sweep that ends before the first trackable frame cannot be told from no sweep.
- **Where a drop is tracked it settles in a median 154 ms** (IQR 117 to 215; 55 percent of the 2705 fitted drops settle between 100 and 200 ms, 70 percent within 200 ms). Style medians run from 117 to 316 ms over the 24 styles with at least 10 fitted drops: 16 of them between 129 and 170 ms, laser 316 ms, gated 224, industrial 213, uptempo zaag 202, tonal 176; millennium (117) and early hardstyle (121) are fastest. The BRIEF "100 to 200 ms" rule for the punch sweep is therefore a typical range, not a universal one. The fall is mostly a plain exponential: corpus median curvature 1.0 (IQR 1.0 to 2.3), median time constant 60 ms (style medians 35 to 98 ms). A stretched fall (style median curvature 1.5 or more) appears in 6 of the 24 styles (reverse bass, raw, euphoric, frenchcore, mainstream, tonal). The curvature numbers say little about shape: the fit tries curvature 1 first and keeps a free curvature only where it clearly helps (D-178), and a fast stretched fall is not observable after 30 ms (D-179). The fitted start is an extrapolation back to the onset: of the fitted drops 53 percent start above C5, 14 percent between C4 and C5, 33 percent below C4.
- Pitch fits are of mixed quality: 73 percent of full kicks have a fitted envelope, with a median fit error of 29 cents (IQR 7 to 179 cents), so a quarter of the fits are poor and the per-style start, end and time constant rest on the better half. A median of 5 percent of the frames with two voiced trackers is rejected for disagreement (mean 12 percent).
- Labels separate weakly: leave-one-out nearest-centroid accuracy of the combined feature space is 32 percent over 28 styles (chance 18) and 49 percent over 5 families (chance 39); handcrafted features alone reach 26 and 46 percent, the embedding alone 24 and 46. Styles overlap heavily inside a family, so presets are fitted to medoids and ranges, not to one style mean.
- **Uncertain or not judgeable.** (1) Styles with few files: helicopter (one full kick: no verdict possible), jumpstyle 21, microwave 30, mid-intro 32; most of the per-style pitch-drop statistics of zaag (7 fits), uptempo bounce (3), microwave (4) and color (8) rest on a handful of fits (kloenk, with 14, has enough for a median). (2) The five mix-only styles rest on half-weight estimates from 1 to 4 tracks: klaplong, krach, downtempo and hardtek on 2 to 7 estimates, barrel on one track, and the level, stereo, transient, length, gate and retrigger features are excluded; their verdicts are weak. (3) Derived styles (speedcore, terrorcore, industrial hardcore) and hardtekk (which reads hardtek) have no data of their own: their hypotheses are kept unchanged and only the derivation is shown. (4) Screech, color zaag and crossbreed have no samples: hypotheses kept, presets stay `"verified": false`. (5) The "tail starts around C4 to C5" claim cannot be observed (nothing before 30 ms is tracked); only the extrapolated fit speaks to it. (6) Tail pitch is confident in only 59 percent of laser, 66 percent of unspecified hardstyle and 35 percent of color kicks, so their pitch statistics describe a subset. (7) Tail AM and FM rates are searched from 4 Hz upward; medians near 4.6 to 5.1 Hz (mainstream, early hardstyle, microwave, piep) sit close to that floor. (8) Mono files enter the stereo statistics at a -120 dB side/mid floor and the mono crossover sentinel of 20000 Hz (D-180), so quartiles of side/mid and crossover include them (13 percent of full kicks are fully mono); this report quotes medians and quartiles, never means.

## Method

Files are opened read-only, decoded and resampled to 48 kHz in memory (at most 3 s per one-shot, 16 s per loop); nothing is written to the library or copied elsewhere. Per-file features (BRIEF 5.1 to 5.10, definitions in D-030 to D-034, revised by D-178 to D-181):

1. Loudness: integrated, short-term and momentary maximum LUFS (BS.1770), 4x true peak, crest (true peak minus momentary maximum). Non-finite samples count as silence and the maxima are clamped at the floor (D-180).
2. RMS envelope on a 1 ms grid for the first 50 ms, then 5 ms; the decay time constant is a line through the dB envelope between 3 and 30 dB below the peak (D-180).
3. Segmentation: onset, tok length and contrast, punch/tail boundary (version 7, D-219: the end of the pitch sweep read from the phase of the body's zero crossings on a cleaned, level-independent track; without a clear sweep end a level drop, a decay that slows down (broken stick, D-180) and the flux and knee rule follow), hold, release, gate type. Version 9 (D-270 to D-279): the tok ends where the click drops into the body's own high band and counts only with a contrast of at least 2 dB (otherwise it is not measured), the release slope is read on samples and the gate type on at least 30 ms.
4. Pitch (D-178): nothing before 30 ms after the onset is ever tracked, output or fitted, whatever the tok length. Each kick gets one pitch model from a first pYIN pass and a robust exponential fit refined from the instantaneous frequency; the signal is then resampled along that model so its pitch is constant (a time-warped copy), and pYIN (on a 1 kHz low-passed copy), subharmonic summation and PESTO (neural, CPU, pinned) all measure that steady copy. A frame counts when at least two voiced trackers agree within 50 cents (25 cents for the two-tracker fallback); the reported pitch is the pYIN value. Frames with two voiced trackers that disagree are rejected and counted (`pitch_rejected_ratio`). The fit is a pure exponential in semitones (curvature 1) first; a free curvature is kept only if it cuts the RMS error to 0.75 of it and by at least 3 cents. Start, end, time constant, settle time and fit error come from that fit; the start is extrapolated to the onset. An octave check on peaks, a bounded harmonic refinement and a fold of octave jumps in the seed (D-217) were added in version 7. A "drop" is a first tracked frame at least 3 semitones above the tail pitch.
5. Spectrum over time: centroid, roll-off and flatness of tok, punch and tail; centroid at 50, 100, 200 and 400 ms; average log-mel image.
6. Harmonics and resonance: harmonic-to-inharmonic ratio, odd/even balance, harmonics within 30 dB, 16-harmonic profile; persistent spectral-envelope peaks ("bells") every 25 ms, with the kick's own harmonic partials masked and a frequency reported only if it is a peak in at least two frames (D-181; version 7, D-220: a peaking bell fitted to the partial levels of stationary frames); residual long-term spectrum after harmonic removal and its peaks; cepstral comb detection with a parabola-interpolated delay (version 7, D-220: harmonic quefrencies lifted out, a comb reported only above a ripple threshold, read from the tail only).
7. Time structure: secondary onsets (retriggers, refined to the rise of the high band, offset error under 0.3 ms on synthetic fixtures, D-180), offbeat bounce and tail length in beats where a BPM token exists; loop hits and inter-onset intervals.
8. AM and FM of the tail fundamental over the hold region (D-181): the carrier is demodulated by a sliding sinusoid fit over one period, then rate and depth are fitted jointly (version 7, D-221: a model with one amplitude per harmonic and one shared modulation, which separates the sidebands that share a spectral line). AM depth is given in dB (`am_depth_db`, peak to peak of the envelope) and as a modulation index in percent (`am_depth_pct`); FM depth in cents. A scattering-transform experiment checks AM and FM rates on synthetic fixtures outside the fitting loop.
9. Stereo: side/mid per octave band and a mono crossover (interpolated in log frequency). A mono file reads -120 dB side/mid in every band and the crossover sentinel 20000 Hz (D-180), so mono files stay in the statistics instead of dropping out. Key consistency of the tail against the key token.
10. PANN Cnn14 embeddings, for clustering only (never in a fitting loss).

Pitch tracker agreement on full kicks (generated table below): where at least two trackers are voiced, all voiced trackers agree on a median of 97 percent of tail frames (83 percent frame-weighted); all three agree on a median of 47 percent (PESTO abstains above 450 Hz and on dense spectra); 71 percent of tail frames are accepted by the consensus. The median first tracked frame is 65 ms after the onset (60 ms over all one-shots), and the median fit error is 29 cents. On synthetic kicks (sine, tanh and saw sweeps, tau 20 to 100 ms) the shipped tracker was measured before the run: fitted start within 5 percent, end within 0.1 percent, time constant within 1.5 percent and fit error below 3 cents in the acceptance fixtures (D-178, D-179).

Mix-extracted kicks (D-037): song audio is decoded in memory from a private, git-ignored folder. The low-band onset envelope gives the tempo and a beat grid; drops are runs of at least 12 beats with a kick on the grid and a low-band level within 6 dB of the loudest run. One-beat windows are aligned on each kick by cross-correlation, grouped by tail note (tails are repitched per chord) and averaged; leads, vocals and noise not locked to the beat fall by 10 log10(N) dB. An estimate is accepted when the expected residual of the average (the per-hit residual minus 10 log10(N)) is -12 dB or lower and at least 12 hits were averaged. On synthetic mixes (a known kick under random leads at -6 dB and noise) the average recovers the tail pitch within 0.2 semitones, the hold within 15 ms and the -6 to -18 dB fall time within 15 percent. What a mix cannot give: absolute level and crest (the master), stereo (the rest of the mix), the transient (alignment jitter, hats), length and gate (the window ends at the next kick) and retriggers (beat-locked offbeat percussion survives the average). Those features are left out of mix-sourced targets; high-frequency features count at a quarter of a library kick. The mix kicks were re-extracted after the pitch rewrite and again for version 9.

Limitations: BPM tokens exist for only 699 full kicks, so tempo-relative measures (tail length in beats, retrigger offset in beats, offbeat bounce) rest on few files for most styles (uptempo, piep and laser have 5 or fewer). The mono crossover estimate reacts to low-level side energy in the lowest bands; the per-band side/mid ratios are more useful and are used in the overview. Since D-220 the cepstral comb is reported only above a ripple threshold (a flat spectrum has none): 568 of 6688 full kicks (8 percent) have a comb delay, none in mid-intro and helicopter and 1 to 20 percent in the other styles, so the style medians of the delay rest on few kicks. Measured against the fundamental period, which needs a tail pitch (408 of the 568), the median delay is a small fraction (0.11 periods) and sits at about one period only in microwave (1.05, 4 kicks) and euphoric (0.96, 11 kicks), where it is residual harmonic structure rather than evidence of a separate comb filter. The comb strength (computed for every kick, style medians 3.6 to 7.5) therefore says little about a comb in any style. Style labels come from names (D-013); a private list of likely mislabelled files exists for review by ear. Where a style has no samples its hypothesis is kept unchanged and its presets stay `"verified": false`.

## Universal anatomy against the data

| BRIEF 4 hypothesis | Verdict | Evidence (full kicks) |
|---|---|---|
| Tail falls to F1 to C2 and holds on the track key | Confirmed | 70 percent of confident tails between F1 and C2, median G1; 78 percent on the key token's root or fifth within 50 cents (77 percent on the root), median deviation 13 cents |
| Tail starts around C4 to C5 and falls within 100 to 200 ms | Refined | A drop is tracked in 56 percent of full kicks (83 to 92 percent in single-oscillator styles, 28 percent euphoric, 45 percent raw). Where it is, the fall settles in a median 154 ms (IQR 117 to 215; 55 percent between 100 and 200 ms). The start cannot be observed (nothing before 30 ms is tracked): at the median first tracked frame (40 ms) the pitch of those kicks is already about A#2, and the extrapolated start is above C5 in 53 percent of the fits and between C4 and C5 in 14 percent. Layered kicks start the tail on its note; the high start belongs to the punch layer |
| Tok 5 to 15 ms | Confirmed, refined | Median 8 ms where a tok can be measured (5094 of 6688 full kicks), 85 percent of those at 15 ms or shorter; in 24 percent no click stands 2 dB above the body, so no tok is reported (most often piep, uptempo zaag, uptempo bounce, mainstream). The version 7 median of 18 ms came from a looser rule that often ran to the 30 ms cap |
| Everything below about 200 Hz mono | Confirmed for most styles | Side/mid in 60 to 120 Hz: median -31 dB, below -20 dB in 75 percent of full kicks; 13 percent are fully mono. Between -25 and -69 dB in hardstyle, raw, hardcore and techno styles (hardstyle -33, raw -26, hardcore -47, hard techno -53, millennium -69). Exceptions: uptempo bounce (-4 dB), microwave (-3), zaag (-17), piep (-22), industrial (-23) |
| Hard cut at the end | Refined | 57 percent hard cuts overall (31 percent gated fade, 11 percent natural decay); 71 to 98 percent in raw, frenchcore, zaag, reverse bass, mid-intro and hardpsy; 13 percent in kloenk and 20 percent in color (mostly natural or faded tails) |
| Loud, clipped masters | Confirmed | Momentary maximum between -10.9 and +1.7 LUFS per style (median -4.4), true peak median +1.3 dBTP; crest 0.6 to 1.4 dB in uptempo bounce, microwave and piep (very hard clipping), 9 to 13 dB in laser, tonal, hardstyle and color |

## Per-style findings and verdicts

Numbers are medians of full kicks (each counts once, see the Summary) unless stated. "Drop" = share of kicks whose first tracked frame is at least 3 semitones above the tail, with the median settle time of those. The verdict word is the first word of the cell (two words for "No samples" and "Not judged") and is the one logged for the style in D-184. The vocabulary is Confirmed, Refuted, Refined, No samples (brief-only, nothing measured) and Not judged: the derived styles (not measured, numbers scaled from another style) and helicopter (one kick) are Not judged, their hypotheses are kept and nothing is claimed about them.

### Hardstyle family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Euphoric | 574 | Confirmed, refined | Cleanest of the big styles (harmonic-to-inharmonic 16.4 dB versus 13.2 for raw), tok 11.5 ms (raw 8, so the earlier short-tok contrast is gone), punch centroid 360 Hz. The tail mostly holds its note (drop in 28 percent, first trackable frame at 105 ms, within 1 semitone of the tail in 46 percent): "pitch the tail only" matches a separate punch plus a flat repitched tail, with a sweeping minority. Tail A#1, 635 ms, 51 percent hard cut |
| Reverse bass | 85 | Confirmed | Darkest tail of the family (85 percent roll-off 76 Hz, centroid 149 Hz) as with a 250 to 400 Hz low-pass; secondary onsets in 67 percent of full kicks (kick plus offbeat bass hit), mono below 120 Hz (-37 dB), 98 percent hard cut |
| Mid-intro | 32 | Confirmed | Clean (harmonic-to-inharmonic 15.3 dB), drop in 71 percent, settle 162 ms, secondary onsets in 66 percent; few files |
| Laser | 92 | Confirmed, refined | Strongest and slowest sweep in the library: drop in 83 percent (of the 59 percent of kicks with a tail pitch), 31 semitones above the tail at the first tracked frame (35 ms), fitted start G5, time constant 98 ms, curvature 1.0 (plain exponential), settle 316 ms. The "open pitch decay" holds (settle 2 times mid-intro's 162 ms). "More linear" is not separable from a plain exponential with a long time constant: mid-intro fits the same curvature. The 380 Hz allpass dispersion is not visible (strongest bell 619 Hz, residual resonance 952 Hz) |
| Hardpsy | 132 | Confirmed | Secondary onsets in 89 percent (notes in a pattern), short 390 ms notes, strongest AM in the family (6.1 dB, next laser 4.3 dB) |
| Screech | 0 full | No samples | Brief-only (by request); hypothesis kept |
| Early hardstyle | 92 | Confirmed | Least distorted: harmonic-to-inharmonic 23.2 dB (highest), AM 0.8 dB, FM 15 cents (lowest), narrow (side/mid -45 dB overall, crossover about 2 kHz), long 827 ms tails, tail centroid 75 Hz |
| Hardstyle (unspecified) | 638 | Refined | Mixed bag (72 percent flagged as closer to another style); used as the family reference. The universal anatomy refines on it: tail pitch confident in only 66 percent, drop in 64 percent (settle 153 ms), tok 8 ms, tail G1, 47 percent hard cut |

### Rawstyle family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Raw | 1161 | Confirmed, refined | Long 455 ms tails, BPM 160 (191 files with a token), tail G1, odd harmonics dominate (+2.5 dB, weaker than gabber's +5.1), tok 8 ms, punch peaks ("bells") around 600 Hz and residual resonance around 730 Hz, inside the predicted 300 to 900 Hz growl band (61 and 50 percent of raw kicks have their strongest peak there). The tail often does not sweep (drop 45 percent, first trackable frame at 110 ms): the punch is a separate layer, as the construction describes |
| Gated | 304 | Refined | Wide punch: side/mid -3 dB at 500 to 1000 Hz and -2 dB at 1 to 2 kHz; drop tracked in 67 percent with a slow settle (224 ms); 49 percent hard cut, 37 percent gated fade. "No pitched tail" is refuted: 86 percent have a confident tail pitch (G1), as often as raw (85) |
| Industrial | 540 | Confirmed | Noisiest raw style (harmonic-to-inharmonic 8.1 dB), tok 9 ms (the long tok at the 30 ms cap of the earlier run is gone), strongest tail FM in the family (257 cents), wide (side/mid -12 dB overall), 520 ms |
| Kloenk / PVC | 120 | Refined | Monotone (drop 17 percent), long 1.5 s natural or faded tails (natural 32 percent, gated fade 55 percent), very wide (side about equal to mid above 250 Hz), fast tail modulation (FM 27 Hz), the reverb, flanger and ring-mod construction. "Bassy" is not seen: the dominant measured pitch is a resonance around D4 (301 Hz, tail centroid 1.35 kHz), only 20 percent of the tails fall between F1 and C2, and 25 percent have no confident tail pitch; fitted drops exist for 14 kicks only |
| Zaag | 123 | Confirmed | No transient sweep (drop 8 percent, tracked from 68 ms), rich harmonics (20 within 30 dB versus 10 for raw), brightness rises from 253 Hz at 100 ms to 662 Hz at 400 ms, 89 percent hard cut. The "narrow bells hunting harmonics" are not supported by the residual peak count (median 2 versus 1 for raw), and mono below 200 Hz holds only partly (side/mid -17 dB at 60 to 120 Hz) |
| Color | 66 | Confirmed | Short: 135 ms long, mostly natural or faded endings (20 percent hard cut), no single pitch (35 percent with a tail pitch), high resonance around 1.5 kHz, wide (side/mid -3.7 dB), even harmonics dominate (-1.6 dB) |
| Color zaag | 0 | No samples | Brief-only (D-172): a color kick with a zaag tail; hypothesis kept, see color and zaag |
| Tonal | 224 | Confirmed, refined | One of the two steadiest tails (with early hardstyle): AM 0.7 dB, FM 23 cents; harmonic-to-inharmonic 15.5 dB (raw 13.2); 640 ms tails; less clipped (crest 8.9 dB). "Rumblier bass" is not visible in the spectrum: the tail centroid is higher than raw (189 versus 143 Hz) because harmonics sustain |
| Klaplong / pingpong | 7 mix estimates (4 tracks, 151 hits) | Refined, weak (mix) | At 160 BPM, 3 of 7 estimates show their first secondary onset at 0.50 beat (187 ms), the 1/8 offset; two more show one at 0.32 and 0.88 beat and two none. The library supports the 1/8 too (of 237 full-kick secondary onsets with a BPM token, 101 fall between 0.35 and 0.65 beats); a 1/16 offset (0.25 beat) is not seen. Unlike raw (drop 45 percent), all 7 estimates show a tracked drop (first frame 4 to 16 semitones above the tail at 30 to 65 ms; 6 usable fits: time constant 29 ms, settle 84 ms). Tail F#1 (E1 to A#1 across tracks), hold through the beat in 5 of 7 estimates (the other two hold 0.58 and 0.59 beat). Caution: offbeat percussion locked to the beat also survives the average, so the retrigger level and pitch offset are not taken from mixes |
| Barrel | 3 mix estimates (1 track, 202 hits) | Refined, weak (one track) | Cleanest extraction (average residual -28 and -30 dB for the two large estimates), but the pitch track is sparse (39 percent of the tail frames accepted in the first one), so the tail note and the modulation depth are not reliable: version 9 reads F1 and F#1 for the two large estimates where version 7 read G#1 twice, and with it harmonic-to-inharmonic 5.5 dB (was 11.7; raw 13.2), 39 and 42 harmonics within 30 dB (was 12) and FM at 11 Hz with 1060 to 1280 cents (was 416). Both runs see no downward sweep (the first tracked frame reads below the tail: not interpreted) and a hold of the whole beat. The tail centroid falls from 327 Hz at 50 ms to 76 Hz at 200 ms, so a "bright tail end" is not seen in this track (the window ends at 356 ms and cannot show the end of a longer tail). The comb strength is the lowest of all styles (2.3, raw 4.8): no sign of a comb. Comb or tube resonator stays a hypothesis |

### Hardcore and uptempo family

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Gabber | 124 | Confirmed | Strongest odd-harmonic dominance in the library (+5.1 dB, near-square overdrive), mono (side/mid -45 dB), 909-like sweep (drop 91 percent, fitted start D#4, time constant 45 ms, settle 135 ms) |
| Hardcore (unspecified) | 203 | Confirmed | Drop 81 percent, settle 140 ms, mono (-47 dB), BPM 155 (80 tokens) |
| Millennium | 55 | Refined | The most mono style (side/mid -69 dB, 60 percent fully mono) with a short 365 ms tail and a low crest (3.1 dB against hardcore's 4.6: harder); "heavy reverb" is not visible as length or width |
| Frenchcore | 108 | Confirmed | BPM 200 (83 tokens), steady monotone tail (FM 29 cents, AM 0.9 dB), rich harmonics (39 within 30 dB versus 13.5 for uptempo), 89 percent hard cut |
| Uptempo (general) | 591 | Refined | Long 600 ms tails (413 ms hold), hard clipped (crest 5.8 dB), bright tails (centroid 453 Hz), strong tail modulation (AM 4.2 dB, FM 135 cents: as much AM as industrial, less FM). The tail notes are refuted: median G1, 63 percent between F1 and C2 and only 3 percent between D2 and A#2; the BPM claim rests on 5 tokens (all 200). The mainstream folder is a separate style (D-038) |
| Uptempo bounce | 64 | Confirmed | Tail AM 6.0 dB (33 percent index) at 6.4 Hz, which is a 1/8-note LFO at about 193 BPM; the hardest clipping in the library (crest 0.6 dB); wide even in the bass (side/mid -4 dB at 60 to 120 Hz), so the "mono sub" step is not universal |
| Uptempo zaag | 87 | Confirmed | Little sweep (drop 32 percent), bright tail (502 Hz), hard clipped (crest 2.6 dB), 4 residual resonance peaks; the bounce chain is weaker than bounce's (AM 4.5 dB against 6.0) and its rate is 9 percent higher (7.0 Hz against 6.4, inside the interquartile ranges of 5.2 to 12.4 and 4.7 to 13.3 Hz), so "lower" holds for depth and "shorter" shows only as a difference the spread of the rates cannot separate |
| Piep | 75 | Confirmed | Resonant punch around 1.2 kHz (strongest bell 1180 Hz, residual resonance 1.2 kHz, centroid 682 Hz at 100 ms), BPM 210 (5 tokens), crest 1.4 dB |
| Microwave | 30 | Refined | Very hard clipping (crest 1.2 dB), buzzy bright tail (centroid 837 Hz), slow pulsating modulation (AM 4.8 Hz, close to the 4 Hz floor of the search band, depth 2.8 dB; FM 92 cents at 8.1 Hz), long 1.15 s tails, wide (side/mid -3 dB at 60 to 120 Hz). The 2 to 3 kHz presence bell is refuted: 17 percent of microwave kicks have a residual peak in that band, about the corpus norm (0 to 39 percent per style); drop in 14 percent from 4 fits |
| Helicopter | 1 | Not judged (one kick) | One full kick (no secondary onset in it, which a one-shot cannot test); hypothesis kept |
| Krach | 4 mix estimates (3 tracks, 79 hits) | Refined, weak (mix, lowest quality) | BPM 150 to 169 (median 160). Tail F#1 and A1 in the 3 estimates with a tail pitch (median A1), holding most of the beat (hold 341 to 391 ms in 3 of 4, 241 ms in the fourth). The tail pitch is trackable from 35 to 50 ms in all 4 estimates and the first frame sits 19 semitones above the tail where a tail pitch exists, so the earlier reading (tail pitch only trackable 125 to 245 ms after the onset, as with a short knock) is not reproduced. The 5 to 40 ms sub-knock lane cannot be seen at all (nothing before 30 ms is tracked) and the "extremely long tail" is cut by the window. Tail AM 1 to 2 dB at 15 to 20 Hz in 3 estimates, 12.5 dB at 12 Hz in the fourth |
| Downtempo / slowtempo | 2 mix estimates (2 tracks, 99 hits) | Refined, weak (mix) | The two tracks run at 100 and 80 BPM, below the brief's 100 to 140. The tail holds 506 and 596 ms, 0.84 and 0.79 beats: the tail fills a fixed share of the beat, which supports tail length in beats (two estimates only). Tails E1 and G1; one is flat, the other starts 13 semitones above its tail at 40 ms (settle 130 ms). The library supports the same rule (useful length 1.1 beats at 150 to 165 BPM, 1.3 beats at 185 to 215 BPM and 1.8 beats above 215 BPM, without the mainstream one-shots, which run about 1.4 s up to 220 BPM and 1.1 s above it (20 kicks)) |
| Mainstream | 210 | Refuted | One library folder (private override, D-039 update). Intense and buzzy: momentary maximum -0.9 LUFS, crest 2.5 dB (hard clipped), 36.5 harmonics within 30 dB (uptempo 13.5), flat harmonic profile (2nd to 16th harmonic 13 to 25 dB below the fundamental; uptempo 17 to 31). Steady: AM 1.5 dB, FM 23 cents (uptempo 4.2 dB and 135 cents). "Very wide" is refuted: side/mid -28 dB at 60 to 120 Hz and -15 dB at 1 to 2 kHz, no wider than uptempo (-26 and -10). "Separated from uptempo and frenchcore mostly by BPM" is refuted too: the 210 tokens (190 to 240, median 200) match frenchcore's 200 and uptempo's 200, and lie above the brief's 165 to 180; the measured range is kept and flagged, the brief is unchanged. Tail F#1, 76 percent between F1 and C2, drop in 45 percent (10 semitones, settle 131 ms), long one-shots (1.4 s useful, 1.27 s hold, 86 percent hard cut) |
| Speedcore, terrorcore | 0 | Not judged (derived, D-039, not measured) | Hardcore targets rescaled from 155 BPM to 300 (x0.52) and 245 BPM (x0.63): time constant 24 and 29 ms, settle 73 and 90 ms, hold capped at one beat (200 and 245 ms). Hypothesis kept |
| Industrial hardcore | 0 | Not judged (derived, D-039, not measured) | Hardcore body, pitch and envelope with the industrial noise and modulation features (harmonic-to-inharmonic 8.1 dB, FM 257 cents), 150 to 200 BPM. Hypothesis kept |
| Crossbreed | 0 | No samples | Hypothesis kept |

### Adjacent

| Style | Files | Verdict | Evidence |
|---|---|---|---|
| Hard techno | 609 | Confirmed | Mono low end (side/mid -53 dB at 60 to 120 Hz), dark tail (centroid 69 Hz), drop 89 percent (fitted start E4, settle 162 ms), 588 loops |
| Reverse bass techno | 99 | Confirmed | Dark, mono techno kick with the reverse bass of its sibling: tail on F#1 (median MIDI note 30.0), tail centroid 97 Hz, roll-off 97 Hz, side/mid -37 dB at 60 to 120 Hz, 450 ms long, a median of 2 secondary onsets (reverse bass 1) and 63 percent hard cuts (reverse bass 98), loud (momentary maximum -5.3 LUFS, crest 5.3 dB), drop tracked in 52 percent |
| Schranz | 115 | Confirmed | Denser than hard techno (harmonic-to-inharmonic 9.3 dB against 10.7, 9 harmonics within 30 dB against 4, tail centroid 148 Hz against 69), drop 79 percent, 180 loops; the rumble part is not tested. Odd harmonics are not strong (+0.7 dB) |
| Jumpstyle | 21 | Confirmed | Clean 909 (harmonic-to-inharmonic 17.7 dB), secondary onsets in 67 percent (kick plus clap or bounce), 800 ms; few files |
| Hardtek | 7 mix estimates (3 tracks, 126 hits) | Refined, weak (mix), adjacent | BPM 180 to 200 (median 190). Flat tail on F#1 (drop tracked in 2 of 6 with a tail pitch), holding almost the whole beat in 4 of 7 estimates (median 306 ms of 316; the other three hold 191 to 241 ms, 0.60 to 0.80 beat). Tail centroid about 450 Hz, three times raw's 143 Hz, but spread from 112 to 2930 Hz over the estimates (the high ones partly hats: down-weighted) |
| Hardtekk | 0 | Refined, weak (hardtek data) | No separate source; flagged `"data_from": "hardtek"`, so it carries hardtek's verdict and numbers |

## MILESTONE 2: DSP blocks per style

Chosen from the measurements above and logged as D-035; revised where the re-run contradicted a choice, with the reasons in D-184. Common to all styles: a separate Punch layer and a Tail layer that holds the note (render and repitch), tail note range F1 to C2 following the key, tail length in beats, true-peak safety clipper, mono below the crossover (except where noted).

| Style | Punch | Tail and processing | Measured anchor |
|---|---|---|---|
| Euphoric | sine punch with a fast pitch envelope (about 10 semitones above the tail at 60 ms, settle about 130 ms), clean | flat repitched tail, EQ, 2 to 3 reprocess passes with soft distortion | drop 28 percent, settle 130 ms, harmonic-to-inharmonic 16.4 dB |
| Reverse bass | plain kick punch | saw or square bass, distortion then 250 to 400 Hz low-pass, retrigger on the offbeat | roll-off 76 Hz, secondary onsets 67 percent |
| Mid-intro, laser | sine with a long exponential pitch envelope (laser: tau about 98 ms, curvature 1, start about G5, settle 316 ms; mid-intro: tau 65 ms, settle 162 ms) | allpass disperser for laser bounce | laser drop 83 percent, settle 316 ms |
| Hardpsy | as euphoric | gated short notes from a pattern (retrigger) | secondary onsets 89 percent |
| Early hardstyle | sine punch | long clean tail, light saturation | harmonic-to-inharmonic 23.2 dB |
| Raw | sine punch with diode distortion and static flanger | triangle or sine tail, 400 to 500 Hz boost before distortion, growl band-pass lane 300 to 900 Hz, upward multiband, 3 to 5 reprocess passes | bells about 600 Hz, residual resonance about 730 Hz, odd harmonics +2.5 dB |
| Gated | distorted wide punch | pitched rumble on the key note (G1, as raw: 86 percent have a tail pitch), 100 percent wet reverb with gain lane, formant-lowered second reverb, hard clip, stereo widener above 250 Hz | side/mid -2 dB at 1 to 2 kHz, tail pitch 86 percent, settle 224 ms |
| Industrial | sine click plus club-kick rumble, wavefolder | static phaser hollowing, 300 Hz cut, two distortions, late rumble, noise-friendly chain | harmonic-to-inharmonic 8.1 dB, FM 257 cents |
| Kloenk | static saw punch, diode, bass flanger, ring mod | reverb tail of about 1.5 s whose high cut stays above the measured roll-off (2.1 kHz), inflator, soft clip, wide stereo | 1.5 s natural or faded tails, side about equal to mid, tail centroid 1.35 kHz |
| Zaag | no transient, saw or looped own render | hard distortion, bells kept from BRIEF 4 (15 to 20; the residual peak count of 2 does not support them), brightness rising over the tail | harmonics 20, centroid 253 to 662 Hz |
| Color | formant-shifted punch | allpass hollowing, resonator bank in a scale, short body (about 135 ms) with a faded ending | resonance 1.5 kHz, 135 ms |
| Tonal | sine punch | static phaser, half-sine shaper, resonator bank on the note, no modulation, soft clip only | AM 0.7 dB, FM 23 cents, crest 8.9 dB |
| Klaplong | punch retrigger at 1/8 with level and pitch offset (1/16 stays an option, not seen in the data); swept punch (about 7 semitones above the tail at 40 ms, tau about 29 ms, settle 84 ms) | raw tail holding the beat | secondary onsets at 0.5 beat in 3 of 7 mix estimates and in 101 of 237 library onsets |
| Barrel | hypothesis: tube resonator (a comb is not supported) plus bright tail end | flat tail on the note, rough (fast 11 to 14 Hz FM, depth not reliable) | one mix track, comb strength 2.3 |
| Gabber, hardcore | 909-style sine with a fast sweep (fitted start about D#4 to B4, tau about 44 to 45 ms, settle 135 to 140 ms) | square-ish overdrive, single layer, mono | odd harmonics +5.1 dB, drop 81 to 91 percent |
| Millennium | as gabber | reverb before distortion, fully mono | side/mid -69 dB, 60 percent fully mono |
| Frenchcore | punch from the same oscillator | EQ mids, distortion, resonant sub, 300 Hz cut, soft clips, monotone tail | FM 29 cents, harmonics 39 |
| Uptempo | sine sub plus osc lanes | EQ boost at the note (tail note range F1 to C2, not D2 to A#2), distortion, soft clip last, 3 to 4 reprocess passes, long tail in beats, tail AM and FM movement | crest 5.8 dB, 600 ms, AM 4.2 dB, FM 135 cents |
| Mainstream | sine punch on the note with a short sweep (drop in 45 percent, 10 semitones at 50 ms) | rich, hard-clipped steady tail, harmonic comb or resonator for the buzz, mono low end, narrow rather than wide, long hold | crest 2.5 dB, 36.5 harmonics, side/mid -21 dB |
| Uptempo bounce | as uptempo | 1/8 level LFO (about 6 dB), 2x square distortion, 2x soft clip, wide low end allowed | AM 6.0 dB at 6.4 Hz, crest 0.6 dB |
| Uptempo zaag, piep | as uptempo; piep adds a 1.2 kHz resonant layer (static phaser, octave osc) | hard distortion, peak hunting; zaag LFO depth about 5 dB | piep bell 1.2 kHz, crest 1.4 dB, zaag AM 4.5 dB |
| Microwave | as uptempo | slow (about 5 Hz) AM and FM movement on the tail (about 3 dB, 90 cents), very hard clipping, wide, no 2 to 3 kHz bell | AM 4.8 Hz, FM 92 cents, crest 1.2 dB |
| Krach | sub-knock lane (BRIEF 4, not testable: nothing before 30 ms is tracked) | long saw tail holding the beat | tail pitch from 35 to 50 ms in 4 of 4 mix estimates, swept start |
| Downtempo | as uptempo | tail length in beats (about 0.8 beat of hold at 80 to 100 BPM) | two mix tracks |
| Helicopter | punch retrigger (BRIEF 4) | unchanged | one sample |
| Speedcore, terrorcore | as gabber, time features rescaled from hardcore | square-ish overdrive, tail capped at one beat | derived |
| Industrial hardcore | as hardcore | industrial noise-friendly chain | derived |
| Hard techno, schranz | sine punch with a sweep (fitted start about E4 to D5, settle 146 to 162 ms) | send into a long reverb, distortion, low-pass, mono | side/mid -53 dB, drop 79 to 89 percent |
| Hardtek, hardtekk | plain punch | flat tail on the note holding the beat, bright distortion | three mix tracks |

<!-- auto:begin -->

## Generated tables and plots

### Pitch tracker agreement

| measure | all one-shots | full kicks |
|---|---|---|
| files with a fitted pitch envelope | 56% | 73% |
| files with a confident tail pitch | 70% | 86% |
| median share of tail frames where all voiced trackers agree (2+ voiced) | 0.95 | 0.97 |
| frame-weighted agreement (2+ voiced) | 0.77 | 0.83 |
| median share of tail frames accepted (consensus) | 0.47 | 0.71 |
| median share of tail frames where all three agree | 0.03 | 0.47 |
| files where the sweep extension added frames | 0% | 0% |
| median first tracked frame (ms after onset) | 60.00 | 65.00 |
| median pitch fit error (cents) | 24.55 | 28.93 |

### Style overview (medians of full kicks)

| style | full kicks | weighted | parts | loops | hard cut | tail note | tracked from ms | first frame above tail st | drop tracked | drop settle ms | length ms | tok ms | tail centroid Hz | odd/even dB | HNR dB | AM dB | FM c | side/mid 60-120 Hz dB | side/mid 1-2 kHz dB |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| hardstyle | 638 | 638 | 1701 | 57 | 47% | G1 | 45 | 7.8 | 64% | 153 | 380 | 8 | 202 | +0.2 | 11 | 2.5 | 89 | -33 | -13 |
| euphoric | 574 | 574 | 167 | 1 | 51% | A#1 | 105 | 0.4 | 28% | 130 | 635 | 12 | 146 | +1.8 | 16 | 1.2 | 39 | -30 | -7 |
| hardpsy | 132 | 132 | 130 | 21 | 78% | G1 | 40 | 15.4 | 87% | 155 | 390 | 9 | 129 | -0.9 | 10 | 6.1 | 136 | -39 | -4 |
| early_hardstyle | 92 | 92 | 286 | 0 | 30% | G1 | 58 | 6.3 | 63% | 121 | 827 | 8 | 75 | +5.0 | 23 | 0.8 | 15 | -31 | -19 |
| laser | 92 | 92 | 97 | 0 | 30% | G1 | 40 | 29.7 | 83% | 316 | 442 | 13 | 186 | -4.0 | 8 | 4.3 | 483 | -39 | -44 |
| reverse_bass | 85 | 85 | 125 | 0 | 98% | G1 | 40 | 14.1 | 92% | 140 | 390 | 8 | 149 | +0.9 | 16 | 1.2 | 89 | -37 | -6 |
| mid_intro | 32 | 32 | 107 | 3 | 94% | G#1 | 40 | 14.7 | 71% | 162 | 390 | 9 | 207 | +1.6 | 15 | 1.0 | 61 | -35 | -6 |
| raw | 1161 | 1161 | 1660 | 93 | 71% | G1 | 110 | 2.1 | 45% | 161 | 455 | 8 | 143 | +2.5 | 13 | 2.3 | 88 | -26 | -4 |
| industrial | 540 | 540 | 2274 | 101 | 57% | G1 | 115 | 4.1 | 54% | 213 | 520 | 9 | 207 | -0.1 | 8 | 4.3 | 257 | -23 | -4 |
| gated | 304 | 304 | 586 | 10 | 49% | G1 | 90 | 6.5 | 67% | 224 | 520 | 9 | 180 | -0.7 | 10 | 4.6 | 194 | -33 | -2 |
| tonal | 224 | 224 | 0 | 25 | 45% | F#1 | 110 | 2.4 | 48% | 176 | 640 | 9 | 189 | +2.5 | 16 | 0.7 | 23 | -35 | -7 |
| zaag | 123 | 123 | 212 | 0 | 89% | G1 | 68 | -0.0 | 8% | 125 | 390 | 5 | 301 | +1.5 | 17 | 0.7 | 56 | -17 | -8 |
| kloenk_pvc | 120 | 120 | 144 | 0 | 13% | D4 | 115 | -18.4 | 17% | 132 | 1545 | 10 | 1347 | -2.3 | 14 | 5.0 | 115 | -27 | 2 |
| color | 66 | 66 | 172 | 0 | 20% | A#1 | 45 | 3.3 | 57% | 93 | 135 | 21 | 1703 | -1.6 | 6 | 5.7 | 99 | -32 | -3 |
| mainstream | 210 | 210 | 0 | 0 | 86% | F#1 | 70 | 1.5 | 45% | 131 | 1355 | 9 | 473 | +1.1 | 15 | 1.5 | 23 | -28 | -15 |
| hardcore | 203 | 203 | 699 | 100 | 64% | G1 | 45 | 11.3 | 81% | 140 | 390 | 6 | 112 | +2.2 | 13 | 3.1 | 185 | -47 | -16 |
| gabber | 124 | 124 | 79 | 13 | 60% | G#1 | 40 | 12.4 | 91% | 135 | 427 | 7 | 84 | +5.1 | 17 | 1.3 | 47 | -45 | -26 |
| frenchcore | 108 | 108 | 11 | 1 | 89% | G1 | 55 | 7.8 | 70% | 130 | 438 | 6 | 345 | +0.6 | 15 | 0.9 | 29 | -34 | -15 |
| millennium | 55 | 55 | 30 | 0 | 73% | G#1 | 70 | 4.2 | 64% | 117 | 365 | 6 | 156 | +1.9 | 16 | 1.1 | 73 | -69 | -67 |
| uptempo | 591 | 591 | 522 | 100 | 41% | G1 | 50 | 3.9 | 52% | 139 | 600 | 5 | 453 | -0.2 | 12 | 4.2 | 135 | -26 | -10 |
| uptempo_zaag | 87 | 87 | 20 | 0 | 56% | G1 | 50 | 0.2 | 32% | 202 | 660 | 4 | 502 | +1.1 | 13 | 4.5 | 141 | -26 | -13 |
| piep | 75 | 75 | 92 | 0 | 80% | G1 | 80 | 0.2 | 33% | 173 | 1055 | 8 | 827 | +2.2 | 15 | 2.6 | 49 | -22 | -13 |
| uptempo_bounce | 64 | 64 | 42 | 0 | 62% | A#1 | 105 | -0.1 | 13% | 190 | 920 | 6 | 881 | -0.2 | 15 | 6.0 | 124 | -4 | -1 |
| microwave | 30 | 30 | 0 | 0 | 73% | F1 | 60 | 0.2 | 14% | 501 | 1152 | 3 | 837 | +2.9 | 13 | 2.8 | 92 | -3 | -2 |
| helicopter | 1 | 1 | 1 | 2 | 100% | G1 | 100 | 3.9 | 100% | n/a | 710 | 4 | 558 | +0.1 | 18 | 0.4 | 6 | -34 | -21 |
| hard_techno | 609 | 609 | 2719 | 588 | 50% | G1 | 35 | 14.8 | 89% | 162 | 375 | 7 | 69 | -1.4 | 11 | 3.2 | 111 | -53 | -14 |
| schranz | 115 | 115 | 192 | 180 | 80% | A1 | 45 | 10.6 | 79% | 146 | 400 | 8 | 148 | +0.7 | 9 | 5.3 | 204 | -34 | -6 |
| reverse_bass_techno | 99 | 99 | 142 | 0 | 63% | F#1 | 35 | 4.6 | 52% | 162 | 450 | 8 | 97 | -0.2 | 15 | 1.4 | 45 | -37 | -8 |
| jumpstyle | 21 | 21 | 39 | 0 | 76% | G#1 | 60 | 9.6 | 90% | 162 | 800 | 7 | 60 | -1.0 | 18 | 4.1 | 145 | -55 | -17 |

![Tail note, useful length and tail centroid per style](img/analysis/overview.png)

### Mix-extracted styles

Kick estimates from the drops of private song sources: beat-aligned synchronous averages (one per drop and tail note), accepted when the expected residual of the average is -12 dB or lower and at least 12 hits were averaged. They count at half weight; level, stereo, transient, beat-bounded length, gate and retrigger features are excluded and high-frequency features are down-weighted. Tracked-drop columns need at least 3 estimates with a tracked drop.

| style | tracks | drops | estimates | hits averaged | average residual dB | BPM | tail note | first frame above tail st | drop tracked | pitch drop st (tracked) | tau ms (tracked) | settle ms (tracked) | hold ms | tail centroid Hz |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| klaplong | 4 | 7 | 7 | 151 | -18.6 | 160 | F#1 | 7.4 | 100% | 40.4 | 29 | 84 | 361 | 282 |
| barrel | 1 | 2 | 3 | 202 | -27.8 | 160 | F1 | -1.8 | 0% | n/a | n/a | n/a | 356 | 506 |
| krach | 3 | 4 | 4 | 79 | -15.9 | 160 | A1 | 19.3 | 100% | 42.2 | 61 | 229 | 348 | 287 |
| downtempo | 2 | 2 | 2 | 99 | -19.2 | 90 | F1 | 6.5 | 50% | n/a | n/a | n/a | 551 | 475 |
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
| handcrafted | 26% | 46% |
| embedding | 24% | 46% |
| combined | 32% | 49% |
| chance | 18% | 39% |

K-means (10 clusters, combined space): family share per cluster, two largest styles.

| cluster | weighted files | adjacent | hardcore | hardstyle | rawstyle | uptempo | largest styles |
|---|---|---|---|---|---|---|---|
| 0 | 700 | 10% | 8% | 27% | 47% | 8% | raw 21%, euphoric 13% |
| 1 | 541 | 16% | 3% | 40% | 30% | 11% | raw 16%, hardpsy 14% |
| 2 | 931 | 4% | 7% | 36% | 46% | 7% | euphoric 29%, raw 22% |
| 3 | 307 | 0% | 8% | 15% | 42% | 35% | uptempo 21%, kloenk_pvc 15% |
| 4 | 548 | 3% | 0% | 51% | 29% | 17% | hardstyle 47%, uptempo 17% |
| 5 | 171 | 1% | 18% | 13% | 37% | 30% | industrial 30%, uptempo 28% |
| 6 | 597 | 56% | 7% | 20% | 8% | 9% | hard_techno 55%, hardstyle 15% |
| 7 | 517 | 14% | 27% | 25% | 12% | 22% | uptempo 20%, hardcore 10% |
| 8 | 1595 | 14% | 9% | 15% | 59% | 3% | raw 34%, industrial 10% |
| 9 | 667 | 1% | 28% | 11% | 32% | 28% | mainstream 23%, industrial 14% |

Likely mislabelled files (combined space: much closer to another style's centroid than to their own, margin above 1.0): 1667 of 6574. Share per style:

| style | share flagged |
|---|---|
| hardstyle | 72% |
| uptempo | 62% |
| kloenk_pvc | 43% |
| hard_techno | 33% |
| laser | 33% |
| hardcore | 28% |
| color | 24% |
| millennium | 24% |
| uptempo_zaag | 23% |
| industrial | 19% |
| schranz | 17% |
| reverse_bass_techno | 17% |

Strongest candidates (anonymised): ref_7628ba8521, ref_c2cd72a9ce, ref_1c99678b7f, ref_7848341fdc, ref_f78c9e02de, ref_26c356292a, ref_56db3475d8, ref_e2fcbd37a2, ref_cce52b6308, ref_52f790e149, ref_8f068c85bb, ref_6c17321a3f, ref_949a4e221a, ref_355f3d2b6c, ref_8e330190bd, ref_d06bda2aa3, ref_c60f8a5b25, ref_d94c90fabe, ref_11e33c0c42, ref_7c0f562efc.

Outliers within a style (distance to the style median above Q3 + 3 IQR of that style's distances): 36 of 6574. Farthest (anonymised): ref_20b7368d57, ref_f22c99f682, ref_523a4d1460, ref_63593a980d, ref_a8ece0e0e4, ref_7e289f7f55, ref_c9f99b399a, ref_53767b0a40, ref_237b7dff1b, ref_d2f4a0ae00, ref_e5538bbace, ref_fe53d1800c, ref_5650554c71, ref_dae261fb36, ref_d30ab5d2d4, ref_6805cce65d, ref_aeabff05c1, ref_2360fa9580, ref_a11e9740fe, ref_c4a560734a.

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
| tok length ms | 8.0 | 5.0 to 12.0 | 3.0 to 24.0 | 562 |
| tok contrast dB | 18.5 | 11.5 to 31.1 | 5.1 to 64.4 | 638 |
| punch/tail boundary ms | 78 | 22 to 212 | 14 to 406 | 638 |
| useful length ms | 380 | 120 to 655 | 70 to 2997 | 638 |
| gate hold ms | 195 | 60 to 400 | 30 to 1260 | 638 |
| gate release ms | 57 | 17 to 124 | 3 to 897 | 638 |
| pitch tracked from ms | 45 | 30 to 85 | 30 to 159 | 455 |
| first tracked frame above tail st | 7.8 | 0.7 to 15.7 | -0.4 to 39.3 | 424 |
| fitted start Hz (extrapolated to onset) | 307 | 130 to 1226 | 44 to 3863 | 359 |
| pitch end Hz | 46.6 | 41.2 to 54.8 | 31.4 to 397.9 | 359 |
| pitch time constant ms | 60 | 35 to 94 | 15 to 884 | 359 |
| pitch curvature | 1.00 | 1.00 to 1.64 | 1.00 to 3.00 | 359 |
| pitch settle ms (within 1 st) | 132 | 81 to 200 | 0 to 395 | 359 |
| pitch fit error cents | 13 | 5 to 93 | 2 to 442 | 359 |
| punch centroid Hz | 612 | 199 to 1507 | 90 to 2962 | 638 |
| tail centroid Hz | 202 | 88 to 1014 | 32 to 2086 | 638 |
| tail rolloff 85 % Hz | 218 | 83 to 1175 | 47 to 3627 | 638 |
| tail flatness | 0.000 | 0.000 to 0.002 | 0.000 to 0.010 | 638 |
| harmonic to inharmonic dB | 10.8 | 5.6 to 17.5 | 2.5 to 25.2 | 388 |
| odd/even harmonics dB | +0.2 | -2.4 to +3.5 | -8.6 to +7.6 | 388 |
| harmonics within 30 dB | 8 | 4 to 17 | 2 to 35 | 388 |
| strongest bell Hz | 586 | 389 to 943 | 197 to 3221 | 523 |
| strongest residual resonance Hz | 885 | 522 to 2136 | 228 to 8744 | 609 |
| comb cepstral strength | 4.5 | 3.5 to 6.4 | 2.6 to 19.5 | 631 |
| comb delay ms | 1.65 | 1.21 to 2.48 | 0.76 to 6.41 | 56 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 3.0 | 638 |
| tail AM rate Hz | 10.1 | 5.6 to 16.9 | 4.0 to 31.9 | 413 |
| tail AM depth dB | 2.5 | 0.9 to 5.8 | 0.1 to 18.0 | 413 |
| tail AM depth % | 14 | 5 to 32 | 0 to 78 | 413 |
| tail FM rate Hz | 11.3 | 6.7 to 16.9 | 4.0 to 55.2 | 322 |
| tail FM depth cents | 89 | 32 to 368 | 10 to 1056 | 322 |
| side/mid dB | -20.8 | -52.1 to -14.6 | -86.2 to -3.8 | 638 |
| side/mid 60 to 120 Hz dB | -33.2 | -57.6 to -22.2 | -120.0 to -7.2 | 638 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 159 | 25 to 20000 | 25 to 20000 | 638 |
| tail vs key token cents | +0 | -10 to +8 | -123 to +67 | 57 |

Pitch drop tracked in 64% of the full kicks (229 with a valid fit). Medians of those: tracked from 35 ms at 13.0 st above the tail, fitted start F4, time constant 59 ms, curvature 1.00, within 1 st of the tail after 153 ms.

Medoids: ref_a179358930, ref_86042d00a7, ref_1310f48516, ref_ef4b0d9821, ref_10669ff930. Outliers: 0.

#### euphoric

574 full kicks (574 weighted). Hypothesis: About 150 BPM, cleaner and warmer, softer front; sine or 909 source, EQ before distortion, resample, pitch the tail only.

![euphoric: tracked pitch curves and average spectrogram](img/analysis/euphoric.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.5 | -5.9 to -2.8 | -7.7 to -0.9 | 574 |
| true peak dBTP | 0.7 | -0.9 to 2.7 | -1.6 to 5.3 | 574 |
| true peak minus momentary dB | 5.5 | 4.5 to 6.5 | 2.7 to 8.3 | 574 |
| tok length ms | 11.5 | 8.0 to 14.0 | 2.0 to 17.1 | 428 |
| tok contrast dB | 10.7 | 5.3 to 17.4 | 2.0 to 19.8 | 574 |
| punch/tail boundary ms | 255 | 152 to 379 | 72 to 476 | 574 |
| useful length ms | 635 | 565 to 775 | 390 to 845 | 574 |
| gate hold ms | 450 | 400 to 550 | 385 to 770 | 574 |
| gate release ms | 131 | 20 to 166 | 5 to 297 | 574 |
| pitch tracked from ms | 105 | 65 to 130 | 31 to 155 | 573 |
| first tracked frame above tail st | 0.4 | -0.1 to 3.9 | -4.7 to 40.2 | 557 |
| fitted start Hz (extrapolated to onset) | 86 | 49 to 1812 | 29 to 3908 | 502 |
| pitch end Hz | 57.7 | 46.2 to 67.0 | 36.6 to 101.9 | 502 |
| pitch time constant ms | 75 | 35 to 249 | 20 to 1000 | 502 |
| pitch curvature | 1.00 | 1.00 to 1.39 | 1.00 to 3.00 | 502 |
| pitch settle ms (within 1 st) | 113 | 62 to 149 | 0 to 413 | 502 |
| pitch fit error cents | 12 | 6 to 74 | 3 to 280 | 502 |
| punch centroid Hz | 360 | 240 to 555 | 144 to 1028 | 574 |
| tail centroid Hz | 146 | 104 to 234 | 61 to 675 | 574 |
| tail rolloff 85 % Hz | 139 | 84 to 254 | 66 to 1179 | 574 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 574 |
| harmonic to inharmonic dB | 16.4 | 11.0 to 21.2 | 4.6 to 28.3 | 546 |
| odd/even harmonics dB | +1.8 | -0.5 to +4.2 | -4.3 to +8.5 | 546 |
| harmonics within 30 dB | 14 | 10 to 20 | 5 to 47 | 546 |
| strongest bell Hz | 401 | 250 to 556 | 184 to 989 | 574 |
| strongest residual resonance Hz | 644 | 397 to 1025 | 180 to 2687 | 565 |
| comb cepstral strength | 4.4 | 3.8 to 5.5 | 3.0 to 8.5 | 574 |
| comb delay ms | 14.15 | 6.93 to 16.81 | 1.18 to 18.43 | 13 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 3.0 | 574 |
| tail AM rate Hz | 7.8 | 5.5 to 13.1 | 4.0 to 23.8 | 545 |
| tail AM depth dB | 1.2 | 0.6 to 5.7 | 0.2 to 14.0 | 545 |
| tail AM depth % | 7 | 3 to 32 | 1 to 67 | 545 |
| tail FM rate Hz | 10.6 | 6.5 to 17.3 | 4.0 to 26.4 | 527 |
| tail FM depth cents | 39 | 16 to 192 | 7 to 1132 | 527 |
| side/mid dB | -18.8 | -23.2 to -15.1 | -32.7 to -11.1 | 574 |
| side/mid 60 to 120 Hz dB | -29.8 | -38.8 to -23.3 | -65.8 to -12.9 | 574 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 72 | 25 to 186 | 25 to 866 | 574 |
| tail vs key token cents | +1 | -10 to +13 | -60 to +209 | 260 |

Pitch drop tracked in 28% of the full kicks (140 with a valid fit). Medians of those: tracked from 55 ms at 10.3 st above the tail, fitted start E6, time constant 57 ms, curvature 1.71, within 1 st of the tail after 130 ms.

Medoids: ref_6b29485f74, ref_3b06872eca, ref_d8769c0b29, ref_1a56598a42, ref_4c5b2016ec. Outliers: 9.

#### hardpsy

132 full kicks (132 weighted). Hypothesis: Hardstyle tail in a psytrance 1/16 or triplet pattern, short gated notes.

![hardpsy: tracked pitch curves and average spectrogram](img/analysis/hardpsy.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -5.2 | -6.2 to -4.2 | -8.3 to -1.3 | 132 |
| true peak dBTP | 2.9 | 1.2 to 3.5 | -0.1 to 5.1 | 132 |
| true peak minus momentary dB | 7.9 | 6.8 to 9.2 | 3.4 to 11.0 | 132 |
| tok length ms | 9.0 | 6.5 to 14.0 | 4.0 to 27.0 | 128 |
| tok contrast dB | 24.2 | 17.5 to 45.2 | 9.2 to 63.1 | 132 |
| punch/tail boundary ms | 206 | 171 to 297 | 117 to 344 | 132 |
| useful length ms | 390 | 390 to 478 | 375 to 754 | 132 |
| gate hold ms | 375 | 365 to 390 | 346 to 435 | 132 |
| gate release ms | 13 | 5 to 39 | 3 to 262 | 132 |
| pitch tracked from ms | 40 | 35 to 70 | 30 to 125 | 131 |
| first tracked frame above tail st | 15.4 | 7.8 to 20.9 | -0.1 to 33.9 | 123 |
| fitted start Hz (extrapolated to onset) | 766 | 226 to 2659 | 118 to 3444 | 114 |
| pitch end Hz | 48.3 | 43.1 to 52.3 | 38.0 to 61.7 | 114 |
| pitch time constant ms | 44 | 35 to 70 | 21 to 93 | 114 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 114 |
| pitch settle ms (within 1 st) | 152 | 116 to 186 | 87 to 318 | 114 |
| pitch fit error cents | 168 | 26 to 242 | 8 to 304 | 114 |
| punch centroid Hz | 178 | 130 to 317 | 98 to 718 | 132 |
| tail centroid Hz | 129 | 101 to 190 | 62 to 535 | 131 |
| tail rolloff 85 % Hz | 100 | 76 to 159 | 64 to 501 | 131 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 131 |
| harmonic to inharmonic dB | 10.4 | 7.5 to 12.8 | 3.7 to 17.0 | 121 |
| odd/even harmonics dB | -0.9 | -4.4 to +1.3 | -7.4 to +4.6 | 121 |
| harmonics within 30 dB | 11 | 8 to 18 | 4 to 35 | 121 |
| strongest bell Hz | 602 | 355 to 1069 | 217 to 8690 | 131 |
| strongest residual resonance Hz | 688 | 404 to 1453 | 197 to 8254 | 126 |
| comb cepstral strength | 5.9 | 4.3 to 10.1 | 3.1 to 23.8 | 132 |
| comb delay ms | 4.07 | 1.87 to 11.30 | 1.06 to 23.98 | 11 |
| secondary onsets | 2.0 | 1.0 to 3.0 | 0.0 to 4.0 | 132 |
| tail AM rate Hz | 10.2 | 8.8 to 16.1 | 4.8 to 24.5 | 111 |
| tail AM depth dB | 6.1 | 2.6 to 11.7 | 1.1 to 36.3 | 111 |
| tail AM depth % | 34 | 15 to 59 | 6 to 97 | 111 |
| tail FM rate Hz | 14.2 | 9.7 to 18.5 | 5.2 to 22.0 | 103 |
| tail FM depth cents | 136 | 71 to 378 | 32 to 1067 | 103 |
| side/mid dB | -19.4 | -27.0 to -15.0 | -45.2 to -9.9 | 132 |
| side/mid 60 to 120 Hz dB | -38.6 | -48.5 to -30.4 | -74.2 to -21.8 | 132 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 183 | 118 to 339 | 25 to 20000 | 132 |
| tail vs key token cents | -11 | -33 to +12 | -84 to +96 | 43 |

Pitch drop tracked in 87% of the full kicks (99 with a valid fit). Medians of those: tracked from 35 ms at 17.4 st above the tail, fitted start G5, time constant 48 ms, curvature 1.00, within 1 st of the tail after 155 ms.

Medoids: ref_86ee8fcf87, ref_7e78db9f97, ref_bc4c47fc22, ref_909b955149, ref_0befd92078. Outliers: 0.

#### early_hardstyle

92 full kicks (92 weighted). Hypothesis: About 140 BPM, bouncier and minimal, less distortion.

![early_hardstyle: tracked pitch curves and average spectrogram](img/analysis/early_hardstyle.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -5.5 | -7.2 to -2.5 | -10.4 to -2.0 | 92 |
| true peak dBTP | 0.1 | -0.3 to 0.7 | -1.9 to 1.4 | 92 |
| true peak minus momentary dB | 5.3 | 3.3 to 6.8 | 2.3 to 9.1 | 92 |
| tok length ms | 8.0 | 4.0 to 16.0 | 3.0 to 22.0 | 73 |
| tok contrast dB | 12.1 | 8.7 to 20.4 | 4.2 to 56.9 | 92 |
| punch/tail boundary ms | 122 | 73 to 200 | 30 to 399 | 92 |
| useful length ms | 827 | 780 to 1818 | 602 to 2431 | 92 |
| gate hold ms | 650 | 487 to 890 | 333 to 1395 | 92 |
| gate release ms | 245 | 87 to 521 | 43 to 991 | 92 |
| pitch tracked from ms | 58 | 35 to 85 | 30 to 134 | 92 |
| first tracked frame above tail st | 6.3 | 1.2 to 14.1 | -0.1 to 19.2 | 92 |
| fitted start Hz (extrapolated to onset) | 220 | 110 to 1471 | 44 to 3288 | 90 |
| pitch end Hz | 48.4 | 45.2 to 51.2 | 41.2 to 55.4 | 90 |
| pitch time constant ms | 54 | 29 to 83 | 17 to 676 | 90 |
| pitch curvature | 1.00 | 1.00 to 1.46 | 1.00 to 3.00 | 90 |
| pitch settle ms (within 1 st) | 104 | 69 to 166 | 0 to 232 | 90 |
| pitch fit error cents | 8 | 4 to 16 | 3 to 29 | 90 |
| punch centroid Hz | 253 | 135 to 590 | 91 to 1173 | 92 |
| tail centroid Hz | 75 | 56 to 99 | 46 to 134 | 92 |
| tail rolloff 85 % Hz | 89 | 70 to 129 | 48 to 194 | 92 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.000 | 92 |
| harmonic to inharmonic dB | 23.2 | 16.6 to 27.8 | 9.5 to 32.9 | 92 |
| odd/even harmonics dB | +5.0 | -1.5 to +8.9 | -10.4 to +15.6 | 92 |
| harmonics within 30 dB | 6 | 4 to 8 | 2 to 21 | 92 |
| strongest bell Hz | 376 | 269 to 559 | 192 to 3936 | 92 |
| strongest residual resonance Hz | 583 | 410 to 949 | 252 to 4277 | 90 |
| comb cepstral strength | 5.9 | 4.2 to 8.9 | 3.0 to 15.2 | 92 |
| comb delay ms | 1.20 | 1.03 to 1.31 | 1.01 to 1.35 | 5 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 4.9 | 92 |
| tail AM rate Hz | 4.7 | 4.1 to 5.7 | 4.0 to 14.4 | 91 |
| tail AM depth dB | 0.8 | 0.5 to 1.4 | 0.2 to 3.4 | 91 |
| tail AM depth % | 5 | 3 to 8 | 1 to 20 | 91 |
| tail FM rate Hz | 9.6 | 5.0 to 15.2 | 4.0 to 18.5 | 91 |
| tail FM depth cents | 15 | 9 to 30 | 6 to 84 | 91 |
| side/mid dB | -45.2 | -56.1 to -24.8 | -96.7 to -15.3 | 92 |
| side/mid 60 to 120 Hz dB | -30.7 | -55.0 to -23.6 | -101.4 to -14.3 | 92 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 1976 | 25 to 20000 | 25 to 20000 | 92 |
| tail vs key token cents | -16 | -34 to -1 | -98 to +5 | 33 |

Pitch drop tracked in 63% of the full kicks (56 with a valid fit). Medians of those: tracked from 40 ms at 12.0 st above the tail, fitted start B3, time constant 52 ms, curvature 1.28, within 1 st of the tail after 121 ms.

Medoids: ref_915b2d7e7c, ref_8a1492b7db, ref_33abb631a8, ref_23b7c74b8c, ref_35bed903f3. Outliers: 0.

#### laser

92 full kicks (92 weighted). Hypothesis: Like mid-intro with a more linear pitch envelope; open pitch decay; allpass dispersion around 380 Hz.

![laser: tracked pitch curves and average spectrogram](img/analysis/laser.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -8.4 | -10.8 to -4.6 | -14.1 to 0.1 | 92 |
| true peak dBTP | 0.7 | 0.1 to 2.8 | -0.1 to 5.1 | 92 |
| true peak minus momentary dB | 9.3 | 5.8 to 12.1 | 3.4 to 15.8 | 92 |
| tok length ms | 13.0 | 8.0 to 21.0 | 4.5 to 29.4 | 61 |
| tok contrast dB | 17.8 | 4.5 to 41.8 | -0.5 to 59.8 | 92 |
| punch/tail boundary ms | 123 | 33 to 322 | 27 to 430 | 92 |
| useful length ms | 442 | 205 to 788 | 60 to 1525 | 92 |
| gate hold ms | 265 | 100 to 398 | 30 to 588 | 92 |
| gate release ms | 87 | 34 to 253 | 15 to 779 | 92 |
| pitch tracked from ms | 40 | 30 to 95 | 30 to 187 | 62 |
| first tracked frame above tail st | 29.7 | 8.3 to 34.8 | -3.1 to 46.5 | 54 |
| fitted start Hz (extrapolated to onset) | 562 | 354 to 1290 | 91 to 3159 | 40 |
| pitch end Hz | 40.4 | 36.6 to 52.8 | 30.4 to 254.9 | 40 |
| pitch time constant ms | 95 | 68 to 145 | 47 to 207 | 40 |
| pitch curvature | 1.00 | 1.00 to 1.55 | 0.69 to 3.00 | 40 |
| pitch settle ms (within 1 st) | 300 | 232 to 481 | 118 to 600 | 40 |
| pitch fit error cents | 44 | 17 to 146 | 5 to 388 | 40 |
| punch centroid Hz | 690 | 276 to 1866 | 99 to 5056 | 92 |
| tail centroid Hz | 186 | 61 to 1500 | 29 to 3744 | 92 |
| tail rolloff 85 % Hz | 221 | 81 to 2166 | 44 to 5927 | 92 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.011 | 92 |
| harmonic to inharmonic dB | 8.2 | 4.5 to 11.8 | 1.7 to 25.3 | 47 |
| odd/even harmonics dB | -4.0 | -11.0 to -0.3 | -18.0 to +8.3 | 47 |
| harmonics within 30 dB | 2 | 2 to 6 | 1 to 54 | 47 |
| strongest bell Hz | 619 | 479 to 1184 | 255 to 9063 | 74 |
| strongest residual resonance Hz | 952 | 469 to 2540 | 221 to 9713 | 92 |
| comb cepstral strength | 4.4 | 3.2 to 6.2 | 2.5 to 11.5 | 92 |
| comb delay ms | 4.73 | 1.83 to 9.35 | 1.02 to 22.36 | 11 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 92 |
| tail AM rate Hz | 13.4 | 7.1 to 18.3 | 4.1 to 29.7 | 64 |
| tail AM depth dB | 4.3 | 1.5 to 7.6 | 0.2 to 14.2 | 64 |
| tail AM depth % | 24 | 8 to 41 | 1 to 67 | 64 |
| tail FM rate Hz | 11.3 | 5.0 to 16.3 | 4.0 to 20.5 | 38 |
| tail FM depth cents | 483 | 234 to 699 | 23 to 989 | 38 |
| side/mid dB | -52.0 | -69.8 to -31.2 | -77.8 to -6.5 | 92 |
| side/mid 60 to 120 Hz dB | -39.3 | -76.8 to -32.1 | -118.5 to -19.5 | 92 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 20000 | 164 to 20000 | 25 to 20000 | 92 |
| tail vs key token cents | -69 | -69 to -69 | -69 to -69 | 1 |

Pitch drop tracked in 83% of the full kicks (34 with a valid fit). Medians of those: tracked from 38 ms at 30.2 st above the tail, fitted start G5, time constant 98 ms, curvature 1.00, within 1 st of the tail after 316 ms.

Medoids: ref_37d8d437f6, ref_5ee8b3a9f5, ref_2f6b9e8467, ref_236f6e599a, ref_ce9bd997f8. Outliers: 0.

#### reverse_bass

85 full kicks (85 weighted). Hypothesis: Kick on the beat, woofy offbeat bass; saw or square, low-pass 250 to 400 Hz, distortion before the filter, mono.

![reverse_bass: tracked pitch curves and average spectrogram](img/analysis/reverse_bass.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.9 | -4.8 to -3.2 | -6.2 to -1.6 | 85 |
| true peak dBTP | 2.6 | 1.5 to 3.4 | 0.3 to 4.9 | 85 |
| true peak minus momentary dB | 6.9 | 5.2 to 7.6 | 3.8 to 9.0 | 85 |
| tok length ms | 8.0 | 6.0 to 10.2 | 4.0 to 24.2 | 85 |
| tok contrast dB | 36.5 | 23.7 to 47.4 | 13.4 to 74.6 | 85 |
| punch/tail boundary ms | 192 | 143 to 229 | 91 to 369 | 85 |
| useful length ms | 390 | 390 to 390 | 390 to 464 | 85 |
| gate hold ms | 390 | 385 to 390 | 359 to 411 | 85 |
| gate release ms | 5 | 5 to 5 | 1 to 40 | 85 |
| pitch tracked from ms | 40 | 35 to 55 | 30 to 100 | 85 |
| first tracked frame above tail st | 14.1 | 9.9 to 17.2 | 0.2 to 22.0 | 83 |
| fitted start Hz (extrapolated to onset) | 183 | 139 to 449 | 68 to 3745 | 84 |
| pitch end Hz | 49.0 | 43.4 to 54.5 | 37.0 to 62.5 | 84 |
| pitch time constant ms | 71 | 49 to 89 | 21 to 119 | 84 |
| pitch curvature | 1.72 | 1.00 to 2.43 | 1.00 to 3.00 | 84 |
| pitch settle ms (within 1 st) | 138 | 106 to 179 | 82 to 289 | 84 |
| pitch fit error cents | 15 | 8 to 48 | 4 to 281 | 84 |
| punch centroid Hz | 143 | 114 to 201 | 80 to 373 | 85 |
| tail centroid Hz | 149 | 91 to 212 | 63 to 441 | 85 |
| tail rolloff 85 % Hz | 76 | 69 to 146 | 50 to 634 | 85 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 85 |
| harmonic to inharmonic dB | 15.5 | 12.6 to 17.8 | 6.3 to 21.2 | 83 |
| odd/even harmonics dB | +0.9 | -1.4 to +3.4 | -5.3 to +7.1 | 83 |
| harmonics within 30 dB | 14 | 8 to 20 | 5 to 32 | 83 |
| strongest bell Hz | 448 | 258 to 551 | 176 to 2660 | 82 |
| strongest residual resonance Hz | 721 | 442 to 1241 | 297 to 8874 | 83 |
| comb cepstral strength | 5.6 | 4.4 to 7.8 | 3.7 to 14.1 | 85 |
| comb delay ms | 1.41 | 1.06 to 10.93 | 0.76 to 20.39 | 4 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 4.0 | 85 |
| tail AM rate Hz | 8.8 | 7.6 to 11.5 | 5.6 to 17.1 | 76 |
| tail AM depth dB | 1.2 | 0.5 to 3.1 | 0.1 to 8.5 | 76 |
| tail AM depth % | 7 | 3 to 18 | 1 to 45 | 76 |
| tail FM rate Hz | 12.0 | 8.2 to 17.4 | 6.1 to 24.1 | 76 |
| tail FM depth cents | 89 | 45 to 186 | 19 to 450 | 76 |
| side/mid dB | -21.5 | -27.5 to -17.1 | -34.8 to -13.4 | 85 |
| side/mid 60 to 120 Hz dB | -37.2 | -47.8 to -26.8 | -60.3 to -20.5 | 85 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 179 | 97 to 250 | 25 to 699 | 85 |
| tail vs key token cents | +4 | -3 to +11 | -87 to +59 | 36 |

Pitch drop tracked in 92% of the full kicks (76 with a valid fit). Medians of those: tracked from 40 ms at 14.7 st above the tail, fitted start F#3, time constant 74 ms, curvature 1.81, within 1 st of the tail after 140 ms.

Medoids: ref_9f501dde69, ref_450adeaf78, ref_76ddbd7127, ref_b6dc009968, ref_04bbd7561a. Outliers: 0.

#### mid_intro

32 full kicks (32 weighted). Hypothesis: Punch only: sine through a very fast pitch envelope; some use a saw tail.

![mid_intro: tracked pitch curves and average spectrogram](img/analysis/mid_intro.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.1 | -4.7 to -3.2 | -5.3 to -2.0 | 32 |
| true peak dBTP | 3.3 | 2.1 to 4.1 | 0.9 to 5.4 | 32 |
| true peak minus momentary dB | 6.9 | 5.9 to 8.5 | 4.1 to 9.6 | 32 |
| tok length ms | 9.0 | 6.5 to 14.0 | 4.1 to 21.8 | 32 |
| tok contrast dB | 35.8 | 24.4 to 59.1 | 12.5 to 66.6 | 32 |
| punch/tail boundary ms | 161 | 100 to 229 | 56 to 360 | 32 |
| useful length ms | 390 | 390 to 390 | 390 to 1352 | 32 |
| gate hold ms | 385 | 375 to 390 | 346 to 408 | 32 |
| gate release ms | 5 | 3 to 10 | 1 to 672 | 32 |
| pitch tracked from ms | 40 | 35 to 52 | 30 to 98 | 32 |
| first tracked frame above tail st | 14.7 | 1.9 to 21.8 | -0.3 to 29.7 | 31 |
| fitted start Hz (extrapolated to onset) | 263 | 130 to 1101 | 33 to 3569 | 30 |
| pitch end Hz | 51.0 | 46.1 to 54.9 | 42.4 to 61.6 | 30 |
| pitch time constant ms | 59 | 30 to 70 | 10 to 107 | 30 |
| pitch curvature | 1.00 | 1.00 to 2.03 | 1.00 to 3.00 | 30 |
| pitch settle ms (within 1 st) | 150 | 68 to 180 | 0 to 256 | 30 |
| pitch fit error cents | 18 | 5 to 192 | 2 to 326 | 30 |
| punch centroid Hz | 245 | 170 to 350 | 86 to 500 | 32 |
| tail centroid Hz | 207 | 105 to 440 | 52 to 770 | 32 |
| tail rolloff 85 % Hz | 84 | 71 to 241 | 69 to 1198 | 32 |
| tail flatness | 0.001 | 0.000 to 0.002 | 0.000 to 0.005 | 32 |
| harmonic to inharmonic dB | 15.3 | 10.5 to 18.6 | 4.4 to 26.5 | 31 |
| odd/even harmonics dB | +1.6 | -1.2 to +3.8 | -6.4 to +9.0 | 31 |
| harmonics within 30 dB | 19 | 9 to 28 | 3 to 55 | 31 |
| strongest bell Hz | 537 | 424 to 902 | 177 to 4591 | 32 |
| strongest residual resonance Hz | 891 | 548 to 1635 | 247 to 6203 | 32 |
| comb cepstral strength | 5.2 | 4.5 to 7.8 | 3.5 to 14.8 | 32 |
| secondary onsets | 1.0 | 0.0 to 2.5 | 0.0 to 4.9 | 32 |
| tail AM rate Hz | 10.3 | 6.6 to 18.2 | 4.7 to 31.8 | 28 |
| tail AM depth dB | 1.0 | 0.5 to 3.4 | 0.2 to 9.8 | 28 |
| tail AM depth % | 6 | 3 to 19 | 1 to 51 | 28 |
| tail FM rate Hz | 11.8 | 6.5 to 18.8 | 4.7 to 23.5 | 28 |
| tail FM depth cents | 61 | 27 to 243 | 10 to 492 | 28 |
| side/mid dB | -20.1 | -25.3 to -16.8 | -30.6 to -11.9 | 32 |
| side/mid 60 to 120 Hz dB | -35.4 | -43.2 to -24.6 | -48.8 to -12.4 | 32 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 167 | 38 to 296 | 25 to 761 | 32 |
| tail vs key token cents | +3 | +0 to +7 | -6 to +10 | 6 |

Pitch drop tracked in 71% of the full kicks (21 with a valid fit). Medians of those: tracked from 35 ms at 19.6 st above the tail, fitted start D4, time constant 65 ms, curvature 1.00, within 1 st of the tail after 162 ms.

Medoids: ref_a763e48749, ref_8486ddaa01, ref_b2ec7973f7, ref_268244ca75, ref_353a28ddcb. Outliers: 0.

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
| tok length ms | 8.0 | 5.0 to 11.0 | 3.0 to 20.0 | 852 |
| tok contrast dB | 9.5 | 5.9 to 13.0 | 0.6 to 20.4 | 1160 |
| punch/tail boundary ms | 270 | 174 to 369 | 39 to 475 | 1161 |
| useful length ms | 455 | 395 to 756 | 385 to 2050 | 1161 |
| gate hold ms | 400 | 390 to 510 | 370 to 1142 | 1161 |
| gate release ms | 29 | 5 to 109 | 2 to 475 | 1161 |
| pitch tracked from ms | 110 | 55 to 145 | 30 to 221 | 1126 |
| first tracked frame above tail st | 2.1 | -0.0 to 9.3 | -5.6 to 43.2 | 983 |
| fitted start Hz (extrapolated to onset) | 250 | 54 to 2594 | 27 to 3529 | 832 |
| pitch end Hz | 49.4 | 44.2 to 55.0 | 39.6 to 146.5 | 832 |
| pitch time constant ms | 73 | 40 to 126 | 23 to 1000 | 832 |
| pitch curvature | 1.00 | 1.00 to 2.00 | 1.00 to 3.00 | 832 |
| pitch settle ms (within 1 st) | 146 | 100 to 207 | 0 to 398 | 832 |
| pitch fit error cents | 50 | 10 to 200 | 4 to 483 | 832 |
| punch centroid Hz | 475 | 286 to 821 | 147 to 1846 | 1160 |
| tail centroid Hz | 143 | 84 to 282 | 48 to 1420 | 1161 |
| tail rolloff 85 % Hz | 100 | 70 to 376 | 49 to 2190 | 1161 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.007 | 1161 |
| harmonic to inharmonic dB | 13.2 | 8.9 to 17.4 | 3.8 to 23.2 | 945 |
| odd/even harmonics dB | +2.5 | -0.8 to +6.2 | -6.6 to +11.4 | 945 |
| harmonics within 30 dB | 10 | 6 to 18 | 3 to 41 | 945 |
| strongest bell Hz | 602 | 414 to 931 | 209 to 2348 | 1150 |
| strongest residual resonance Hz | 732 | 486 to 1258 | 246 to 5576 | 1143 |
| comb cepstral strength | 4.8 | 3.8 to 6.6 | 2.9 to 13.7 | 1155 |
| comb delay ms | 1.84 | 1.31 to 3.26 | 0.99 to 15.28 | 79 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 3.0 | 1161 |
| tail AM rate Hz | 9.7 | 5.8 to 16.4 | 4.0 to 31.7 | 935 |
| tail AM depth dB | 2.3 | 0.8 to 5.9 | 0.2 to 14.6 | 935 |
| tail AM depth % | 13 | 5 to 32 | 1 to 69 | 935 |
| tail FM rate Hz | 12.7 | 7.5 to 17.9 | 4.4 to 27.2 | 808 |
| tail FM depth cents | 88 | 36 to 253 | 11 to 967 | 808 |
| side/mid dB | -16.2 | -20.9 to -12.5 | -36.2 to -5.9 | 1161 |
| side/mid 60 to 120 Hz dB | -25.7 | -35.5 to -17.3 | -50.8 to -5.2 | 1161 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 63 | 25 to 197 | 25 to 8306 | 1161 |
| tail vs key token cents | +3 | -8 to +21 | -52 to +280 | 143 |

Pitch drop tracked in 45% of the full kicks (359 with a valid fit). Medians of those: tracked from 55 ms at 12.1 st above the tail, fitted start F#5, time constant 77 ms, curvature 1.58, within 1 st of the tail after 161 ms.

Medoids: ref_fec007c50b, ref_65ef86c74f, ref_9c4030fdd3, ref_1d280bd5df, ref_03c1de3f20. Outliers: 0.

#### industrial

540 full kicks (540 weighted). Hypothesis: Mechanical, noisy, blunt punch and late rumble; static phaser and a 12 dB cut near 300 Hz (hollowing), two distortions, wavefolder.

![industrial: tracked pitch curves and average spectrogram](img/analysis/industrial.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.1 | -9.2 to -0.8 | -14.1 to 0.4 | 540 |
| true peak dBTP | 1.4 | -0.2 to 4.5 | -5.2 to 6.1 | 540 |
| true peak minus momentary dB | 5.7 | 4.0 to 7.2 | 2.3 to 14.1 | 540 |
| tok length ms | 9.0 | 6.0 to 13.0 | 3.0 to 21.1 | 369 |
| tok contrast dB | 8.3 | 5.0 to 14.1 | 1.5 to 48.5 | 540 |
| punch/tail boundary ms | 293 | 190 to 374 | 16 to 463 | 540 |
| useful length ms | 520 | 400 to 1495 | 85 to 3000 | 540 |
| gate hold ms | 400 | 380 to 657 | 45 to 2938 | 540 |
| gate release ms | 50 | 21 to 205 | 3 to 782 | 540 |
| pitch tracked from ms | 115 | 40 to 190 | 30 to 295 | 486 |
| first tracked frame above tail st | 4.1 | 0.1 to 13.7 | -8.7 to 45.0 | 400 |
| fitted start Hz (extrapolated to onset) | 680 | 76 to 2605 | 26 to 3961 | 316 |
| pitch end Hz | 48.0 | 42.5 to 55.1 | 35.4 to 99.2 | 316 |
| pitch time constant ms | 73 | 41 to 158 | 20 to 631 | 316 |
| pitch curvature | 1.00 | 1.00 to 2.08 | 1.00 to 3.00 | 316 |
| pitch settle ms (within 1 st) | 198 | 121 to 296 | 54 to 550 | 316 |
| pitch fit error cents | 198 | 47 to 362 | 4 to 604 | 316 |
| punch centroid Hz | 434 | 263 to 708 | 91 to 1312 | 540 |
| tail centroid Hz | 207 | 99 to 449 | 54 to 948 | 539 |
| tail rolloff 85 % Hz | 254 | 97 to 677 | 60 to 1414 | 539 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.004 | 539 |
| harmonic to inharmonic dB | 8.1 | 5.7 to 10.4 | 2.8 to 17.9 | 375 |
| odd/even harmonics dB | -0.1 | -2.9 to +2.1 | -7.8 to +6.7 | 375 |
| harmonics within 30 dB | 13 | 5 to 23 | 2 to 52 | 375 |
| strongest bell Hz | 622 | 449 to 1006 | 293 to 3893 | 511 |
| strongest residual resonance Hz | 788 | 469 to 1676 | 217 to 8078 | 532 |
| comb cepstral strength | 4.1 | 3.4 to 6.3 | 2.7 to 17.6 | 540 |
| comb delay ms | 2.09 | 1.44 to 3.67 | 0.81 to 13.99 | 58 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 7.0 | 540 |
| tail AM rate Hz | 10.8 | 5.5 to 18.5 | 4.0 to 32.6 | 415 |
| tail AM depth dB | 4.3 | 2.0 to 8.5 | 0.6 to 39.9 | 415 |
| tail AM depth % | 24 | 11 to 45 | 4 to 98 | 415 |
| tail FM rate Hz | 11.1 | 7.2 to 16.2 | 5.0 to 28.3 | 327 |
| tail FM depth cents | 257 | 94 to 421 | 20 to 1039 | 327 |
| side/mid dB | -12.2 | -24.0 to -6.7 | -62.0 to -3.1 | 540 |
| side/mid 60 to 120 Hz dB | -22.7 | -36.3 to -14.0 | -62.7 to -3.5 | 540 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 221 | 25 to 20000 | 540 |
| tail vs key token cents | -2 | -124 to +36 | -427 to +476 | 43 |

Pitch drop tracked in 54% of the full kicks (173 with a valid fit). Medians of those: tracked from 40 ms at 14.6 st above the tail, fitted start C#6, time constant 73 ms, curvature 1.00, within 1 st of the tail after 213 ms.

Medoids: ref_91ee55b35a, ref_d7b5cb4ff0, ref_20964d36a6, ref_6795b0f644, ref_0fa2f27f09. Outliers: 0.

#### gated

304 full kicks (304 weighted). Hypothesis: No pitched tail; rumble under a wide atonal punch with an abrupt cut; 100 % wet reverb gated by gain, hard clip.

![gated: tracked pitch curves and average spectrogram](img/analysis/gated.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.2 | -6.1 to -3.2 | -10.8 to -1.3 | 304 |
| true peak dBTP | 2.3 | 0.7 to 3.3 | -0.4 to 4.8 | 304 |
| true peak minus momentary dB | 6.8 | 5.3 to 8.1 | 4.0 to 10.0 | 304 |
| tok length ms | 9.0 | 6.0 to 14.0 | 3.3 to 22.0 | 256 |
| tok contrast dB | 11.2 | 8.3 to 14.9 | 3.8 to 31.8 | 304 |
| punch/tail boundary ms | 312 | 185 to 386 | 88 to 466 | 304 |
| useful length ms | 520 | 400 to 755 | 390 to 1550 | 304 |
| gate hold ms | 400 | 390 to 510 | 365 to 1344 | 304 |
| gate release ms | 49 | 5 to 132 | 3 to 836 | 304 |
| pitch tracked from ms | 90 | 50 to 135 | 30 to 198 | 297 |
| first tracked frame above tail st | 6.5 | 0.4 to 15.1 | -45.5 to 38.8 | 261 |
| fitted start Hz (extrapolated to onset) | 471 | 148 to 2472 | 37 to 3648 | 192 |
| pitch end Hz | 47.6 | 42.2 to 55.1 | 35.2 to 351.3 | 192 |
| pitch time constant ms | 83 | 45 to 122 | 25 to 487 | 192 |
| pitch curvature | 1.00 | 1.00 to 1.09 | 1.00 to 3.00 | 192 |
| pitch settle ms (within 1 st) | 222 | 154 to 344 | 104 to 1132 | 192 |
| pitch fit error cents | 185 | 56 to 328 | 6 to 1522 | 192 |
| punch centroid Hz | 298 | 181 to 453 | 99 to 1290 | 304 |
| tail centroid Hz | 180 | 88 to 492 | 55 to 1583 | 303 |
| tail rolloff 85 % Hz | 135 | 74 to 662 | 54 to 2243 | 303 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.003 | 303 |
| harmonic to inharmonic dB | 10.4 | 7.4 to 13.8 | 4.2 to 18.6 | 241 |
| odd/even harmonics dB | -0.7 | -3.3 to +1.9 | -11.5 to +7.2 | 241 |
| harmonics within 30 dB | 7 | 4 to 14 | 2 to 30 | 241 |
| strongest bell Hz | 701 | 471 to 998 | 259 to 2998 | 297 |
| strongest residual resonance Hz | 949 | 604 to 1594 | 293 to 6361 | 298 |
| comb cepstral strength | 4.2 | 3.4 to 5.4 | 2.6 to 11.0 | 293 |
| comb delay ms | 1.37 | 1.17 to 3.52 | 0.68 to 9.71 | 21 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 304 |
| tail AM rate Hz | 11.7 | 7.4 to 19.2 | 4.5 to 44.4 | 258 |
| tail AM depth dB | 4.6 | 1.8 to 7.0 | 0.4 to 14.6 | 258 |
| tail AM depth % | 26 | 10 to 38 | 2 to 69 | 258 |
| tail FM rate Hz | 13.6 | 8.3 to 17.4 | 4.7 to 71.7 | 222 |
| tail FM depth cents | 194 | 74 to 384 | 24 to 970 | 222 |
| side/mid dB | -16.9 | -22.6 to -10.7 | -120.0 to -3.9 | 304 |
| side/mid 60 to 120 Hz dB | -33.2 | -42.0 to -23.0 | -120.0 to -9.9 | 304 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 136 | 25 to 248 | 25 to 20000 | 304 |
| tail vs key token cents | -27 | -89 to +42 | -510 to +368 | 16 |

Pitch drop tracked in 67% of the full kicks (129 with a valid fit). Medians of those: tracked from 60 ms at 13.9 st above the tail, fitted start D#5, time constant 83 ms, curvature 1.00, within 1 st of the tail after 224 ms.

Medoids: ref_e6b81ca5dd, ref_364aff6c3c, ref_1aa1909ae2, ref_7fb9c2c5f9, ref_60d20b4ec1. Outliers: 0.

#### tonal

224 full kicks (224 weighted). Hypothesis: Tonality, less noise, rumblier bass: static phaser, sine and half-sine shapers, resonator bank tuned to the note.

![tonal: tracked pitch curves and average spectrogram](img/analysis/tonal.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -7.3 | -8.0 to -6.5 | -10.6 to -4.9 | 224 |
| true peak dBTP | 1.4 | 0.3 to 2.2 | 0.0 to 3.8 | 224 |
| true peak minus momentary dB | 8.9 | 7.9 to 9.6 | 6.1 to 11.1 | 224 |
| tok length ms | 9.0 | 6.0 to 12.0 | 2.5 to 18.0 | 199 |
| tok contrast dB | 12.9 | 10.4 to 15.3 | 7.2 to 21.6 | 224 |
| punch/tail boundary ms | 202 | 162 to 252 | 24 to 395 | 224 |
| useful length ms | 640 | 400 to 715 | 400 to 800 | 224 |
| gate hold ms | 505 | 400 to 575 | 395 to 686 | 224 |
| gate release ms | 54 | 5 to 96 | 5 to 130 | 224 |
| pitch tracked from ms | 110 | 50 to 154 | 30 to 185 | 223 |
| first tracked frame above tail st | 2.4 | 0.1 to 18.2 | -0.5 to 47.9 | 223 |
| fitted start Hz (extrapolated to onset) | 545 | 49 to 2530 | 22 to 3171 | 201 |
| pitch end Hz | 46.3 | 43.4 to 50.6 | 40.6 to 55.0 | 201 |
| pitch time constant ms | 83 | 44 to 124 | 28 to 1000 | 201 |
| pitch curvature | 1.00 | 1.00 to 3.00 | 1.00 to 3.00 | 201 |
| pitch settle ms (within 1 st) | 155 | 118 to 190 | 0 to 269 | 201 |
| pitch fit error cents | 16 | 7 to 113 | 1 to 355 | 201 |
| punch centroid Hz | 481 | 304 to 770 | 127 to 1392 | 224 |
| tail centroid Hz | 189 | 130 to 284 | 59 to 444 | 224 |
| tail rolloff 85 % Hz | 74 | 70 to 149 | 54 to 447 | 224 |
| tail flatness | 0.001 | 0.000 to 0.001 | 0.000 to 0.002 | 224 |
| harmonic to inharmonic dB | 15.5 | 12.3 to 19.9 | 8.8 to 29.5 | 223 |
| odd/even harmonics dB | +2.5 | +0.3 to +5.0 | -2.7 to +9.0 | 223 |
| harmonics within 30 dB | 7 | 4 to 16 | 3 to 32 | 223 |
| strongest bell Hz | 438 | 270 to 576 | 187 to 938 | 220 |
| strongest residual resonance Hz | 727 | 428 to 1103 | 228 to 2720 | 205 |
| comb cepstral strength | 4.8 | 4.1 to 6.1 | 3.3 to 11.1 | 224 |
| comb delay ms | 3.24 | 2.63 to 9.29 | 2.42 to 11.31 | 3 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 2.0 | 224 |
| tail AM rate Hz | 6.4 | 4.8 to 9.1 | 4.0 to 14.9 | 213 |
| tail AM depth dB | 0.7 | 0.4 to 2.0 | 0.1 to 6.1 | 213 |
| tail AM depth % | 4 | 2 to 12 | 1 to 34 | 213 |
| tail FM rate Hz | 12.4 | 6.0 to 16.7 | 4.1 to 20.8 | 212 |
| tail FM depth cents | 23 | 10 to 60 | 5 to 235 | 212 |
| side/mid dB | -19.6 | -24.9 to -17.4 | -62.4 to -13.0 | 224 |
| side/mid 60 to 120 Hz dB | -35.3 | -45.4 to -26.9 | -76.6 to -18.0 | 224 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 198 | 85 to 285 | 25 to 6885 | 224 |
| tail vs key token cents | +0 | -1 to +2 | -10 to +13 | 78 |

Pitch drop tracked in 48% of the full kicks (98 with a valid fit). Medians of those: tracked from 55 ms at 35.6 st above the tail, fitted start C6, time constant 92 ms, curvature 2.96, within 1 st of the tail after 176 ms.

Medoids: ref_fa0796a8be, ref_ed627b4e7c, ref_c7742f5ac0, ref_698fe10827, ref_6810d9fcc1. Outliers: 4.

#### zaag

123 full kicks (123 weighted). Hypothesis: Saturated saw tail, often no transient; saw or looped own render, hard distortion, 15 to 20 narrow bells hunting harmonics, mono below 200 Hz.

![zaag: tracked pitch curves and average spectrogram](img/analysis/zaag.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -2.3 | -3.2 to -1.6 | -9.1 to -0.1 | 123 |
| true peak dBTP | 2.2 | 1.6 to 3.4 | 0.8 to 4.9 | 123 |
| true peak minus momentary dB | 4.7 | 3.6 to 6.6 | 2.5 to 8.1 | 123 |
| tok length ms | 5.0 | 4.0 to 7.0 | 3.0 to 15.7 | 97 |
| tok contrast dB | 9.6 | 4.7 to 15.1 | 1.7 to 37.8 | 123 |
| punch/tail boundary ms | 169 | 56 to 268 | 19 to 379 | 123 |
| useful length ms | 390 | 390 to 400 | 390 to 750 | 123 |
| gate hold ms | 390 | 390 to 400 | 380 to 644 | 123 |
| gate release ms | 5 | 5 to 5 | 0 to 59 | 123 |
| pitch tracked from ms | 68 | 50 to 75 | 30 to 129 | 122 |
| first tracked frame above tail st | -0.0 | -0.3 to 0.4 | -2.2 to 5.0 | 120 |
| fitted start Hz (extrapolated to onset) | 49 | 37 to 63 | 22 to 3650 | 112 |
| pitch end Hz | 49.0 | 43.7 to 54.0 | 41.1 to 61.7 | 112 |
| pitch time constant ms | 43 | 26 to 81 | 12 to 1000 | 112 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 112 |
| pitch settle ms (within 1 st) | 43 | 0 to 72 | 0 to 160 | 112 |
| pitch fit error cents | 5 | 2 to 22 | 1 to 264 | 112 |
| punch centroid Hz | 351 | 223 to 557 | 163 to 1688 | 123 |
| tail centroid Hz | 301 | 180 to 489 | 122 to 1255 | 123 |
| tail rolloff 85 % Hz | 250 | 81 to 552 | 64 to 2034 | 123 |
| tail flatness | 0.004 | 0.002 to 0.007 | 0.001 to 0.021 | 123 |
| harmonic to inharmonic dB | 16.7 | 12.0 to 20.1 | 6.4 to 25.6 | 116 |
| odd/even harmonics dB | +1.5 | -1.0 to +3.9 | -4.5 to +9.9 | 116 |
| harmonics within 30 dB | 20 | 13 to 34 | 5 to 54 | 116 |
| strongest bell Hz | 547 | 418 to 720 | 190 to 3087 | 123 |
| strongest residual resonance Hz | 803 | 522 to 1242 | 251 to 3870 | 122 |
| comb cepstral strength | 5.4 | 4.5 to 7.0 | 3.1 to 13.3 | 122 |
| comb delay ms | 1.77 | 1.20 to 2.90 | 0.62 to 23.00 | 12 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 3.0 | 123 |
| tail AM rate Hz | 7.0 | 4.8 to 12.8 | 4.0 to 24.0 | 108 |
| tail AM depth dB | 0.7 | 0.3 to 1.8 | 0.1 to 6.4 | 108 |
| tail AM depth % | 4 | 2 to 10 | 1 to 35 | 108 |
| tail FM rate Hz | 13.8 | 7.1 to 18.2 | 4.2 to 22.1 | 106 |
| tail FM depth cents | 56 | 35 to 84 | 17 to 273 | 106 |
| side/mid dB | -19.8 | -28.0 to -13.2 | -32.4 to -8.5 | 123 |
| side/mid 60 to 120 Hz dB | -16.6 | -35.1 to -6.9 | -52.9 to -1.0 | 123 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 32 | 25 to 236 | 25 to 417 | 123 |
| tail vs key token cents | -0 | -3 to +2 | -19 to +30 | 41 |

Pitch drop tracked in 8% of the full kicks (7 with a valid fit). Medians of those: tracked from 55 ms at 6.1 st above the tail, fitted start D6, time constant 74 ms, curvature 3.00, within 1 st of the tail after 125 ms.

Medoids: ref_16cbcf2b34, ref_075fda6ec9, ref_4b0f14d29c, ref_d1d966e0be, ref_c2faf0c0b4. Outliers: 0.

#### kloenk_pvc

120 full kicks (120 weighted). Hypothesis: Monotone bassy plastic-pipe punch plus a gated rumble tail pitched to key; static saw punch, diode, bass flanger as filter, ring mod.

![kloenk_pvc: tracked pitch curves and average spectrogram](img/analysis/kloenk_pvc.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.5 | -7.9 to -2.7 | -9.5 to -1.1 | 120 |
| true peak dBTP | 4.2 | 3.6 to 4.8 | 2.7 to 5.6 | 120 |
| true peak minus momentary dB | 7.4 | 6.1 to 12.7 | 4.9 to 14.2 | 120 |
| tok length ms | 10.0 | 9.0 to 16.5 | 4.0 to 22.1 | 108 |
| tok contrast dB | 13.9 | 12.0 to 17.2 | 9.4 to 40.2 | 120 |
| punch/tail boundary ms | 284 | 46 to 457 | 21 to 499 | 120 |
| useful length ms | 1545 | 130 to 1550 | 90 to 1550 | 120 |
| gate hold ms | 410 | 55 to 1020 | 40 to 1310 | 120 |
| gate release ms | 179 | 61 to 379 | 37 to 871 | 120 |
| pitch tracked from ms | 115 | 59 to 160 | 31 to 213 | 93 |
| first tracked frame above tail st | -18.4 | -34.9 to 0.4 | -46.6 to 9.4 | 90 |
| fitted start Hz (extrapolated to onset) | 174 | 122 to 272 | 90 to 3258 | 65 |
| pitch end Hz | 252.6 | 53.6 to 354.2 | 33.8 to 593.0 | 65 |
| pitch time constant ms | 458 | 72 to 534 | 34 to 616 | 65 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 2.10 | 65 |
| pitch settle ms (within 1 st) | 1068 | 148 to 1314 | 42 to 1430 | 65 |
| pitch fit error cents | 799 | 40 to 1145 | 5 to 1689 | 65 |
| punch centroid Hz | 570 | 347 to 2753 | 214 to 4698 | 120 |
| tail centroid Hz | 1347 | 725 to 2002 | 107 to 3215 | 116 |
| tail rolloff 85 % Hz | 2104 | 859 to 3520 | 95 to 8333 | 116 |
| tail flatness | 0.001 | 0.000 to 0.003 | 0.000 to 0.013 | 116 |
| harmonic to inharmonic dB | 14.1 | 7.6 to 19.4 | 0.6 to 26.9 | 78 |
| odd/even harmonics dB | -2.3 | -5.4 to +0.7 | -11.3 to +5.7 | 78 |
| harmonics within 30 dB | 16 | 10 to 23 | 6 to 117 | 78 |
| strongest bell Hz | 694 | 469 to 926 | 347 to 1927 | 119 |
| strongest residual resonance Hz | 779 | 505 to 1254 | 330 to 2531 | 119 |
| comb cepstral strength | 3.6 | 2.9 to 5.2 | 2.2 to 11.4 | 115 |
| comb delay ms | 3.21 | 2.15 to 5.62 | 1.35 to 12.42 | 23 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 120 |
| tail AM rate Hz | 14.2 | 9.1 to 26.9 | 4.8 to 92.6 | 80 |
| tail AM depth dB | 5.0 | 3.8 to 6.7 | 1.5 to 9.6 | 80 |
| tail AM depth % | 28 | 21 to 37 | 9 to 50 | 80 |
| tail FM rate Hz | 27.1 | 12.3 to 73.3 | 5.7 to 112.8 | 70 |
| tail FM depth cents | 115 | 51 to 202 | 21 to 542 | 70 |
| side/mid dB | -3.8 | -6.0 to -1.9 | -23.6 to 0.4 | 120 |
| side/mid 60 to 120 Hz dB | -26.7 | -32.1 to -21.4 | -44.0 to -13.8 | 120 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 94 | 25 to 260 | 120 |

Pitch drop tracked in 17% of the full kicks (14 with a valid fit). Medians of those: tracked from 50 ms at 6.9 st above the tail, fitted start G#3, time constant 55 ms, curvature 1.48, within 1 st of the tail after 132 ms.

Medoids: ref_5b21072cfb, ref_ba2a92b347, ref_3805b176b7, ref_5faba86076, ref_a65514b7b5. Outliers: 0.

#### color

66 full kicks (66 weighted). Hypothesis: Gated kick with chord-like resonance: allpass hollowing, formant-shifted punch, tuned resonator bank on a scale, or vocoder.

![color: tracked pitch curves and average spectrogram](img/analysis/color.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -7.5 | -8.0 to -7.2 | -8.7 to -0.8 | 66 |
| true peak dBTP | 5.3 | 4.5 to 5.5 | 3.7 to 6.6 | 66 |
| true peak minus momentary dB | 12.9 | 12.1 to 13.4 | 4.7 to 15.3 | 66 |
| tok length ms | 21.0 | 19.0 to 22.0 | 8.0 to 29.0 | 63 |
| tok contrast dB | 19.0 | 15.0 to 22.7 | 9.1 to 31.3 | 66 |
| punch/tail boundary ms | 68 | 60 to 83 | 25 to 499 | 66 |
| useful length ms | 135 | 110 to 190 | 86 to 1545 | 66 |
| gate hold ms | 85 | 65 to 120 | 39 to 865 | 66 |
| gate release ms | 54 | 44 to 85 | 33 to 741 | 66 |
| pitch tracked from ms | 45 | 40 to 55 | 30 to 130 | 30 |
| first tracked frame above tail st | 3.3 | -37.0 to 12.1 | -50.7 to 41.5 | 23 |
| fitted start Hz (extrapolated to onset) | 153 | 129 to 220 | 87 to 589 | 18 |
| pitch end Hz | 48.8 | 45.8 to 234.7 | 42.8 to 473.9 | 18 |
| pitch time constant ms | 57 | 55 to 500 | 45 to 555 | 18 |
| pitch curvature | 1.91 | 1.00 to 2.52 | 1.00 to 3.00 | 18 |
| pitch settle ms (within 1 st) | 97 | 88 to 1243 | 79 to 1379 | 18 |
| pitch fit error cents | 9 | 3 to 2045 | 1 to 2216 | 18 |
| punch centroid Hz | 3770 | 2099 to 5110 | 144 to 6226 | 66 |
| tail centroid Hz | 1703 | 884 to 2688 | 29 to 4992 | 66 |
| tail rolloff 85 % Hz | 3121 | 1362 to 7509 | 26 to 11762 | 66 |
| tail flatness | 0.004 | 0.001 to 0.008 | 0.000 to 0.013 | 66 |
| harmonic to inharmonic dB | 6.4 | 0.7 to 13.2 | 0.2 to 16.2 | 21 |
| odd/even harmonics dB | -1.6 | -3.5 to +1.7 | -8.2 to +7.4 | 21 |
| harmonics within 30 dB | 11 | 8 to 136 | 3 to 156 | 21 |
| strongest bell Hz | 1172 | 851 to 1626 | 408 to 2102 | 61 |
| strongest residual resonance Hz | 1523 | 876 to 1792 | 684 to 5736 | 65 |
| comb cepstral strength | 4.1 | 3.3 to 5.0 | 2.4 to 7.9 | 62 |
| comb delay ms | 5.32 | 2.07 to 6.28 | 1.48 to 20.79 | 8 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 66 |
| tail AM rate Hz | 11.8 | 5.5 to 17.5 | 4.0 to 58.2 | 19 |
| tail AM depth dB | 5.7 | 2.0 to 6.4 | 0.9 to 9.2 | 19 |
| tail AM depth % | 32 | 12 to 35 | 5 to 48 | 19 |
| tail FM rate Hz | 13.8 | 5.5 to 104.3 | 4.2 to 119.0 | 13 |
| tail FM depth cents | 99 | 71 to 143 | 12 to 872 | 13 |
| side/mid dB | -3.7 | -6.4 to -1.2 | -61.4 to 0.8 | 66 |
| side/mid 60 to 120 Hz dB | -32.0 | -36.8 to -27.0 | -63.5 to -11.8 | 66 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 25 | 25 to 4700 | 66 |
| tail vs key token cents | +135 | +11 to +276 | -4 to +309 | 4 |

Pitch drop tracked in 57% of the full kicks (8 with a valid fit). Medians of those: tracked from 55 ms at 9.8 st above the tail, fitted start G#3, time constant 55 ms, curvature 2.15, within 1 st of the tail after 93 ms.

Medoids: ref_879f0507a5, ref_a4db25af90, ref_160eed89b6, ref_aa47d607c5, ref_c7dad61778. Outliers: 0.

#### klaplong

7 kick estimates from 7 drops of 4 private tracks (151 hits averaged; mix-extracted, half weight). Hypothesis: Loud punchy 1-2 rhythm: retrigger of the punch at a tempo-synced offset (start with 1/16 and 1/8), own level and pitch offset.

![klaplong: tracked pitch curves and average spectrogram](img/analysis/klaplong.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 158 | 114 to 183 | 93 to 201 | 7 |
| gate hold ms | 361 | 255 to 366 | 216 to 366 | 7 |
| pitch tracked from ms | 40 | 36 to 55 | 30 to 65 | 7 |
| first tracked frame above tail st | 7.4 | 6.7 to 10.1 | 4.4 to 16.0 | 7 |
| fitted start Hz (extrapolated to onset) | 660 | 122 to 2023 | 91 to 3274 | 6 |
| pitch end Hz | 48.1 | 41.4 to 54.7 | 40.9 to 54.8 | 6 |
| pitch time constant ms | 29 | 19 to 65 | 13 to 66 | 6 |
| pitch curvature | 1.00 | 1.00 to 2.29 | 1.00 to 3.00 | 6 |
| pitch settle ms (within 1 st) | 84 | 76 to 104 | 56 to 129 | 6 |
| pitch fit error cents | 92 | 8 to 291 | 6 to 357 | 6 |
| punch centroid Hz | 132 | 104 to 163 | 88 to 569 | 7 |
| tail centroid Hz | 282 | 142 to 656 | 129 to 756 | 7 |
| tail rolloff 85 % Hz | 287 | 94 to 885 | 88 to 1065 | 7 |
| tail flatness | 0.001 | 0.001 to 0.003 | 0.001 to 0.004 | 7 |
| harmonic to inharmonic dB | 6.9 | 6.1 to 11.6 | 2.4 to 12.1 | 7 |
| odd/even harmonics dB | -0.6 | -3.4 to +3.9 | -4.7 to +6.1 | 7 |
| harmonics within 30 dB | 12 | 10 to 19 | 5 to 31 | 7 |
| strongest bell Hz | 874 | 563 to 1584 | 281 to 1856 | 7 |
| strongest residual resonance Hz | 1049 | 879 to 1189 | 562 to 2297 | 7 |
| comb cepstral strength | 5.9 | 4.4 to 7.4 | 4.1 to 8.1 | 7 |
| tail AM rate Hz | 14.4 | 9.8 to 18.6 | 6.6 to 20.6 | 7 |
| tail AM depth dB | 3.0 | 1.0 to 7.6 | 0.2 to 12.0 | 7 |
| tail AM depth % | 17 | 6 to 41 | 1 to 60 | 7 |
| tail FM rate Hz | 12.5 | 10.3 to 14.8 | 6.5 to 15.4 | 7 |
| tail FM depth cents | 96 | 53 to 696 | 30 to 1389 | 7 |

Pitch drop tracked in 100% of the full kicks (6 with a valid fit). Medians of those: tracked from 40 ms at 7.3 st above the tail, fitted start C5, time constant 29 ms, curvature 1.00, within 1 st of the tail after 84 ms.

Medoids: mix_klaplong_3_d4_g1, mix_klaplong_3_d1_g1, mix_klaplong_1_d1_g1, mix_klaplong_1_d2_g1, mix_klaplong_4_d3_g1. Outliers: 0.

#### barrel

3 kick estimates from 2 drops of 1 private tracks (202 hits averaged; mix-extracted, half weight). Hypothesis: Deep barrel-like hits to metallic punches, very bright tail end; hypothesis: tube-like resonance (comb or resonator) plus a bright tail end.

No plots: 3 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 216 | 81 to 220 | 36 to 220 | 3 |
| gate hold ms | 356 | 352 to 356 | 351 to 356 | 3 |
| pitch tracked from ms | 105 | 105 to 172 | 105 to 195 | 3 |
| first tracked frame above tail st | -1.8 | -2.2 to -1.2 | -2.3 to -1.0 | 3 |
| fitted start Hz (extrapolated to onset) | 27 | 27 to 27 | 27 to 27 | 2 |
| pitch end Hz | 53.2 | 53.2 to 53.3 | 53.2 to 53.3 | 2 |
| pitch time constant ms | 88 | 87 to 89 | 87 to 89 | 2 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 1.00 | 2 |
| pitch settle ms (within 1 st) | 218 | 216 to 220 | 216 to 220 | 2 |
| pitch fit error cents | 310 | 306 to 313 | 306 to 313 | 2 |
| punch centroid Hz | 162 | 154 to 165 | 152 to 167 | 3 |
| tail centroid Hz | 506 | 377 to 510 | 334 to 512 | 3 |
| tail rolloff 85 % Hz | 761 | 521 to 798 | 441 to 810 | 3 |
| tail flatness | 0.002 | 0.002 to 0.002 | 0.002 to 0.002 | 3 |
| harmonic to inharmonic dB | 5.5 | 4.4 to 5.5 | 4.0 to 5.6 | 3 |
| odd/even harmonics dB | -0.8 | -1.9 to +0.2 | -2.3 to +0.6 | 3 |
| harmonics within 30 dB | 39 | 34 to 41 | 33 to 42 | 3 |
| strongest bell Hz | 466 | 466 to 471 | 466 to 472 | 3 |
| strongest residual resonance Hz | 322 | 322 to 432 | 322 to 469 | 3 |
| comb cepstral strength | 2.3 | 2.1 to 2.7 | 2.1 to 2.8 | 3 |
| tail AM rate Hz | 11.2 | 6.6 to 11.4 | 5.1 to 11.5 | 3 |
| tail AM depth dB | 4.4 | 4.0 to 14.2 | 3.9 to 17.4 | 3 |
| tail AM depth % | 25 | 23 to 63 | 22 to 76 | 3 |
| tail FM rate Hz | 10.9 | 6.3 to 11.1 | 4.8 to 11.2 | 3 |
| tail FM depth cents | 1056 | 838 to 1228 | 766 to 1285 | 3 |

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
| tok length ms | 9.0 | 6.0 to 13.0 | 2.0 to 22.0 | 110 |
| tok contrast dB | 5.9 | 3.4 to 8.7 | 0.2 to 22.3 | 210 |
| punch/tail boundary ms | 180 | 125 to 333 | 30 to 480 | 210 |
| useful length ms | 1355 | 1135 to 1660 | 735 to 2495 | 210 |
| gate hold ms | 1267 | 1005 to 1640 | 640 to 2470 | 210 |
| gate release ms | 9 | 3 to 40 | 1 to 151 | 210 |
| pitch tracked from ms | 70 | 45 to 100 | 30 to 155 | 210 |
| first tracked frame above tail st | 1.5 | 0.0 to 8.7 | -1.6 to 50.2 | 208 |
| fitted start Hz (extrapolated to onset) | 254 | 51 to 2625 | 31 to 3337 | 188 |
| pitch end Hz | 46.8 | 43.2 to 51.3 | 40.7 to 254.0 | 188 |
| pitch time constant ms | 71 | 32 to 141 | 16 to 1000 | 188 |
| pitch curvature | 1.00 | 1.00 to 2.31 | 1.00 to 3.00 | 188 |
| pitch settle ms (within 1 st) | 112 | 61 to 155 | 0 to 1095 | 188 |
| pitch fit error cents | 7 | 3 to 62 | 1 to 1954 | 188 |
| punch centroid Hz | 561 | 405 to 791 | 195 to 1257 | 210 |
| tail centroid Hz | 473 | 193 to 820 | 77 to 1316 | 210 |
| tail rolloff 85 % Hz | 723 | 249 to 1194 | 79 to 1738 | 210 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 210 |
| harmonic to inharmonic dB | 14.8 | 9.0 to 19.7 | 5.5 to 28.7 | 205 |
| odd/even harmonics dB | +1.1 | -0.5 to +4.0 | -3.0 to +14.0 | 205 |
| harmonics within 30 dB | 36 | 15 to 63 | 5 to 102 | 205 |
| strongest bell Hz | 577 | 408 to 865 | 195 to 1269 | 210 |
| strongest residual resonance Hz | 562 | 305 to 914 | 188 to 2384 | 208 |
| comb cepstral strength | 6.3 | 4.4 to 9.3 | 3.0 to 16.7 | 202 |
| comb delay ms | 1.33 | 0.96 to 3.12 | 0.91 to 10.82 | 10 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 8.0 | 210 |
| tail AM rate Hz | 4.6 | 4.1 to 7.8 | 4.0 to 46.7 | 205 |
| tail AM depth dB | 1.5 | 0.8 to 2.8 | 0.3 to 6.7 | 205 |
| tail AM depth % | 8 | 5 to 16 | 2 to 37 | 205 |
| tail FM rate Hz | 13.1 | 6.4 to 17.0 | 4.1 to 51.3 | 203 |
| tail FM depth cents | 23 | 10 to 65 | 4 to 200 | 203 |
| side/mid dB | -20.6 | -29.1 to -14.7 | -87.7 to -10.4 | 210 |
| side/mid 60 to 120 Hz dB | -27.7 | -39.2 to -20.1 | -118.6 to -12.7 | 210 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 32 | 25 to 851 | 25 to 20000 | 210 |
| tail vs key token cents | -4 | -18 to +1 | -48 to +192 | 79 |

Pitch drop tracked in 45% of the full kicks (85 with a valid fit). Medians of those: tracked from 50 ms at 10.3 st above the tail, fitted start D#6, time constant 70 ms, curvature 2.00, within 1 st of the tail after 131 ms.

Measured BPM (190 to 240, median 200, 210 kicks with a BPM) lies outside the BRIEF 4 range of 165 to 180. The measured range is kept; the brief is unchanged.

Medoids: ref_58900819d0, ref_826ec335da, ref_ce34d8b4ca, ref_5d6cf1b4bb, ref_eb48d0595d. Outliers: 0.

#### hardcore

203 full kicks (203 weighted). Hypothesis: 150 to 200 BPM family: overdriven 909-style kicks, distortion chains.

![hardcore: tracked pitch curves and average spectrogram](img/analysis/hardcore.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 6.5 | 4.0 to 12.0 | 3.0 to 24.0 | 146 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -1.4 to 39.1 | 203 |
| punch/tail boundary ms | 172 | 113 to 285 | 33 to 376 | 203 |
| useful length ms | 390 | 390 to 730 | 321 to 2984 | 203 |
| gate hold ms | 385 | 310 to 390 | 148 to 2876 | 203 |
| gate release ms | 10 | 3 to 160 | 1 to 430 | 203 |
| pitch tracked from ms | 45 | 35 to 90 | 30 to 200 | 197 |
| first tracked frame above tail st | 11.3 | 5.6 to 16.6 | -0.3 to 26.6 | 183 |
| fitted start Hz (extrapolated to onset) | 457 | 190 to 2228 | 47 to 3512 | 169 |
| pitch end Hz | 48.6 | 43.3 to 51.7 | 37.9 to 66.4 | 169 |
| pitch time constant ms | 45 | 33 to 65 | 21 to 157 | 169 |
| pitch curvature | 1.00 | 1.00 to 1.31 | 0.89 to 3.00 | 169 |
| pitch settle ms (within 1 st) | 141 | 110 to 185 | 64 to 305 | 169 |
| pitch fit error cents | 15 | 5 to 171 | 2 to 383 | 169 |
| punch centroid Hz | 229 | 144 to 448 | 84 to 1124 | 203 |
| tail centroid Hz | 112 | 60 to 308 | 45 to 1000 | 203 |
| tail rolloff 85 % Hz | 101 | 70 to 241 | 52 to 1447 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 12.6 | 7.2 to 19.6 | 3.6 to 27.7 | 180 |
| odd/even harmonics dB | +2.2 | -2.2 to +7.7 | -9.3 to +19.0 | 180 |
| harmonics within 30 dB | 8 | 4 to 16 | 1 to 38 | 180 |
| strongest bell Hz | 548 | 387 to 797 | 230 to 7442 | 197 |
| strongest residual resonance Hz | 686 | 413 to 1345 | 191 to 6696 | 196 |
| comb cepstral strength | 4.9 | 3.6 to 7.3 | 2.7 to 30.4 | 202 |
| comb delay ms | 1.96 | 1.37 to 4.99 | 0.82 to 11.63 | 13 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 9.6 | 6.2 to 16.0 | 4.1 to 29.7 | 185 |
| tail AM depth dB | 3.1 | 0.9 to 6.4 | 0.2 to 20.4 | 185 |
| tail AM depth % | 18 | 5 to 35 | 1 to 83 | 185 |
| tail FM rate Hz | 12.5 | 7.3 to 16.8 | 5.1 to 20.6 | 171 |
| tail FM depth cents | 185 | 66 to 426 | 9 to 1257 | 171 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.2 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -25 | -81 to -4 | -291 to +317 | 45 |

Pitch drop tracked in 81% of the full kicks (140 with a valid fit). Medians of those: tracked from 40 ms at 14.2 st above the tail, fitted start B4, time constant 44 ms, curvature 1.00, within 1 st of the tail after 140 ms.

Medoids: ref_f4602558a2, ref_78dcd1b7c7, ref_379f0618d2, ref_c75497128c, ref_bbcf79fbd2. Outliers: 0.

#### gabber

124 full kicks (124 weighted). Hypothesis: 909 overdriven to near square, mono, bouncy; long-decay 909 source pitched down, gain overdrive, single layer.

![gabber: tracked pitch curves and average spectrogram](img/analysis/gabber.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.6 | -6.8 to -3.2 | -12.7 to -0.9 | 124 |
| true peak dBTP | -0.0 | -0.2 to 0.4 | -4.6 to 1.6 | 124 |
| true peak minus momentary dB | 4.7 | 3.3 to 6.8 | 1.8 to 8.7 | 124 |
| tok length ms | 7.0 | 4.0 to 12.0 | 3.0 to 18.9 | 77 |
| tok contrast dB | 13.3 | 8.5 to 21.5 | 4.5 to 38.1 | 124 |
| punch/tail boundary ms | 167 | 110 to 280 | 34 to 454 | 124 |
| useful length ms | 427 | 375 to 730 | 365 to 3000 | 124 |
| gate hold ms | 375 | 337 to 485 | 206 to 2784 | 124 |
| gate release ms | 65 | 5 to 160 | 5 to 276 | 124 |
| pitch tracked from ms | 40 | 30 to 50 | 30 to 92 | 124 |
| first tracked frame above tail st | 12.4 | 7.8 to 16.4 | 1.0 to 21.6 | 115 |
| fitted start Hz (extrapolated to onset) | 309 | 150 to 1322 | 88 to 3294 | 114 |
| pitch end Hz | 50.8 | 47.0 to 54.8 | 39.7 to 64.2 | 114 |
| pitch time constant ms | 43 | 27 to 70 | 13 to 106 | 114 |
| pitch curvature | 1.00 | 1.00 to 1.40 | 0.93 to 2.32 | 114 |
| pitch settle ms (within 1 st) | 133 | 100 to 167 | 51 to 233 | 114 |
| pitch fit error cents | 8 | 5 to 65 | 2 to 470 | 114 |
| punch centroid Hz | 196 | 135 to 302 | 101 to 536 | 124 |
| tail centroid Hz | 84 | 65 to 114 | 48 to 400 | 124 |
| tail rolloff 85 % Hz | 77 | 70 to 126 | 48 to 587 | 124 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 124 |
| harmonic to inharmonic dB | 16.7 | 11.6 to 22.5 | 5.8 to 27.3 | 114 |
| odd/even harmonics dB | +5.1 | +1.0 to +10.0 | -7.3 to +16.3 | 114 |
| harmonics within 30 dB | 8 | 4 to 12 | 2 to 19 | 114 |
| strongest bell Hz | 498 | 319 to 754 | 198 to 1814 | 115 |
| strongest residual resonance Hz | 650 | 410 to 1131 | 176 to 5496 | 120 |
| comb cepstral strength | 6.7 | 4.4 to 13.4 | 3.1 to 89.6 | 124 |
| comb delay ms | 2.24 | 1.28 to 5.78 | 0.96 to 10.74 | 18 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 7.0 | 124 |
| tail AM rate Hz | 7.5 | 5.6 to 12.3 | 4.8 to 23.1 | 116 |
| tail AM depth dB | 1.3 | 0.5 to 7.4 | 0.1 to 37.5 | 116 |
| tail AM depth % | 8 | 3 to 40 | 0 to 97 | 116 |
| tail FM rate Hz | 13.2 | 6.6 to 18.6 | 4.1 to 21.9 | 108 |
| tail FM depth cents | 47 | 25 to 222 | 10 to 875 | 108 |
| side/mid dB | -38.6 | -56.6 to -29.4 | -120.0 to -13.7 | 124 |
| side/mid 60 to 120 Hz dB | -45.4 | -69.7 to -33.2 | -120.0 to -20.0 | 124 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 3272 | 117 to 20000 | 25 to 20000 | 124 |
| tail vs key token cents | -12 | -50 to +7 | -194 to +184 | 43 |

Pitch drop tracked in 91% of the full kicks (98 with a valid fit). Medians of those: tracked from 38 ms at 12.8 st above the tail, fitted start D#4, time constant 45 ms, curvature 1.00, within 1 st of the tail after 135 ms.

Medoids: ref_1e2b0bdc5f, ref_5fde29744f, ref_37ac00c73f, ref_0819d45f0c, ref_8f4f881c89. Outliers: 2.

#### frenchcore

108 full kicks (108 weighted). Hypothesis: About 200 BPM, half punch half bass, fully distorted buzzy monotone tail; resonant sub, cut near 300 Hz, soft clips.

![frenchcore: tracked pitch curves and average spectrogram](img/analysis/frenchcore.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.7 | -6.7 to -2.9 | -13.7 to -0.7 | 108 |
| true peak dBTP | 0.7 | 0.1 to 3.0 | -3.6 to 4.1 | 108 |
| true peak minus momentary dB | 5.0 | 4.0 to 8.3 | 3.3 to 12.5 | 108 |
| tok length ms | 6.0 | 4.0 to 10.0 | 3.0 to 15.0 | 95 |
| tok contrast dB | 10.0 | 8.3 to 15.6 | 2.4 to 32.0 | 108 |
| punch/tail boundary ms | 155 | 121 to 181 | 30 to 419 | 108 |
| useful length ms | 438 | 340 to 718 | 258 to 3000 | 108 |
| gate hold ms | 410 | 328 to 608 | 243 to 1218 | 108 |
| gate release ms | 11 | 5 to 20 | 2 to 1770 | 108 |
| pitch tracked from ms | 55 | 30 to 95 | 30 to 177 | 103 |
| first tracked frame above tail st | 7.8 | 2.0 to 20.5 | -0.3 to 45.9 | 103 |
| fitted start Hz (extrapolated to onset) | 362 | 126 to 1719 | 43 to 3666 | 94 |
| pitch end Hz | 46.6 | 43.0 to 54.3 | 32.4 to 65.4 | 94 |
| pitch time constant ms | 64 | 48 to 87 | 23 to 394 | 94 |
| pitch curvature | 1.77 | 1.00 to 2.81 | 1.00 to 3.00 | 94 |
| pitch settle ms (within 1 st) | 128 | 93 to 153 | 0 to 247 | 94 |
| pitch fit error cents | 9 | 4 to 125 | 1 to 284 | 94 |
| punch centroid Hz | 365 | 284 to 520 | 203 to 1677 | 108 |
| tail centroid Hz | 345 | 230 to 494 | 80 to 1473 | 108 |
| tail rolloff 85 % Hz | 375 | 228 to 597 | 89 to 2222 | 108 |
| tail flatness | 0.001 | 0.000 to 0.005 | 0.000 to 0.009 | 108 |
| harmonic to inharmonic dB | 14.9 | 10.0 to 18.6 | 1.8 to 24.4 | 103 |
| odd/even harmonics dB | +0.6 | -1.6 to +2.4 | -6.0 to +13.5 | 103 |
| harmonics within 30 dB | 39 | 24 to 54 | 6 to 80 | 103 |
| strongest bell Hz | 479 | 334 to 762 | 190 to 1747 | 104 |
| strongest residual resonance Hz | 650 | 440 to 1254 | 216 to 4938 | 106 |
| comb cepstral strength | 5.7 | 4.1 to 8.3 | 3.2 to 17.3 | 108 |
| comb delay ms | 2.25 | 1.77 to 3.55 | 1.15 to 5.63 | 11 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 4.0 | 108 |
| tail AM rate Hz | 6.9 | 4.4 to 9.5 | 4.0 to 18.6 | 99 |
| tail AM depth dB | 0.9 | 0.5 to 2.0 | 0.3 to 6.2 | 99 |
| tail AM depth % | 5 | 3 to 11 | 1 to 34 | 99 |
| tail FM rate Hz | 15.8 | 8.1 to 18.4 | 4.4 to 26.2 | 93 |
| tail FM depth cents | 29 | 14 to 90 | 6 to 250 | 93 |
| side/mid dB | -23.5 | -33.2 to -18.5 | -120.0 to -6.9 | 108 |
| side/mid 60 to 120 Hz dB | -34.2 | -51.0 to -20.8 | -120.0 to -7.5 | 108 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 238 | 32 to 2749 | 25 to 20000 | 108 |
| tail vs key token cents | -2 | -2 to -1 | -2 to -1 | 2 |

Pitch drop tracked in 70% of the full kicks (69 with a valid fit). Medians of those: tracked from 40 ms at 16.1 st above the tail, fitted start D5, time constant 59 ms, curvature 2.01, within 1 st of the tail after 130 ms.

Medoids: ref_af8f197bb1, ref_09ebbdfe4b, ref_68665aaca2, ref_cefa03a6c1, ref_99885edfe3. Outliers: 0.

#### millennium

55 full kicks (55 weighted). Hypothesis: Distorted with heavy reverb, harder and more defined; EQ boosts then distortion, reverb as part of the kick.

![millennium: tracked pitch curves and average spectrogram](img/analysis/millennium.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -3.0 | -6.3 to -1.0 | -15.8 to -0.2 | 55 |
| true peak dBTP | 0.3 | -0.1 to 1.2 | -6.7 to 1.2 | 55 |
| true peak minus momentary dB | 3.1 | 1.9 to 6.6 | 1.1 to 10.8 | 55 |
| tok length ms | 6.0 | 4.0 to 9.8 | 2.0 to 16.1 | 39 |
| tok contrast dB | 9.0 | 6.2 to 15.1 | 3.0 to 41.3 | 55 |
| punch/tail boundary ms | 225 | 108 to 328 | 63 to 355 | 55 |
| useful length ms | 365 | 365 to 625 | 365 to 3000 | 55 |
| gate hold ms | 365 | 365 to 390 | 360 to 3000 | 55 |
| gate release ms | 5 | 5 to 90 | 5 to 163 | 55 |
| pitch tracked from ms | 70 | 45 to 105 | 30 to 135 | 55 |
| first tracked frame above tail st | 4.2 | 1.0 to 8.3 | -0.3 to 25.6 | 55 |
| fitted start Hz (extrapolated to onset) | 743 | 118 to 2060 | 49 to 3722 | 50 |
| pitch end Hz | 52.1 | 49.0 to 56.9 | 43.7 to 62.9 | 50 |
| pitch time constant ms | 35 | 25 to 60 | 12 to 330 | 50 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 50 |
| pitch settle ms (within 1 st) | 104 | 84 to 144 | 0 to 244 | 50 |
| pitch fit error cents | 10 | 4 to 27 | 1 to 325 | 50 |
| punch centroid Hz | 316 | 219 to 415 | 88 to 722 | 55 |
| tail centroid Hz | 156 | 115 to 226 | 64 to 384 | 55 |
| tail rolloff 85 % Hz | 188 | 104 to 366 | 70 to 674 | 55 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 55 |
| harmonic to inharmonic dB | 16.2 | 11.9 to 21.6 | 6.3 to 25.9 | 54 |
| odd/even harmonics dB | +1.9 | -0.2 to +5.8 | -7.9 to +22.0 | 54 |
| harmonics within 30 dB | 18 | 6 to 23 | 3 to 48 | 54 |
| strongest bell Hz | 504 | 328 to 621 | 188 to 2346 | 54 |
| strongest residual resonance Hz | 832 | 565 to 1499 | 260 to 7679 | 53 |
| comb cepstral strength | 7.5 | 5.3 to 9.1 | 3.6 to 17.8 | 55 |
| comb delay ms | 1.64 | 1.46 to 8.09 | 1.10 to 9.60 | 7 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 9.0 | 55 |
| tail AM rate Hz | 6.6 | 5.5 to 9.2 | 4.4 to 21.8 | 50 |
| tail AM depth dB | 1.1 | 0.2 to 7.7 | 0.0 to 39.9 | 50 |
| tail AM depth % | 6 | 1 to 41 | 0 to 98 | 50 |
| tail FM rate Hz | 9.1 | 5.5 to 16.5 | 5.1 to 21.4 | 50 |
| tail FM depth cents | 73 | 31 to 299 | 12 to 1260 | 50 |
| side/mid dB | -72.5 | -92.4 to -26.6 | -115.6 to -18.8 | 55 |
| side/mid 60 to 120 Hz dB | -69.3 | -92.5 to -38.0 | -119.0 to -21.7 | 55 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 20000 | 475 to 20000 | 25 to 20000 | 55 |
| tail vs key token cents | +0 | -16 to +2 | -252 to +6 | 14 |

Pitch drop tracked in 64% of the full kicks (33 with a valid fit). Medians of those: tracked from 50 ms at 7.5 st above the tail, fitted start A#5, time constant 35 ms, curvature 1.00, within 1 st of the tail after 117 ms.

Medoids: ref_3ae5bde85b, ref_5fc060b285, ref_f74287e9c7, ref_ffd59874f3, ref_28f27d7c65. Outliers: 0.

#### crossbreed

No samples. Hypothesis kept from BRIEF 4: About 175 BPM: hard distorted kick over DnB, strict sub ownership; industrial hardcore design.

#### industrial_hardcore

Derived: body, pitch and envelope from hardcore (203 library kicks); harmonic, noise, modulation and resonance features from industrial (540). Not measured. Hypothesis: Gabber kick plus industrial noise textures; see industrial.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 6.5 | 4.0 to 12.0 | 3.0 to 24.0 | 146 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -1.4 to 39.1 | 203 |
| punch/tail boundary ms | 172 | 113 to 285 | 33 to 376 | 203 |
| useful length ms | 390 | 390 to 730 | 321 to 2984 | 203 |
| gate hold ms | 385 | 310 to 390 | 148 to 2876 | 203 |
| gate release ms | 10 | 3 to 160 | 1 to 430 | 203 |
| pitch tracked from ms | 45 | 35 to 90 | 30 to 200 | 197 |
| first tracked frame above tail st | 11.3 | 5.6 to 16.6 | -0.3 to 26.6 | 183 |
| fitted start Hz (extrapolated to onset) | 457 | 190 to 2228 | 47 to 3512 | 169 |
| pitch end Hz | 48.6 | 43.3 to 51.7 | 37.9 to 66.4 | 169 |
| pitch time constant ms | 45 | 33 to 65 | 21 to 157 | 169 |
| pitch curvature | 1.00 | 1.00 to 1.31 | 0.89 to 3.00 | 169 |
| pitch settle ms (within 1 st) | 141 | 110 to 185 | 64 to 305 | 169 |
| pitch fit error cents | 15 | 5 to 171 | 2 to 383 | 169 |
| punch centroid Hz | 229 | 144 to 448 | 84 to 1124 | 203 |
| tail centroid Hz | 207 | 99 to 449 | 54 to 948 | 539 |
| tail rolloff 85 % Hz | 254 | 97 to 677 | 60 to 1414 | 539 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.004 | 539 |
| harmonic to inharmonic dB | 8.1 | 5.7 to 10.4 | 2.8 to 17.9 | 375 |
| odd/even harmonics dB | -0.1 | -2.9 to +2.1 | -7.8 to +6.7 | 375 |
| harmonics within 30 dB | 13 | 5 to 23 | 2 to 52 | 375 |
| strongest bell Hz | 622 | 449 to 1006 | 293 to 3893 | 511 |
| strongest residual resonance Hz | 788 | 469 to 1676 | 217 to 8078 | 532 |
| comb cepstral strength | 4.1 | 3.4 to 6.3 | 2.7 to 17.6 | 540 |
| comb delay ms | 2.09 | 1.44 to 3.67 | 0.81 to 13.99 | 58 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 10.8 | 5.5 to 18.5 | 4.0 to 32.6 | 415 |
| tail AM depth dB | 4.3 | 2.0 to 8.5 | 0.6 to 39.9 | 415 |
| tail AM depth % | 24 | 11 to 45 | 4 to 98 | 415 |
| tail FM rate Hz | 11.1 | 7.2 to 16.2 | 5.0 to 28.3 | 327 |
| tail FM depth cents | 257 | 94 to 421 | 20 to 1039 | 327 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.2 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -25 | -81 to -4 | -291 to +317 | 45 |

#### speedcore

Derived from hardcore (203 library kicks) by tempo rescaling: time features and curve time axes x0.517, lengths clamped to one beat (200 ms). Not measured. Hypothesis: About 300 BPM: near-square overdrive, rolls become buzz.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 6.5 | 4.0 to 12.0 | 3.0 to 24.0 | 146 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -1.4 to 39.1 | 203 |
| punch/tail boundary ms | 89 | 58 to 147 | 17 to 194 | 203 |
| useful length ms | 200 | 200 to 200 | 166 to 200 | 203 |
| gate hold ms | 199 | 160 to 200 | 76 to 200 | 203 |
| gate release ms | 5 | 1 to 82 | 1 to 222 | 203 |
| pitch tracked from ms | 45 | 35 to 90 | 30 to 200 | 197 |
| first tracked frame above tail st | 11.3 | 5.6 to 16.6 | -0.3 to 26.6 | 183 |
| fitted start Hz (extrapolated to onset) | 457 | 190 to 2228 | 47 to 3512 | 169 |
| pitch end Hz | 48.6 | 43.3 to 51.7 | 37.9 to 66.4 | 169 |
| pitch time constant ms | 23 | 17 to 34 | 11 to 81 | 169 |
| pitch curvature | 1.00 | 1.00 to 1.31 | 0.89 to 3.00 | 169 |
| pitch settle ms (within 1 st) | 73 | 57 to 95 | 33 to 157 | 169 |
| pitch fit error cents | 15 | 5 to 171 | 2 to 383 | 169 |
| punch centroid Hz | 229 | 144 to 448 | 84 to 1124 | 203 |
| tail centroid Hz | 112 | 60 to 308 | 45 to 1000 | 203 |
| tail rolloff 85 % Hz | 101 | 70 to 241 | 52 to 1447 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 12.6 | 7.2 to 19.6 | 3.6 to 27.7 | 180 |
| odd/even harmonics dB | +2.2 | -2.2 to +7.7 | -9.3 to +19.0 | 180 |
| harmonics within 30 dB | 8 | 4 to 16 | 1 to 38 | 180 |
| strongest bell Hz | 548 | 387 to 797 | 230 to 7442 | 197 |
| strongest residual resonance Hz | 686 | 413 to 1345 | 191 to 6696 | 196 |
| comb cepstral strength | 4.9 | 3.6 to 7.3 | 2.7 to 30.4 | 202 |
| comb delay ms | 1.96 | 1.37 to 4.99 | 0.82 to 11.63 | 13 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 9.6 | 6.2 to 16.0 | 4.1 to 29.7 | 185 |
| tail AM depth dB | 3.1 | 0.9 to 6.4 | 0.2 to 20.4 | 185 |
| tail AM depth % | 18 | 5 to 35 | 1 to 83 | 185 |
| tail FM rate Hz | 12.5 | 7.3 to 16.8 | 5.1 to 20.6 | 171 |
| tail FM depth cents | 185 | 66 to 426 | 9 to 1257 | 171 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.2 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -25 | -81 to -4 | -291 to +317 | 45 |

#### terrorcore

Derived from hardcore (203 library kicks) by tempo rescaling: time features and curve time axes x0.633, lengths clamped to one beat (245 ms). Not measured. Hypothesis: Above 230 BPM: near-square overdrive, often bitcrushed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.4 | -7.2 to -2.9 | -12.1 to -1.6 | 203 |
| true peak dBTP | 0.0 | -0.2 to 0.2 | -3.0 to 1.8 | 203 |
| true peak minus momentary dB | 4.6 | 3.3 to 7.0 | 1.8 to 9.2 | 203 |
| tok length ms | 6.5 | 4.0 to 12.0 | 3.0 to 24.0 | 146 |
| tok contrast dB | 14.4 | 7.2 to 24.8 | -1.4 to 39.1 | 203 |
| punch/tail boundary ms | 109 | 71 to 180 | 21 to 238 | 203 |
| useful length ms | 245 | 245 to 245 | 203 to 245 | 203 |
| gate hold ms | 244 | 196 to 245 | 94 to 245 | 203 |
| gate release ms | 6 | 2 to 101 | 1 to 272 | 203 |
| pitch tracked from ms | 45 | 35 to 90 | 30 to 200 | 197 |
| first tracked frame above tail st | 11.3 | 5.6 to 16.6 | -0.3 to 26.6 | 183 |
| fitted start Hz (extrapolated to onset) | 457 | 190 to 2228 | 47 to 3512 | 169 |
| pitch end Hz | 48.6 | 43.3 to 51.7 | 37.9 to 66.4 | 169 |
| pitch time constant ms | 29 | 21 to 41 | 13 to 100 | 169 |
| pitch curvature | 1.00 | 1.00 to 1.31 | 0.89 to 3.00 | 169 |
| pitch settle ms (within 1 st) | 89 | 69 to 117 | 41 to 193 | 169 |
| pitch fit error cents | 15 | 5 to 171 | 2 to 383 | 169 |
| punch centroid Hz | 229 | 144 to 448 | 84 to 1124 | 203 |
| tail centroid Hz | 112 | 60 to 308 | 45 to 1000 | 203 |
| tail rolloff 85 % Hz | 101 | 70 to 241 | 52 to 1447 | 203 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.002 | 203 |
| harmonic to inharmonic dB | 12.6 | 7.2 to 19.6 | 3.6 to 27.7 | 180 |
| odd/even harmonics dB | +2.2 | -2.2 to +7.7 | -9.3 to +19.0 | 180 |
| harmonics within 30 dB | 8 | 4 to 16 | 1 to 38 | 180 |
| strongest bell Hz | 548 | 387 to 797 | 230 to 7442 | 197 |
| strongest residual resonance Hz | 686 | 413 to 1345 | 191 to 6696 | 196 |
| comb cepstral strength | 4.9 | 3.6 to 7.3 | 2.7 to 30.4 | 202 |
| comb delay ms | 1.96 | 1.37 to 4.99 | 0.82 to 11.63 | 13 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 8.0 | 203 |
| tail AM rate Hz | 9.6 | 6.2 to 16.0 | 4.1 to 29.7 | 185 |
| tail AM depth dB | 3.1 | 0.9 to 6.4 | 0.2 to 20.4 | 185 |
| tail AM depth % | 18 | 5 to 35 | 1 to 83 | 185 |
| tail FM rate Hz | 12.5 | 7.3 to 16.8 | 5.1 to 20.6 | 171 |
| tail FM depth cents | 185 | 66 to 426 | 9 to 1257 | 171 |
| side/mid dB | -35.0 | -61.9 to -14.4 | -102.4 to -4.8 | 203 |
| side/mid 60 to 120 Hz dB | -47.1 | -72.5 to -28.8 | -114.2 to -8.7 | 203 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 573 | 79 to 20000 | 25 to 20000 | 203 |
| tail vs key token cents | -25 | -81 to -4 | -291 to +317 | 45 |

#### uptempo

591 full kicks (591 weighted). Hypothesis: 190 to 260 BPM, minimal and rough; notes D2 to A#2, sine sub, osc levels as punch and tail lanes, max bass EQ boost then distortion, soft clip last.

![uptempo: tracked pitch curves and average spectrogram](img/analysis/uptempo.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.2 | -9.6 to -0.3 | -16.2 to 2.6 | 591 |
| true peak dBTP | 1.3 | 0.2 to 2.6 | -0.2 to 3.5 | 591 |
| true peak minus momentary dB | 5.8 | 2.2 to 9.9 | 0.0 to 17.6 | 591 |
| tok length ms | 5.0 | 3.0 to 11.0 | 2.0 to 23.6 | 397 |
| tok contrast dB | 11.6 | 4.8 to 28.3 | -3.1 to 53.9 | 591 |
| punch/tail boundary ms | 140 | 46 to 300 | 14 to 464 | 591 |
| useful length ms | 600 | 335 to 1200 | 110 to 2979 | 591 |
| gate hold ms | 413 | 268 to 725 | 40 to 2784 | 591 |
| gate release ms | 59 | 5 to 117 | 5 to 458 | 591 |
| pitch tracked from ms | 50 | 30 to 80 | 30 to 150 | 510 |
| first tracked frame above tail st | 3.9 | -0.0 to 14.4 | -32.3 to 42.9 | 479 |
| fitted start Hz (extrapolated to onset) | 298 | 77 to 2293 | 30 to 6520 | 381 |
| pitch end Hz | 49.1 | 43.6 to 61.8 | 36.1 to 480.5 | 381 |
| pitch time constant ms | 56 | 30 to 112 | 14 to 734 | 381 |
| pitch curvature | 1.00 | 1.00 to 1.23 | 1.00 to 3.00 | 381 |
| pitch settle ms (within 1 st) | 122 | 70 to 198 | 0 to 769 | 381 |
| pitch fit error cents | 32 | 6 to 234 | 2 to 1772 | 381 |
| punch centroid Hz | 485 | 206 to 1101 | 95 to 2025 | 591 |
| tail centroid Hz | 453 | 147 to 1041 | 47 to 1783 | 586 |
| tail rolloff 85 % Hz | 477 | 132 to 1350 | 56 to 3015 | 586 |
| tail flatness | 0.001 | 0.000 to 0.003 | 0.000 to 0.008 | 586 |
| harmonic to inharmonic dB | 12.5 | 8.1 to 16.4 | 3.6 to 24.0 | 452 |
| odd/even harmonics dB | -0.2 | -2.9 to +3.3 | -9.8 to +9.8 | 452 |
| harmonics within 30 dB | 14 | 6 to 28 | 2 to 74 | 452 |
| strongest bell Hz | 582 | 443 to 874 | 249 to 3039 | 555 |
| strongest residual resonance Hz | 697 | 479 to 1232 | 245 to 5896 | 585 |
| comb cepstral strength | 4.9 | 3.6 to 7.4 | 2.5 to 16.5 | 579 |
| comb delay ms | 1.99 | 1.35 to 9.54 | 1.03 to 22.90 | 62 |
| secondary onsets | 0.0 | 0.0 to 2.0 | 0.0 to 5.0 | 591 |
| tail AM rate Hz | 7.4 | 5.6 to 13.9 | 4.0 to 39.6 | 493 |
| tail AM depth dB | 4.2 | 1.5 to 8.7 | 0.5 to 39.9 | 493 |
| tail AM depth % | 24 | 8 to 46 | 3 to 98 | 493 |
| tail FM rate Hz | 9.4 | 6.0 to 16.6 | 4.0 to 88.2 | 417 |
| tail FM depth cents | 135 | 59 to 352 | 17 to 1002 | 417 |
| side/mid dB | -19.1 | -54.9 to -6.2 | -120.0 to 0.2 | 591 |
| side/mid 60 to 120 Hz dB | -25.5 | -56.7 to -9.3 | -120.0 to -2.6 | 591 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 43 | 25 to 20000 | 25 to 20000 | 591 |
| tail vs key token cents | +4 | -9 to +43 | -512 to +391 | 99 |

Pitch drop tracked in 52% of the full kicks (207 with a valid fit). Medians of those: tracked from 35 ms at 13.7 st above the tail, fitted start D#5, time constant 50 ms, curvature 1.00, within 1 st of the tail after 139 ms.

Medoids: ref_4eac3c6429, ref_daebbbc50a, ref_c843d16d78, ref_833440bba8, ref_51a63d0d80. Outliers: 0.

#### uptempo_zaag

87 full kicks (87 weighted). Hypothesis: Saw-like, little sub, very fast attack; bounce chain with a shorter, lower LFO.

![uptempo_zaag: tracked pitch curves and average spectrogram](img/analysis/uptempo_zaag.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -1.0 | -3.8 to 1.0 | -7.4 to 1.8 | 87 |
| true peak dBTP | 1.6 | 0.7 to 2.3 | 0.0 to 3.2 | 87 |
| true peak minus momentary dB | 2.6 | 1.3 to 4.5 | 0.3 to 8.2 | 87 |
| tok length ms | 4.0 | 2.0 to 7.8 | 2.0 to 22.6 | 31 |
| tok contrast dB | 3.8 | 2.1 to 8.3 | -0.1 to 45.3 | 87 |
| punch/tail boundary ms | 230 | 78 to 325 | 24 to 467 | 87 |
| useful length ms | 660 | 600 to 1018 | 405 to 1275 | 87 |
| gate hold ms | 595 | 395 to 792 | 340 to 1200 | 87 |
| gate release ms | 81 | 5 to 168 | 5 to 264 | 87 |
| pitch tracked from ms | 50 | 30 to 80 | 30 to 188 | 86 |
| first tracked frame above tail st | 0.2 | -0.3 to 10.6 | -30.9 to 47.7 | 81 |
| fitted start Hz (extrapolated to onset) | 90 | 45 to 3432 | 27 to 7476 | 65 |
| pitch end Hz | 52.2 | 44.6 to 90.1 | 37.9 to 269.9 | 65 |
| pitch time constant ms | 65 | 39 to 266 | 26 to 1000 | 65 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 65 |
| pitch settle ms (within 1 st) | 149 | 62 to 299 | 0 to 816 | 65 |
| pitch fit error cents | 121 | 19 to 1404 | 4 to 2064 | 65 |
| punch centroid Hz | 497 | 282 to 776 | 97 to 1576 | 87 |
| tail centroid Hz | 502 | 180 to 843 | 70 to 1614 | 87 |
| tail rolloff 85 % Hz | 589 | 181 to 1240 | 69 to 2367 | 87 |
| tail flatness | 0.001 | 0.000 to 0.002 | 0.000 to 0.005 | 87 |
| harmonic to inharmonic dB | 12.7 | 9.5 to 19.3 | 4.7 to 33.1 | 80 |
| odd/even harmonics dB | +1.1 | -2.4 to +6.1 | -7.7 to +23.6 | 80 |
| harmonics within 30 dB | 12 | 7 to 29 | 2 to 87 | 80 |
| strongest bell Hz | 649 | 474 to 801 | 349 to 1406 | 87 |
| strongest residual resonance Hz | 644 | 457 to 970 | 332 to 3312 | 87 |
| comb cepstral strength | 6.1 | 3.7 to 10.4 | 2.7 to 19.5 | 86 |
| comb delay ms | 1.78 | 1.34 to 8.69 | 1.04 to 15.82 | 17 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 5.2 | 87 |
| tail AM rate Hz | 7.0 | 5.2 to 12.6 | 4.0 to 84.7 | 85 |
| tail AM depth dB | 4.5 | 2.1 to 10.5 | 0.8 to 18.8 | 85 |
| tail AM depth % | 25 | 12 to 54 | 5 to 79 | 85 |
| tail FM rate Hz | 9.0 | 6.6 to 16.8 | 4.4 to 87.1 | 77 |
| tail FM depth cents | 141 | 54 to 368 | 13 to 1347 | 77 |
| side/mid dB | -20.3 | -27.8 to -7.0 | -80.1 to -1.9 | 87 |
| side/mid 60 to 120 Hz dB | -25.6 | -46.8 to -7.0 | -87.5 to 0.3 | 87 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 55 | 25 to 1752 | 25 to 20000 | 87 |
| tail vs key token cents | -0 | -45 to +30 | -457 to +574 | 30 |

Pitch drop tracked in 32% of the full kicks (21 with a valid fit). Medians of those: tracked from 30 ms at 42.8 st above the tail, fitted start F6, time constant 78 ms, curvature 1.00, within 1 st of the tail after 202 ms.

Medoids: ref_217105ff64, ref_ad04950504, ref_3c5c466de8, ref_abc3696c09, ref_ba6432509d. Outliers: 0.

#### piep

75 full kicks (75 weighted). Hypothesis: High-pitched resonant punch bleeding through: static phaser as filter, third osc octaves up with an LFO on its level.

![piep: tracked pitch curves and average spectrogram](img/analysis/piep.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | 1.2 | 0.2 to 2.3 | -1.6 to 3.6 | 75 |
| true peak dBTP | 2.5 | 1.8 to 2.7 | 0.7 to 3.2 | 75 |
| true peak minus momentary dB | 1.4 | 0.2 to 2.1 | -1.1 to 3.0 | 75 |
| tok length ms | 8.0 | 6.0 to 9.0 | 6.0 to 10.0 | 13 |
| tok contrast dB | 1.7 | 0.6 to 3.5 | -0.9 to 7.3 | 75 |
| punch/tail boundary ms | 304 | 169 to 383 | 52 to 478 | 75 |
| useful length ms | 1055 | 805 to 1276 | 560 to 1772 | 75 |
| gate hold ms | 980 | 666 to 1205 | 538 to 1718 | 75 |
| gate release ms | 7 | 4 to 42 | 1 to 169 | 75 |
| pitch tracked from ms | 80 | 60 to 115 | 30 to 286 | 74 |
| first tracked frame above tail st | 0.2 | -1.1 to 5.1 | -8.5 to 53.5 | 67 |
| fitted start Hz (extrapolated to onset) | 84 | 46 to 1658 | 26 to 3620 | 64 |
| pitch end Hz | 48.5 | 45.9 to 54.4 | 42.2 to 138.8 | 64 |
| pitch time constant ms | 76 | 39 to 264 | 21 to 1000 | 64 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 3.00 | 64 |
| pitch settle ms (within 1 st) | 128 | 82 to 286 | 0 to 800 | 64 |
| pitch fit error cents | 39 | 5 to 146 | 2 to 2208 | 64 |
| punch centroid Hz | 983 | 759 to 1308 | 563 to 2059 | 75 |
| tail centroid Hz | 827 | 316 to 1503 | 168 to 2292 | 75 |
| tail rolloff 85 % Hz | 1204 | 467 to 2033 | 140 to 3908 | 75 |
| tail flatness | 0.001 | 0.000 to 0.003 | 0.000 to 0.007 | 75 |
| harmonic to inharmonic dB | 14.6 | 8.6 to 19.3 | 2.6 to 32.2 | 66 |
| odd/even harmonics dB | +2.2 | +0.3 to +7.8 | -4.8 to +13.0 | 66 |
| harmonics within 30 dB | 24 | 14 to 55 | 6 to 129 | 66 |
| strongest bell Hz | 1185 | 811 to 1643 | 278 to 2774 | 75 |
| strongest residual resonance Hz | 1189 | 797 to 2033 | 368 to 3592 | 75 |
| comb cepstral strength | 6.9 | 5.5 to 10.3 | 3.6 to 24.9 | 73 |
| comb delay ms | 1.01 | 0.91 to 1.08 | 0.71 to 18.49 | 14 |
| secondary onsets | 1.0 | 0.0 to 2.0 | 0.0 to 5.8 | 75 |
| tail AM rate Hz | 5.1 | 4.0 to 10.9 | 4.0 to 36.9 | 74 |
| tail AM depth dB | 2.6 | 0.8 to 7.8 | 0.2 to 36.2 | 74 |
| tail AM depth % | 15 | 5 to 42 | 1 to 95 | 74 |
| tail FM rate Hz | 12.0 | 6.8 to 18.4 | 4.5 to 41.4 | 66 |
| tail FM depth cents | 49 | 16 to 149 | 3 to 473 | 66 |
| side/mid dB | -14.2 | -24.8 to -7.3 | -88.5 to -2.4 | 75 |
| side/mid 60 to 120 Hz dB | -21.8 | -31.3 to -10.1 | -114.2 to -2.3 | 75 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 65 | 25 to 218 | 25 to 20000 | 75 |
| tail vs key token cents | +14 | -21 to +97 | -77 to +518 | 21 |

Pitch drop tracked in 33% of the full kicks (20 with a valid fit). Medians of those: tracked from 52 ms at 7.1 st above the tail, fitted start C#6, time constant 73 ms, curvature 1.43, within 1 st of the tail after 173 ms.

Medoids: ref_e901be912d, ref_c1edcbd727, ref_b10fde8e85, ref_2601e9304e, ref_671b3d2c9d. Outliers: 0.

#### uptempo_bounce

64 full kicks (64 weighted). Hypothesis: Tail bounces on the offbeat: two detuned oscs two octaves down, square distortion, LFO on an EQ gain so the mids take over as the bass drops.

![uptempo_bounce: tracked pitch curves and average spectrogram](img/analysis/uptempo_bounce.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | 1.7 | 1.3 to 2.3 | -1.1 to 2.9 | 64 |
| true peak dBTP | 2.5 | 2.1 to 2.6 | 1.0 to 3.0 | 64 |
| true peak minus momentary dB | 0.6 | 0.1 to 1.2 | -0.4 to 2.7 | 64 |
| tok length ms | 5.5 | 3.0 to 11.5 | 2.0 to 22.3 | 32 |
| tok contrast dB | 3.8 | 2.2 to 5.9 | 0.3 to 8.9 | 64 |
| punch/tail boundary ms | 199 | 122 to 334 | 4 to 471 | 64 |
| useful length ms | 920 | 600 to 1200 | 550 to 1200 | 64 |
| gate hold ms | 720 | 600 to 1200 | 448 to 1200 | 64 |
| gate release ms | 5 | 5 to 122 | 5 to 187 | 64 |
| pitch tracked from ms | 105 | 60 to 150 | 30 to 484 | 62 |
| first tracked frame above tail st | -0.1 | -1.0 to 0.3 | -41.4 to 44.7 | 53 |
| fitted start Hz (extrapolated to onset) | 73 | 41 to 872 | 25 to 11293 | 33 |
| pitch end Hz | 77.6 | 53.0 to 172.9 | 46.9 to 830.8 | 33 |
| pitch time constant ms | 102 | 42 to 394 | 22 to 1000 | 33 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 2.70 | 33 |
| pitch settle ms (within 1 st) | 111 | 31 to 358 | 0 to 1042 | 33 |
| pitch fit error cents | 41 | 10 to 327 | 3 to 2136 | 33 |
| punch centroid Hz | 782 | 452 to 924 | 312 to 1329 | 64 |
| tail centroid Hz | 881 | 734 to 1103 | 316 to 1401 | 64 |
| tail rolloff 85 % Hz | 1110 | 741 to 1479 | 336 to 1942 | 64 |
| tail flatness | 0.002 | 0.002 to 0.002 | 0.001 to 0.003 | 64 |
| harmonic to inharmonic dB | 15.2 | 12.0 to 19.6 | 3.1 to 25.6 | 53 |
| odd/even harmonics dB | -0.2 | -2.3 to +2.6 | -6.1 to +9.2 | 53 |
| harmonics within 30 dB | 28 | 11 to 43 | 5 to 68 | 53 |
| strongest bell Hz | 592 | 482 to 770 | 364 to 1022 | 64 |
| strongest residual resonance Hz | 615 | 539 to 832 | 320 to 1455 | 64 |
| comb cepstral strength | 4.2 | 3.1 to 6.5 | 1.7 to 19.6 | 61 |
| comb delay ms | 18.19 | 10.20 to 20.71 | 10.20 to 21.63 | 5 |
| secondary onsets | 0.0 | 0.0 to 1.0 | 0.0 to 2.6 | 64 |
| tail AM rate Hz | 6.4 | 4.7 to 13.3 | 4.0 to 77.3 | 62 |
| tail AM depth dB | 6.0 | 2.1 to 10.0 | 0.9 to 19.3 | 62 |
| tail AM depth % | 33 | 12 to 52 | 5 to 80 | 62 |
| tail FM rate Hz | 16.2 | 7.1 to 34.0 | 4.0 to 99.0 | 51 |
| tail FM depth cents | 124 | 63 to 268 | 7 to 554 | 51 |
| side/mid dB | -3.5 | -5.7 to -1.4 | -14.3 to 0.3 | 64 |
| side/mid 60 to 120 Hz dB | -4.1 | -7.3 to -1.4 | -19.5 to 1.1 | 64 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 25 | 25 to 25 | 64 |
| tail vs key token cents | +2 | -3 to +9 | -317 to +384 | 18 |

Pitch drop tracked in 13% of the full kicks (3 with a valid fit). Medians of those: tracked from 40 ms at 42.8 st above the tail, fitted start C8, time constant 45 ms, curvature 1.00, within 1 st of the tail after 190 ms.

Medoids: ref_d5d8963180, ref_5184af39f5, ref_110ef8d302, ref_d0069a8606, ref_ffbb124956. Outliers: 3.

#### microwave

30 full kicks (30 weighted). Hypothesis: Buzzy, digital, robotic, pulsating: fast wavetable or FM movement on the tail, 2 to 3 kHz presence bell, very hard clipping.

![microwave: tracked pitch curves and average spectrogram](img/analysis/microwave.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | 1.4 | -0.6 to 2.6 | -1.2 to 3.5 | 30 |
| true peak dBTP | 2.8 | 2.6 to 2.9 | 2.2 to 3.0 | 30 |
| true peak minus momentary dB | 1.2 | 0.0 to 3.3 | -0.9 to 4.0 | 30 |
| tok length ms | 3.0 | 2.0 to 4.0 | 2.0 to 5.0 | 17 |
| tok contrast dB | 3.0 | -0.2 to 6.7 | -4.2 to 28.2 | 30 |
| punch/tail boundary ms | 282 | 69 to 344 | 35 to 460 | 30 |
| useful length ms | 1152 | 600 to 1200 | 600 to 1200 | 30 |
| gate hold ms | 1012 | 600 to 1200 | 600 to 1200 | 30 |
| gate release ms | 5 | 5 to 86 | 5 to 130 | 30 |
| pitch tracked from ms | 60 | 45 to 80 | 35 to 665 | 30 |
| first tracked frame above tail st | 0.2 | -0.5 to 1.6 | -9.3 to 13.6 | 29 |
| fitted start Hz (extrapolated to onset) | 50 | 41 to 298 | 24 to 1592 | 25 |
| pitch end Hz | 43.8 | 43.0 to 46.4 | 38.5 to 380.9 | 25 |
| pitch time constant ms | 315 | 50 to 393 | 10 to 1000 | 25 |
| pitch curvature | 1.00 | 1.00 to 3.00 | 1.00 to 3.00 | 25 |
| pitch settle ms (within 1 st) | 259 | 63 to 542 | 0 to 1018 | 25 |
| pitch fit error cents | 29 | 18 to 153 | 5 to 1917 | 25 |
| punch centroid Hz | 455 | 266 to 1035 | 132 to 2137 | 30 |
| tail centroid Hz | 837 | 386 to 1381 | 135 to 2220 | 30 |
| tail rolloff 85 % Hz | 1048 | 217 to 2149 | 117 to 3527 | 30 |
| tail flatness | 0.003 | 0.001 to 0.005 | 0.000 to 0.007 | 30 |
| harmonic to inharmonic dB | 12.5 | 9.7 to 16.8 | 3.5 to 19.3 | 29 |
| odd/even harmonics dB | +2.9 | -0.2 to +11.5 | -4.4 to +21.3 | 29 |
| harmonics within 30 dB | 28 | 6 to 72 | 6 to 113 | 29 |
| strongest bell Hz | 642 | 552 to 880 | 387 to 1714 | 30 |
| strongest residual resonance Hz | 627 | 557 to 984 | 451 to 1746 | 30 |
| comb cepstral strength | 6.9 | 5.4 to 9.9 | 3.4 to 16.0 | 29 |
| comb delay ms | 20.41 | 17.15 to 22.29 | 10.81 to 24.27 | 5 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 1.0 | 30 |
| tail AM rate Hz | 4.8 | 4.0 to 6.8 | 4.0 to 44.0 | 27 |
| tail AM depth dB | 2.8 | 1.0 to 5.3 | 0.4 to 8.0 | 27 |
| tail AM depth % | 16 | 6 to 30 | 2 to 43 | 27 |
| tail FM rate Hz | 8.1 | 5.8 to 13.1 | 4.9 to 19.4 | 26 |
| tail FM depth cents | 92 | 41 to 152 | 19 to 954 | 26 |
| side/mid dB | -6.4 | -10.7 to -3.3 | -13.4 to -1.2 | 30 |
| side/mid 60 to 120 Hz dB | -3.0 | -6.3 to -1.8 | -11.2 to 1.8 | 30 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 25 | 25 to 25 | 25 to 25 | 30 |
| tail vs key token cents | -3 | -74 to +1 | -136 to +302 | 11 |

Pitch drop tracked in 14% of the full kicks (4 with a valid fit). Medians of those: tracked from 128 ms at 12.0 st above the tail, fitted start E5, time constant 193 ms, curvature 2.00, within 1 st of the tail after 501 ms.

Medoids: ref_50e9ecc899, ref_7fe24a8701, ref_857c8a3eba, ref_46b70bbaa2, ref_2a54d74def. Outliers: 0.

#### krach

4 kick estimates from 4 drops of 3 private tracks (79 hits averaged; mix-extracted, half weight). Hypothesis: Saw-based, very short hard knock, extremely long tail: sub-knock lane (bell cut 6 to 24 dB for 5 to 40 ms), saw tail with long hold.

No plots: 4 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 235 | 225 to 248 | 222 to 256 | 4 |
| gate hold ms | 348 | 291 to 373 | 241 to 391 | 4 |
| pitch tracked from ms | 38 | 35 to 45 | 35 to 50 | 4 |
| first tracked frame above tail st | 19.3 | 18.9 to 19.4 | 18.7 to 19.4 | 3 |
| fitted start Hz (extrapolated to onset) | 2119 | 363 to 3786 | 216 to 3846 | 4 |
| pitch end Hz | 56.4 | 49.6 to 59.2 | 44.6 to 60.1 | 4 |
| pitch time constant ms | 44 | 25 to 85 | 22 to 109 | 4 |
| pitch curvature | 1.00 | 1.00 to 1.22 | 1.00 to 1.45 | 4 |
| pitch settle ms (within 1 st) | 174 | 106 to 235 | 93 to 241 | 4 |
| pitch fit error cents | 215 | 83 to 300 | 5 to 331 | 4 |
| punch centroid Hz | 169 | 129 to 215 | 126 to 224 | 4 |
| tail centroid Hz | 287 | 132 to 825 | 132 to 1209 | 4 |
| tail rolloff 85 % Hz | 400 | 74 to 1605 | 70 to 2488 | 4 |
| tail flatness | 0.002 | 0.000 to 0.005 | 0.000 to 0.008 | 4 |
| harmonic to inharmonic dB | 13.8 | 12.8 to 14.8 | 12.6 to 15.1 | 3 |
| odd/even harmonics dB | -1.6 | -2.7 to +3.6 | -3.0 to +5.3 | 3 |
| harmonics within 30 dB | 10 | 10 to 15 | 10 to 16 | 3 |
| strongest bell Hz | 1261 | 690 to 1985 | 633 to 2196 | 4 |
| strongest residual resonance Hz | 683 | 606 to 1462 | 586 to 2186 | 4 |
| comb cepstral strength | 4.5 | 4.2 to 7.8 | 4.1 to 11.0 | 4 |
| comb delay ms | 1.39 | 1.39 to 1.39 | 1.39 to 1.39 | 1 |
| tail AM rate Hz | 16.3 | 13.5 to 18.9 | 11.9 to 20.3 | 4 |
| tail AM depth dB | 1.4 | 1.0 to 7.1 | 0.9 to 12.5 | 4 |
| tail AM depth % | 8 | 6 to 36 | 5 to 62 | 4 |
| tail FM rate Hz | 14.6 | 10.9 to 15.1 | 9.6 to 15.3 | 3 |
| tail FM depth cents | 111 | 77 to 392 | 66 to 485 | 3 |

Pitch drop tracked in 100% of the full kicks (3 with a valid fit). Medians of those: tracked from 35 ms at 19.3 st above the tail, fitted start C5, time constant 61 ms, curvature 1.00, within 1 st of the tail after 229 ms.

Medoids: mix_krach_4_d2_g1, mix_krach_1_d2_g1, mix_krach_4_d1_g1, mix_krach_2_d2_g1. Outliers: 0.

#### downtempo

2 kick estimates from 2 drops of 2 private tracks (99 hits averaged; mix-extracted, half weight). Hypothesis: 100 to 140 BPM, bigger and heavier: uptempo chain with a longer tail hold; tail length is tempo-relative (beats).

No plots: 2 kick(s), at least 5 are needed.

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 271 | 171 to 371 | 171 to 371 | 2 |
| gate hold ms | 551 | 506 to 596 | 506 to 596 | 2 |
| pitch tracked from ms | 52 | 40 to 65 | 40 to 65 | 2 |
| first tracked frame above tail st | 6.5 | 0.3 to 12.7 | 0.3 to 12.7 | 2 |
| fitted start Hz (extrapolated to onset) | 1611 | 590 to 2631 | 590 to 2631 | 2 |
| pitch end Hz | 44.7 | 41.1 to 48.4 | 41.1 to 48.4 | 2 |
| pitch time constant ms | 24 | 12 to 35 | 12 to 35 | 2 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 1.00 | 2 |
| pitch settle ms (within 1 st) | 92 | 53 to 131 | 53 to 131 | 2 |
| pitch fit error cents | 163 | 4 to 322 | 4 to 322 | 2 |
| punch centroid Hz | 445 | 77 to 813 | 77 to 813 | 2 |
| tail centroid Hz | 475 | 96 to 855 | 96 to 855 | 2 |
| tail rolloff 85 % Hz | 909 | 98 to 1720 | 98 to 1720 | 2 |
| tail flatness | 0.003 | 0.000 to 0.007 | 0.000 to 0.007 | 2 |
| harmonic to inharmonic dB | 13.0 | 6.6 to 19.4 | 6.6 to 19.4 | 2 |
| odd/even harmonics dB | +2.7 | +0.3 to +5.2 | +0.3 to +5.2 | 2 |
| harmonics within 30 dB | 18 | 14 to 23 | 14 to 23 | 2 |
| strongest bell Hz | 622 | 374 to 870 | 374 to 870 | 2 |
| strongest residual resonance Hz | 671 | 457 to 885 | 457 to 885 | 2 |
| comb cepstral strength | 5.7 | 4.8 to 6.5 | 4.8 to 6.5 | 2 |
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
| tok length ms | 4.0 | 4.0 to 4.0 | 4.0 to 4.0 | 1 |
| tok contrast dB | 10.2 | 10.2 to 10.2 | 10.2 to 10.2 | 1 |
| punch/tail boundary ms | 300 | 300 to 300 | 300 to 300 | 1 |
| useful length ms | 710 | 710 to 710 | 710 to 710 | 1 |
| gate hold ms | 585 | 585 to 585 | 585 to 585 | 1 |
| gate release ms | 7 | 7 to 7 | 7 to 7 | 1 |
| pitch tracked from ms | 100 | 100 to 100 | 100 to 100 | 1 |
| first tracked frame above tail st | 3.9 | 3.9 to 3.9 | 3.9 to 3.9 | 1 |
| fitted start Hz (extrapolated to onset) | 205 | 205 to 205 | 205 to 205 | 1 |
| pitch end Hz | 48.5 | 48.5 to 48.5 | 48.5 to 48.5 | 1 |
| pitch time constant ms | 72 | 72 to 72 | 72 to 72 | 1 |
| pitch curvature | 1.85 | 1.85 to 1.85 | 1.85 to 1.85 | 1 |
| pitch settle ms (within 1 st) | 135 | 135 to 135 | 135 to 135 | 1 |
| pitch fit error cents | 3 | 3 to 3 | 3 to 3 | 1 |
| punch centroid Hz | 382 | 382 to 382 | 382 to 382 | 1 |
| tail centroid Hz | 558 | 558 to 558 | 558 to 558 | 1 |
| tail rolloff 85 % Hz | 662 | 662 to 662 | 662 to 662 | 1 |
| tail flatness | 0.002 | 0.002 to 0.002 | 0.002 to 0.002 | 1 |
| harmonic to inharmonic dB | 18.2 | 18.2 to 18.2 | 18.2 to 18.2 | 1 |
| odd/even harmonics dB | +0.1 | +0.1 to +0.1 | +0.1 to +0.1 | 1 |
| harmonics within 30 dB | 60 | 60 to 60 | 60 to 60 | 1 |
| strongest bell Hz | 783 | 783 to 783 | 783 to 783 | 1 |
| strongest residual resonance Hz | 516 | 516 to 516 | 516 to 516 | 1 |
| comb cepstral strength | 4.0 | 4.0 to 4.0 | 4.0 to 4.0 | 1 |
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
| tok length ms | 7.0 | 5.0 to 11.0 | 3.0 to 21.1 | 549 |
| tok contrast dB | 33.5 | 19.4 to 51.9 | 6.0 to 71.2 | 609 |
| punch/tail boundary ms | 145 | 79 to 219 | 22 to 350 | 609 |
| useful length ms | 375 | 250 to 400 | 175 to 626 | 609 |
| gate hold ms | 245 | 150 to 381 | 100 to 430 | 609 |
| gate release ms | 45 | 6 to 93 | 2 to 204 | 609 |
| pitch tracked from ms | 35 | 30 to 55 | 30 to 135 | 602 |
| first tracked frame above tail st | 14.8 | 9.6 to 19.3 | 0.0 to 27.8 | 565 |
| fitted start Hz (extrapolated to onset) | 314 | 167 to 1199 | 51 to 3312 | 476 |
| pitch end Hz | 46.7 | 41.1 to 51.6 | 32.3 to 58.5 | 476 |
| pitch time constant ms | 61 | 39 to 83 | 21 to 146 | 476 |
| pitch curvature | 1.00 | 1.00 to 1.76 | 0.75 to 3.00 | 476 |
| pitch settle ms (within 1 st) | 160 | 117 to 212 | 70 to 317 | 476 |
| pitch fit error cents | 18 | 7 to 142 | 3 to 286 | 476 |
| punch centroid Hz | 156 | 109 to 290 | 78 to 794 | 609 |
| tail centroid Hz | 69 | 52 to 98 | 35 to 269 | 596 |
| tail rolloff 85 % Hz | 72 | 70 to 97 | 47 to 189 | 596 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.001 | 596 |
| harmonic to inharmonic dB | 10.7 | 6.8 to 15.7 | 2.5 to 23.9 | 508 |
| odd/even harmonics dB | -1.4 | -6.2 to +3.3 | -17.3 to +11.5 | 508 |
| harmonics within 30 dB | 4 | 2 to 7 | 1 to 17 | 508 |
| strongest bell Hz | 539 | 346 to 1002 | 205 to 6914 | 500 |
| strongest residual resonance Hz | 896 | 475 to 3352 | 234 to 10242 | 570 |
| comb cepstral strength | 4.8 | 3.8 to 7.7 | 2.8 to 25.5 | 609 |
| comb delay ms | 2.59 | 1.44 to 16.68 | 0.76 to 24.22 | 54 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 609 |
| tail AM rate Hz | 12.1 | 7.9 to 17.3 | 5.2 to 28.6 | 433 |
| tail AM depth dB | 3.2 | 1.2 to 6.0 | 0.2 to 14.2 | 433 |
| tail AM depth % | 18 | 7 to 33 | 1 to 67 | 433 |
| tail FM rate Hz | 14.2 | 9.2 to 17.7 | 5.3 to 20.9 | 389 |
| tail FM depth cents | 111 | 40 to 320 | 10 to 894 | 389 |
| side/mid dB | -41.5 | -88.0 to -22.2 | -120.0 to -11.5 | 609 |
| side/mid 60 to 120 Hz dB | -52.6 | -108.3 to -30.9 | -120.0 to -14.8 | 609 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 931 | 126 to 20000 | 25 to 20000 | 609 |
| tail vs key token cents | -7 | -60 to +2 | -191 to +81 | 45 |

Pitch drop tracked in 89% of the full kicks (402 with a valid fit). Medians of those: tracked from 35 ms at 15.7 st above the tail, fitted start E4, time constant 61 ms, curvature 1.05, within 1 st of the tail after 162 ms.

Medoids: ref_c1d74d803f, ref_89371d08eb, ref_bd47bd23bb, ref_18821f82fd, ref_0d31c3e2d2. Outliers: 6.

#### schranz

115 full kicks (115 weighted). Hypothesis: Attack, body and rumble; dense hard techno.

![schranz: tracked pitch curves and average spectrogram](img/analysis/schranz.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -4.7 | -7.7 to -3.6 | -16.4 to -2.2 | 115 |
| true peak dBTP | -0.1 | -0.7 to 0.3 | -0.9 to 2.7 | 115 |
| true peak minus momentary dB | 4.9 | 4.0 to 7.3 | 3.1 to 16.1 | 115 |
| tok length ms | 8.5 | 5.0 to 15.0 | 3.0 to 24.0 | 90 |
| tok contrast dB | 15.4 | 10.9 to 21.3 | 4.2 to 27.1 | 115 |
| punch/tail boundary ms | 190 | 112 to 297 | 19 to 353 | 115 |
| useful length ms | 400 | 375 to 425 | 209 to 728 | 115 |
| gate hold ms | 385 | 332 to 400 | 127 to 415 | 115 |
| gate release ms | 10 | 5 to 35 | 2 to 248 | 115 |
| pitch tracked from ms | 45 | 35 to 70 | 30 to 144 | 112 |
| first tracked frame above tail st | 10.6 | 4.9 to 16.0 | -0.0 to 21.1 | 106 |
| fitted start Hz (extrapolated to onset) | 558 | 196 to 1964 | 58 to 4153 | 97 |
| pitch end Hz | 52.1 | 46.5 to 59.7 | 40.0 to 70.9 | 97 |
| pitch time constant ms | 47 | 34 to 67 | 20 to 151 | 97 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 2.98 | 97 |
| pitch settle ms (within 1 st) | 144 | 104 to 179 | 62 to 314 | 97 |
| pitch fit error cents | 179 | 19 to 265 | 3 to 376 | 97 |
| punch centroid Hz | 173 | 126 to 243 | 81 to 720 | 115 |
| tail centroid Hz | 148 | 86 to 274 | 50 to 566 | 115 |
| tail rolloff 85 % Hz | 117 | 72 to 254 | 61 to 836 | 115 |
| tail flatness | 0.000 | 0.000 to 0.001 | 0.000 to 0.003 | 115 |
| harmonic to inharmonic dB | 9.3 | 6.2 to 12.0 | 2.8 to 25.4 | 105 |
| odd/even harmonics dB | +0.7 | -2.2 to +5.4 | -6.3 to +16.6 | 105 |
| harmonics within 30 dB | 9 | 5 to 17 | 3 to 34 | 105 |
| strongest bell Hz | 756 | 454 to 4479 | 254 to 8804 | 112 |
| strongest residual resonance Hz | 1043 | 617 to 4393 | 268 to 8987 | 115 |
| comb cepstral strength | 4.6 | 3.5 to 6.2 | 2.9 to 11.6 | 115 |
| comb delay ms | 1.08 | 0.78 to 3.11 | 0.53 to 10.04 | 8 |
| secondary onsets | 0.0 | 0.0 to 0.0 | 0.0 to 2.0 | 115 |
| tail AM rate Hz | 14.5 | 8.6 to 21.6 | 5.4 to 33.8 | 92 |
| tail AM depth dB | 5.3 | 1.9 to 7.5 | 0.6 to 13.1 | 92 |
| tail AM depth % | 30 | 11 to 41 | 3 to 64 | 92 |
| tail FM rate Hz | 13.3 | 10.2 to 17.9 | 5.3 to 23.5 | 86 |
| tail FM depth cents | 204 | 79 to 344 | 13 to 775 | 86 |
| side/mid dB | -19.2 | -27.6 to -16.2 | -120.0 to -5.7 | 115 |
| side/mid 60 to 120 Hz dB | -33.5 | -48.8 to -21.1 | -120.0 to -4.6 | 115 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 144 | 25 to 304 | 25 to 20000 | 115 |

Pitch drop tracked in 79% of the full kicks (77 with a valid fit). Medians of those: tracked from 40 ms at 12.5 st above the tail, fitted start D5, time constant 46 ms, curvature 1.00, within 1 st of the tail after 146 ms.

Medoids: ref_940de6ffc6, ref_d3398a00a6, ref_2b56738da5, ref_9edfca5339, ref_4375143d2a. Outliers: 0.

#### reverse_bass_techno

99 full kicks (99 weighted). Hypothesis: Hard techno kick with a reverse bass: offbeat woofy bass under the kick, low-pass, distortion before the filter, mono; see reverse_bass and hard_techno.

![reverse_bass_techno: tracked pitch curves and average spectrogram](img/analysis/reverse_bass_techno.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -5.3 | -6.9 to -3.8 | -9.0 to -2.2 | 99 |
| true peak dBTP | -0.0 | -0.2 to 0.4 | -0.4 to 3.7 | 99 |
| true peak minus momentary dB | 5.3 | 4.1 to 7.3 | 2.7 to 9.7 | 99 |
| tok length ms | 8.0 | 5.0 to 12.8 | 2.0 to 27.1 | 79 |
| tok contrast dB | 14.2 | -3.3 to 33.1 | -20.2 to 64.0 | 99 |
| punch/tail boundary ms | 195 | 140 to 242 | 89 to 325 | 99 |
| useful length ms | 450 | 390 to 514 | 375 to 811 | 99 |
| gate hold ms | 377 | 372 to 420 | 346 to 433 | 99 |
| gate release ms | 28 | 12 to 76 | 5 to 242 | 99 |
| pitch tracked from ms | 35 | 30 to 50 | 30 to 110 | 99 |
| first tracked frame above tail st | 4.6 | 0.0 to 16.1 | -0.2 to 23.0 | 96 |
| fitted start Hz (extrapolated to onset) | 190 | 51 to 1024 | 41 to 3364 | 79 |
| pitch end Hz | 44.4 | 42.4 to 50.0 | 37.5 to 62.8 | 79 |
| pitch time constant ms | 61 | 29 to 118 | 8 to 1000 | 79 |
| pitch curvature | 1.00 | 1.00 to 1.92 | 1.00 to 3.00 | 79 |
| pitch settle ms (within 1 st) | 118 | 13 to 179 | 0 to 328 | 79 |
| pitch fit error cents | 14 | 6 to 138 | 2 to 272 | 79 |
| punch centroid Hz | 107 | 82 to 168 | 50 to 592 | 99 |
| tail centroid Hz | 97 | 71 to 145 | 53 to 428 | 99 |
| tail rolloff 85 % Hz | 97 | 70 to 164 | 60 to 382 | 99 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.002 | 99 |
| harmonic to inharmonic dB | 14.6 | 12.3 to 18.1 | 5.9 to 28.6 | 95 |
| odd/even harmonics dB | -0.2 | -3.0 to +5.0 | -6.4 to +11.1 | 95 |
| harmonics within 30 dB | 12 | 7 to 22 | 4 to 37 | 95 |
| strongest bell Hz | 410 | 280 to 539 | 176 to 3202 | 98 |
| strongest residual resonance Hz | 615 | 352 to 1330 | 238 to 10873 | 97 |
| comb cepstral strength | 7.1 | 5.3 to 9.4 | 3.7 to 23.9 | 99 |
| comb delay ms | 7.51 | 2.12 to 17.74 | 1.19 to 21.93 | 11 |
| secondary onsets | 2.0 | 0.0 to 3.0 | 0.0 to 6.0 | 99 |
| tail AM rate Hz | 8.2 | 6.4 to 12.4 | 4.9 to 26.4 | 91 |
| tail AM depth dB | 1.4 | 0.9 to 4.0 | 0.4 to 16.5 | 91 |
| tail AM depth % | 8 | 5 to 23 | 2 to 74 | 91 |
| tail FM rate Hz | 9.4 | 6.7 to 14.8 | 5.4 to 19.6 | 90 |
| tail FM depth cents | 45 | 25 to 105 | 8 to 308 | 90 |
| side/mid dB | -24.8 | -30.2 to -19.1 | -120.0 to -11.8 | 99 |
| side/mid 60 to 120 Hz dB | -37.3 | -55.1 to -26.6 | -120.0 to -14.9 | 99 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 190 | 38 to 411 | 25 to 20000 | 99 |
| tail vs key token cents | +1 | -0 to +2 | -1 to +2 | 6 |

Pitch drop tracked in 52% of the full kicks (43 with a valid fit). Medians of those: tracked from 40 ms at 15.6 st above the tail, fitted start C5, time constant 61 ms, curvature 1.00, within 1 st of the tail after 162 ms.

Medoids: ref_c145775d7d, ref_0dbaec47d8, ref_f3169dd98a, ref_a4825af62e, ref_36db73221c. Outliers: 0.

#### jumpstyle

21 full kicks (21 weighted). Hypothesis: Bouncy 909 kick plus clap.

![jumpstyle: tracked pitch curves and average spectrogram](img/analysis/jumpstyle.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| momentary LUFS max | -5.0 | -6.2 to -4.5 | -7.0 to -3.8 | 21 |
| true peak dBTP | 0.0 | -0.1 to 0.6 | -0.2 to 2.2 | 21 |
| true peak minus momentary dB | 5.3 | 4.8 to 6.4 | 4.3 to 7.7 | 21 |
| tok length ms | 7.0 | 5.0 to 8.0 | 3.1 to 9.0 | 12 |
| tok contrast dB | 9.7 | 7.3 to 11.7 | 5.0 to 14.7 | 21 |
| punch/tail boundary ms | 330 | 213 to 374 | 166 to 410 | 21 |
| useful length ms | 800 | 800 to 800 | 800 to 800 | 21 |
| gate hold ms | 435 | 412 to 458 | 280 to 501 | 21 |
| gate release ms | 138 | 116 to 184 | 80 to 226 | 21 |
| pitch tracked from ms | 60 | 50 to 85 | 33 to 134 | 21 |
| first tracked frame above tail st | 9.6 | 5.2 to 14.3 | -0.0 to 19.0 | 20 |
| fitted start Hz (extrapolated to onset) | 1546 | 924 to 3144 | 239 to 3652 | 21 |
| pitch end Hz | 51.0 | 47.5 to 54.1 | 43.1 to 59.0 | 21 |
| pitch time constant ms | 43 | 34 to 53 | 24 to 81 | 21 |
| pitch curvature | 1.00 | 1.00 to 1.00 | 1.00 to 2.82 | 21 |
| pitch settle ms (within 1 st) | 165 | 124 to 190 | 98 to 215 | 21 |
| pitch fit error cents | 89 | 38 to 179 | 10 to 426 | 21 |
| punch centroid Hz | 176 | 137 to 225 | 94 to 390 | 21 |
| tail centroid Hz | 60 | 54 to 64 | 51 to 74 | 21 |
| tail rolloff 85 % Hz | 70 | 70 to 73 | 67 to 100 | 21 |
| tail flatness | 0.000 | 0.000 to 0.000 | 0.000 to 0.000 | 21 |
| harmonic to inharmonic dB | 17.7 | 13.7 to 21.8 | 6.1 to 30.0 | 20 |
| odd/even harmonics dB | -1.0 | -7.6 to +3.8 | -13.6 to +9.3 | 20 |
| harmonics within 30 dB | 4 | 3 to 5 | 2 to 6 | 20 |
| strongest bell Hz | 418 | 295 to 545 | 182 to 801 | 21 |
| strongest residual resonance Hz | 814 | 589 to 1666 | 205 to 7342 | 21 |
| comb cepstral strength | 6.5 | 4.7 to 9.9 | 3.7 to 197.5 | 21 |
| comb delay ms | 1.83 | 1.83 to 1.83 | 1.83 to 1.83 | 1 |
| secondary onsets | 1.0 | 0.0 to 1.0 | 0.0 to 1.0 | 21 |
| tail AM rate Hz | 6.9 | 5.0 to 13.0 | 4.0 to 24.0 | 21 |
| tail AM depth dB | 4.1 | 1.3 to 10.4 | 0.5 to 30.2 | 21 |
| tail AM depth % | 23 | 7 to 53 | 3 to 91 | 21 |
| tail FM rate Hz | 8.4 | 4.0 to 16.5 | 4.0 to 21.3 | 20 |
| tail FM depth cents | 145 | 43 to 1358 | 9 to 1945 | 20 |
| side/mid dB | -44.9 | -48.6 to -36.8 | -55.8 to -30.5 | 21 |
| side/mid 60 to 120 Hz dB | -55.3 | -64.5 to -47.8 | -71.6 to -41.2 | 21 |
| mono crossover Hz (side/mid above -20 dB; 20000 = mono) | 936 | 589 to 20000 | 260 to 20000 | 21 |
| tail vs key token cents | -12 | -52 to +16 | -205 to +423 | 11 |

Pitch drop tracked in 90% of the full kicks (18 with a valid fit). Medians of those: tracked from 60 ms at 9.6 st above the tail, fitted start A#6, time constant 41 ms, curvature 1.00, within 1 st of the tail after 162 ms.

Medoids: ref_efb1d8b3e4, ref_10504aecc4, ref_0156a41ec0, ref_9ab4bb18b3, ref_5926c52bdc. Outliers: 0.

#### hardtek

7 kick estimates from 6 drops of 3 private tracks (126 hits averaged; mix-extracted, half weight). Hypothesis: French free-party kick (adjacent, low priority).

![hardtek: tracked pitch curves and average spectrogram](img/analysis/hardtek.png)

| feature | median | IQR | 5 to 95 % | n |
|---|---|---|---|---|
| punch/tail boundary ms | 180 | 174 to 191 | 166 to 226 | 7 |
| gate hold ms | 306 | 207 to 324 | 191 to 331 | 7 |
| pitch tracked from ms | 45 | 31 to 74 | 30 to 105 | 7 |
| first tracked frame above tail st | 0.4 | 0.1 to 8.7 | -0.5 to 49.6 | 6 |
| fitted start Hz (extrapolated to onset) | 47 | 44 to 2568 | 39 to 3009 | 5 |
| pitch end Hz | 47.0 | 44.2 to 47.7 | 37.8 to 49.0 | 5 |
| pitch time constant ms | 36 | 9 to 528 | 6 to 1000 | 5 |
| pitch curvature | 1.00 | 0.87 to 1.00 | 0.46 to 1.00 | 5 |
| pitch settle ms (within 1 st) | 45 | 20 to 125 | 0 to 217 | 5 |
| pitch fit error cents | 8 | 7 to 35 | 7 to 88 | 5 |
| punch centroid Hz | 361 | 69 to 632 | 65 to 1223 | 7 |
| tail centroid Hz | 447 | 135 to 1133 | 112 to 2929 | 7 |
| tail rolloff 85 % Hz | 542 | 200 to 1639 | 125 to 5448 | 7 |
| tail flatness | 0.001 | 0.000 to 0.012 | 0.000 to 0.023 | 7 |
| harmonic to inharmonic dB | 10.4 | 8.2 to 10.9 | 8.1 to 14.1 | 6 |
| odd/even harmonics dB | +5.5 | +3.6 to +7.7 | +2.0 to +9.2 | 6 |
| harmonics within 30 dB | 13 | 11 to 15 | 8 to 79 | 6 |
| strongest bell Hz | 890 | 862 to 1185 | 816 to 1235 | 7 |
| strongest residual resonance Hz | 879 | 829 to 1146 | 480 to 1230 | 7 |
| comb cepstral strength | 4.8 | 4.0 to 7.6 | 3.6 to 9.0 | 7 |
| tail AM rate Hz | 15.2 | 11.8 to 17.8 | 9.8 to 19.0 | 7 |
| tail AM depth dB | 2.2 | 0.9 to 14.1 | 0.2 to 18.6 | 7 |
| tail AM depth % | 13 | 5 to 67 | 1 to 79 | 7 |
| tail FM rate Hz | 14.5 | 12.7 to 18.3 | 10.9 to 18.8 | 6 |
| tail FM depth cents | 332 | 97 to 617 | 64 to 743 | 6 |

Pitch drop tracked in 33% of the full kicks (too few for statistics).

Medoids: mix_hardtek_4_d1_g2, mix_hardtek_1_d3_g1, mix_hardtek_4_d1_g1, mix_hardtek_1_d2_g1, mix_hardtek_4_d2_g1. Outliers: 0.

#### hardtekk

Uses the hardtek data (see there). Hypothesis: German hardtekk kick (adjacent, low priority).

<!-- auto:end -->
