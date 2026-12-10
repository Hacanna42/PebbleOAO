# SPDX-FileCopyrightText: 2026 PebbleOS contributors
# SPDX-License-Identifier: Apache-2.0
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FONTS = ROOT / "resources/normal/base/fonts/dunggeunmo"
sys.path.insert(0, str(ROOT / "tools/font"))
import build_dunggeunmo_masks as masks

JAMO = 94
SYLLABLES = 11172
EVEN_SYLLABLES_24 = 10404


def expand(mask, n):
    return [i for i in range(n) for _ in range(2 if mask >> i & 1 else 1)]


def strokes(line):
    start = None
    for i, value in enumerate([*line, 0]):
        if value and start is None:
            start = i
        elif not value and start is not None:
            if i - start <= 2:
                yield start, i - start
            start = None


def misses(column_mask, row_mask, rows):
    """Count stroke cross-sections not drawn 2px (from 1px) or 3px (from 2px)."""
    count = 0
    for lines, mask in ((rows, column_mask), (list(zip(*rows)), row_mask)):
        for line in lines:
            for start, width in strokes(list(line)):
                drawn = sum(1 + (mask >> i & 1) for i in range(start, start + width))
                count += drawn != masks.STROKE_WIDTHS[width]
    return count


def glyph(strike, index):
    offset = 4 + index * masks.RECORD_SIZE
    width, height, left, _, _ = masks.HEADER.unpack_from(strike, offset)
    bits = int.from_bytes(
        strike[offset + masks.HEADER.size : offset + masks.RECORD_SIZE], "little"
    )
    rows = [[bits >> (y * width + x) & 1 for x in range(width)] for y in range(height)]
    return width, height, left, rows


class RepeatMaskTest(unittest.TestCase):
    def test_one_pixel_stroke_doubles(self):
        # A 1px stroke on line 3 of 8 lines enlarged to 12.
        mask = masks.repeat_mask(8, 12, {3: [1]})
        self.assertEqual(len(expand(mask, 8)), 12)
        self.assertTrue(mask >> 3 & 1)

    def test_two_pixel_stroke_gains_one_line(self):
        # A 2px stroke on lines 2-3: exactly one of them repeats.
        mask = masks.repeat_mask(8, 12, {3: [2]})
        self.assertEqual(len(expand(mask, 8)), 12)
        self.assertEqual((mask >> 2 & 1) + (mask >> 3 & 1), 1)

    def test_identity_and_exact_double(self):
        self.assertEqual(masks.repeat_mask(16, 16, {}), 0)
        self.assertEqual(masks.repeat_mask(16, 32, {}), 0xFFFF)


class CommittedMasksTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.strike = (FONTS / "DUNGGEUNMO_FULL_16.glyphs").read_bytes()
        cls.masks = (FONTS / "DUNGGEUNMO_FULL_24_MASKS.bin").read_bytes()

    def test_matches_the_generator(self):
        self.assertEqual(masks.build_masks(self.strike, 24), self.masks)

    def test_hits_the_scaled_size(self):
        for index in range(JAMO + SYLLABLES):
            width, height, left, _ = glyph(self.strike, index)
            if not width:
                continue
            column_mask, row_mask = masks.MASKS.unpack_from(self.masks, 4 + index * 4)
            scaled = masks.round_scale(left + width, 24) - masks.round_scale(left, 24)
            self.assertEqual(len(expand(column_mask, width)), scaled)
            self.assertEqual(
                len(expand(row_mask, height)), masks.round_scale(height, 24)
            )

    def test_stroke_widths_stay_even(self):
        even = 0
        for index in range(JAMO, JAMO + SYLLABLES):
            _, _, _, rows = glyph(self.strike, index)
            column_mask, row_mask = masks.MASKS.unpack_from(self.masks, 4 + index * 4)
            even += not misses(column_mask, row_mask, rows)
        self.assertEqual(even, EVEN_SYLLABLES_24)


if __name__ == "__main__":
    unittest.main()
