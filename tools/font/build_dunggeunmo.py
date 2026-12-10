# SPDX-FileCopyrightText: 2026 PebbleOS contributors
# SPDX-License-Identifier: Apache-2.0
"""Build the shared 16px DungGeunMo strike for Hangul, Latin and punctuation."""

from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
from struct import Struct

import freetype

DUNGGEUNMO_SHA256 = "3f184d949149f2e7e6a853593e25161fb1d3b6d3708ebf79ce78600788fdea30"
JAMO = range(0x3131, 0x318F)
SYLLABLES = range(0xAC00, 0xD7A4)
FILLER = 0x3164
# Latin and punctuation follow the syllables; keep in sync with text_resources.c.
EXTRA = (
    range(0x0020, 0x007F),
    range(0x00A0, 0x0100),
    range(0x2010, 0x2028),
    range(0x2030, 0x203F),
    range(0x20A0, 0x20B7),
    range(0x2100, 0x210B),
    range(0x210C, 0x2110),
    range(0x2115, 0x2118),
    range(0x2119, 0x211B),
    range(0x211D, 0x211F),
    range(0x2120, 0x2123),
    range(0x2124, 0x2126),
    range(0x212A, 0x212D),
    range(0x212E, 0x2130),
    range(0x2132, 0x2133),
    range(0x2134, 0x213A),
    range(0x213B, 0x213C),
    range(0x213D, 0x214C),
    range(0x214E, 0x214F),
    range(0x2160, 0x2167),
    range(0x2168, 0x2172),
    range(0x2173, 0x2176),
    range(0x2178, 0x217B),
    range(0x217C, 0x2184),
    range(0x2190, 0x21B9),
    range(0x21BC, 0x21CD),
    range(0x21E0, 0x21E4),
    range(0x2202, 0x2203),
    range(0x2206, 0x2208),
    range(0x2211, 0x2213),
    range(0x2219, 0x221B),
    range(0x221E, 0x221F),
    range(0x2229, 0x222A),
    range(0x2243, 0x2244),
    range(0x2248, 0x2249),
    range(0x2260, 0x2262),
    range(0x2264, 0x2266),
    range(0x2488, 0x249C),
    range(0x24B6, 0x24EA),
    range(0x2500, 0x2580),
    range(0x25A0, 0x25A1),
    range(0x25A4, 0x25AE),
    range(0x25C9, 0x25D9),
    range(0x25E4, 0x25E6),
    range(0x2600, 0x2672),
    range(0x267F, 0x2680),
    range(0x2756, 0x2757),
    range(0x275B, 0x275F),
    range(0x2764, 0x2765),
    range(0x3002, 0x3003),
    range(0x3008, 0x3010),
    range(0x3030, 0x3031),
    range(0xFF10, 0xFF1A),
    range(0xFF5E, 0xFF5F),
)
STRIKE_SIZE = 16
BITMAP_BYTES = STRIKE_SIZE * STRIKE_SIZE // 8
HEADER = Struct("<BBbbb")


def read_bitmap(face: freetype.Face, codepoint: int) -> bytes:
    face.load_char(
        codepoint,
        freetype.FT_LOAD_RENDER
        | freetype.FT_LOAD_MONOCHROME
        | freetype.FT_LOAD_NO_HINTING,
    )
    glyph = face.glyph
    bitmap = glyph.bitmap
    if bitmap.pixel_mode != freetype.FT_PIXEL_MODE_MONO:
        raise ValueError(f"Expected a monochrome bitmap for U+{codepoint:04X}")
    buffer = bytes(bitmap.buffer)
    ink = [
        (x, y)
        for y in range(bitmap.rows)
        for x in range(bitmap.width)
        if buffer[y * bitmap.pitch + x // 8] & (0x80 >> (x % 8))
    ]
    advance = (glyph.advance.x + 32) // 64
    if not ink:
        return HEADER.pack(0, 0, 0, 0, advance) + bytes(BITMAP_BYTES)
    x0 = min(x for x, _ in ink)
    y0 = min(y for _, y in ink)
    width = max(x for x, _ in ink) - x0 + 1
    height = max(y for _, y in ink) - y0 + 1
    if width > STRIKE_SIZE or height > STRIKE_SIZE:
        raise ValueError(f"U+{codepoint:04X} exceeds the {STRIKE_SIZE}px cell")
    bits = sum(1 << ((y - y0) * width + x - x0) for x, y in ink)
    return HEADER.pack(
        width, height, glyph.bitmap_left + x0, y0 - glyph.bitmap_top, advance
    ) + (bits.to_bytes(BITMAP_BYTES, "little"))


def build_strike(font: bytes) -> bytes:
    if hashlib.sha256(font).hexdigest() != DUNGGEUNMO_SHA256:
        raise ValueError("Unexpected DungGeunMo 1.3 TTF SHA-256")
    face = freetype.Face.from_bytes(font)
    # Outlines sit on a 10-unit grid in a 160-unit em, so 16px is pixel exact.
    if face.units_per_EM != 160:
        raise ValueError("Expected a 160-unit em")
    face.set_pixel_sizes(0, STRIKE_SIZE)
    records = bytearray(b"DG02")
    for codepoint in (*JAMO, *SYLLABLES, *(cp for block in EXTRA for cp in block)):
        if codepoint == FILLER:
            record = HEADER.pack(0, 0, 0, 0, STRIKE_SIZE) + bytes(BITMAP_BYTES)
        elif face.get_char_index(codepoint):
            record = read_bitmap(face, codepoint)
        else:
            raise ValueError(f"DungGeunMo lacks U+{codepoint:04X}")
        records.extend(record)
    return bytes(records)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "font", type=Path, help="DungGeunMo.ttf from DungGeunMo TTF.zip"
    )
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    strike = build_strike(args.font.read_bytes())
    with args.output.open("xb") as output:
        output.write(strike)


if __name__ == "__main__":
    main()
