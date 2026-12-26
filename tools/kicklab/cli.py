"""Command line entry point: ``kicklab <command>``.

Commands are added per phase: scan, classify (P2 / BRIEF 3), analyze, targets (BRIEF 5),
fit (BRIEF 7), report.
"""

from __future__ import annotations

import argparse
import json
import logging
import os
import re
import time
from typing import NoReturn

import pandas as pd

from kicklab import __version__
from kicklab.config import (
    LibraryWriteError,
    ensure_writable,
    is_inside_library,
    library_root,
    private_dir,
    private_docs_dir,
)

LOG = logging.getLogger("kicklab")

# Registered now so `--help` shows the whole toolchain; each exits 2 until its feature lands (D-023).
STUBS = {
    "fit": "fit synthesizer presets to the targets (BRIEF 7)",
}


class _Parser(argparse.ArgumentParser):
    """Never repeats what was typed: a slip can put a private file name in any place."""

    def error(self, message: str) -> NoReturn:
        """Exit with the usage and, at most, the name of the option at fault."""
        option = re.match(r"argument (--?[a-z][a-z-]*)", message)
        where = f" at {option[1]}" if option else ""
        super().error(f"wrong or missing arguments{where} (not shown: they may be private)")


def build_parser() -> argparse.ArgumentParser:
    """Create the top-level argument parser."""
    parser = _Parser(prog="kicklab", description=__doc__)
    parser.add_argument("--version", action="version", version=f"kicklab {__version__}")
    parser.add_argument("-v", "--verbose", action="store_true", help="debug logging")
    sub = parser.add_subparsers(dest="command")
    sub.add_parser("info", help="show configuration (library root is private and never committed)")
    scan = sub.add_parser("scan", help="scan the library (read-only), cache to data/private/scan.parquet")
    scan.add_argument("--workers", type=int, default=16, help="I/O threads")
    mig = sub.add_parser(
        "migrate", help="re-scan a reorganised library and keep the anonymised ids of moved files"
    )
    mig.add_argument("--workers", type=int, default=16, help="I/O threads")
    sub.add_parser("classify", help="classify scanned files by name and write the private report")
    ana = sub.add_parser("analyze", help="per-file features of unique kicks (resumable, cached privately)")
    ana.add_argument("--workers", type=int, default=max(1, (os.cpu_count() or 2) - 1), help="processes")
    ana.add_argument("--limit", type=int, default=0, help="analyse at most N pending files (0 = all)")
    ana.add_argument(
        "--seed", type=int, default=0, help="shuffle pending files with this seed (0 = id order)"
    )
    ana.add_argument("--no-pesto", action="store_true", help="two classical pitch trackers only")
    ana.add_argument("--retry-failed", action="store_true", help="re-run files whose analysis failed")
    sub.add_parser("embed", help="PANN embeddings of analysed kicks for clustering (private cache)")
    sub.add_parser("targets", help="write data/targets/<style>.json from the feature cache")
    rep = sub.add_parser("report", help="write docs/02_analysis_report.md tables and plots")
    rep.add_argument("--no-plots", action="store_true", help="tables only")
    sub.add_parser("fetch-external", help="download the private song sources (git-ignored)")
    sub.add_parser("extract-mix", help="estimate kicks from drops of private song sources and analyse them")
    one = sub.add_parser("fit-reference", help="search the parameters whose render is closest to one kick")
    one.add_argument(
        "reference",
        nargs="+",
        help="audio file, only read and never named in logs or results; - reads the path from stdin, "
        "which also keeps it out of the process list",
    )
    one.add_argument("--note", type=int, help="MIDI note of the tail (default: its lowest strong partial)")
    one.add_argument(
        "--tail-octave",
        type=int,
        choices=range(-2, 3),
        default=0,
        help="octave of the tail against the played note; a start preset keeps its own",
    )
    one.add_argument(
        "--play-notes",
        type=int,
        nargs=2,
        metavar=("LOWEST", "HIGHEST"),
        help="MIDI notes the preset is made for: live DC and attack are read at all of them (default: "
        "24 to 47, moved with --tail-octave)",
    )
    gate = one.add_mutually_exclusive_group()
    gate.add_argument(
        "--dc-gate",
        action="store_true",
        help="keep the live DC inside its limit; the default, except with --preset",
    )
    gate.add_argument(
        "--no-dc-gate", action="store_true", help="only report the live DC; the default with --preset"
    )
    gate.add_argument(
        "--soft-dc-gate",
        action="store_true",
        help="live DC over 1 percent costs loss, but may stay over its limit",
    )
    gate.add_argument(
        "--compare-dc-gate", action="store_true", help="fit with and without the gate and say what it costs"
    )
    one.add_argument("--bpm", type=float, default=160.0, help="tempo of the render")
    one.add_argument("--preset", help="also start from this preset")
    one.add_argument("--preset-only", action="store_true", help="start from --preset and nothing else")
    one.add_argument("--style", default="raw", help="style written into the preset")
    one.add_argument("--effort", type=float, default=1.0, help="scales the number of renders")
    one.add_argument("--seed", type=int, default=1, help="another seed gives another search")
    one.add_argument("--workers", type=int, default=os.cpu_count() or 1, help="processes")
    proof = sub.add_parser(
        "fit-proof", help="fit kicks made by the engine and by numpy, and report the limits"
    )
    proof.add_argument("--effort", type=float, default=1.0, help="scales the number of renders")
    proof.add_argument("--only", nargs="*", help="names of kicks (default: all)")
    proof.add_argument("--seed", type=int, default=1, help="seed of the searches")
    for name, text in STUBS.items():
        sub.add_parser(name, help=f"{text} (not implemented yet)")
    return parser


def _outputs_outside_library() -> bool:
    """Return False (after logging) if a private output directory resolves inside the library."""
    if any(is_inside_library(path) for path in (private_dir(), private_docs_dir())):
        LOG.error("a private output directory lies inside the read-only library: refusing to write")
        return False
    return True


def run_scan(workers: int) -> int:
    """Scan the library, write the cache, the id map and the privacy denylist."""
    try:
        return _run_scan(workers)
    except LibraryWriteError as exc:
        LOG.error("%s", exc)
        return 2


def _run_scan(workers: int) -> int:
    from kicklab.anon import build_denylist, id_map, load_id_overrides, load_or_create_salt, write_denylist
    from kicklab.scan import scan_library

    root = library_root()
    if root is None or not root.is_dir():
        LOG.error("library root is not configured or not a directory")
        return 2
    if not _outputs_outside_library():
        return 2
    private = private_dir()
    private.mkdir(parents=True, exist_ok=True)
    start = time.monotonic()
    result = scan_library(root, private / "scan.parquet", workers=workers)
    salt = load_or_create_salt(private)
    id_map(result.table["relpath"], salt, load_id_overrides(private)).to_parquet(
        ensure_writable(private / "id_map.parquet"), index=False
    )
    write_denylist(
        build_denylist(result.table["relpath"], _generic_words()), private / "privacy_denylist.txt"
    )
    ensure_writable(private / "scan_other_files.json").write_text(
        json.dumps(result.other_files), encoding="utf-8"
    )
    LOG.info(
        "scan done in %.0f s: %d audio files (%d cached, %d read), %d errors",
        time.monotonic() - start,
        len(result.table),
        result.reused,
        result.read,
        int(result.table["error"].ne("").sum()),
    )
    return 0


def _generic_words() -> list[str]:
    """Every keyword of the YAML (kick, exclusion and style words) counts as a generic word."""
    import yaml

    from kicklab.classify import STYLE_FILE

    config = yaml.safe_load(STYLE_FILE.read_text(encoding="utf-8"))
    words: list[str] = []
    for key in ("strong", "loop", "roll", "fx", "exclude"):
        words += config["kick"][key]
    for group in config["kick"]["parts"].values():
        words += group
    for spec in config["styles"].values():
        words += spec["keywords"]
    return words


def run_classify() -> int:
    """Classify the cached scan and write ``classified.parquet`` plus the private report."""
    from kicklab.anon import load_id_overrides, load_label_paths, load_or_create_salt
    from kicklab.classify import classify_library, load_rules
    from kicklab.report import build_report

    if not _outputs_outside_library():
        return 2
    private = private_dir()
    scan_path = private / "scan.parquet"
    if not scan_path.is_file():
        LOG.error("no scan cache: run `kicklab scan` first")
        return 2
    rules = load_rules()
    frame = classify_library(
        pd.read_parquet(scan_path),
        rules,
        load_or_create_salt(private),
        load_id_overrides(private),
        load_label_paths(private),
    )
    frame.to_parquet(ensure_writable(private / "classified.parquet"), index=False)
    other_path = private / "scan_other_files.json"
    other = json.loads(other_path.read_text(encoding="utf-8")) if other_path.is_file() else {}
    docs = private_docs_dir()
    docs.mkdir(parents=True, exist_ok=True)
    report = build_report(frame, other, sorted(rules.specificity, key=lambda n: (rules.family[n], n)))
    ensure_writable(docs / "01_library_report.md").write_text(report, encoding="utf-8")
    LOG.info("wrote classified.parquet and the private report")
    return 0


def run_analyze(args: argparse.Namespace) -> int:
    """Analyse pending unique kicks in a process pool and log throughput."""
    import random

    from kicklab.analyze import pending_jobs, run_pool, select_jobs, to_jobs

    root = library_root()
    private = private_dir()
    classified_path = private / "classified.parquet"
    if root is None or not root.is_dir() or not classified_path.is_file():
        LOG.error("library root or classified.parquet missing: run scan and classify first")
        return 2
    if not _outputs_outside_library():
        return 2
    classified = pd.read_parquet(classified_path)
    unreadable = classified[classified["is_kick"] & classified["error"].ne("")]
    for ident, error in zip(unreadable["id"], unreadable["error"], strict=True):
        LOG.warning("unreadable at scan, not analysed: %s (%s)", ident, error)
    selected = select_jobs(classified)
    jobs = pending_jobs(to_jobs(selected), private, args.retry_failed)
    LOG.info(
        "%d unique kick contents selected, %d pending, %d unreadable at scan",
        len(selected),
        len(jobs),
        len(unreadable),
    )
    if args.seed:
        random.Random(args.seed).shuffle(jobs)
    if args.limit:
        jobs = jobs[: args.limit]
    if not jobs:
        return 0

    def progress(done: int, total: int, elapsed: float) -> None:
        rate = done / elapsed if elapsed else 0.0
        LOG.info(
            "analysed %d / %d (%.2f files/s, eta %.0f min)",
            done,
            total,
            rate,
            (total - done) / max(rate, 1e-9) / 60,
        )

    stats = run_pool(jobs, root, private, args.workers, use_pesto=not args.no_pesto, on_progress=progress)
    LOG.info(
        "analyze done: %d files, %d failed, %.0f s wall, %.2f files/s with %d workers",
        stats["files"],
        stats["failed"],
        stats["wall_s"],
        stats["files_per_s"],
        args.workers,
    )
    return 0


def _log_failed_fit(kind: type[Exception]) -> None:
    """Say that a fit failed; the message of the error is left out, it may hold a path (D-024)."""
    from kicklab.fit.engine import find_render_cli

    built = find_render_cli() is not None
    LOG.error("the fit failed: %s", kind.__name__ if built else "render_cli is not built")


def run_fit_proof(args: argparse.Namespace) -> int:
    """Fit the kicks whose origin is known."""
    from kicklab.fit import proof

    try:
        unknown = set(args.only or ()) - set(proof.kick_names())
        if unknown:
            LOG.error("unknown kick; one of %s", ", ".join(proof.kick_names()))
            return 2
        proof.run_proof(args.effort, args.only, args.seed)
    except Exception as exc:
        _log_failed_fit(type(exc))
        return 2
    return 0


def run_fit_reference(args: argparse.Namespace) -> int:
    """Fit one reference kick; the results go to a git-ignored folder. Prints no file name."""
    import signal
    import sys
    from pathlib import Path

    from kicklab.fit import result, run
    from kicklab.fit.proof import scaled
    from kicklab.fit.styles import family_of

    try:
        start = json.loads(Path(args.preset).read_text(encoding="utf-8")) if args.preset else None
    except (OSError, ValueError):
        LOG.error("the start preset cannot be read")
        return 2
    try:
        family_of(args.style)
    except ValueError:
        LOG.error("unknown style")
        return 2
    if args.preset_only and start is None:
        LOG.error("--preset-only needs --preset")
        return 2
    lowest, highest = args.play_notes or (0, 127)
    if not 0 <= lowest <= highest <= 127:
        LOG.error("the played notes go from a lower to a higher MIDI note, 0 to 127")
        return 2
    # A path with spaces and no quotes arrives in pieces.
    name = sys.stdin.readline().rstrip("\r\n") if args.reference == ["-"] else " ".join(args.reference)
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))  # so the temporary folders go away
    # From a preset the gate costs more sound than it is worth, so there it is off unless asked for (D-623).
    gated = args.dc_gate or not (start is not None or args.no_dc_gate or args.soft_dc_gate)
    gates = (True, False) if args.compare_dc_gate else (gated,)
    folders = []
    try:
        for gate in gates:
            folder = run.fit_file(
                Path(name),
                style=args.style,
                note=args.note,
                tail_octave=args.tail_octave,
                play_notes=tuple(range(lowest, highest + 1)) if args.play_notes else None,
                bpm=args.bpm,
                start_preset=start,
                dc_gate=gate,
                dc_soft=args.soft_dc_gate,
                only=["start_preset"] if args.preset_only else None,
                budget=scaled(args.effort),
                seed=args.seed,
                workers=args.workers,
            )
            folders.append(folder)
            LOG.info("written to renders/fit/%s", folder.name)
    except run.UnusableReferenceError:
        LOG.error("unusable reference: unreadable, silent, not finite, or its channels cancel in mono")
        return 2
    except (result.NotPrivateError, LibraryWriteError):
        LOG.error("the result folder must be private and outside the library")
        return 2
    except Exception as exc:
        _log_failed_fit(type(exc))
        return 2
    if args.compare_dc_gate:
        reports = [json.loads((f / "report.json").read_text(encoding="utf-8")) for f in folders]
        LOG.info("%s", run.gate_cost(*reports))
    return 0


def main(argv: list[str] | None = None) -> int:
    """Run the CLI and return a process exit code."""
    parser = build_parser()
    args = parser.parse_args(argv)
    level = logging.DEBUG if args.verbose else logging.INFO
    logging.basicConfig(level=level, format="%(levelname)s %(message)s")
    if args.command == "info":
        root = library_root()
        LOG.info("library root configured: %s", "yes" if root else "no")
        return 0
    if args.command == "scan":
        return run_scan(args.workers)
    if args.command == "migrate":
        from kicklab.migrate import run_migrate

        return run_migrate(args.workers)
    if args.command == "classify":
        return run_classify()
    if args.command == "analyze":
        return run_analyze(args)
    if args.command == "embed":
        from kicklab.embed import run_embed

        return run_embed()
    if args.command == "targets":
        from kicklab.targets import run_targets

        return run_targets()
    if args.command == "report":
        from kicklab.analysis_report import run_report

        return run_report(plots=not args.no_plots)
    if args.command == "fit-reference":
        return run_fit_reference(args)
    if args.command == "fit-proof":
        return run_fit_proof(args)
    if args.command == "fetch-external":
        from kicklab.external import run_fetch

        return run_fetch()
    if args.command == "extract-mix":
        from kicklab.mixextract import run_extract

        return run_extract()
    if args.command in STUBS:
        LOG.error("%s: not implemented yet", args.command)
        return 2
    parser.print_help()
    return 0
