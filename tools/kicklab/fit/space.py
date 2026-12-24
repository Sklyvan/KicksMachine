"""Parameters the search may move, and the check against the parameter schema."""

from __future__ import annotations

import math
from dataclasses import dataclass


@dataclass(frozen=True)
class Param:
    """One free parameter: its search range (inside the schema's), start value and stage group."""

    key: str
    lo: float
    hi: float
    start: float
    group: str  # body, dist or click
    log: bool = False

    def to_unit(self, value: float) -> float:
        """Position of a value in the range, 0 to 1."""
        if self.log:
            return math.log(value / self.lo) / math.log(self.hi / self.lo)
        return (value - self.lo) / (self.hi - self.lo)

    def from_unit(self, u: float) -> float:
        """Value at a position; positions outside 0 to 1 end at the range."""
        u = min(1.0, max(0.0, float(u)))
        value = self.lo * (self.hi / self.lo) ** u if self.log else self.lo + (self.hi - self.lo) * u
        return min(self.hi, max(self.lo, value))


def index_schema(raw: dict) -> dict[str, dict]:
    """Parameter table by key, in the schema's order; defaults as a preset writes them."""
    table = {}
    for spec in raw["params"]:
        default = spec["default"]
        if spec["type"] == "bool":
            default = bool(default)
        elif spec["type"] == "choice":
            default = spec["choices"][int(default)]
        table[spec["key"]] = {**spec, "default": default}
    return table


def check_value(schema: dict[str, dict], key: str, value: object) -> None:
    """Raise ``ValueError`` unless ``value`` is valid for ``key``."""
    if key not in schema:
        raise ValueError(f"unknown parameter {key}")
    spec = schema[key]
    kind = spec["type"]
    if kind == "bool":
        ok = isinstance(value, bool)
    elif kind == "choice":
        ok = value in spec["choices"]
    else:
        ok = isinstance(value, (int, float)) and not isinstance(value, bool)
        ok = ok and spec["min"] <= value <= spec["max"] and (kind != "int" or value == int(value))
    if not ok:
        raise ValueError(f"{key}: {value!r} is not valid")
