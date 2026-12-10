"""Reading ``data/targets/<style>.json``: the one place that knows what a stub is (P2-ANA-029).

A style without measured samples has a *stub* target: ``"no_samples": true``, a reason code and the
BRIEF 4 hypothesis, and no statistics that could be mistaken for data. Derived styles (D-039) also
carry ``no_samples: true`` because nothing was measured for them; their derived statistics are
labelled by ``reason: "derived"`` and ``derived_from``. A file with samples has ``no_samples: false``.

Every consumer that treats a target as measured data (the loss validator of the fitter, P4, and any
tool that compares a render with a style) must go through :func:`load_target`, which validates the
document against the JSON schema (:class:`TargetSchemaError` for a malformed file) and raises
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


class TargetSchemaError(ValueError):
    """The target document does not match the JSON schema of :mod:`kicklab.targets_schema`.

    The message names the style file and the number of errors only: a malformed document can hold
    anything, also a path or a file name, and messages end up in logs. The errors themselves (JSON
    path and reason, one string each) are in :attr:`errors`.
    """

    def __init__(self, name: str, errors: list[str]) -> None:
        super().__init__(f"{name}: the target does not match the schema ({len(errors)} error(s))")
        self.errors = errors


def is_stub(doc: dict[str, Any]) -> bool:
    """True for a target without measured samples (``no_samples`` true; absent means false)."""
    return doc.get("no_samples") is True


def read_target(path: Path | str) -> dict[str, Any]:
    """Parse one target file without judging it (stubs are returned as they are)."""
    return json.loads(Path(path).read_text(encoding="utf-8"))


def counts_nothing(doc: dict[str, Any]) -> bool:
    """True when the document states a sample or file count of zero.

    Files written before the marker (D-182) said ``"samples": 0`` on a style without kicks. The
    schema refuses a zero file count in a data file; this catches the same claim in a file that
    declares no schema version and is therefore not validated.
    """
    return any(key in doc and doc[key] == 0 for key in ("samples", "files"))


def check_measured(doc: dict[str, Any], name: str = "target") -> dict[str, Any]:
    """Return ``doc`` if it holds measured samples, else raise :class:`NoSamplesError`."""
    reason = None
    if is_stub(doc):
        reason = doc.get("reason", "no_samples")
    elif counts_nothing(doc):
        reason = "zero_samples"
    if reason is not None:
        raise NoSamplesError(
            f"{name}: style '{doc.get('style', '?')}' has no measured samples (reason: {reason}); "
            "it cannot be used as a loss target"
        )
    return doc


def check_schema(doc: Any, name: str = "target") -> None:
    """Raise :class:`TargetSchemaError` unless ``doc`` matches the JSON schema of the targets.

    Parameters
    ----------
    doc : Any
        A parsed target document (data file, brief-only stub or derived stub).
    name : str
        Style name used in the message (never a path).
    """
    from kicklab.targets_schema import validate_target  # the schema module imports this one

    errors = validate_target(doc)
    if errors:
        raise TargetSchemaError(name, errors)


def load_target(path: Path | str, *, allow_no_samples: bool = False) -> dict[str, Any]:
    """Load a target for use as measured data.

    A document that declares a ``schema_version`` (every file ``kicklab targets`` writes) is
    validated against the JSON schema first, stubs included. A JSON object without the key is a
    hand-made or pre-schema file: it cannot be validated and is judged by the marker and its sample
    count alone.

    Parameters
    ----------
    path : Path or str
        ``data/targets/<style>.json``.
    allow_no_samples : bool
        Return stubs instead of raising (for tools that only describe targets). A malformed file
        is refused either way.

    Raises
    ------
    TargetSchemaError
        The file declares a schema version and does not match the schema (this includes a version
        other than the current one), or it is not a JSON object.
    NoSamplesError
        The file is a stub (brief-only or derived style), or it counts zero samples or files.
    """
    doc = read_target(path)
    name = Path(path).stem
    if not isinstance(doc, dict) or "schema_version" in doc:
        check_schema(doc, name)
    return doc if allow_no_samples else check_measured(doc, name)


def load_all(directory: Path = TARGETS_DIR) -> dict[str, dict[str, Any]]:
    """Every target document in ``directory`` keyed by style, stubs included."""
    return {p.stem: read_target(p) for p in sorted(directory.glob("*.json"))}
