"""Scratch: analyse own renders with kicklab and compare with data/targets (never touches the library)."""
import json
import sys
import warnings
from pathlib import Path

import numpy as np
import soundfile as sf

warnings.simplefilter("ignore")

KEYS = [
    "duration_s", "seg_useful_ms", "seg_hold_ms", "seg_release_ms", "seg_boundary_ms", "seg_tok_ms",
    "pitch_start_midi", "pitch_midi_30ms", "pitch_midi_50ms", "pitch_midi_100ms", "pitch_midi_200ms",
    "pitch_tail_midi", "pitch_end_midi", "pitch_tau_ms", "pitch_settle_ms",
    "spec_centroid_tok_hz", "spec_centroid_punch_hz", "spec_centroid_tail_hz",
    "spec_centroid_50ms_hz", "spec_centroid_100ms_hz", "spec_centroid_200ms_hz", "spec_centroid_400ms_hz",
    "spec_rolloff_tail_hz", "spec_flatness_tail",
    "harm_count_minus30db", "harm_odd_even_db", "harm_hnr_db",
    "bell_1_hz", "bell_1_prom_db", "res_peak_1_hz", "comb_strength",
    "crest_db", "lufs_integrated", "lufs_short_term_max", "true_peak_dbtp", "sample_peak_dbfs",
]


def dc_after_100ms(x, sr):
    start = int(round(0.1 * sr))
    if len(x) < start + 8:
        return 0.0
    n = len(x) - start
    t = 2 * np.pi * np.arange(n) / (n - 1)
    w = 0.35875 - 0.48829 * np.cos(t) + 0.14128 * np.cos(2 * t) - 0.01168 * np.cos(3 * t)
    return abs(float(np.sum(w * x[start:]) / np.sum(w)))


def main():
    style = sys.argv[1]
    bpm = float(sys.argv[2])
    files = sys.argv[3:]
    from kicklab.analyze import analyze_signal
    from kicklab.features.pitch import pesto_available

    tgt = json.load(open(f"data/targets/{style}.json"))["features"]
    use_pesto = pesto_available()
    rows = {}
    extra = {}
    for f in files:
        data, sr = sf.read(f, always_2d=True, dtype="float32")
        x = data[:, 0].astype(np.float64)
        nz = np.nonzero(x)[0]
        L = int(nz[-1]) + 2 if len(nz) else len(x)
        kick = data[:L]
        r = analyze_signal(kick, sr, "kick", bpm, None, use_pesto=use_pesto)
        rows[f] = r
        extra[f] = (L / sr, float(np.max(np.abs(x[:L]))), dc_after_100ms(x[:L], sr))
    names = [Path(f).stem[-14:] for f in files]
    print(f"style {style} bpm {bpm} pesto {use_pesto}")
    print("%-24s %22s | " % ("feature", "target med [IQR]") + " ".join("%14s" % n for n in names))
    for k in KEYS:
        t = tgt.get(k)
        ts = "%8.4g [%6.4g %6.4g]" % (t["median"], t["iqr"][0], t["iqr"][1]) if t else "-"
        vals = []
        for f in files:
            v = rows[f].get(k, np.nan)
            try:
                v = float(v)
            except Exception:
                v = np.nan
            flag = ""
            if t and np.isfinite(v):
                lo, hi = t["iqr"]
                flag = "" if lo <= v <= hi else ("<" if v < lo else ">")
            vals.append("%13.4g%s" % (v, flag or " "))
        print("%-24s %22s | " % (k, ts) + " ".join(vals))
    prof = json.load(open(f"data/targets/{style}.json")).get("harmonic_profile_db")
    if prof:
        print("profile target", " ".join("%5.1f" % v for v in prof))
        for f, n in zip(files, names):
            a = rows[f].get("harm_profile_arr")
            if a is not None:
                print("profile %-6s" % n[-6:], " ".join("%5.1f" % v for v in a))
    for f, n in zip(files, names):
        L, pk, dc = extra[f]
        print(f"{n}: len {L:.3f} s peak {pk:.3f} dc100 {dc:.2e}")


if __name__ == "__main__":
    main()
