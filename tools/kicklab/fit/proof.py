"""Fits kicks whose origin is known, to learn what the search finds and what the engine cannot make.

* ``own_*``: rendered by the engine with hidden parameters. The engine can make them exactly, so what
  is left is the search's own error.
* the kicks of :mod:`kicklab.fit.outside`: made in numpy. What is left above the search's error is
  what the signal chain does not reach (or the search does not find, which another seed helps to tell).

A low loss alone does not show that a feature was reached (D-578): several of these kicks differ from their
control by less than the search's own error. :func:`against_control` says what ignoring the feature costs and
how far the fit follows its movement.
"""

from __future__ import annotations

import json
import logging
from dataclasses import replace
from pathlib import Path

import numpy as np

from kicklab.fit import constructions, outside, result, run, search
from kicklab.fit.engine import Engine
from kicklab.fit.loss import SR, ReferenceLoss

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


def movement(x: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """Level (dB) and centre of gravity (semitones) of 250 Hz to 8 kHz, every 20 ms."""
    hop = int(0.02 * SR)
    window = np.hanning(2 * hop)
    f = np.fft.rfftfreq(2 * hop, 1 / SR)
    band = (f >= 250) & (f <= 8000)
    frames = np.stack([x[i : i + 2 * hop] * window for i in range(0, len(x) - 2 * hop + 1, hop)])
    power = np.abs(np.fft.rfft(frames, axis=1))[:, band] ** 2 + 1e-9
    total = power.sum(axis=1)
    return 10 * np.log10(total), 12 * (power @ np.log2(f[band])) / total


def movement_error(reference: np.ndarray, x: np.ndarray) -> dict[str, float]:
    """RMS distance of the two movements where the reference sounds; constant offsets do not count."""
    n = len(reference)  # a render that stops early is silent from there on
    ref, got = movement(reference), movement(np.pad(x, (0, max(0, n - len(x))))[:n])
    loud = ref[0] > ref[0].max() - 30
    out = {}
    for name, a, b in zip(("level_db", "centroid_st"), ref, got, strict=True):
        d = (a - b)[loud]
        out[name] = round(float(np.sqrt(np.mean((d - d.mean()) ** 2))), 2)
    return out


def against_control(reference: np.ndarray, control: np.ndarray, render: np.ndarray) -> dict:
    """What the same kick without its feature scores, and whether the fit follows the feature's movement."""
    n = len(reference)
    plain = np.pad(control, (0, max(0, n - len(control))))[:n]
    return {
        "control_loss": round(float(ReferenceLoss(reference)(plain)), 3),
        "control_movement": movement_error(reference, plain),
        "fit_movement": movement_error(reference, render),
    }


def scaled(effort: float) -> search.Budget:
    """The default budget times ``effort``."""
    b = search.Budget()
    return replace(
        b,
        race=int(b.race * effort),
        polish=int(b.polish * effort),
        swap=int(b.swap * effort),
        lanes=int(b.lanes * effort),
        repair=int(b.repair * effort),
        warm=int(b.warm * effort),
    )


def kick_names() -> list[str]:
    """Every kick of the proof."""
    return [*(f"own_{name}" for name in HIDDEN), *outside.make_all()]


def run_proof(effort: float = 1.0, only: list[str] | None = None, seed: int = 1) -> Path:
    """Fit every known kick; writes ``renders/fit/proof``, one folder per fit and ``summary.json``."""
    root = result.ensure_private(result.DEFAULT_ROOT / "proof")
    kicks = {**own_kicks(), **outside.make_all()}
    if only:
        kicks = {k: v for k, v in kicks.items() if k in only}
    path = root / "summary.json"
    root.mkdir(parents=True, exist_ok=True)
    summary = json.loads(path.read_text(encoding="utf-8")) if path.is_file() else {}
    for name, x in kicks.items():
        fit, report, render, schema = run.fit_signal(x, budget=scaled(effort), seed=seed)
        if name in outside.RANDOM:  # what two takes of the same noise differ by: no fit can beat it
            report["noise_floor"] = ReferenceLoss(x)(outside.RANDOM[name](seed=99))
        report["control"] = outside.CONTROL.get(name)
        if report["control"]:
            report["feature"] = against_control(x, outside.make_all()[report["control"]], render)
        report["effort"] = effort
        folder = result.write(
            root / f"{name}_s{seed}",
            values=fit.values,
            schema=schema,
            reference=x,
            render=render,
            report=report,
            style="raw",
            name=f"Proof {name}",
        )
        summary[folder.name] = report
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
