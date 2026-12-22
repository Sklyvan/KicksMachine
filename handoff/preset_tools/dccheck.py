"""Scratch: the live-voice DC check of test_live_voice_dc_p4.cpp on one preset, with optional overrides.
usage: dccheck.py preset.json [key=value ...]   (run from the worktree root, toolchain on PATH)"""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
import soundfile as sf

sys.path.insert(0, str(Path(__file__).parent))
from analyze_renders import dc_after_100ms  # noqa: E402

src = json.loads(Path(sys.argv[1]).read_text())
for kv in sys.argv[2:]:
    k, v = kv.split("=", 1)
    try:
        v = json.loads(v)
    except Exception:
        pass
    src["params"][k] = v
    for m in src.get("macros", []):  # an override wins over a macro mapping
        m["targets"] = [t for t in m["targets"] if t["param"] != k]
tmp = Path(tempfile.gettempdir()) / "km_dccheck.json"
tmp.write_text(json.dumps(src))
worst = 0.0
for note in ("29", "36"):
    for q in ("eco", "live", "livehq"):
        out = Path(tempfile.gettempdir()) / f"km_dc_{note}_{q}.wav"
        subprocess.run([str(Path("build-clang/render_cli/render_cli.exe").resolve()), "--preset", str(tmp), "--note", note, "--bpm", "150",
                        "--quality", q, "--out", str(out)], check=True)
        x, sr = sf.read(out, dtype="float32")
        x = x.astype(np.float64)
        nz = np.nonzero(x)[0]
        L = int(nz[-1]) + 2 if len(nz) else len(x)
        k = x[:L]
        pk = float(np.max(np.abs(k)))
        dc = dc_after_100ms(k, sr)
        lim = 1e-3 * max(1.0, pk)
        worst = max(worst, dc / lim)
        print(f"note {note} {q:7s} peak {pk:.3f} dc {dc:.2e} {'FAIL' if dc >= lim else 'ok'}")
print(f"worst ratio {worst:.2f}")
