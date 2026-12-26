"""One reference file in, one private result folder out."""

from __future__ import annotations

import hashlib
import json
import logging
import multiprocessing
import os
import signal
import tempfile
import time
from collections.abc import Callable
from concurrent.futures import ProcessPoolExecutor
from dataclasses import replace
from pathlib import Path

import numpy as np

from kicklab.audio import load_audio, to_mono
from kicklab.config import REPO_ROOT
from kicklab.fit import constructions, result, search, space
from kicklab.fit.engine import DC_LIMIT, LANES_SINCE, PLAY_NOTES, Engine, dc_share, dsp_version, read_schema
from kicklab.fit.loss import (
    CYCLE_WEIGHT,
    MAX_SECONDS,
    PRE_ROLL,
    WEIGHTS,
    ReferenceLoss,
    estimate_note,
    onset,
)

LOG = logging.getLogger("kicklab.fit")


class UnusableReferenceError(RuntimeError):
    """The reference cannot be used. The message never names the file."""


_WORKER: tuple[Engine, ReferenceLoss] | None = None


def _start_worker(reference: np.ndarray, note: int, bpm: float, tone: float, tmp: Path) -> None:
    global _WORKER
    signal.signal(signal.SIGINT, signal.SIG_IGN)  # Ctrl-C is handled by the parent
    _WORKER = (Engine(note, bpm, tmp), ReferenceLoss(reference, tone))


def _work(batch: list[dict], focus: str) -> list[float]:
    assert _WORKER is not None
    engine, loss = _WORKER
    return [loss(x, focus) for x in engine.render(batch)]


def _listen(
    engine: Engine, loss: ReferenceLoss, values: dict, notes: tuple[int, ...]
) -> list[tuple[float, float]]:
    return [(dc_share(x), loss.attack(x)) for x in engine.live(values, notes)]


def _live_work(batch: list[dict], notes: tuple[int, ...]) -> list[list[tuple[float, float]]]:
    assert _WORKER is not None
    return [_listen(*_WORKER, values, notes) for values in batch]


class Pool:
    """Evaluates parameter sets on several processes. The result does not depend on their number."""

    def __init__(
        self,
        reference: np.ndarray,
        note: int,
        bpm: float,
        workers: int,
        tone: float,
        play_notes: tuple[int, ...] = PLAY_NOTES,
    ) -> None:
        """``note`` is played; ``tone`` is the exact note of the sub, for the loss; ``play_notes`` are the
        notes the preset is made for."""
        self._play_notes = play_notes
        self._workers = max(1, workers)
        # One folder of the parent for all workers: it goes away also when a worker is killed.
        self._tmp = tempfile.TemporaryDirectory(prefix="kmfit_", ignore_cleanup_errors=True)
        self._pool = ProcessPoolExecutor(
            self._workers,
            mp_context=multiprocessing.get_context("spawn"),  # the same on every system
            initializer=_start_worker,
            initargs=(reference, note, bpm, tone, Path(self._tmp.name)),
        )

    def __enter__(self) -> Pool:
        return self

    def __exit__(self, *_: object) -> None:
        self._pool.shutdown(cancel_futures=True)
        self._tmp.cleanup()

    def __call__(self, batch: list[dict], focus: str = "all") -> list[float]:
        """One loss per parameter set, in order."""
        return self._spread(_work, batch, focus)

    def live(
        self, batch: list[dict], places: tuple[int, ...] | None = None
    ) -> list[list[tuple[float, float]]]:
        """Live DC as a share of its limit and attack error in dB, per parameter set and played note."""
        notes = self._play_notes
        return self._spread(_live_work, batch, notes if places is None else tuple(notes[i] for i in places))

    def _spread(self, work: Callable[[list[dict], object], list], batch: list[dict], option: object) -> list:
        chunks = [batch[i :: self._workers] for i in range(self._workers)]
        jobs = [self._pool.submit(work, c, option) if c else None for c in chunks]
        out: list = [None] * len(batch)
        for i, job in enumerate(jobs):
            if job is not None:
                out[i :: self._workers] = job.result()
        return out


def read_reference(path: Path) -> np.ndarray:
    """Mono reference at 48 kHz."""
    try:
        stereo = load_audio(path, max_seconds=60.0)
        data = to_mono(stereo)
    except Exception:  # the library's messages hold the file name
        raise UnusableReferenceError("the reference cannot be read as audio") from None
    if len(data) == 0 or not np.isfinite(data).all() or np.max(np.abs(data)) < 1e-6:
        raise UnusableReferenceError("the reference is silent or not finite")
    if np.sum(data**2) < 0.25 * np.mean(np.sum(stereo.astype(np.float64) ** 2, axis=0)):
        raise UnusableReferenceError("the reference's channels cancel in mono: use one channel")
    start = max(0, onset(data) - PRE_ROLL)
    return data[start : start + int(MAX_SECONDS * 48000)]


def bundled_losses(reference: np.ndarray, note: int, bpm: float, tone: float) -> dict[str, float]:
    """The loss of every bundled preset, played so that its tail is on the note: what a user has today."""
    loss = ReferenceLoss(reference, tone)
    paths = sorted((REPO_ROOT / "plugin" / "presets").glob("*.json"))
    docs = [json.loads(p.read_text(encoding="utf-8")) for p in paths]
    batch, macros = [d["params"] for d in docs], [d.get("macros", []) for d in docs]
    played = [{"note": note - 12 * int(values.get("tail.octave", 0))} for values in batch]
    with Engine(note, bpm) as engine:
        renders = engine.render(batch, macros, played)
    return {p.stem: round(loss(x), 3) for p, x in zip(paths, renders, strict=True)}


def played_note(given: int | None, found: int, cents: float) -> tuple[int, float]:
    """The note to play and the cents above it: they hold as well when only the octave was corrected."""
    note = found if given is None else given
    return note, cents if (note - found) % 12 == 0 else 0.0


def fit_signal(
    reference: np.ndarray,
    *,
    note: int | None = None,
    tail_octave: int = 0,
    play_notes: tuple[int, ...] | None = None,
    bpm: float = 160.0,
    budget: search.Budget | None = None,
    only: list[str] | None = None,
    start_preset: dict | None = None,
    dc_gate: bool = True,
    dc_soft: bool = False,
    workers: int | None = None,
    seed: int = 1,
) -> tuple[search.Fit, dict, np.ndarray, dict[str, dict]]:
    """Fit a signal; returns the fit, its report, the render and the parameter schema.

    ``note`` is the note the tail sounds at (default: estimated). With ``tail_octave`` -1 the kick is played
    an octave above it. ``play_notes`` are the notes the preset is made for; by default those that put the
    tail on ``PLAY_NOTES``: on much lower ones a short kick reads as DC. A start preset keeps its own octaves.
    Without ``dc_gate`` the live DC is only read (D-589); with ``dc_soft`` it costs loss from 1 percent on.
    """
    started = time.monotonic()
    schema = space.index_schema(read_schema())
    note, cents = played_note(note, *estimate_note(reference))
    tone = note + cents / 100
    tail_note, note = note, note - 12 * tail_octave
    play_notes = play_notes or tuple(n - 12 * tail_octave for n in PLAY_NOTES)
    if not 0 <= note <= 127:
        raise ValueError("no MIDI note puts the tail there")
    loss = ReferenceLoss(reference, tone)
    built = [constructions.shift_octave(c, tail_octave) for c in constructions.build_all(loss.seconds)]
    for c in built:  # start in tune
        c.params = [
            space.Param(p.key, p.lo, p.hi, cents, p.group) if p.key == "tune.cents" else p for p in c.params
        ]
    if start_preset is not None:
        warm = constructions.from_preset(start_preset, schema)
        warm = constructions.add_headroom(warm, schema)
        built.append(_in_tune(warm, cents, loss, note, bpm))
    built = [constructions.track_punch(c, note) for c in built]
    if only:
        built = [c for c in built if c.name in only]
        if not built:
            raise ValueError("no construction has that name")
    for c in built:  # the engine ignores unknown keys without a message
        for key, value in c.values({}).items():
            space.check_value(schema, key, value)
    add_lanes = None
    if dsp_version() >= LANES_SINCE:

        def add_lanes(c: constructions.Construction) -> constructions.Construction:
            return constructions.add_lanes(c, schema, loss.seconds)

    with Pool(reference, note, bpm, workers or os.cpu_count() or 1, tone, play_notes) as pool:
        starts = dict(zip([c.name for c in built], pool([c.values({}) for c in built]), strict=True))
        fit = search.fit(
            pool,
            built,
            seed=seed,
            budget=budget,
            add_lanes=add_lanes,
            live=pool.live,
            dc_gate=dc_gate,
            dc_soft=dc_soft,
        )
    # What is reported is what the written preset gives, after rounding.
    values = result.preset_document(fit.values, schema, "Fit", "raw")["params"]
    with Engine(note, bpm) as engine:
        render = engine.render([values])[0]
        shares, attacks = zip(*_listen(engine, loss, values, play_notes), strict=True)
    worst, worst_attack = int(np.argmax(shares)), int(np.argmax(attacks))
    report = {
        "note": note,
        "tail_note": tail_note,
        "play_notes": [min(play_notes), max(play_notes)],
        "bpm": bpm,
        "seconds": round(loss.seconds, 3),
        "loss": loss(render),
        "loss_weights": {**WEIGHTS, "cycles": CYCLE_WEIGHT},  # losses compare only under the same ones
        "loss_at_start": starts[fit.construction],
        "bundled": bundled_losses(reference, tail_note, bpm, tone),
        "construction": fit.construction,
        "swaps": fit.swaps,
        "race": fit.race,
        "polished": fit.polished,
        "lanes": fit.lanes,
        "punch_key_track": fit.values.get("punch.keyTrack") if fit.values.get("punch.enabled") else None,
        "live_dc": {
            "gate": dc_gate and not dc_soft,
            "soft": dc_soft,
            "inside": shares[worst] <= 1.0,
            "worst_percent": round(100 * DC_LIMIT * shares[worst], 4),
            "worst_note": play_notes[worst],
            "limit_percent": 100 * DC_LIMIT,
            "finalists": fit.dc,  # shares of the limit
        },
        "attack": {
            "mean_db": round(float(np.mean(attacks)), 2),
            "worst_db": round(attacks[worst_attack], 2),
            "worst_note": play_notes[worst_attack],
            "finalists": fit.attack,  # what it adds to the loss
        },
        "terms": loss.terms(render),
        "cycle_similarity": {
            "reference": loss.cycle_similarity(reference),
            "render": loss.cycle_similarity(render),
        },
        "parts": loss.parts(render),
        "renders": fit.renders,
        "wall_seconds": round(time.monotonic() - started, 1),
        "seed": seed,
    }
    fit.values = values
    return fit, report, render, schema


def _in_tune(
    warm: constructions.Construction, cents: float, loss: ReferenceLoss, note: int, bpm: float
) -> constructions.Construction:
    """The start preset with its own tuning, or with ``cents`` of the reference where that is closer.

    A preset fitted to this reference has the cents already, one made on the note does not.
    """
    tune = next(p for p in warm.params if p.key == "tune.cents")
    tried = [tune.start, *(min(tune.hi, max(tune.lo, c)) for c in (cents, tune.start + cents))]
    with Engine(note, bpm) as engine:
        found = [loss(x) for x in engine.render([warm.values({"tune.cents": c}) for c in tried])]
    best = replace(tune, start=tried[int(np.argmin(found))])
    return replace(warm, params=[best if p.key == tune.key else p for p in warm.params])


def gate_cost(gated: dict, free: dict) -> str:
    """One line on what the DC gate cost, from the reports of a fit with it and one without."""
    return (
        f"the DC gate costs {gated['loss'] - free['loss']:+.2f} dB of loss: "
        f"{gated['loss']:.2f} with it (live DC {gated['live_dc']['worst_percent']:.2f} percent), "
        f"{free['loss']:.2f} without ({free['live_dc']['worst_percent']:.2f} percent, "
        f"limit {free['live_dc']['limit_percent']:.1f}); "
        f"attack {gated['attack']['mean_db']:.2f} and {free['attack']['mean_db']:.2f} dB off"
    )


def fit_file(source: Path, *, out_root: Path | None = None, style: str = "raw", **options: object) -> Path:
    """Fit one file; returns the private result folder, named after the sound and not the file."""
    root = result.ensure_private(out_root or result.DEFAULT_ROOT)
    reference = read_reference(source)
    ident = hashlib.sha256(reference.astype(np.float32).tobytes()).hexdigest()[:8]
    LOG.info("fitting reference %s (%.0f ms)", ident, 1000 * len(reference) / 48000)
    fit, report, render, schema = fit_signal(reference, **options)  # type: ignore[arg-type]
    LOG.info(
        "reference %s: loss %.2f dB with %s (best bundled preset %.2f dB)",
        ident,
        report["loss"],
        fit.construction,
        min(report["bundled"].values()),
    )
    LOG.info(
        "attack over the played notes: %.1f dB off, worst %.1f dB at note %d",
        *(report["attack"][k] for k in ("mean_db", "worst_db", "worst_note")),
    )
    dc = report["live_dc"]
    if not dc["inside"]:
        LOG.warning(
            "live DC is over its limit: %.2f percent at note %d, %.1f times the limit of %.1f percent%s",
            dc["worst_percent"],
            dc["worst_note"],
            dc["worst_percent"] / dc["limit_percent"],
            dc["limit_percent"],
            "" if dc["gate"] else ". No hard gate was on: do not ship this preset without a decision on it",
        )
    return result.write(
        root / f"fit_{ident}_s{report['seed']}",
        values=fit.values,
        schema=schema,
        reference=reference,
        render=render,
        report=report,
        style=style,
        name=f"Fit {ident}",
    )
