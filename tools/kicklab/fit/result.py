"""Writes one fit. Everything here is private: the comparison file holds the reference itself."""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import tempfile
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
    # Settings of the caller, as inside a git hook, must not point git at another repository.
    env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
    inside = subprocess.run(
        ["git", "-C", str(parent), "rev-parse", "--is-inside-work-tree"],
        capture_output=True,
        text=True,
        check=False,
        env={**env, "LC_ALL": "C"},  # the message is read below
    )
    if inside.returncode != 0:
        linked = any((p / ".git").exists() for p in (parent, *parent.parents))
        if "not a git repository" in inside.stderr and not linked:
            return folder
        raise NotPrivateError("git cannot say whether the output folder is ignored")
    if inside.stdout.strip() != "true":
        return folder
    for name in FILES:  # each one: a rule for *.wav alone would hide the mistake
        ignored = subprocess.run(
            ["git", "-C", str(parent), "check-ignore", "-q", str(folder.resolve() / name)],
            check=False,
            env=env,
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
        "schema_version": 3,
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
    """Write preset, render, comparison (reference, gap, render at one loudness) and report.

    Returns the folder: the given one, or with a number behind it when there is a result already. It
    appears complete or not at all.
    """
    ensure_private(folder)
    folder.parent.mkdir(parents=True, exist_ok=True)
    staging = Path(tempfile.mkdtemp(prefix=".writing_", dir=folder.parent))
    try:
        ensure_private(staging)
        _write_files(staging, preset_document(values, schema, name, style), reference, render, report)
        free, number = folder, 1
        while free.exists():
            number += 1
            free = folder.with_name(f"{folder.name}_{number}")
        return staging.rename(free)
    finally:
        shutil.rmtree(staging, ignore_errors=True)


def _write_files(folder: Path, doc: dict, reference: np.ndarray, render: np.ndarray, report: dict) -> None:
    from kicklab.fit.loss import _k_energy

    (folder / "preset.json").write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
    (folder / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    sf.write(folder / "render.wav", render, SR, subtype="FLOAT")
    pair = [
        np.asarray(x, dtype=np.float64) / _k_energy(np.asarray(x, dtype=np.float64))
        for x in (reference, render)
    ]
    both = np.concatenate([pair[0], np.zeros(int(GAP_SECONDS * SR)), pair[1]])
    sf.write(folder / "ab.wav", 0.89 * both / np.max(np.abs(both)), SR, subtype="PCM_24")
