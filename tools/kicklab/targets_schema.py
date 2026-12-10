"""JSON Schema of ``data/targets/<style>.json`` and a small validator (P2-ANA-028, P2-ANA-029).

Three shapes, told apart by ``no_samples`` and ``reason``:

* a data file (``no_samples`` false): measured statistics of full kicks, anonymised ids only;
* a brief-only stub (``no_samples`` true, ``reason`` ``brief_only``): the marker, the reason, the
  hypothesis id and text, and nothing that looks like data;
* a derived stub (``no_samples`` true, ``reason`` ``derived``): the same plus ``derived_from`` and the
  derived (not measured) statistics, which a loss validator must reject (D-182).

Every object is closed (``additionalProperties`` false) except the maps keyed by feature name. The
validator implements the subset of JSON Schema used here, so reading a target
(:func:`kicklab.targets_io.load_target`) needs no extra dependency. ``jsonschema`` is pinned in
``tools/requirements.txt`` for the tests only: they cross-check this validator with it, on valid and
on malformed documents, when it is installed.
"""

from __future__ import annotations

import re
from typing import Any

from kicklab.targets_io import REASON_BRIEF_ONLY, REASON_DERIVED

ID_PATTERN = r"^(ref_[0-9a-f]{6,}|mix_[a-z0-9_]+_[0-9]+_d[0-9]+_g[0-9]+)$"
FAMILIES = ["hardstyle", "rawstyle", "hardcore", "uptempo", "adjacent"]
NUMBER_OR_NULL = {"type": ["number", "null"]}

_STAT = {
    "type": "object",
    "required": ["median", "iqr", "p05_p95", "n", "weighted_n"],
    "additionalProperties": False,
    "properties": {
        "median": NUMBER_OR_NULL,
        "iqr": {"type": "array", "items": NUMBER_OR_NULL, "minItems": 2, "maxItems": 2},
        "p05_p95": {"type": "array", "items": NUMBER_OR_NULL, "minItems": 2, "maxItems": 2},
        "n": {"type": "integer", "minimum": 0},
        "weighted_n": {"type": "number", "minimum": 0},
    },
}
_STAT_MAP = {"type": "object", "additionalProperties": {"$ref": "#/$defs/stat"}}
_NUM_ARRAY = {"type": "array", "items": NUMBER_OR_NULL}
_CURVE = {
    "type": "object",
    "required": ["t_ms", "median", "q25", "q75", "n"],
    "additionalProperties": False,
    "properties": {
        "t_ms": _NUM_ARRAY,
        "median": _NUM_ARRAY,
        "q25": _NUM_ARRAY,
        "q75": _NUM_ARRAY,
        "n": {"type": "array", "items": {"type": "integer", "minimum": 0}},
    },
}
_IDS = {"type": "array", "items": {"type": "string", "pattern": ID_PATTERN}}
_MIX = {
    "type": "object",
    "required": ["estimates", "excluded_features", "down_weighted_features", "notes"],
    "additionalProperties": False,
    "properties": {
        "tracks": {"type": ["integer", "null"]},
        "drops": {"type": ["integer", "null"]},
        "estimates": {"type": "integer", "minimum": 1},
        "hits_averaged": {"type": ["integer", "null"]},
        "average_residual_db": {"anyOf": [{"$ref": "#/$defs/stat"}, {"type": "null"}]},
        "bpm": {"anyOf": [{"$ref": "#/$defs/stat"}, {"type": "null"}]},
        "weight_per_estimate": NUMBER_OR_NULL,
        "excluded_features": {"type": "array", "items": {"type": "string"}},
        "down_weighted_features": {"type": "array", "items": {"type": "string"}},
        "notes": {"type": "string"},
    },
}
_LAYER = {
    "type": "object",
    "required": ["samples", "files", "features", "medoids"],
    "additionalProperties": False,
    "properties": {
        "samples": {"type": "number", "minimum": 0},
        "files": {"type": "integer", "minimum": 1},
        "features": _STAT_MAP,
        "medoids": _IDS,
    },
}
_TIME_STRUCTURE = {
    "type": "object",
    "required": ["samples", "files", "features"],
    "additionalProperties": False,
    "properties": {
        "samples": {"type": "number", "minimum": 0},
        "files": {"type": "integer", "minimum": 1},
        "features": _STAT_MAP,
    },
}

# Statistics shared by data files and derived stubs.
_STATISTICS = {
    "features": _STAT_MAP,
    "gate_type_share": {"type": "object", "additionalProperties": {"type": "number", "minimum": 0}},
    "pitch_drop_tracked_share": NUMBER_OR_NULL,
    "pitch_drop_when_tracked": _STAT_MAP,
    "pitch_curve_semitones_above_end": {"$ref": "#/$defs/curve"},
    "rms_envelope_db_below_peak": {"$ref": "#/$defs/curve"},
    "harmonic_profile_db": _NUM_ARRAY,
}
_PARTS = {
    "layers": {"type": "object", "additionalProperties": {"$ref": "#/$defs/layer"}},
    "time_structure": {"$ref": "#/$defs/time_structure"},
}
_COMMON = {
    "schema_version": {"const": 2},
    "style": {"type": "string", "pattern": r"^[a-z][a-z0-9_]*$"},
    "family": {"enum": FAMILIES},
    "hypothesis": {"type": "string", "minLength": 1},
    "notes": {"type": "string"},
}
_REQUIRED_STUB = ["schema_version", "style", "family", "no_samples", "reason", "hypothesis_id", "hypothesis"]

DATA_FILE = {
    "type": "object",
    "required": [
        "schema_version",
        "style",
        "family",
        "no_samples",
        "hypothesis",
        "samples",
        "files",
        "verified_by_data",
        "source",
    ],
    "additionalProperties": False,
    "properties": {
        **_COMMON,
        **_STATISTICS,
        **_PARTS,
        "no_samples": {"const": False},
        "samples": {"type": "number", "minimum": 0},
        "files": {"type": "integer", "minimum": 1},
        "verified_by_data": {"enum": [True, False, "partial"]},
        "source": {"enum": ["library", "mix_extracted", "library+mix_extracted"]},
        "mix": {"$ref": "#/$defs/mix"},
        "bpm": {"$ref": "#/$defs/stat"},
        "bpm_note": {"type": "string"},
        "data_from": {"type": "string", "pattern": r"^[a-z][a-z0-9_]*$"},
        "medoids": _IDS | {"maxItems": 5},
        "outliers": _IDS | {"maxItems": 20},
    },
}
BRIEF_STUB = {
    "type": "object",
    "required": _REQUIRED_STUB,
    "additionalProperties": False,
    "properties": {
        **_COMMON,
        **_PARTS,
        "no_samples": {"const": True},
        "reason": {"const": REASON_BRIEF_ONLY},
        "hypothesis_id": {"type": "string", "pattern": r"^[a-z][a-z0-9_]*$"},
        "source": {"const": "brief"},
    },
}
DERIVED_STUB = {
    "type": "object",
    "required": [*_REQUIRED_STUB, "derived_from", "source"],
    "additionalProperties": False,
    "properties": {
        **_COMMON,
        **_STATISTICS,
        "no_samples": {"const": True},
        "reason": {"const": REASON_DERIVED},
        "hypothesis_id": {"type": "string", "pattern": r"^[a-z][a-z0-9_]*$"},
        "source": {"const": "derived"},
        "verified_by_data": {"const": False},
        "derived_from": {
            "anyOf": [
                {"type": "string"},
                {"type": "array", "items": {"type": "string"}, "minItems": 2, "maxItems": 2},
            ]
        },
        "tempo_scale": NUMBER_OR_NULL,
        "base_bpm": NUMBER_OR_NULL,
        "bpm_range": {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2},
    },
}
TARGET_SCHEMA: dict[str, Any] = {
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "title": "KicksMachine style target",
    "$defs": {
        "stat": _STAT,
        "curve": _CURVE,
        "layer": _LAYER,
        "time_structure": _TIME_STRUCTURE,
        "mix": _MIX,
        "data_file": DATA_FILE,
        "brief_stub": BRIEF_STUB,
        "derived_stub": DERIVED_STUB,
    },
    "oneOf": [
        {"$ref": "#/$defs/data_file"},
        {"$ref": "#/$defs/brief_stub"},
        {"$ref": "#/$defs/derived_stub"},
    ],
}


# --------------------------------------------------------------------------- validator


def _resolve(ref: str, root: dict[str, Any]) -> dict[str, Any]:
    node: Any = root
    for part in ref.removeprefix("#/").split("/"):
        node = node[part]
    return node


def _is_type(value: Any, name: str) -> bool:
    if name == "null":
        return value is None
    if name == "boolean":
        return isinstance(value, bool)
    if name == "integer":
        return isinstance(value, int) and not isinstance(value, bool)
    if name == "number":
        return isinstance(value, (int, float)) and not isinstance(value, bool)
    if name == "string":
        return isinstance(value, str)
    if name == "array":
        return isinstance(value, list)
    if name == "object":
        return isinstance(value, dict)
    raise ValueError(f"unsupported type {name}")


def validate(
    instance: Any, schema: dict[str, Any], root: dict[str, Any] | None = None, path: str = "$"
) -> list[str]:
    """Errors of ``instance`` against ``schema`` (empty list when valid).

    Supports ``$ref`` (local), ``type``, ``const``, ``enum``, ``pattern``, ``minLength``, ``minimum``,
    ``required``, ``properties``, ``additionalProperties`` (false or a schema), ``items``, ``minItems``,
    ``maxItems``, ``anyOf`` and ``oneOf``.
    """
    root = root if root is not None else TARGET_SCHEMA
    if "$ref" in schema:
        return validate(instance, _resolve(schema["$ref"], root), root, path)
    errors: list[str] = []
    for key in ("anyOf", "oneOf"):
        if key in schema:
            hits = sum(not validate(instance, sub, root, path) for sub in schema[key])
            if hits == 0 or (key == "oneOf" and hits != 1):
                errors.append(f"{path}: matches {hits} of the {key} alternatives")
    if "const" in schema and (instance != schema["const"] or type(instance) is not type(schema["const"])):
        errors.append(f"{path}: must be {schema['const']!r}")
    if "enum" in schema and not any(instance == v and type(instance) is type(v) for v in schema["enum"]):
        errors.append(f"{path}: {instance!r} not in {schema['enum']!r}")
    if "type" in schema:
        types = schema["type"] if isinstance(schema["type"], list) else [schema["type"]]
        if not any(_is_type(instance, t) for t in types):
            return [*errors, f"{path}: expected {'/'.join(types)}, got {type(instance).__name__}"]
    if isinstance(instance, str):
        if "pattern" in schema and not re.search(schema["pattern"], instance):
            errors.append(f"{path}: {instance!r} does not match {schema['pattern']}")
        if len(instance) < schema.get("minLength", 0):
            errors.append(f"{path}: shorter than {schema['minLength']}")
    if _is_type(instance, "number") and "minimum" in schema and instance < schema["minimum"]:
        errors.append(f"{path}: below {schema['minimum']}")
    if isinstance(instance, dict):
        props = schema.get("properties", {})
        errors += [f"{path}: missing '{k}'" for k in schema.get("required", []) if k not in instance]
        extra = schema.get("additionalProperties", True)
        for key, value in instance.items():
            sub = props.get(key)
            if sub is None:
                if extra is False:
                    errors.append(f"{path}: unexpected key '{key}'")
                    continue
                sub = extra if isinstance(extra, dict) else None
            if sub is not None:
                errors += validate(value, sub, root, f"{path}.{key}")
    if isinstance(instance, list):
        if len(instance) < schema.get("minItems", 0):
            errors.append(f"{path}: fewer than {schema['minItems']} items")
        if len(instance) > schema.get("maxItems", len(instance)):
            errors.append(f"{path}: more than {schema['maxItems']} items")
        if "items" in schema:
            for i, value in enumerate(instance):
                errors += validate(value, schema["items"], root, f"{path}[{i}]")
    return errors


def validate_target(doc: Any) -> list[str]:
    """Errors of one target document, judged by the shape its ``no_samples`` and ``reason`` select."""
    if not isinstance(doc, dict):
        return ["$: a target must be an object"]
    if doc.get("no_samples") is True:
        branch = "derived_stub" if doc.get("reason") == REASON_DERIVED else "brief_stub"
    else:
        branch = "data_file"
    return validate(doc, {"$ref": f"#/$defs/{branch}"})
