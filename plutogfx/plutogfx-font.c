#include "plutogfx-font.h"
#include "plutogfx-array.h"
#include "plutogfx-woff.h"

#include <hb-ot.h>

#include <stdlib.h>
#include <string.h>

static bool has_woff_signature(const char* data, unsigned int length)
{
    return length >= 4 && (memcmp(data, "wOFF", 4) == 0 || memcmp(data, "wOF2", 4) == 0);
}

static hb_face_t* create_hb_face(hb_blob_t* blob, int index)
{
    if(index < 0) {
        plutogfx_set_error_message("font error: invalid face index %d", index);
        hb_blob_destroy(blob);
        return NULL;
    }

    unsigned int face_index = index & 0xFFFF;

    unsigned int length;
    const char* data = hb_blob_get_data(blob, &length);
    if(has_woff_signature(data, length)) {
        uint32_t sfnt_length;
        uint8_t* sfnt = plutogfx_woff_decode((const uint8_t*)data, length, face_index, &sfnt_length);
        hb_blob_destroy(blob);
        if(sfnt == NULL)
            return NULL;
        blob = hb_blob_create((const char*)sfnt, sfnt_length, HB_MEMORY_MODE_READONLY, sfnt, free);
        index &= ~0xFFFF;
        face_index = 0;
    }

    unsigned int num_faces = hb_face_count(blob);
    if(num_faces == 0) {
        plutogfx_set_error_message("font error: unsupported font format");
        hb_blob_destroy(blob);
        return NULL;
    }

    if(face_index >= num_faces) {
        plutogfx_set_error_message("font error: invalid face index %d (font has %u faces)", index, num_faces);
        hb_blob_destroy(blob);
        return NULL;
    }

    hb_face_t* face = hb_face_create(blob, index);
    if(hb_face_get_glyph_count(face) == 0) {
        plutogfx_set_error_message("font error: face %d has no glyphs", index);
        hb_face_destroy(face);
        hb_blob_destroy(blob);
        return NULL;
    }

    hb_face_make_immutable(face);
    hb_blob_destroy(blob);
    return face;
}

static plutogfx_font_face_t* create_font_face(hb_face_t* hb)
{
    if(hb == NULL)
        return NULL;
    plutogfx_font_face_t* face = malloc(sizeof(plutogfx_font_face_t));
    plutogfx_init_reference(face);
    face->hb = hb;
    face->has_color = hb_ot_color_has_layers(hb) || hb_ot_color_has_paint(hb)
        || hb_ot_color_has_png(hb) || hb_ot_color_has_svg(hb);
    return face;
}

plutogfx_font_face_t* plutogfx_font_face_create_from_data(const void* data, uint32_t length, int index,
    plutogfx_destroy_func_t destroy_func, void* closure)
{
    hb_blob_t* blob = hb_blob_create_or_fail(data, length, HB_MEMORY_MODE_READONLY, closure, destroy_func);
    if(blob == NULL) {
        plutogfx_set_error_message("font error: out of memory");
        return NULL;
    }

    return create_font_face(create_hb_face(blob, index));
}

plutogfx_font_face_t* plutogfx_font_face_create_from_file(const char* filename, int index)
{
    hb_blob_t* blob = hb_blob_create_from_file_or_fail(filename);
    if(blob == NULL) {
        plutogfx_set_error_message("font error: failed to load file");
        return NULL;
    }

    return create_font_face(create_hb_face(blob, index));
}

bool plutogfx_font_face_has_color(const plutogfx_font_face_t* face)
{
    return face->has_color;
}

plutogfx_font_face_t* plutogfx_font_face_reference(plutogfx_font_face_t* face)
{
    plutogfx_increment_reference(face);
    return face;
}

int plutogfx_font_face_get_reference_count(const plutogfx_font_face_t* face)
{
    return plutogfx_get_reference_count(face);
}

void plutogfx_font_face_destroy(plutogfx_font_face_t* face)
{
    if(plutogfx_destroy_reference(face)) {
        hb_face_destroy(face->hb);
        free(face);
    }
}

bool plutogfx_font_feature_from_string(const char* str, int length, plutogfx_font_feature_t* feature)
{
    hb_feature_t hb_feature;
    if(!hb_feature_from_string(str, length, &hb_feature))
        return false;
    feature->tag = hb_feature.tag;
    feature->value = hb_feature.value;
    return true;
}

bool plutogfx_font_variation_from_string(const char* str, int length, plutogfx_font_variation_t* variation)
{
    hb_variation_t hb_variation;
    if(!hb_variation_from_string(str, length, &hb_variation))
        return false;
    variation->tag = hb_variation.tag;
    variation->value = hb_variation.value;
    return true;
}

#define PLUTOGFX_HB_SCALE 65536.0

#define PLUTOGFX_FLOAT_TO_HB(v) ((hb_position_t)((v) * PLUTOGFX_HB_SCALE + ((v) < 0 ? -0.5 : 0.5)))
#define PLUTOGFX_HB_TO_FLOAT(v) ((float)((v) / PLUTOGFX_HB_SCALE))

static void font_set_variations(hb_font_t* font, const plutogfx_font_variation_t* variations, int num_variations)
{
    if(num_variations == 0)
        return;
    hb_variation_t* hb_variations = malloc(num_variations * sizeof(hb_variation_t));
    for(int i = 0; i < num_variations; i++) {
        hb_variations[i].tag = variations[i].tag;
        hb_variations[i].value = variations[i].value;
    }

    hb_font_set_variations(font, hb_variations, num_variations);
    free(hb_variations);
}

plutogfx_font_t* plutogfx_font_create(plutogfx_font_face_t* face, float size, float slant, float embolden,
    const plutogfx_font_variation_t* variations, int num_variations)
{
    const int scale = PLUTOGFX_FLOAT_TO_HB(size);

    hb_font_t* hb_font = hb_font_create(face->hb);
    hb_font_set_scale(hb_font, scale, scale);
    hb_font_set_synthetic_slant(hb_font, slant);
    hb_font_set_synthetic_bold(hb_font, embolden, embolden, false);
    font_set_variations(hb_font, variations, num_variations);
    hb_font_make_immutable(hb_font);

    plutogfx_font_t* font = malloc(sizeof(plutogfx_font_t));
    plutogfx_init_reference(font);
    font->face = plutogfx_font_face_reference(face);
    font->hb = hb_font;
    font->size = size;
    font->slant = slant;
    font->embolden = embolden;
    return font;
}

plutogfx_font_face_t* plutogfx_font_get_face(const plutogfx_font_t* font)
{
    return font->face;
}

float plutogfx_font_get_size(const plutogfx_font_t* font)
{
    return font->size;
}

float plutogfx_font_get_slant(const plutogfx_font_t* font)
{
    return font->slant;
}

float plutogfx_font_get_embolden(const plutogfx_font_t* font)
{
    return font->embolden;
}

static float font_metric(const plutogfx_font_t* font, hb_ot_metrics_tag_t tag)
{
    hb_position_t value = 0;
    hb_ot_metrics_get_position_with_fallback(font->hb, tag, &value);
    return PLUTOGFX_HB_TO_FLOAT(value);
}

void plutogfx_font_get_metrics(const plutogfx_font_t* font, plutogfx_font_metrics_t* metrics)
{
    metrics->ascent = font_metric(font, HB_OT_METRICS_TAG_HORIZONTAL_ASCENDER);
    metrics->descent = -font_metric(font, HB_OT_METRICS_TAG_HORIZONTAL_DESCENDER);
    metrics->line_gap = font_metric(font, HB_OT_METRICS_TAG_HORIZONTAL_LINE_GAP);
    metrics->x_height = font_metric(font, HB_OT_METRICS_TAG_X_HEIGHT);
    metrics->cap_height = font_metric(font, HB_OT_METRICS_TAG_CAP_HEIGHT);
    metrics->underline_position = -font_metric(font, HB_OT_METRICS_TAG_UNDERLINE_OFFSET);
    metrics->underline_thickness = font_metric(font, HB_OT_METRICS_TAG_UNDERLINE_SIZE);
    metrics->strikeout_position = font_metric(font, HB_OT_METRICS_TAG_STRIKEOUT_OFFSET);
    metrics->strikeout_thickness = font_metric(font, HB_OT_METRICS_TAG_STRIKEOUT_SIZE);
}

uint32_t plutogfx_font_get_glyph(const plutogfx_font_t* font, uint32_t codepoint)
{
    hb_codepoint_t glyph = 0;
    hb_font_get_nominal_glyph(font->hb, codepoint, &glyph);
    return glyph;
}

float plutogfx_font_get_glyph_advance(const plutogfx_font_t* font, uint32_t glyph)
{
    return PLUTOGFX_HB_TO_FLOAT(hb_font_get_glyph_h_advance(font->hb, glyph));
}

plutogfx_font_t* plutogfx_font_reference(plutogfx_font_t* font)
{
    plutogfx_increment_reference(font);
    return font;
}

int plutogfx_font_get_reference_count(const plutogfx_font_t* font)
{
    return plutogfx_get_reference_count(font);
}

void plutogfx_font_destroy(plutogfx_font_t* font)
{
    if(plutogfx_destroy_reference(font)) {
        plutogfx_font_face_destroy(font->face);
        hb_font_destroy(font->hb);
        free(font);
    }
}

plutogfx_unscaled_font_t* plutogfx_unscaled_font_create(const plutogfx_font_t* font)
{
    plutogfx_unscaled_font_t* unscaled = malloc(sizeof(plutogfx_unscaled_font_t));
    unscaled->face = plutogfx_font_face_reference(font->face);
    unscaled->hb = hb_font_create(font->face->hb);
    unscaled->units_per_em = hb_face_get_upem(font->face->hb);
    unscaled->embolden = font->embolden;

    unsigned int num_coords = 0;
    const float* coords = hb_font_get_var_coords_design(font->hb, &num_coords);
    hb_font_set_synthetic_bold(unscaled->hb, unscaled->embolden, unscaled->embolden, false);
    hb_font_set_var_coords_design(unscaled->hb, coords, num_coords);
    hb_font_make_immutable(unscaled->hb);
    return unscaled;
}

void plutogfx_unscaled_font_destroy(plutogfx_unscaled_font_t* unscaled)
{
    plutogfx_font_face_destroy(unscaled->face);
    hb_font_destroy(unscaled->hb);
    free(unscaled);
}

bool plutogfx_unscaled_font_matches(const plutogfx_unscaled_font_t* unscaled, const plutogfx_font_t* font)
{
    unsigned int num_coords = 0;
    unsigned int unscaled_num_coords = 0;
    const float* coords = hb_font_get_var_coords_design(font->hb, &num_coords);
    const float* unscaled_coords = hb_font_get_var_coords_design(unscaled->hb, &unscaled_num_coords);
    return unscaled->face == font->face && unscaled->embolden == font->embolden && unscaled_num_coords == num_coords
        && (num_coords == 0 || memcmp(unscaled_coords, coords, num_coords * sizeof(float)) == 0);
}

uint16_t plutogfx_unscaled_font_get_glyph_advance(const plutogfx_unscaled_font_t* unscaled, uint32_t glyph)
{
    const int advance = hb_font_get_glyph_h_advance(unscaled->hb, glyph);
    return advance > 0 ? (advance > 0xFFFF ? 0xFFFF : advance) : 0;
}

bool plutogfx_unscaled_font_has_color_glyph(const plutogfx_unscaled_font_t* unscaled, uint32_t glyph)
{
    if(!unscaled->face->has_color)
        return false;
    hb_face_t* face = unscaled->face->hb;
    if(hb_ot_color_glyph_has_paint(face, glyph)
        || hb_ot_color_glyph_get_layers(face, glyph, 0, NULL, NULL) > 0)
        return true;
    hb_blob_t* svg = hb_ot_color_glyph_reference_svg(face, glyph);
    bool has_color = hb_blob_get_length(svg) > 0;
    hb_blob_destroy(svg);
    if(!has_color) {
        hb_blob_t* png = hb_ot_color_glyph_reference_png(unscaled->hb, glyph);
        has_color = hb_blob_get_length(png) > 0;
        hb_blob_destroy(png);
    }

    return has_color;
}

PLUTOGFX_ARRAY_TYPEDEF(hb_feature_t, plutogfx_hb_feature_array_t);
PLUTOGFX_ARRAY_TYPEDEF(plutogfx_text_shape_glyph_t, plutogfx_text_shape_glyph_array_t);

struct _plutogfx_text_shaper {
    hb_buffer_t* buffer;
    plutogfx_hb_feature_array_t features;
    plutogfx_text_shape_glyph_array_t glyphs;
};

plutogfx_text_shaper_t* plutogfx_text_shaper_create(void)
{
    plutogfx_text_shaper_t* shaper = malloc(sizeof(plutogfx_text_shaper_t));
    shaper->buffer = hb_buffer_create();
    plutogfx_array_init(&shaper->features);
    plutogfx_array_init(&shaper->glyphs);
    return shaper;
}

void plutogfx_text_shaper_destroy(plutogfx_text_shaper_t* shaper)
{
    if(shaper == NULL)
        return;
    hb_buffer_destroy(shaper->buffer);
    plutogfx_array_destroy(&shaper->features);
    plutogfx_array_destroy(&shaper->glyphs);
    free(shaper);
}

const plutogfx_text_shape_glyph_t* plutogfx_shape_text(plutogfx_text_shaper_t* shaper, const plutogfx_text_shape_options_t* options,
    const plutogfx_font_t* font, const uint16_t* text, int text_length, int offset, int length, int* num_glyphs)
{
    hb_buffer_reset(shaper->buffer);
    hb_buffer_add_utf16(shaper->buffer, text, text_length, offset, length);
    hb_buffer_set_direction(shaper->buffer, options->direction == PLUTOGFX_TEXT_DIRECTION_RTL ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    if(options->script)
        hb_buffer_set_script(shaper->buffer, hb_script_from_string(options->script, -1));
    if(options->language)
        hb_buffer_set_language(shaper->buffer, hb_language_from_string(options->language, -1));
    hb_buffer_guess_segment_properties(shaper->buffer);

    plutogfx_array_reserve(&shaper->features, options->num_features);
    for(int i = 0; i < options->num_features; i++) {
        hb_feature_t* feature = &shaper->features.data[i];
        feature->tag = options->features[i].tag;
        feature->value = options->features[i].value;
        feature->start = HB_FEATURE_GLOBAL_START;
        feature->end = HB_FEATURE_GLOBAL_END;
    }

    shaper->features.size = options->num_features;
    hb_shape(font->hb, shaper->buffer, shaper->features.data, shaper->features.size);

    unsigned int count = 0;
    const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(shaper->buffer, &count);
    const hb_glyph_position_t* positions = hb_buffer_get_glyph_positions(shaper->buffer, NULL);

    plutogfx_array_reserve(&shaper->glyphs, count);
    for(unsigned int i = 0; i < count; i++) {
        plutogfx_text_shape_glyph_t* glyph = &shaper->glyphs.data[i];
        glyph->index = infos[i].codepoint;
        glyph->cluster = infos[i].cluster;
        glyph->advance = PLUTOGFX_HB_TO_FLOAT(positions[i].x_advance);
        glyph->x_offset = PLUTOGFX_HB_TO_FLOAT(positions[i].x_offset);
        glyph->y_offset = -PLUTOGFX_HB_TO_FLOAT(positions[i].y_offset);
    }

    shaper->glyphs.size = count;
    *num_glyphs = count;
    return shaper->glyphs.data;
}

void plutogfx_cluster_iterator_init(plutogfx_cluster_iterator_t* it, const plutogfx_glyph_run_t* glyph_run)
{
    it->glyph_run = glyph_run;
    it->glyph_index = 0;
}

bool plutogfx_cluster_iterator_has_next(const plutogfx_cluster_iterator_t* it)
{
    return it->glyph_index < it->glyph_run->num_glyphs;
}

void plutogfx_cluster_iterator_next(plutogfx_cluster_iterator_t* it, plutogfx_cluster_t* cluster)
{
    const plutogfx_glyph_run_t* glyph_run = it->glyph_run;
    const plutogfx_glyph_t* glyphs = glyph_run->glyphs;
    const int num_glyphs = glyph_run->num_glyphs;
    const int first = it->glyph_index;
    const uint32_t start = glyphs[first].cluster;
    int next = first + 1;
    while(next < num_glyphs && glyphs[next].cluster == start)
        next++;
    uint32_t end = glyph_run->text_length;
    if(first > 0 && glyphs[first - 1].cluster > start)
        end = glyphs[first - 1].cluster;
    if(next < num_glyphs && glyphs[next].cluster > start && glyphs[next].cluster < end)
        end = glyphs[next].cluster;
    cluster->text = glyph_run->text + start;
    cluster->text_length = end - start;
    cluster->glyph_index = first;
    cluster->num_glyphs = next - first;
    it->glyph_index = next;
}
