# SPDX-FileCopyrightText: 2026 PebbleOS contributors
# SPDX-License-Identifier: Apache-2.0
"""Build line-repeat masks that enlarge the 16px DungGeunMo strike."""

from __future__ import annotations

import argparse
from pathlib import Path
from struct import Struct

MAGIC = b"DG02"
MASK_MAGIC = b"DM02"
NATIVE = 16
HEADER = Struct("<BBbbb")
RECORD_SIZE = HEADER.size + NATIVE * NATIVE // 8
MASKS = Struct("<HH")


def round_scale(value: int, target: int) -> int:
    rounded = (abs(value) * target + NATIVE // 2) // NATIVE
    return -rounded if value < 0 else rounded


def thin_line_costs(
    pixels: list[int], width: int, height: int
) -> tuple[list[int], list[int]]:
    """Count the 1px strokes each column and row carries."""
    cols = [0] * width
    rows = [0] * height
    for y in range(height):
        for x in range(width):
            p = y * width + x
            if not pixels[p]:
                continue
            if not ((x > 0 and pixels[p - 1]) or (x + 1 < width and pixels[p + 1])):
                cols[x] += 1
            if not (
                (y > 0 and pixels[p - width]) or (y + 1 < height and pixels[p + width])
            ):
                rows[y] += 1
    return cols, rows


def repeat_mask(costs: list[int], target: int) -> int:
    """Pick the lines to draw twice, avoiding 1px strokes and staying near exact scaling."""
    n = len(costs)
    if not n or target == n:
        return 0
    if target == 2 * n:
        return (1 << n) - 1
    states: dict[int, tuple[int, int]] = {0: (0, 0)}
    for pos, cost in enumerate(costs):
        remaining = n - pos - 1
        following: dict[int, tuple[int, int]] = {}
        for used, (score, mask) in states.items():
            for count in (1, 2):
                end = used + count
                if not (end + remaining <= target <= end + 2 * remaining):
                    continue
                error = end * n - (pos + 1) * target
                candidate = score + error * error
                if count == 2:
                    candidate += cost * n * n
                previous = following.get(end)
                if previous is None or candidate < previous[0]:
                    following[end] = (candidate, mask | ((count - 1) << pos))
        states = following
    if target not in states:
        raise ValueError(f"Cannot repeat {n} lines into {target}")
    return states[target][1]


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
        pixels = [(bits >> i) & 1 for i in range(width * height)]
        cols, rows = thin_line_costs(pixels, width, height)
        scaled_width = round_scale(left + width, target) - round_scale(left, target)
        scaled_height = round_scale(height, target)
        out.extend(
            MASKS.pack(
                repeat_mask(cols, scaled_width), repeat_mask(rows, scaled_height)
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
