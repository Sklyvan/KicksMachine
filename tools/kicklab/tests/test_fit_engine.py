"""The fitter with the real engine (D-559). Needs a built ``render_cli``; the Python CI job has none."""

from __future__ import annotations

import json
from dataclasses import replace
from pathlib import Path

import numpy as np
import pytest
import soundfile as sf
from scipy.signal import butter, sosfiltfilt

from kicklab.config import REPO_ROOT
from kicklab.fit import constructions, engine, result, run, search, space
from kicklab.fit.loss import SR, ReferenceLoss

pytestmark = pytest.mark.skipif(engine.find_render_cli() is None, reason="render_cli is not built")


def test_every_shaper_of_every_construction_is_heard() -> None:
    """The engine drops shapers in silence, so each one must change the render (D-560)."""
    with engine.Engine(note=31) as eng:
        for c in constructions.build_all():
            base = c.values({})
            groups = [g for g in ("shpA", "shpB", "shpC", "shpD") if base.get(f"{g}.enabled")]
            renders = eng.render([base] + [{**base, f"{g}.enabled": False} for g in groups])
            for group, other in zip(groups, renders[1:], strict=True):
                n = min(len(other), len(renders[0]))
                assert np.max(np.abs(other[:n] - renders[0][:n])) > 1e-3, (c.name, group)


def test_every_free_parameter_changes_the_render() -> None:
    """A dead parameter wastes the search. A missing ``macros`` key once made five of them dead."""
    rng = np.random.default_rng(3)
    dead = []
    with engine.Engine(note=31) as eng:
        for c in constructions.build_all():
            moved = {p.key: p.from_unit(rng.uniform(0.35, 0.65)) for p in c.params}
            base = c.values({**moved, **{p.key: 5.0 for p in c.params if p.key.endswith(".gain")}})
            # A layer held longer than the kick never reaches its decay: keep the holds short.
            base.update({p.key: 20.0 for p in c.params if p.key.endswith(".ampHold")})
            low = [{**base, p.key: p.from_unit(0.2)} for p in c.params]
            high = [{**base, p.key: p.from_unit(0.8)} for p in c.params]
            for p, a, b in zip(c.params, eng.render(low), eng.render(high), strict=True):
                if len(a) == len(b) and np.array_equal(a, b):
                    dead.append((c.name, p.key))
    assert dead == []


def test_a_start_preset_sounds_like_the_preset() -> None:
    schema = space.index_schema(engine.read_schema())
    folders = [REPO_ROOT / "plugin" / "presets", REPO_ROOT / "tests" / "fixtures" / "retired"]
    for path in sorted(p for folder in folders for p in folder.glob("*.json")):
        doc = json.loads(path.read_text(encoding="utf-8"))
        with engine.Engine(note=31) as eng:
            real = eng.render([doc["params"]], [doc["macros"]])[0]
            built = eng.render([constructions.from_preset(doc, schema).values({})])[0]
        assert ReferenceLoss(real)(built) < 0.05, path.stem


def test_a_render_does_not_depend_on_its_place_in_the_batch() -> None:
    built = [c.values({}) for c in constructions.build_all()[:3]]
    with engine.Engine(note=31) as eng:
        together = eng.render(built)
        alone = [eng.render([v])[0] for v in built]
    for a, b in zip(together, alone, strict=True):
        np.testing.assert_array_equal(a, b)


def test_a_fit_of_the_engines_own_kick_end_to_end(tmp_path: Path) -> None:
    hidden = constructions.build_all()[0]
    rng = np.random.default_rng(5)
    values = hidden.values({p.key: p.from_unit(0.25 + 0.5 * rng.random()) for p in hidden.params})
    with engine.Engine(note=30) as eng:
        target = eng.render([values])[0]
    source = tmp_path / "in.wav"
    sf.write(source, target, SR, subtype="FLOAT")
    budget = search.Budget(race=120, polish=500, swap=0, finalists=1)
    out = run.fit_file(
        source, out_root=tmp_path / "out", budget=budget, only=[hidden.name], workers=2, seed=1
    )
    report = json.loads((out / "report.json").read_text(encoding="utf-8"))
    assert {p.name for p in out.iterdir()} == set(result.FILES)
    assert report["loss"] < 0.5 * report["loss_at_start"]
    render, _ = sf.read(out / "render.wav")
    assert ReferenceLoss(run.read_reference(source))(render) == pytest.approx(report["loss"], abs=1e-3)


@pytest.mark.skipif(
    engine.find_render_cli() is not None and engine.dsp_version() < engine.LANES_SINCE,
    reason="this render_cli has no level lanes yet",
)
def test_every_lane_of_the_zaag_constructions_is_heard() -> None:
    schema = space.index_schema(engine.read_schema())
    with engine.Engine(note=31) as eng:
        for c in constructions.build_all():
            if not c.lane_targets:
                continue
            laned = constructions.add_lanes(c, schema, 0.4)
            dips = [{f"lane{n}.p3.value": 0.6} for n in range(1, len(c.lane_targets) + 1)]
            renders = eng.render([c.values({}), laned.values({}), *(laned.values(d) for d in dips)])
            np.testing.assert_array_equal(renders[0], renders[1])
            for n, other in enumerate(renders[2:], 1):
                size = min(len(other), len(renders[0]))
                assert np.max(np.abs(other[:size] - renders[0][:size])) > 1e-3, (c.name, n)


def test_a_stereo_render_has_the_width_and_the_mono_kick() -> None:
    kick = {"master.gain": -20.0, "tail.waveform": "saw"}
    wide = {**kick, "widener.enabled": True, "widener.width": 1.6}
    dark = {**wide, "widener.freq": 16000.0}
    with engine.Engine(note=33) as eng:
        mono = eng.render([wide])[0]
        off, on, high = eng.render([kick, wide, dark], stereo=True)
    assert mono.ndim == 1
    assert off.shape == (len(mono), 2)
    assert on.shape[1] == 2 and len(on) >= len(mono)  # the side rings a little longer
    np.testing.assert_array_equal(off[:, 0], off[:, 1])
    np.testing.assert_allclose(on.mean(axis=1)[: len(mono)], mono, atol=2e-6)
    side, less = (np.sqrt(np.mean((x[:, 0] - x[:, 1]) ** 2)) for x in (on, high))
    assert side > 1.5 * less > 0


@pytest.mark.parametrize(
    ("name", "note", "dc"),
    [("heavy_drive_chain", 36, 0.007259), ("reverb_fdn_long", 29, 0.005956), ("asym_diode_dc", 29, 0.02877)],
)
def test_live_dc_reads_the_same_as_in_the_engines_own_tests(name: str, note: int, dc: float) -> None:
    """The figures of ``kLeftOut`` in tests/unit/test_level_lanes.cpp."""
    preset = REPO_ROOT / "tests" / "fixtures" / "presets" / f"{name}.json"
    values = json.loads(preset.read_text(encoding="utf-8"))["params"]
    if name == "asym_diode_dc":  # its figure is from before Bias sounded (D-646): the same kick as then
        values["shpA.bias"] = 0.0
    with engine.Engine(note=60) as eng:
        assert eng.live_dc(values, (note,))[0] * engine.DC_LIMIT == pytest.approx(dc, rel=0.01)
        assert len(eng.live_dc(values)) == len(engine.PLAY_NOTES)


def test_the_live_dc_of_the_pool_is_that_of_one_engine() -> None:
    values = [c.values({}) for c in constructions.build_all()[:3]]
    reference = np.sin(np.arange(20000) * 0.007)
    with run.Pool(reference, 31, 160.0, 2, 31.0) as pool, engine.Engine(note=31) as eng:
        dc = [[share for share, _ in rows] for rows in pool.live(values, (0, 9))]
        assert dc == [eng.live_dc(v, (24, 33)) for v in values]
        assert [share for share, _ in pool.live(values[:1])[0]] == eng.live_dc(values[0])


# ---- the attack on other notes (D-588), and kicks whose tail is an octave below the played note


def _planted_punches() -> tuple[constructions.Construction, constructions.Construction]:
    """One kick twice: its filters stand still, and its punch follows the key or does not.

    Both are the same at note 34, so a fit that hears only that note cannot tell them apart.
    """
    base = next(c for c in constructions.build_all() if c.name == "layers_split").values({})
    base.update({"tok.enabled": False, "noise.enabled": False, "punch.pitchStart": 24.0, "eq01.q": 4.0})
    base.update({"eq01.gain": 15.0, "punch.fixedNote": 34, "tail.ampAttack": 100.0})
    base.pop("busClip.drive")
    free = [space.Param("busClip.drive", 0, 24, 3, "dist")]
    follows, stays = (
        constructions.Construction(name, {**base, "punch.keyTrack": track}, free)
        for name, track in (("follows", 1.0), ("stays", 0.0))
    )
    return follows, stays


def test_a_punch_that_changes_with_the_key_is_seen_on_the_other_notes_only() -> None:
    follows, stays = _planted_punches()
    with engine.Engine(note=34) as eng:
        a, b = eng.render([follows.values({}), stays.values({})])
        np.testing.assert_array_equal(a, b)
        loss = ReferenceLoss(a, 34)
        at_home, far = ([loss.attack(x) for x in eng.live(c.values({}), (34, 44))] for c in (follows, stays))
    assert max(at_home[0], far[0]) < 0.5
    assert at_home[1] > 2.0
    assert far[1] < 0.5 * at_home[1]


def test_the_punch_that_holds_on_every_note_wins() -> None:
    follows, stays = _planted_punches()
    with engine.Engine(note=34) as eng:
        reference = eng.render([follows.values({})])[0]
    budget = search.Budget(race=0, polish=0, swap=0, finalists=2, repair=0)
    with run.Pool(reference, 34, 160.0, 2, 34.0) as pool:
        deaf = search.fit(pool, [follows, stays], budget=budget)
        fit = search.fit(pool, [follows, stays], budget=budget, live=pool.live)
    assert deaf.construction == "follows"
    assert fit.construction == "stays"
    assert fit.attack["stays"] < fit.attack["follows"]


def test_the_search_stops_a_punch_from_following_the_key() -> None:
    """The planted punch again, but with its key tracking open instead of a rival that has it."""
    follows, stays = _planted_punches()
    with engine.Engine(note=34) as eng:
        reference = eng.render([stays.values({})])[0]
        opened = constructions.track_punch(follows, 34)
        variants = [
            replace(opened, fixed={**opened.fixed, "punch.keyTrack": k}).values({}) for k in opened.key_tracks
        ]
        for x in eng.render(variants):  # the loss cannot tell them apart
            np.testing.assert_array_equal(x, reference)
    budget = search.Budget(race=0, polish=0, swap=0, finalists=1, repair=0)
    with run.Pool(reference, 34, 160.0, 2, 34.0) as pool:
        before = search.fit(pool, [follows], budget=budget, live=pool.live)
        fit = search.fit(pool, [opened], budget=budget, live=pool.live)
    assert fit.values["punch.keyTrack"] < 1.0
    assert fit.attack["follows"] < before.attack["follows"]
    assert fit.loss == before.loss


def test_a_tail_an_octave_lower_is_the_same_kick_played_an_octave_higher() -> None:
    built = constructions.build_all()
    with engine.Engine(note=26) as low, engine.Engine(note=38) as high:
        a = low.render([c.values({}) for c in built])
        b = high.render([constructions.shift_octave(c, -1).values({}) for c in built])
        plain = high.render([c.values({}) for c in built])
    for c, x, y, z in zip(built, a, b, plain, strict=True):
        loss = ReferenceLoss(x, 26)  # not zero: the engine repitches from another base, 0.001 to 1.3
        assert loss(y) < 0.3 * loss(z), c.name


def _level_above_1k(x: np.ndarray, start: float, end: float) -> float:
    band = sosfiltfilt(butter(4, 1000, "highpass", fs=SR, output="sos"), x)
    return 10 * np.log10(np.mean(band[int(start * SR) : int(end * SR)] ** 2))


def test_the_hollow_opens_only_when_the_lanes_of_both_crunches_go_down() -> None:
    schema = space.index_schema(engine.read_schema())
    c = next(c for c in constructions.build_all() if c.name == "zaag_two_crunches")
    laned = constructions.add_lanes(c, schema, 0.4)
    quiet = {"noise.level": -60.0, "tok.level": -40.0, "busClip.drive": 0.0, "rumble.level": -6.0}

    def down(*lanes: int) -> dict[str, object]:
        return laned.values({**quiet, **{f"lane{n}.p{k}.value": 1.0 for n in lanes for k in range(1, 6)}})

    with engine.Engine(note=29) as eng:
        renders = eng.render([down(), down(1, 2, 3), down(1, 3), down(2, 3)])
    # the punch has ended here
    up, both, first, second = (_level_above_1k(x, 0.15, 0.3) for x in renders)
    assert up - both > 15
    assert max(up - first, up - second) < 0.5 * (up - both)


@pytest.mark.parametrize("name", ["zaag_02", "zaag_03"])
def test_headroom_keeps_the_sound_and_lets_the_hollow_go_deeper(name: str) -> None:
    schema = space.index_schema(engine.read_schema())
    doc = json.loads((REPO_ROOT / "plugin" / "presets" / f"{name}.json").read_text(encoding="utf-8"))
    c = constructions.from_preset(doc, schema)
    more = constructions.add_headroom(c, schema)
    down = {f"lane{n}.p{k}.value": 1.0 for n in (1, 2, 3) for k in range(1, 6)}
    down.update({f"lane{n}.depth": -1.0 for n in (1, 2, 3)})
    with engine.Engine(note=29) as eng:
        plain, roomy, low, lower = eng.render(
            [c.values({}), more.values({}), c.values(down), more.values(down)]
        )
    assert ReferenceLoss(plain)(roomy) < 0.1
    assert _level_above_1k(low, 0.12, 0.3) - _level_above_1k(lower, 0.12, 0.3) > 4


def test_the_second_crunch_follows_the_key() -> None:
    crunch = next(c for c in constructions.build_all() if c.name == "zaag_two_crunches").values({})
    crunch.update({f"{x}.enabled": False for x in ("punch", "tail", "rumble", "tok", "noise")})
    for note in (28, 40):
        with engine.Engine(note=note) as eng:
            x = eng.render([crunch])[0][12000:18000]
        size = 1 << 17
        mag = np.abs(np.fft.rfft(x * np.hanning(len(x)), size))
        edge = int(np.argmax(mag > 0.3 * mag.max()))  # of the lowest strong partial
        top = edge + int(np.argmax(mag[edge : edge + 60]))
        assert top * SR / size == pytest.approx(2 * 440 * 2 ** ((note - 69) / 12), rel=0.03)


def test_the_pool_reads_the_notes_the_preset_is_made_for() -> None:
    values = constructions.build_all()[0].values({})
    reference = np.sin(np.arange(20000) * 0.007)
    with run.Pool(reference, 38, 160.0, 1, 26.0, (38, 42, 46)) as pool, engine.Engine(note=38) as eng:
        rows = pool.live([values])[0]
        assert [dc for dc, _ in rows] == eng.live_dc(values, (38, 42, 46))
        loss = ReferenceLoss(reference, 26.0)
        assert [a for _, a in rows] == [loss.attack(x) for x in eng.live(values, (38, 42, 46))]
        assert pool.live([values], (2,))[0] == rows[2:]


NO_SEARCH = search.Budget(race=0, polish=0, swap=0, finalists=1, lanes=0, repair=0)


@pytest.mark.parametrize("cents", [0.0, 30.0])
def test_a_fit_of_a_presets_own_sound_starts_at_the_preset(cents: float) -> None:
    """Also when the preset is tuned: its cents are not added a second time."""
    doc = json.loads((REPO_ROOT / "plugin" / "presets" / "gabber_01.json").read_text(encoding="utf-8"))
    params = {**doc["params"], "tune.cents": cents}
    params.update({f"macro{i}": 0.0 for i in range(1, 9)})
    with engine.Engine(note=31) as eng:
        reference = eng.render([params])[0]
    options = {"budget": replace(NO_SEARCH, warm=0), "only": ["start_preset"], "workers": 1}
    fit, report, _, _ = run.fit_signal(reference, note=31, start_preset={"params": params}, **options)
    assert fit.values["tune.cents"] == cents
    assert report["loss_at_start"] < 0.05
    detuned = {"params": {**params, "tune.cents": 0.0}}
    fit, _, _, _ = run.fit_signal(reference, note=31, start_preset=detuned, **options)
    assert fit.values["tune.cents"] == pytest.approx(cents, abs=5.0)


@pytest.mark.parametrize(("notes", "range_"), [(None, [36, 59]), ((38, 42, 46), [38, 46])])
def test_a_fit_with_a_lower_tail_plays_an_octave_higher(notes, range_: list[int]) -> None:
    built = constructions.build_all()[0]
    with engine.Engine(note=26, bpm=200.0) as eng:
        reference = eng.render([built.values({})])[0]
    options = {"bpm": 200.0, "budget": NO_SEARCH, "only": [built.name], "workers": 1}
    fit, report, _, _ = run.fit_signal(reference, tail_octave=-1, play_notes=notes, **options)
    assert (report["note"], report["tail_note"], report["play_notes"]) == (38, 26, range_)
    assert fit.values["tail.octave"] == -1
    assert report["loss"] < 0.5
    assert range_[0] <= report["live_dc"]["worst_note"] <= range_[1]
    assert (report["live_dc"]["gate"], report["live_dc"]["soft"]) == (True, False)
    with pytest.raises(ValueError, match="no MIDI note"):
        run.fit_signal(reference, tail_octave=3, **options)


def test_a_bundled_preset_with_a_low_tail_is_compared_at_its_own_octave() -> None:
    doc = json.loads((REPO_ROOT / "plugin" / "presets" / "uptempo_01.json").read_text(encoding="utf-8"))
    assert doc["params"]["tail.octave"] == -1
    with engine.Engine(note=38, bpm=200.0) as eng:
        x = eng.render([doc["params"]], [doc["macros"]])[0]
    assert run.bundled_losses(x, 26, 200.0, 26.0)["uptempo_01"] < 0.01
