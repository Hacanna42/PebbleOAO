# SPDX-FileCopyrightText: 2026 PebbleOS contributors
# SPDX-License-Identifier: Apache-2.0
"""Typed reader and writer for Pebble v3 PBF bitmap fonts."""

from __future__ import annotations

import struct
from dataclasses import dataclass
from pathlib import Path

from PIL import Image

BUCKETS = 255


@dataclass(frozen=True)
class Glyph:
    width: int
    rows: int
    left: int
    top: int
    advance: int
    bits: tuple[int, ...]


def _decode_bits(bitmap: bytes, width: int, rows: int, rle: bool) -> tuple[int, tuple[int, ...]]:
    if not rle:
        return rows, tuple((bitmap[i // 8] >> (i % 8)) & 1 for i in range(width * rows))
    bits: list[int] = []
    for unit in range(rows):
        nibble = (bitmap[unit // 2] >> ((unit % 2) * 4)) & 15
        bits.extend([nibble >> 3] * ((nibble & 7) + 1))
    actual_rows = len(bits) // width if width else 0
    return actual_rows, tuple(bits[: width * actual_rows])


def read_font(path: Path) -> tuple[int, int, dict[int, Glyph]]:
    data = path.read_bytes()
    version, height, count, wildcard, buckets, cp_size, hdr_size, flags = struct.unpack_from(
        "<BBHHBBBB", data
    )
    if version != 3 or hdr_size != 10:
        raise ValueError(f"Unsupported PBF header in {path}: version={version}, hdr={hdr_size}")
    entry_fmt = "<" + ("H" if cp_size == 2 else "I") + ("H" if flags & 1 else "I")
    entry_size = struct.calcsize(entry_fmt)
    offsets_start = hdr_size + buckets * 4
    glyph_start = offsets_start + count * entry_size
    glyphs: dict[int, Glyph] = {}
    for bucket in range(buckets):
        _, size, offset = struct.unpack_from("<BBH", data, hdr_size + bucket * 4)
        for index in range(size):
            cp, offset_glyph = struct.unpack_from(
                entry_fmt, data, offsets_start + offset + index * entry_size
            )
            start = glyph_start + offset_glyph
            width, rows, left, top, advance = struct.unpack_from("<BBbbb", data, start)
            actual_rows, bits = _decode_bits(data[start + 5 :], width, rows, bool(flags & 2))
            glyphs[cp] = Glyph(width, actual_rows, left, top, advance, bits)
    return height, wildcard, glyphs


def _scale_and_trim(glyph: Glyph, scale: float) -> Glyph:
    w, h, left, top, adv = glyph.width, glyph.rows, glyph.left, glyph.top, glyph.advance
    bits: list[int] = list(glyph.bits)
    if scale != 1.0:
        if w and h:
            img = Image.new("L", (w, h))
            img.putdata(bits)
            w, h = round(w * scale), round(h * scale)
            bits = list(img.resize((w, h), Image.Resampling.NEAREST).getdata())
        left, top, adv = round(left * scale), round(top * scale), round(adv * scale)
    if not (w and h):
        return Glyph(0, 0, left, top, adv, ())
    img = Image.new("L", (w, h))
    img.putdata(bits)
    bounds = img.getbbox()
    if bounds is None:
        return Glyph(0, 0, left, top, adv, ())
    cropped = img.crop(bounds)
    cw, ch = cropped.size
    return Glyph(cw, ch, left + bounds[0], top + bounds[1], adv, tuple(cropped.getdata()))


def _pack_rle(shared: dict[bytes, int]) -> tuple[bytearray, dict[int, int]] | None:
    out = bytearray()
    offsets: dict[int, int] = {}
    for packed, offset in shared.items():
        width, rows = packed[:2]
        runs: list[list[int]] = []
        for i in range(width * rows):
            bit = (packed[5 + i // 8] >> (i % 8)) & 1
            if runs and runs[-1][0] == bit and runs[-1][1] < 8:
                runs[-1][1] += 1
            else:
                runs.append([bit, 1])
        if len(runs) > 255:
            return None
        offsets[offset] = len(out)
        out.extend(bytes([width, len(runs)]) + packed[2:5])
        encoded = bytearray((len(runs) + 1) // 2)
        for i, (bit, count) in enumerate(runs):
            encoded[i // 2] |= ((bit << 3) | (count - 1)) << ((i % 2) * 4)
        out.extend(encoded)
    return out, offsets


def write_font(
    path: Path, source_height: int, height: int, wildcard: int, glyphs: dict[int, Glyph]
) -> None:
    scale = height / source_height
    tables: list[list[tuple[int, int]]] = [[] for _ in range(BUCKETS)]
    glyph_data = bytearray()
    shared: dict[bytes, int] = {}
    for cp, raw in sorted(glyphs.items()):
        g = _scale_and_trim(raw, scale)
        bitmap = bytearray((len(g.bits) + 7) // 8)
        for i, bit in enumerate(g.bits):
            bitmap[i // 8] |= bit << (i % 8)
        packed = struct.pack("<BBbbb", g.width, g.rows, g.left, g.top, g.advance) + bytes(bitmap)
        offset = shared.setdefault(packed, len(glyph_data))
        if offset == len(glyph_data):
            glyph_data.extend(packed)
        tables[cp % BUCKETS].append((cp, offset))

    rle = _pack_rle(shared)
    compressed = rle is not None and len(rle[0]) < len(glyph_data)
    if compressed and rle is not None:
        glyph_data, rle_offsets = rle
        tables = [[(cp, rle_offsets[off]) for cp, off in entries] for entries in tables]

    flags = 2 if compressed else 0
    data = bytearray(
        struct.pack("<BBHHBBBB", 3, height, len(glyphs), wildcard, BUCKETS, 2, 10, flags)
    )
    offset = 0
    for bucket, entries in enumerate(tables):
        if len(entries) > 127:
            raise ValueError(f"Bucket {bucket} overflow ({len(entries)} > 127)")
        data.extend(struct.pack("<BBH", bucket, len(entries), offset))
        offset += len(entries) * 6
    for entries in tables:
        for cp, off in entries:
            data.extend(struct.pack("<HI", cp, off))
    path.write_bytes(data + glyph_data)
