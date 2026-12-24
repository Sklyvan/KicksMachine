"""Fits kicks whose origin is known, to learn what the search finds and what the engine cannot make.

* ``own_*``: rendered by the engine with hidden parameters. The engine can make them exactly, so what
  is left is the search's own error.
* the kicks of :mod:`kicklab.fit.outside`: made in numpy. What is left above the search's error is
  what the signal chain does not reach (or the search does not find, which another seed helps to tell).
"""

from __future__ import annotations

import json
import logging
from pathlib import Path

import numpy as np

from kicklab.fit import constructions, outside, result, run, search
from kicklab.fit.engine import Engine
from kicklab.fit.loss import ReferenceLoss

LOG = logging.getLogger("kicklab.fit")
HIDDEN = ("sine_2", "layers_split", "reverb_2")
HIDDEN_NOTE = 31


def own_kicks() -> dict[str, np.ndarray]:
    """Kicks of the engine with hidden parameters, drawn from the middle of their ranges."""
    built = {c.name: c for c in constructions.build_all()}
    out = {}
    with Engine(HIDDEN_NOTE) as engine:
        for i, name in enumerate(HIDDEN):
            rng = np.random.default_rng(100 + i)
            c = built[name]
            moved = {}
            for p in c.params:
                u = p.to_unit(p.start) + rng.uniform(-0.25, 0.25)
                moved[p.key] = p.from_unit(min(0.95, max(0.05, u)))
            moved["tune.cents"] = 0.0
            out[f"own_{name}"] = engine.render([c.values(moved)])[0]
    return out


def scaled(effort: float) -> search.Budget:
    """The default budget times ``effort``."""
    b = search.Budget()
    return search.Budget(int(b.race * effort), int(b.polish * effort), int(b.swap * effort), b.finalists)


def run_proof(effort: float = 1.0, only: list[str] | None = None, seed: int = 1) -> Path:
    """Fit every known kick; writes ``renders/fit/proof``, one folder per kick and ``summary.json``."""
    root = result.ensure_private(result.DEFAULT_ROOT / "proof")
    kicks = {**own_kicks(), **outside.make_all()}
    if only:
        kicks = {k: v for k, v in kicks.items() if k in only}
    path = root / "summary.json"
    root.mkdir(parents=True, exist_ok=True)
    summary = json.loads(path.read_text(encoding="utf-8")) if path.is_file() else {}
    for name, x in kicks.items():
        fit, report, render, schema = run.fit_signal(x, budget=scaled(effort), seed=seed)
        result.write(
            root / name,
            values=fit.values,
            schema=schema,
            reference=x,
            render=render,
            report=report,
            style="raw",
            name=f"Proof {name}",
        )
        if name in outside.RANDOM:  # what two takes of the same noise differ by: no fit can beat it
            report["noise_floor"] = ReferenceLoss(x)(outside.RANDOM[name](seed=99))
        report["control"] = outside.CONTROL.get(name)
        summary[f"{name}/{seed}"] = report
        path.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
        worst = sorted(report["parts"].items(), key=lambda kv: -kv[1]["abs_db"])[:2]
        LOG.info(
            "%-16s loss %5.2f (bundled %5.2f) %-13s %6d renders %4.0f s, worst %s",
            name,
            report["loss"],
            min(report["bundled"].values()),
            report["construction"],
            report["renders"],
            report["wall_seconds"],
            ", ".join(f"{k} {v['abs_db']:.1f} dB" for k, v in worst),
        )
    return path


def yardstick() -> dict[str, float]:
    """Losses of small known changes to the plain kick, to read the scale of the numbers."""
    x = outside.plain()
    loss = ReferenceLoss(x)
    return {
        "bell 1 kHz +3 dB": loss(outside._bell(x, 1000, 3, 1.0)),
        "bell 1 kHz +6 dB": loss(outside._bell(x, 1000, 6, 1.0)),
        "low-pass 6 kHz": loss(outside._cut(x, 6000, "lowpass")),
        "white noise at -40 dB": loss(x + 0.01 * np.random.default_rng(0).standard_normal(len(x))),
    }
