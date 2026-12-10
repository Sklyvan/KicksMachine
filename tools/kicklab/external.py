"""``kicklab fetch-external``: download private song sources for styles without library kicks.

The source list lives only in the git-ignored ``external_sources.yaml`` of the private directory::

    sources:
      - style: <style>
        url: <video or playlist url>
        items: "1,2,4"        # optional playlist item selection

Audio goes to ``<private>/external/ext_<style>_<n>.flac`` (anonymised names). Titles, artists and
uploaders are written only to the private manifest and to the private denylist extras, so the
privacy scan blocks them in committed files. Download problems are logged and never retried with
cookies or credentials.
"""

from __future__ import annotations

import json
import logging
from pathlib import Path
from typing import Any

import yaml

from kicklab.config import private_dir

LOG = logging.getLogger("kicklab.external")

SOURCES_FILE = "external_sources.yaml"
EXTERNAL_DIR = "external"
MANIFEST = "manifest.json"
DENYLIST_EXTRA = "privacy_denylist_extra.txt"
DENYLIST = "privacy_denylist.txt"
META_FIELDS = ("title", "uploader", "channel", "artist", "creator", "track", "album")
MIN_DENY_LEN = 4


def external_dir(private: Path | None = None) -> Path:
    """Directory of downloaded private audio."""
    return (private or private_dir()) / EXTERNAL_DIR


def load_manifest(private: Path | None = None) -> list[dict[str, Any]]:
    """Entries of downloaded files (private metadata)."""
    path = external_dir(private) / MANIFEST
    return json.loads(path.read_text(encoding="utf-8")) if path.is_file() else []


def deny_names(meta: dict[str, Any]) -> list[str]:
    """Names from a download's metadata that must never appear in committed files."""
    out = []
    for field in META_FIELDS:
        value = meta.get(field)
        for part in str(value).split(",") if value else []:
            part = part.strip()
            if len(part) >= MIN_DENY_LEN:
                out.append(part)
    return out


def add_to_denylist(names: list[str], private: Path) -> None:
    """Append names to the extras file (kept across ``kicklab scan``) and to the live denylist."""
    for fname in (DENYLIST_EXTRA, DENYLIST):
        path = private / fname
        have = set(path.read_text(encoding="utf-8").splitlines()) if path.is_file() else set()
        new = [n for n in dict.fromkeys(names) if n not in have]
        if new:
            with path.open("a", encoding="utf-8") as fh:
                fh.write("".join(f"{n}\n" for n in new))


def _entries(url: str, items: str | None) -> list[dict[str, Any]]:
    import yt_dlp

    opts = {"quiet": True, "no_warnings": True, "extract_flat": "in_playlist", "skip_download": True}
    if items:
        opts["playlist_items"] = items
    with yt_dlp.YoutubeDL(opts) as ydl:
        info = ydl.extract_info(url, download=False)
    if info.get("_type") == "playlist":
        return [e for e in info.get("entries") or [] if e]
    return [info]


def _download(url: str, stem: str, out_dir: Path) -> dict[str, Any]:
    import imageio_ffmpeg
    import yt_dlp

    opts = {
        "quiet": True,
        "no_warnings": True,
        "noplaylist": True,
        "noprogress": True,
        "format": "bestaudio/best",
        "outtmpl": str(out_dir / f"{stem}.%(ext)s"),
        "ffmpeg_location": imageio_ffmpeg.get_ffmpeg_exe(),
        "postprocessors": [{"key": "FFmpegExtractAudio", "preferredcodec": "flac"}],
    }
    with yt_dlp.YoutubeDL(opts) as ydl:
        return ydl.extract_info(url, download=True)


def run_fetch() -> int:
    """Download every source not yet in the manifest; returns 0 even if some downloads failed."""
    private = private_dir()
    src = private / SOURCES_FILE
    if not src.is_file():
        LOG.error("no %s in the private directory", SOURCES_FILE)
        return 2
    out_dir = external_dir(private)
    out_dir.mkdir(parents=True, exist_ok=True)
    manifest = load_manifest(private)
    done = {m["source_url"] for m in manifest}
    counters: dict[str, int] = {}
    for m in manifest:
        counters[m["style"]] = max(counters.get(m["style"], 0), m["n"])
    failed = 0
    for spec in yaml.safe_load(src.read_text(encoding="utf-8"))["sources"]:
        style = spec["style"]
        try:
            entries = _entries(spec["url"], spec.get("items"))
        except Exception as exc:
            LOG.warning("listing failed for a %s source: %s", style, type(exc).__name__)
            failed += 1
            continue
        for entry in entries:
            url = entry.get("webpage_url") or entry.get("url")
            if not url or url in done:
                continue
            n = counters.get(style, 0) + 1
            stem = f"ext_{style}_{n}"
            try:
                info = _download(url, stem, out_dir)
            except Exception as exc:
                LOG.warning("download failed (%s): %s", stem, type(exc).__name__)
                failed += 1
                continue
            counters[style] = n
            meta = {f: info.get(f) for f in META_FIELDS}
            manifest.append(
                {
                    "file": f"{stem}.flac",
                    "style": style,
                    "n": n,
                    "source_url": url,
                    "duration": info.get("duration"),
                }
                | meta
            )
            add_to_denylist(deny_names(meta), private)
            (out_dir / MANIFEST).write_text(json.dumps(manifest, indent=1), encoding="utf-8")
            LOG.info("downloaded %s", stem)
    LOG.info("%d files in the manifest, %d failures", len(manifest), failed)
    return 0
