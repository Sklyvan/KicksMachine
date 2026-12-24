"""Staged CMA-ES over several constructions.

Race: every construction gets a short search in stages (pitch and body, then distortion and EQ, then
click and noise). The best ones are polished with everything free. Then
the distortion types and waveforms of the winner are swapped one at a time.

Level lanes come in after the polish, from no effect and with a small step. The race cannot see what they
would give, so the best construction that can take them is polished as well, wherever it ended.
"""

from __future__ import annotations

import warnings
from collections.abc import Callable
from dataclasses import dataclass, field, replace

import cma
import numpy as np

from kicklab.fit.constructions import SHAPER_TYPES, SHAPERS, WAVEFORMS, Construction
from kicklab.fit.space import Param

Evaluate = Callable[[list[dict], str], list[float]]
AddLanes = Callable[[Construction], Construction]

# group of parameters, focus of the loss, share of the race budget
STAGES = (("body", "body", 0.35), ("dist", "all", 0.45), ("click", "attack", 0.2))
SWAPS_TRIED = 4  # most promising type swaps that get their own search


@dataclass(frozen=True)
class Budget:
    """Renders per step."""

    race: int = 500  # per construction
    polish: int = 8000  # per finalist
    swap: int = 600  # per promising swap, 0 for none
    finalists: int = 2
    lanes: int = 3000  # per finalist that can take level lanes


@dataclass
class Fit:
    """The best parameters found, and how every construction did."""

    construction: str
    loss: float
    values: dict[str, object]
    race: dict[str, float] = field(default_factory=dict)
    polished: dict[str, float] = field(default_factory=dict)
    lanes: dict[str, float] = field(default_factory=dict)  # losses with level lanes
    swaps: list[str] = field(default_factory=list)
    renders: int = 0


class _State:
    """A construction with its current best values."""

    def __init__(self, construction: Construction, loss: float) -> None:
        self.construction = construction
        self.moved = {p.key: p.start for p in construction.params}
        self.loss = loss

    def values(self) -> dict[str, object]:
        return self.construction.values(self.moved)


class _Search:
    def __init__(self, evaluate: Evaluate, seed: int) -> None:
        self._evaluate = evaluate
        self._seed = seed
        self.renders = 0

    def losses(self, batch: list[dict], focus: str = "all") -> list[float]:
        self.renders += len(batch)
        return self._evaluate(batch, focus)

    def minimise(self, state: _State, params: list[Param], focus: str, sigma: float, budget: int) -> None:
        """Move ``params`` of ``state``; under focus "all" a worse end is never kept."""
        if not params or budget <= 0:
            return
        # CMA-ES needs two dimensions: a lone parameter gets a partner that does nothing.
        extra = 1 if len(params) == 1 else 0
        x0 = [min(0.98, max(0.02, p.to_unit(state.moved[p.key]))) for p in params] + [0.5] * extra
        self._seed += 1
        options = {
            "bounds": [0, 1],
            "seed": self._seed,
            "verbose": -9,
            "maxfevals": budget,
            "tolfun": 1e-4,
            "tolfunhist": 1e-5,
        }

        def values(x: np.ndarray) -> dict[str, object]:
            moved = {p.key: p.from_unit(u) for p, u in zip(params, x, strict=False)}
            return state.construction.values({**state.moved, **moved})

        start = self.losses([state.values()], focus)[0]
        with warnings.catch_warnings():
            warnings.simplefilter("ignore")
            es = cma.CMAEvolutionStrategy(x0, sigma, options)
            while not es.stop():
                xs = es.ask()
                es.tell(xs, self.losses([values(x) for x in xs], focus))
        if es.result.fbest < start:
            state.moved.update({p.key: p.from_unit(u) for p, u in zip(params, es.result.xbest, strict=False)})
            state.loss = es.result.fbest if focus == "all" else self.losses([state.values()])[0]


def _swaps(construction: Construction) -> list[Construction]:
    """The construction with one shaper type, one waveform or the tail's octave changed."""
    fixed = construction.fixed
    options = [(f"{s}.type", SHAPER_TYPES) for s in SHAPERS if fixed.get(f"{s}.enabled")]
    options += [(f"{s}.waveform", WAVEFORMS) for s in ("punch", "tail") if fixed.get(f"{s}.enabled")]
    if fixed.get("tail.enabled"):
        options.append(("tail.octave", (0, 1, 2)))
    return [
        replace(construction, name=f"{key}={choice}", fixed={**fixed, key: choice})
        for key, choices in options
        for choice in choices
        if fixed.get(key, 0) != choice
    ]


def _with_lanes(search: _Search, state: _State, add_lanes: AddLanes, budget: int) -> _State:
    """The polished state with level lanes: first the lanes alone, led by the mids, then everything."""
    laned = _State(add_lanes(state.construction), state.loss)
    laned.moved.update(state.moved)
    lanes = [p for p in laned.construction.params if p.group == "lane"]
    search.minimise(laned, lanes, "lanes", 0.1, budget // 2)
    search.minimise(laned, laned.construction.params, "all", 0.05, budget // 2)
    return laned


def fit(
    evaluate: Evaluate,
    constructions: list[Construction],
    seed: int = 1,
    budget: Budget | None = None,
    add_lanes: AddLanes | None = None,
) -> Fit:
    """Search the constructions; ``evaluate(batch, focus)`` returns one loss per parameter set.

    ``add_lanes`` returns a construction with its level lanes; ``None`` for an engine without them.
    """
    budget = budget or Budget()
    search = _Search(evaluate, 1000 * seed)
    states = [
        _State(c, loss)
        for c, loss in zip(constructions, search.losses([c.values({}) for c in constructions]), strict=True)
    ]
    race = {}
    for state in states:
        best = (state.loss, dict(state.moved))
        for group, focus, share in STAGES:
            params = [p for p in state.construction.params if p.group == group]
            search.minimise(state, params, focus, 0.25, int(share * budget.race))
            best = min(best, (state.loss, dict(state.moved)), key=lambda b: b[0])
        state.loss, state.moved = best
        race[state.construction.name] = round(state.loss, 4)

    ranked = sorted(states, key=lambda s: s.loss)
    finalists = ranked[: budget.finalists]
    if add_lanes and budget.lanes > 0 and not any(s.construction.lane_targets for s in finalists):
        finalists += [s for s in ranked if s.construction.lane_targets][:1]
    polished, lanes = {}, {}
    for i, state in enumerate(finalists):
        search.minimise(state, state.construction.params, "all", 0.07, budget.polish)
        polished[state.construction.name] = round(state.loss, 4)
        if add_lanes and budget.lanes > 0 and state.construction.lane_targets:
            laned = _with_lanes(search, state, add_lanes, budget.lanes)
            lanes[state.construction.name] = round(laned.loss, 4)
            if laned.loss < state.loss:
                finalists[i] = laned
    best_state = min(finalists, key=lambda s: s.loss)
    name = best_state.construction.name

    swaps = []
    if budget.swap > 0:
        for _ in range(2):
            options = _swaps(best_state.construction)
            tried = []
            for c, loss in zip(
                options, search.losses([c.values(best_state.moved) for c in options]), strict=True
            ):
                state = _State(c, loss)
                state.moved = dict(best_state.moved)
                tried.append(state)
            tried = sorted(tried, key=lambda s: s.loss)[:SWAPS_TRIED]
            for state in tried:
                search.minimise(state, state.construction.params, "all", 0.1, budget.swap)
            winner = min(tried, key=lambda s: s.loss, default=best_state)
            if winner.loss >= best_state.loss:
                break
            swaps.append(winner.construction.name)
            best_state = winner
        search.minimise(best_state, best_state.construction.params, "all", 0.05, budget.polish // 2)

    return Fit(name, best_state.loss, best_state.values(), race, polished, lanes, swaps, search.renders)
