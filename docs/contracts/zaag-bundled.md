# Contract: two bundled presets with lanes, Zaag 02 and Zaag 03

Decisions D-590 to D-594, D-599 and D-600. Presets, tests and docs only: no engine code, no schema change, `zaag_01` and the other five stay as they are.

## Behaviour
1. `plugin/presets/zaag_02.json` and `zaag_03.json` are what `savePreset` writes, `verified` false. They render bit for bit like the accepted drafts at every quality.
2. Four macros each (D-600). The saved knobs give the saved parameters. No macro end has a graph issue, a true peak over the ceiling or a whole-kick level more than 4 dB from the saved kick at its home note (32 and 29).
3. The exception to the authoring rules is written into `plugin/presets/README.md`, for these two files only, with the measured price of each rule.

## Tests that change, and why each is no weaker
| Case | Today | Change |
|---|---|---|
| "lanes without an acting target change no bit" (and its slow twin) | replaces all eight lanes with idle ones and compares with the preset as saved | compares with the preset without its lanes. For a preset without lanes that is the same render |
| "one revised host value is enough to be named as saved, a moved knob is not" | plants `value - 1.5` and expects that float back from a grid | rounds the planted value to the grid first. The comparisons stay exact |
| the four bundled row 7 cases (`checkRow7`, `checkRow7Rule`) | take a preset's own lanes off and add the test's | leave out a preset with a lane that acts on a sounding level, however little or late. Such a preset must be named in `kOwnLanes` and is judged by the new case. The six presets without lanes are checked by name, so none of them can leave |
| "offline: the first note is the reference render" | expects seven entries in the catalogue (six presets and Init) | expects nine. It judges every entry, so it covers the two new ones as well |

No cap, tolerance, golden file or existing list entry changes.

## New cases
| # | Case | Passes when |
|---|---|---|
| A | "row 7: a bundled preset with lanes of its own is judged as saved", one case per preset (fast, D-662), notes 24 to 47, 48 kHz | clean peak, reference DC and true peak are inside the caps of row 7 (clean peak switches the clippers off and with them all lanes of these two, so it says nothing about their lanes); live DC is inside the rule for a shipped kick, 1e-3 x max(1, peak) (P4-ENG-001), and the plain reading is printed next to it; live against reference is either inside 1 dB, or listed with its figure, at most 5 percent above it, and no worse than the worst constant level the lanes pass through (the rule of D-585) |
| B | the list of names | a preset with own lanes that is not named fails; a name without own lanes fails; a listed distance that is back inside the cap fails |
| C | "a bundled Zaag preset keeps its attack over the play range", every bundled preset of the style, reference, notes 24 to 47 | level of the first 10 ms against the whole kick: 150 to 1000 Hz at most 3 dB from the preset's own median over the notes; 1 to 4 kHz at most 4 dB below it |
| E | "any acting lane of a bundled preset counts as its own" | a lane of 0.4 dB and one that moves after 2 s count, a lane on a level that is off does not |
| F | "live DC of the bundled presets at 44.1, 88.2 and 96 kHz, as saved", all of them in five parts (D-662), notes 24 to 47 | inside the limit of P4-ENG-001, or listed with its figure in `kOverAtRate` (D-599): at most 5 percent above it, and off the list once as far inside the limit |
| G | "no macro end of a shipped preset has a graph issue, and the fitted presets keep their level" | behaviour 2, for the graph issues and the level. The true peak is judged by the existing case on usable macros, at note 30 and not at 32 and 29 |
| H | "live DC under the macros stays under its cap at the corners", one case per preset (fast, D-662), and eight slow cases "live DC over the macro positions" | at most 9.0 times the limit of P4-ENG-001 (D-600). Fast: all corners, 48 kHz, every third note. Slow, at 44.1, 48, 88.2 and 96 kHz: all corners and 24 positions in between on notes 24 to 47, Length in 40 steps on notes 24, 25, 37, 38 and 45, and the worst position a search found |
| I | "control for the macro cap: a Length that stops the kick early is over it" | Zaag 03 with its first macro ranges reads over 9.0 times |
| D | control for C | a made-up kick whose attack loses 4 dB on some notes is over the limit, the same kick without the loss is not |

## Proof
- Planted lane defects in the engine are caught by the row 7 cases before the change, and by the same cases and A after it.
- For the six presets without lanes the printed readings of the row 7 cases are the same before and after.
- The kick C is made for (the first draft of Zaag 02) fails it.
- New cases run with `ulimit -s 1024`.

## Not covered
The aliasing and the live cost of the two presets: no test has a limit for a whole preset. Live DC at 176.4 and 192 kHz, and macro positions other than those of H. The figures are in the README and in BLOCKERS.
