"""A cache outage never fails a build: every job that compiles through sccache lets it fall back.

With SCCACHE_IGNORE_SERVER_IO_ERROR=1 sccache compiles locally when its server cannot start or
cannot be reached (seen when the GitHub cache service did not resolve).
"""

from __future__ import annotations

from pathlib import Path

import yaml

REPO = Path(__file__).resolve().parents[2]


def test_every_job_with_the_sccache_launcher_sets_the_fallback():
    checked = 0
    for path in sorted((REPO / ".github" / "workflows").glob("*.yml")):
        workflow = yaml.safe_load(path.read_text(encoding="utf-8"))
        for name, job in workflow["jobs"].items():
            steps = job.get("steps", [])
            if not any("LAUNCHER=sccache" in str(s.get("run", "")) for s in steps):
                continue
            checked += 1
            env = {**(workflow.get("env") or {}), **(job.get("env") or {})}
            for step in steps:
                effective = {**env, **(step.get("env") or {})}
                value = effective.get("SCCACHE_IGNORE_SERVER_IO_ERROR")
                assert value == "1", f"{path.name}: job {name}, step {step.get('name')}"
    assert checked >= 6, checked
