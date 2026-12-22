# The six milestone designs (D-412). Read by gen_presets.py. Descriptions and README rows are templates
# filled from the parameters ({wave:L}, {shp:G}, {bells:R:POS}, {hz:eqNN}, {db:eqNN}, {p:key}).
#
# Argument rule (plan section 4, PR #67 review): every shaper group argument (graph level walk) and the
# bus clipper argument (measured bus input peak x busClip.drive) at most 16 (+24 dB), at the saved state
# and with each macro alone at either end of its travel (check_args.py). Gain staging: a level macro
# acts after the layer's shaper (outGain) or stops at the saved level; drive macros stop at the cap.

PLAY = "F1 to C2"

# Bus clipper drives: the largest that keeps the bus argument at most 15.8 in every gate state
# (check_args.py), and the frenchcore tail level that keeps its clipper's judged input near 1.
BUS_EUPHORIC = 10.4
BUS_ZAAG = 12.5
BUS_FRENCHCORE = 24.2
TAIL_FRENCHCORE = -28.2

# ---------------------------------------------------------------- Euphoric (150 BPM)
p = base(0.774)
layer(p, "tick", level=-14.0, waveform="triangle", startPhase=0.0, keyTrack=0.0, fixedNote=84, pitchStart=24.0,
      pitchTime=2.0, pitchTension=0.5, ampAttack=0.0, ampHold=0.0, ampDecay=4.0, ampTension=0.5, repitch=False)
layer(p, "punch", level=-3.0, waveform="sine", startPhase=0.0, keyTrack=1.0, pitchStart=60.0, pitchTime=220.0,
      pitchTension=1.0, ampAttack=0.3, ampHold=5.0, ampDecay=110.0, ampTension=0.6, repitch=False)
layer(p, "tail", level=-1.0, waveform="sine", startPhase=0.0, keyTrack=1.0, pitchStart=48.0, pitchTime=300.0,
      pitchTension=1.0, ampAttack=3.0, ampHold=430.0, ampDecay=190.0, ampTension=0.5, repitch=True)
bell(p, 1, "punch", 0, "bell", 500.0, 6.0, 0.8)
shaper(p, "B", "punch", 1, "overdrive", 13.9)
bell(p, 2, "tail", 0, "bell", 420.0, 4.0, 0.8)
shaper(p, "A", "tail", 1, "tanh", 15.0)
bell(p, 3, "tail", 2, "bell", 250.0, 8.0, 0.7)
bell(p, 4, "tail", 2, "lowCut", 80.0, q=0.707)
p["busClip.drive"] = BUS_EUPHORIC
p["busClip.ceiling"] = -0.3
md = [
    ("Punch", 0.75, [("punch.level", -12.0, 0.0)]),
    ("Tail", 0.55, [("tail.ampHold", 100.0, 700.0), ("tail.ampDecay", 80.0, 280.0)]),
    ("Drive", 0.78, [("shpA.drive", 6.0, 17.5)]),
    ("Boost", 0.727, [("eq02.gain", 0.0, 5.5)]),
    ("Body", 0.889, [("eq03.gain", 0.0, 9.0)]),
]
write("Euphoric 01", "euphoric", "hardstyle", 150,
      "{Wave:tail} tail with the main pitch drop, a gentle boost near {hz:eq02} Hz before one {shp:A}, repitched "
      "per note; a short {wave:punch} punch through {shp:B} and a tick on top; body bell after the saturator; "
      "bus clip last.", ["hardstyle", "euphoric", "milestone"], p, md, PLAY,
      "{wave:tail} tail carrying the pitch drop, gentle boost near {hz:eq02} Hz into one {shp:A}, repitched per "
      "note; {wave:punch} punch through {shp:B} and a tick; body bell and low cut after the saturator; bus clip")

# ---------------------------------------------------------------- Raw (160 BPM)
p = base(0.46)
layer(p, "tick", level=-12.0, waveform="triangle", startPhase=0.0, keyTrack=0.0, fixedNote=88, pitchStart=24.0,
      pitchTime=2.0, pitchTension=0.5, ampAttack=0.0, ampHold=0.0, ampDecay=3.0, ampTension=0.5, repitch=False)
layer(p, "punch", level=0.0, waveform="sine", startPhase=0.0, keyTrack=1.0, pitchStart=66.0, pitchTime=380.0,
      pitchTension=1.0, ampAttack=0.3, ampHold=40.0, ampDecay=130.0, ampTension=0.5, repitch=False)
layer(p, "tail", level=-3.0, waveform="triangle", startPhase=0.0, keyTrack=1.0, pitchStart=66.0, pitchTime=380.0,
      pitchTension=1.0, ampAttack=2.0, ampHold=390.0, ampDecay=40.0, ampTension=0.6, repitch=True)
bell(p, 1, "punch", 0, "bell", 600.0, 6.0, 1.0)
shaper(p, "B", "punch", 1, "hard", 13.0)
bell(p, 5, "punch", 2, "lowCut", 60.0, q=0.707)
p["flanger.enabled"] = True
p["flanger.route"] = "punch"
p["flanger.position"] = 3
p["flanger.keyTrack"] = True
p["flanger.k"] = 0.5
p["flanger.feedback"] = 0.5
p["flanger.polarity"] = "negative"
p["flanger.mix"] = 0.35
bell(p, 2, "tail", 0, "bell", 450.0, 9.0, 1.5)
shaper(p, "A", "tail", 1, "overdrive", 11.0)
bell(p, 6, "tail", 2, "bell", 300.0, 8.0, 0.7)
bell(p, 3, "tail", 2, "lowCut", 80.0, q=0.707)
bell(p, 4, "tail", 2, "highCut", 1500.0, q=0.707)
p["busClip.ceiling"] = -0.3
md = [
    ("Punch", 1.0, [("punch.level", -15.0, 0.0)]),
    ("Growl", 0.25, [("eq02.freq", 300.0, 900.0)]),
    ("Drive", 0.8, [("shpA.drive", 0.0, 13.5), ("busClip.drive", 0.0, 9.5)]),
    ("Boost", 0.818, [("eq02.gain", 0.0, 11.0)]),
    ("Flange", 0.35, [("flanger.mix", 0.0, 1.0)]),
]
write("Raw 01", "raw", "rawstyle", 160,
      "{Wave:tail} tail with a long pitch drop, a boost near {hz:eq02} Hz before an {shp:A} shaper, low-passed; "
      "a loud {wave:punch} punch on the same drop through a {shp:B} and a static flanger used as a filter; "
      "bus clip last. Growl moves the boost bell from 300 to 900 Hz.", ["rawstyle", "raw", "milestone"], p, md, PLAY,
      "{wave:tail} tail, boost near {hz:eq02} Hz into {shp:A}, low-passed; {wave:punch} punch on the same long "
      "drop through a {shp:B} and a static flanger used as a filter; Growl moves the boost bell 300 to 900 Hz")

# ---------------------------------------------------------------- Zaag (160 BPM)
p = base(0.39)
layer(p, "punch", level=-6.0, waveform="sine", startPhase=0.25, keyTrack=1.0, pitchStart=48.0, pitchTime=60.0,
      pitchTension=0.8, ampAttack=0.3, ampHold=0.0, ampDecay=40.0, ampTension=0.6, repitch=False)
layer(p, "tail", level=0.0, waveform="square", startPhase=0.0, keyTrack=1.0, pitchStart=0.0, pitchTime=50.0,
      pitchTension=0.5, ampAttack=1.0, ampHold=400.0, ampDecay=20.0, ampTension=0.5, repitch=True)
bell(p, 1, "tail", 0, "bell", 800.0, 4.0, 0.8)
shaper(p, "A", "tail", 1, "hard", 16.0)
post = [(46.0, 2.0, 2.0), (277.0, 5.0, 8.0), (370.0, -6.0, 8.0), (555.0, 6.0, 8.0), (740.0, -5.0, 6.0),
        (1110.0, 5.0, 6.0), (1480.0, -6.0, 6.0), (2220.0, 4.0, 5.0), (2960.0, -5.0, 5.0),
        (3700.0, 3.0, 5.0), (5200.0, -4.0, 4.0)]
for i, (f, g, q) in enumerate(post):
    bell(p, 2 + i, "tail", 2, "bell", f, g, q)
bell(p, 13, "tail", 2, "highShelf", 600.0, 10.0, 0.707)
bell(p, 14, "tail", 3, "highCut", 4000.0, q=0.707)
bell(p, 15, "tail", 3, "lowCut", 80.0, q=0.707)
bell(p, 16, "punch", 0, "lowCut", 50.0, q=0.707)
bell(p, 17, "punch", 0, "bell", 600.0, 4.0, 1.0)
p["shpA.outGain"] = -3.0
p["busClip.drive"] = BUS_ZAAG
p["busClip.ceiling"] = -0.3
md = [
    ("Tail", 1.0, [("tail.level", -15.0, 0.0)]),
    ("Drive", 0.8, [("shpA.drive", 6.0, 16.5)]),
    ("Bells", 0.5, [("eq03.gain", 0.0, 10.0), ("eq05.gain", 0.0, 12.0), ("eq07.gain", 0.0, 10.0)]),
    ("Boost", 0.727, [("eq01.gain", 0.0, 5.5)]),
    ("Sub", 0.333, [("eq02.gain", 0.0, 6.0)]),
    ("Shine", 0.952, [("eq13.gain", 0.0, 10.5)]),
]
write("Zaag 01", "zaag", "rawstyle", 160,
      "{Wave:tail} tail into a {shp:A} with a mid boost before it, and {bells:tail:2} static bells and a high "
      "shelf after it hunting harmonics; a short {wave:punch} punch as its own layer; hard cut at one beat.",
      ["rawstyle", "zaag", "milestone"], p, md, PLAY,
      "{wave:tail} tail into a {shp:A}, {bells:tail:2} static bells and a high shelf after it, little sub; short "
      "{wave:punch} punch as its own layer; hard cut at one beat")

# ---------------------------------------------------------------- Gabber (175 BPM)
p = base(0.6)
layer(p, "tail", level=0.0, waveform="sine", startPhase=0.25, keyTrack=1.0, pitchStart=38.0, pitchTime=260.0,
      pitchTension=0.7, ampAttack=0.5, ampHold=300.0, ampDecay=150.0, ampTension=0.5, repitch=True)
shaper(p, "A", "tail", 0, "overdrive", 20.0)
bell(p, 1, "tail", 1, "highCut", 500.0, q=0.707)
p["busClip.drive"] = 3.0
p["busClip.ceiling"] = -0.3
md = [
    ("Punch", 0.6, [("tail.pitchStart", 18.0, 48.0)]),
    ("Tail", 0.5, [("tail.ampHold", 100.0, 500.0)]),
    ("Drive", 0.833, [("shpA.drive", 0.0, 24.0)]),
    ("Sweep", 0.5, [("tail.pitchTime", 120.0, 400.0)]),
]
write("Gabber 01", "gabber", "hardcore", 175,
      "Single long 909-style {wave:tail} with a pitch drop, driven through {shp:A} towards a square and low-passed.",
      ["hardcore", "gabber", "milestone"], p, md, PLAY,
      "one long 909-style {wave:tail} with a pitch drop, driven through {shp:A} towards a square and low-passed")

# ---------------------------------------------------------------- Frenchcore (200 BPM)
p = base(0.25)
layer(p, "punch", level=0.0, waveform="sine", startPhase=0.25, keyTrack=1.0, pitchStart=70.0, pitchTime=120.0,
      pitchTension=0.3, ampAttack=0.3, ampHold=20.0, ampDecay=110.0, ampTension=0.5, repitch=False)
layer(p, "tail", level=TAIL_FRENCHCORE, waveform="square", startPhase=0.0, keyTrack=1.0, pitchStart=60.0,
      pitchTime=150.0, pitchTension=0.4, ampAttack=2.0, ampHold=0.0, lengthMode="beats", ampHoldBeats=1.25,
      ampDecay=25.0, ampTension=0.5, repitch=True)
shaper(p, "B", "punch", 0, "tanh", 12.0, out=-12.0)
bell(p, 5, "tail", 0, "highShelf", 300.0, 12.0, 0.707)
bell(p, 6, "tail", 0, "lowCut", 100.0, q=0.707)
shaper(p, "A", "tail", 1, "hard", 21.6, out=-12.0)
bell(p, 1, "tail", 2, "bell", 1000.0, 8.0, 1.0)
bell(p, 2, "tail", 2, "bell", 46.0, 6.0, 3.0)
bell(p, 3, "tail", 2, "bell", 300.0, -6.0, 1.0)
bell(p, 4, "tail", 3, "highCut", 8000.0, q=0.707)
p["busClip.drive"] = BUS_FRENCHCORE
p["busClip.ceiling"] = -0.3
md = [
    ("Punch", 0.8, [("punch.level", -12.0, 3.0)]),
    ("Length", 0.8, [("tail.ampHoldBeats", 0.25, 1.5)]),
    ("Drive", 0.9, [("shpA.drive", 0.0, 24.0)]),
    ("Sub", 0.4, [("eq02.gain", 0.0, 10.0)]),
    ("Boost", 0.857, [("eq05.gain", 0.0, 14.0)]),
]
write("Frenchcore 01", "frenchcore", "hardcore", 200,
      "{Wave:punch} punch with a fast drop into a {shp:B}; buzzy {wave:tail} tail held for a tempo-relative "
      "length ({p:tail.ampHoldBeats} beats), a high shelf and a low cut before a {shp:A}, then a mid bell, a "
      "static resonant sub bell and a cut near 300 Hz; bus clip last.", ["hardcore", "frenchcore", "milestone"], p, md, PLAY,
      "{wave:punch} punch through a {shp:B}; {wave:tail} tail held {p:tail.ampHoldBeats} beats (tempo-relative), "
      "high shelf and low cut into a {shp:A}, then a mid bell, static resonant sub bell and a cut near 300 Hz; "
      "bus clip last")

# ---------------------------------------------------------------- Uptempo (200 BPM, played D2 to A#2)
p = base(0.6)
layer(p, "rumble", level=-10.0, waveform="sine", startPhase=0.0, keyTrack=1.0, octave=-1, pitchStart=0.0,
      ampAttack=5.0, ampHold=380.0, ampDecay=120.0, ampTension=0.5, repitch=False)
layer(p, "punch", level=0.0, waveform="sine", startPhase=0.25, keyTrack=1.0, octave=-1, pitchStart=42.0,
      pitchTime=90.0, pitchTension=0.2, ampAttack=0.3, ampHold=10.0, ampDecay=90.0, ampTension=0.5, repitch=False)
layer(p, "tail", level=-12.0, waveform="triangle", startPhase=0.0, keyTrack=1.0, octave=-1, pitchStart=36.0,
      pitchTime=150.0, pitchTension=0.7, ampAttack=5.0, ampHold=380.0, ampDecay=100.0, ampTension=0.5, repitch=True)
shaper(p, "B", "punch", 0, "tanh", 9.0)
bell(p, 1, "tail", 0, "bell", 46.0, 12.0, 1.5)
shaper(p, "A", "tail", 1, "hard", 6.0)
bell(p, 6, "tail", 2, "bell", 600.0, 12.0, 0.8)
bell(p, 3, "tail", 2, "lowCut", 120.0, q=0.707)
bell(p, 2, "tail", 2, "highCut", 6000.0, q=0.707)
bell(p, 5, "rumble", 0, "lowCut", 35.0, q=0.707)
p["busClip.ceiling"] = -0.3
md = [
    ("Punch", 0.8, [("punch.level", -12.0, 3.0)]),
    ("Tail", 0.5, [("tail.ampHold", 100.0, 660.0)]),
    ("Drive", 0.84, [("shpA.drive", 0.0, 19.0), ("busClip.drive", 0.0, 9.0)]),
    ("Boost", 0.828, [("eq01.gain", 0.0, 14.5)]),
    ("Sub", 0.533, [("rumble.level", -30.0, 0.0)]),
]
write("Uptempo 01", "uptempo", "uptempo", 200,
      "Played on D2 to A#2, the tail sounds an octave lower. {Wave:rumble} sub, a {wave:punch} punch layer and a "
      "{wave:tail} tail layer; maximum bass boost at the kick frequency into a {shp:A}, mid bell after it, soft "
      "clip last.", ["uptempo", "milestone"], p, md, "D2 to A#2 (tail sounds an octave lower)",
      "{wave:rumble} sub, {wave:punch} punch and {wave:tail} tail layers; maximum bass boost at the kick frequency "
      "into a {shp:A}; mid bell after it; bus clip last")
