#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 PebbleOS contributors
# SPDX-License-Identifier: Apache-2.0
"""Subset TUMBLED v1.3 release PBFs for the Time 2 resource bank."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path

from add_korean_symbols import add_symbols
from pbf import Glyph, read_font, write_font
from PIL import Image, ImageChops, ImageDraw, ImageFont

VARIANTS: tuple[tuple[int, str], ...] = (
    (14, ""),
    (18, ""),
    (18, "_BOLD"),
    (24, "_BOLD"),
    (28, ""),
    (36, ""),
)


def add_jamo(glyphs: dict[int, Glyph], height: int, suffix: str, source: Path) -> None:
    """Fill TUMBLED's missing compatibility jamo from its Korean font family."""
    font_size = 12 if height == 14 else 15
    font = ImageFont.truetype(str(source), font_size)

    def raster(char: str) -> tuple[Image.Image, tuple[int, int, int, int] | None]:
        canvas = Image.new("1", (font_size * 2, font_size * 2))
        ImageDraw.Draw(canvas).text((0, 0), char, font=font, fill=1)
        return canvas, canvas.getbbox()

    _, reference = raster("한")
    if reference is None:
        raise ValueError("Reference Hangul glyph rendered empty")
    han = glyphs[ord("한")]
    scale = han.rows / (reference[3] - reference[1])
    for cp in range(0x3131, 0x318F):
        canvas, bbox = raster(chr(cp))
        if bbox is None:
            glyphs[cp] = Glyph(0, 0, 0, 0, han.advance, ())
            continue
        cropped = canvas.crop(bbox)
        width, rows = round(cropped.size[0] * scale), round(cropped.size[1] * scale)
        img = cropped.resize((width, rows), Image.Resampling.NEAREST)
        if suffix == "_BOLD":
            orig = Image.new("1", (width + 1, rows))
            shifted = Image.new("1", (width + 1, rows))
            orig.paste(img, (0, 0))
            shifted.paste(img, (1, 0))
            img = ImageChops.lighter(orig, shifted)
            width += 1
        left = han.left + max(0, (han.width - width) // 2)
        top = han.top + round((bbox[1] - reference[1]) * scale)
        bits = tuple(int(bool(px)) for px in img.getdata())
        glyphs[cp] = Glyph(width, rows, left, top, max(han.advance, left + width), bits)


def _sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--jamo-source", type=Path, required=True)
    parser.add_argument("--large-symbol-source", type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    records: list[dict[str, object]] = []
    total_bytes = 0
    for height, suffix in VARIANTS:
        source = args.source / f"TUMBLED_{min(height, 28)}{suffix}.pbf"
        original_height, wildcard, glyphs = read_font(source)
        glyphs = {
            cp: g for cp, g in glyphs.items() if cp < 0x3400 or 0xAC00 <= cp <= 0xD7A3
        }
        jamo_source = args.jamo_source / f"Galmuri{11 if height == 14 else 14}.ttf"
        if height >= 28:
            jamo_source = args.large_symbol_source
            for cp in range(0x3131, 0x318F):
                glyphs.pop(cp, None)
            glyphs[0x3164] = Glyph(0, 0, 0, 0, glyphs[ord("한")].advance, ())
        else:
            add_jamo(glyphs, min(height, 28), suffix, jamo_source)
        symbol_source = (
            args.large_symbol_source if height >= 28 else args.jamo_source / "Galmuri11.ttf"
        )
        symbol_fallback = args.jamo_source / "Galmuri11.ttf" if height >= 28 else None
        added_symbols = add_symbols(glyphs, symbol_source, symbol_fallback)
        output = args.output / f"MARIE_TUMBLED_{height}{suffix}.pbf"
        write_font(output, original_height, height, wildcard, glyphs)
        size = output.stat().st_size
        total_bytes += size
        records.append(
            {
                "file": output.name,
                "added_symbols": [
                    f"U+{cp:04X}" for cp in added_symbols if not 0x3131 <= cp <= 0x318E
                ],
                "symbol_source": symbol_source.name,
                "symbol_source_sha256": _sha256(symbol_source),
                "source": source.name,
                "source_sha256": _sha256(source),
                "jamo_source": jamo_source.name,
                "jamo_source_sha256": _sha256(jamo_source),
                "sha256": _sha256(output),
                "glyphs": len(glyphs),
                "bytes": size,
            }
        )
    (args.output / "manifest.json").write_text(json.dumps(records, indent=2) + "\n")
    print(f"Generated {len(records)} fonts: {total_bytes} bytes")


if __name__ == "__main__":
    main()
