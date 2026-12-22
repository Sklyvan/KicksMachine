"""The eleven subagent definitions match BRIEF 13.3 (P0-HAR-011)."""

from __future__ import annotations

import re
from pathlib import Path

import pytest
import yaml

AGENTS_DIR = Path(__file__).resolve().parents[2] / ".claude" / "agents"

# name: (model, effort, isolated in a worktree), from the BRIEF 13.3 table.
EXPECTED = {
    "planner": ("fable", "high", False),
    "dsp-architect-reviewer": ("fable", "high", False),
    "dsp-engineer": ("opus", "high", True),
    "plugin-engineer": ("opus", "high", True),
    "test-engineer": ("sonnet", "high", True),
    "analysis-scientist": ("sonnet", "high", True),
    "preset-fitter": ("sonnet", "medium", True),
    "ui-engineer": ("sonnet", "high", True),
    "ci-release-engineer": ("sonnet", "medium", True),
    "evaluator": ("opus", "high", False),
    "privacy-auditor": ("haiku", "low", False),
}

# Roles the BRIEF limits to a tool list. The evaluator also needs Edit to flip `passes`.
LIMITED_TOOLS = {
    "planner": {"Read", "Grep", "Glob", "Write"},
    "dsp-architect-reviewer": {"Read", "Grep", "Glob", "Bash"},
    "preset-fitter": {"Bash", "Read", "Write"},
    "evaluator": {"Read", "Grep", "Glob", "Bash", "Edit"},
    "privacy-auditor": {"Read", "Grep", "Glob", "Bash"},
}
# Roles the BRIEF gives "all": they must be able to read, change and run things.
# Builders need Monitor (and ToolSearch to load it) to wait on long builds and analyses (D-396).
BUILDER_MINIMUM = {
    "Read",
    "Write",
    "Edit",
    "Grep",
    "Glob",
    "Bash",
    "Monitor",
    "ToolSearch",
}
# Upper bound: no MCP connector tools, so builders cannot send project data to external services (D-396).
KNOWN_TOOLS = BUILDER_MINIMUM | {
    "PowerShell",
    "Skill",
    "TaskStop",
    "WebFetch",
    "WebSearch",
    "NotebookEdit",
}

FLIP_RE = re.compile(r"\bflips?\b[^.\n]*\bpasses\b|\bpasses\b[^.\n]*\bto true\b")


def _load(name: str) -> tuple[dict, str]:
    text = (AGENTS_DIR / f"{name}.md").read_text(encoding="utf-8")
    match = re.match(r"---\n(.*?)\n---\n(.*)", text, flags=re.DOTALL)
    assert match, f"{name}: no frontmatter"
    return yaml.safe_load(match.group(1)), match.group(2)


def _tools(meta: dict) -> set[str]:
    raw = meta.get("tools")
    assert raw, "tools must be listed explicitly (an omitted field grants every tool)"
    items = raw.split(",") if isinstance(raw, str) else raw
    return {str(item).strip() for item in items}


def test_exactly_the_eleven_agents_exist() -> None:
    assert {p.stem for p in AGENTS_DIR.glob("*.md")} == set(EXPECTED)


@pytest.mark.parametrize("name", sorted(EXPECTED))
def test_agent_frontmatter(name: str) -> None:
    meta, _ = _load(name)
    model, effort, worktree = EXPECTED[name]
    assert meta["name"] == name
    assert meta["description"].strip()
    assert meta["model"] == model
    assert meta["effort"] == effort
    assert meta.get("isolation") == ("worktree" if worktree else None)
    _tools(meta)


@pytest.mark.parametrize("name", sorted(EXPECTED))
def test_agent_tools_fit_the_role(name: str) -> None:
    tools = _tools(_load(name)[0])
    if name in LIMITED_TOOLS:
        assert tools == LIMITED_TOOLS[name]
    else:
        assert BUILDER_MINIMUM <= tools <= KNOWN_TOOLS


@pytest.mark.parametrize("name", ["dsp-architect-reviewer", "privacy-auditor"])
def test_read_only_agents_have_no_write_tools(name: str) -> None:
    assert not _tools(_load(name)[0]) & {"Write", "Edit", "NotebookEdit"}


def test_only_the_evaluator_definition_permits_flipping_passes() -> None:
    permitting = set()
    for name in EXPECTED:
        meta, body = _load(name)
        if FLIP_RE.search(f"{meta['description']}\n{body}"):
            permitting.add(name)
    assert permitting == {"evaluator"}
