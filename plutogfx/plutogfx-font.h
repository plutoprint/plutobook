#ifndef PLUTOGFX_FONT_H
#define PLUTOGFX_FONT_H

#include "plutogfx.h"
#include "plutogfx-atomic.h"

typedef struct hb_face_t hb_face_t;

struct _plutogfx_font_face {
    plutogfx_ref_count_t ref_count;
    hb_face_t* hb;
    bool has_color;
};

typedef struct hb_font_t hb_font_t;

struct _plutogfx_font {
    plutogfx_ref_count_t ref_count;
    plutogfx_font_face_t* face;
    hb_font_t* hb;
    float size;
    float slant;
    float embolden;
    plutogfx_font_metrics_t metrics;
};

typedef struct {
    plutogfx_ref_count_t ref_count;
    plutogfx_font_face_t* face;
    hb_font_t* hb;
    int units_per_em;
    float embolden;
    float* coords;
    unsigned int num_coords;
} plutogfx_unscaled_font_t;

plutogfx_unscaled_font_t* plutogfx_unscaled_font_create(const plutogfx_font_t* font);
plutogfx_unscaled_font_t* plutogfx_unscaled_font_reference(plutogfx_unscaled_font_t* unscaled);
void plutogfx_unscaled_font_destroy(plutogfx_unscaled_font_t* unscaled);

bool plutogfx_unscaled_font_matches(const plutogfx_unscaled_font_t* unscaled, const plutogfx_font_t* font);

int plutogfx_unscaled_font_get_glyph_advance(const plutogfx_unscaled_font_t* unscaled, uint32_t glyph);
bool plutogfx_unscaled_font_has_color_glyph(const plutogfx_unscaled_font_t* unscaled, uint32_t glyph);

#endif // PLUTOGFX_FONT_H
