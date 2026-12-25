"""The fitter with the real engine (D-559). Needs a built ``render_cli``; the Python CI job has none."""

from __future__ import annotations

import json
from pathlib import Path

import numpy as np
import pytest
import soundfile as sf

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
    for path in sorted((REPO_ROOT / "plugin" / "presets").glob("*.json")):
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
    assert off.shape == on.shape == (len(mono), 2)
    np.testing.assert_array_equal(off[:, 0], off[:, 1])
    np.testing.assert_allclose(on.mean(axis=1), mono, atol=2e-6)
    side, less = (np.sqrt(np.mean((x[:, 0] - x[:, 1]) ** 2)) for x in (on, high))
    assert side > 1.5 * less > 0
