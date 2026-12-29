#!/usr/bin/env python3
"""Compare the renders of two render_cli builds bit for bit, over every bundled and fixture preset.

For a change that must not move the sound of existing patches: build render_cli from the base commit and
from the change, and give both. Every render goes to a temporary folder, only the hash of its audio data is
kept, and the folder is deleted.

Usage
-----
    python scripts/compare_renders.py --old BASE/build/render_cli/render_cli --new build/render_cli/render_cli

Grid (standard): every preset at the four qualities, notes 24, 30, 36 and 43, and three pairs of tempo and
velocity at 48 kHz, plus Reference and Live at 44.1 and 96 kHz. Both builds must come from the same compiler
and flags. Exit codes: 0 all equal, 1 a render differs, 2 usage error, a render that failed, or too few
different outputs to say anything.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
QUALITIES = ("reference", "live", "livehq", "eco")
NOTES = (24, 30, 36, 43)
TEMPO_VELOCITY = ((150, 127), (97.3, 80), (220, 1))
OTHER_RATES = (44100, 96000)
CHUNK = 150  # renders on disk at one time, per build
# Least share of different outputs. A tool that ignores the quality, the note, or tempo and velocity gives at
# most 27, 31 and 38 percent on this grid; silence gives one output. The presets of today give 48 percent.
MIN_DISTINCT = 0.4


def preset_files(root: Path = REPO) -> list[Path]:
    """The bundled, the retired and the fixture presets."""
    return [
        p
        for folder in (
            "plugin/presets",
            "tests/fixtures/retired",
            "tests/fixtures/presets",
        )
        for p in sorted((root / folder).glob("*.json"))
    ]


def grid(presets: list[Path]) -> list[dict[str, object]]:
    """One batch entry (without "out") per render."""
    jobs: list[dict[str, object]] = []
    for preset in presets:
        base = {"preset": str(preset)}
        for quality in QUALITIES:
            for note in NOTES:
                for bpm, velocity in TEMPO_VELOCITY:
                    job = {
                        "quality": quality,
                        "note": note,
                        "bpm": bpm,
                        "velocity": velocity,
                    }
                    jobs.append({**base, **job, "sample_rate": 48000})
        for quality in QUALITIES[:2]:
            for rate in OTHER_RATES:
                job = {"quality": quality, "note": 30, "bpm": 150, "velocity": 127}
                jobs.append({**base, **job, "sample_rate": rate})
    return jobs


def audio_hash(wav: bytes) -> str:
    """SHA-256 of the format and the audio data of a WAV file; other chunks do not count."""
    if wav[:4] != b"RIFF" or wav[8:12] != b"WAVE":
        raise ValueError("not a WAV file")
    chunks: dict[bytes, bytes] = {}
    at = 12
    while at + 8 <= len(wav):
        size = int.from_bytes(wav[at + 4 : at + 8], "little")
        if at + 8 + size > len(wav):
            raise ValueError("a chunk is cut off")
        chunks[wav[at : at + 4]] = wav[at + 8 : at + 8 + size]
        at += 8 + size + size % 2
    if not chunks.get(b"data") or b"fmt " not in chunks:
        raise ValueError("no audio data")
    return hashlib.sha256(chunks[b"fmt "] + chunks[b"data"]).hexdigest()


def render_hashes(
    command: list[str], jobs: list[dict[str, object]], folder: Path
) -> list[str]:
    """Renders the jobs with one render_cli and returns the hashes; the audio is deleted again."""
    folder.mkdir(parents=True, exist_ok=True)
    outs = [folder / f"{i}.wav" for i in range(len(jobs))]
    batch = {
        "format": "kicksmachine.render_batch",
        "version": 1,
        "entries": [
            {**job, "out": str(out)} for job, out in zip(jobs, outs, strict=True)
        ],
    }
    listing = folder / "list.json"
    listing.write_text(json.dumps(batch), encoding="utf-8")
    run = subprocess.run(
        [*command, "--batch", str(listing)],
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
    )
    if run.returncode != 0:
        raise RuntimeError(
            f"{command[-1]} exited with {run.returncode}: {run.stderr.strip()[:500]}"
        )
    hashes = []
    for out in outs:
        hashes.append(audio_hash(out.read_bytes()))
        out.unlink()
    return hashes


def compare(
    old: list[str], new: list[str], jobs: list[dict[str, object]]
) -> tuple[list[dict[str, object]], int]:
    """The jobs whose audio differs, and how many different outputs the old build gave."""
    differing: list[dict[str, object]] = []
    distinct: set[str] = set()
    with tempfile.TemporaryDirectory(prefix="km_compare_") as tmp:
        for start in range(0, len(jobs), CHUNK):
            part = jobs[start : start + CHUNK]
            a = render_hashes(old, part, Path(tmp) / "old")
            b = render_hashes(new, part, Path(tmp) / "new")
            distinct.update(a)
            differing += [job for job, x, y in zip(part, a, b, strict=True) if x != y]
    return differing, len(distinct)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Compare the renders of two render_cli builds bit for bit"
    )
    parser.add_argument(
        "--old", required=True, type=Path, help="render_cli of the base commit"
    )
    parser.add_argument(
        "--new", required=True, type=Path, help="render_cli of the change"
    )
    args = parser.parse_args(argv)
    for exe in (args.old, args.new):
        if not exe.is_file():
            parser.error(f"no such file: {exe}")
    presets = preset_files()
    if not presets:
        parser.error("no presets found")
    jobs = grid(presets)
    try:
        differing, distinct = compare(
            [str(args.old.resolve())], [str(args.new.resolve())], jobs
        )
    except (OSError, RuntimeError, ValueError) as exc:
        print(f"compare_renders: {exc}", file=sys.stderr)
        return 2
    for job in differing[:20]:
        print(
            "differs: " + ", ".join(f"{k} {Path(str(v)).name}" for k, v in job.items())
        )
    print(
        f"{len(presets)} presets, {len(jobs)} renders per build, {distinct} distinct outputs, "
        f"{len(differing)} differ"
    )
    if differing:
        return 1
    if distinct < MIN_DISTINCT * len(jobs):
        print(
            "compare_renders: too few different outputs, the renders are silent or ignore their settings",
            file=sys.stderr,
        )
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
