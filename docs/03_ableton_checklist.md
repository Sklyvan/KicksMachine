# Ableton Live test checklist

This is the list of checks you run yourself to see that KicksMachine behaves inside Ableton Live 12 on Windows.
Every test in it is manual: no script and no CI job runs them.
The tests never block progress: each finding becomes an entry for wave 4 (the fix round), and work continues meanwhile.

Run it twice: at checkpoint A (end of wave 2, the presets play in Live) and at the milestone (end of wave 3, saved sets work).

## Before you start

- Install the build under test with `docs/FOR_JOAN.md` item 2.
- In Live open Settings (Preferences in older versions), Plug-Ins: turn on "Use VST3 Plug-in System Folders", click "Rescan".
- In Settings, Audio set the sample rate to 48 kHz. 44.1 kHz is unproven until feature P1-ENG-007 passes.
- Note which build you are testing (commit or CI run number): it goes in the Build column under Results.

## Checks

At checkpoint A an item that is not available yet is skipped, not failed.
"Tail" means the long pitched part of a kick that follows the initial hit.

- [ ] **1. Load in Live 12.**
  Available from: checkpoint A.
  1. In a new set, open Plug-Ins, VST3 in the browser and drag KicksMachine (vendor Sklyvan) onto a MIDI track.
  2. Arm the track and open the plugin window (the wrench button on the device).
  3. Press M (computer keyboard plays MIDI), Z twice (two octaves down), then A a few times.

  Expected: it is listed as an instrument, loads without an error, the window opens and each key press gives one kick.
  If not, note: the error text and Live version; is `KicksMachine.vst3` in `C:\Program Files\Common Files\VST3`?
- [ ] **2. Load in the Live 13 beta.**
  Available from: checkpoint A.
  1. In the beta, turn on the VST3 system folders and rescan (as above). If you have no beta, leave this item unrun.
  2. Repeat item 1, then close and reopen the plugin window.

  Expected: the same as in Live 12.
  If not, note: the beta version, any crash report, and whether Live 12 does the same (the beta may be at fault).
- [ ] **3. MIDI clip in key: the tail follows the note.**
  Available from: checkpoint A.
  1. In the plugin window, choose "Euphoric 01 (unverified)" from the preset drop-down at the top. Set 150 BPM and create a MIDI clip (a block of notes on the timeline).
  2. Draw F1, A1, C2 one bar apart. Live names octaves one lower, so in its piano roll draw F0, A0, C1 (MIDI notes 29, 33, 36).
  3. Put Live's Tuner effect after KicksMachine and play the clip.

  Expected: three rising tail pitches. If the Tuner locks on, it reads F, A, C (about 43.7, 55 and 65.4 Hz).
  If not, note: the preset, the note drawn and what the Tuner or your ears got.
- [ ] **4. Tempo changes.**
  Available from: checkpoint A.
  1. Choose "Frenchcore 01 (unverified)" from the preset drop-down at the top of the plugin window (its tail length is set in beats) and loop a clip with one note per bar.
  2. While it plays, change the tempo from 150 to 200 BPM, then to 100.

  Expected: from the next hit the tail is shorter in time at 200 and longer at 100. No click, cut-off or stuck sound.
  If not, note: the two tempos, and whether the tail never changed or changed in the middle of a kick.
- [ ] **5. Freeze and flatten.**
  Available from: checkpoint A.
  1. Loop four bars with a few notes and listen. Freeze renders the track to audio and plays that instead of the plugin.
  2. Right-click the track title, Freeze Track, and play.
  3. Flatten replaces the plugin with that audio: right-click, Flatten (Bounce Track in Place from Live 12.2). Ctrl+Z undoes it.

  Expected: by ear, frozen and flattened audio match playback: same kicks, places, pitch and tail length. Single hits may be up to about 0.5 dB louder or quieter (see "Live and stored hits" below).
  If not, note: which step differed and how (missing hit, late, cut off, different tone).
- [ ] **6. Export.**
  Available from: checkpoint A.
  1. Switch to Arrangement view (Tab), drag over four bars of kicks to select them, then export (File, Export Audio/Video) as WAV at 48 kHz. Use clips in the Arrangement; if the Back to Arrangement button is lit, click it first, or a playing Session clip replaces the Arrangement clips in the export. Drag the file onto a new audio track and turn Warp off in its clip view, so Live does not stretch it.
  2. Play the file and the MIDI track one at a time and compare sound and timing.
  3. Change the buffer size (samples per request from Live; Settings, Audio, maybe under Hardware Setup) and export again.

  Expected: by ear, both files match playback and each other, with kicks on the same grid lines. They are not identical sample by sample, and single hits may differ by up to about 0.5 dB (see "Live and stored hits" below).
  If not, note: both buffer sizes and what differs.
  Extra, to find out whether Live tells the plugin about the export: make a clip with only two hits, same note and velocity, two bars apart. Save the set, close and reopen it, and export without playing first. Lay the first hit of the file exactly over the second and invert the phase of one of them (Utility device). Silence, or nearly, means Live does tell it. Please note the result either way.
  Extra 2, volume jumps inside kicks: one kick per beat for four bars at 150 BPM, all the same note. Click Configure on the device, move Master Gain in the plugin window so Live lists it, click Configure. In Arrangement view draw steps for it between 0 dB and -12 dB, each about 25 ms after a kick starts: after kick 1 down, after kick 2 up, and so on. Export with a buffer of 64 samples, then with 2048 (or the largest you have). Expected in both files: kick 1 begins loud and drops shortly after its start, kick 2 begins quiet and rises, kick 3 as kick 1, and so on to the end, without a click at the step. If not, note the buffer size and which kicks are wrong.
- [ ] **7. Save and reload the set.**
  Available from: the milestone.
  1. Choose another preset from the preset drop-down at the top of the plugin window, move two macro knobs (one knob that moves several settings) and listen.
  2. Save the set, quit Live, reopen the set.
  3. Play it, then change the buffer size and play again.

  Expected: the same preset, the same knob positions and the same sound, with no error.
  If not, note: which values came back wrong and the Live version.
- [ ] **8. Macro automation.**
  Available from: checkpoint A.
  1. Choose "Euphoric 01 (unverified)" from the preset drop-down: a new instance starts on Init, whose knobs all read "unused" and cannot be moved. On the device click Configure, move a macro knob that has a name so Live lists it (Macro 1 to 8), click Configure.
  2. In Arrangement view press A (Shift+A with the computer keyboard on) and draw a ramp for it over four bars of kicks.
  3. Play (automation is Live moving the knob along your line).

  Expected: the knob follows the line and the sound changes from one hit to the next, with no clicks.
  If not, note: the preset, the macro and whether the knob or only the sound failed to move.
- [ ] **9. CPU at 48 kHz and 128 samples.**
  Available from: checkpoint A.
  1. Set 48 kHz, buffer 128. Read Live's CPU meter (top right) while an empty set plays: this is the baseline.
  2. Add one instance, one kick per beat at 150 BPM, looped; read the meter after a few bars.
  3. Duplicate the track (Ctrl+D) up to 20 instances and read it again.

  Expected: one instance raises the meter by at most 5 points over the baseline; with 20 instances the meter stays below 50 percent and you hear no crackles or dropouts. Budgets, as context only: cached playback (a stored kick replayed) under 0.3 percent of one core, live (computed on the fly) under 5 percent.
  If not, note: the three readings, the preset and your processor model. The meter is not the Task Manager figure.
- [ ] **10. CPU at 48 kHz and 64 samples.**
  Available from: checkpoint A.
  1. Keep the set from item 9 and set the buffer to 64.
  2. Read the CPU meter with one instance (one kick per beat at 150 BPM), then with 20 instances.

  Expected: as in item 9: one instance at most 5 points over the baseline, 20 instances below 50 percent (budgets: cached under 0.3 percent, live under 5 percent of one core), no crackles.
  If not, note: both readings, and whether it was fine at 128.

## Known behaviour, not a bug

- A kick ignores note-off (the MIDI message for a released key): it plays its full length however short the note is, so it may ring on after you stop the clip. Other MIDI messages are ignored too.
- A parameter, preset or tempo change is heard on the next hit. Only automation of Master Gain and of the width controls, also through a macro, moves a kick already sounding.
- Reported latency is about 1.6 ms: the built-in peak limiter (it keeps the level under full scale) looks that far ahead. Live compensates for it.
- A kick that is cut off while it sounds (device switched off, sample rate changed) can end in one click, with a peak slightly over full scale between two samples.
- There is no designed UI yet: the window is plain controls. The sound is mono (the same left and right).
- Presets are marked unverified: written by hand, not yet fitted to measurements or approved by ear.
- **Live and stored hits:** the first hit of each new sound, note or tempo is computed on the fly (live), and so is the first one after a reload or a buffer change. Once a stored version is ready, later hits replay it. A live hit can be up to about 0.5 dB louder. When Live renders faster than real time (freeze, export), several hits can be live before the stored version is ready, and while a macro is automated every hit can be. So two exports of one set can differ slightly. This does not happen if Live tells the plugin that it is exporting: then every hit is the stored version, the first one too, and two exports are identical. Whether Live does that is not known; it reportedly does not.
- While a macro knob controls a parameter, that parameter's own slider or automation does nothing: the knob sets it. The parameter list in the plugin window greys it out and names the macro. Automate the macro knob instead.
- A set saved with a build before the full state (feature P5-PLG-004) opens as "Init": its slider and knob positions come back, but not the rest of the preset, so it sounds different. Choose the preset again (this also resets the knobs you moved) and save the set. When a later version changes a preset, an older set keeps its sound and shows the name with "(as saved)".

## Results

Fill in your own copy, or send the same fields to the orchestrator. Do not commit rows or ticked boxes: this file stays blank.

| Date | Build | Live version | Item | Pass or fail | Note |
|---|---|---|---|---|---|
