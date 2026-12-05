"""Private library report (``docs/private/01_library_report.md``). Contains real names: never commit."""

from __future__ import annotations

from collections import Counter

import pandas as pd

from kicklab.names import normalise

FEW_SAMPLES = 10
SAMPLE_LINES = 40
STOP_TOKENS = frozenset({"wav", "mp3", "aif", "aiff", "flac", "ogg"})


def _table(series: pd.Series, header: str) -> list[str]:
    lines = [f"| {header} | count |", "|---|---|"]
    lines += [f"| {k or '(none)'} | {v} |" for k, v in series.items()]
    return [*lines, ""]


def unclassified_rate(frame: pd.DataFrame) -> tuple[int, int]:
    """Return ``(unclassified candidates, all kick candidates)``.

    A candidate is a classified kick or a weak signal (part word or style word without kick context).
    """
    kicks = int(frame["state"].eq("kick").sum())
    open_ = int(frame["state"].eq("weak").sum())
    return open_, kicks + open_


def _top_tokens(relpaths: pd.Series, n: int = 40) -> list[tuple[str, int]]:
    counter: Counter[str] = Counter()
    for rel in relpaths:
        counter.update(set(normalise(rel.rsplit(".", 1)[0]).split()) - STOP_TOKENS)
    return counter.most_common(n)


def _samples(frame: pd.DataFrame, limit: int = SAMPLE_LINES) -> list[str]:
    picked = frame.sample(min(limit, len(frame)), random_state=1) if len(frame) else frame
    return [f"- `{r.relpath}` ({r.id})" for r in picked.itertuples()] + [""]


def _styles_table(frame: pd.DataFrame, style_names: list[str]) -> list[str]:
    kicks = frame[frame["is_kick"] & frame["dup_of"].eq("")]
    lines = ["| style | files matched | primary | weighted (unique groups) |", "|---|---|---|---|"]
    for name in style_names:
        has = kicks["styles"].str.split("|").map(lambda s, n=name: n in s)
        prim = kicks["primary_style"].eq(name)
        lines.append(
            f"| {name} | {int(has.sum())} | {int(prim.sum())} | {kicks.loc[has, 'weight'].sum():.1f} |"
        )
    return [*lines, ""]


def build_report(frame: pd.DataFrame, other_files: dict[str, int], style_names: list[str]) -> str:
    """Render the Markdown report from the classified table."""
    ok = frame[frame["error"].eq("")]
    open_, cands = unclassified_rate(frame)
    kicks = frame[frame["is_kick"]]
    out = ["# Library report (private)", "", "## Totals", ""]
    out += [f"- audio files: {len(frame)}, total {frame['size'].sum() / 1e9:.1f} GB"]
    out += [f"- readable: {len(ok)}, with errors: {len(frame) - len(ok)}"]
    out += [f"- kick files by name: {len(kicks)} ({int(kicks['dup_of'].eq('').sum())} unique contents)"]
    out += [
        f"- non-audio files by extension: {dict(sorted(other_files.items(), key=lambda kv: -kv[1])[:12])}",
        "",
    ]
    out += _table(frame["ext"].value_counts(), "format")
    out += _table(ok["samplerate"].value_counts(), "sample rate")
    out += _table(ok["bit_depth"].value_counts(), "bit depth")
    out += ["## Categories (kicks only)", "", *_table(kicks["category"].value_counts(), "category")]
    out += ["## Styles", "", *_styles_table(frame, style_names)]
    nostyle = kicks[kicks["styles"].eq("")]
    out += [f"- kicks without any style: {len(nostyle)} of {len(kicks)}", ""]
    few = [
        n
        for n in style_names
        if (kicks["styles"].str.split("|").map(lambda s, x=n: x in s)).sum() < FEW_SAMPLES
    ]
    out += [f"- styles with fewer than {FEW_SAMPLES} samples: {', '.join(few) or 'none'}", ""]
    out += [
        "## Unclassified kick candidates",
        "",
        f"- {open_} of {cands} candidates ({100 * open_ / max(cands, 1):.1f} %)",
        "",
    ]
    weak = frame[frame["state"].eq("weak")]
    out += [
        "Top tokens in weak candidates:",
        "",
        ", ".join(f"{t} ({c})" for t, c in _top_tokens(weak["relpath"])),
        "",
    ]
    out += _samples(weak)
    amb = frame[frame["state"].eq("mixed")]
    out += [
        "## Mixed or ambiguous (kick word plus another instrument or vocal folder, not counted as kicks)",
        "",
        f"- {len(amb)} files",
        "",
        *_samples(amb),
    ]
    other = frame[frame["state"].eq("other")]
    out += [
        "## Other files (no kick, part or style word; sample to spot kicks the rules missed)",
        "",
        f"- {len(other)} files",
        "",
        *_samples(other),
    ]
    out += ["## Pitched-copy groups", ""]
    groups = frame[frame["group_id"].ne("")]
    out += [f"- {groups['group_id'].nunique()} groups covering {len(groups)} files", ""]
    dups = frame[frame["dup_of"].ne("")]
    out += ["## Duplicates (identical content)", "", f"- {len(dups)} files duplicate another file", ""]
    flags = frame["flags"].str.split("|").explode().replace("", pd.NA).dropna().value_counts()
    out += ["## Flags", "", *_table(flags, "flag")]
    bad = frame[frame["error"].ne("")]
    out += ["## Unreadable files", "", f"- {len(bad)} files", ""]
    out += [*_table(bad["error"].value_counts(), "error"), *_samples(bad)]
    out += ["## Kicks per pack (top 40)", "", *_table(kicks["pack"].value_counts().head(40), "pack")]
    return "\n".join(out) + "\n"
