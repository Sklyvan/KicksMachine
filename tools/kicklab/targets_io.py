"""Reading ``data/targets/<style>.json``: the one place that knows what a stub is (P2-ANA-029).

A style without measured samples has a *stub* target: ``"no_samples": true``, a reason code and the
BRIEF 4 hypothesis, and no statistics that could be mistaken for data. Derived styles (D-039) also
carry ``no_samples: true`` because nothing was measured for them; their derived statistics are
labelled by ``reason: "derived"`` and ``derived_from``. A file with samples has ``no_samples: false``.

Every consumer that treats a target as measured data (the loss validator of the fitter, P4, and any
tool that compares a render with a style) must go through :func:`load_target`, which raises
:class:`NoSamplesError` for stubs. Tools that only describe targets (the report) use
:func:`read_target`.
"""

from __future__ import annotations

import json
from pathlib import Path
from typing import Any

from kicklab.config import TARGETS_DIR

REASON_BRIEF_ONLY = "brief_only"
REASON_DERIVED = "derived"
STUB_REASONS = frozenset({REASON_BRIEF_ONLY, REASON_DERIVED})
# Keys of a brief-only stub (documentation keys ``notes`` and ``source`` may follow).
STUB_REQUIRED_KEYS = frozenset(
    {"schema_version", "style", "family", "no_samples", "reason", "hypothesis_id", "hypothesis"}
)


class NoSamplesError(ValueError):
    """The target has no measured samples: it must not be used as a loss target."""


def is_stub(doc: dict[str, Any]) -> bool:
    """True for a target without measured samples (``no_samples`` true; absent means false)."""
    return doc.get("no_samples") is True


def read_target(path: Path | str) -> dict[str, Any]:
    """Parse one target file without judging it (stubs are returned as they are)."""
    return json.loads(Path(path).read_text(encoding="utf-8"))


def check_measured(doc: dict[str, Any], name: str = "target") -> dict[str, Any]:
    """Return ``doc`` if it holds measured samples, else raise :class:`NoSamplesError`."""
    if is_stub(doc):
        reason = doc.get("reason", "no_samples")
        raise NoSamplesError(
            f"{name}: style '{doc.get('style', '?')}' has no measured samples (reason: {reason}); "
            "it cannot be used as a loss target"
        )
    return doc


def load_target(path: Path | str, *, allow_no_samples: bool = False) -> dict[str, Any]:
    """Load a target for use as measured data.

    Parameters
    ----------
    path : Path or str
        ``data/targets/<style>.json``.
    allow_no_samples : bool
        Return stubs instead of raising (for tools that only describe targets).

    Raises
    ------
    NoSamplesError
        The file is a stub (brief-only or derived style).
    """
    doc = read_target(path)
    return doc if allow_no_samples else check_measured(doc, Path(path).stem)


def load_all(directory: Path = TARGETS_DIR) -> dict[str, dict[str, Any]]:
    """Every target document in ``directory`` keyed by style, stubs included."""
    return {p.stem: read_target(p) for p in sorted(directory.glob("*.json"))}
