# DungGeunMo Hangul for Time 2

The bundled 16px strike uses DungGeunMo 1.3 (둥근모꼴+Fixedsys) from
<https://cactus.tistory.com/193>, the `DungGeunMo TTF.zip` release dated
2019-01-13. It covers all 11,172 modern Hangul syllables and 93 compatibility
jamo. The Hangul filler U+3164 is blank. After the syllables, the same strike
stores Latin, Latin-1, general punctuation and 558 symbols (currency, letterlike,
arrows, box drawing, miscellaneous symbols and others) in the order listed in
`tools/font/build_dunggeunmo.py`, which must match `text_resources.c`. Symbols
wider than 16px (ℋ ℳ Ⅷ ⅲ ⅶ ⅷ ⅻ ♲) are left to the fallback fonts.

Gothic 14, 18 and 24 use the native 16×16 cell. Gothic 28 draws a 24×24
cell and Gothic 36 a 32×32 cell, so the Time 2 notification sizes Small,
Default and Large show Hangul at 16, 24 and 32px. The 32px cell is an exact
2× scale. The 24px cell repeats eight rows and eight columns per glyph, chosen
by `DUNGGEUNMO_FULL_24_MASKS.bin` so that 1px strokes become 2px and 2px
strokes become 3px on both axes. 10,404 of the 11,172 syllables (93.1%) keep
every stroke at those widths; 22px reaches 49% and 23px 82%. The algorithm
is described in
[DungGeunMo stroke-preserving scaling](../../../../../docs/development/marie/dunggeunmo-scaling.md).
Both weights share the same bitmaps.
The `MARIE_SYMBOLS_*.pbf` files are the original TUMBLED PBFs repacked with
Hangul syllables and compatibility jamo removed. They supply kana and the
symbols DungGeunMo lacks; their glyph bitmaps and metrics are retained.
See [TUMBLED notices](../tumbled/NOTICE.md).

## License

DungGeunMo is in the public domain, like its sources: 둥근모꼴 by Kim
Jung-tae and Fixedsys Excelsior by Darien Gavin Valentine. Its author permits
redistribution, modification and commercial use without restriction.

## Regenerating

Regenerate the strike with Python and `freetype-py` from `DungGeunMo.ttf`
(SHA-256 `3f184d949149f2e7e6a853593e25161fb1d3b6d3708ebf79ce78600788fdea30`):

```sh
python tools/font/build_dunggeunmo.py DungGeunMo.ttf DUNGGEUNMO_FULL_16.glyphs
```

Regenerate the 24px masks from the strike:

```sh
python tools/font/build_dunggeunmo_masks.py DUNGGEUNMO_FULL_16.glyphs 24 DUNGGEUNMO_FULL_24_MASKS.bin
```
