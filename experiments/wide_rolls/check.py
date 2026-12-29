"""Live figures per roll: offset, tail pitch, fundamental, level. Same definitions as tests/TailPitch.h and test_roll.cpp.

python experiments/wide_rolls/check.py FIRST_SEED COUNT [START ...]      (48 kHz, notes C1 to B2, the preset's own tempo)
"""

import json
import sys
import tempfile
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import roll
from kicklab.fit import engine

SR = engine.SR
NOTES = tuple(range(24, 48))


def pitch(x: np.ndarray, f0: float, a: int, b: int) -> tuple[float, float]:
    """Cents off f0 and the share of the fundamental."""
    n = round(2 * SR / f0)
    hop = max(1, n // 16)
    w = 0.5 - 0.5 * np.cos(2 * np.pi * (np.arange(n) + 0.5) / n)
    at = np.arange(a, b - n + 1, hop)
    s = np.array([(w * x[i : i + n] * np.exp(-2j * np.pi * f0 * np.arange(i, i + n) / SR)).sum() for i in at])
    energy = sum(2 * (w * x[i : i + n] ** 2).sum() / w.sum() for i in at)
    amp2, ph = (2 * abs(s) / w.sum()) ** 2, np.unwrap(np.angle(s))
    m, p = (amp2 * at).sum() / amp2.sum(), (amp2 * ph).sum() / amp2.sum()
    f = f0 + (amp2 * (at - m) * (ph - p)).sum() / (amp2 * (at - m) ** 2).sum() * SR / 2 / np.pi
    return 1200 * np.log2(max(f, 1.0) / f0), float(np.sqrt(amp2.sum() / energy))


def figures(e: engine.Engine, doc: dict, home: int, bpm: float) -> dict:
    v = doc["params"]
    xs = e.render(
        [v] * len(NOTES),
        extra=[{"note": n, "quality": "live", "seconds": v["voice.length"], "bpm": bpm} for n in NOTES],
    )
    dc, tail, share = [], [], []
    for n, x in zip(NOTES, xs, strict=True):
        dc.append(engine.dc_after_100ms(x) / (engine.DC_LIMIT * max(1.0, abs(x).max())))
        f0 = 440 * 2 ** ((n - 69) / 12)
        end = v["voice.length"] - 0.05
        if v["rumble.enabled"]:
            end = min(end, 0.001 * (v["tail.ampAttack"] + v["tail.ampHold"]))
        b, a = int(end * SR), int(0.25 * SR)
        period = round(2 * SR / f0)
        if a + period + 4 * max(1, period // 16) > b:
            a = int(0.15 * SR)
        short = a + period + 4 * max(1, period // 16) > b
        c, s = (np.nan, np.nan) if short else pitch(x, f0, a, b)
        tail.append(c)
        share.append(s)
    h = NOTES.index(home)
    x = xs[h]
    rms = 20 * np.log10(np.sqrt((x[: int(0.25 * SR)] ** 2).mean()) + 1e-9)
    worst = int(np.argmax(dc))
    return {"dc": dc[worst], "dc_note": NOTES[worst], "dc_home": dc[h], "cents": np.nanmax(np.abs(tail)), "cents_home": tail[h],
            "share": np.nanmin(share), "share_home": share[h], "rms": rms, "unread": int(np.isnan(tail).sum())}  # fmt: skip


def main() -> None:
    first, count = int(sys.argv[1]), int(sys.argv[2])
    with tempfile.TemporaryDirectory() as t, engine.Engine(30) as e:
        schema = roll.read_schema(str(engine.find_render_cli()), Path(t) / "s.json")
        print(
            "| Kick | DC, worst note | DC, home | Tail off, worst | Tail off, home | Fundamental, least | home | Level, home |"
        )
        print("|---|---|---|---|---|---|---|---|")
        for start in sys.argv[3:] or roll.STARTS:
            home, bpm = roll.STARTS[start]
            own = json.loads((roll.ROOT / f"plugin/presets/{start}.json").read_text("utf-8"))
            rows = [(f"`{start}`", own, {})]
            rows += [(f"roll {s}", *roll.roll(start, s, schema)) for s in range(first, first + count)]
            for name, doc, log in rows:
                f = figures(e, doc, home, bpm)
                print(f"| {name} | {f['dc']:.1f} ({f['dc_note']}) | {f['dc_home']:.1f} | {f['cents']:.1f} | {f['cents_home']:+.1f} "
                      f"| {f['share']:.2f} | {f['share_home']:.2f} | {f['rms']:.1f} dB |", f"unread {f['unread']}" if f["unread"] else "",
                      " ".join(str(x) for x in log.values()) if first >= 1000000 else "", flush=True)  # fmt: skip


if __name__ == "__main__":
    main()
