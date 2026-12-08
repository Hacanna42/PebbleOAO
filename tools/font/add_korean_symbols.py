#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Add the KS X 1001 special-character rows without replacing existing glyphs."""

from __future__ import annotations

import argparse
import contextlib
import hashlib
import json
from pathlib import Path

from fontTools.ttLib import TTFont
from pbf import Glyph, read_font, write_font
from PIL import Image, ImageDraw, ImageFont


def codepoints() -> list[int]:
    result = {0x25EF}
    for row in range(0xA1, 0xAD):
        for col in range(0xA1, 0xFF):
            with contextlib.suppress(UnicodeDecodeError):
                result.add(ord(bytes([row, col]).decode("euc_kr")))
    return sorted(result)


def _raster_symbol(
    cp: int, font: ImageFont.FreeTypeFont, target_h: int, target_y: int
) -> Glyph:
    ref = font.getbbox("한", anchor="ls")
    scale = target_h / (ref[3] - ref[1])
    box = font.getbbox(chr(cp), anchor="ls")
    w, h = int(box[2] - box[0]), int(box[3] - box[1])
    advance = max(1, round(font.getlength(chr(cp)) * scale))
    if not (w and h):
        return Glyph(0, 0, 0, 0, advance, ())
    im = Image.new("L", (w, h))
    ImageDraw.Draw(im).text((-box[0], -box[1]), chr(cp), font=font, fill=255, anchor="ls")
    resized = im.resize(
        (max(1, round(w * scale)), max(1, round(h * scale))), Image.Resampling.BOX
    ).point(lambda p: 255 if p else 0)
    rw, rh = resized.size
    left = round(box[0] * scale)
    top = target_y + round((box[1] - ref[1]) * scale)
    bits = tuple(int(bool(x)) for x in resized.getdata())
    return Glyph(rw, rh, left, top, max(advance, left + rw), bits)


def add_symbols(
    glyphs: dict[int, Glyph], source: Path, fallback: Path | None = None
) -> list[int]:
    cmap: dict[int, str] = TTFont(source).getBestCmap() or {}
    fallback_cmap: dict[int, str] = (TTFont(fallback).getBestCmap() or {}) if fallback else {}
    primary_font = ImageFont.truetype(str(source), 32 if fallback else 16)
    fallback_font = ImageFont.truetype(str(fallback), 16) if fallback else None
    han = glyphs[ord("한")]
    added: list[int] = []
    for cp in codepoints():
        if cp in glyphs:
            continue
        if cp in cmap:
            font = primary_font
        elif cp in fallback_cmap and fallback_font is not None:
            font = fallback_font
        else:
            raise ValueError(f"Missing source glyph U+{cp:04X}")
        glyphs[cp] = _raster_symbol(cp, font, han.rows, han.top)
        added.append(cp)
    return added


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--source", type=Path, required=True)
    args = parser.parse_args()
    records: list[dict[str, object]] = []
    summary: list[tuple[str, int, int]] = []
    for path in sorted(args.directory.glob("*.pbf")):
        height, wildcard, glyphs = read_font(path)
        if ord("한") not in glyphs:
            continue
        added = add_symbols(glyphs, args.source)
        write_font(path, height, height, wildcard, glyphs)
        size = path.stat().st_size
        records.append(
            {
                "file": path.name,
                "added": [f"U+{cp:04X}" for cp in added],
                "glyphs": len(glyphs),
                "bytes": size,
                "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
            }
        )
        summary.append((path.name, len(added), size))
    report = {
        "source": args.source.name,
        "source_sha256": hashlib.sha256(args.source.read_bytes()).hexdigest(),
        "codepoints": [f"U+{cp:04X}" for cp in codepoints()],
        "fonts": records,
    }
    (args.directory / "symbols-manifest.json").write_text(json.dumps(report, indent=2) + "\n")
    print(summary)


if __name__ == "__main__":
    main()
