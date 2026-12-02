"""Command line entry point: ``kicklab <command>``.

Commands are added per phase: scan, classify (P2 / BRIEF 3), analyze, targets (BRIEF 5),
fit (BRIEF 7), report.
"""

from __future__ import annotations

import argparse
import logging

from kicklab import __version__
from kicklab.config import library_root

LOG = logging.getLogger("kicklab")


def build_parser() -> argparse.ArgumentParser:
    """Create the top-level argument parser."""
    parser = argparse.ArgumentParser(prog="kicklab", description=__doc__)
    parser.add_argument("--version", action="version", version=f"kicklab {__version__}")
    parser.add_argument("-v", "--verbose", action="store_true", help="debug logging")
    sub = parser.add_subparsers(dest="command")
    sub.add_parser("info", help="show configuration (library root is private and never committed)")
    return parser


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
    parser.print_help()
    return 0
