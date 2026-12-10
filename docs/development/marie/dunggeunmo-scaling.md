# DungGeunMo stroke-preserving scaling

Time 2 draws built-in Hangul from one 16px DungGeunMo strike
(`DUNGGEUNMO_FULL_16.glyphs`). Larger text sizes enlarge that strike at
runtime instead of shipping more bitmaps. This page fixes how the 24px size
is enlarged, so that a later change to the strike, the generator or the
renderer keeps the same result.

## Cells

| Gothic font            | Hangul cell | Enlargement                   |
| ---------------------- | ----------- | ----------------------------- |
| 14, 18, 24 (all forms) | 16×16       | none                          |
| 28 (all forms)         | 24×24       | per-glyph line-repeat masks   |
| 36 (all forms)         | 32×32       | every line drawn twice (2×)   |

On Time 2 the notification text sizes Small, Default and Large use Gothic
24, 28 and 36, so they show Hangul at 16, 24 and 32px. The mapping lives in
`prv_korean_cell()` in `pebble/applib/graphics/text_resources.c`.

## Line repetition

A glyph is enlarged only by drawing some of its source columns and rows
twice. No pixel is interpolated or invented, so every enlarged glyph is still
a crisp 1-bit bitmap made of the original pixels.

For a source glyph of `w×h` pixels with left offset `left`, the target size
follows the same rounding as the glyph metrics (`round_scale(v) =
(|v| * cell + 8) // 16`, sign kept):

- width: `round_scale(left + w) - round_scale(left)`
- height: `round_scale(h)`

With a 24px cell a 16×16 syllable becomes 24×24, so 8 of its 16 columns and
8 of its 16 rows are repeated. Which ones is the whole question: an evenly
spread pattern (repeat every other line) turns a 1px stroke into 2px in one
place and 1px in another, so strokes of the same syllable come out at
different thicknesses.

## Mask file

`DUNGGEUNMO_FULL_24_MASKS.bin` holds the choice for every glyph in the strike,
in strike order:

- 4-byte magic `DM02`
- then one little-endian `<HH>` pair per glyph record: column mask, row mask

Bit `i` set means source column (or row) `i` is drawn twice. Glyphs of width 0
store `0, 0`. At runtime `prv_load_korean_masks()` reads the pair and
`prv_expand_lines()` turns each mask into a source index for every target
line; it rejects a mask whose repeated count does not hit the target exactly.
The 32px cell does not read the file: it repeats every line.

## Strokes and desired widths

A stroke cross-section is a run of 1 or 2 set pixels in a line:

- runs inside a row are vertical strokes and decide the column mask
- runs inside a column are horizontal strokes and decide the row mask

Runs of 3 or more pixels are bars or fills, not strokes, and carry no
constraint. Every stroke should come out at the same width on both axes:

| Source stroke | Enlarged |
| ------------- | -------- |
| 1px           | 2px      |
| 2px           | 3px      |

1px→2px and 2px→3px is the 1.5× scale rounded so that thin strokes double and
thick ones stay thicker than thin ones. Vertical 3px with horizontal 1px was
rejected on the watch: the mix looked uneven. These widths are
`STROKE_WIDTHS` in `tools/font/build_dunggeunmo_masks.py`.

## Choosing the lines

`repeat_mask(n, target, ends)` solves one axis of one glyph with dynamic
programming over the `n` source lines:

- State after line `pos`: `(lines drawn so far, whether line pos was repeated)`.
  The second part is needed because a 2px stroke ending at `pos` is drawn
  `repeated(pos - 1) + count(pos)` lines thick.
- Each line is drawn once or twice, only if the remaining lines can still
  reach `target` exactly.
- Cost, compared lexicographically:
  1. stroke misses: strokes ending at this line whose drawn width differs from
     `STROKE_WIDTHS`
  2. the largest distance from exact scaling seen so far,
     `max |drawn * n - (pos + 1) * target|`, so that among equally good choices
     the glyph keeps its proportions and stroke positions stay close to where
     a uniform 1.5× scale would put them
- For each state only the cheapest candidate is kept. On an exact tie the
  candidate found first wins; candidates are always tried in the same order
  (states in insertion order, "draw once" before "draw twice"), so the output
  is deterministic and byte-identical across runs and machines.

The final answer is the cheapest state that drew exactly `target` lines.

Identity (`target == n`) and exact doubling (`target == 2n`) short-circuit to
`0` and all ones.

## Why 24px

The same generator was run for every Default size from 20 to 26px. A syllable
counts as even when none of its strokes miss on either axis:

| Cell | Even syllables      |
| ---- | ------------------- |
| 20   | 293 (2.6%)          |
| 21   | 1,662 (14.9%)       |
| 22   | 5,488 (49.1%)       |
| 23   | 9,173 (82.1%)       |
| 24   | 10,404 (93.1%)      |
| 25   | 10,404 (93.1%)      |
| 26   | 10,494 (93.9%)      |

A 22px cell repeats only 6 lines out of 16. Most syllables have more 1px
strokes than that on one axis, so about half of them cannot keep every stroke
even. At 24px there are 8 repeated lines per axis and the rate levels off;
larger cells gain almost nothing and crowd notifications. 24px is also exactly
1.5× of the strike, so letter spacing and advances scale without rounding
drift.

## Remaining uneven syllables

768 syllables (6.9%) at 24px still have at least one stroke off by 1px:

- 399 end in the final ㅀ, whose stacked horizontal strokes need more repeated
  rows than are available
- 100 each use the vowels ㅘ and ㅙ, and 86 use ㅖ, where several vertical
  strokes sit next to each other
- 325 of them miss one stroke, 285 two, 95 three, 52 four and 11 five to seven

In these glyphs either the strokes on one axis need more than 8 repeated
lines, or a 1px stroke in one row shares a column with a 2px stroke in another
row, which need different repeats of the same column. The generator then
keeps the layout closest to an exact 1.5× scale.

## Regenerating and testing

Regenerate the masks after any change to the strike or the generator:

```sh
python tools/font/build_dunggeunmo_masks.py \
  resources/normal/base/fonts/dunggeunmo/DUNGGEUNMO_FULL_16.glyphs 24 \
  resources/normal/base/fonts/dunggeunmo/DUNGGEUNMO_FULL_24_MASKS.bin
```

The script refuses to overwrite an existing file; move the old one away first.

`tools/tests/test_dunggeunmo_masks.py` locks the behavior:

- small cases: a 1px stroke doubles, a 2px stroke gains exactly one line,
  identity and exact doubling
- every committed mask hits the scaled glyph size
- the committed mask file is byte-identical to a fresh run of the generator
- exactly 10,404 syllables keep every stroke at 2px or 3px

```sh
python3 -m unittest discover -s tools/tests -p test_dunggeunmo_masks.py -v
```

If a deliberate change moves the even count, update `EVEN_SYLLABLES_24` in the
test, this page and the font notice together.
