/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "text_resources.h"

#include "text.h"

#include <stdint.h>
#include <string.h>

#include <pbl/kernel/assert.h>
#include <pbl/kernel/compiler.h>
#include <pbl/logging/logging.h>
#include <pbl/profiler/profiler.h>
#include <pbl/util/math.h>
#include <pbl/util/size.h>

#include <applib/fonts/fonts.h>
#include <applib/fonts/fonts_private.h>
#include <resource/resource_ids.auto.h>
#include <resource/system_resource.h>
#include <syscall/syscall.h>

PBL_PROFILER_NODE_DEFINE(text_render_flash);
PBL_PROFILER_NODE_DEFINE(text_render_compress);

#define RLE4_UNITS_BIT_WIDTH (4)
#define RLE4_UNITS_PER_BYTE  (8 / RLE4_UNITS_BIT_WIDTH)

static const size_t s_font_md_size[] = {
  0, // There currently is no font version 0. This makes decoding much easier & consistent
  sizeof(FontMetaDataV1), sizeof(FontMetaData), sizeof(FontMetaDataV3)
};

static uint8_t prv_font_hash(Codepoint codepoint, uint8_t table_size) {
  return (codepoint % table_size);
}

static Codepoint prv_offset_table_get_codepoint(FontCache *font_cache, const FontMetaData *md,
                                                int index) {
  const bool offset_16 = HAS_FEATURE(md->version, VERSION_FIELD_FEATURE_OFFSET_16);
  if (md->codepoint_bytes == 2) {
    return offset_16 ? font_cache->offsets_buffer_2_2[index].codepoint
                     : font_cache->offsets_buffer_2_4[index].codepoint;
  } else {
    return offset_16 ? font_cache->offsets_buffer_4_2[index].codepoint
                     : font_cache->offsets_buffer_4_4[index].codepoint;
  }
}

static uint32_t prv_offset_table_get_offset(FontCache *font_cache, const FontMetaData *md,
                                            int index) {
  const bool offset_16 = HAS_FEATURE(md->version, VERSION_FIELD_FEATURE_OFFSET_16);
  if (md->codepoint_bytes == 2) {
    return offset_16 ? font_cache->offsets_buffer_2_2[index].offset
                     : font_cache->offsets_buffer_2_4[index].offset;
  } else {
    return offset_16 ? font_cache->offsets_buffer_4_2[index].offset
                     : font_cache->offsets_buffer_4_4[index].offset;
  }
}

static uint32_t prv_offset_table_entry_size(const FontMetaData *md) {
  const bool offset_16 = HAS_FEATURE(md->version, VERSION_FIELD_FEATURE_OFFSET_16);
  if (md->codepoint_bytes == 2) {
    return offset_16 ? sizeof(OffsetTableEntry_2_2) : sizeof(OffsetTableEntry_2_4);
  } else {
    return offset_16 ? sizeof(OffsetTableEntry_4_2) : sizeof(OffsetTableEntry_4_4);
  }
}

static int prv_offset_table_get_id(const FontMetaData *md, Codepoint codepoint) {
  if (FONT_VERSION(md->version) == FONT_VERSION_1) {
    return (1);
  } else {
    return prv_font_hash(codepoint, md->hash_table_size);
  }
}

static int prv_load_offset_table(Codepoint codepoint, FontCache *font_cache,
                                 const FontResource *font_res) {
  const int table_id = prv_offset_table_get_id(&font_res->md, codepoint);
  if (table_id == font_cache->offset_table_id) {
    return font_cache->offset_table_size;
  }

  size_t num_bytes, offset, num_entries;
  const uint8_t version = FONT_VERSION(font_res->md.version);
  if (version == FONT_VERSION_1) {
    offset = s_font_md_size[FONT_VERSION_1];
    num_bytes = font_res->md.number_of_glyphs * prv_offset_table_entry_size(&font_res->md);
    num_entries = font_res->md.number_of_glyphs;

    PBL_ASSERTN(num_bytes <= sizeof(font_cache->offsets_buffer_2_2));
  } else {
    FontHashTableEntry table_entry;
    Codepoint hash_entry_offset = s_font_md_size[version] + table_id * sizeof(FontHashTableEntry);
    // find which bucket the codepoint was put into TODO: cache hash table?
    PBL_LOG_DBG("HTE read: table_id:%d, cp:%" PRIx32 ", offset:%" PRIx32, table_id, codepoint,
                hash_entry_offset);

    PBL_PROFILER_NODE_START(text_render_flash);
    sys_resource_load_range(font_res->app_num, font_res->resource_id, hash_entry_offset,
                            (uint8_t *)&table_entry, sizeof(FontHashTableEntry));
    PBL_PROFILER_NODE_STOP(text_render_flash);

    offset = s_font_md_size[version] + (sizeof(FontHashTableEntry) * font_res->md.hash_table_size) +
             table_entry.offset;
    num_bytes = table_entry.count * prv_offset_table_entry_size(&font_res->md);
    num_entries = table_entry.count;

    PBL_ASSERTN(num_bytes <= sizeof(font_cache->offsets_buffer_4_4));
  }

  PBL_LOG_DBG("HT read: offset: %zx, bytes: %zu", offset, num_bytes);
  PBL_PROFILER_NODE_START(text_render_flash);
  sys_resource_load_range(font_res->app_num, font_res->resource_id, offset,
                          (uint8_t *)font_cache->offsets_buffer_4_4, num_bytes);
  PBL_PROFILER_NODE_STOP(text_render_flash);
  font_cache->offset_table_id = table_id;
  font_cache->offset_table_size = num_entries;

  return num_entries;
}

static uint32_t prv_get_cache_key(const FontResource *font_res, Codepoint codepoint) {
  // Ideally we'd be able to use the full app_num, resource_id and codepoint combined into a key
  // in a unique matter, but unfortunately there aren't enough bits. Note that this value needs to
  // be unique, there's no collision handling and if one does occur you'll just end up reading the
  // wrong metadata. Luckily we don't need to store all the bits due to assumptions we can make.

  // We know that for a given FontCache we'll only use a combination of fonts from the running app
  // and system fonts and we'll never use custom fonts from two different app banks at the same
  // time. This means we only need a single bit to store whether the font is for the system bank
  // (bank 0) or an app bank (bank > 0).

  // resource_id is technically a full 32-bit id but in practice it's much smaller. The firmware
  // only uses 400~ unique resources at the time of writing so 14 bits (16384 resources) should be
  // enough.

  // Therefore our key layout becomes:
  // is_app:1
  // resource_id:14
  // codepoint:17

  const bool is_app = (font_res->app_num != 0);

  return (is_app ? 1u << 31 : 0) | ((font_res->resource_id << 17) | (codepoint & 0x0001FFFF));
}

static uint32_t prv_get_glyph_table_offset(FontCache *font_cache, Codepoint codepoint,
                                           const FontResource *font_res) {
  int min_idx = 0;
  int max_idx = prv_load_offset_table(codepoint, font_cache, font_res) - 1;

  uint32_t offset = 0;
  while (max_idx >= min_idx) {
    int mid_idx = (max_idx + min_idx) / 2;

    Codepoint codepoint_at_mid_idx =
        prv_offset_table_get_codepoint(font_cache, &font_res->md, mid_idx);

    if (codepoint_at_mid_idx < codepoint) {
      min_idx = mid_idx + 1;
    } else if (codepoint_at_mid_idx > codepoint) {
      max_idx = mid_idx - 1;
    } else {
      offset = prv_offset_table_get_offset(font_cache, &font_res->md, mid_idx);
      break;
    }
  }

  return offset;
}

static uint32_t prv_get_glyph_data_offset(Codepoint codepoint, FontCache *font_cache,
                                          const FontResource *font_res) {
  const uint32_t offset = prv_get_glyph_table_offset(font_cache, codepoint, font_res);

  if (offset <= 0) {
    return 0;
  }
  // Compute the offset of the glyph data (relative to the beginning
  // of the font blob).
  //
  // See: docs/reference/formats/font.md
  uint32_t address;
  const uint32_t version = FONT_VERSION(font_res->md.version);
  if (version == FONT_VERSION_1) {
    address = s_font_md_size[FONT_VERSION_1] +
              (font_res->md.number_of_glyphs * prv_offset_table_entry_size(&font_res->md)) +
              (sizeof(uint32_t) * offset);
  } else {
    address = s_font_md_size[version] +
              (sizeof(FontHashTableEntry) * font_res->md.hash_table_size) +
              (prv_offset_table_entry_size(&font_res->md) * font_res->md.number_of_glyphs) + offset;
  }

  return address;
}

//! Decode RLE4 decoded glyph data in place.
//! @return g or NULL on error.
#define RLE4_SYMBOL_MASK 0x08
#define RLE4_LENGTH_MASK 0x07
static GlyphData *prv_decompress_glyph_data(GlyphData *g, uint8_t *src) {
  // This RLE4 decompressor expects GlyphData to be formatted like this:
  //  [ <header> | <free space> | <encoded glyph> ]
  // *src is a pointer to the beginning of <encoded glyph>
  //
  // Once decompressed, Glyph Data will be formatted like this:
  //  [ <header> | <decoded glyph> | <free space & remnants of encoded glyph data> ]
  //
  // The glyph is decoded in-place, so obviously, it's imperative that <decoded glyph> and
  // <encoded glyph> not overlap at any time. This is checked by fontgen.py and confirmed
  // by the code below.
  //
  // RLE4 data is encoded as a stream of RLE Units.
  //   0 1 2 3
  //  +-+-+-+-+
  //  |*| Len |     Where * is the encoded symbol [0,1] and 'Len + 1' is the number of symbols
  //  +-+-+-+-+     in the run [1,8]. For example, 1000 expands to '1' and 0100 expands to '00000'
  //
  // RLE Units are packed as pairs -- two to a byte.
  //
  // Decoding is done by expanding the bit patterns into a buffer until we have at least 8 bits of
  // pixels to write.

  PBL_ASSERTN(g);
  PBL_ASSERTN(src > (uint8_t *)g->data);

  uint8_t *dst = (uint8_t *)g->data;

  unsigned total_pixels_decoded = 0;
  unsigned num_rle_units = g->header.num_rle_units;

  // Decoded pixel buffer. At least 16 bits (to hold 2 decoded RLE4s)
  uint16_t buf = 0;
  int8_t buf_num_bits = 0;

  PBL_ASSERTN(num_rle_units <= (CACHE_GLYPH_SIZE * RLE4_UNITS_PER_BYTE));

  while (num_rle_units) {
    PBL_ASSERTN(src < &((uint8_t *)g->data)[CACHE_GLYPH_SIZE]);
    uint8_t rle_unit_pair = *src++;

    for (unsigned int i = 0; i < RLE4_UNITS_PER_BYTE; ++i) {
      if (!num_rle_units) {
        break; // Handle a padded, odd number of rle units
      }

      // Number of bits in this run
      uint8_t length = (rle_unit_pair & RLE4_LENGTH_MASK) + 1;

      // Symbol of this run. We don't need to generate a pattern of 0s. ;-)
      if (rle_unit_pair & RLE4_SYMBOL_MASK) {
        uint8_t pattern = ((1 << length) - 1); // List of 'length' 1s
        buf |= (pattern << buf_num_bits);
      }
      buf_num_bits += length;
      total_pixels_decoded += length;

      // Store 8 bits worth of pixels
      if (buf_num_bits >= 8) {
        PBL_ASSERTN(dst < src);
        *dst++ = (buf & 0xFF);
        buf >>= 8;
        buf_num_bits -= 8;
      }

      // Now process the second nibble
      rle_unit_pair >>= 4;
      num_rle_units--;
    }
  }

  // Flush out any remaining pixels
  while (buf_num_bits > 0) {
    PBL_ASSERTN(dst < &((uint8_t *)g->data)[CACHE_GLYPH_SIZE]);
    *dst++ = (buf & 0xFF);
    buf >>= 8;
    buf_num_bits -= 8;
  }

  // Fix-up the height to reflect the bit pattern instead of the number of RLE units.
  if (g->header.width_px) {
    g->header.height_px = total_pixels_decoded / g->header.width_px;
  }

  return g;
}

static GlyphData *prv_line_cache_glyph(LineCacheData *data) {
  return (GlyphData *)&data->header;
}

#define KOREAN_JAMO_FIRST     0x3131
#define KOREAN_JAMO_COUNT     94
#define KOREAN_SYLLABLE_FIRST 0xac00
#define KOREAN_SYLLABLE_COUNT 11172
#define KOREAN_HEADER_SIZE    4
#define KOREAN_NATIVE_SIZE    16
#define KOREAN_MEDIUM_SIZE    24
#define KOREAN_MASK_SIZE      4
#define KOREAN_BITMAP_BYTES   (KOREAN_NATIVE_SIZE * KOREAN_NATIVE_SIZE / 8)
#define KOREAN_RECORD_SIZE    (sizeof(GlyphHeaderData) + KOREAN_BITMAP_BYTES)

typedef struct {
  uint8_t width;
  uint8_t height;
} KoreanCell;

typedef struct {
  uint16_t first;
  uint16_t count;
} KoreanRange;

// Latin, punctuation and symbols stored after the syllables, in this order.
static const KoreanRange s_korean_text_ranges[] = {
  {0x0020, 95}, {0x00a0, 96}, {0x2010, 24},  {0x2030, 15},  {0x20a0, 23}, {0x2100, 11},
  {0x210c, 4},  {0x2115, 3},  {0x2119, 2},   {0x211d, 2},   {0x2120, 3},  {0x2124, 2},
  {0x212a, 3},  {0x212e, 2},  {0x2132, 1},   {0x2134, 6},   {0x213b, 1},  {0x213d, 15},
  {0x214e, 1},  {0x2160, 7},  {0x2168, 10},  {0x2173, 3},   {0x2178, 3},  {0x217c, 8},
  {0x2190, 41}, {0x21bc, 17}, {0x21e0, 4},   {0x2202, 1},   {0x2206, 2},  {0x2211, 2},
  {0x2219, 2},  {0x221e, 1},  {0x2229, 1},   {0x2243, 1},   {0x2248, 1},  {0x2260, 2},
  {0x2264, 2},  {0x2488, 20}, {0x24b6, 52},  {0x2500, 128}, {0x25a0, 1},  {0x25a4, 10},
  {0x25c9, 16}, {0x25e4, 2},  {0x2600, 114}, {0x267f, 1},   {0x2756, 1},  {0x275b, 4},
  {0x2764, 1},  {0x3002, 1},  {0x3008, 8},   {0x3030, 1},   {0xff10, 10}, {0xff5e, 1},
};

static int prv_korean_index(Codepoint codepoint) {
  if (codepoint - KOREAN_JAMO_FIRST < KOREAN_JAMO_COUNT) {
    return codepoint - KOREAN_JAMO_FIRST;
  }
  if (codepoint - KOREAN_SYLLABLE_FIRST < KOREAN_SYLLABLE_COUNT) {
    return KOREAN_JAMO_COUNT + codepoint - KOREAN_SYLLABLE_FIRST;
  }
  int index = KOREAN_JAMO_COUNT + KOREAN_SYLLABLE_COUNT;
  for (size_t i = 0; i < PBL_ARRAY_SIZE(s_korean_text_ranges); ++i) {
    const KoreanRange *range = &s_korean_text_ranges[i];
    if (codepoint - range->first < range->count) {
      return index + codepoint - range->first;
    }
    index += range->count;
  }
  return -1;
}

static KoreanCell prv_korean_cell(const FontResource *font_res, Codepoint codepoint) {
#ifdef CONFIG_I18N_KOREAN
  if (font_res->app_num == SYSTEM_APP && prv_korean_index(codepoint) >= 0) {
    // Gothic 28 and 36 enlarge the 16px strike for the larger notification sizes.
    switch (font_res->resource_id) {
      case RESOURCE_ID_GOTHIC_14:
      case RESOURCE_ID_GOTHIC_14_BOLD:
      case RESOURCE_ID_GOTHIC_18:
      case RESOURCE_ID_GOTHIC_18_BOLD:
      case RESOURCE_ID_GOTHIC_24:
      case RESOURCE_ID_GOTHIC_24_BOLD:
      case RESOURCE_ID_GOTHIC_14_BUILTIN_EXTENDED:
      case RESOURCE_ID_GOTHIC_18_BUILTIN_EXTENDED:
      case RESOURCE_ID_GOTHIC_18_BOLD_BUILTIN_EXTENDED:
      case RESOURCE_ID_GOTHIC_24_BOLD_BUILTIN_EXTENDED:
        return (KoreanCell){16, 16};
      case RESOURCE_ID_GOTHIC_28:
      case RESOURCE_ID_GOTHIC_28_BOLD:
      case RESOURCE_ID_GOTHIC_28_BUILTIN_EXTENDED:
        return (KoreanCell){KOREAN_MEDIUM_SIZE, KOREAN_MEDIUM_SIZE};
      case RESOURCE_ID_GOTHIC_36:
      case RESOURCE_ID_GOTHIC_36_BOLD:
      case RESOURCE_ID_GOTHIC_36_BUILTIN_EXTENDED:
        return (KoreanCell){32, 32};
    }
  }
#endif
  return (KoreanCell){0};
}

static uint32_t prv_korean_glyph_offset(Codepoint codepoint) {
  // Fixed-size glyphs in table order need no index table.
  return KOREAN_HEADER_SIZE + prv_korean_index(codepoint) * KOREAN_RECORD_SIZE;
}

#ifdef CONFIG_I18N_KOREAN
static int prv_round_scale(int value, unsigned target, unsigned native) {
  const unsigned magnitude = value < 0 ? -value : value;
  const int rounded = (magnitude * target + native / 2) / native;
  return value < 0 ? -rounded : rounded;
}

//! Maps each enlarged line to its source line; set mask bits mark lines drawn twice.
static bool prv_expand_lines(uint16_t mask, unsigned source, unsigned target, uint8_t *map) {
  unsigned out = 0;
  for (unsigned i = 0; i < source; ++i) {
    for (unsigned n = (mask >> i) & 1 ? 2 : 1; n; --n) {
      if (out == target) {
        return false;
      }
      map[out++] = i;
    }
  }
  return out == target;
}

static bool prv_load_korean_masks(KoreanCell cell, uint32_t offset, uint16_t masks[2]) {
  if (cell.width == 2 * KOREAN_NATIVE_SIZE) {
    masks[0] = masks[1] = UINT16_MAX;
    return true;
  }
  const uint32_t index = (offset - KOREAN_HEADER_SIZE) / KOREAN_RECORD_SIZE;
  uint8_t raw[KOREAN_MASK_SIZE];
  if (sys_resource_load_range(SYSTEM_APP, RESOURCE_ID_DUNGGEUNMO_24_MASKS,
                              KOREAN_HEADER_SIZE + index * KOREAN_MASK_SIZE, raw,
                              sizeof(raw)) != sizeof(raw)) {
    return false;
  }
  masks[0] = raw[0] | (raw[1] << 8);
  masks[1] = raw[2] | (raw[3] << 8);
  return true;
}

#endif

static bool prv_load_korean_header(KoreanCell cell, uint32_t offset, uint8_t baseline,
                                   GlyphHeaderData *header) {
#ifdef CONFIG_I18N_KOREAN
  const size_t loaded = sys_resource_load_range(SYSTEM_APP, RESOURCE_ID_DUNGGEUNMO_16, offset,
                                                (uint8_t *)header, sizeof(*header));
  if (loaded != sizeof(*header)) {
    return false;
  }
  if (header->width_px) {
    // Scale the bottom edge so glyphs on the same baseline stay level after rounding,
    // then raise enlarged glyphs to align with the surrounding Gothic text.
    const int lift =
        cell.height == KOREAN_NATIVE_SIZE ? 0 : prv_round_scale(2, cell.height, KOREAN_NATIVE_SIZE);
    const int bottom =
        prv_round_scale(header->top_offset_px + header->height_px, cell.height, KOREAN_NATIVE_SIZE);
    const int height = prv_round_scale(header->height_px, cell.height, KOREAN_NATIVE_SIZE);
    header->top_offset_px = baseline + bottom - height - lift;
  }
  const int left = prv_round_scale(header->left_offset_px, cell.width, KOREAN_NATIVE_SIZE);
  const int right =
      prv_round_scale(header->left_offset_px + header->width_px, cell.width, KOREAN_NATIVE_SIZE);
  header->width_px = right - left;
  header->height_px = prv_round_scale(header->height_px, cell.height, KOREAN_NATIVE_SIZE);
  header->left_offset_px = left;
  header->horiz_advance = prv_round_scale(header->horiz_advance, cell.width, KOREAN_NATIVE_SIZE);
  return true;
#else
  return false;
#endif
}

static PBL_NOINLINE bool prv_load_korean_bitmap(KoreanCell cell, uint32_t offset,
                                                GlyphData *glyph) {
#ifdef CONFIG_I18N_KOREAN
  const unsigned width = glyph->header.width_px;
  const unsigned height = glyph->header.height_px;
  const size_t expanded_bytes = PBL_DIV_ROUND_UP(width * height, 8);
  if (!expanded_bytes) {
    return true;
  }
  // Scaling factors are at least one, so rounding the edges back gives the original extent.
  const int left = glyph->header.left_offset_px;
  const unsigned source_width = prv_round_scale(left + (int)width, KOREAN_NATIVE_SIZE, cell.width) -
                                prv_round_scale(left, KOREAN_NATIVE_SIZE, cell.width);
  const unsigned source_height = prv_round_scale(height, KOREAN_NATIVE_SIZE, cell.height);
  const size_t source_bytes = PBL_DIV_ROUND_UP(source_width * source_height, 8);
  if (source_width > KOREAN_NATIVE_SIZE || source_height > KOREAN_NATIVE_SIZE ||
      expanded_bytes > CACHE_GLYPH_SIZE) {
    return false;
  }

  uint8_t source[KOREAN_BITMAP_BYTES];
  uint8_t *dest = (uint8_t *)glyph->data;
  const bool native_size = cell.height == KOREAN_NATIVE_SIZE;
  uint8_t *target = native_size ? dest : source;
  if (sys_resource_load_range(SYSTEM_APP, RESOURCE_ID_DUNGGEUNMO_16,
                              offset + sizeof(GlyphHeaderData), target,
                              source_bytes) != source_bytes) {
    return false;
  }
  if (native_size) {
    return true;
  }

  // Repeat whole source lines so every stroke keeps a uniform width.
  uint16_t masks[2];
  uint8_t src_x[2 * KOREAN_NATIVE_SIZE];
  uint8_t src_y[2 * KOREAN_NATIVE_SIZE];
  if (!prv_load_korean_masks(cell, offset, masks) ||
      !prv_expand_lines(masks[0], source_width, width, src_x) ||
      !prv_expand_lines(masks[1], source_height, height, src_y)) {
    return false;
  }
  memset(dest, 0, expanded_bytes);
  for (unsigned y = 0; y < height; ++y) {
    const unsigned src_row = src_y[y] * source_width;
    for (unsigned x = 0; x < width; ++x) {
      const unsigned src = src_row + src_x[x];
      const unsigned dst = y * width + x;
      if (source[src / 8] & (1u << (src % 8))) {
        dest[dst / 8] |= 1u << (dst % 8);
      }
    }
  }
  return true;
#else
  return false;
#endif
}

static bool prv_load_glyph_bitmap(Codepoint codepoint, const FontResource *font_res,
                                  KoreanCell korean_cell, LineCacheData *data) {
  GlyphData *g = prv_line_cache_glyph(data);
  if (korean_cell.width) {
    data->is_bitmap_loaded = prv_load_korean_bitmap(korean_cell, data->resource_offset, g);
    return data->is_bitmap_loaded;
  }

  const size_t bitmap_offset = (FONT_VERSION(font_res->md.version) == FONT_VERSION_1)
                                   ? sizeof(GlyphHeaderDataV1)
                                   : sizeof(GlyphHeaderData);
  const uint32_t bitmap_addr = data->resource_offset + bitmap_offset;

  size_t glyph_size_bytes;

  // Handle RLE4 compressed glyphs. header.height_px has been 'borrowed' to mean the number of
  // 4-bit RLE units used to encode the glyph. We determine the height by decoding the number of
  // bits and then dividing by the width. glyph.height_px must be updated!
  if (HAS_FEATURE(font_res->md.version, VERSION_FIELD_FEATURE_RLE4)) {
    // Two RLE4 units per byte. Round up to the next whole byte
    glyph_size_bytes = PBL_DIV_ROUND_UP(g->header.height_px, RLE4_UNITS_PER_BYTE);
  } else {
    // Number of bytes, make sure we round up to the next whole byte
    glyph_size_bytes = PBL_DIV_ROUND_UP(g->header.width_px * g->header.height_px, 8);
  }

  PBL_ASSERT(glyph_size_bytes <= CACHE_GLYPH_SIZE,
             "text codepoint %" PRIx32 " is %zu bytes, overflowing %d max size", codepoint,
             glyph_size_bytes, CACHE_GLYPH_SIZE);

  if (glyph_size_bytes) {
    uint8_t *target;
    PBL_LOG_DBG("GD read: cp: %" PRIx32 ", res_bank: %" PRIu32 ", res_id: %" PRIu32
                ", "
                "offset: %" PRIx32 ", bytes: %zu",
                codepoint, font_res->app_num, font_res->resource_id, bitmap_addr, glyph_size_bytes);
    if (HAS_FEATURE(font_res->md.version, VERSION_FIELD_FEATURE_RLE4)) {
      // Load the glyph data at the end of the buffer
      target = &((uint8_t *)g->data)[CACHE_GLYPH_SIZE - glyph_size_bytes];
    } else {
      target = (uint8_t *)g->data;
    }
    PBL_PROFILER_NODE_START(text_render_flash);
    size_t num_bytes_loaded = sys_resource_load_range(font_res->app_num, font_res->resource_id,
                                                      bitmap_addr, target, glyph_size_bytes);
    PBL_PROFILER_NODE_STOP(text_render_flash);
    if (glyph_size_bytes && !num_bytes_loaded) {
      PBL_LOG_WRN("Failed to load glyph bitmap from resources; cp: %" PRIx32 ", addr: %" PRIx32,
                  codepoint, bitmap_addr);
      return false;
    }

    if (HAS_FEATURE(font_res->md.version, VERSION_FIELD_FEATURE_RLE4)) {
      PBL_PROFILER_NODE_START(text_render_compress);
      g = prv_decompress_glyph_data(g, target);
      PBL_PROFILER_NODE_STOP(text_render_compress);
    }
  }

  data->is_bitmap_loaded = true;
  return true;
}

static PBL_ALWAYS_INLINE const GlyphData *prv_get_glyph_metadata_from_spi(
    Codepoint codepoint, FontCache *font_cache, const FontResource *font_res, bool need_bitmap) {
  // Color glyph bodies do not fit the cache, the renderer streams them instead
  if (HAS_FEATURE(font_res->md.version, VERSION_FIELD_FEATURE_COLOR)) {
    need_bitmap = false;
  }

  const uint32_t cache_key = prv_get_cache_key(font_res, codepoint);
  const KoreanCell korean_cell = prv_korean_cell(font_res, codepoint);
  LineCacheData *cached = nullptr;

  // If we don't have bitmap caching, we have a single glyph_buffer that contains the last used
  // glyph. If this matches the glyph we're looking for right now, that's what we want to use.
  // Potentially this also has the bitmap loaded already.
  if (font_cache->glyph_buffer_key == cache_key) {
    cached = (LineCacheData *)(font_cache->glyph_buffer);
  }
  PBL_LOG_DBG("looking up cp: %" PRIx32 ", key:%" PRIx32, codepoint, cache_key);

  // If the glyph_buffer doesn't match this glyph, or we have bitmap caching, check the
  // keyed_circular_cache for this glyph.
  if (!cached) {
    cached = keyed_circular_cache_get(&font_cache->line_cache, cache_key);
    // The keyed_circular_cache entry cannot store the bitmap.
    // Therefore, we need to copy the matched entry into `glyph_buffer` which does have the space
    // to store the bitmap.
    if (cached) {
      memcpy(font_cache->glyph_buffer, cached, sizeof(LineCacheData));
      font_cache->glyph_buffer_key = cache_key;
      // Point `cached` at the glyph buffer.
      cached = (LineCacheData *)(font_cache->glyph_buffer);
      cached->is_bitmap_loaded = false;
    }
  }

  if (cached) {
    if (cached->resource_offset == 0) {
      // missing character
      return nullptr;
    }
    if (need_bitmap && !cached->is_bitmap_loaded &&
        !prv_load_glyph_bitmap(codepoint, font_res, korean_cell, cached)) {
      return nullptr;
    }
    return prv_line_cache_glyph(cached);
  }

  // We missed the cache, so we need to build a new cache entry.
  LineCacheData *data = &font_cache->cache_data_scratch;
  data->is_bitmap_loaded = false;
  data->resource_offset = korean_cell.width
                              ? prv_korean_glyph_offset(codepoint)
                              : prv_get_glyph_data_offset(codepoint, font_cache, font_res);
  GlyphData *g = prv_line_cache_glyph(data);

  if (data->resource_offset == 0) {
    PBL_LOG_DBG("offset for cp: %" PRIx32 " is NULL", codepoint);
    // Put the missing character into our cache so we don't waste time looking for it again
    keyed_circular_cache_push(&font_cache->line_cache, cache_key, data);
    return nullptr;
  }

  size_t num_bytes_loaded;
  if (korean_cell.width) {
    num_bytes_loaded = prv_load_korean_header(korean_cell, data->resource_offset,
                                              font_res->md.max_height, &g->header);
  } else if (FONT_VERSION(font_res->md.version) == FONT_VERSION_1) {
    GlyphHeaderDataV1 header;
    PBL_LOG_DBG("LGMD READ: offset: %" PRIx32 ", bytes: %zu", data->resource_offset,
                sizeof(header));
    PBL_PROFILER_NODE_START(text_render_flash);
    num_bytes_loaded =
        sys_resource_load_range(font_res->app_num, font_res->resource_id, data->resource_offset,
                                (uint8_t *)&header, sizeof(header));
    PBL_PROFILER_NODE_STOP(text_render_flash);

    // convert to a GlyphHeaderData struct
    memcpy(&g->header, &header, sizeof(GlyphHeaderData));
    g->header.horiz_advance = header.horiz_advance;
  } else {
    PBL_LOG_DBG("GMD read: cp: %" PRIx32 ", offset: %" PRId32 ", bytes: %zu", codepoint,
                data->resource_offset, sizeof(GlyphHeaderData));
    PBL_PROFILER_NODE_START(text_render_flash);
    num_bytes_loaded =
        sys_resource_load_range(font_res->app_num, font_res->resource_id, data->resource_offset,
                                (uint8_t *)&g->header, sizeof(GlyphHeaderData));
    PBL_PROFILER_NODE_STOP(text_render_flash);
  }

  if (!num_bytes_loaded) {
    PBL_LOG_WRN("Failed to load glyph metadata from resources; cp: %" PRIx32 ", offset: %" PRIx32,
                codepoint, data->resource_offset);
    return nullptr;
  }

  // Copy the info into the glyph_buffer.
  // This must be done _before_ loading the bitmap, otherwise loading the bitmap may modify the
  // metadata! We will use `glyph_buffer` as the final data, and leave `data` as the uncooked
  // version, that way we can push `data` into the circular cache.
  memcpy(font_cache->glyph_buffer, data, sizeof(LineCacheData));
  font_cache->glyph_buffer_key = cache_key;

  LineCacheData *final_data = (LineCacheData *)(font_cache->glyph_buffer);

  if (need_bitmap && !prv_load_glyph_bitmap(codepoint, font_res, korean_cell, final_data)) {
    return nullptr;
  }

  // We push `data`, which will be cooked data if the bitmap is stored along with it, or
  // the uncooked data if it's not. In reality, this only matters to compressed glyphs, since
  // compressed glyphs are the only case where the metadata gets modified.
  // The only time the data is cooked is when loading a bitmap and the glyph is compressed, in
  // which case the `num_rle_units` field is turned back into `height_px`.
  keyed_circular_cache_push(&font_cache->line_cache, cache_key, data);

  // We return `final_data` though, because that has the actual metadata info that needs to be
  // used.
  return prv_line_cache_glyph(final_data);
}

static void prv_check_font_cache(FontCache *font_cache, const FontResource *font_res) {
  // Invalidate the offset table
  if (font_cache->cached_font != font_res) {
    font_cache->offset_table_id = -1;
    font_cache->cached_font = font_res;
  }
}

static bool prv_load_font_res(ResAppNum app_num, uint32_t resource_id, FontResource *font_res,
                              bool is_extended) {
  font_res->resource_id = resource_id;
  font_res->app_num = app_num;

  if (resource_id != RESOURCE_ID_FONT_FALLBACK_INTERNAL &&
      !sys_resource_is_valid(app_num, resource_id)) {
    if (!is_extended) {
      PBL_LOG_WRN("Invalid text resource id %" PRId32, resource_id);
    }
    return false;
  }

  if (app_num == SYSTEM_APP && !sys_resource_get_and_cache(app_num, resource_id)) {
    return false;
  }

  PBL_LOG_DBG("FMD read: bytes:%d", (int)sizeof(FontMetaDataV3));

  FontMetaDataV3 header;
  PBL_PROFILER_NODE_START(text_render_flash);
  uint32_t bytes_read =
      sys_resource_load_range(app_num, resource_id, 0, (uint8_t *)&header, sizeof(FontMetaDataV3));
  PBL_PROFILER_NODE_STOP(text_render_flash);
  if (bytes_read != sizeof(FontMetaDataV3)) {
    PBL_LOG_ERR("Tried to load resource too small to have metadata for res %" PRId32, resource_id);
    return false;
  }

  memcpy(&font_res->md, &header, sizeof(FontMetaData));

  switch (header.version) {
    case FONT_VERSION_1:
      // no hash table, no variable codepoint size, no feature bits
      font_res->md.hash_table_size = 0;
      // Version 1 fonts do use 16 bit offsets and 16 bit codepoints. This simplifies the code above
      font_res->md.codepoint_bytes = 2;
      font_res->md.version |= VERSION_FIELD_FEATURE_OFFSET_16;
      break;
    case FONT_VERSION_2:
      break;
    case FONT_VERSION_3:
      // Make sure that the font header is internally consistent
      if (header.size != sizeof(FontMetaDataV3)) {
        return false;
      }

      // HACK alert: Copy the feature bits to the top two bits of the header version.
      if (header.features & FEATURE_OFFSET_16) {
        font_res->md.version |= VERSION_FIELD_FEATURE_OFFSET_16;
      }
      if (header.features & FEATURE_RLE4) {
        font_res->md.version |= VERSION_FIELD_FEATURE_RLE4;
      }
      if (header.features & FEATURE_COLOR) {
#if CONFIG_SCREEN_COLOR_DEPTH_BITS == 8
        if (header.features & FEATURE_RLE4) {
          PBL_LOG_ERR("Color font res %" PRId32 " can't use RLE4", resource_id);
          return false;
        }
        font_res->md.version |= VERSION_FIELD_FEATURE_COLOR;
#else
        PBL_LOG_ERR("Color font res %" PRId32 " needs a color display", resource_id);
        return false;
#endif
      }
      break;
    default:
      PBL_LOG_ERR("Unknown font resource version %" PRIu8, header.version);
      return false;
  }

  return true;
}

// @param owner_out if non-NULL, receives the FontInfo owning the returned resource. It is a font
// other than font_info only when the emoji font takes over.
static const FontResource *prv_font_res_for_codepoint(Codepoint codepoint,
                                                      const FontInfo *font_info,
                                                      const FontInfo **owner_out) {
  const FontInfo *owner = font_info;
  const FontResource *font_res = &font_info->base;

  if (!codepoint_is_latin(codepoint) && !codepoint_is_emoji(codepoint) &&
      !codepoint_is_special(codepoint) && font_info->extended) {
    // Latin & emoji codepoints are in base, others are in extension
    font_res = &font_info->extension;
  } else if (codepoint_is_emoji(codepoint) && font_info->base.app_num == SYSTEM_APP) {
    // Size against the base: that is the baseline emoji glyphs get aligned to when drawn
    FontInfo *emoji_font = fonts_get_system_emoji_font_for_size(font_info->base.md.max_height);
    if (emoji_font) {
      owner = emoji_font;
      font_res = &emoji_font->base;
    }
  }

  if (owner_out) {
    *owner_out = owner;
  }
  return font_res;
}

///////////////////////////
// Public API
bool text_resources_init_font(ResAppNum app_num, uint32_t font_resource, uint32_t extended_resource,
                              FontInfo *font_info) {
  // load the base of the font or bail
  if (!font_resource ||
      !prv_load_font_res(app_num, font_resource, &font_info->base, false /* is_extended */)) {
    return false;
  }
  font_info->extended = false;
  font_info->extension = (FontResource){};
  // look for an extension font and load it
  if (extended_resource) {
    // System fonts are invalidated when a pack file changes; 3rd party apps would need their own
    // resource watch, unwatched when they unload.
    PBL_ASSERTN(app_num == SYSTEM_APP);
    font_info->extended = prv_load_font_res(app_num, extended_resource, &font_info->extension,
                                            true /* is_extended */);
  }

  font_info->max_height =
      PBL_MAX(font_info->extension.md.max_height, font_info->base.md.max_height);
  font_info->loaded = true;
  return true;
}

// Leaf glyph lookup against a single font. This NEVER consults the fallback font, which is what
// structurally bounds the fallback to depth 1: the fallback font is looked up with this helper, so
// it can never trigger a further fallback and no recursion or cycle is possible.
// Classification only picks which of the font's own resources to try FIRST: on a miss we retry the
// font's other own resource, so a codepoint whose class routes it to base/extension is still found
// in the other one. Skipped when the emoji font took over (owner != font_info).
// @param owner_out if non-NULL, receives the FontInfo the glyph was looked up in
// @param font_res_out if non-NULL, receives the resource the glyph was read from
static const GlyphData *prv_get_glyph_in_font(FontCache *font_cache, Codepoint codepoint,
                                              FontInfo *font_info, bool need_bitmap,
                                              const FontInfo **owner_out,
                                              const FontResource **font_res_out) {
  const FontInfo *owner = font_info;
  const FontResource *font_res = prv_font_res_for_codepoint(codepoint, font_info, &owner);
  prv_check_font_cache(font_cache, font_res);
  const GlyphData *data = prv_get_glyph_metadata_from_spi(codepoint, font_cache, font_res,
                                                          need_bitmap);
  // Symbols classified as emoji may only exist in the text font extension.
  if (!data && owner != font_info) {
    owner = font_info;
    font_res = &font_info->base;
    prv_check_font_cache(font_cache, font_res);
    data = prv_get_glyph_metadata_from_spi(codepoint, font_cache, font_res, need_bitmap);
  }
  // Routed resource missed: try the font's other own resource. Classification is a lookup-order
  // hint, not a hard partition. Skipped when the emoji font took over.
  if (!data && owner == font_info) {
    const FontResource *other = (font_res == &font_info->base)
                                    ? (font_info->extended ? &font_info->extension : nullptr)
                                    : &font_info->base;
    if (other) {
      prv_check_font_cache(font_cache, other);
      data = prv_get_glyph_metadata_from_spi(codepoint, font_cache, other, need_bitmap);
      font_res = other;
    }
  }
  if (owner_out) {
    *owner_out = owner;
  }
  if (font_res_out) {
    *font_res_out = font_res;
  }
  return data;
}

// A substitute font bakes top_offset against its own baseline (== base max_height for PBF), so
// drop its glyphs onto ours. Our own base/extension are already aligned; never shift up.
static int16_t prv_baseline_adjust(const FontInfo *font_info, const FontInfo *owner) {
  if (owner == nullptr || owner == font_info) {
    return 0;
  }
  return PBL_MAX(0, (int16_t)font_info->base.md.max_height - (int16_t)owner->base.md.max_height);
}

// The returned glyph always lives in glyph_buffer, whose resource_offset locates it
static void prv_set_location(GlyphLocation *location_out, const FontCache *font_cache,
                             const FontInfo *font_info, const FontInfo *owner,
                             const FontResource *font_res) {
  if (location_out) {
    *location_out = (GlyphLocation){
      .baseline_adjust = prv_baseline_adjust(font_info, owner),
      .font_res = font_res,
      .offset = ((const LineCacheData *)font_cache->glyph_buffer)->resource_offset,
    };
  }
}

// The font another pack extends base_resource_id with, fetched once per base and generation.
static FontInfo *prv_get_language_font(FontCache *font_cache, uint32_t base_resource_id,
                                       uint8_t slot) {
  if (font_cache->language_base_id != base_resource_id) {
    font_cache->language_base_id = base_resource_id;
    font_cache->language_fetched = 0;
  }
  FontInfo *font = &font_cache->language_fonts[slot];
  if (!(font_cache->language_fetched & (1u << slot))) {
    font_cache->language_fetched |= 1u << slot;
    // The entry is about to hold another font, so an offset table read from it is stale
    if (font_cache->cached_font == &font->base || font_cache->cached_font == &font->extension) {
      font_cache->cached_font = NULL;
    }
    if (!sys_font_get_language_font(base_resource_id, slot, font)) {
      font->loaded = false;
    }
  }
  return font->loaded ? font : NULL;
}

// Letterlike Symbols (U+2100-U+214F) that are styled Latin letters, by NFKC
static const uint8_t s_letterlike_latin[] = {
  [0x02] = 'C', [0x0a] = 'g', [0x0b] = 'H', [0x0c] = 'H', [0x0d] = 'H', [0x0e] = 'h',  [0x10] = 'I',
  [0x11] = 'I', [0x12] = 'L', [0x13] = 'l', [0x15] = 'N', [0x19] = 'P', [0x1a] = 'Q',  [0x1b] = 'R',
  [0x1c] = 'R', [0x1d] = 'R', [0x24] = 'Z', [0x28] = 'Z', [0x2a] = 'K', [0x2b] = 0xc5, [0x2c] = 'B',
  [0x2d] = 'C', [0x2f] = 'e', [0x30] = 'E', [0x31] = 'F', [0x33] = 'M', [0x34] = 'o',  [0x39] = 'i',
  [0x45] = 'D', [0x46] = 'd', [0x47] = 'e', [0x48] = 'i', [0x49] = 'j',
};

// Maps a styled Latin codepoint (mathematical, letterlike or fullwidth) to its plain form, or
// returns it unchanged.
static Codepoint prv_plain_latin_codepoint(Codepoint codepoint) {
  // Mathematical Alphanumeric Symbols: 13 styles of A-Z followed by a-z
  if (codepoint >= 0x1d400 && codepoint < 0x1d6a4) {
    const uint32_t offset = (codepoint - 0x1d400) % 52;
    return (offset < 26) ? 'A' + offset : 'a' + offset - 26;
  }
  // Mathematical Alphanumeric Symbols: 5 styles of 0-9
  if (codepoint >= 0x1d7ce && codepoint < 0x1d800) {
    return '0' + (codepoint - 0x1d7ce) % 10;
  }
  // Halfwidth and Fullwidth Forms: fullwidth ASCII
  if (codepoint >= 0xff01 && codepoint <= 0xff5e) {
    return codepoint - 0xff01 + '!';
  }
  if (codepoint >= 0x2100 && codepoint < 0x2100 + PBL_ARRAY_SIZE(s_letterlike_latin) &&
      s_letterlike_latin[codepoint - 0x2100] != 0) {
    return s_letterlike_latin[codepoint - 0x2100];
  }
  return codepoint;
}

// Looks codepoint up in the primary font, the language packs and the system fallback font.
// Inlined into its single caller: every glyph load runs through here, and a frame of its own
// would push legacy apps, whose stack is only 2 KiB, past their limit when drawing text.
static PBL_ALWAYS_INLINE const GlyphData *prv_find_glyph(FontCache *font_cache, Codepoint codepoint,
                                                         FontInfo *font_info, bool need_bitmap,
                                                         GlyphLocation *location_out) {
  const FontInfo *owner = nullptr;
  const FontResource *font_res = nullptr;

  // (a) Requested codepoint in the primary font.
  const GlyphData *data =
      prv_get_glyph_in_font(font_cache, codepoint, font_info, need_bitmap, &owner, &font_res);
  if (data) {
    prv_set_location(location_out, font_cache, font_info, owner, font_res);
    return data;
  }

  if (font_info->base.app_num == SYSTEM_APP) {
    for (uint8_t slot = 0; slot < LANGUAGE_PACK_COUNT; ++slot) {
      FontInfo *extra = prv_get_language_font(font_cache, font_info->base.resource_id, slot);
      if (!extra) {
        continue;
      }
      data = prv_get_glyph_in_font(font_cache, codepoint, extra, need_bitmap, &owner, &font_res);
      if (data) {
        // Pack extensions already use the primary font's baseline, even when loaded as a base.
        prv_set_location(location_out, font_cache, font_info, owner == extra ? font_info : owner,
                         font_res);
        return data;
      }
    }
  }

  // (b) Missing from the primary font: retry the SAME codepoint once against the system fallback
  //     font, which carries a wider character set. The fallback is a process-global, not per-font
  //     state, so it lives here in the renderer rather than on FontInfo (whose layout is frozen
  //     applib ABI). It is fetched via the syscall directly (the NULL key is the fallback font),
  //     keeping text_resources independent of the fonts.c config layer. prv_get_glyph_in_font does
  //     not recurse into the fallback, so at most one extra font is consulted with no loop. Skip
  //     when the primary already is the fallback font.
  FontInfo *fallback = sys_font_get_system_font(nullptr);
  if (fallback != nullptr && fallback != font_info) {
    if (!fallback->loaded) {
      sys_font_reload_font(fallback);
    }
    data = prv_get_glyph_in_font(font_cache, codepoint, fallback, need_bitmap, &owner, &font_res);
    if (data) {
      // Baseline is still the caller's font, not the fallback's
      prv_set_location(location_out, font_cache, font_info, owner, font_res);
      return data;
    }
  }

  return nullptr;
}

static const GlyphData *prv_get_glyph(FontCache *font_cache, Codepoint codepoint,
                                      FontInfo *font_info, bool need_bitmap,
                                      GlyphLocation *location_out) {
  if (location_out) {
    *location_out = (GlyphLocation){};
  }

  if (font_cache->language_generation !=
      atomic_load_explicit(&g_font_language_generation, memory_order_acquire)) {
    text_resources_reset_cache(font_cache);
  }

  if (!font_info->loaded) {
    sys_font_reload_font(font_info);
  }

  // (c) Missing styled Latin letter or digit: draw its plain form, which is still readable.
  const Codepoint plain = prv_plain_latin_codepoint(codepoint);
  const GlyphData *data;
  Codepoint lookup = codepoint;
  while (true) {
    data = prv_find_glyph(font_cache, lookup, font_info, need_bitmap, location_out);
    if (data) {
      return data;
    }
    if (lookup == plain) {
      break;
    }
    lookup = plain;
  }

  // (d) Absent everywhere: fall back to the wildcard (square box) then ' ', looked up in the
  //     PRIMARY font, so a glyph missing from every font still yields the primary font's box or
  //     space. We use the wildcard codepoint from the base font in case the extension pack has
  //     been deleted. The fallback font's own wildcard is deliberately never used: a single
  //     missing-glyph box is the correct indicator.
  const FontInfo *owner = nullptr;
  const FontResource *font_res = nullptr;
  const Codepoint substitutes[] = {font_info->base.md.wildcard_codepoint, ' '};
  for (unsigned int i = 0; i < PBL_ARRAY_SIZE(substitutes); i++) {
    data = prv_get_glyph_in_font(font_cache, substitutes[i], font_info, need_bitmap, &owner,
                                 &font_res);
    if (data) {
      prv_set_location(location_out, font_cache, font_info, owner, font_res);
      return data;
    }
  }
  PBL_LOG_WRN("failed to load glyph, fallback, or wildcard");
  return nullptr;
}

int8_t text_resources_get_glyph_horiz_advance(FontCache *font_cache, const Codepoint codepoint,
                                              FontInfo *font_info) {
  // Metadata only: measuring must not pay the deep bitmap load; render pre-loads it in walk_line().
  const GlyphData *g =
      prv_get_glyph(font_cache, codepoint, font_info, false /* need_bitmap */, nullptr);
  if (!g) {
    return 0;
  }
  return g->header.horiz_advance;
}

const GlyphData *text_resources_get_glyph(FontCache *font_cache, const Codepoint codepoint,
                                          FontInfo *font_info, GlyphLocation *location_out) {
  return prv_get_glyph(font_cache, codepoint, font_info, true /* need_bitmap */, location_out);
}

GRect text_resources_get_glyph_frame(FontCache *font_cache, Codepoint codepoint,
                                     FontInfo *font_info) {
  GlyphLocation location;
  // RLE4 glyphs only know their height once their bitmap is decoded
  const GlyphData *glyph =
      prv_get_glyph(font_cache, codepoint, font_info, true /* need_bitmap */, &location);
  if (!glyph) {
    return GRectZero;
  }
  return GRect(glyph->header.left_offset_px, glyph->header.top_offset_px + location.baseline_adjust,
               glyph->header.width_px, glyph->header.height_px);
}

bool text_resources_glyph_is_color(const GlyphLocation *location) {
  return location->font_res &&
         HAS_FEATURE(location->font_res->md.version, VERSION_FIELD_FEATURE_COLOR);
}

void text_resources_reset_cache(FontCache *font_cache) {
  memset(font_cache->cache_keys, 0, sizeof(font_cache->cache_keys));
  memset(font_cache->cache_data, 0, sizeof(font_cache->cache_data));
  keyed_circular_cache_init(&font_cache->line_cache, font_cache->cache_keys, font_cache->cache_data,
                            sizeof(LineCacheData), LINE_CACHE_SIZE);
  font_cache->glyph_buffer_key = 0;
  font_cache->offset_table_id = -1;
  font_cache->cached_font = NULL;
  font_cache->language_fetched = 0;
  font_cache->language_generation =
      atomic_load_explicit(&g_font_language_generation, memory_order_acquire);
}
