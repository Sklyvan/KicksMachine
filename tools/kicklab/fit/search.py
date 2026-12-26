"""Staged CMA-ES over several constructions.

Race: every construction gets a short search in stages (pitch and body, then distortion and EQ, then
click and noise). The best ones are polished with everything free. Then
the distortion types and waveforms of the winner are swapped one at a time.

A start preset is near its goal, so it skips the race: first its levels and lanes move, then drives and
filters, then everything, all with a small spread (D-620). It always reaches the finals.

Level lanes come in after the polish, from no effect and with a small step. The race cannot see what they
would give, so the best construction that can take them is polished as well, wherever it ended, also
beside a pinned one.

Live DC is a gate (D-587). The loss hears one note of the stored render, where the renderer has removed the
DC, so each finalist is also read live over the notes it is played at. One over the limit is repaired: the
search goes on with a penalty at its worst notes. A kick inside the limit wins against every one outside it.
The gate can be switched off per fit; the DC is then only read (D-589). Or it is soft: DC over 1 percent
costs loss, in proportion, and a start preset hears that already while everything moves (D-621).

The same live notes show whether the attack holds on other notes than the fitted one (D-588): fixed filters
under a source that follows the key change it. That difference is part of the loss from the finalists on.
How far the punch follows the key is not heard at the fitted note, so there the live notes decide alone.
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
Live = Callable[[list[dict], tuple[int, ...] | None], list[list[tuple[float, float]]]]
Rows = list[tuple[float, float]]  # per note: DC as a share of its limit, attack error in dB
Listening = tuple[Live, tuple[int, ...], Callable[[Rows], float]]  # which notes, and what their DC costs
SOFT_FROM = 10.0  # shares of the limit, 1 percent: where DC starts to cost under the soft gate
SOFT_GOAL = 20.0  # the search goes on while the DC is over this
SOFT_WEIGHT = 0.05  # loss per share: 0.5 per percent
SOFT_WARM = 0.4  # of the renders of the last warm stage, when each also plays the heard notes
DC_WEIGHTS = (0.3, 1.0, 3.0)  # loss per dB of live DC over DC_AIM, per round of the repair
DC_AIM = 0.7  # share of the limit the repair aims at: other notes read higher than the ones it hears
DC_STEP = 0.02  # small: larger first steps lose the fit (D-587)
ATTACK_WEIGHT = 1.3  # loss per dB that the attack is off, as the mean over the notes plus ...
ATTACK_WORST = 0.3  # ... this much of the worst note (D-588)
ATTACK_NOTES = 4  # heard while searching, spread over the played range; the result is read at all
DC_NOTES = 3  # worst notes each round adds to the penalty: they move, so earlier ones stay in

# group of parameters, focus of the loss, share of the race budget
STAGES = (("body", "body", 0.35), ("dist", "all", 0.45), ("click", "attack", 0.2))
# groups, spread and share of the warm budget; no groups: everything
WARM_STAGES = ((("level",), 0.05, 0.25), (("dist",), 0.05, 0.25), ((), 0.03, 0.5))
MAX_OCTAVE = 3  # of a layer, in the schema
SWAPS_TRIED = 4  # most promising type swaps that get their own search


@dataclass(frozen=True)
class Budget:
    """Renders per step."""

    race: int = 500  # per construction
    polish: int = 8000  # per finalist
    swap: int = 600  # per promising swap, 0 for none
    finalists: int = 2  # with the pinned ones, but at least one that is not pinned
    warm: int = 60000  # for a start preset, in place of race, polish and lanes; as long as a cold start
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
    attack: dict[str, float] = field(default_factory=dict)  # what the attack adds to each finalist's loss
    swaps: list[str] = field(default_factory=list)
    renders: int = 0


class _State:
    """A construction with its current best values."""

    def __init__(self, construction: Construction, loss: float, gate: str = "hard") -> None:
        self.construction = construction
        self.gate = gate  # hard: the live DC limit decides; soft: DC costs loss; off: it is only read
        self.moved = {p.key: p.start for p in construction.params}
        self.loss = loss
        self.dc = 0.0  # worst live DC over the played notes, as a share of its limit
        self.attack = 0.0  # what the attack on the played notes adds to the loss
        self.heard: tuple[int, ...] = ()  # places of the notes a search listens to

    @property
    def over(self) -> bool:
        """Outside the live DC limit, where that counts."""
        return self.gate == "hard" and self.dc > 1.0

    def dc_cost(self, weight: float) -> Callable[[Rows], float]:
        """What the DC of live notes adds to the loss; ``weight`` is that of the hard gate."""
        if self.gate == "hard":
            return lambda rows: _penalty(rows, weight)
        return _soft if self.gate == "soft" else lambda rows: 0.0

    def values(self) -> dict[str, object]:
        return self.construction.values(self.moved)

    def variant(self, construction: Construction, loss: float) -> _State:
        """The same values in another construction."""
        out = _State(construction, loss, self.gate)
        out.moved.update(self.moved)
        out.heard = self.heard
        return out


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
        live: Listening | None = None,
    ) -> None:
        """Move ``params`` of ``state``; under focus "all" a worse end is never kept. ``live``: attack
        and DC of live playback count as well, at these notes and with this cost of the DC."""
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
            if live is None:
                return losses
            listen, notes, dc_cost = live
            self.renders += len(batch) * len(notes)
            return [
                loss + _attack(rows) + dc_cost(rows)
                for loss, rows in zip(losses, listen(batch, notes), strict=True)
            ]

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
                es.result.fbest if focus == "all" and live is None else self.losses([state.values()])[0]
            )


def _swaps(construction: Construction) -> list[Construction]:
    """The construction with one shaper type, one waveform or the tail's octave changed."""
    fixed = construction.fixed
    options = [(f"{s}.type", SHAPER_TYPES) for s in SHAPERS if fixed.get(f"{s}.enabled")]
    options += [(f"{s}.waveform", WAVEFORMS) for s in ("punch", "tail") if fixed.get(f"{s}.enabled")]
    if fixed.get("tail.enabled"):
        lowest = construction.octave
        options.append(("tail.octave", tuple(range(lowest, min(lowest + 2, MAX_OCTAVE) + 1))))
    return [
        replace(construction, name=f"{key}={choice}", fixed={**fixed, key: choice})
        for key, choices in options
        for choice in choices
        if fixed.get(key, 0) != choice
    ]


def _with_lanes(search: _Search, state: _State, add_lanes: AddLanes, budget: int) -> _State:
    """The polished state with level lanes: first the lanes alone, then everything."""
    laned = state.variant(add_lanes(state.construction), state.loss)
    lanes = [p for p in laned.construction.params if p.group == "lane"]
    search.minimise(laned, lanes, "all", 0.1, budget // 2)
    search.minimise(laned, laned.construction.params, "all", 0.05, budget // 2)
    return laned


def _penalty(rows: list[tuple[float, float]], weight: float = DC_WEIGHTS[0]) -> float:
    """The loss that live DC adds; ``rows`` holds its share of the limit and the attack error per note."""
    return weight * 20 * float(np.log10(max(1.0, min(max(dc for dc, _ in rows), 1e6) / DC_AIM)))


def _soft(rows: Rows) -> float:
    """The loss that live DC adds under the soft gate: nothing up to 1 percent, then in proportion."""
    return SOFT_WEIGHT * max(0.0, min(max(dc for dc, _ in rows), 1e6) - SOFT_FROM)


def _spread(notes: int) -> list[int]:
    """Places of the notes a search listens to at first."""
    return list(dict.fromkeys(np.linspace(0, notes - 1, ATTACK_NOTES).round().astype(int).tolist()))


def _attack(rows: list[tuple[float, float]]) -> float:
    """The loss that the attack adds."""
    errors = [attack for _, attack in rows]
    return ATTACK_WEIGHT * (float(np.mean(errors)) + ATTACK_WORST * max(errors))


def _key_tracks(construction: Construction) -> list[Construction]:
    """The construction with each key tracking of the punch, or alone."""
    return [
        replace(construction, fixed={**construction.fixed, "punch.keyTrack": track})
        for track in construction.key_tracks
    ] or [construction]


def _settle(
    search: _Search, state: _State, live: Live, budget: int, beat: float, first_round: bool = True
) -> None:
    """Search on with what live playback does on all notes; sets ``dc``, ``attack`` and ``heard``.

    One round for the attack (with ``first_round``), then more while the DC is over its limit. Only while
    the loss is below ``beat``, that of a kick inside the limit: it could not win any more. The best state
    on the way is kept. Each reading also picks the key tracking of the punch, which the loss cannot hear.
    """
    best: tuple | None = None
    for turn, weight in enumerate((*DC_WEIGHTS, None)):
        options = _key_tracks(state.construction)
        now = None
        for c, read in zip(options, live([c.values(state.moved) for c in options], None), strict=True):
            search.renders += len(read)
            state.dc, state.attack = max(dc for dc, _ in read), _attack(read)
            if now is None or _rank(state) < now[0]:
                rows = read
                now = (_rank(state), state.dc, state.attack, state.loss, dict(state.moved), c)
        _, state.dc, state.attack, _, _, state.construction = now
        shares = [dc for dc, _ in rows]
        best = now if best is None or now[0] < best[0] else best
        too_high = state.over or (state.gate == "soft" and state.dc > SOFT_GOAL)
        done = not too_high and (turn > 0 or not first_round or state.attack == 0)
        if done or weight is None or budget <= 0 or state.loss >= beat:
            break
        heard = list(dict.fromkeys([*state.heard, *_spread(len(rows))]))
        if state.dc > {"hard": DC_AIM, "soft": SOFT_FROM}.get(state.gate, np.inf):
            heard += [int(i) for i in np.argsort(shares)[::-1] if i not in heard][:DC_NOTES]
        state.heard = tuple(heard)
        listening = (live, state.heard, state.dc_cost(weight))
        search.minimise(state, state.construction.params, "all", DC_STEP, budget, listening)
    _, state.dc, state.attack, state.loss, state.moved, state.construction = best


def _rank(state: _State) -> tuple[bool, float]:
    """Order of finished states: those inside the live DC limit first."""
    counts = state.over or state.gate == "soft"
    return state.over, state.loss + state.attack + (
        state.dc_cost(DC_WEIGHTS[0])([(state.dc, 0.0)]) if counts else 0.0
    )


def fit(
    evaluate: Evaluate,
    constructions: list[Construction],
    seed: int = 1,
    budget: Budget | None = None,
    add_lanes: AddLanes | None = None,
    live: Live | None = None,
    dc_gate: bool = True,
    dc_soft: bool = False,
) -> Fit:
    """Search the constructions; ``evaluate(batch, focus)`` returns one loss per parameter set.

    ``add_lanes`` returns a construction with its level lanes; ``None`` for an engine without them.
    ``live(batch, notes)`` returns, per note of live playback, the DC as a share of its limit and how far the
    attack is from that of the reference in dB: for the notes at these places of the range, or for all.
    Without ``dc_gate`` that DC is read and reported, but changes nothing. With ``dc_soft`` it costs loss from
    1 percent on instead of being kept inside the limit.
    """
    gate = "soft" if dc_soft else "hard" if dc_gate else "off"
    budget = budget or Budget()
    search = _Search(evaluate, 1000 * seed)
    states = [
        _State(c, loss, gate)
        for c, loss in zip(constructions, search.losses([c.values({}) for c in constructions]), strict=True)
    ]
    race = {}
    for state in states:
        if state.construction.warm:
            continue
        best = (state.loss, dict(state.moved))
        for group, focus, share in STAGES:
            params = [p for p in state.construction.params if p.group == group]
            search.minimise(state, params, focus, 0.25, int(share * budget.race))
            best = min(best, (state.loss, dict(state.moved)), key=lambda b: b[0])
        state.loss, state.moved = best
        race[state.construction.name] = round(state.loss, 4)

    ranked = sorted((s for s in states if not s.construction.warm), key=lambda s: s.loss)
    pinned = [s for s in states if s.construction.pinned]
    others = [s for s in ranked if not s.construction.pinned]
    finalists = pinned + others[: max(1, budget.finalists - len(pinned))]
    if (
        add_lanes
        and budget.lanes > 0
        and not any(s.construction.lane_targets for s in finalists if not s.construction.pinned)
    ):
        finalists += [s for s in others if s.construction.lane_targets][:1]
    polished, lanes, dc, attack = {}, {}, {}, {}

    def settle(state: _State, rivals: list[_State], first_round: bool = False) -> None:
        if live:
            beat = min((_rank(s)[1] for s in rivals if not s.over), default=np.inf)
            _settle(search, state, live, budget.repair, beat, first_round)

    def listening(state: _State) -> Listening | None:
        return (live, state.heard, state.dc_cost(DC_WEIGHTS[0])) if live and state.heard else None

    with_lanes = []
    for state in finalists:
        if state.construction.warm:
            for groups, sigma, share in WARM_STAGES:
                params = [p for p in state.construction.params if not groups or p.group in groups]
                renders, hears = int(share * budget.warm), None
                if live and gate == "soft" and not groups:
                    notes = len(live([state.values()], None)[0])
                    search.renders += notes
                    state.heard = tuple(_spread(notes))
                    renders, hears = int(SOFT_WARM * renders), listening(state)
                search.minimise(state, params, "all", sigma, renders, hears)
        else:
            search.minimise(state, state.construction.params, "all", 0.07, budget.polish)
        polished[state.construction.name] = round(state.loss, 4)
        if add_lanes and budget.lanes > 0 and state.construction.lane_targets:
            laned = _with_lanes(search, state, add_lanes, budget.lanes)
            lanes[state.construction.name] = round(laned.loss, 4)
            if laned.loss < state.loss:  # both stay: the lanes may be what puts the DC over its limit
                with_lanes.append(laned)
    finalists = sorted([*finalists, *with_lanes], key=lambda s: s.loss)
    for i, state in enumerate(finalists):
        settle(state, finalists[:i], first_round=True)
        label = state.construction.name + (" with lanes" if state in with_lanes else "")
        dc[label] = round(state.dc, 3)
        attack[label] = round(state.attack, 3)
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
                tried.append(best_state.variant(c, loss))
            tried = sorted(tried, key=lambda s: s.loss)[:SWAPS_TRIED]
            for state in tried:
                search.minimise(state, state.construction.params, "all", 0.1, budget.swap, listening(state))
                settle(state, [best_state])
            winner = min(tried, key=_rank, default=best_state)
            if _rank(winner) >= _rank(best_state):
                break
            swaps.append(winner.construction.name)
            best_state = winner
        last = best_state.variant(best_state.construction, best_state.loss)
        search.minimise(last, last.construction.params, "all", 0.05, budget.polish // 2, listening(last))
        settle(last, [best_state])
        best_state = min(last, best_state, key=_rank)

    return Fit(
        name, best_state.loss, best_state.values(), race, polished, lanes, dc, attack, swaps, search.renders
    )
