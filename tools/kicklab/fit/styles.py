"""Style names of presets and their family, from the preset schema."""

from __future__ import annotations

import json

from kicklab.config import CONFIG_DIR


def family_of(style: str) -> str:
    """Family of a preset style; ``ValueError`` for an unknown one."""
    table = json.loads((CONFIG_DIR / "preset.schema.json").read_text(encoding="utf-8"))["x-style-families"]
    if style not in table:
        raise ValueError(f"unknown style; one of {', '.join(sorted(table))}")
    return table[style]
