#!/usr/bin/env python3
"""Validate feature_list.json (P0-HAR-006).

Checks: schema_version 1, a non-empty ``features`` list of 200 to 280 entries, unique ids,
required keys with the right types, ``passes`` is a boolean, every ``depends_on`` id exists,
there are no dependency cycles and the file contains no em dash (U+2014).

Usage
-----
    python scripts/check_feature_list.py [PATH]      # default: feature_list.json in the repo root

Exit code 0 when valid; 1 with one line per violation otherwise.
"""

from __future__ import annotations

import json
import sys
from pathlib import Path

SCHEMA_VERSION = 1
MIN_FEATURES = 200
MAX_FEATURES = 280
EM_DASH = "\u2014"
REQUIRED = {
    "id": str,
    "phase": str,
    "area": str,
    "priority": int,
    "depends_on": list,
    "description": str,
    "acceptance_tests": list,
    "passes": bool,
}
DEFAULT_PATH = Path(__file__).resolve().parent.parent / "feature_list.json"


def _cycle(graph: dict[str, list[str]]) -> list[str] | None:
    """Return one dependency cycle as a list of ids, or None."""
    done: set[str] = set()
    for start, deps in graph.items():
        if start in done:
            continue
        stack = [(start, iter(deps))]
        on_path = [start]
        while stack:
            _, it = stack[-1]
            nxt = next(it, None)
            if nxt is None:
                stack.pop()
                done.add(on_path.pop())
            elif nxt in on_path:
                return on_path[on_path.index(nxt) :] + [nxt]
            elif nxt in graph and nxt not in done:
                stack.append((nxt, iter(graph[nxt])))
                on_path.append(nxt)
    return None


def validate(text: str) -> list[str]:
    """Return one message per violation (empty when the file is valid)."""
    errors: list[str] = []
    if EM_DASH in text:
        errors.append("file contains the em dash character (U+2014)")
    try:
        data = json.loads(text)
    except ValueError as exc:
        return errors + [f"not valid JSON: {exc}"]
    if not isinstance(data, dict):
        return errors + ["top level must be a JSON object"]
    version = data.get("schema_version")
    if isinstance(version, bool) or version != SCHEMA_VERSION:
        errors.append(
            f"schema_version must be {SCHEMA_VERSION}, got {data.get('schema_version')!r}"
        )
    features = data.get("features")
    if not isinstance(features, list):
        return errors + ["'features' must be a list"]
    if not MIN_FEATURES <= len(features) <= MAX_FEATURES:
        errors.append(
            f"feature count {len(features)} outside {MIN_FEATURES} to {MAX_FEATURES}"
        )

    ids: list[str] = []
    for index, feat in enumerate(features):
        if not isinstance(feat, dict):
            errors.append(f"features[{index}] is not an object")
            continue
        fid = feat.get("id")
        label = fid if isinstance(fid, str) and fid else f"features[{index}]"
        for key, typ in REQUIRED.items():
            if key not in feat:
                errors.append(f"{label}: missing key '{key}'")
            elif not isinstance(feat[key], typ) or (
                typ is int and isinstance(feat[key], bool)
            ):
                errors.append(f"{label}: '{key}' must be {typ.__name__}")
        if isinstance(feat.get("acceptance_tests"), list) and (
            not feat["acceptance_tests"]
            or not all(isinstance(t, str) and t for t in feat["acceptance_tests"])
        ):
            errors.append(f"{label}: 'acceptance_tests' must be non-empty strings")
        if isinstance(fid, str) and fid:
            ids.append(fid)

    seen: set[str] = set()
    for fid in ids:
        if fid in seen:
            errors.append(f"duplicate id {fid}")
        seen.add(fid)

    graph: dict[str, list[str]] = {}
    for feat in features:
        if not (isinstance(feat, dict) and isinstance(feat.get("id"), str)):
            continue
        deps = feat.get("depends_on")
        if not isinstance(deps, list):
            continue
        valid = []
        for dep in deps:
            if not isinstance(dep, str) or dep not in seen:
                errors.append(f"{feat['id']}: depends_on unknown id {dep!r}")
            elif dep == feat["id"]:
                errors.append(f"{feat['id']}: depends on itself")
            else:
                valid.append(dep)
        graph[feat["id"]] = valid
    cycle = _cycle(graph)
    if cycle:
        errors.append("dependency cycle: " + " -> ".join(cycle))
    return errors


def main(argv: list[str] | None = None) -> int:
    args = sys.argv[1:] if argv is None else argv
    path = Path(args[0]) if args else DEFAULT_PATH
    try:
        text = path.read_text(encoding="utf-8")
    except OSError as exc:
        sys.stderr.write(f"check_feature_list: cannot read {path}: {exc}\n")
        return 1
    errors = validate(text)
    for err in errors:
        sys.stderr.write(f"feature_list: {err}\n")
    if errors:
        sys.stderr.write(f"feature_list.json INVALID: {len(errors)} violation(s)\n")
        return 1
    sys.stdout.write("feature_list.json valid\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
