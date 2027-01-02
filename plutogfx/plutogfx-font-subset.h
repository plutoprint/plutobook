#ifndef PLUTOGFX_FONT_SUBSET_H
#define PLUTOGFX_FONT_SUBSET_H

#include "plutogfx-font.h"
#include "plutogfx-array.h"

typedef struct hb_font_t hb_font_t;
typedef struct hb_map_t hb_map_t;

typedef struct {
    int offset;
    int length;
} plutogfx_text_range_t;

PLUTOGFX_ARRAY_TYPEDEF(plutogfx_text_range_t, plutogfx_text_range_array_t);

typedef struct {
    plutogfx_unscaled_font_t* unscaled;
    hb_map_t* glyphs;
    plutogfx_uint16_array_t advances;
    plutogfx_uint16_array_t text;
    plutogfx_text_range_array_t text_ranges;
} plutogfx_font_subset_t;

PLUTOGFX_ARRAY_TYPEDEF(plutogfx_font_subset_t*, plutogfx_font_subset_array_t);

plutogfx_font_subset_t* plutogfx_font_subset_create(const plutogfx_font_t* font);
void plutogfx_font_subset_destroy(plutogfx_font_subset_t* subset);

uint32_t plutogfx_font_subset_map_glyph(const plutogfx_font_subset_t* subset, uint32_t face_glyph);
uint16_t plutogfx_font_subset_get_glyph_advance(const plutogfx_font_subset_t* subset, uint32_t subset_glyph);

int plutogfx_font_subset_get_glyph_text(const plutogfx_font_subset_t* subset, uint32_t subset_glyph, const uint16_t** text);
bool plutogfx_font_subset_has_glyph_text(const plutogfx_font_subset_t* subset, uint32_t subset_glyph);
void plutogfx_font_subset_add_glyph_text_from_cmap(plutogfx_font_subset_t* subset);

void plutogfx_font_subset_add_glyph_run(plutogfx_font_subset_t* subset, const plutogfx_glyph_run_t* glyph_run);

typedef struct {
    char name[64];
    int bbox[4];
    int ascent;
    int descent;
    int cap_height;
    float italic_angle;
} plutogfx_font_descriptor_t;

void plutogfx_font_subset_to_truetype(const plutogfx_font_subset_t* subset,
    plutogfx_byte_array_t* truetype, plutogfx_font_descriptor_t* descriptor);

#endif // PLUTOGFX_FONT_SUBSET_H
