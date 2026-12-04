"""Command line entry point: ``kicklab <command>``.

Commands are added per phase: scan, classify (P2 / BRIEF 3), analyze, targets (BRIEF 5),
fit (BRIEF 7), report.
"""

from __future__ import annotations

import argparse
import json
import logging
import time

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
    "analyze": "measure per-file audio features (BRIEF 5)",
    "targets": "aggregate anonymised per-style targets (BRIEF 5)",
    "fit": "fit synthesizer presets to the targets (BRIEF 7)",
    "report": "write the public analysis report",
}


def build_parser() -> argparse.ArgumentParser:
    """Create the top-level argument parser."""
    parser = argparse.ArgumentParser(prog="kicklab", description=__doc__)
    parser.add_argument("--version", action="version", version=f"kicklab {__version__}")
    parser.add_argument("-v", "--verbose", action="store_true", help="debug logging")
    sub = parser.add_subparsers(dest="command")
    sub.add_parser("info", help="show configuration (library root is private and never committed)")
    scan = sub.add_parser("scan", help="scan the library (read-only), cache to data/private/scan.parquet")
    scan.add_argument("--workers", type=int, default=16, help="I/O threads")
    sub.add_parser("classify", help="classify scanned files by name and write the private report")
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
    from kicklab.anon import build_denylist, id_map, load_or_create_salt, write_denylist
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
    id_map(result.table["relpath"], salt).to_parquet(ensure_writable(private / "id_map.parquet"), index=False)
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
    from kicklab.anon import load_or_create_salt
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
    frame = classify_library(pd.read_parquet(scan_path), rules, load_or_create_salt(private))
    frame.to_parquet(ensure_writable(private / "classified.parquet"), index=False)
    other_path = private / "scan_other_files.json"
    other = json.loads(other_path.read_text(encoding="utf-8")) if other_path.is_file() else {}
    docs = private_docs_dir()
    docs.mkdir(parents=True, exist_ok=True)
    report = build_report(frame, other, sorted(rules.specificity, key=lambda n: (rules.family[n], n)))
    ensure_writable(docs / "01_library_report.md").write_text(report, encoding="utf-8")
    LOG.info("wrote classified.parquet and the private report")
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
    if args.command == "classify":
        return run_classify()
    if args.command in STUBS:
        LOG.error("%s: not implemented yet", args.command)
        return 2
    parser.print_help()
    return 0
