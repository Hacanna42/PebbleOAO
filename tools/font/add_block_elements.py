#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 PebbleOS contributors
# SPDX-License-Identifier: Apache-2.0
"""Draw Block Elements (U+2580-U+259F) pixel by pixel into TUMBLED fonts."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path

from pbf import Glyph, read_font, write_font

FIRST, LAST = 0x2580, 0x259F
QUADRANTS: dict[int, tuple[int, int, int, int]] = {
    0x2596: (0, 0, 1, 0),
    0x2597: (0, 0, 0, 1),
    0x2598: (1, 0, 0, 0),
    0x2599: (1, 0, 1, 1),
    0x259A: (1, 0, 0, 1),
    0x259B: (1, 1, 1, 0),
    0x259C: (1, 1, 0, 1),
    0x259D: (0, 1, 0, 0),
    0x259E: (0, 1, 1, 0),
    0x259F: (0, 1, 1, 1),
}


def _shade(x: int, y: int, cp: int) -> bool:
    if cp == 0x2591:
        return x % 2 == 0 and y % 2 == 0
    if cp == 0x2592:
        return (x + y) % 2 == 0
    return not (x % 2 == 1 and y % 2 == 1)


def block_pixel(cp: int, x: int, y: int, w: int, h: int) -> bool:
    if cp in QUADRANTS:
        ul, ur, ll, lr = QUADRANTS[cp]
        return bool((ul if x < w // 2 else ur) if y < h // 2 else (ll if x < w // 2 else lr))
    if 0x2591 <= cp <= 0x2593:
        return _shade(x, y, cp)
    if 0x2581 <= cp <= 0x2588:
        return y >= h - round(h * (cp - 0x2580) / 8)
    if 0x2589 <= cp <= 0x258F:
        return x < max(1, round(w * (0x2590 - cp) / 8))
    specials = {
        0x2580: y < h // 2,
        0x2590: x >= w // 2,
        0x2594: y < max(1, round(h / 8)),
        0x2595: x >= w - max(1, round(w / 8)),
    }
    return specials[cp]


def add_blocks(glyphs: dict[int, Glyph]) -> list[int]:
    han = glyphs[ord("한")]
    w = max(2, round(han.rows / 2))
    w += w % 2
    h = han.rows
    added: list[int] = []
    for cp in range(FIRST, LAST + 1):
        if cp in glyphs:
            continue
        bits = tuple(int(block_pixel(cp, x, y, w, h)) for y in range(h) for x in range(w))
        glyphs[cp] = Glyph(w, h, 0, han.top, w, bits)
        added.append(cp)
    return added


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    manifest_path = args.directory / "manifest.json"
    manifest: list[dict[str, object]] = json.loads(manifest_path.read_text())
    by_file = {str(entry["file"]): entry for entry in manifest}
    for path in sorted(args.directory.glob("MARIE_TUMBLED_*.pbf")):
        height, wildcard, glyphs = read_font(path)
        added = add_blocks(glyphs)
        if not added:
            continue
        write_font(path, height, height, wildcard, glyphs)
        entry = by_file[path.name]
        entry["added_block_elements"] = [f"U+{cp:04X}" for cp in added]
        entry["sha256"] = hashlib.sha256(path.read_bytes()).hexdigest()
        print(path.name, len(added), path.stat().st_size)
    manifest_path.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    main()
