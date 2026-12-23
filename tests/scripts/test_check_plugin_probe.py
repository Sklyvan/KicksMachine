"""P5-PAR-001 rows 1 and 8, P5-PLG-001 row 9: the probe checker on planted probe outputs.

The real outputs come from km_plugin_probe in the Windows CI job (D-424), which needs JUCE.
"""

from __future__ import annotations

import copy
import json
import subprocess
import sys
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
        "unknownKey": {"maxNormalisedError": 0.0},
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
