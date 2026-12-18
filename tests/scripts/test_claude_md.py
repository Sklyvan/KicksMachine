"""CLAUDE.md stays short and keeps its required sections (P0-HAR-005)."""

from __future__ import annotations

import re
from pathlib import Path

CLAUDE_MD = Path(__file__).resolve().parents[2] / "CLAUDE.md"
MAX_LINES = 150

# Required content: mission, rules, PowerShell commands, directory map, definition of done,
# pickup routine, skills list and escalation rule.
REQUIRED = {
    "mission": r"^# KicksMachine\b",
    "rules": r"^## Rules\b",
    "commands": r"^## Commands\b",
    "directory map": r"^## Map\b",
    "definition of done": r"^## Definition of done\b",
    "pickup routine": r"^## Picking up work\b",
    "skills list": r"^## Skills\b",
    "escalation rule": r"^## Escalation\b",
}


def _text() -> str:
    return CLAUDE_MD.read_text(encoding="utf-8")


def test_claude_md_is_under_150_lines() -> None:
    n = len(_text().splitlines())
    assert n < MAX_LINES, f"CLAUDE.md has {n} lines, limit is {MAX_LINES - 1}"


def test_required_sections_present() -> None:
    text = _text()
    missing = [
        name
        for name, pattern in REQUIRED.items()
        if not re.search(pattern, text, re.MULTILINE)
    ]
    assert not missing, f"CLAUDE.md lacks sections: {missing}"


def test_commands_section_has_a_powershell_block() -> None:
    commands = re.split(r"^## ", _text(), flags=re.MULTILINE)
    section = next(s for s in commands if s.startswith("Commands"))
    assert "```powershell" in section


def test_rules_section_lists_numbered_rules() -> None:
    section = re.split(r"^## ", _text(), flags=re.MULTILINE)
    rules = next(s for s in section if s.startswith("Rules"))
    assert len(re.findall(r"^\d+\. ", rules, re.MULTILINE)) >= 8


def test_skills_section_names_every_skill_directory() -> None:
    skills_dir = CLAUDE_MD.parent / ".claude" / "skills"
    section = re.split(r"^## ", _text(), flags=re.MULTILINE)
    skills = next(s for s in section if s.startswith("Skills"))
    names = [p.name for p in skills_dir.iterdir() if p.is_dir()]
    missing = [n for n in names if f"`{n}`" not in skills]
    assert not missing, f"skills not listed in CLAUDE.md: {missing}"
