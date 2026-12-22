"""Scratch: descriptor table (reference, F#1; Uptempo F#2) from analyze output files, PR-body format.
usage: table.py new.txt [old.txt]   prints the markdown table of new, then the moves old -> new."""
import re
import sys

ROWS = [("hold ms", "seg_hold_ms", "%.0f"), ("release ms", "seg_release_ms", "%.1f"), ("tok ms", "seg_tok_ms", "%.1f"),
        ("pitch start midi", "pitch_start_midi", "%.0f"), ("pitch 100 ms", "pitch_midi_100ms", "%.1f"),
        ("pitch tail midi", "pitch_tail_midi", "%.1f"), ("pitch tau ms", "pitch_tau_ms", "%.0f"),
        ("pitch settle ms", "pitch_settle_ms", "%.0f"), ("centroid punch Hz", "spec_centroid_punch_hz", "%.0f"),
        ("centroid 50 ms Hz", "spec_centroid_50ms_hz", "%.0f"), ("centroid 100 ms Hz", "spec_centroid_100ms_hz", "%.0f"),
        ("centroid 200 ms Hz", "spec_centroid_200ms_hz", "%.0f"), ("centroid tail Hz", "spec_centroid_tail_hz", "%.0f"),
        ("rolloff tail Hz", "spec_rolloff_tail_hz", "%.0f"),
        ("harmonics above -30 dB", "harm_count_minus30db", "%.1f"), ("odd/even dB", "harm_odd_even_db", "%.1f"),
        ("crest dB", "crest_db", "%.2f"), ("LUFS", "lufs_integrated", "%.1f"), ("true peak dBTP", "true_peak_dbtp", "%.2f")]
STYLES = [("euphoric", "Euphoric 150"), ("raw", "Raw 160"), ("zaag", "Zaag 160"), ("gabber", "Gabber 175"),
          ("frenchcore", "Frenchcore 200"), ("uptempo", "Uptempo 200")]


def parse(path):
    out, style = {}, None
    for line in open(path, encoding="utf-8", errors="replace"):
        m = re.match(r"=== (\w+)", line)
        if m:
            style = m.group(1)
            out[style] = {}
            continue
        m = re.match(r"(\w+)\s+(-|\S+ \[\s*\S+\s+\S+\])\s*\|\s*(\S+)", line)
        if m and style:
            key, tgt, v = m.group(1), m.group(2), m.group(3)
            flag = v[-1] in "<>"
            v = float(v.rstrip("<>"))
            t = None
            tm = re.match(r"(\S+) \[\s*(\S+)\s+(\S+)\]", tgt)
            if tm:
                t = tuple(float(x) for x in tm.groups())
            out[style][key] = (v, flag, t)
    return out


def cell(d, key, fmt):
    v, flag, t = d[key]
    if v != v:
        return "n/a"
    s = (fmt % v) + ("*" if flag else "")
    if t:
        s += " / " + (fmt % t[0]) + " [" + (fmt % t[1]) + ", " + (fmt % t[2]) + "]"
    return s


new = parse(sys.argv[1])
old = parse(sys.argv[2]) if len(sys.argv) > 2 else None
print("| Descriptor | " + " | ".join(n for _, n in STYLES) + " |")
print("|---|" + "---|" * len(STYLES))
for label, key, fmt in ROWS:
    print(f"| {label} | " + " | ".join(cell(new[s], key, fmt) for s, _ in STYLES) + " |")
if old:
    print("\nMoves (old -> new; * outside IQR):")
    for s, n in STYLES:
        moves = []
        for label, key, fmt in ROWS:
            a, b = old[s][key], new[s][key]
            if a[0] != a[0] and b[0] != b[0]:
                continue
            if a[1] != b[1] or abs(a[0] - b[0]) > 0.05 * max(abs(a[0]), 1e-9) + 1e-9 and (fmt % a[0]) != (fmt % b[0]):
                moves.append(f"{label} {fmt % a[0]}{'*' if a[1] else ''} -> {fmt % b[0]}{'*' if b[1] else ''}")
        print(f"- {n}: " + ("; ".join(moves) if moves else "unchanged"))
