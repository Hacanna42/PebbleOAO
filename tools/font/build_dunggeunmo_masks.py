# SPDX-FileCopyrightText: 2026 PebbleOS contributors
# SPDX-License-Identifier: Apache-2.0
"""Build line-repeat masks that enlarge the 16px DungGeunMo strike."""

from __future__ import annotations

import argparse
from collections import defaultdict
from pathlib import Path
from struct import Struct

MAGIC = b"DG02"
MASK_MAGIC = b"DM02"
NATIVE = 16
HEADER = Struct("<BBbbb")
RECORD_SIZE = HEADER.size + NATIVE * NATIVE // 8
MASKS = Struct("<HH")
# Enlarged thickness for 1px and 2px strokes, the same on both axes.
STROKE_WIDTHS = {1: 2, 2: 3}


def round_scale(value: int, target: int) -> int:
    rounded = (abs(value) * target + NATIVE // 2) // NATIVE
    return -rounded if value < 0 else rounded


def stroke_ends(lines: list[list[int]]) -> dict[int, list[int]]:
    """Map the last line of each 1px or 2px stroke to the stroke widths ending there."""
    ends: dict[int, list[int]] = defaultdict(list)
    for line in lines:
        start = None
        for i, value in enumerate([*line, 0]):
            if value and start is None:
                start = i
            elif not value and start is not None:
                if i - start <= 2:
                    ends[i - 1].append(i - start)
                start = None
    return ends


def repeat_mask(n: int, target: int, ends: dict[int, list[int]]) -> int:
    """Pick the lines to draw twice.

    Strokes keep the widths in STROKE_WIDTHS where possible; ties go to the
    layout closest to exact scaling.
    """
    if not n or target == n:
        return 0
    if target == 2 * n:
        return (1 << n) - 1
    # State: (lines drawn, last line repeated) -> (misses, max error, mask).
    states: dict[tuple[int, int], tuple[int, int, int]] = {(0, 0): (0, 0, 0)}
    for pos in range(n):
        remaining = n - pos - 1
        following: dict[tuple[int, int], tuple[int, int, int]] = {}
        for (used, repeated), (misses, error, mask) in states.items():
            for count in (1, 2):
                end = used + count
                if not (end + remaining <= target <= end + 2 * remaining):
                    continue
                miss = misses
                for width in ends.get(pos, ()):
                    drawn = count if width == 1 else repeated + count
                    miss += drawn != STROKE_WIDTHS[width]
                candidate = (
                    miss,
                    max(error, abs(end * n - (pos + 1) * target)),
                    mask | ((count - 1) << pos),
                )
                key = (end, count)
                previous = following.get(key)
                if previous is None or candidate[:2] < previous[:2]:
                    following[key] = candidate
        states = following
    finals = [value for (used, _), value in states.items() if used == target]
    if not finals:
        raise ValueError(f"Cannot repeat {n} lines into {target}")
    return min(finals, key=lambda value: value[:2])[2]


def build_masks(strike: bytes, target: int) -> bytes:
    if strike[:4] != MAGIC or (len(strike) - 4) % RECORD_SIZE:
        raise ValueError("Unexpected DungGeunMo strike")
    if not NATIVE <= target <= 2 * NATIVE:
        raise ValueError("Target size must be between 16 and 32")
    out = bytearray(MASK_MAGIC)
    for offset in range(4, len(strike), RECORD_SIZE):
        width, height, left, _, _ = HEADER.unpack_from(strike, offset)
        if not width:
            out.extend(MASKS.pack(0, 0))
            continue
        bits = int.from_bytes(
            strike[offset + HEADER.size : offset + RECORD_SIZE], "little"
        )
        rows = [
            [(bits >> (y * width + x)) & 1 for x in range(width)] for y in range(height)
        ]
        cols = [list(col) for col in zip(*rows)]
        scaled_width = round_scale(left + width, target) - round_scale(left, target)
        scaled_height = round_scale(height, target)
        out.extend(
            MASKS.pack(
                repeat_mask(width, scaled_width, stroke_ends(rows)),
                repeat_mask(height, scaled_height, stroke_ends(cols)),
            )
        )
    return bytes(out)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("strike", type=Path, help="DUNGGEUNMO_FULL_16.glyphs")
    parser.add_argument("size", type=int, help="Target Hangul cell size in pixels")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    masks = build_masks(args.strike.read_bytes(), args.size)
    with args.output.open("xb") as output:
        output.write(masks)


if __name__ == "__main__":
    main()
