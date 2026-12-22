#!/usr/bin/env python3
"""Decide which CI jobs a change needs (D-390).

Prints ``cpp=true|false`` and ``python=true|false`` for ``$GITHUB_OUTPUT``. Only a pull request can
skip anything; pushes, schedules, manual runs and every doubtful case (no base, git error, empty
diff) run everything. C++ is skipped only when every changed path is on the safe list below, so a
new or unknown path runs the C++ jobs.

    python3 scripts/ci_changes.py --event "$EVENT" --base "$BASE_SHA" >> "$GITHUB_OUTPUT"
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys

# Paths that no C++ build, test, benchmark or C++ CodeQL run reads. scripts/ and tools/config/ are not
# here on purpose: ctest tests read scripts/validate_presets.py and tools/config/preset.schema.json.
_NOT_CPP = re.compile(
    r"""(?x)
      docs/.*
    | [^/]*\.md | (?!(\.github|scripts|tools/config)/).*\.md
    | feature_list\.json
    | data/targets/.*
    | tools/(?!kicklab/native/).*\.py
    | tools/(pyproject\.toml|requirements\.txt|requirements-external\.txt)
    # ctest runs preset_agreement and its oracle (D-287, D-331), so they are C++ inputs.
    | tests/scripts/(?!(test_preset_agreement|preset_oracle|conftest)\.py$).*
    """
)

# Paths the python workflow checks. tests/scripts holds layout, no-JUCE and hot-path checks that read
# the C++ tree, and checks of the workflows, so those paths trigger it too.
_PYTHON = re.compile(
    r"(tools/|scripts/|tests/|CMakeLists\.txt$|cmake/|plugin/Source/|render_cli/|bench/|\.gitignore$|\.github/workflows/)"
)


def needs_cpp(paths: list[str]) -> bool:
    return not paths or any(not _NOT_CPP.fullmatch(p) for p in paths)


def needs_python(paths: list[str]) -> bool:
    return not paths or any(_PYTHON.match(p) for p in paths)


def changed_paths(base: str, repo: str = ".") -> list[str] | None:
    """Paths changed between the merge base of ``base`` and HEAD, or None if git cannot tell.

    ``--no-renames`` lists both ends of a move, so moving a source file into docs/ still counts.
    """
    if not base:
        return None
    cmd = [
        "git",
        "-C",
        repo,
        "diff",
        "--name-only",
        "--no-renames",
        "-z",
        f"{base}...HEAD",
    ]
    try:
        out = subprocess.run(cmd, check=True, capture_output=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return None
    return [p for p in out.decode("utf-8", "surrogateescape").split("\0") if p]


def decide(event: str, base: str, repo: str = ".") -> dict[str, bool]:
    paths = changed_paths(base, repo) if event == "pull_request" else None
    if paths is None:
        return {"cpp": True, "python": True}
    return {"cpp": needs_cpp(paths), "python": needs_python(paths)}


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--event", required=True)
    ap.add_argument("--base", default="")
    ap.add_argument("--repo", default=".")
    args = ap.parse_args(argv)
    result = decide(args.event, args.base, args.repo)
    for key, value in result.items():
        print(f"{key}={'true' if value else 'false'}")
    print(f"event={args.event} {result}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
