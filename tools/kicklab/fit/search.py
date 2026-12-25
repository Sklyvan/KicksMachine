"""Staged CMA-ES over several constructions.

Race: every construction gets a short search in stages (pitch and body, then distortion and EQ, then
click and noise). The best ones are polished with everything free. Then
the distortion types and waveforms of the winner are swapped one at a time.

Level lanes come in after the polish, from no effect and with a small step. The race cannot see what they
would give, so the best construction that can take them is polished as well, wherever it ended.

Live DC is a gate (D-587). The loss hears one note of the stored render, where the renderer has removed the
DC, so each finalist is also read live over the notes it is played at. One over the limit is repaired: the
search goes on with a penalty at its worst notes. A kick inside the limit wins against every one outside it.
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
LiveDc = Callable[[list[dict], tuple[int, ...] | None], list[list[float]]]
DC_WEIGHTS = (0.3, 1.0, 3.0)  # loss per dB of live DC over DC_AIM, per round of the repair
DC_AIM = 0.7  # share of the limit the repair aims at: other notes read higher than the ones it hears
DC_STEP = 0.02  # small: larger first steps lose the fit (D-587)
DC_NOTES = 3  # worst notes each round adds to the penalty: they move, so earlier ones stay in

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
    repair: int = 5000  # per round, for a kick over the live DC limit; each costs a few live renders more


@dataclass
class Fit:
    """The best parameters found, and how every construction did."""

    construction: str
    loss: float
    values: dict[str, object]
    race: dict[str, float] = field(default_factory=dict)
    polished: dict[str, float] = field(default_factory=dict)
    lanes: dict[str, float] = field(default_factory=dict)  # losses with level lanes
    dc: dict[str, float] = field(default_factory=dict)  # worst live DC per finalist, share of the limit
    swaps: list[str] = field(default_factory=list)
    renders: int = 0


class _State:
    """A construction with its current best values."""

    def __init__(self, construction: Construction, loss: float) -> None:
        self.construction = construction
        self.moved = {p.key: p.start for p in construction.params}
        self.loss = loss
        self.dc = 0.0  # worst live DC over the played notes, as a share of its limit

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

    def minimise(
        self,
        state: _State,
        params: list[Param],
        focus: str,
        sigma: float,
        budget: int,
        dc: tuple[LiveDc, tuple[int, ...], float] | None = None,
    ) -> None:
        """Move ``params`` of ``state``; under focus "all" a worse end is never kept. ``dc``: live DC
        counts as well, with these notes and this weight."""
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

        def costs(batch: list[dict]) -> list[float]:
            losses = self.losses(batch, focus)
            if dc is None:
                return losses
            self.renders += len(batch) * len(dc[1])
            return [a + _penalty(b, dc[2]) for a, b in zip(losses, dc[0](batch, dc[1]), strict=True)]

        start = costs([state.values()])[0]
        with warnings.catch_warnings():
            warnings.simplefilter("ignore")
            es = cma.CMAEvolutionStrategy(x0, sigma, options)
            while not es.stop():
                xs = es.ask()
                es.tell(xs, costs([values(x) for x in xs]))
        if es.result.fbest < start:
            state.moved.update({p.key: p.from_unit(u) for p, u in zip(params, es.result.xbest, strict=False)})
            state.loss = (
                es.result.fbest if focus == "all" and dc is None else self.losses([state.values()])[0]
            )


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
    """The polished state with level lanes: first the lanes alone, then everything."""
    laned = _State(add_lanes(state.construction), state.loss)
    laned.moved.update(state.moved)
    lanes = [p for p in laned.construction.params if p.group == "lane"]
    search.minimise(laned, lanes, "all", 0.1, budget // 2)
    search.minimise(laned, laned.construction.params, "all", 0.05, budget // 2)
    return laned


def _penalty(dc: list[float], weight: float = DC_WEIGHTS[0]) -> float:
    """The loss that live DC adds; ``dc`` holds shares of the limit."""
    return weight * 20 * float(np.log10(max(1.0, min(max(dc), 1e6) / DC_AIM)))


def _repair(search: _Search, state: _State, live_dc: LiveDc, budget: int, beat: float) -> None:
    """Bring the state under the live DC limit at every note, if the search can; sets ``state.dc``.

    Only while its loss is below ``beat``, that of a kick inside the limit: it could not win any more.
    """
    heard: list[int] = []
    for weight in (*DC_WEIGHTS, None):
        shares = live_dc([state.values()], None)[0]
        search.renders += len(shares)
        state.dc = max(shares)
        if state.dc <= 1.0 or weight is None or budget <= 0 or state.loss >= beat:
            return
        heard += [int(i) for i in np.argsort(shares)[::-1] if i not in heard][:DC_NOTES]
        penalty = (live_dc, tuple(heard), weight)
        search.minimise(state, state.construction.params, "all", DC_STEP, budget, penalty)


def _rank(state: _State) -> tuple[bool, float]:
    """Order of finished states: those inside the live DC limit first."""
    return state.dc > 1.0, state.loss + (_penalty([state.dc]) if state.dc > 1.0 else 0.0)


def fit(
    evaluate: Evaluate,
    constructions: list[Construction],
    seed: int = 1,
    budget: Budget | None = None,
    add_lanes: AddLanes | None = None,
    live_dc: LiveDc | None = None,
) -> Fit:
    """Search the constructions; ``evaluate(batch, focus)`` returns one loss per parameter set.

    ``add_lanes`` returns a construction with its level lanes; ``None`` for an engine without them.
    ``live_dc(batch, notes)`` returns the live DC per note as a share of its limit, for the notes at these
    places of the played range, or for all of them.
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
    polished, lanes, dc = {}, {}, {}

    def gate(state: _State, rivals: list[_State]) -> None:
        if live_dc:
            beat = min((s.loss for s in rivals if s.dc <= 1.0), default=np.inf)
            _repair(search, state, live_dc, budget.repair, beat)

    for i, state in enumerate(finalists):
        search.minimise(state, state.construction.params, "all", 0.07, budget.polish)
        polished[state.construction.name] = round(state.loss, 4)
        if add_lanes and budget.lanes > 0 and state.construction.lane_targets:
            laned = _with_lanes(search, state, add_lanes, budget.lanes)
            lanes[state.construction.name] = round(laned.loss, 4)
            if laned.loss < state.loss:
                finalists[i] = laned
    finalists.sort(key=lambda s: s.loss)
    for i, state in enumerate(finalists):
        gate(state, finalists[:i])
        dc[state.construction.name] = round(state.dc, 3)
    best_state = min(finalists, key=_rank)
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
                gate(state, [best_state])
            winner = min(tried, key=_rank, default=best_state)
            if _rank(winner) >= _rank(best_state):
                break
            swaps.append(winner.construction.name)
            best_state = winner
        last = _State(best_state.construction, best_state.loss)
        last.moved = dict(best_state.moved)
        search.minimise(last, last.construction.params, "all", 0.05, budget.polish // 2)
        gate(last, [best_state])
        best_state = min(last, best_state, key=_rank)

    return Fit(name, best_state.loss, best_state.values(), race, polished, lanes, dc, swaps, search.renders)
