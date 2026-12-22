#!/usr/bin/env python3
"""Check the output of ``km_plugin_probe`` against the parameter schema (P5-PAR-001 rows 1 and 8,
P5-PLG-001 row 9, D-422, D-424).

Probe output (JSON on stdout):

``km_plugin_probe --params``::

    {"mode": "params", "parameterCount": 208,
     "parameters": [{"id": "master.gain", "versionHint": 1}, ...],
     "sampleRate": 48000, "blockSize": 128, "blocksProcessed": 100, "latencySamples": 75,
     "busLayouts": {"mono": true, "stereo": true}}

``km_plugin_probe --state-roundtrip``::

    {"mode": "state-roundtrip", "parameterCount": 208, "parametersSet": 208,
     "maxNormalisedError": 0.0,
     "badInputs": [{"name": "empty", "maxNormalisedErrorFromDefault": 0.0},
                   {"name": "truncated", ...}, {"name": "random", ...},
                   {"name": "large", "bytes": 10485760, ...}],
     "unknownKey": {"maxNormalisedError": 0.0}}

Usage
-----
    python scripts/check_plugin_probe.py --schema schema.json
        [--params params.json] [--state state.json] [--pluginval-log log.txt]

``schema.json`` is ``render_cli --param-schema``. Exit code 0 when everything holds; 1 with one line
per violation otherwise (an unreadable or incomplete file is a violation).
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

MAX_AUTOMATABLE = 256
TOLERANCE = 1e-6
BAD_INPUTS = ("empty", "truncated", "random", "large")
LARGE_BYTES = 10 * 1024 * 1024
LIMITER_LATENCY_48K = 75  # D-421
MIN_BLOCKS = 100
PLUGINVAL_COUNT = re.compile(
    r"(?:num|number of)\s+parameters\s*[:=]\s*(\d+)", re.IGNORECASE
)


def number(value: object) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def within(value: object) -> bool:
    return number(value) and 0.0 <= value <= TOLERANCE  # NaN fails both


def automatable_keys(schema: dict) -> list[str]:
    return [p["key"] for p in schema["params"] if p["automatable"]]


def check_params(report: dict, keys: list[str]) -> list[str]:
    out: list[str] = []
    if report.get("mode") != "params":
        return ['params: "mode" is not "params"']
    count = report.get("parameterCount")
    listed = report.get("parameters")
    if count != len(keys):
        out.append(f"params: the plugin has {count} parameters, the schema {len(keys)}")
    if not number(count) or count > MAX_AUTOMATABLE:
        out.append(f"params: parameter count {count} is over {MAX_AUTOMATABLE}")
    if not isinstance(listed, list):
        return [*out, 'params: "parameters" is missing']
    if [p.get("id") for p in listed] != keys:
        out.append("params: host IDs are not the automatable keys in schema order")
    if any(p.get("versionHint") != 1 for p in listed):
        out.append("params: every parameter needs version hint 1")
    blocks = report.get("blocksProcessed")
    if not number(blocks) or blocks < MIN_BLOCKS:
        out.append(f"params: fewer than {MIN_BLOCKS} blocks were processed")
    latency = report.get("latencySamples")
    if report.get("sampleRate") != 48000:
        out.append("params: the probe must run at 48000 Hz")
    if latency != LIMITER_LATENCY_48K:
        out.append(
            f"params: latency {latency} at 48 kHz, expected {LIMITER_LATENCY_48K}"
        )
    layouts = report.get("busLayouts") or {}
    if layouts.get("mono") is not True or layouts.get("stereo") is not True:
        out.append("params: mono and stereo output layouts must be supported")
    return out


def check_state(report: dict, keys: list[str]) -> list[str]:
    out: list[str] = []
    if report.get("mode") != "state-roundtrip":
        return ['state: "mode" is not "state-roundtrip"']
    for field in ("parameterCount", "parametersSet"):
        if report.get(field) != len(keys):
            out.append(f"state: {field} is {report.get(field)}, expected {len(keys)}")
    if not within(report.get("maxNormalisedError")):
        out.append(f"state: round trip error {report.get('maxNormalisedError')}")
    bad = {e.get("name"): e for e in report.get("badInputs") or []}
    for name in BAD_INPUTS:
        entry = bad.get(name)
        if entry is None:
            out.append(f"state: bad input '{name}' was not tried")
        elif not within(entry.get("maxNormalisedErrorFromDefault")):
            out.append(f"state: bad input '{name}' did not leave the defaults")
    large = bad.get("large")
    if large is not None and not (
        number(large.get("bytes")) and large["bytes"] >= LARGE_BYTES
    ):
        out.append("state: the large input is under 10 MB")
    if not within((report.get("unknownKey") or {}).get("maxNormalisedError")):
        out.append("state: a state with an unknown key did not load the rest")
    return out


def check_log(text: str, count: int) -> list[str]:
    return [
        f"pluginval log: reports {found} parameters, the schema has {count}"
        for found in (int(m) for m in PLUGINVAL_COUNT.findall(text))
        if found != count
    ]


def load(path: Path) -> dict:
    """JSON object of a file; PowerShell 5 redirection writes UTF-16, so a BOM decides."""
    raw = path.read_bytes()
    encoding = "utf-16" if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf-8-sig"
    value = json.loads(raw.decode(encoding))
    if not isinstance(value, dict):
        raise ValueError("not a JSON object")
    return value


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--schema", type=Path, required=True)
    parser.add_argument("--params", type=Path)
    parser.add_argument("--state", type=Path)
    parser.add_argument("--pluginval-log", type=Path)
    args = parser.parse_args(argv)
    if not (args.params or args.state):
        parser.error("give --params, --state or both")

    violations: list[str] = []
    try:
        keys = automatable_keys(load(args.schema))
        if not keys:
            violations.append("schema: no automatable parameter")
        if args.params:
            violations += check_params(load(args.params), keys)
        if args.state:
            violations += check_state(load(args.state), keys)
        if args.pluginval_log:
            log = args.pluginval_log.read_text(encoding="utf-8", errors="replace")
            violations += check_log(log, len(keys))
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        violations.append(f"unreadable input: {type(error).__name__}")

    for violation in violations:
        print(violation)
    if violations:
        print(f"plugin probe check FAILED: {len(violations)} violation(s)")
        return 1
    print(f"plugin probe check passed ({len(keys)} parameters)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
