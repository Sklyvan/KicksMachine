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

# Agents that run in the background (BRIEF 13.3: preset fitting takes hours).
BACKGROUND = {"preset-fitter"}

# Every way a definition text can grant the flip: "flip passes", "set passes to true",
# "set passes: true", "passes = true", "mark passes true".
FLIP_RE = re.compile(
    r"\bflips?\b[^.\n]*\bpasses\b"
    r"|\bpasses\b[^.\n]*\bto true\b"
    r"|\bpasses\b[`\"']*\s*[:=]\s*[`\"']*true\b"
    r"|\b(?:set|sets|mark|marks)\b[^.\n]*\bpasses\b[^.\n]*\btrue\b",
    re.IGNORECASE,
)


def _text(name: str) -> str:
    return (AGENTS_DIR / f"{name}.md").read_text(encoding="utf-8")


def _parse(name: str, text: str) -> tuple[dict, str]:
    match = re.match(r"---\n(.*?)\n---\n(.*)", text, flags=re.DOTALL)
    assert match, f"{name}: no frontmatter"
    return yaml.safe_load(match.group(1)), match.group(2)


def _load(name: str) -> tuple[dict, str]:
    return _parse(name, _text(name))


def _tools(meta: dict) -> set[str]:
    raw = meta.get("tools")
    assert raw, "tools must be listed explicitly (an omitted field grants every tool)"
    items = raw.split(",") if isinstance(raw, str) else raw
    return {str(item).strip() for item in items}


def test_exactly_the_eleven_agents_exist() -> None:
    assert {p.stem for p in AGENTS_DIR.glob("*.md")} == set(EXPECTED)


def _check_frontmatter(name: str, meta: dict) -> None:
    model, effort, worktree = EXPECTED[name]
    assert meta["name"] == name
    assert meta["description"].strip()
    assert meta["model"] == model
    assert meta["effort"] == effort
    assert meta.get("isolation") == ("worktree" if worktree else None)
    assert meta.get("background") is (True if name in BACKGROUND else None)
    _tools(meta)


@pytest.mark.parametrize("name", sorted(EXPECTED))
def test_agent_frontmatter(name: str) -> None:
    _check_frontmatter(name, _load(name)[0])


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


def _permits_flip(meta: dict, body: str) -> bool:
    return bool(FLIP_RE.search(f"{meta['description']}\n{body}"))


def test_only_the_evaluator_definition_permits_flipping_passes() -> None:
    permitting = {name for name in EXPECTED if _permits_flip(*_load(name))}
    assert permitting == {"evaluator"}


def test_removing_background_from_the_preset_fitter_is_caught() -> None:
    text = _text("preset-fitter")
    assert "background: true\n" in text
    meta, _ = _parse("preset-fitter", text.replace("background: true\n", ""))
    with pytest.raises(AssertionError):
        _check_frontmatter("preset-fitter", meta)


@pytest.mark.parametrize(
    "grant",
    [
        "When the tests pass, set passes: true.",
        "Then set `passes`: true in feature_list.json.",
        'Write "passes": true for the feature.',
        "Set passes = true yourself.",
        "Mark the feature's passes as TRUE.",
        "You may flip passes.",
        "Set that feature's passes to true.",
    ],
)
@pytest.mark.parametrize("builder", ["dsp-engineer", "plugin-engineer", "ui-engineer"])
def test_a_builder_granting_itself_the_flip_is_caught(builder: str, grant: str) -> None:
    meta, body = _parse(builder, _text(builder) + f"\n{grant}\n")
    assert _permits_flip(meta, body)
