"""P5-PAR-005 rows 1 and 3: the content of the frozen files that old sessions are tested with.

    python scripts/make_frozen_files.py --schema tests/golden/param_schema_v2.json --out DIR

Writes, and refuses to overwrite:

  DIR/state/state_v2_schema2_full.json           a saved state of format version 2, schema 2: every
                                                 parameter off its default, 8 macros, 2 drawn curves
  DIR/state/state_v2_schema2_full.expected.json  parameter key to the plain value it must give
  DIR/host_params_v2.json                        what a host saw of the plugin at schema 2

Everything comes from the frozen schema and a seed, nothing from the C++ saver or the probe, so a fault
there cannot freeze itself. Values are whole numbers of display steps, in decimal. The evaluator runs it
once with ``--out`` on the golden folder (D-009, D-286); the files never change after that. A later
schema gets files of its own, not a new run of this one. Standard library only.
"""

from __future__ import annotations

import argparse
import json
import random
import sys
from decimal import ROUND_CEILING, ROUND_FLOOR, Decimal
from pathlib import Path

SEED = 20261224
SCHEMA_VERSION = 2
STATE = "state/state_v2_schema2_full.json"
EXPECTED = "state/state_v2_schema2_full.expected.json"
HOST = "host_params_v2.json"
VERSION_HINT = 1  # of every parameter up to schema 2 (D-422)
MACROS = 8
CURVES = {"shpA": 2, "shpC": 64}  # shaper group to number of points: the limits


class Draw:
    """Draws from random.random() alone: the method whose sequence Python promises to keep."""

    def __init__(self, seed: int) -> None:
        self._random = random.Random(seed)

    def below(self, n: int) -> int:
        return int(self._random.random() * n)

    def unit(self) -> float:
        """-1 to 1 in thousandths."""
        return (self.below(2001) - 1000) / 1000

    def on_grid(self, spec: dict, avoid: Decimal | None = None) -> Decimal:
        """A value on the display grid of a parameter, never `avoid`."""
        step = Decimal(str(spec["step"]))
        low = int((Decimal(str(spec["min"])) / step).to_integral_value(ROUND_CEILING))
        high = int((Decimal(str(spec["max"])) / step).to_integral_value(ROUND_FLOOR))
        count = high - low + 1
        n = self.below(count)
        if (low + n) * step == avoid:
            n = (n + 1) % count
        return (low + n) * step


def number(value: Decimal) -> int | float:
    return int(value) if value == value.to_integral_value() else float(value)


def written(spec: dict, value: Decimal) -> object:
    """As a preset holds it: names for choices, true and false for switches."""
    if spec["type"] == "bool":
        return value == 1
    if spec["type"] == "choice":
        return spec["choices"][int(value)]
    return number(value)


def make_macros(draw: Draw, params: list[dict]) -> list[dict]:
    """Macro 1 has one target, macro 8 has eight. "from" may be above "to"."""
    targets = [
        p for p in params if p["automatable"] and not p["key"].startswith("macro")
    ]
    return [
        {
            "name": f"Frozen {count}",
            "targets": [
                {
                    "param": spec["key"],
                    "from": number(draw.on_grid(spec)),
                    "to": number(draw.on_grid(spec)),
                    "curve": draw.unit(),
                }
                for spec in (targets[draw.below(len(targets))] for _ in range(count))
            ],
        }
        for count in range(1, MACROS + 1)
    ]


def make_curve(draw: Draw, points: int) -> list[list[float]]:
    inner = sorted(draw.unit() for _ in range(points - 2))
    return [[x, draw.unit(), draw.unit()] for x in (-1, *inner, 1)]


def make_state(params: list[dict]) -> tuple[dict, dict]:
    draw = Draw(SEED)
    values = {p["key"]: draw.on_grid(p, Decimal(str(p["default"]))) for p in params}
    macros = make_macros(draw, params)
    curves = {group: make_curve(draw, points) for group, points in CURVES.items()}
    state = {
        "format": "kicksmachine.state",
        "state_version": 2,
        "preset_id": "zaag_01",
        "preset": {
            "format": "kicksmachine.preset",
            "schema_version": SCHEMA_VERSION,
            "metadata": {
                "name": "Frozen at schema 2",
                "style": "zaag",
                "family": "rawstyle",
                "verified": False,
                "author": "KicksMachine",
                "description": "Every parameter off its default. Not a sound anyone made.",
                "tags": ["frozen", "schema2"],
            },
            "macros": macros,
            "params": {p["key"]: written(p, values[p["key"]]) for p in params},
            "curves": curves,
        },
        # The preset's own values of two knobs that were moved after it was loaded.
        "moved": {key: int(values[key] == 0) for key in ("macro1", "macro3")},
    }
    return state, {key: number(value) for key, value in values.items()}


def make_host(params: list[dict]) -> dict:
    return {
        "format": "kicksmachine.host-params",
        "schema_version": SCHEMA_VERSION,
        "parameters": [
            {
                "id": p["key"],
                "versionHint": VERSION_HINT,
                "type": p["type"],
                "min": p["min"],
                "max": p["max"],
                "steps": 0 if p["type"] == "float" else p["max"] - p["min"] + 1,
            }
            for p in params
            if p["automatable"]
        ],
    }


def make(schema: dict) -> dict[str, bytes]:
    """Relative path to content: ASCII, LF, a newline at the end."""
    if schema.get("schema_version") != SCHEMA_VERSION:
        raise ValueError(f"the schema is not version {SCHEMA_VERSION}")
    state, expected = make_state(schema["params"])
    files = {STATE: state, EXPECTED: expected, HOST: make_host(schema["params"])}
    return {
        name: (json.dumps(value, indent=2) + "\n").encode("ascii")
        for name, value in files.items()
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--schema", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args(argv)
    files = make(json.loads(args.schema.read_text(encoding="utf-8")))
    present = [name for name in files if (args.out / name).exists()]
    if present:
        print("already there, nothing written: " + ", ".join(present))
        return 1
    for name, content in files.items():
        (args.out / name).parent.mkdir(parents=True, exist_ok=True)
        (args.out / name).write_bytes(content)
        print(f"wrote {name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
