#!/usr/bin/env python3
"""Strict validator for committed presets (P1-PRE-001, D-287).

Usage:
    python scripts/validate_presets.py [paths...]

With no path it checks plugin/presets and tests/fixtures/presets. A directory is a flat preset folder:
every *.json in it is a preset, a nested folder is a problem, other files are ignored. The one exception
is a `__pycache__` folder that holds no JSON at any depth: Python writes it next to the fixture generator,
git ignores it and the corpus loader never descends into folders.

One line per problem, "<path>: <json pointer>: <message>"; a message is at most 200 characters and
echoes at most 40 characters of the offending value. Exit 0 when every file is valid, 1 when any file
is invalid, 2 on a usage error or when no file is found.

The rules, in order: the file name stem is ^[a-z][a-z0-9_]{0,63}$; the file is UTF-8 without a BOM and
at most 256 KiB (checked before parsing); JSON with no duplicate key, no NaN or Infinity, no non-finite
number and at most 32 levels of nesting; the structure of tools/config/preset.schema.json (JSON Schema
draft 2020-12); the parameter table of the frozen snapshot tests/golden/param_schema_v<N>.json (key,
type, range compared as float32 like the C++ loader, choice names, `since` at most the preset's version);
macro targets on automatable, non-macro parameters inside their range; the second format name when a
macro target adds; curve x non-decreasing; the
family of the style; and the text rules on every string, after NFKC: no path separator, drive, home,
URL, data URL, control character, audio file extension or a base64-like run of 48 or more characters.

The C++ loader stays tolerant (it warns and clamps). The invariant between the two: what this script
accepts loads with no warning, what the loader rejects this script rejects (tests/scripts/
test_preset_agreement.py).
"""

from __future__ import annotations

import functools
import json
import math
import re
import struct
import sys
import unicodedata
from pathlib import Path
from typing import Any

REPO = Path(__file__).resolve().parents[1]
SCHEMA_FILE = REPO / "tools" / "config" / "preset.schema.json"
GOLDEN = REPO / "tests" / "golden"
DEFAULT_PATHS = (REPO / "plugin" / "presets", REPO / "tests" / "fixtures" / "presets")

MAX_BYTES = 256 * 1024
MAX_DEPTH = 32
MAX_LINES_PER_FILE = 50
MAX_MESSAGE = 200
MAX_ECHO = 40
FLT_MAX = 3.4028234663852886e38

STEM_RE = re.compile(r"[a-z][a-z0-9_]{0,63}")
DRIVE_RE = re.compile(r"(?<![A-Za-z0-9])[A-Za-z]:")
AUDIO_RE = re.compile(
    r"(?<!\w)(wav|aif|aiff|flac|mp3|ogg|m4a|opus|caf|w64)(?!\w)", re.IGNORECASE
)
BASE64_RUN_RE = re.compile(r"[A-Za-z0-9+/=_-]{48,}")
POINTER_TOKEN_RE = re.compile(r"[A-Za-z0-9_.+-]+")
# Fields capped at 64 characters by the schema: a name or author of 64 letters is a name, not a blob
# (at most 48 bytes could ride in it). Every other string, the 280 character description first, gets
# the base64 run rule.
SHORT_FIELDS = (["metadata", "name"], ["metadata", "author"])


class Rejected(Exception):
    """A problem found while reading or parsing a file (reported at the root pointer)."""


# ------------------------------------------------------------------------------------ reference data


@functools.cache
def load_schema() -> dict[str, Any]:
    return json.loads(SCHEMA_FILE.read_text(encoding="utf-8"))


@functools.cache
def schema_validator() -> Any:
    from jsonschema import Draft202012Validator
    from jsonschema.exceptions import SchemaError

    schema = load_schema()
    try:
        Draft202012Validator.check_schema(schema)
    except SchemaError as exc:
        raise ValueError(f"the schema itself is invalid: {exc.message}") from None
    return Draft202012Validator(schema)


@functools.cache
def current_version() -> int:
    return int(load_schema()["properties"]["schema_version"]["maximum"])


@functools.cache
def snapshot() -> dict[str, dict[str, Any]]:
    """Parameter key -> spec of the frozen snapshot of the schema's highest version."""
    path = GOLDEN / f"param_schema_v{current_version()}.json"
    data = json.loads(path.read_text(encoding="utf-8"))
    return {p["key"]: p for p in data["params"]}


@functools.cache
def style_families() -> dict[str, str]:
    return dict(load_schema()["x-style-families"])


# ------------------------------------------------------------------------------------------ helpers


def short(value: Any) -> str:
    """At most MAX_ECHO characters of a value, for a message."""
    if isinstance(value, (dict, list)):
        return f"<{type(value).__name__} of {len(value)}>"
    text = json.dumps(value, ensure_ascii=True) if not isinstance(value, str) else value
    text = "".join(c if c.isprintable() else "?" for c in text)
    if len(text) > MAX_ECHO:
        text = text[: MAX_ECHO - 3] + "..."
    return repr(text) if isinstance(value, str) else text


def pointer(path: list[Any] | tuple[Any, ...]) -> str:
    """JSON pointer of `path`. A key that does not fit a pointer token without spaces is cut off: the
    problem is reported at its parent (the message names the key)."""
    out = []
    for token in path:
        text = str(token)
        if not POINTER_TOKEN_RE.fullmatch(text):
            break
        out.append(text)
    return "".join("/" + t for t in out)


def f32(x: float) -> float:
    """The float32 the C++ loader stores for a JSON number (saturating, as toFloatSaturating)."""
    x = max(-FLT_MAX, min(FLT_MAX, float(x)))
    return struct.unpack("<f", struct.pack("<f", x))[0]


def is_number(v: Any) -> bool:
    return isinstance(v, (int, float)) and not isinstance(v, bool)


# Bidirectional embedding, override and isolate controls (Cf, not Cc): they make displayed text differ
# from stored text, so a committed name could read as something it is not.
BIDI_CONTROLS = frozenset(
    "\u061c\u200e\u200f\u202a\u202b\u202c\u202d\u202e\u2066\u2067\u2068\u2069"
)


def text_problem(raw: str, blob_rule: bool = True) -> str | None:
    """Why a string looks like a path, file name, audio or a blob; None when clean. `blob_rule` off
    skips the base64 run rule (fields capped at 64 characters, see SHORT_FIELDS)."""
    for ch in raw:
        cat = unicodedata.category(ch)
        if cat == "Cs":
            return "holds a lone surrogate"
        if cat == "Cc":
            return "holds a control character"
        if ch in BIDI_CONTROLS:
            return "holds a bidirectional control character"
    s = unicodedata.normalize("NFKC", raw)
    if "/" in s:
        return "holds a path separator '/'"
    if "\\" in s:
        return "holds a path separator '\\'"
    if any(unicodedata.category(ch) == "Cc" for ch in s):
        return "holds a control character"
    if s.lstrip().startswith("~"):
        return "starts like a home path '~'"
    if "://" in s:
        return "holds a URL"
    if "data:" in s.lower():
        return "holds a data URL"
    if DRIVE_RE.search(s):
        return "holds a drive letter"
    if AUDIO_RE.search(s):
        return "names an audio file type"
    if blob_rule and BASE64_RUN_RE.search(s):
        return "holds a base64-like run of 48 or more characters"
    return None


def parse_json(data: bytes) -> Any:
    if len(data) > MAX_BYTES:
        raise Rejected(f"file is larger than {MAX_BYTES} bytes")
    if data.startswith(b"\xef\xbb\xbf"):
        raise Rejected("file starts with a byte order mark")
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise Rejected(f"not valid UTF-8 at byte {exc.start}") from None

    def pairs(items: list[tuple[str, Any]]) -> dict[str, Any]:
        out: dict[str, Any] = {}
        for k, v in items:
            if k in out:
                raise Rejected(f"duplicate key {short(k)}")
            out[k] = v
        return out

    def constant(name: str) -> Any:
        raise Rejected(f"{name} is not JSON")

    def number(text: str) -> float:
        v = float(text)
        if not math.isfinite(v):
            raise Rejected(f"non-finite number {short(text)}")
        return v

    try:
        return json.loads(
            text, object_pairs_hook=pairs, parse_constant=constant, parse_float=number
        )
    except RecursionError:
        raise Rejected("nesting is too deep") from None
    except json.JSONDecodeError as exc:
        raise Rejected(
            f"invalid JSON at line {exc.lineno} column {exc.colno}: {exc.msg}"
        ) from None
    except ValueError as exc:  # int conversion limits and similar
        raise Rejected(f"invalid JSON: {str(exc)[:80]}") from None


def depth_of(doc: Any) -> int:
    deepest = 0
    stack: list[tuple[Any, int]] = [(doc, 1)]
    while stack:
        node, d = stack.pop()
        deepest = max(deepest, d)
        if d > MAX_DEPTH:
            return d
        if isinstance(node, dict):
            stack.extend((v, d + 1) for v in node.values())
        elif isinstance(node, list):
            stack.extend((v, d + 1) for v in node)
    return deepest


def walk_strings(node: Any, path: list[Any]):
    """Every string value (and its path) in the document."""
    stack: list[tuple[Any, list[Any]]] = [(node, path)]
    while stack:
        cur, p = stack.pop()
        if isinstance(cur, str):
            yield cur, p
        elif isinstance(cur, dict):
            stack.extend((v, [*p, k]) for k, v in reversed(list(cur.items())))
        elif isinstance(cur, list):
            stack.extend((v, [*p, i]) for i, v in reversed(list(enumerate(cur))))


# --------------------------------------------------------------------------------------- the checks


def schema_message(err: Any) -> str:
    v, value, inst = err.validator, err.validator_value, err.instance
    if v == "required":
        missing = [k for k in value if isinstance(inst, dict) and k not in inst]
        return f"missing required field {short(missing[0] if missing else value)}"
    if v == "additionalProperties":
        known = set(err.schema.get("properties", {}))
        extra = [k for k in inst if k not in known] if isinstance(inst, dict) else []
        return f"unknown key {short(extra[0]) if extra else ''}".strip()
    if v == "type":
        return f"must be of type {value}, not {short(inst)}"
    if v == "const":
        return f"must be {short(value)}, not {short(inst)}"
    if v == "enum":
        return f"{short(inst)} is not one of the allowed values"
    if v in ("minLength", "maxLength"):
        n = len(inst) if isinstance(inst, str) else "?"
        return f"length {n} is outside the limit ({v} {value})"
    if v in ("minItems", "maxItems"):
        n = len(inst) if isinstance(inst, list) else "?"
        return f"{n} items is outside the limit ({v} {value})"
    if v in ("minimum", "maximum"):
        return f"{short(inst)} is outside the limit ({v} {value})"
    if v == "pattern":
        return f"{short(inst)} does not match {value}"
    if v == "items" and value is False:
        return "holds too many items"
    return f"fails {v}"


def check_params(doc: dict[str, Any], version: int | None, problems: list) -> None:
    params = doc.get("params")
    if not isinstance(params, dict):
        return  # the schema reports it
    snap = snapshot()
    for key, value in params.items():
        spec = snap.get(key)
        where = ["params", key]
        if spec is None:
            problems.append((["params"], f"unknown parameter {short(key)}"))
            continue
        if version is not None and spec["since"] > version:
            problems.append(
                (
                    where,
                    f"added in schema_version {spec['since']}, the preset is {version}",
                )
            )
        kind = spec["type"]
        if kind == "bool":
            if not isinstance(value, bool):
                problems.append((where, f"must be true or false, not {short(value)}"))
            continue
        if kind == "choice":
            if not isinstance(value, str):
                problems.append((where, f"must be a choice name, not {short(value)}"))
            elif value not in spec["choices"]:
                problems.append((where, f"{short(value)} is not a choice of {key}"))
            continue
        if not is_number(value):
            problems.append((where, f"must be a number, not {short(value)}"))
            continue
        if kind == "int" and float(value) != math.floor(float(value)):
            problems.append((where, f"must be a whole number, not {short(value)}"))
            continue
        x, lo, hi = f32(value), f32(spec["min"]), f32(spec["max"])
        if x < lo or x > hi:
            problems.append(
                (where, f"{short(value)} is outside {spec['min']} to {spec['max']}")
            )


def is_macro_param(spec: dict[str, Any]) -> bool:
    return re.fullmatch(r"macro\d+", spec["key"]) is not None


def check_macros(doc: dict[str, Any], problems: list) -> None:
    macros = doc.get("macros")
    if not isinstance(macros, list):
        return
    snap = snapshot()
    for m, macro in enumerate(macros):
        if not isinstance(macro, dict) or not isinstance(macro.get("targets"), list):
            continue
        seen: set[str] = set()
        for t, target in enumerate(macro["targets"]):
            if not isinstance(target, dict):
                continue
            where = ["macros", m, "targets", t]
            key = target.get("param")
            if not isinstance(key, str):
                continue  # the schema reports it
            spec = snap.get(key)
            if spec is None:
                problems.append(([*where, "param"], f"unknown parameter {short(key)}"))
                continue
            if not spec["automatable"] or is_macro_param(spec):
                problems.append(
                    ([*where, "param"], f"{short(key)} is not an automatable target")
                )
                continue
            if key in seen:
                problems.append(([*where, "param"], f"{short(key)} is targeted twice"))
            seen.add(key)
            lo, hi = f32(spec["min"]), f32(spec["max"])
            for end in ("from", "to"):
                v = target.get(end)
                if is_number(v) and not lo <= f32(v) <= hi:
                    problems.append(
                        (
                            [*where, end],
                            f"{short(v)} is outside {spec['min']} to {spec['max']}",
                        )
                    )


def check_format(doc: dict[str, Any], problems: list) -> None:
    """Older builds take an adding target for a setting one; the second name makes them refuse the file."""
    macros = doc.get("macros")
    targets = [
        target
        for macro in (macros if isinstance(macros, list) else [])
        if isinstance(macro, dict) and isinstance(macro.get("targets"), list)
        for target in macro["targets"]
        if isinstance(target, dict)
    ]
    adds = any(target.get("mode") == "add" for target in targets)
    if doc.get("format") == "kicksmachine.preset" and adds:
        problems.append(
            (["format"], "a target that adds needs the format kicksmachine.preset.2")
        )


def check_curves(doc: dict[str, Any], problems: list) -> None:
    curves = doc.get("curves")
    if not isinstance(curves, dict):
        return
    for group, points in curves.items():
        if not isinstance(points, list):
            continue
        last = None
        for i, pt in enumerate(points):
            if not (isinstance(pt, list) and pt and is_number(pt[0])):
                continue
            x = f32(pt[0])
            if last is not None and x < last:
                problems.append(
                    (["curves", group, i, 0], "x must not decrease along the curve")
                )
            last = x


def check_family(doc: dict[str, Any], problems: list) -> None:
    meta = doc.get("metadata")
    if not isinstance(meta, dict):
        return
    style, family = meta.get("style"), meta.get("family")
    table = style_families()
    if (
        isinstance(style, str)
        and style in table
        and "family" in meta
        and family != table[style]
    ):
        problems.append(
            (
                ["metadata", "family"],
                f"{short(family)} is not the family of style {short(style)} ({table[style]})",
            )
        )


def check_document(doc: Any) -> list[tuple[list[Any], str]]:
    problems: list[tuple[list[Any], str]] = []
    if depth_of(doc) > MAX_DEPTH:
        return [([], f"nesting deeper than {MAX_DEPTH} levels")]
    for err in schema_validator().iter_errors(doc):
        problems.append((list(err.absolute_path), schema_message(err)))
    for text, path in walk_strings(doc, []):
        why = text_problem(text, blob_rule=path not in SHORT_FIELDS)
        if why:
            problems.append((path, f"{why}: {short(text)}"))
    if not isinstance(doc, dict):
        return problems
    for key in doc:
        why = text_problem(key)
        if why:
            problems.append(([], f"key {short(key)} {why}"))
    version = doc.get("schema_version")
    version = (
        int(version)
        if is_number(version) and float(version).is_integer() and version >= 1
        else None
    )
    check_params(doc, version, problems)
    check_macros(doc, problems)
    check_format(doc, problems)
    check_curves(doc, problems)
    check_family(doc, problems)
    return problems


def check_file(path: Path) -> list[tuple[str, str]]:
    """(pointer, message) per problem of one file."""
    found: list[tuple[str, str]] = []
    if path.suffix != ".json" or not STEM_RE.fullmatch(path.stem):
        found.append(("", "file name must be [a-z][a-z0-9_]{0,63}.json"))
    try:
        with path.open("rb") as fh:
            data = fh.read(MAX_BYTES + 1)
        doc = parse_json(data)
        for where, message in check_document(doc):
            found.append((pointer(where), message))
    except Rejected as exc:
        found.append(("", str(exc)))
    except OSError as exc:
        found.append(("", f"cannot read the file ({exc.strerror or 'error'})"))
    except RecursionError:
        found.append(("", "nesting is too deep"))
    return found


# --------------------------------------------------------------------------------------------- CLI


def is_bytecode_cache(folder: Path) -> bool:
    """A Python bytecode cache folder with no JSON anywhere in it (never a hiding place for presets)."""
    if folder.name != "__pycache__" or folder.is_symlink():
        return False
    return not any(f.suffix.lower() == ".json" or f.is_dir() for f in folder.rglob("*"))


def collect(
    args: list[str],
) -> tuple[list[Path], list[tuple[str, str, str]], list[str]]:
    """Files to check, folder problems (path, pointer, message) and usage errors."""
    files: list[Path] = []
    folder_problems: list[tuple[str, str, str]] = []
    usage: list[str] = []
    targets = [Path(a) for a in args] if args else list(DEFAULT_PATHS)
    for target in targets:
        if target.is_dir():
            for entry in sorted(target.iterdir()):
                if entry.is_dir() and is_bytecode_cache(entry):
                    continue
                if entry.is_dir():
                    folder_problems.append(
                        (str(entry), "", "nested folder in a flat preset folder")
                    )
                elif entry.suffix == ".json":
                    files.append(entry)
        elif target.is_file():
            files.append(target)
        else:
            usage.append(f"no such file or folder: {target}")
    return files, folder_problems, usage


def main(argv: list[str] | None = None) -> int:
    # A console or pipe in a legacy code page cannot print every echoed character: escape, never crash.
    for stream in (sys.stdout, sys.stderr):
        reconfigure = getattr(stream, "reconfigure", None)
        if reconfigure is not None:
            reconfigure(errors="backslashreplace")
    args = list(sys.argv[1:] if argv is None else argv)
    if any(a in ("-h", "--help") for a in args):
        print(__doc__.split("\n\n")[1].strip())
        return 0
    options = [a for a in args if a.startswith("-")]
    if options:
        print(f"validate_presets: unknown option {options[0]}", file=sys.stderr)
        return 2
    try:
        schema_validator()
        snapshot()
    except (OSError, ValueError, KeyError, TypeError, ImportError) as exc:
        print(
            f"validate_presets: cannot load the schema or snapshot: {exc}",
            file=sys.stderr,
        )
        return 2
    files, folder_problems, usage = collect(args)
    for u in usage:
        print(f"validate_presets: {u}", file=sys.stderr)
    if usage:
        return 2
    if not files and not folder_problems:
        print("validate_presets: no preset file found", file=sys.stderr)
        return 2
    bad = False
    for path, ptr, message in folder_problems:
        print(f"{path}: {ptr}: {message}")
        bad = True
    for path in files:
        found = check_file(path)
        for ptr, message in found[:MAX_LINES_PER_FILE]:
            print(f"{path}: {ptr}: {message[:MAX_MESSAGE]}")
        if len(found) > MAX_LINES_PER_FILE:
            print(f"{path}: : {len(found) - MAX_LINES_PER_FILE} more problems")
        bad = bad or bool(found)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
