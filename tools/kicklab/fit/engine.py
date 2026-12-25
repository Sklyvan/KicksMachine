"""Renders parameter sets through ``render_cli --batch`` at reference quality."""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

import numpy as np
import soundfile as sf

from kicklab.audio import SR
from kicklab.config import REPO_ROOT


def find_render_cli() -> Path | None:
    """``KM_RENDER_CLI_PATH``, else the newest build of this checkout, else ``None``."""
    env = os.environ.get("KM_RENDER_CLI_PATH", "").strip()
    if env:
        return Path(env) if Path(env).is_file() else None
    found = [p for n in ("render_cli", "render_cli.exe") for p in REPO_ROOT.glob(f"build*/render_cli/{n}")]
    return max((p for p in found if p.is_file()), key=lambda p: p.stat().st_mtime, default=None)


LANES_SINCE = 8  # the KM_DSP_VERSION with level lanes (P4-ENG-003)


def dsp_version() -> int:
    """``KM_DSP_VERSION`` of the built engine."""
    cli = find_render_cli()
    if cli is None:
        raise RuntimeError("render_cli is not built")
    run = subprocess.run([str(cli), "--dsp-version"], check=True, capture_output=True, text=True)
    return int(run.stdout)


def read_schema() -> dict:
    """The parameter schema of the built engine."""
    cli = find_render_cli()
    if cli is None:
        raise RuntimeError("render_cli is not built")
    with tempfile.TemporaryDirectory(prefix="kmfit_") as tmp:
        path = Path(tmp) / "schema.json"
        subprocess.run([str(cli), "--param-schema", str(path)], check=True, capture_output=True)
        return json.loads(path.read_text(encoding="utf-8"))


DC_LIMIT = 1e-3  # live DC after the first 100 ms, as the engine's own tests (tests/RenderInvariants.h)
DC_SKIP_SECONDS = 0.1
PLAY_NOTES = tuple(range(24, 48))  # the notes a kick is played at (D-585)


def dc_after_100ms(x: np.ndarray) -> float:
    """The DC of a kick after its first 100 ms: a Blackman-Harris weighted mean, without its sign."""
    y = np.asarray(x, dtype=np.float64)[round(DC_SKIP_SECONDS * SR) :]
    if len(y) < 8:
        return 0.0
    t = 2 * np.pi * np.arange(len(y)) / (len(y) - 1)
    w = 0.35875 - 0.48829 * np.cos(t) + 0.14128 * np.cos(2 * t) - 0.01168 * np.cos(3 * t)
    return float(abs(np.sum(w * y) / np.sum(w)))


def dc_share(x: np.ndarray) -> float:
    """The DC of a kick as a share of ``DC_LIMIT``; infinite where nothing was rendered."""
    return dc_after_100ms(x) / DC_LIMIT if len(x) and np.isfinite(x).all() else np.inf


class Engine:
    """One ``render_cli`` with its own temporary folder; use it as a context manager or call ``close``."""

    def __init__(self, note: int, bpm: float = 160.0, tmp_root: Path | None = None) -> None:
        """``tmp_root``: a folder of the caller, who then also removes what a killed process leaves."""
        cli = find_render_cli()
        if cli is None:
            raise RuntimeError("render_cli is not built")
        self._cli = cli
        self._tmp = Path(tempfile.mkdtemp(prefix="kmfit_", dir=tmp_root))
        self._defaults: dict[str, object] = {"quality": "reference", "bpm": bpm, "sample_rate": SR}
        self._note = note

    def __enter__(self) -> Engine:
        return self

    def __exit__(self, *_: object) -> None:
        self.close()

    def close(self) -> None:
        """Delete the temporary folder."""
        shutil.rmtree(self._tmp, ignore_errors=True)

    def live(self, values: dict, notes: tuple[int, ...] = PLAY_NOTES) -> list[np.ndarray]:
        """Live playback per note, as long as the kick: silence after it would hide its DC."""
        length = values.get("voice.length")
        if length is None:
            length = next(p["default"] for p in read_schema()["params"] if p["key"] == "voice.length")
        extra = [{"note": n, "quality": "live", "seconds": float(length)} for n in notes]
        return self.render([values] * len(notes), extra=extra)

    def live_dc(self, values: dict, notes: tuple[int, ...] = PLAY_NOTES) -> list[float]:
        """The DC of live playback per note, see :func:`dc_share`."""
        return [dc_share(x) for x in self.live(values, notes)]

    def render(
        self,
        batch: list[dict],
        macros: list[list] | None = None,
        extra: list[dict] | None = None,
        stereo: bool = False,
    ) -> list[np.ndarray]:
        """Renders, mono unless ``stereo``, in order; an entry the engine refuses comes back empty.
        ``extra``: more render settings per entry.

        ``macros``: per entry, for existing presets. Without them the document says so itself: a file
        with no ``macros`` key gets the template of its style, which overwrites parameters.
        ``stereo``: frames by two channels, left and right with the width of the parameters.
        """
        entries = []
        for i, values in enumerate(batch):
            doc = {
                "format": "kicksmachine.preset",
                "schema_version": 3,
                "metadata": {"name": "Fit", "style": "raw", "family": "rawstyle", "verified": False},
                "macros": macros[i] if macros else [],
                "params": values,
            }
            (self._tmp / f"p{i}.json").write_text(json.dumps(doc), encoding="utf-8")
            out = self._tmp / f"r{i}.wav"
            out.unlink(missing_ok=True)
            entry = {"preset": f"p{i}.json", "out": f"r{i}.wav", "note": self._note}
            entries.append({**entry, **(extra[i] if extra else {})})
        batch_doc = {
            "format": "kicksmachine.render_batch",
            "version": 1,
            "defaults": {**self._defaults, "stereo": True} if stereo else self._defaults,
            "entries": entries,
        }
        (self._tmp / "list.json").write_text(json.dumps(batch_doc), encoding="utf-8")
        run = subprocess.run(
            [str(self._cli), "--batch", str(self._tmp / "list.json")],
            capture_output=True,
            text=True,
            check=False,
        )
        if run.returncode not in (0, 1):
            raise RuntimeError(f"render_cli refused the batch: {run.stderr.strip()[:300]}")
        renders = []
        for i in range(len(batch)):
            path = self._tmp / f"r{i}.wav"
            renders.append(sf.read(path)[0] if path.is_file() else np.zeros(0))
        return renders
