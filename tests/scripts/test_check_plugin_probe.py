"""P5-PAR-001 rows 1 and 8, P5-PLG-001 row 9, P5-PRE-001 and P5-PAR-004: the probe checker on
planted probe outputs.

The real outputs come from km_plugin_probe in the Windows CI job (D-424), which needs JUCE.
"""

from __future__ import annotations

import copy
import hashlib
import json
import subprocess
import sys
from ctypes import c_float
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "scripts" / "check_plugin_probe.py"


def schema(count: int) -> dict:
    params = [{"key": f"p{i}", "automatable": True} for i in range(count)]
    params.insert(1, {"key": "internal.one", "automatable": False})
    return {"format": "kicksmachine.param-schema", "params": params}


def params_report(count: int = 208) -> dict:
    return {
        "mode": "params",
        "parameterCount": count,
        "parameters": [{"id": f"p{i}", "versionHint": 1} for i in range(count)],
        "sampleRate": 48000,
        "blockSize": 128,
        "blocksProcessed": 100,
        "latencySamples": 75,
        "busLayouts": {"mono": True, "stereo": True},
    }


def state_report(count: int = 208) -> dict:
    bad = [
        {"name": name, "maxNormalisedErrorFromDefault": 0.0}
        for name in ("empty", "truncated", "random", "large")
    ]
    bad[-1]["bytes"] = 10 * 1024 * 1024
    return {
        "mode": "state-roundtrip",
        "parameterCount": count,
        "parametersSet": count,
        "maxNormalisedError": 3e-7,
        "badInputs": bad,
        "headless": [
            headless_entry(name, rate)
            for name in (
                "init",
                *(f"style_{i}" for i in range(6)),
                "state_v1_minimal",
                "state_v2_schema2_full",
            )
            for rate in (44100, 96000)
        ],
        "unknownKey": {"maxNormalisedError": 0.0},
    }


def headless_entry(name: str, rate: int) -> dict:
    sound = hashlib.sha256(f"{name} {rate}".encode()).hexdigest()
    return {
        "id": name,
        "sampleRate": rate,
        "plugin": sound,
        "engine": sound,
        "afterEditor": sound,
    }


def run(
    tmp_path: Path,
    *,
    count: int = 208,
    params: dict | str | None = None,
    state: dict | None = None,
    log: str | None = None,
) -> int:
    args = [sys.executable, str(SCRIPT)]
    for flag, name, value in (
        ("--schema", "schema.json", schema(count)),
        ("--params", "params.json", params),
        ("--state", "state.json", state),
        ("--pluginval-log", "pluginval.log", log),
    ):
        if value is None:
            continue
        path = tmp_path / name
        path.write_text(
            value if isinstance(value, str) else json.dumps(value), encoding="utf-8"
        )
        args += [flag, str(path)]
    return subprocess.run(
        args, capture_output=True, text=True, timeout=60, check=False
    ).returncode


def test_good_outputs_pass(tmp_path: Path) -> None:
    assert run(tmp_path, params=params_report(), state=state_report()) == 0
    assert run(tmp_path, params=params_report(), log="Num parameters: 208\n") == 0
    assert (
        run(tmp_path, params=params_report(), log="no parameter line in this log\n")
        == 0
    )


def test_more_than_256_parameters_fail(tmp_path: Path) -> None:
    assert run(tmp_path, count=256, params=params_report(256)) == 0
    assert run(tmp_path, count=257, params=params_report(257)) == 1


def set_path(report: dict, path: tuple, value: object) -> dict:
    out = copy.deepcopy(report)
    target = out
    for key in path[:-1]:
        target = target[key]
    target[path[-1]] = value
    return out


@pytest.mark.parametrize(
    "path, value",
    [
        (("parameterCount",), 207),
        (("parameters", 3, "id"), "p4"),
        (("parameters", 3, "id"), "internal.one"),
        (("parameters", 0, "versionHint"), 2),
        (("blocksProcessed",), 99),
        (("latencySamples",), 0),
        (("latencySamples",), 81),
        (("sampleRate",), 44100),
        (("busLayouts", "mono"), False),
        (("mode",), "state-roundtrip"),
    ],
)
def test_each_planted_params_fault_fails(
    tmp_path: Path, path: tuple, value: object
) -> None:
    assert run(tmp_path, params=set_path(params_report(), path, value)) == 1


@pytest.mark.parametrize(
    "path, value",
    [
        (("parameterCount",), 207),
        (("parametersSet",), 1),
        (("maxNormalisedError",), 2e-6),
        (("maxNormalisedError",), float("nan")),
        (("maxNormalisedError",), None),
        (("badInputs",), []),
        (("badInputs", 1, "maxNormalisedErrorFromDefault"), 0.5),
        (("badInputs", 3, "bytes"), 1000),
        (("unknownKey", "maxNormalisedError"), 1.0),
        (("unknownKey",), None),
        (("headless",), None),
        (("headless",), []),
        (("headless", 0), 5),
        (("headless", 2, "plugin"), "0" * 64),
        (("headless", 2, "engine"), "0" * 64),
        (("headless", 3, "afterEditor"), None),
        (("headless", 3, "sampleRate"), 48000),
        (("headless", 3), headless_entry("style_1", 96000)),
        (("headless", 5), {**headless_entry("style_0", 44100), "id": "style_1"}),
        (("headless", 14, "id"), "style_6"),
        (("headless", 16, "id"), "style_6"),
    ],
)
def test_each_planted_state_fault_fails(
    tmp_path: Path, path: tuple, value: object
) -> None:
    assert run(tmp_path, state=set_path(state_report(), path, value)) == 1


def test_a_log_count_that_differs_fails(tmp_path: Path) -> None:
    assert run(tmp_path, params=params_report(), log="Num parameters: 209\n") == 1


@pytest.mark.parametrize("text", ["", "{", "[1, 2]", "the probe crashed"])
def test_unreadable_output_fails(tmp_path: Path, text: str) -> None:
    assert run(tmp_path, params=text) == 1


# P5-PAR-005 row 3: --host-params.


def host_entry(i: int) -> dict:
    kinds = (("float", 0), ("int", 4), ("choice", 4), ("bool", 2))
    kind, steps = kinds[i % 4]
    top = 0.1 * (i + 1) if kind == "float" else steps - 1
    return {
        "id": f"p{i}",
        "versionHint": 1,
        "type": kind,
        "min": 0,
        "max": top,
        "steps": steps,
    }


def host_run(tmp_path: Path, now: list[dict], old: object) -> int:
    """`now` as the probe prints it: floats widened to double, one more field."""
    for p in now:
        if number_like(p.get("max")):
            p["max"] = c_float(p["max"]).value if p["max"] < 1e30 else p["max"]
        p["discrete"] = p.get("steps") != 0
    keys = [{"key": p["id"], "automatable": True} for p in now]
    report = {**params_report(len(now)), "parameters": now}
    for name, value in (
        ("schema", {"params": keys}),
        ("params", report),
        ("host", old),
    ):
        (tmp_path / f"{name}.json").write_text(json.dumps(value), encoding="utf-8")
    args = ("--schema", "schema.json", "--params", "params.json")
    return subprocess.run(
        [sys.executable, str(SCRIPT), *args, "--host-params", "host.json"],
        cwd=tmp_path,
        check=False,
        capture_output=True,
    ).returncode


def number_like(value: object) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def host_list(count: int = 208) -> dict:
    return {
        "format": "kicksmachine.host-params",
        "schema_version": 2,
        "parameters": [host_entry(i) for i in range(count)],
    }


def test_the_same_host_list_passes(tmp_path: Path) -> None:
    assert host_run(tmp_path, host_list()["parameters"], host_list()) == 0


def test_new_host_parameters_pass_in_any_place(tmp_path: Path) -> None:
    now = host_list()["parameters"]
    for place in (0, 100, len(now) + 2):
        now.insert(place, {**host_entry(900 + place), "id": f"new{place}"})
    assert host_run(tmp_path, now, host_list()) == 0


@pytest.mark.parametrize(
    ("place", "field", "value"),
    [
        (0, "type", "int"),
        (4, "min", -0.001),
        (4, "max", 0.5001),
        (5, "max", 1e300),
        (5, "steps", 5),
        (6, "max", 4),
        (7, "type", "choice"),
        (207, "id", "p208"),
    ],
)
def test_a_changed_host_parameter_fails(
    tmp_path: Path, place: int, field: str, value: object
) -> None:
    now = host_list()["parameters"]
    now[place][field] = value
    assert host_run(tmp_path, now, host_list()) == 1


@pytest.mark.parametrize("field", ["type", "min", "max", "steps"])
def test_a_host_field_the_probe_leaves_out_fails(tmp_path: Path, field: str) -> None:
    now = host_list()["parameters"]
    del now[3][field]
    assert host_run(tmp_path, now, host_list()) == 1


def test_a_moved_or_missing_host_parameter_fails(tmp_path: Path) -> None:
    now = host_list()["parameters"]
    now[10], now[11] = now[11], now[10]
    assert host_run(tmp_path, now, host_list()) == 1
    assert host_run(tmp_path, host_list()["parameters"][:-1], host_list()) == 1


@pytest.mark.parametrize(
    "old", [{}, host_list(0), host_list(207), {**host_list(), "format": "x"}, []]
)
def test_a_wrong_frozen_list_fails(tmp_path: Path, old: object) -> None:
    assert host_run(tmp_path, host_list()["parameters"], old) == 1


# P5-PRE-001 rows 6, 10 and 12, P5-PAR-004 rows 7 and 8: --presets, --editor and --preset-dir.

# id, family, verified, macro names. One verified preset and two per family: not the shipped set.
SYNTHETIC = [
    ("aaa_1", "hardstyle", False, ["Punch", "Tail", "Drive", "Boost"]),
    ("zzz_2", "hardstyle", True, ["Punch"]),
    ("kick_a", "rawstyle", False, ["Tail", "Bite and snarl", "Drive", "Bells", "Sub"]),
    ("kick_b", "rawstyle", False, ["Punch"]),
    ("m9", "hardcore", False, ["Punch", "Length"]),
    ("x_long", "uptempo", False, ["Punch", "Tail"]),
]
SHOWN = 2  # kick_a: five macros


def preset_dir(tmp_path: Path) -> Path:
    directory = tmp_path / "presets"
    directory.mkdir(exist_ok=True)
    for name, family, verified, macros in SYNTHETIC:
        preset = {
            "metadata": {"name": name, "family": family, "verified": verified},
            "macros": [{"name": macro, "targets": []} for macro in macros],
        }
        data = (json.dumps(preset, indent=2) + "\n").encode("utf-8")
        (directory / f"{name}.json").write_bytes(data)
    (directory / "README.md").write_text("not a preset\n", encoding="utf-8")
    return directory


def presets_report(directory: Path) -> dict:
    listed: list[dict] = [{"id": "init", "sha256": ""}]
    for name, _, verified, _ in SYNTHETIC:
        raw = (directory / f"{name}.json").read_bytes()
        listed.append(
            {
                "id": name,
                "sha256": hashlib.sha256(raw).hexdigest(),
                "maxHostError": 2e-7,
                "unverified": not verified,
            }
        )
    return {
        "mode": "presets",
        "presets": listed,
        "rejected": 0,
        "parameterCountAfterLoads": 208,
        "parameterIdsUnchanged": True,
        "tempo": {"preset": "m9", "samplesAt90": 40000, "samplesAt150": 24000},
        "unknownPresetIgnored": True,
    }


def editor_report() -> dict:
    items = [{"id": "init", "text": "Init", "heading": ""}]
    for name, family, verified, _ in SYNTHETIC:
        text = name if verified else f"{name} (unverified)"
        items.append({"id": name, "text": text, "heading": family.title()})
    macros = SYNTHETIC[SHOWN][3]
    knobs = [
        {
            "component": f"macroKnob{n}",
            "parameter": f"macro{n}",
            "label": f"{n} {macros[n - 1]}" if n <= len(macros) else f"{n} unused",
            "enabled": n <= len(macros),
        }
        for n in range(1, 9)
    ]
    return {
        "mode": "editor",
        "presetItems": items,
        "selectSetsPreset": True,
        "maxHostError": 0.0,
        "presetSelectIsTopMost": True,
        "paramControls": 208,
        "macroPreset": SYNTHETIC[SHOWN][0],
        "macroKnobs": knobs,
        "macroCount": len(macros),
        "macroGroup": "Macro knobs",
        "gestureBegin": 1,
        "gestureEnd": 1,
        "moveChangesHost": True,
        "moveChangesSound": True,
        "mappedDisabled": True,
        "windowRefreshes": False,
        "openCloseCycles": 50,
        "audioAllocations": 0,
    }


def cache_report() -> dict:
    ids = ["init", *(name for name, *_ in SYNTHETIC)]
    return {
        "mode": "cache",
        "presets": [
            {"id": i, "liveFirst": True, "hitIsReference": True, "prewarmedHit": True}
            for i in ids
        ],
        "changesDuringRender": 80,
        "hitsAfterChange": 50,
        "missesAfterChange": 30,
        "lifecycleRounds": 40,
        "audioAllocations": 0,
    }


def latency_report() -> dict:
    figures = {44100: 73, 48000: 75, 88200: 89, 96000: 92, 176400: 120, 192000: 125}
    return {
        "mode": "latency",
        "rates": [
            {"sampleRate": float(rate), "limiter": n, "reported": [n] * 11}
            for rate, n in figures.items()
        ],
    }


def check(
    tmp_path: Path,
    *,
    cache: dict | str | None = None,
    latency: dict | str | None = None,
    presets: dict | str | None = None,
    editor: dict | str | None = None,
    directory: Path | None = None,
    retired: Path | None = None,
) -> tuple[int, str]:
    (tmp_path / "schema.json").write_text(json.dumps(schema(208)), encoding="utf-8")
    args = [sys.executable, str(SCRIPT), "--schema", str(tmp_path / "schema.json")]
    for flag, value in (
        ("--presets", presets),
        ("--editor", editor),
        ("--cache", cache),
        ("--latency", latency),
    ):
        if value is None:
            continue
        path = tmp_path / f"{flag[2:]}.json"
        path.write_text(
            value if isinstance(value, str) else json.dumps(value), encoding="utf-8"
        )
        args += [flag, str(path)]
    if directory is not None:
        args += ["--preset-dir", str(directory)]
    if retired is not None:
        args += ["--retired-dir", str(retired)]
    done = subprocess.run(args, capture_output=True, text=True, timeout=60, check=False)
    return done.returncode, done.stdout + done.stderr


def test_a_retired_preset_is_played_and_not_listed(tmp_path: Path) -> None:
    directory = preset_dir(tmp_path)
    retired = REPO / "tests" / "fixtures" / "retired"
    cache = cache_report()
    code, out = check(tmp_path, cache=cache, directory=directory, retired=retired)
    assert code == 1 and "zaag_01 is missing" in out
    cache["presets"].append(cache["presets"][-1] | {"id": "zaag_01"})
    code, out = check(tmp_path, cache=cache, directory=directory, retired=retired)
    assert code == 0, out
    presets = presets_report(directory)
    presets["presets"].append(presets["presets"][-1] | {"id": "zaag_01"})
    code, out = check(tmp_path, presets=presets, directory=directory, retired=retired)
    assert code == 1 and "zaag_01 has no file" in out


def test_good_preset_and_editor_reports_pass(tmp_path: Path) -> None:
    directory = preset_dir(tmp_path)
    presets, editor = presets_report(directory), editor_report()
    for given in (
        {"presets": presets},
        {"editor": editor},
        {"presets": presets, "directory": directory},
        {"editor": editor, "directory": directory},
        {"presets": presets, "editor": editor, "directory": directory},
        {"presets": presets, "editor": editor},
    ):
        code, out = check(tmp_path, **given)
        assert code == 0, (sorted(given), out)


def test_every_report_together_passes(tmp_path: Path) -> None:
    directory = preset_dir(tmp_path)
    files = {
        "--params": params_report(),
        "--state": state_report(),
        "--presets": presets_report(directory),
        "--editor": editor_report(),
        "--cache": cache_report(),
        "--latency": latency_report(),
        "--schema": schema(208),
    }
    args = [sys.executable, str(SCRIPT), "--preset-dir", str(directory)]
    for flag, value in files.items():
        path = tmp_path / f"{flag[2:]}.json"
        path.write_text(json.dumps(value), encoding="utf-8")
        args += [flag, str(path)]
    done = subprocess.run(args, capture_output=True, text=True, timeout=60, check=False)
    assert done.returncode == 0, done.stdout


def test_the_repository_presets_are_read(tmp_path: Path) -> None:
    real = sorted((REPO / "plugin" / "presets").glob("*.json"))
    listed: list[dict] = [{"id": "init", "sha256": ""}]
    for path in real:
        metadata = json.loads(path.read_bytes())["metadata"]
        listed.append(
            {
                "id": path.stem,
                "sha256": hashlib.sha256(path.read_bytes()).hexdigest().upper(),
                "maxHostError": 0.0,
                "unverified": not metadata["verified"],
            }
        )
    report = presets_report(preset_dir(tmp_path)) | {"presets": listed}
    report["tempo"]["preset"] = "frenchcore_01"
    code, out = check(tmp_path, presets=report, directory=REPO / "plugin" / "presets")
    assert code == 0, out


DELETE = object()


def planted(report: dict, path: tuple, value: object) -> dict:
    if value is not DELETE:
        return set_path(report, path, value)
    out = copy.deepcopy(report)
    target = out
    for key in path[:-1]:
        target = target[key]
    del target[path[-1]]
    return out


PRESET_FAULTS = [
    (("mode",), "editor"),
    (("presets",), []),
    (("presets",), DELETE),
    (("presets", 0), DELETE),  # no init
    (("presets", 0, "id"), "first"),
    (("presets", 0, "sha256"), "0" * 64),
    (("presets", 1), DELETE),  # a file is missing, and only five are left
    (("presets", 2, "id"), "aaa_1"),
    (("presets", 2, "id"), "other"),
    (("presets", 1, "sha256"), "0" * 64),
    (("presets", 1, "sha256"), ""),
    (("presets", 1, "sha256"), DELETE),
    (("presets", 1, "maxHostError"), 2e-6),
    (("presets", 1, "maxHostError"), float("nan")),
    (("presets", 6, "maxHostError"), DELETE),
    (("presets", 1, "unverified"), False),
    (("presets", 2, "unverified"), True),
    (("presets", 1, "unverified"), DELETE),
    (("rejected",), 1),
    (("rejected",), False),
    (("rejected",), DELETE),
    (("parameterCountAfterLoads",), 209),
    (("parameterCountAfterLoads",), DELETE),
    (("parameterIdsUnchanged",), False),
    (("parameterIdsUnchanged",), DELETE),
    (("unknownPresetIgnored",), False),
    (("unknownPresetIgnored",), 1),
    (("tempo",), DELETE),
    (("tempo", "preset"), "init"),
    (("tempo", "preset"), "no_such"),
    (("tempo", "samplesAt90"), 24000),  # a tempo that never reaches the engine
    (("tempo", "samplesAt90"), 31199),
    (("tempo", "samplesAt90"), 0),
    (("tempo", "samplesAt150"), 0),
    (("tempo", "samplesAt150"), float("nan")),
    (("tempo", "samplesAt150"), DELETE),
]


@pytest.mark.parametrize("path, value", PRESET_FAULTS)
def test_each_planted_presets_fault_fails(
    tmp_path: Path, path: tuple, value: object
) -> None:
    directory = preset_dir(tmp_path)
    report = planted(presets_report(directory), path, value)
    code, out = check(tmp_path, presets=report, directory=directory)
    assert code == 1 and "FAILED" in out, out


def test_the_tempo_ratio_boundary_passes(tmp_path: Path) -> None:
    directory = preset_dir(tmp_path)
    report = set_path(presets_report(directory), ("tempo", "samplesAt90"), 31200)
    assert check(tmp_path, presets=report, directory=directory)[0] == 0


def test_five_bundled_presets_fail_without_a_folder(tmp_path: Path) -> None:
    report = presets_report(preset_dir(tmp_path))
    del report["presets"][1]
    code, out = check(tmp_path, presets=report)
    assert code == 1, out


EDITOR_FAULTS = [
    (("mode",), "presets"),
    (("presetItems",), []),
    (("presetItems",), DELETE),
    (("presetItems", 0), DELETE),
    (("presetItems", 0, "text"), "Default"),
    (("presetItems", 1), DELETE),
    (("presetItems", 2, "id"), "aaa_1"),
    (("presetItems", 1, "text"), "aaa_1"),  # the unverified badge is gone
    (("presetItems", 2, "text"), "zzz_2 (unverified)"),  # a verified preset
    (("presetItems", 1, "text"), ""),
    (("presetItems", 1, "heading"), ""),
    (("presetItems", 1, "heading"), DELETE),
    (("presetItems", 2, "heading"), "Rawstyle"),  # Hardstyle, Rawstyle, Rawstyle...
    (("presetItems", 4, "heading"), "Hardstyle"),  # a heading that comes back
    (("selectSetsPreset",), False),
    (("selectSetsPreset",), DELETE),
    (("maxHostError",), 2e-6),
    (("maxHostError",), DELETE),
    (("presetSelectIsTopMost",), False),
    (("paramControls",), 207),
    (("paramControls",), DELETE),
    (("macroPreset",), "init"),
    (("macroPreset",), "no_such"),
    (("macroKnobs",), []),
    (("macroKnobs", 7), DELETE),
    (("macroKnobs", 0, "component"), "slider1"),
    (("macroKnobs", 1, "component"), "macroKnob1"),
    (("macroKnobs", 0, "parameter"), "macro2"),
    (("macroKnobs", 7, "parameter"), DELETE),
    (("macroKnobs", 0, "label"), "Tail"),
    (("macroKnobs", 0, "label"), "1 "),
    (("macroKnobs", 0, "label"), "1 unused"),
    (("macroKnobs", 0, "label"), "1 Punch"),  # another preset's name
    (("macroKnobs", 0, "enabled"), False),
    (("macroKnobs", 5, "enabled"), True),
    (("macroKnobs", 5, "label"), "6 Shine"),
    (("macroKnobs", 7, "label"), "unused"),
    (("macroCount",), 4),
    (("macroCount",), 6),
    (("macroCount",), 0),
    (("macroCount",), 9),
    (("macroGroup",), "Macros"),
    (("macroGroup",), DELETE),
    (("gestureBegin",), 0),
    (("gestureEnd",), 0),
    (("gestureBegin",), 2),
    (("gestureEnd",), True),
    (("moveChangesHost",), False),
    (("moveChangesSound",), False),
    (("mappedDisabled",), False),
    (("windowRefreshes",), DELETE),
    (("windowRefreshes",), 1),
    (("openCloseCycles",), 49),
    (("openCloseCycles",), DELETE),
    (("audioAllocations",), 1),
    (("audioAllocations",), False),
    (("audioAllocations",), DELETE),
]


@pytest.mark.parametrize("path, value", EDITOR_FAULTS)
def test_each_planted_editor_fault_fails(
    tmp_path: Path, path: tuple, value: object
) -> None:
    directory = preset_dir(tmp_path)
    report = planted(editor_report(), path, value)
    code, out = check(tmp_path, editor=report, directory=directory)
    assert code == 1 and "FAILED" in out, out


CACHE_FAULTS = [
    (("mode",), "editor"),
    (("presets",), DELETE),
    (("presets", 0), DELETE),
    (("presets", 3), DELETE),
    (("presets", 1, "liveFirst"), False),
    (("presets", 1, "hitIsReference"), False),
    (("presets", 6, "hitIsReference"), 1),
    (("presets", 6, "hitIsReference"), DELETE),
    (("presets", 0, "prewarmedHit"), False),
    (("presets", 2, "prewarmedHit"), DELETE),
    (("changesDuringRender",), 49),
    (("changesDuringRender",), DELETE),
    (("hitsAfterChange",), 0),
    (("missesAfterChange",), 0),
    (("lifecycleRounds",), 19),
    (("audioAllocations",), 1),
    (("audioAllocations",), False),
    (("audioAllocations",), DELETE),
]


def test_a_good_cache_report_passes(tmp_path: Path) -> None:
    for directory in (None, preset_dir(tmp_path)):
        code, out = check(tmp_path, cache=cache_report(), directory=directory)
        assert code == 0, out


@pytest.mark.parametrize("path, value", CACHE_FAULTS)
def test_each_planted_cache_fault_fails(
    tmp_path: Path, path: tuple, value: object
) -> None:
    report = planted(cache_report(), path, value)
    code, out = check(tmp_path, cache=report, directory=preset_dir(tmp_path))
    assert code == 1 and "FAILED" in out, out


@pytest.mark.parametrize(
    "path, value",
    [
        (("mode",), "cache"),
        (("rates",), []),
        (("rates", 1, "sampleRate"), 44100.0),
        (("rates", 1, "limiter"), 0),
        (("rates", 1), {"sampleRate": 48000.0, "limiter": 76, "reported": [76] * 11}),
        (("rates", 2), {"sampleRate": 88200.0, "limiter": 0, "reported": [0] * 11}),
        *((("rates", rate, "reported", 10), 81) for rate in range(6)),
        (("rates", 3, "reported", 0), 0),
        (("rates", 3, "reported", 1), None),
        (("rates", 4, "reported"), []),
        (("rates", 4, "reported"), [120] * 10),
    ],
)
def test_each_planted_latency_fault_fails(
    tmp_path: Path, path: tuple, value: object
) -> None:
    code, out = check(tmp_path, latency=latency_report())
    assert code == 0, out
    code, out = check(tmp_path, latency=planted(latency_report(), path, value))
    assert code == 1 and "FAILED" in out, out


def test_one_heading_for_every_family_fails(tmp_path: Path) -> None:
    editor = editor_report()
    for item in editor["presetItems"][1:]:
        item["heading"] = "Presets"
    code, out = check(tmp_path, editor=editor, directory=preset_dir(tmp_path))
    assert code == 1 and "heading" in out, out


def test_the_editor_list_is_compared_with_the_probes_presets(tmp_path: Path) -> None:
    directory = preset_dir(tmp_path)
    editor = editor_report()
    more = presets_report(directory)
    more["presets"].append(dict(more["presets"][1], id="only_in_the_probe"))
    code, out = check(tmp_path, presets=more, editor=editor)
    assert code == 1 and "only_in_the_probe" in out, out
    editor["presetItems"].append(
        {"id": "only_listed", "text": "x (unverified)", "heading": "Uptempo"}
    )
    code, out = check(tmp_path, presets=presets_report(directory), editor=editor)
    assert code == 1 and "only_listed" in out, out


def test_the_badge_is_checked_against_the_probes_presets(tmp_path: Path) -> None:
    directory = preset_dir(tmp_path)
    editor = set_path(editor_report(), ("presetItems", 1, "text"), "aaa_1")
    code, out = check(tmp_path, presets=presets_report(directory), editor=editor)
    assert code == 1 and "unverified" in out, out


@pytest.mark.parametrize("flag", ["presets", "editor"])
@pytest.mark.parametrize("text", ["", "{", "[1, 2]", '{"mode": 3}'])
def test_unreadable_preset_or_editor_output_fails(
    tmp_path: Path, flag: str, text: str
) -> None:
    assert check(tmp_path, **{flag: text})[0] == 1


@pytest.mark.parametrize(
    "flag, text",
    [
        ("presets", '{"mode": "presets", "presets": [1, 2]}'),
        ("editor", '{"mode": "editor", "presetItems": ["init"]}'),
    ],
)
def test_wrongly_shaped_lists_fail_without_a_crash(
    tmp_path: Path, flag: str, text: str
) -> None:
    code, out = check(tmp_path, **{flag: text})
    assert code == 1 and "Traceback" not in out, out


@pytest.mark.parametrize("broken", ["missing", "empty", "not json"])
def test_a_preset_folder_that_cannot_be_read_fails(tmp_path: Path, broken: str) -> None:
    directory = tmp_path / "broken"
    if broken != "missing":
        directory.mkdir()
    if broken == "not json":
        (directory / "a.json").write_text("{", encoding="utf-8")
    report = presets_report(preset_dir(tmp_path))
    code, out = check(tmp_path, presets=report, directory=directory)
    assert code == 1 and "Traceback" not in out, out


def test_a_report_is_required(tmp_path: Path) -> None:
    assert check(tmp_path, directory=preset_dir(tmp_path))[0] == 2
