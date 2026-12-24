"""Writes one fit. Everything here is private: the comparison file holds the reference itself."""

from __future__ import annotations

import json
import os
import subprocess
from pathlib import Path

import numpy as np
import soundfile as sf

from kicklab.audio import SR
from kicklab.config import REPO_ROOT, ensure_writable
from kicklab.fit.space import check_value

DEFAULT_ROOT = REPO_ROOT / "renders" / "fit"
FILES = ("preset.json", "render.wav", "ab.wav", "report.json")
GAP_SECONDS = 0.6


class NotPrivateError(RuntimeError):
    """The output folder is inside a git work tree and git does not ignore it."""


def ensure_private(folder: Path) -> Path:
    """Return ``folder``, or raise if git would offer its files for a commit. Names no path."""
    ensure_writable(folder)
    parent = folder.resolve()
    while not parent.is_dir():
        parent = parent.parent
    inside = subprocess.run(
        ["git", "-C", str(parent), "rev-parse", "--is-inside-work-tree"],
        capture_output=True,
        text=True,
        check=False,
        env={**os.environ, "LC_ALL": "C"},  # the message is read below
    )
    if inside.returncode != 0:
        if "not a git repository" in inside.stderr:
            return folder
        raise NotPrivateError("git cannot say whether the output folder is ignored")
    if inside.stdout.strip() != "true":
        return folder
    # Ask about a preset, not about audio: *.wav is ignored everywhere and would hide the mistake.
    ignored = subprocess.run(
        ["git", "-C", str(parent), "check-ignore", "-q", str(folder.resolve() / "preset.json")], check=False
    )
    if ignored.returncode != 0:
        raise NotPrivateError("the output folder is not ignored by git: choose one under renders/")
    return folder


def preset_document(values: dict, schema: dict[str, dict], name: str, style: str) -> dict:
    """A complete, valid preset in canonical order, marked as unverified."""
    from kicklab.fit.styles import family_of

    params = {}
    for key, spec in schema.items():
        value = values.get(key, spec["default"])
        if spec["type"] == "float":
            value = min(spec["max"], max(spec["min"], round(float(value), 5)))
        check_value(schema, key, value)
        params[key] = value
    return {
        "format": "kicksmachine.preset",
        "schema_version": 2,
        "metadata": {
            "name": name,
            "style": style,
            "family": family_of(style),
            "verified": False,
            "author": "KicksMachine",
            "description": "Fitted to one reference kick by kicklab.",
        },
        "macros": [],  # without the key the loader adds the style's template, which moves parameters
        "params": params,
    }


def write(
    folder: Path,
    *,
    values: dict,
    schema: dict[str, dict],
    reference: np.ndarray,
    render: np.ndarray,
    report: dict,
    style: str,
    name: str,
) -> Path:
    """Write preset, render, comparison (reference, gap, render at one loudness) and report."""
    from kicklab.fit.loss import _k_energy

    ensure_private(folder)
    folder.mkdir(parents=True, exist_ok=True)
    doc = preset_document(values, schema, name, style)
    (folder / "preset.json").write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
    (folder / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    sf.write(folder / "render.wav", render, SR, subtype="FLOAT")
    pair = [
        np.asarray(x, dtype=np.float64) / _k_energy(np.asarray(x, dtype=np.float64))
        for x in (reference, render)
    ]
    both = np.concatenate([pair[0], np.zeros(int(GAP_SECONDS * SR)), pair[1]])
    sf.write(folder / "ab.wav", 0.89 * both / np.max(np.abs(both)), SR, subtype="PCM_24")
    return folder
