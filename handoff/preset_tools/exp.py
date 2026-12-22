"""Scratch: try parameter overrides on a preset. Reference F#1 (Uptempo F#2) features plus the bus argument.
usage: exp.py preset.json [key=value ...]   (worktree root, toolchain on PATH, PYTHONPATH=tools)"""
import json
import subprocess
import sys
import tempfile
import warnings
from pathlib import Path

import numpy as np
import soundfile as sf

warnings.simplefilter("ignore")
BPM = {"euphoric": 150, "raw": 160, "zaag": 160, "gabber": 175, "frenchcore": 200, "uptempo": 200}
KEYS = ["lufs_integrated", "crest_db", "spec_centroid_tok_hz", "spec_centroid_punch_hz", "spec_centroid_50ms_hz",
        "spec_centroid_100ms_hz", "spec_centroid_tail_hz", "harm_count_minus30db", "harm_hnr_db", "comb_strength"]
CLI = str(Path("build-clang/render_cli/render_cli.exe").resolve())
TMP = Path(tempfile.gettempdir())


def main():
    from kicklab.analyze import analyze_signal
    src = json.loads(Path(sys.argv[1]).read_text())
    style = src["metadata"]["style"]
    want = None
    for kv in sys.argv[2:]:
        k, v = kv.split("=", 1)
        if k == "busarg":
            want = float(v)
            continue
        try:
            v = json.loads(v)
        except Exception:
            pass
        src["params"][k] = v
        for m in src.get("macros", []):
            m["targets"] = [t for t in m["targets"] if t["param"] != k]
    note = "F#2" if style == "uptempo" else "F#1"
    tgt = json.load(open(f"data/targets/{style}.json"))["features"]
    f = TMP / "km_exp.json"
    o = TMP / "km_exp.wav"
    b = json.loads(json.dumps(src))
    b["params"]["busClip.enabled"] = False
    f.write_text(json.dumps(b))
    subprocess.run([CLI, "--preset", str(f), "--note", note, "--bpm", str(BPM[style]), "--quality", "live",
                    "--out", str(o)], check=True, capture_output=True)
    y, _ = sf.read(o, always_2d=True, dtype="float32")
    pk = float(np.max(np.abs(y)))
    arg = pk * 10 ** (src["params"]["busClip.drive"] / 20)
    if want is not None:
        src["params"]["busClip.drive"] = max(0.0, 20 * np.log10(want / pk))
        for m in src.get("macros", []):
            m["targets"] = [t for t in m["targets"] if t["param"] != "busClip.drive"]
        arg = pk * 10 ** (src["params"]["busClip.drive"] / 20)
    f = TMP / "km_exp.json"
    f.write_text(json.dumps(src))
    o = TMP / "km_exp.wav"
    subprocess.run([CLI, "--preset", str(f), "--note", note, "--bpm", str(BPM[style]), "--quality", "reference",
                    "--out", str(o)], check=True, capture_output=True)
    data, sr = sf.read(o, always_2d=True, dtype="float32")
    x = data[:, 0]
    nz = np.nonzero(x)[0]
    r = analyze_signal(data[: int(nz[-1]) + 2], sr, "kick", BPM[style], None, use_pesto=False)
    out = [f"busarg {arg:5.2f} ({src['params']['busClip.drive']:.1f} dB)"]
    for k in KEYS:
        t = tgt.get(k)
        v = float(r.get(k, np.nan))
        flag = "" if not t or (t["iqr"][0] <= v <= t["iqr"][1]) else "*"
        out.append(f"{k.replace('spec_centroid_', 'c_').replace('_hz', '')} {v:.4g}{flag}")
    print(" | ".join(out))


if __name__ == "__main__":
    main()
