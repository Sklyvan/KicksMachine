"""P3-PRF-001 rows 1 to 3: every DSP block has a benchmark and a time per sample (D-513).

No compiler, no Google Benchmark, no network. The checker is driven as a subprocess:

    python bench/check_inventory.py [--dsp-dir DIR] [--bench FILE] [--json FILE]

    exit 0 pass, 1 finding, 2 usage or unreadable input. A finding names the header or benchmark.
    Without --dsp-dir and --bench it reads plugin/Source/dsp and bench/bench_dsp.cpp.

Interface the checker must provide (the only seam, used to plant a changed map or exemption):

    BENCHMARKS: dict[str, tuple[str, ...]]  header file name ("StaticEq.h") to benchmark names.
                                            Names are base names: no "/" and no "<".
    EXEMPT: dict[str, str]                  header file name to the reason it needs no benchmark.
    main(argv: list[str]) -> int            takes the arguments after the script name, returns the
                                            exit code, and reads the two dicts when it is called.

In --json mode each mapped header gets a line that contains the header file name and
"ns_per_sample=<number>" (":" or a space also pass), at least 10 significant digits where the
value needs them.

Planted source defects are edits of copies of the DSP headers and bench_dsp.cpp in tmp_path. The
JSON fixtures are built from the checker's own map, so they do not go stale.
"""

from __future__ import annotations

import ast
import importlib.util
import json
import logging
import re
import shutil
import subprocess
import sys
from pathlib import Path
from types import ModuleType
from typing import NamedTuple

import pytest

REPO = Path(__file__).resolve().parents[2]
CHECKER = REPO / "bench" / "check_inventory.py"
BENCH = REPO / "bench" / "bench_dsp.cpp"
DSP = REPO / "plugin" / "Source" / "dsp"

NEVER_EXEMPT = (
    "Shapers.h",
    "Waveshapers.h",
    "NonlinearStage.h",
    "StaticEq.h",
    "ParametricEq.h",
    "FdnReverb.h",
    "ResonatorBank.h",
    "AllpassDisperser.h",
    "Repitch.h",
    "Oversampler.h",
)
# Benchmarks that carry their own time gate: none may stand for a block (D-513).
TIME_GATED = {
    "BM_WorstCaseKick2s",
    "BM_KickVoiceWorstCase",
    "BM_LiveThreeDrivenGroups",
    "BM_BusBandlimit",
}
# The existing benchmark used for planted defects.
TARGET_HEADER = "StaticEq.h"
TARGET = "BM_StaticEq"

# "<return type> process...(" at the start of a line: a declaration, not a call.
DECLARATION = re.compile(
    r"^[ \t]*(?!return\b|else\b)[\w:<>,&*\[\]][\w:<>,&*\[\] \t]*[ \t&*]process\w*[ \t]*\(",
    re.MULTILINE,
)
NS = re.compile(r"ns_per_sample\s*[=:]?\s*([0-9]+(?:\.[0-9]*)?(?:[eE][+-]?[0-9]+)?)")


def checker_file() -> Path:
    # Checked first: python itself exits 2 for a missing script, which must not count as a pass.
    assert CHECKER.is_file(), "bench/check_inventory.py is missing"
    return CHECKER


def load_checker() -> ModuleType:
    spec = importlib.util.spec_from_file_location("check_inventory", checker_file())
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module  # dataclasses look their module up here
    try:
        spec.loader.exec_module(module)
    finally:
        sys.modules.pop(spec.name, None)
    return module


def run(*args: object) -> tuple[int, str]:
    proc = subprocess.run(
        [sys.executable, str(checker_file()), *map(str, args)],
        check=False,
        cwd=REPO,
        capture_output=True,
        text=True,
        timeout=60,
    )
    out = proc.stdout + proc.stderr
    assert "Traceback" not in out, out
    return proc.returncode, out


def mentions(out: str, token: str) -> bool:
    return re.search(rf"(?<!\w){re.escape(token)}(?!\w)", out) is not None


def mapped_names(module: ModuleType) -> list[str]:
    return sorted({n for names in module.BENCHMARKS.values() for n in names})


def block_headers() -> set[str]:
    """Headers that declare process(), found independently of the checker."""
    found = set()
    for header in DSP.glob("*.h"):
        text = header.read_text(encoding="utf-8")
        text = re.sub(r"//[^\n]*|/\*.*?\*/", "", text, flags=re.DOTALL)
        if DECLARATION.search(text):
            found.add(header.name)
    return found


class Tree(NamedTuple):
    dsp: Path
    bench: Path

    @property
    def args(self) -> list[str]:
        return ["--dsp-dir", str(self.dsp), "--bench", str(self.bench)]


@pytest.fixture
def tree(tmp_path: Path) -> Tree:
    dsp = tmp_path / "dsp"
    dsp.mkdir()
    for header in DSP.glob("*.h"):
        shutil.copy(header, dsp / header.name)
    bench = tmp_path / "bench_dsp.cpp"
    shutil.copy(BENCH, bench)
    return Tree(dsp, bench)


@pytest.fixture
def call_main(
    capsys: pytest.CaptureFixture[str],
    caplog: pytest.LogCaptureFixture,
    monkeypatch: pytest.MonkeyPatch,
) -> object:
    """Runs main(argv) of an imported (possibly patched) checker; returns code and output."""

    def call(module: ModuleType, argv: list[str]) -> tuple[int, str]:
        monkeypatch.chdir(REPO)
        caplog.set_level(logging.DEBUG)
        caplog.clear()
        capsys.readouterr()
        try:
            code = module.main(argv)
        except SystemExit as exit_:
            code = exit_.code
        captured = capsys.readouterr()
        return code, captured.out + captured.err + caplog.text

    return call


def edit(path: Path, pattern: str, replacement: str) -> None:
    text, count = re.subn(
        pattern, replacement, path.read_text(encoding="utf-8"), flags=re.MULTILINE
    )
    assert count == 1, (
        f"planted defect no longer applies: {pattern!r} ({count} matches)"
    )
    path.write_text(text, encoding="utf-8")


# Row 1: the tree passes.


def test_the_tree_passes() -> None:
    code, out = run()
    assert code == 0, out
    assert str(REPO) not in out, "paths in the output are repository relative"


def test_the_oracle_sees_the_blocks() -> None:
    headers = block_headers()
    assert set(NEVER_EXEMPT) - {"Waveshapers.h"} <= headers
    assert {"BusBandLimit.h", "DcBlocker.h", "TruePeak.h", "Envelope.h"} <= headers
    assert len(headers) >= 25


def test_every_block_header_is_in_the_map_or_exempt() -> None:
    module = load_checker()
    assert block_headers() - set(module.BENCHMARKS) - set(module.EXEMPT) == set()


def test_the_blocks_of_the_feature_are_mapped_and_never_exempt() -> None:
    module = load_checker()
    for header in NEVER_EXEMPT:
        assert module.BENCHMARKS.get(header), f"{header} has no benchmark"
        assert header not in module.EXEMPT, f"{header} must not be exempt"


def test_the_map_has_the_documented_shape() -> None:
    module = load_checker()
    on_disk = {p.name for p in DSP.glob("*.h")}
    assert set(module.BENCHMARKS) <= on_disk
    assert set(module.EXEMPT) <= on_disk
    assert not set(module.BENCHMARKS) & set(module.EXEMPT)
    for header, names in module.BENCHMARKS.items():
        assert isinstance(names, tuple) and names, header
        assert all(re.fullmatch(r"BM_\w+", n) for n in names), (header, names)
    for header, reason in module.EXEMPT.items():
        assert isinstance(reason, str) and reason.strip(), header
    assert TARGET in module.BENCHMARKS[TARGET_HEADER]


def test_no_mapped_benchmark_has_its_own_time_gate() -> None:
    assert not TIME_GATED & set(mapped_names(load_checker()))


def test_the_checker_uses_the_standard_library_only() -> None:
    nodes = list(ast.walk(ast.parse(checker_file().read_text(encoding="utf-8"))))
    roots = {a.name for n in nodes if isinstance(n, ast.Import) for a in n.names}
    roots |= {n.module for n in nodes if isinstance(n, ast.ImportFrom) and n.module}
    assert {r.split(".")[0] for r in roots} <= set(sys.stdlib_module_names)


# Row 2: the check bites.


def test_the_unchanged_copy_passes(tree: Tree) -> None:
    code, out = run(*tree.args)
    assert code == 0, out


@pytest.mark.parametrize(
    "declaration",
    [
        "void process(float* data, std::size_t n) noexcept;",
        "[[nodiscard]] float processSample(float x) const noexcept { return x; }",
        "template <typename Src>\n    void processPulled(Src&& src, float* out) noexcept {}",
        "void processStereo(\n        float* left,\n        float* right) noexcept;",
    ],
    ids=["plain", "suffix-with-body", "template", "split-arguments"],
)
def test_a_new_block_without_an_entry_is_reported(tree: Tree, declaration: str) -> None:
    (tree.dsp / "PlantedBlock.h").write_text(
        f"#pragma once\nstruct PlantedBlock {{\n    {declaration}\n}};\n",
        encoding="utf-8",
    )
    code, out = run(*tree.args)
    assert code == 1, out
    assert mentions(out, "PlantedBlock.h"), out


@pytest.mark.parametrize(
    "body",
    [
        "// The caller runs process( once per block.\nstruct Notes {};",
        "/*\n    void process(float* data) noexcept;\n*/\nstruct Notes {};",
        "struct Notes { float gain = 1.0f; }; // was: void processOld(float*)",
        "struct Notes { void reprocess(float* data) noexcept; };",
        "template <typename B>\ninline void drive(B& b, float* d) { b.process(d, 1); }",
        "inline float drive(float u) { return Loop<int>::process(u); }",
    ],
    ids=[
        "line-comment",
        "block-comment",
        "trailing-comment",
        "other-name",
        "call-only",
        "qualified-call",
    ],
)
def test_a_header_that_declares_no_process_is_not_a_block(
    tree: Tree, body: str
) -> None:
    (tree.dsp / "Notes.h").write_text(f"#pragma once\n{body}\n", encoding="utf-8")
    code, out = run(*tree.args)
    assert code == 0, out


def test_findings_are_sorted_by_header(tree: Tree) -> None:
    for name in ("ZzPlanted.h", "AaPlanted.h"):
        (tree.dsp / name).write_text(
            "#pragma once\nvoid process(float* d);\n", encoding="utf-8"
        )
    code, out = run(*tree.args)
    assert code == 1, out
    assert mentions(out, "AaPlanted.h") and mentions(out, "ZzPlanted.h"), out
    assert out.index("AaPlanted.h") < out.index("ZzPlanted.h"), out


@pytest.mark.parametrize("how", [r"", r"// \g<0>", r"/* \g<0> */"])
def test_a_mapped_benchmark_that_is_not_registered_is_reported(
    tree: Tree, how: str
) -> None:
    edit(tree.bench, rf"^BENCHMARK\({TARGET}\)[^;]*;", how)
    code, out = run(*tree.args)
    assert code == 1, out
    assert mentions(out, TARGET), out


def test_a_mapped_benchmark_that_does_not_exist_is_reported(tree: Tree) -> None:
    text = tree.bench.read_text(encoding="utf-8")
    text, count = re.subn(rf"\b{TARGET}\b", f"{TARGET}Renamed", text)
    assert count >= 2
    tree.bench.write_text(text, encoding="utf-8")
    code, out = run(*tree.args)
    assert code == 1, out
    assert mentions(out, TARGET), out


@pytest.mark.parametrize("how", [r"", r"// \g<0>"], ids=["removed", "commented-out"])
def test_a_benchmark_without_items_processed_is_reported(tree: Tree, how: str) -> None:
    # The first SetItemsProcessed after the definition is the one of TARGET itself.
    edit(
        tree.bench,
        rf"(?P<head>^static void {TARGET}\((?:(?!SetItemsProcessed|^BENCHMARK)[\s\S])*?)"
        r"(?P<call>state\.SetItemsProcessed\([^\n]*)$",
        r"\g<head>" + how.replace(r"\g<0>", r"\g<call>"),
    )
    code, out = run(*tree.args)
    assert code == 1, out
    assert mentions(out, TARGET) or mentions(out, TARGET_HEADER), out


@pytest.mark.parametrize(
    ("header", "benchmark"),
    [
        (TARGET_HEADER, "BM_WorstCaseKick2s"),
        ("BusBandLimit.h", "BM_BusBandlimit"),  # manual time, no items
    ],
)
def test_a_block_mapped_only_to_an_unusable_benchmark_is_reported(
    tree: Tree,
    monkeypatch: pytest.MonkeyPatch,
    call_main: object,
    header: str,
    benchmark: str,
) -> None:
    module = load_checker()
    monkeypatch.setitem(module.BENCHMARKS, header, (benchmark,))
    monkeypatch.delitem(module.EXEMPT, header, raising=False)
    code, out = call_main(module, tree.args)
    assert code == 1, out
    assert mentions(out, header) or mentions(out, benchmark), out


@pytest.mark.parametrize(
    ("reason", "expected"), [("", 1), ("   ", 1), ("a test helper, no audio", 0)]
)
def test_an_exemption_needs_a_reason(
    tree: Tree,
    monkeypatch: pytest.MonkeyPatch,
    call_main: object,
    reason: str,
    expected: int,
) -> None:
    (tree.dsp / "Helper.h").write_text(
        "#pragma once\nvoid process(float* d);\n", encoding="utf-8"
    )
    module = load_checker()
    monkeypatch.setitem(module.EXEMPT, "Helper.h", reason)
    code, out = call_main(module, tree.args)
    assert code == expected, out
    if expected:
        assert mentions(out, "Helper.h"), out


def test_a_map_entry_for_a_deleted_header_is_reported(tree: Tree) -> None:
    (tree.dsp / TARGET_HEADER).unlink()
    code, out = run(*tree.args)
    assert code == 1, out
    assert mentions(out, TARGET_HEADER), out


def test_an_exemption_for_a_deleted_header_is_reported(
    tree: Tree, monkeypatch: pytest.MonkeyPatch, call_main: object
) -> None:
    module = load_checker()
    monkeypatch.setitem(module.EXEMPT, "Gone.h", "removed long ago")
    code, out = call_main(module, tree.args)
    assert code == 1, out
    assert mentions(out, "Gone.h"), out


@pytest.mark.parametrize("option", ["--dsp-dir", "--bench"])
def test_an_unreadable_source_is_exit_2(tmp_path: Path, option: str) -> None:
    code, out = run(option, tmp_path / "nothing-here")
    assert code == 2, out


# Row 3: bench.json lists each block, with a time per sample.

# Suffixes Google Benchmark adds for arguments, template arguments and run settings.
SUFFIXES = (
    "",
    "/128",
    "/8/2",
    "<km::dsp::shape::Tanh>/1",
    "/iterations:3/manual_time",
    "<km::dsp::shape::HardClip>",
)


def bench_run(name: str, ips: object = 4.0e8, **extra: object) -> dict:
    entry = {
        "name": name,
        "run_name": name,
        "run_type": "iteration",
        "repetitions": 1,
        "repetition_index": 0,
        "threads": 1,
        "iterations": 1000,
        "real_time": 320.0,
        "cpu_time": 320.0,
        "time_unit": "ns",
    }
    if ips is not None:
        entry["items_per_second"] = ips
    return entry | extra


def errored(name: str, ips: object = None) -> dict:
    return bench_run(
        name, ips, error_occurred=True, error_message="SIMD path not available"
    )


def aggregate(name: str, kind: str, ips: float) -> dict:
    return bench_run(name, ips) | {
        "name": f"{name}_{kind}",
        "run_type": "aggregate",
        "repetitions": 5,
        "aggregate_name": kind,
        "aggregate_unit": "percentage" if kind == "cv" else "time",
    }


def aggregates(name: str, kinds: tuple[str, ...]) -> list[dict]:
    values = {"mean": 2.0e8, "median": 4.0e8, "stddev": 1.0e6, "cv": 0.0125}
    return [aggregate(name, kind, values[kind]) for kind in kinds]


def write_json(tmp_path: Path, entries: list[dict]) -> Path:
    path = tmp_path / "bench.json"
    document = {"context": {"executable": "km_bench"}, "benchmarks": entries}
    path.write_text(json.dumps(document, indent=1), encoding="utf-8")
    return path


def complete(module: ModuleType, without: str = "") -> list[dict]:
    return [bench_run(n) for n in mapped_names(module) if n != without]


def figures(out: str, header: str) -> list[float]:
    """Every ns_per_sample on the lines that name the header."""
    return [
        float(value)
        for line in out.splitlines()
        if re.search(rf"(?<!\w){re.escape(header)}", line)
        for value in NS.findall(line)
    ]


def assert_every_block_reports(module: ModuleType, out: str, ns: float) -> None:
    for header in module.BENCHMARKS:
        found = figures(out, header)
        assert found, f"no ns_per_sample line for {header}\n{out}"
        assert found == pytest.approx([ns] * len(found), rel=1e-9), header


def test_a_complete_file_gives_a_time_per_sample_for_every_block(
    tmp_path: Path,
) -> None:
    module = load_checker()
    code, out = run("--json", write_json(tmp_path, complete(module)))
    assert code == 0, out
    assert_every_block_reports(module, out, 2.5)


def test_the_time_per_sample_is_precise_and_belongs_to_its_block(
    tmp_path: Path,
) -> None:
    module = load_checker()
    slow = set(module.BENCHMARKS[TARGET_HEADER])
    entries = [
        bench_run(n, 3.0e8 if n in slow else 4.0e8) for n in mapped_names(module)
    ]
    code, out = run("--json", write_json(tmp_path, entries))
    assert code == 0, out
    for header, names in module.BENCHMARKS.items():
        if set(names) <= slow or not set(names) & slow:
            ns = 1e9 / 3.0e8 if set(names) <= slow else 2.5
            found = figures(out, header)
            assert found, out
            assert found == pytest.approx([ns] * len(found), rel=1e-9), header


def test_argument_and_template_names_resolve_to_the_base_name(tmp_path: Path) -> None:
    module = load_checker()
    entries = [
        bench_run(name + SUFFIXES[i % len(SUFFIXES)])
        for i, name in enumerate(mapped_names(module))
    ]
    code, out = run("--json", write_json(tmp_path, entries))
    assert code == 0, out
    assert_every_block_reports(module, out, 2.5)


@pytest.mark.parametrize(
    ("kinds", "ns"),
    [(("mean", "median", "stddev", "cv"), 2.5), (("mean", "stddev", "cv"), 5.0)],
    ids=["median", "mean-without-median"],
)
def test_an_aggregates_only_file_passes(
    tmp_path: Path, kinds: tuple[str, ...], ns: float
) -> None:
    module = load_checker()
    entries = []
    for i, name in enumerate(mapped_names(module)):
        entries += aggregates(name + SUFFIXES[i % len(SUFFIXES)], kinds)
    code, out = run("--json", write_json(tmp_path, entries))
    assert code == 0, out
    assert_every_block_reports(module, out, ns)


def test_spread_figures_are_never_a_time(tmp_path: Path) -> None:
    module = load_checker()
    entries = complete(module, without=TARGET) + aggregates(TARGET, ("stddev", "cv"))
    code, out = run("--json", write_json(tmp_path, entries))
    assert code == 1, out
    assert mentions(out, TARGET), out


def test_every_mapped_benchmark_is_required(tmp_path: Path, call_main: object) -> None:
    module = load_checker()
    names = mapped_names(module)
    assert len(names) >= len(NEVER_EXEMPT)
    for name in names:
        path = write_json(tmp_path, complete(module, without=name))
        code, out = call_main(module, ["--json", str(path)])
        assert code == 1 and mentions(out, name), (name, code, out)


def test_a_longer_name_does_not_stand_for_a_shorter_one(tmp_path: Path) -> None:
    module = load_checker()
    entries = complete(module, without=TARGET) + [bench_run(f"{TARGET}Wide/8")]
    code, out = run("--json", write_json(tmp_path, entries))
    assert code == 1, out
    assert mentions(out, TARGET), out


@pytest.mark.parametrize("ips", [None, 4.0e8], ids=["no-items", "with-items"])
def test_a_benchmark_with_only_errored_runs_is_reported(
    tmp_path: Path, ips: float | None
) -> None:
    module = load_checker()
    entries = complete(module, without=TARGET)
    entries += [errored(f"{TARGET}/8", ips), errored(f"{TARGET}/1", ips)]
    code, out = run("--json", write_json(tmp_path, entries))
    assert code == 1, out
    assert mentions(out, TARGET), out


@pytest.mark.parametrize(
    "ips",
    [None, 0.0, -4.0e8, float("inf"), float("nan")],
    ids=["absent", "zero", "negative", "infinite", "nan"],
)
def test_a_benchmark_without_a_usable_item_rate_is_reported(
    tmp_path: Path, ips: float | None
) -> None:
    module = load_checker()
    entries = complete(module, without=TARGET)
    # The errored run has a good rate: it must not rescue the clean ones.
    entries += [
        bench_run(f"{TARGET}/8", ips),
        errored(f"{TARGET}/4", 4.0e8),
        bench_run(f"{TARGET}/1", ips),
    ]
    code, out = run("--json", write_json(tmp_path, entries))
    assert code == 1, out
    assert mentions(out, TARGET), out


@pytest.mark.parametrize("errored_first", [True, False])
def test_an_errored_variant_next_to_a_clean_one_passes_and_is_printed(
    tmp_path: Path, errored_first: bool
) -> None:
    module = load_checker()
    pair = [errored(f"{TARGET}/1"), bench_run(f"{TARGET}/8")]
    entries = complete(module, without=TARGET)
    entries += pair if errored_first else pair[::-1]
    code, out = run("--json", write_json(tmp_path, entries))
    assert code == 0, out
    assert f"{TARGET}/1" in out, out
    assert_every_block_reports(module, out, 2.5)


def test_one_clean_run_without_a_rate_does_not_hide_a_good_one(tmp_path: Path) -> None:
    module = load_checker()
    entries = complete(module, without=TARGET)
    entries += [bench_run(f"{TARGET}/8"), bench_run(f"{TARGET}/1", None)]
    code, out = run("--json", write_json(tmp_path, entries))
    assert code == 0, out


def test_an_unmapped_errored_benchmark_is_ignored(tmp_path: Path) -> None:
    module = load_checker()
    entries = complete(module) + [errored("BM_KickVoiceWorstCase/48000/1")]
    code, out = run("--json", write_json(tmp_path, entries))
    assert code == 0, out


@pytest.mark.parametrize(
    "content",
    [
        None,
        b"",
        b"{",
        b'{"benchmarks": [',
        b"\xff\xfe\x00garbage",
        b"[1, 2]",
        b'{"context": {}}',
        b'{"benchmarks": 3}',
    ],
    ids=[
        "missing",
        "empty",
        "open-brace",
        "truncated",
        "binary",
        "array",
        "no-benchmarks",
        "benchmarks-not-a-list",
    ],
)
def test_an_unreadable_or_malformed_json_is_exit_2(
    tmp_path: Path, content: bytes | None
) -> None:
    path = tmp_path / "bench.json"
    if content is not None:
        path.write_bytes(content)
    code, out = run("--json", path)
    assert code == 2, out
