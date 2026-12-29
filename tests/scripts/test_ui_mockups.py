"""P7-UI-003: the six mockups in docs/img/ui: names, sizes, no text inside the files."""

from __future__ import annotations

import struct
from pathlib import Path

import pytest

FOLDER = Path(__file__).resolve().parents[2] / "docs" / "img" / "ui"
STATES = ("kick_playing", "block_panel", "preset_browser")
SIZES = {100: (960, 620), 200: (1920, 1240)}
SIGNATURE = b"\x89PNG\r\n\x1a\n"
# Anything else (tEXt, iTXt, zTXt, eXIf, tIME) could carry a path or a name.
ALLOWED = {b"IHDR", b"PLTE", b"tRNS", b"gAMA", b"cHRM", b"sRGB", b"pHYs", b"sBIT"}
ALLOWED |= {b"bKGD", b"IDAT", b"IEND"}


def chunks(data: bytes) -> list[tuple[bytes, bytes]]:
    assert data.startswith(SIGNATURE), "not a PNG"
    found, at = [], len(SIGNATURE)
    while at < len(data):
        (length,) = struct.unpack(">I", data[at : at + 4])
        found.append((data[at + 4 : at + 8], data[at + 8 : at + 8 + length]))
        at += 12 + length
    assert at == len(data) and found[-1][0] == b"IEND", "cut, or data behind the end"
    return found


def test_exactly_the_six_mockups_exist() -> None:
    assert {p.name for p in FOLDER.glob("*.png")} == {
        f"{state}_{scale}.png" for state in STATES for scale in SIZES
    }


@pytest.mark.parametrize("scale", SIZES)
@pytest.mark.parametrize("state", STATES)
def test_size_and_no_text(state: str, scale: int) -> None:
    parts = chunks((FOLDER / f"{state}_{scale}.png").read_bytes())
    assert struct.unpack(">II", parts[0][1][:8]) == SIZES[scale]
    assert {kind for kind, _ in parts} <= ALLOWED


def test_a_text_chunk_or_a_tail_would_be_found() -> None:
    data = (FOLDER / "kick_playing_100.png").read_bytes()
    text = struct.pack(">I", 3) + b"tEXt" + b"a\0b" + bytes(4)
    planted = data[:33] + text + data[33:]
    assert not {kind for kind, _ in chunks(planted)} <= ALLOWED
    with pytest.raises((AssertionError, struct.error)):
        chunks(data + b"tail of the file")
