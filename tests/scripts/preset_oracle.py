"""Shared oracle of the P1-PRE-001 preset tests (not a test module).

Everything the validator is checked against comes from files the validator does not own: the frozen
parameter snapshot (tests/golden/param_schema_v*.json) and the style table in the C++ engine source
(read as text, never edited). Documents are plain dicts; strings that look like paths or audio are
assembled from pieces by the callers so privacy_scan.py --all stays clean.
"""

from __future__ import annotations

import contextlib
import functools
import importlib.util
import io
import json
import re
import sys
from pathlib import Path
from types import ModuleType
from typing import Any

REPO = Path(__file__).resolve().parents[2]
GOLDEN = REPO / "tests" / "golden"
SCRIPT = REPO / "scripts" / "validate_presets.py"
SCHEMA_FILE = REPO / "tools" / "config" / "preset.schema.json"
FIXTURES = REPO / "tests" / "fixtures" / "presets"
PLUGIN_PRESETS = REPO / "plugin" / "presets"
RETIRED_PRESETS = (
    REPO / "tests" / "fixtures" / "retired"
)  # off the list, still tested (D-697)
MACROS_CPP = REPO / "plugin" / "Source" / "engine" / "Macros.cpp"
FORMAT = "kicksmachine.preset"


@functools.cache
def current_version() -> int:
    """The highest tests/golden/param_schema_v<N>.json: the current preset schema version."""
    versions = [
        int(m.group(1))
        for p in GOLDEN.glob("param_schema_v*.json")
        if (m := re.fullmatch(r"param_schema_v(\d+)\.json", p.name))
    ]
    assert versions, "no tests/golden/param_schema_v<N>.json found"
    return max(versions)


@functools.cache
def snapshot() -> dict[str, dict[str, Any]]:
    """Parameter key -> spec of the current frozen snapshot."""
    data = json.loads(
        (GOLDEN / f"param_schema_v{current_version()}.json").read_text(encoding="utf-8")
    )
    return {p["key"]: p for p in data["params"]}


@functools.cache
def styles() -> tuple[tuple[str, str], ...]:
    """(style id, family) in engine order, parsed from the kStyles table of Macros.cpp."""
    text = MACROS_CPP.read_text(encoding="utf-8")
    start = text.index("constexpr StyleInfo kStyles[]")
    block = text[start : text.index("};", start)]
    rows = re.findall(r'\{"(\w+)",\s*"(\w+)",\s*"[^"]*",\s*[\d.]+f,\s*[\d.]+f\}', block)
    assert len(rows) >= 30, f"style table not found in Macros.cpp ({len(rows)} rows)"
    return tuple(rows)


STYLE = "zaag"


def style_family(style: str) -> str:
    return dict(styles())[style]


def automatable_float_keys() -> list[str]:
    return [
        k
        for k, p in snapshot().items()
        if p["automatable"] and p["type"] == "float" and not k.startswith("macro")
    ]


def value_for(spec: dict[str, Any], which: str = "default") -> Any:
    """A JSON value of the right type for a parameter spec: its default, min or max."""
    raw = spec[which]
    if spec["type"] == "bool":
        return bool(raw)
    if spec["type"] == "int":
        return int(raw)
    if spec["type"] == "choice":
        return spec["choices"][int(raw)]
    return float(raw)


def base() -> dict[str, Any]:
    """The smallest valid preset: format, version, metadata, empty params."""
    family = style_family(STYLE)
    return {
        "format": FORMAT,
        "schema_version": current_version(),
        "metadata": {
            "name": "Test kick",
            "style": STYLE,
            "family": family,
            "verified": False,
        },
        "params": {},
    }


def macro(
    name: str = "Punch", targets: int = 1, key: str | None = None
) -> dict[str, Any]:
    """A valid macro with `targets` targets on distinct automatable float parameters."""
    keys = automatable_float_keys()
    if key is not None:
        keys = [key] + [k for k in keys if k != key]
    out = []
    for k in keys[:targets]:
        spec = snapshot()[k]
        lo, hi = float(spec["min"]), float(spec["max"])
        out.append({"param": k, "from": lo, "to": hi, "curve": 0.0})
    return {"name": name, "targets": out}


def with_macros(n_macros: int = 1, n_targets: int = 1) -> dict[str, Any]:
    doc = base()
    keys = automatable_float_keys()
    doc["macros"] = []
    for m in range(n_macros):
        targets = []
        for t in range(n_targets):
            k = keys[(m * n_targets + t) % len(keys)]
            spec = snapshot()[k]
            targets.append(
                {
                    "param": k,
                    "from": float(spec["min"]),
                    "to": float(spec["max"]),
                    "curve": 0.0,
                }
            )
        doc["macros"].append({"name": f"M{m}", "targets": targets})
    return doc


def curve(points: int) -> list[list[float]]:
    """A valid drawn curve: x ascending in [-1, 1], y in [-1, 1], linear tension."""
    return [
        [-1.0 + 2.0 * i / (points - 1), -1.0 + 2.0 * i / (points - 1), 0.0]
        for i in range(points)
    ]


def full() -> dict[str, Any]:
    """A full canonical preset: every parameter at its default, 8 macros of 8 targets, 4 curves of 64
    points, all metadata fields, a unicode name."""
    doc = base()
    doc["metadata"].update(
        name="K\u00e4se kick \u00fc",
        verified=True,
        author="Test author",
        description="Everything on, defaults elsewhere.",
        tags=["hard", "rawstyle", "a_b+c.d-e", "x y"],
    )
    doc["params"] = {
        k: value_for(p) for k, p in snapshot().items() if not k.startswith("macro")
    }
    keys = automatable_float_keys()
    doc["macros"] = []
    for m in range(8):
        targets = []
        for t in range(8):
            k = keys[m * 8 + t]
            spec = snapshot()[k]
            targets.append(
                {
                    "param": k,
                    "from": float(spec["min"]),
                    "to": float(spec["max"]),
                    "curve": 0.0,
                }
            )
        doc["macros"].append({"name": f"Macro {m + 1}", "targets": targets})
    doc["curves"] = {g: curve(64) for g in ("shpA", "shpB", "shpC", "shpD")}
    return doc


def dumps(doc: Any) -> bytes:
    return json.dumps(doc, ensure_ascii=False, indent=1).encode("utf-8")


@functools.cache
def load_validator() -> ModuleType:
    """Imports scripts/validate_presets.py. A missing script is a test failure, not a skip."""
    assert SCRIPT.is_file(), (
        "scripts/validate_presets.py does not exist yet (P1-PRE-001)"
    )
    spec = importlib.util.spec_from_file_location("validate_presets", SCRIPT)
    assert spec is not None and spec.loader is not None
    mod = importlib.util.module_from_spec(spec)
    sys.modules["validate_presets"] = mod
    spec.loader.exec_module(mod)
    assert hasattr(mod, "main"), (
        "validate_presets.main(argv) -> int is part of the contract"
    )
    return mod


def run_validator(args: list[str]) -> tuple[int, str]:
    """validate_presets.main(args) in process; returns (exit code, stdout + stderr)."""
    mod = load_validator()
    out, err = io.StringIO(), io.StringIO()
    code: Any = 0
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        try:
            code = mod.main(args)
        except SystemExit as exc:  # a CLI may exit instead of returning
            code = exc.code
    return (0 if code is None else int(code)), out.getvalue() + err.getvalue()


def validate_bytes(
    tmp: Path, data: bytes | str | dict | list, name: str = "case.json"
) -> tuple[int, str]:
    """Writes `data` (a dict or list is dumped as JSON, a str as UTF-8) next to `tmp` and validates it."""
    path = tmp / name
    if isinstance(data, bytes):
        path.write_bytes(data)
    elif isinstance(data, str):
        path.write_text(data, encoding="utf-8", newline="")
    else:
        path.write_bytes(dumps(data))
    return run_validator([str(path)])


def validate(tmp: Path, doc: Any, name: str = "case.json") -> tuple[int, str]:
    return validate_bytes(tmp, doc, name)


def lines_of(out: str) -> list[str]:
    return [ln for ln in out.splitlines() if ln.strip()]
