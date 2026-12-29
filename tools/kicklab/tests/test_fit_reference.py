"""Tests of the single-reference fitter (D-559): loss, note, parameter space, search, privacy.

The search runs against a numpy renderer here, so no built engine is needed. ``test_fit_engine.py``
covers the same path with ``render_cli``.
"""

from __future__ import annotations

import itertools
import json
import logging
import subprocess
import sys
from dataclasses import replace
from pathlib import Path

import numpy as np
import pytest
import soundfile as sf
from scipy.signal import butter, sosfiltfilt

from kicklab.fit import constructions, loss, outside, proof, result, search, space
from kicklab.fit.loss import ReferenceLoss, estimate_note

SR = loss.SR
REPO = Path(__file__).resolve().parents[3]


def kick(f_end: float = 50.0, drive: float = 4.0, seconds: float = 0.4) -> np.ndarray:
    """A small distorted sweep, enough structure for the loss."""
    t = np.arange(int(seconds * SR)) / SR
    phase = 2 * np.pi * np.cumsum(f_end + 250 * np.exp(-t / 0.03)) / SR
    return np.tanh(drive * np.sin(phase)) * np.exp(-t / 0.25) * np.minimum(1, (t[-1] - t) / 0.005)


# ---- loss


def test_loss_of_the_reference_itself_is_zero() -> None:
    assert ReferenceLoss(kick())(kick()) == pytest.approx(0.0, abs=1e-6)


@pytest.mark.parametrize("gain", [0.01, 0.5, 7.0])
def test_loss_ignores_gain(gain: float) -> None:
    ref = ReferenceLoss(kick())
    other = kick(drive=9.0)
    assert ref(gain * other) == pytest.approx(ref(other), abs=1e-3)


@pytest.mark.parametrize("lead", [1, 480, 24000])
def test_loss_ignores_leading_silence_on_either_side(lead: int) -> None:
    quiet = np.concatenate([np.zeros(lead), kick()])
    assert ReferenceLoss(kick())(quiet) == pytest.approx(0.0, abs=0.05)
    assert ReferenceLoss(quiet)(kick()) == pytest.approx(0.0, abs=0.05)


def test_loss_grows_with_the_perturbation() -> None:
    ref = ReferenceLoss(kick())
    noise = np.random.default_rng(1).standard_normal(len(kick()))
    values = [ref(kick() + level * noise) for level in (0.0, 0.003, 0.01, 0.03, 0.1, 0.3)]
    assert np.all(np.diff(values) > 0)


def test_loss_hears_a_wrong_note_a_wrong_length_and_a_missing_attack() -> None:
    ref = ReferenceLoss(kick())
    muted = kick()
    muted[: int(0.02 * SR)] *= np.linspace(0, 1, int(0.02 * SR)) ** 3
    for wrong in (kick(f_end=56.0), kick(seconds=0.6), kick(seconds=0.25), muted):
        assert ref(wrong) > 0.5


def _layers(crunch_hz: float) -> np.ndarray:
    """A steady 49 Hz sub under a dense crunch with its own pitch."""
    t = np.arange(int(0.42 * SR)) / SR
    crunch = np.clip(8 * (2 * ((crunch_hz * t) % 1) - 1), -1, 1)
    return np.clip(1.5 * (np.sin(2 * np.pi * 49 * t) + 0.5 * crunch), -1, 1)


def test_the_pattern_of_the_tail_is_matched_from_both_sides() -> None:
    """Listeners heard a sliding crunch as dirty and an exact repeat as a simple wave (D-561)."""
    exact, moving, dirty = _layers(98.0), _layers(98.6), _layers(104.0)
    ref = ReferenceLoss(moving)
    assert ref.terms(moving)["cycles"] == pytest.approx(0.0, abs=1e-6)
    assert ref.terms(exact)["cycles"] > 0.05
    assert ref.terms(dirty)["cycles"] > 0.1
    curve = ReferenceLoss(exact).cycle_similarity(exact)
    assert all(v is not None and v > 0.95 for v in curve)


def test_a_moving_pattern_loses_likeness_with_every_cycle() -> None:
    curve = ReferenceLoss(_layers(98.6)).cycle_similarity(_layers(98.6))
    assert curve[0] > curve[2] > curve[4]


def test_a_kick_without_a_tail_has_no_cycle_term() -> None:
    ref = ReferenceLoss(kick(seconds=0.12))
    assert ref.terms(kick(seconds=0.12, drive=9.0))["cycles"] == 0.0


def test_tails_beside_a_punch_only_drift() -> None:
    limits = {"tail.pitchStart": 3.0, "tail.pitchTime": 1500.0, "tail.fine": 40.0}
    for c in constructions.build_all():
        if c.fixed["punch.enabled"]:
            assert {p.key: p.hi for p in c.params if p.key in limits} == limits, c.name


def test_a_change_nobody_hears_costs_little_and_the_loss_slopes() -> None:
    """Three hundredths of a semitone in the sweep once cost 1.3 dB, and ten times more only 3.2 (D-562)."""
    values = {"a": 300.0, "b": 35.0, "c": 14.0, "d": -12.0}
    ref = ReferenceLoss(_toy_render(values))
    costs = [ref(_toy_render({**values, "a": 300.0 * f})) for f in (1.003, 1.03, 1.1, 1.4)]
    assert costs[0] < 0.4  # 1.3 before
    assert np.all(np.diff(costs) > 0)


def test_a_missing_hollow_of_the_mids_after_the_punch_is_heard() -> None:
    hollow, even = outside.zaag_even(), outside.zaag_even()
    a, b = int(0.09 * SR), int(0.15 * SR)
    lows = outside._cut(hollow, 200, "lowpass")
    hollow[a:b] = lows[a:b] + 0.2 * (hollow - lows)[a:b]
    ref = ReferenceLoss(hollow)
    assert ref.terms(hollow)["mids"] == pytest.approx(0.0, abs=1e-6)
    assert ref.terms(even)["mids"] > 1.0


def test_a_quiet_click_before_the_kick_does_not_move_the_alignment() -> None:
    ref = ReferenceLoss(kick())
    for lead in (480, 960):
        early = np.concatenate([np.zeros(lead), kick()])
        early[:48] = 0.03 * np.sin(np.arange(48))
        assert ref(early) < 0.5


def test_the_scale_is_the_same_for_kicks_with_little_and_with_much_content() -> None:
    """The same boost must cost about the same on a dull and on a dense kick."""
    costs = [ReferenceLoss(x)(outside._bell(x, 1000, 6, 1.0)) for x in (outside.plain(), outside.saw())]
    assert max(costs) < 1.7 * min(costs)


def test_a_long_reference_is_cut_and_still_matches_itself() -> None:
    long = kick(seconds=4.0) + 0.2 * np.sin(2 * np.pi * 50 * np.arange(4 * SR) / SR)
    assert ReferenceLoss(long)(long) == pytest.approx(0.0, abs=1e-6)


def test_a_boost_in_one_band_does_not_read_as_a_cut_in_the_others() -> None:
    parts = ReferenceLoss(kick()).parts(outside._bell(kick(), 50, 9, 1.0))
    assert parts["tail/low"]["signed_db"] > 3
    assert abs(parts["tail/mid"]["signed_db"]) < 1.5


def test_the_first_30_ms_weigh_more() -> None:
    rng = np.random.default_rng(2)
    ref = ReferenceLoss(kick())
    n = int(0.03 * SR)
    burst = 0.05 * rng.standard_normal(n)
    early, late = kick(), kick()
    early[:n] += burst
    late[int(0.2 * SR) : int(0.2 * SR) + n] += burst
    assert ref(early) > ref(late)


def test_silence_nan_and_too_short_renders_are_the_worst_not_an_error() -> None:
    ref = ReferenceLoss(kick())
    bad = kick()
    bad[100] = np.nan
    for wrong in (np.zeros(1000), np.zeros(0), bad):
        assert ref(wrong) == loss.WORST


def test_a_silent_reference_is_refused() -> None:
    with pytest.raises(ValueError, match="silent"):
        ReferenceLoss(np.zeros(SR))


def test_parts_name_where_the_difference_is() -> None:
    ref = ReferenceLoss(kick())
    hiss = np.random.default_rng(3).standard_normal(len(kick()))
    hiss = np.diff(np.diff(hiss, prepend=0), prepend=0)
    late = kick()
    late[int(0.15 * SR) :] += 0.02 * hiss[int(0.15 * SR) :]
    parts = ref.parts(late)
    assert set(parts) == {f"{p}/{b}" for p in ("attack", "punch", "tail") for b in ("low", "mid", "high")}
    assert max(parts, key=lambda k: parts[k]["abs_db"]) == "tail/high"
    assert parts["tail/high"]["signed_db"] > 0  # the render has too much there
    assert parts["attack/low"]["abs_db"] < 0.5


# ---- note


@pytest.mark.parametrize("freq", [41.2, 46.25, 50.0, 55.0, 65.4, 87.3])
def test_note_is_the_lowest_strong_partial(freq: float) -> None:
    note, cents = estimate_note(kick(f_end=freq, drive=6.0))
    assert 440 * 2 ** ((note + cents / 100 - 69) / 12) == pytest.approx(freq, rel=0.012)
    assert -50 <= cents <= 50


# ---- parameter space and constructions


@pytest.fixture(scope="module")
def schema() -> dict[str, dict]:
    raw = json.loads((REPO / "tests" / "golden" / "param_schema_v3.json").read_text(encoding="utf-8"))
    return space.index_schema(raw)


def test_every_construction_uses_real_parameters_inside_their_ranges(schema) -> None:
    built = constructions.build_all()
    assert len({c.name for c in built}) == len(built) >= 8
    assert len({c.fixed.get("tail.waveform") for c in built}) >= 3
    for c in built:
        assert {p.group for p in c.params} == {"body", "dist", "click"}
        for key, value in c.fixed.items():
            space.check_value(schema, key, value)
        for p in c.params:
            for u in (0.0, p.to_unit(p.start), 1.0):
                space.check_value(schema, p.key, p.from_unit(u))


def test_serial_shapers_on_one_route_are_kept_apart() -> None:
    """The engine drops a second shaper that only bells separate; an effect at mix 0 keeps it (D-560)."""
    for c in constructions.build_all():
        for route in ("tail", "punch", "bus"):
            groups = sorted(
                (c.fixed[f"{g}.position"], g)
                for g in ("shpA", "shpB", "shpC", "shpD")
                if c.fixed.get(f"{g}.enabled") and c.fixed.get(f"{g}.route") == route
            )
            splits = [
                c.fixed[f"{s}.position"]
                for s in constructions.EFFECTS
                if c.fixed.get(f"{s}.enabled") and c.fixed.get(f"{s}.route") == route
            ]
            for (a, _), (b, _) in itertools.pairwise(groups):
                assert any(a <= s < b for s in splits), (c.name, route)


def test_from_unit_never_leaves_the_range() -> None:
    p = space.Param("x", 20.0, 2000.0, 100.0, "body", log=True)
    for u in (-5.0, 0.0, 0.3, 1.0, 9.0):
        assert 20.0 <= p.from_unit(u) <= 2000.0
    assert p.from_unit(p.to_unit(100.0)) == pytest.approx(100.0)


def test_a_start_preset_becomes_a_construction(schema) -> None:
    preset = json.loads((REPO / "plugin" / "presets" / "gabber_01.json").read_text(encoding="utf-8"))
    c = constructions.from_preset(preset, schema)
    values = c.values({})
    for key, value in preset["params"].items():
        if isinstance(value, (bool, str)):
            assert values[key] == value
        elif key not in constructions.NEUTRAL:
            assert values[key] == pytest.approx(value, rel=1e-3, abs=1e-3), key


def test_presets_written_by_the_fitter_pass_the_validator(tmp_path: Path, schema) -> None:
    rng = np.random.default_rng(0)
    for i, c in enumerate(constructions.build_all()):
        values = c.values({p.key: p.from_unit(rng.random()) for p in c.params})
        doc = result.preset_document(values, schema, name=f"Fit {i}", style="raw")
        assert list(doc["params"]) == list(schema)
        assert doc["macros"] == []  # a missing key would load the style's template
        (tmp_path / f"fit_{i}.json").write_text(json.dumps(doc), encoding="utf-8")
    run = subprocess.run(
        [sys.executable, str(REPO / "scripts" / "validate_presets.py"), str(tmp_path)],
        capture_output=True,
        text=True,
        check=False,
    )
    assert run.returncode == 0, run.stdout[:2000]


# ---- search, with a renderer in numpy


def _toy_render(values: dict) -> np.ndarray:
    t = np.arange(int(0.35 * SR)) / SR
    phase = 2 * np.pi * np.cumsum(50 + values["a"] * np.exp(-t / (values["b"] / 1000))) / SR
    body = np.tanh(10 ** (values["c"] / 20) * np.sin(phase))
    return body * np.exp(-t / 0.2) + 10 ** (values["d"] / 20) * np.sin(6000 * t) * np.exp(-t / 0.01)


def _toy() -> constructions.Construction:
    param = space.Param
    params = [
        param("a", 10, 1000, 60, "body", log=True),
        param("b", 5, 300, 120, "body", log=True),
        param("c", 0, 30, 3, "dist"),
        param("d", -50, 0, -25, "click"),
    ]
    return constructions.Construction("toy", {}, params)


def _toy_losses(reference: np.ndarray):
    ref = ReferenceLoss(reference)
    return lambda batch, focus: [ref(_toy_render(v), focus) for v in batch]


def test_the_search_changes_a_wrong_shaper_type_and_polishes_after_it() -> None:
    right, wrong = constructions.SHAPER_TYPES[3], constructions.SHAPER_TYPES[0]
    hidden = {"a": 300.0, "b": 35.0, "c": 14.0, "d": -12.0}
    ref = ReferenceLoss(_toy_render(hidden))

    def evaluate(batch: list[dict], focus: str) -> list[float]:
        renders = ((_toy_render(v), v["shpA.type"] == right) for v in batch)
        return [ref(x if good else x + 0.3 * x**2, focus) for x, good in renders]

    toy = replace(_toy(), fixed={"shpA.enabled": True, "shpA.type": wrong})
    budget = search.Budget(race=60, polish=400, swap=60, finalists=1)
    fit = search.fit(evaluate, [toy], seed=1, budget=budget)
    without = search.fit(evaluate, [toy], seed=1, budget=replace(budget, swap=0))
    assert fit.swaps[0] == f"shpA.type={right}"
    assert fit.values["shpA.type"] == right
    assert fit.loss < 0.2 * without.loss


def test_the_staged_search_recovers_hidden_values() -> None:
    hidden = {"a": 300.0, "b": 35.0, "c": 14.0, "d": -12.0}
    evaluate = _toy_losses(_toy_render(hidden))
    first = evaluate([_toy().values({})], "all")[0]
    fit = search.fit(
        evaluate, [_toy()], seed=1, budget=search.Budget(race=60, polish=500, swap=0, finalists=1)
    )
    assert fit.loss < 0.05 * first
    assert fit.values["a"] == pytest.approx(300, rel=0.1)
    assert fit.values["b"] == pytest.approx(35, rel=0.1)


def test_the_search_is_repeatable_and_never_returns_worse_than_the_start() -> None:
    evaluate = _toy_losses(kick())
    budget = search.Budget(race=30, polish=60, swap=0, finalists=1)
    one, two = (search.fit(evaluate, [_toy()], seed=4, budget=budget) for _ in range(2))
    assert one.values == two.values
    assert one.loss == two.loss <= evaluate([_toy().values({})], "all")[0]


def test_the_race_keeps_the_construction_that_can_do_it() -> None:
    good = _toy()
    stuck = constructions.Construction(
        "stuck", {"a": 11.0, "b": 290.0}, [p for p in good.params if p.key in "cd"]
    )
    evaluate = _toy_losses(_toy_render({"a": 300.0, "b": 35.0, "c": 14.0, "d": -12.0}))
    budget = search.Budget(race=60, polish=60, swap=0, finalists=1)
    fit = search.fit(evaluate, [stuck, good], seed=2, budget=budget)
    assert fit.construction == "toy"
    assert set(fit.race) == {"toy", "stuck"}


# ---- level lanes (D-579)


def _zaag() -> list[constructions.Construction]:
    return [c for c in constructions.build_all() if c.lane_targets]


def test_the_zaag_constructions_name_the_shapers_their_lanes_move() -> None:
    assert {c.name: c.lane_targets for c in _zaag()} == {
        "zaag_saw": ("shpC", "shpA"),
        "zaag_square": ("shpC", "shpA"),
        "zaag_two_crunches": ("shpC", "shpD", "shpA"),
    }


def test_lanes_start_without_effect_and_stay_in_order(schema, tmp_path: Path) -> None:
    rng = np.random.default_rng(0)
    for i, c in enumerate(_zaag()):
        laned = constructions.add_lanes(c, schema, 0.4)
        start = laned.values({})
        assert {k: start[k] for k in c.values({})} == c.values({})
        moved = laned.values({p.key: p.from_unit(rng.random()) for p in laned.params})
        for n, shaper in enumerate(c.lane_targets, 1):
            lane = f"lane{n}"
            assert start[f"{lane}.enabled"] is True
            assert start[f"{lane}.target"] == schema[f"{shaper}.outGain"]["id"]
            assert start[f"{lane}.depth"] < 0
            assert start[f"{lane}.points"] == 5
            assert [start[f"{lane}.p{k}.value"] for k in range(1, 6)] == [0.0] * 5
            times = [moved[f"{lane}.p{k}.time"] for k in range(1, 6)]
            assert times == sorted(times)
            assert (times[0], times[-1]) == (0.0, 1.0)
        for key, value in moved.items():
            space.check_value(schema, key, value)
        doc = result.preset_document(moved, schema, name=f"Lanes {i}", style="raw")
        (tmp_path / f"lanes_{i}.json").write_text(json.dumps(doc), encoding="utf-8")
    run = subprocess.run(
        [sys.executable, str(REPO / "scripts" / "validate_presets.py"), str(tmp_path)],
        capture_output=True,
        text=True,
        check=False,
    )
    assert run.returncode == 0, run.stdout[:2000]


def _toy_with_dip(values: dict) -> np.ndarray:
    t = np.arange(int(0.35 * SR)) / SR
    dip = np.exp(-(((t - 0.12) / 0.03) ** 2))
    hiss = np.random.default_rng(0).standard_normal(len(t)) * 0.2
    return _toy_render(values) + hiss * 10 ** (-24 * values.get("dip", 0.0) * dip / 20)


def test_lanes_are_tried_also_when_a_construction_without_them_wins_the_race() -> None:
    hidden = {"a": 300.0, "b": 35.0, "c": 14.0, "d": -12.0}
    ref = ReferenceLoss(_toy_with_dip({**hidden, "dip": 0.7}))

    def evaluate(batch: list[dict], focus: str) -> list[float]:
        return [ref(_toy_with_dip(v), focus) for v in batch]

    def add(c: constructions.Construction) -> constructions.Construction:
        return replace(c, params=[*c.params, space.Param("dip", 0, 1, 0, "lane")])

    ready = constructions.Construction("ready", hidden, [space.Param("e", 0, 1, 0.5, g) for g in ("body",)])
    laned = replace(_toy(), name="laned", lane_targets=("shpA",))
    budget = search.Budget(race=30, polish=300, swap=0, finalists=1, lanes=300)
    without = search.fit(evaluate, [ready, laned], seed=1, budget=budget)
    assert (without.construction, without.lanes) == ("ready", {})
    fit = search.fit(evaluate, [ready, laned], seed=1, budget=budget, add_lanes=add)
    assert fit.construction == "laned"
    assert fit.values["dip"] == pytest.approx(0.7, abs=0.15)
    assert fit.lanes["laned"] < without.loss


# ---- live DC (D-587)


def _dc_of(*rules):
    """Live DC per note from the values: the first rule that knows the construction's marker answers."""

    def live(batch: list[dict], places: tuple[int, ...] | None) -> list[list[tuple[float, float]]]:
        rows = [
            [(dc, 0.0) for dc in next(r for r in map(lambda f: f(v), rules) if r is not None)] for v in batch
        ]
        return [row if places is None else [row[i] for i in places] for row in rows]

    return live


DC_BUDGET = search.Budget(race=60, polish=400, swap=0, finalists=2, repair=300)
HIDDEN = {"a": 300.0, "b": 35.0, "c": 14.0, "d": -12.0}


def test_a_kick_over_the_live_dc_limit_loses_against_a_worse_one_inside_it() -> None:
    perfect = constructions.Construction(
        "perfect", {**HIDDEN, "over": 1}, [space.Param("e", 0, 1, 0.5, "body")]
    )
    evaluate = _toy_losses(_toy_render(HIDDEN))
    dull = replace(_toy(), name="dull", params=[p for p in _toy().params if p.key != "d"], fixed={"d": -40.0})
    without = search.fit(evaluate, [perfect, dull], seed=1, budget=DC_BUDGET)
    assert without.construction == "perfect"
    # Only one note of the 24 is over the limit: the search has to look at all of them.
    live = _dc_of(lambda v: [0.1] * 17 + [3.0] + [0.1] * 6 if v.get("over") else None, lambda v: [0.2] * 24)
    fit = search.fit(evaluate, [perfect, dull], seed=1, budget=DC_BUDGET, live=live)
    assert fit.construction == "dull"
    assert fit.loss > without.loss
    assert fit.dc == {"perfect": 3.0, "dull": 0.2}


def test_live_dc_is_repaired_where_the_values_allow_it() -> None:
    """More drive, more DC, and the worst note moves with it."""

    def dc(v: dict) -> list[float]:
        worst = 10 ** ((v["c"] - 10) / 10)  # the limit is at 10, the reference at 14
        return [worst * 0.8 ** abs(note - int(v["c"])) for note in range(24)]

    evaluate = _toy_losses(_toy_render(HIDDEN))
    fit = search.fit(evaluate, [_toy()], seed=1, budget=DC_BUDGET, live=_dc_of(dc))
    assert fit.dc["toy"] <= 1.0
    assert 7.0 < fit.values["c"] <= 10.0  # no further from the reference than needed
    assert fit.values["a"] == pytest.approx(300, rel=0.15)


def test_a_kick_that_cannot_be_repaired_is_returned_with_its_figure() -> None:
    evaluate = _toy_losses(_toy_render(HIDDEN))
    fit = search.fit(
        evaluate,
        [_toy()],
        seed=1,
        budget=replace(DC_BUDGET, repair=60),
        live=_dc_of(lambda _: [np.inf] * 24),
    )
    assert fit.dc == {"toy": np.inf}
    assert np.isfinite(fit.loss)


def test_the_repair_costs_a_good_fit_little() -> None:
    """The DC hangs on a value the loss hardly hears: nothing else has to give way."""

    def dc(v: dict) -> list[float]:
        return [0.5 + 40 * v["e"]] * 24

    toy = _toy()
    toy.params.append(space.Param("e", 0, 1, 0.05, "body"))
    evaluate = _toy_losses(_toy_render(HIDDEN))
    without = search.fit(evaluate, [toy], seed=1, budget=replace(DC_BUDGET, race=0))
    fit = search.fit(evaluate, [toy], seed=1, budget=replace(DC_BUDGET, race=0), live=_dc_of(dc))
    assert fit.dc["toy"] <= 1.0
    assert fit.loss < without.loss + 0.1


def test_a_kick_that_cannot_win_any_more_is_not_repaired() -> None:
    good = constructions.Construction("good", HIDDEN, [space.Param("e", 0, 1, 0.5, "body")])
    asked = []

    def dc(v: dict) -> list[float]:
        asked.append(v.get("bad", False))
        return [3.0 if v.get("bad") else 0.5] * 24

    dull = replace(_toy(), name="dull", params=[space.Param("a", 10, 1000, 60, "body")])
    dull.fixed = {"b": 35.0, "c": 2.0, "d": -40.0, "bad": True}
    fit = search.fit(
        _toy_losses(_toy_render(HIDDEN)), [dull, good], seed=1, budget=DC_BUDGET, live=_dc_of(dc)
    )
    assert fit.construction == "good"
    assert asked.count(True) == 1  # read once, for the report


def test_live_dc_inside_the_limit_changes_nothing() -> None:
    evaluate = _toy_losses(_toy_render(HIDDEN))
    budget = replace(DC_BUDGET, polish=200)
    a = search.fit(evaluate, [_toy()], seed=1, budget=budget)
    b = search.fit(evaluate, [_toy()], seed=1, budget=budget, live=_dc_of(lambda _: [1.0] * 24))
    assert (a.values, a.loss) == (b.values, b.loss)


# ---- the attack on other notes (D-588)


def _attack_of(error, dc=lambda v: 0.1):
    """Live playback of 24 notes from two rules on the values."""

    def live(batch: list[dict], places: tuple[int, ...] | None) -> list[list[tuple[float, float]]]:
        notes = range(24) if places is None else places
        return [[(dc(v), error(v, n)) for n in notes] for v in batch]

    return live


def test_the_attack_figure_reads_a_band_that_falls_and_no_overall_level() -> None:
    kick = outside.plain()
    meter = ReferenceLoss(kick)
    assert meter.attack(kick) == pytest.approx(0, abs=1e-6)
    assert meter.attack(0.2 * kick) == pytest.approx(0, abs=1e-6)
    assert meter.attack(np.concatenate([np.zeros(900), kick, np.zeros(9000)])) == pytest.approx(0, abs=0.05)
    duller = kick - 0.7 * sosfiltfilt(butter(2, (150, 1000), "bandpass", fs=SR, output="sos"), kick)
    faded = np.where(np.arange(len(kick)) < 0.01 * SR, duller, kick)
    assert 0.5 < meter.attack(faded) < 4.0
    for broken in (np.zeros(0), np.zeros(9000), np.full(9000, np.nan)):
        assert meter.attack(broken) == 50.0


def test_a_kick_whose_attack_holds_beats_a_little_closer_one() -> None:
    one = [space.Param("e", 0, 1, 0.5, "body")]
    close = constructions.Construction("close", {**HIDDEN, "thin": 1}, one)
    holds = constructions.Construction("holds", {**HIDDEN, "c": 15.0}, one)
    evaluate = _toy_losses(_toy_render(HIDDEN))
    live = _attack_of(lambda v, n: 0.3 * abs(n - 10) if v.get("thin") else 0.2)
    assert search.fit(evaluate, [close, holds], budget=DC_BUDGET).construction == "close"
    fit = search.fit(evaluate, [close, holds], budget=DC_BUDGET, live=live)
    assert fit.construction == "holds"
    assert fit.attack["close"] > fit.attack["holds"]


def test_the_search_moves_what_only_the_other_notes_hear() -> None:
    toy = _toy()
    toy.params.append(space.Param("e", 0, 1, 0.9, "body"))
    evaluate = _toy_losses(_toy_render(HIDDEN))
    live = _attack_of(lambda v, n: 8 * abs(v["e"] - 0.4) * abs(n - 10) / 10)
    fit = search.fit(evaluate, [toy], budget=replace(DC_BUDGET, race=0), live=live)
    assert fit.values["e"] == pytest.approx(0.4, abs=0.1)
    assert fit.loss < 4.0


def test_a_search_for_the_attack_never_ends_over_the_dc_limit() -> None:
    """The DC sits on a note that is not listened to, on the way to the better attack."""
    toy = _toy()
    toy.params.append(space.Param("e", 0, 1, 0.9, "body"))

    def live(batch: list[dict], places: tuple[int, ...] | None) -> list[list[tuple[float, float]]]:
        rows = [[(9.0 if v["e"] < 0.8 and n == 5 else 0.1, 6 * v["e"]) for n in range(24)] for v in batch]
        return rows if places is None else [[row[i] for i in places] for row in rows]

    evaluate = _toy_losses(_toy_render(HIDDEN))
    fit = search.fit(evaluate, [toy], budget=replace(DC_BUDGET, race=0, polish=0), live=live)
    assert fit.dc["toy"] <= 1.0
    assert fit.values["e"] >= 0.8


# The searches after the finalists, with a loss that is a plain rule on the values: no audio.


def _shaped(**fixed) -> constructions.Construction:
    return constructions.Construction(
        "shaped", {"shpA.enabled": True, "shpA.type": "hard", **fixed}, [space.Param("e", 0, 1, 0.5, "body")]
    )


def _rule(loss):
    return lambda batch, focus: [loss(v) for v in batch]


SWAP_BUDGET = search.Budget(race=0, polish=200, swap=30, finalists=2, lanes=60, repair=100)


def test_a_swap_over_the_dc_limit_does_not_hide_a_good_one_inside() -> None:
    losses = {"tanh": 1.0, "cubic": 3.0}
    evaluate = _rule(lambda v: losses.get(v["shpA.type"], 5.0))
    live = _attack_of(lambda v, n: 0.5, dc=lambda v: 5.0 if v["shpA.type"] == "tanh" else 0.1)
    assert search.fit(evaluate, [_shaped()], budget=SWAP_BUDGET).values["shpA.type"] == "tanh"
    fit = search.fit(evaluate, [_shaped()], budget=SWAP_BUDGET, live=live)
    assert fit.values["shpA.type"] == "cubic"


def test_the_last_polish_does_not_end_over_the_dc_limit() -> None:
    """Only the swapped type gains from ``e``, and too much of it puts one note over the limit."""

    def live(batch: list[dict], places: tuple[int, ...] | None) -> list[list[tuple[float, float]]]:
        rows = [[(9.0 if v["e"] > 0.8 and n == 5 else 0.1, 0.5) for n in range(24)] for v in batch]
        return rows if places is None else [[row[i] for i in places] for row in rows]

    evaluate = _rule(lambda v: 3.0 - 2 * v["e"] if v["shpA.type"] == "tanh" else 5.0)
    budget = replace(SWAP_BUDGET, swap=4)
    assert search.fit(evaluate, [_shaped()], budget=budget).values["e"] > 0.8
    fit = search.fit(evaluate, [_shaped()], budget=budget, live=live)
    assert fit.values["shpA.type"] == "tanh"
    assert fit.values["e"] <= 0.8


def test_the_last_polish_listens_to_the_attack() -> None:
    evaluate = _rule(lambda v: 2.0 if v["shpA.type"] == "tanh" else 5.0)
    live = _attack_of(lambda v, n: 10 * abs(v["e"] - 0.1) if v["shpA.type"] == "tanh" else 1.0)
    fit = search.fit(evaluate, [_shaped()], budget=replace(SWAP_BUDGET, swap=4), live=live)
    assert fit.values["shpA.type"] == "tanh"
    assert fit.values["e"] == pytest.approx(0.1, abs=0.03)


def test_a_rival_over_the_limit_does_not_stop_the_repair_of_the_next() -> None:
    closer, further = _shaped(lost=True), replace(_shaped(lost=False), name="further")
    evaluate = _rule(lambda v: 1.0 if v["lost"] else 2.0)
    live = _attack_of(lambda v, n: 0.1, dc=lambda v: 5.0 if v["lost"] else 4 * v["e"])
    fit = search.fit(evaluate, [closer, further], budget=replace(SWAP_BUDGET, swap=0), live=live)
    assert fit.construction == "further"
    assert fit.dc["further"] <= 1.0


def test_lanes_over_the_dc_limit_lose_against_the_same_kick_without_them() -> None:
    """The case of the review: the lanes sound closer, but nothing brings them inside the limit."""

    def add(c: constructions.Construction) -> constructions.Construction:
        return replace(c, fixed={**c.fixed, "laned": True}, params=[*c.params, _LANE])

    one = replace(_shaped(), lane_targets=("shpA",))
    evaluate = _rule(lambda v: 2.0 - v["depth"] if v.get("laned") else 2.3)
    live = _attack_of(lambda v, n: 0.1, dc=lambda v: 5.0 if v.get("laned") else 0.1)
    budget = replace(SWAP_BUDGET, swap=0)
    assert "depth" in search.fit(evaluate, [one], budget=budget, add_lanes=add).values
    fit = search.fit(evaluate, [one], budget=budget, add_lanes=add, live=live)
    assert "depth" not in fit.values
    assert fit.dc == {"shaped": 0.1, "shaped with lanes": 5.0}


_LANE = space.Param("depth", 0, 1, 0.5, "lane")


def test_the_attack_figure_reads_the_end_of_the_attack_too() -> None:
    kick = outside.plain()
    late = (np.arange(len(kick)) > 0.015 * SR) & (np.arange(len(kick)) < 0.045 * SR)
    assert ReferenceLoss(kick).attack(np.where(late, 0.3 * kick, kick)) > 1.0


def test_a_start_preset_with_a_low_tail_keeps_its_octave_among_those_tried(schema) -> None:
    low = constructions.from_preset({"params": {"tail.enabled": True, "tail.octave": -1}}, schema)
    assert low.octave == -1
    high = constructions.shift_octave(constructions.build_all()[0], 2)
    tried = {c.fixed["tail.octave"] for c in search._swaps(high) if c.name.startswith("tail.octave")}
    assert tried == {3}  # the schema ends there


@pytest.mark.parametrize(
    ("words", "octave", "notes"),
    [
        ([], 0, None),
        (["--tail-octave", "-1"], -1, None),
        (["--tail-octave", "-1", "--play-notes", "38", "40"], -1, (38, 39, 40)),
    ],
)
def test_octave_and_notes_reach_the_fit(
    words: list[str], octave: int, notes: tuple[int, ...] | None, monkeypatch: pytest.MonkeyPatch
) -> None:
    from kicklab.cli import main
    from kicklab.fit import run

    seen = {}
    monkeypatch.setattr(run, "fit_file", lambda *a, **k: seen.update(k) or Path("x"))
    assert main(["fit-reference", "x.wav", *words]) == 0
    assert (seen["tail_octave"], seen["play_notes"]) == (octave, notes)


def test_the_octaves_tried_follow_the_octave_of_the_tail() -> None:
    low = constructions.shift_octave(constructions.build_all()[0], -1)
    assert low.fixed["tail.octave"] == -1
    assert "tok.octave" not in low.fixed  # the click stays where it is on every note
    tried = {c.fixed["tail.octave"] for c in search._swaps(low) if c.name.startswith("tail.octave")}
    assert tried == {0, 1}


@pytest.mark.parametrize("notes", [("46", "38"), ("-1", "30"), ("30", "128")])
def test_a_wrong_range_of_notes_is_refused(notes: tuple[str, str], monkeypatch: pytest.MonkeyPatch) -> None:
    from kicklab.cli import main
    from kicklab.fit import run

    monkeypatch.setattr(run, "fit_file", lambda *a, **k: pytest.fail("nothing to fit"))
    assert main(["fit-reference", "x.wav", "--play-notes", *notes]) == 2


# ---- Uptempo preparation (D-589)


def test_a_lane_can_fall_by_36_db(schema) -> None:
    gain = schema["shpA.outGain"]
    for c in _zaag():
        laned = constructions.add_lanes(c, schema, 0.4)
        free = {p.key: p for p in laned.params}
        for n, shaper in enumerate(c.lane_targets, 1):
            raised = free[f"{shaper}.outGain"]
            assert raised.start == 0.0  # as without lanes
            floor = max(gain["min"], raised.hi + laned.fixed[f"lane{n}.depth"] * (gain["max"] - gain["min"]))
            assert raised.hi - floor >= 36.0


def test_without_the_gate_the_dc_is_read_and_decides_nothing() -> None:
    evaluate = _toy_losses(_toy_render(HIDDEN))
    one = [space.Param("e", 0, 1, 0.5, "body")]
    close = constructions.Construction("close", HIDDEN, one)
    inside = constructions.Construction("inside", {**HIDDEN, "c": 16.0}, one)
    live = _dc_of(lambda v: [0.1, 9.0 if v["c"] < 15 else 0.2])
    assert search.fit(evaluate, [close, inside], budget=DC_BUDGET, live=live).construction == "inside"
    fit = search.fit(evaluate, [close, inside], budget=DC_BUDGET, live=live, dc_gate=False)
    assert fit.construction == "close"
    assert fit.dc["close"] == 9.0


def test_without_the_gate_the_search_does_not_move_for_the_dc() -> None:
    toy = _toy()
    toy.params.append(space.Param("e", 0, 1, 0.9, "body"))
    evaluate = _toy_losses(_toy_render(HIDDEN))
    live = _attack_of(lambda v, n: 6 * abs(v["e"] - 0.4), dc=lambda v: 50 * (1 - v["e"]))
    budget = replace(DC_BUDGET, race=0, repair=1000)
    assert search.fit(evaluate, [toy], budget=budget, live=live).values["e"] > 0.9
    fit = search.fit(evaluate, [toy], budget=budget, live=live, dc_gate=False)
    assert fit.values["e"] == pytest.approx(0.4, abs=0.1)
    assert fit.dc["toy"] > 1.0


def test_the_soft_gate_costs_from_one_percent_on() -> None:
    rows = [[(share, 0.0), (0.1, 0.0)] for share in (0.5, 10.0, 20.0, 40.0)]
    assert [search._soft(r) for r in rows] == pytest.approx([0.0, 0.0, 0.5, 1.5])
    assert np.isfinite(search._soft([(np.inf, 0.0)]))


def test_under_the_soft_gate_a_much_closer_kick_may_stay_over_the_limit() -> None:
    evaluate = _toy_losses(_toy_render(HIDDEN))
    one = [space.Param("e", 0, 1, 0.5, "body")]
    close = constructions.Construction("close", HIDDEN, one)
    inside = constructions.Construction("inside", {**HIDDEN, "c": 16.0}, one)
    price = evaluate([inside.values({})], "all")[0]
    assert price > 0.2
    for share, winner in ((10 + 10 * price, "close"), (10 + 40 * price, "inside")):  # half and twice it
        live = _dc_of(lambda v, share=share: [0.1, share if v["c"] < 15 else 0.2])
        fit = search.fit(evaluate, [close, inside], budget=DC_BUDGET, live=live, dc_soft=True)
        assert fit.construction == winner
        assert fit.dc["close"] == pytest.approx(share, abs=1e-3)


REPAIR_ONLY = search.Budget(race=0, polish=0, swap=0, finalists=2, repair=300)


def _with_dc(name: str, start: float) -> constructions.Construction:
    return constructions.Construction(name, {"who": name}, [space.Param("e", 0, 1, start, "body")])


@pytest.mark.parametrize("beside", [False, True])
def test_the_soft_gate_brings_the_dc_down_also_beside_a_rival_that_ranks_worse(beside: bool) -> None:
    # The rival is close enough in loss alone, but its DC of 10 percent puts it far behind.
    live = _attack_of(lambda v, n: 0.0, dc=lambda v: 60 * v["e"] if v["who"] == "good" else 100.0)
    both = [_with_dc("good", 0.5), *([_with_dc("rival", 0.5)] if beside else [])]
    evaluate = _rule(lambda v: 3.2 if v["who"] == "good" else 3.0)
    fit = search.fit(evaluate, both, budget=REPAIR_ONLY, live=live, dc_soft=True)
    assert fit.construction == "good"
    assert fit.dc["good"] <= search.SOFT_GOAL


def test_the_soft_gate_leaves_dc_under_its_goal_alone() -> None:
    live = _attack_of(lambda v, n: 0.0, dc=lambda v: 60 * v["e"])
    fit = search.fit(
        _rule(lambda v: 1.0), [_with_dc("good", 0.25)], budget=REPAIR_ONLY, live=live, dc_soft=True
    )
    assert fit.dc["good"] == pytest.approx(15.0)


def test_the_soft_gate_hears_the_note_with_the_most_dc() -> None:
    odd = next(n for n in range(24) if n not in search._spread(24))

    def live(batch: list[dict], places: tuple[int, ...] | None) -> list[list[tuple[float, float]]]:
        notes = range(24) if places is None else places
        return [[(60 * v["e"] if n == odd else 0.1, 0.0) for n in notes] for v in batch]

    fit = search.fit(
        _rule(lambda v: 1.0), [_with_dc("good", 0.9)], budget=REPAIR_ONLY, live=live, dc_soft=True
    )
    assert fit.dc["good"] <= search.SOFT_GOAL


def test_a_warm_start_hears_the_dc_while_everything_moves_only_under_the_soft_gate() -> None:
    warm = constructions.Construction(
        "warm", {}, [space.Param(k, 0, 1, 0.5, "body") for k in ("a", "b")], warm=True, pinned=True
    )
    budget = search.Budget(swap=0, repair=0, warm=1500)
    # The loss hears only a; the DC goes away along b, which the loss does not hear.
    live = _attack_of(lambda v, n: 0.0, dc=lambda v: 100 * max(0.0, 0.9 - v["b"]))
    options = {"budget": budget, "live": live}
    soft = search.fit(_rule(lambda v: 1 + abs(v["a"] - 0.6)), [warm], dc_soft=True, **options)
    assert soft.dc["warm"] < 12
    assert soft.values["a"] == pytest.approx(0.6, abs=0.05)
    off = search.fit(_rule(lambda v: 1 + abs(v["a"] - 0.6)), [warm], dc_gate=False, **options)
    assert off.dc["warm"] > 20


def test_the_last_warm_stage_is_shorter_when_it_also_plays_live_notes(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    warm = replace(_with_dc("warm", 0.1), warm=True, pinned=True)
    steps = []
    minimise = search._Search.minimise

    def record(self, state, params, focus, sigma, renders, *rest) -> None:
        steps.append(renders)
        minimise(self, state, params, focus, sigma, renders, *rest)

    monkeypatch.setattr(search._Search, "minimise", record)
    budget = search.Budget(swap=0, repair=0, warm=1000)
    for soft, last in ((False, 500), (True, 200)):
        steps.clear()
        live = _attack_of(lambda v, n: 0.0)
        search.fit(_rule(lambda v: 1.0), [warm], budget=budget, live=live, dc_gate=False, dc_soft=soft)
        assert steps[-1] == last


def _punched(note: int = 34, **fixed) -> constructions.Construction:
    c = constructions.Construction(
        "punched", {**HIDDEN, "punch.enabled": True, **fixed}, [space.Param("e", 0, 1, 0.5, "body")]
    )
    return constructions.track_punch(c, note)


def test_the_attack_picks_the_key_tracking_of_the_punch_and_a_tie_keeps_it_full() -> None:
    evaluate = _toy_losses(_toy_render(HIDDEN))
    budget = replace(DC_BUDGET, race=0, polish=0, repair=0)
    live = _attack_of(lambda v, n: abs(v["punch.keyTrack"] - 0.25) * abs(n - 10))
    fit = search.fit(evaluate, [_punched()], budget=budget, live=live)
    assert (fit.values["punch.keyTrack"], fit.values["punch.fixedNote"]) == (0.25, 34)
    fit = search.fit(evaluate, [_punched()], budget=budget, live=_attack_of(lambda v, n: 1.0))
    assert fit.values["punch.keyTrack"] == 1.0
    fit = search.fit(evaluate, [_punched()], budget=budget)
    assert fit.values["punch.keyTrack"] == 1.0


def test_a_key_tracking_over_the_dc_limit_is_not_picked_unless_the_gate_is_off() -> None:
    evaluate = _toy_losses(_toy_render(HIDDEN))
    budget = replace(DC_BUDGET, race=0, polish=0, repair=0)
    live = _attack_of(
        lambda v, n: v["punch.keyTrack"], dc=lambda v: 9.0 if v["punch.keyTrack"] < 0.4 else 0.1
    )
    fit = search.fit(evaluate, [_punched()], budget=budget, live=live)
    assert (fit.values["punch.keyTrack"], fit.dc["punched"]) == (0.5, 0.1)
    fit = search.fit(evaluate, [_punched()], budget=budget, live=live, dc_gate=False)
    assert (fit.values["punch.keyTrack"], fit.dc["punched"]) == (0.0, 9.0)


def test_only_a_punch_that_follows_the_key_in_full_is_opened() -> None:
    assert _punched().key_tracks[0] == 1.0
    for fixed in ({"punch.enabled": False}, {"punch.keyTrack": 0.5, "punch.fixedNote": 40}):
        c = _punched(**fixed)
        assert c.key_tracks == ()
        assert c.fixed.get("punch.fixedNote") == fixed.get("punch.fixedNote")


@pytest.mark.parametrize(("words", "gate"), [([], True), (["--no-dc-gate"], False)])
def test_the_switch_of_the_dc_gate_reaches_the_fit(
    words: list[str], gate: bool, monkeypatch: pytest.MonkeyPatch
) -> None:
    from kicklab.cli import main
    from kicklab.fit import run

    seen = {}
    monkeypatch.setattr(run, "fit_file", lambda *a, **k: seen.update(k) or Path("x"))
    assert main(["fit-reference", "x.wav", *words]) == 0
    assert seen["dc_gate"] is gate
    assert seen["dc_soft"] is False
    assert main(["fit-reference", "x.wav", "--soft-dc-gate"]) == 0
    assert (seen["dc_gate"], seen["dc_soft"]) == (False, True)


@pytest.mark.parametrize(
    ("words", "gate", "soft"),
    [([], False, False), (["--dc-gate"], True, False), (["--soft-dc-gate"], False, True)],
)
def test_from_a_preset_the_dc_gate_is_off_unless_asked_for(
    words: list[str], gate: bool, soft: bool, tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    from kicklab.cli import main
    from kicklab.fit import run

    preset = tmp_path / "start.json"
    preset.write_text(json.dumps({"params": {}}), encoding="utf-8")
    seen = {}
    monkeypatch.setattr(run, "fit_file", lambda *a, **k: seen.update(k) or Path("x"))
    assert main(["fit-reference", "x.wav", "--preset", str(preset), *words]) == 0
    assert (seen["dc_gate"], seen["dc_soft"]) == (gate, soft)


@pytest.mark.parametrize("gate", [False, True])
def test_a_fit_over_the_dc_limit_warns_with_the_figure(
    gate: bool, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, caplog: pytest.LogCaptureFixture
) -> None:
    from types import SimpleNamespace

    from kicklab.fit import result, run

    dc = {"gate": gate, "inside": False, "worst_percent": 12.91, "worst_note": 38, "limit_percent": 0.1}
    attack = {"mean_db": 0.6, "worst_db": 1.0, "worst_note": 24}
    report = {"loss": 3.15, "bundled": {"a": 9.0}, "attack": attack, "live_dc": dc, "seed": 1}
    fit = SimpleNamespace(construction="start_preset", values={})
    monkeypatch.setattr(result, "ensure_private", lambda root: root)
    monkeypatch.setattr(result, "write", lambda folder, **_: folder)
    monkeypatch.setattr(run, "read_reference", lambda _: np.zeros(4800))
    monkeypatch.setattr(run, "fit_signal", lambda *a, **k: (fit, report, np.zeros(1), {}))
    with caplog.at_level(logging.WARNING):
        run.fit_file(tmp_path / "x.wav", out_root=tmp_path)
    assert "12.91 percent at note 38, 129.1 times the limit of 0.1 percent" in caplog.text
    assert ("do not ship" in caplog.text) is not gate


def test_the_uptempo_kick_has_the_measured_build() -> None:
    x = outside.uptempo()
    assert 0.375 <= len(x) / SR <= 0.4
    assert estimate_note(x)[0] == 29

    def level(kind: str, edge: float, start: float, end: float) -> float:
        band = sosfiltfilt(butter(4, edge, kind, fs=SR, output="sos"), x)
        return 10 * np.log10(np.mean(band[int(start * SR) : int(end * SR)] ** 2))

    punch, hollow, late = (level("highpass", 1000, *w) for w in ((0, 0.07), (0.12, 0.18), (0.23, 0.37)))
    assert 20 <= punch - hollow <= 45
    assert 20 <= late - hollow <= 45
    subs = [level("lowpass", 100, *w) for w in ((0.046, 0.092), (0.115, 0.184), (0.23, 0.368))]
    assert max(subs) - min(subs) < 2.0


# ---- warm start from a preset (D-620)

PRESETS = [p for d in ("plugin/presets", "tests/fixtures/retired") for p in sorted((REPO / d).glob("*.json"))]


@pytest.mark.parametrize("path", PRESETS, ids=lambda p: p.stem)
def test_a_start_preset_frees_its_gains_and_lanes_inside_the_registry(path: Path, schema) -> None:
    preset = json.loads(path.read_text(encoding="utf-8"))["params"]
    c = constructions.from_preset({"params": preset}, schema)
    assert c.warm and c.pinned
    free = {p.key: p for p in c.params}
    assert len(free) == len(c.params)
    expected = {f"{s}.outGain" for s in constructions.SHAPERS if preset[f"{s}.enabled"]}
    expected |= {f"{x}.level" for x in constructions.LAYERS if preset[f"{x}.enabled"]}
    for lane in (f"lane{n}" for n in range(1, 9)):
        if preset[f"{lane}.enabled"]:
            last = preset[f"{lane}.points"]
            expected |= {f"{lane}.depth", f"{lane}.lengthMs"}
            expected |= {f"{lane}.p{k}.value" for k in range(1, last + 1)}
            expected |= {f"{lane}.p{k}.time" for k in range(2, last)}
            expected |= {f"{lane}.p{k}.tension" for k in range(1, last)}
    assert {p.key for p in c.params if p.group == "level"} == expected
    for p in c.params:
        spec = schema[p.key]
        assert spec["min"] <= p.lo <= p.start <= p.hi <= spec["max"], p.key
    rng = np.random.default_rng(3)
    moved = c.values({p.key: p.from_unit(rng.random()) for p in c.params})
    for keys in c.ordered:
        assert [moved[k] for k in keys] == sorted(moved[k] for k in keys)
    for key, value in moved.items():
        space.check_value(schema, key, value)


def _lane(target: int, **more) -> dict:
    return {"tail.enabled": True, "lane1.enabled": True, "lane1.target": target, "lane1.points": 5, **more}


def test_a_start_preset_in_beats_frees_its_lengths_in_beats(schema) -> None:
    beats = {"lane1.syncMode": "beats", "tail.lengthMode": "beats", "tail.ampHoldBeats": 0.75}
    c = constructions.from_preset({"params": _lane(schema["tail.level"]["id"], **beats)}, schema)
    free = {p.key: p.start for p in c.params}
    assert (free["tail.ampHoldBeats"], free["lane1.lengthBeats"]) == (0.75, 1.0)
    assert not {"tail.ampHold", "lane1.lengthMs"} & set(free)


def test_a_lane_that_moves_no_sounding_level_stays_fixed(schema) -> None:
    for target in (0, schema["punch.level"]["id"], schema["shpA.outGain"]["id"]):  # none of them is on
        c = constructions.from_preset({"params": _lane(target, **{"punch.enabled": False})}, schema)
        assert not [p.key for p in c.params if p.key.startswith("lane")]
        assert c.fixed["lane1.target"] == target


def test_lane_times_out_of_order_are_read_as_the_engine_does(schema) -> None:
    times = {f"lane1.p{k}.time": t for k, t in ((2, 0.6), (3, 0.2), (4, 0.7))}
    c = constructions.from_preset({"params": _lane(schema["tail.level"]["id"], **times)}, schema)
    assert [c.values({})[f"lane1.p{k}.time"] for k in (2, 3, 4)] == [0.6, 0.6, 0.7]


def test_a_warm_start_moves_levels_then_drives_then_everything_in_small_steps() -> None:
    names = {"g": "level", "d": "dist", "b": "body"}
    warm = constructions.Construction(
        "warm", {}, [space.Param(k, 0, 1, 0.5, group) for k, group in names.items()], warm=True, pinned=True
    )
    seen = []

    def evaluate(batch: list[dict], focus: str) -> list[float]:
        assert focus == "all"
        seen.extend(dict(v) for v in batch)
        return [1 + abs(v["g"] - 0.9) + abs(v["d"] - 0.1) + abs(v["b"] - 0.9) for v in batch]

    budget = search.Budget(race=1000, polish=1000, swap=0, finalists=1, warm=200)
    fit = search.fit(evaluate, [warm], budget=budget)
    assert fit.construction == "warm"
    assert fit.loss < 2.2
    moves = [[k for k in names if len({v[k] for v in seen[a:b]}) > 1] for a, b in ((0, 45), (60, 95))]
    assert moves[0] == ["g"]
    assert "b" not in moves[1] and "d" in moves[1]
    assert len({v["b"] for v in seen[110:]}) > 5
    assert len(seen) < 260  # neither the race nor the polish of a cold start
    assert max(abs(v["g"] - 0.5) for v in seen[:9]) < 0.25


def test_a_pinned_construction_reaches_the_finals_beside_the_best_other() -> None:
    def one(name: str, start: float, pinned: bool = False) -> constructions.Construction:
        return constructions.Construction(
            name, {"at": start}, [space.Param("e", 0, 1, 0.5, "body")], pinned=pinned
        )

    built = [one("best", 1.0), one("second", 2.0), one("third", 3.0), one("last", 9.0, pinned=True)]
    for finalists in (1, 2):
        budget = replace(SWAP_BUDGET, swap=0, finalists=finalists)
        fit = search.fit(_rule(lambda v: v["at"]), built, budget=budget)
        assert set(fit.polished) == {"best", "last"}
        assert fit.construction == "best"
    assert [c.name for c in constructions.build_all() if c.pinned] == ["zaag_two_crunches"]


def test_the_best_other_construction_with_lanes_is_polished_beside_a_pinned_one() -> None:
    def one(name: str, start: float, **more) -> constructions.Construction:
        free = [space.Param("e", 0, 1, 0.5, "body")]
        return constructions.Construction(name, {"at": start}, free, **more)

    laned = {"lane_targets": ("shpA",)}
    built = [one("plain", 1.0), one("saw", 2.0, **laned), one("square", 3.0, **laned)]
    built.append(one("pinned", 9.0, pinned=True, **laned))
    budget = replace(SWAP_BUDGET, swap=0)
    fit = search.fit(_rule(lambda v: v["at"]), built, budget=budget, add_lanes=lambda c: c)
    assert set(fit.polished) == {"plain", "saw", "pinned"}


#: Presets with lanes and all 20 equalisers in use: there is no headroom to take.
FULL = {f"uptempo_{n}" for n in ("02", "03", "05", "07", "09", "10", "11")}


def test_headroom_takes_free_equalisers_and_only_for_lanes(schema) -> None:
    full = set()
    for path in PRESETS:
        c = constructions.from_preset(json.loads(path.read_text(encoding="utf-8")), schema)
        more = constructions.add_headroom(c, schema)
        before, after = c.values({}), more.values({})
        added = [k for k in schema if k.endswith(".enabled") and after[k] and not before[k]]
        lanes = sum(p.key.endswith(".depth") and p.key.startswith("lane") for p in c.params)
        if lanes and all(before[f"eq{i:02d}.enabled"] for i in range(1, 21)):
            full.add(path.stem)
            assert more == c, path.stem  # no equaliser is free: nothing changes, not even a gain
            continue
        assert len(added) == lanes, path.stem
        if not lanes:
            assert before == after
        for key, value in after.items():
            space.check_value(schema, key, value)
        shelves = sum(after[k.replace("enabled", "gain")] for k in added)
        raised = sum(after[f"{s}.outGain"] - before[f"{s}.outGain"] for s in constructions.SHAPERS)
        assert raised == pytest.approx(-shelves)
        assert (raised > 0) == (lanes > 0)
    assert full == FULL


def test_headroom_goes_to_the_first_lanes_when_too_few_equalisers_are_free(schema) -> None:
    preset = json.loads(next(p for p in PRESETS if p.stem == "zaag_02").read_text(encoding="utf-8"))
    c = constructions.from_preset(preset, schema)
    free = [f"eq{i:02d}.enabled" for i in range(1, 21) if not c.fixed.get(f"eq{i:02d}.enabled")]
    assert len(free) == 3
    for left in range(4):
        taken = replace(c, fixed={**c.fixed, **dict.fromkeys(free[left:], True)})
        before = taken.values({})
        more = constructions.add_headroom(taken, schema)
        after = more.values({})
        assert [k for k in free if after[k] and not before[k]] == free[:left]
        gains = [f"{s}.outGain" for s in constructions.SHAPERS]
        assert sum(after[k] > before[k] for k in gains) == left
        assert (more == taken) == (left == 0)


def test_the_price_of_the_dc_gate_is_said_when_both_are_run(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, caplog: pytest.LogCaptureFixture
) -> None:
    from kicklab.cli import main
    from kicklab.fit import run

    seen = []

    def fit_file(*_: object, dc_gate: bool, only: list[str] | None, **__: object) -> Path:
        seen.append((dc_gate, only))
        folder = tmp_path / f"fit_{len(seen)}"
        folder.mkdir()
        dc = {"worst_percent": 0.06 if dc_gate else 3.09, "limit_percent": 0.1}
        attack = {"mean_db": 0.56 if dc_gate else 0.43}
        report = {"loss": 5.72 if dc_gate else 4.19, "live_dc": dc, "attack": attack}
        (folder / "report.json").write_text(json.dumps(report), encoding="utf-8")
        return folder

    monkeypatch.setattr(run, "fit_file", fit_file)
    with caplog.at_level(logging.INFO):
        assert main(["fit-reference", "x.wav", "--compare-dc-gate"]) == 0
    assert seen == [(True, None), (False, None)]
    assert "the DC gate costs +1.53 dB of loss" in caplog.text
    assert "attack 0.56 and 0.43 dB off" in caplog.text
    seen.clear()
    assert main(["fit-reference", "x.wav", "--preset-only"]) == 2
    assert seen == []


def test_preset_only_starts_from_the_preset_and_nothing_else(monkeypatch: pytest.MonkeyPatch) -> None:
    from kicklab.cli import main
    from kicklab.fit import run

    seen = []
    monkeypatch.setattr(run, "fit_file", lambda *a, **k: seen.append(k) or Path("x"))
    for words, only in (([], None), (["--preset-only"], ["start_preset"])):
        assert main(["fit-reference", "x.wav", "--preset", str(PRESETS[0]), *words]) == 0
        assert (seen[-1]["only"], seen[-1]["start_preset"]["format"]) == (only, "kicksmachine.preset")


# ---- kicks made outside the engine


def test_outside_kicks_are_audible_finite_repeatable_and_different() -> None:
    made = outside.make_all()
    assert len(made) >= 8
    again = outside.make_all()
    for name, x in made.items():
        assert np.isfinite(x).all() and 0.5 < np.max(np.abs(x)) <= 1.0, name
        np.testing.assert_array_equal(x, again[name])
    for name, control in outside.CONTROL.items():
        assert ReferenceLoss(made[control])(made[name]) > 0.5, name


def test_the_named_step_is_the_only_difference_to_the_control(monkeypatch: pytest.MonkeyPatch) -> None:
    """With the step taken out, each kick is its control again."""
    plain = outside.plain()

    def silent(x: np.ndarray, freq: np.ndarray, q: float) -> np.ndarray:
        return np.zeros_like(x)

    with monkeypatch.context() as m:
        m.setattr(outside, "_moving_band", silent)
        for make in (outside.growl, outside.falling_filter):
            np.testing.assert_allclose(make(), plain, atol=1e-9)
    with monkeypatch.context() as m:
        m.setattr(outside, "fftconvolve", lambda a, b: 1e-9 * np.ones(len(a)))
        m.setattr(outside, "_unit", lambda x, unit=outside._unit: x if np.max(np.abs(x)) < 1e-6 else unit(x))
        np.testing.assert_allclose(outside.reverb_gate(), plain, atol=1e-6)
    np.testing.assert_allclose(outside._saws(0, 0, 0), outside.saw(), atol=1e-9)


def test_the_drifting_zaag_kick_moves_like_the_real_ones() -> None:
    """The middle half of 50 private references, after 1, 2, 3, 5 and 7 cycles, a little widened."""
    x = outside.zaag_drift()
    curve = ReferenceLoss(x).cycle_similarity(x)
    low, high = (0.80, 0.65, 0.50, 0.28, 0.20), (0.98, 0.93, 0.85, 0.65, 0.55)
    assert all(a <= v <= b for a, v, b in zip(low, curve, high, strict=True)), curve
    still = ReferenceLoss(x).cycle_similarity(outside.zaag_even())
    assert min(still) > 0.9


# ---- privacy

SECRET = "Some Pack Name - Secret Kick 01"


def test_output_is_only_written_where_git_ignores_it(tmp_path: Path) -> None:
    subprocess.run(["git", "init", "-q", str(tmp_path)], check=True)
    (tmp_path / ".gitignore").write_text("renders/\n", encoding="utf-8")
    result.ensure_private(tmp_path / "renders" / "fit" / "x")
    with pytest.raises(result.NotPrivateError):
        result.ensure_private(tmp_path / "docs" / "fit")
    with pytest.raises(result.NotPrivateError):
        result.ensure_private(tmp_path)


def test_a_folder_that_hides_only_some_of_the_files_is_refused(tmp_path: Path) -> None:
    subprocess.run(["git", "init", "-q", str(tmp_path)], check=True)
    (tmp_path / ".gitignore").write_text("*.json\n", encoding="utf-8")
    with pytest.raises(result.NotPrivateError):  # ab.wav holds the reference
        result.ensure_private(tmp_path / "x")


def test_git_settings_of_the_caller_do_not_open_a_folder(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path
) -> None:
    for name in ("a", "b"):
        subprocess.run(["git", "init", "-q", str(tmp_path / name)], check=True)
    monkeypatch.setenv("GIT_DIR", str(tmp_path / "b" / ".git"))
    monkeypatch.setenv("GIT_WORK_TREE", str(tmp_path / "b"))
    with pytest.raises(result.NotPrivateError):
        result.ensure_private(tmp_path / "a" / "docs")


def test_a_broken_git_link_is_not_taken_for_no_repository(tmp_path: Path) -> None:
    (tmp_path / ".git").write_text(f"gitdir: {tmp_path / 'gone'}\n", encoding="utf-8")
    with pytest.raises(result.NotPrivateError):
        result.ensure_private(tmp_path / "docs")


def test_the_default_output_folder_is_ignored_in_this_repository() -> None:
    result.ensure_private(result.DEFAULT_ROOT / "fit_00000000")
    for name in result.FILES:
        run = subprocess.run(
            ["git", "-C", str(REPO), "check-ignore", "-q", str(result.DEFAULT_ROOT / "fit_0" / name)],
            check=False,
        )
        assert run.returncode == 0, name


def test_a_failing_git_is_not_taken_for_no_repository(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path
) -> None:
    failed = subprocess.CompletedProcess([], 128, "", "fatal: detected dubious ownership in repository")
    monkeypatch.setattr(result.subprocess, "run", lambda *a, **k: failed)
    with pytest.raises(result.NotPrivateError):
        result.ensure_private(tmp_path / "x")


def test_a_reference_whose_channels_cancel_is_refused(tmp_path: Path) -> None:
    from kicklab.fit import run

    x = 0.5 * kick()
    sf.write(tmp_path / "x.wav", np.stack([x, -x], axis=1), SR)
    with pytest.raises(run.UnusableReferenceError, match="cancel"):
        run.read_reference(tmp_path / "x.wav")


def test_an_unquoted_name_is_not_repeated(capsys: pytest.CaptureFixture[str]) -> None:
    from kicklab.cli import main

    assert main(["fit-reference", *SECRET.split()]) == 2
    with pytest.raises(SystemExit):
        main(["info", *SECRET.split()])
    out = capsys.readouterr()
    assert "Secret" not in out.out + out.err


@pytest.mark.parametrize(
    "before",
    [
        [],
        ["fit-reference", "--note"],
        ["fit-reference", "--bpm"],
        ["fit-reference", "--effort"],
        ["fit-reference", "x.wav", "--workers"],
        ["fit-proof", "--seed"],
        ["fit-proof", "--"],
    ],
)
def test_a_slip_on_the_command_line_does_not_repeat_the_path(
    before: list[str], capsys: pytest.CaptureFixture[str]
) -> None:
    from kicklab.cli import main

    with pytest.raises(SystemExit) as stop:
        main([*before, f"/{SECRET}/{SECRET}.wav"])
    out = capsys.readouterr()
    assert stop.value.code == 2
    assert "Secret" not in out.out + out.err
    if before[-1:] == ["--note"]:
        assert "--note" in out.err.splitlines()[-1]  # the option at fault is named


@pytest.mark.parametrize(
    "error", [RuntimeError, ValueError, TypeError, OSError, subprocess.CalledProcessError]
)
@pytest.mark.parametrize("command", ["fit-reference", "fit-proof"])
def test_no_error_of_a_fit_shows_its_message(
    error: type[Exception],
    command: str,
    monkeypatch: pytest.MonkeyPatch,
    caplog: pytest.LogCaptureFixture,
    capsys: pytest.CaptureFixture[str],
) -> None:
    from kicklab.cli import main
    from kicklab.fit import run

    def fail(*_: object, **__: object) -> None:
        raise error(1, f"/{SECRET}/render_cli")

    monkeypatch.setattr(run, "fit_file", fail)
    monkeypatch.setattr(proof, "run_proof", fail)
    with caplog.at_level(logging.DEBUG):
        assert main([command, *(["x.wav"] if command == "fit-reference" else [])]) == 2
    out = capsys.readouterr()
    assert "Secret" not in caplog.text + out.out + out.err
    assert "fit failed" in caplog.text


def test_an_unknown_kick_of_the_proof_is_an_error(monkeypatch: pytest.MonkeyPatch) -> None:
    from kicklab.cli import main

    monkeypatch.setattr(proof, "own_kicks", dict)
    monkeypatch.setattr(proof.run, "fit_signal", lambda *a, **k: pytest.fail("nothing to fit"))
    assert main(["fit-proof", "--only", "plain", "no_such_kick"]) == 2


def test_an_unreadable_reference_is_reported_without_its_name(
    tmp_path: Path, caplog: pytest.LogCaptureFixture, capsys: pytest.CaptureFixture[str]
) -> None:
    from kicklab.cli import main

    broken = tmp_path / f"{SECRET}.wav"
    broken.write_bytes(b"not audio")
    with caplog.at_level(logging.DEBUG):
        for path in (broken, tmp_path / f"{SECRET} missing.wav"):
            assert main(["fit-reference", str(path)]) == 2
    out = capsys.readouterr()
    assert "Secret" not in caplog.text + out.out + out.err
    assert "reference" in caplog.text


def test_written_files_hold_no_name_and_the_comparison_is_reference_gap_render(
    tmp_path: Path, schema
) -> None:
    c = constructions.build_all()[0]
    ref, ren = kick(), kick(drive=8.0)
    result.write(
        tmp_path / "fit_x",
        values=c.values({}),
        schema=schema,
        reference=ref,
        render=ren,
        report={"loss": 1.0},
        style="raw",
        name="Fit x",
    )
    assert {p.name for p in (tmp_path / "fit_x").iterdir()} == set(result.FILES)
    ab, sr = sf.read(tmp_path / "fit_x" / "ab.wav")
    gap = int(result.GAP_SECONDS * SR)
    assert sr == SR and len(ab) >= len(ref) + gap + len(ren) - 100
    assert np.max(np.abs(ab)) <= 1.0
    middle = ab[len(ref) + 10 : len(ref) + gap - 1000]
    assert np.max(np.abs(middle)) == 0.0


def _write(folder: Path, schema: dict, report: dict) -> Path:
    c = constructions.build_all()[0]
    x = kick()
    return result.write(
        folder,
        values=c.values({}),
        schema=schema,
        reference=x,
        render=x,
        report=report,
        style="raw",
        name="Fit x",
    )


def test_a_second_result_does_not_replace_the_first(tmp_path: Path, schema) -> None:
    folders = [_write(tmp_path / "fit_x", schema, {"loss": i}) for i in range(3)]
    assert [f.name for f in folders] == ["fit_x", "fit_x_2", "fit_x_3"]
    assert [json.loads((f / "report.json").read_text())["loss"] for f in folders] == [0, 1, 2]
    assert {p.name for p in tmp_path.iterdir()} == {f.name for f in folders}


def test_a_result_that_cannot_be_written_leaves_nothing_behind(tmp_path: Path, schema) -> None:
    with pytest.raises(TypeError):
        _write(tmp_path / "fit_x", schema, {"loss": object()})
    assert list(tmp_path.iterdir()) == []


@pytest.mark.parametrize("name", ["zaag_swell", "level_wobble", "growl", "falling_filter"])
def test_a_fit_that_ignores_the_feature_is_seen_as_such(name: str) -> None:
    """The control in place of the fit scores a low loss for some kicks, but does not follow the movement."""
    kicks = outside.make_all()
    target, control = kicks[name], kicks[outside.CONTROL[name]]
    ignored = proof.against_control(target, control, control)
    assert ignored["fit_movement"] == ignored["control_movement"]
    assert max(ignored["control_movement"].values()) > 1.0
    exact = proof.against_control(target, control, target)
    assert max(exact["fit_movement"].values()) == 0.0
    assert exact["control_loss"] == pytest.approx(ReferenceLoss(target)(control[: len(target)]), abs=1e-3)


def test_a_fit_that_stops_early_does_not_follow_the_movement() -> None:
    x = outside.make_all()["zaag_swell"]
    assert min(proof.movement_error(x, x[: len(x) // 2]).values()) > 1.0


def test_movement_ignores_the_overall_level() -> None:
    x = outside.make_all()["zaag_swell"]
    assert max(proof.movement_error(x, 0.25 * x).values()) < 0.05


@pytest.mark.parametrize(
    ("given", "found", "cents", "expected"),
    [
        (None, 31, 20.0, 31.2),
        (31, 31, 20.0, 31.2),
        (43, 31, 20.0, 43.2),
        (19, 31, -30.0, 18.7),
        (36, 31, 20.0, 36.0),
    ],
)
def test_a_note_given_by_hand_keeps_the_cents_when_only_the_octave_differs(
    given: int | None, found: int, cents: float, expected: float
) -> None:
    from kicklab.fit import run

    note, kept = run.played_note(given, found, cents)
    assert note + kept / 100 == pytest.approx(expected)
