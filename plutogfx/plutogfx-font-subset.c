#include "plutogfx-font-subset.h"
#include "plutogfx-font.h"

#include <hb-ot.h>

#include <assert.h>
#include <math.h>

static const plutogfx_text_range_t empty_text_range = {0, 0};

static void font_subset_add_glyph(plutogfx_font_subset_t* subset, uint32_t face_glyph)
{
    const uint32_t subset_glyph = subset->text_ranges.size;
    hb_map_set(subset->glyphs, face_glyph, subset_glyph);
    plutogfx_array_push(&subset->advances, plutogfx_unscaled_font_get_glyph_advance(subset->unscaled, face_glyph));
    plutogfx_array_push(&subset->text_ranges, empty_text_range);
}

plutogfx_font_subset_t* plutogfx_font_subset_create(const plutogfx_font_t* font)
{
    plutogfx_font_subset_t* subset = malloc(sizeof(plutogfx_font_subset_t));
    subset->unscaled = plutogfx_unscaled_font_create(font);
    subset->glyphs = hb_map_create();
    plutogfx_array_init(&subset->advances);
    plutogfx_array_init(&subset->text);
    plutogfx_array_init(&subset->text_ranges);

    font_subset_add_glyph(subset, 0);
    return subset;
}

void plutogfx_font_subset_destroy(plutogfx_font_subset_t* subset)
{
    plutogfx_unscaled_font_destroy(subset->unscaled);
    hb_map_destroy(subset->glyphs);
    plutogfx_array_destroy(&subset->advances);
    plutogfx_array_destroy(&subset->text);
    plutogfx_array_destroy(&subset->text_ranges);
    free(subset);
}

uint32_t plutogfx_font_subset_map_glyph(const plutogfx_font_subset_t* subset, uint32_t face_glyph)
{
    return hb_map_get(subset->glyphs, face_glyph);
}

uint16_t plutogfx_font_subset_get_glyph_advance(const plutogfx_font_subset_t* subset, uint32_t subset_glyph)
{
    return subset->advances.data[subset_glyph];
}

int plutogfx_font_subset_get_glyph_text(const plutogfx_font_subset_t* subset, uint32_t subset_glyph, const uint16_t** text)
{
    const plutogfx_text_range_t* range = &subset->text_ranges.data[subset_glyph];
    if(text)
        *text = subset->text.data + range->offset;
    return range->length;
}

bool plutogfx_font_subset_has_glyph_text(const plutogfx_font_subset_t* subset, uint32_t subset_glyph)
{
    return subset->text_ranges.data[subset_glyph].length > 0;
}

static void font_subset_set_glyph_text(plutogfx_font_subset_t* subset, uint32_t subset_glyph, const uint16_t* text, int length)
{
    plutogfx_text_range_t* range = &subset->text_ranges.data[subset_glyph];
    range->offset = subset->text.size;
    range->length = length;
    plutogfx_array_append(&subset->text, text, length);
}

void plutogfx_font_subset_add_glyph_text_from_cmap(plutogfx_font_subset_t* subset)
{
    hb_map_t* mapping = hb_map_create();
    hb_set_t* unicodes = hb_set_create();
    hb_face_collect_nominal_glyph_mapping(subset->unscaled->face->hb, mapping, unicodes);

    hb_codepoint_t unicode = HB_SET_VALUE_INVALID;
    while(hb_set_next(unicodes, &unicode)) {
        const hb_codepoint_t face_glyph = hb_map_get(mapping, unicode);
        if(hb_map_has(subset->glyphs, face_glyph)) {
            const uint32_t subset_glyph = hb_map_get(subset->glyphs, face_glyph);
            if(!plutogfx_font_subset_has_glyph_text(subset, subset_glyph)) {
                uint16_t units[2];
                const int length = plutogfx_codepoint_to_utf16(unicode, units);
                font_subset_set_glyph_text(subset, subset_glyph, units, length);
            }
        }
    }

    hb_set_destroy(unicodes);
    hb_map_destroy(mapping);
}

void plutogfx_font_subset_add_glyph_run(plutogfx_font_subset_t* subset, const plutogfx_glyph_run_t* glyph_run)
{
    assert(plutogfx_unscaled_font_matches(subset->unscaled, glyph_run->font));
    for(int i = 0; i < glyph_run->num_glyphs; i++) {
        const uint32_t face_glyph = glyph_run->glyphs[i].index;
        if(!hb_map_has(subset->glyphs, face_glyph)) {
            font_subset_add_glyph(subset, face_glyph);
        }
    }

    plutogfx_cluster_iterator_t it;
    plutogfx_cluster_iterator_init(&it, glyph_run);
    while(plutogfx_cluster_iterator_has_next(&it)) {
        plutogfx_cluster_t cluster;
        plutogfx_cluster_iterator_next(&it, &cluster);
        if(cluster.num_glyphs == 1) {
            const uint32_t face_glyph = glyph_run->glyphs[cluster.glyph_index].index;
            const uint32_t subset_glyph = hb_map_get(subset->glyphs, face_glyph);
            if(subset_glyph && !plutogfx_font_subset_has_glyph_text(subset, subset_glyph)) {
                font_subset_set_glyph_text(subset, subset_glyph, cluster.text, cluster.text_length);
            }
        }
    }
}

typedef struct {
    int16_t x;
    int16_t y;
    bool on_curve;
} tt_point_t;

PLUTOGFX_ARRAY_TYPEDEF(tt_point_t, tt_point_array_t);

typedef struct {
    tt_point_array_t points;
    plutogfx_int_array_t end_points;
    int contour_start;
    float current_x;
    float current_y;
} tt_outline_t;

#define TT_CUBIC_TOLERANCE 0.5f
#define TT_CUBIC_MAX_DEPTH 8

static int16_t tt_coordinate(float value)
{
    const long rounded = lroundf(value);
    if(rounded < INT16_MIN)
        return INT16_MIN;
    if(rounded > INT16_MAX)
        return INT16_MAX;
    return (int16_t)(rounded);
}

static void tt_outline_add_point(tt_outline_t* outline, float x, float y, bool on_curve)
{
    const tt_point_t point = {tt_coordinate(x), tt_coordinate(y), on_curve};
    if(!on_curve && outline->points.size - outline->contour_start >= 2) {
        const tt_point_t* last = &plutogfx_array_back(&outline->points);
        const tt_point_t* control = last - 1;
        if(last->on_curve && !control->on_curve
            && abs(2 * last->x - control->x - point.x) <= 1
            && abs(2 * last->y - control->y - point.y) <= 1) {
            outline->points.size--;
        }
    }

    plutogfx_array_push(&outline->points, point);
    if(on_curve) {
        outline->current_x = x;
        outline->current_y = y;
    }
}

static void tt_outline_close_contour(tt_outline_t* outline)
{
    const int start = outline->contour_start;
    int count = outline->points.size - start;
    if(count >= 2) {
        const tt_point_t* first = &outline->points.data[start];
        const tt_point_t* last = &plutogfx_array_back(&outline->points);
        if(last->on_curve && first->on_curve && last->x == first->x && last->y == first->y) {
            outline->points.size--;
            count--;
        }
    }

    if(count < 2) {
        outline->points.size = start;
    } else {
        plutogfx_array_push(&outline->end_points, outline->points.size - 1);
    }

    outline->contour_start = outline->points.size;
}

static void tt_outline_add_cubic(tt_outline_t* outline, float x0, float y0, float x1, float y1,
    float x2, float y2, float x3, float y3, int depth, bool last)
{
    const float dx = x3 - 3.f * x2 + 3.f * x1 - x0;
    const float dy = y3 - 3.f * y2 + 3.f * y1 - y0;
    const float error = sqrtf(dx * dx + dy * dy) * 0.0481125224f;
    if(error <= TT_CUBIC_TOLERANCE || depth >= TT_CUBIC_MAX_DEPTH) {
        tt_outline_add_point(outline, (3.f * (x1 + x2) - x0 - x3) / 4.f, (3.f * (y1 + y2) - y0 - y3) / 4.f, false);
        if(last)
            tt_outline_add_point(outline, x3, y3, true);
        return;
    }

    const float x01 = (x0 + x1) / 2.f, y01 = (y0 + y1) / 2.f;
    const float x12 = (x1 + x2) / 2.f, y12 = (y1 + y2) / 2.f;
    const float x23 = (x2 + x3) / 2.f, y23 = (y2 + y3) / 2.f;
    const float x012 = (x01 + x12) / 2.f, y012 = (y01 + y12) / 2.f;
    const float x123 = (x12 + x23) / 2.f, y123 = (y12 + y23) / 2.f;
    const float x0123 = (x012 + x123) / 2.f, y0123 = (y012 + y123) / 2.f;
    tt_outline_add_cubic(outline, x0, y0, x01, y01, x012, y012, x0123, y0123, depth + 1, false);
    tt_outline_add_cubic(outline, x0123, y0123, x123, y123, x23, y23, x3, y3, depth + 1, last);
}

static void tt_move_to(hb_draw_funcs_t* funcs, void* closure, hb_draw_state_t* state, float x, float y, void* user_data)
{
    tt_outline_t* outline = closure;
    tt_outline_close_contour(outline);
    tt_outline_add_point(outline, x, y, true);
}

static void tt_line_to(hb_draw_funcs_t* funcs, void* closure, hb_draw_state_t* state, float x, float y, void* user_data)
{
    tt_outline_add_point(closure, x, y, true);
}

static void tt_quad_to(hb_draw_funcs_t* funcs, void* closure, hb_draw_state_t* state,
    float x1, float y1, float x2, float y2, void* user_data)
{
    tt_outline_add_point(closure, x1, y1, false);
    tt_outline_add_point(closure, x2, y2, true);
}

static void tt_cubic_to(hb_draw_funcs_t* funcs, void* closure, hb_draw_state_t* state,
    float x1, float y1, float x2, float y2, float x3, float y3, void* user_data)
{
    tt_outline_t* outline = closure;
    tt_outline_add_cubic(outline, outline->current_x, outline->current_y, x1, y1, x2, y2, x3, y3, 0, true);
}

static void tt_close_path(hb_draw_funcs_t* funcs, void* closure, hb_draw_state_t* state, void* user_data)
{
    tt_outline_close_contour(closure);
}

static hb_draw_funcs_t* tt_draw_funcs_create(void)
{
    hb_draw_funcs_t* funcs = hb_draw_funcs_create();
    hb_draw_funcs_set_move_to_func(funcs, tt_move_to, NULL, NULL);
    hb_draw_funcs_set_line_to_func(funcs, tt_line_to, NULL, NULL);
    hb_draw_funcs_set_quadratic_to_func(funcs, tt_quad_to, NULL, NULL);
    hb_draw_funcs_set_cubic_to_func(funcs, tt_cubic_to, NULL, NULL);
    hb_draw_funcs_set_close_path_func(funcs, tt_close_path, NULL, NULL);
    hb_draw_funcs_make_immutable(funcs);
    return funcs;
}

PLUTOGFX_DEFINE_STATIC_GETTER(hb_draw_funcs_t, tt_get_draw_funcs, tt_draw_funcs_create, hb_draw_funcs_destroy)

static void put_u8(plutogfx_byte_array_t* data, uint32_t value)
{
    plutogfx_array_push(data, (uint8_t)(value));
}

static void put_u16(plutogfx_byte_array_t* data, uint32_t value)
{
    put_u8(data, value >> 8);
    put_u8(data, value);
}

static void put_i16(plutogfx_byte_array_t* data, int value)
{
    put_u16(data, (uint16_t)(value));
}

static void put_u32(plutogfx_byte_array_t* data, uint32_t value)
{
    put_u16(data, value >> 16);
    put_u16(data, value);
}

static void put_zeros(plutogfx_byte_array_t* data, int count)
{
    while(count-- > 0) {
        put_u8(data, 0);
    }
}

static void set_u32(plutogfx_byte_array_t* data, int offset, uint32_t value)
{
    data->data[offset + 0] = value >> 24;
    data->data[offset + 1] = value >> 16;
    data->data[offset + 2] = value >> 8;
    data->data[offset + 3] = value;
}

typedef struct {
    int16_t x_min;
    int16_t y_min;
    int16_t x_max;
    int16_t y_max;
    int num_points;
    int num_contours;
} tt_glyph_info_t;

#define TT_ON_CURVE 0x01
#define TT_X_SHORT 0x02
#define TT_Y_SHORT 0x04
#define TT_X_SAME_OR_POSITIVE 0x10
#define TT_Y_SAME_OR_POSITIVE 0x20
#define TT_OVERLAP_SIMPLE 0x40

static uint8_t tt_coordinate_flag(int delta, uint8_t short_flag, uint8_t same_flag)
{
    if(delta == 0)
        return same_flag;
    if(delta > -256 && delta < 256)
        return short_flag | (delta > 0 ? same_flag : 0);
    return 0;
}

static void tt_put_coordinate(plutogfx_byte_array_t* glyf, int delta, uint8_t short_flag, uint8_t same_flag)
{
    const uint8_t flag = tt_coordinate_flag(delta, short_flag, same_flag);
    if(flag & short_flag) {
        put_u8(glyf, abs(delta));
    } else if(!(flag & same_flag)) {
        put_i16(glyf, delta);
    }
}

static void tt_put_glyph(plutogfx_byte_array_t* glyf, const tt_outline_t* outline, tt_glyph_info_t* info)
{
    memset(info, 0, sizeof(tt_glyph_info_t));

    const int num_points = outline->points.size;
    if(num_points == 0)
        return;
    const tt_point_t* points = outline->points.data;
    info->x_min = info->x_max = points[0].x;
    info->y_min = info->y_max = points[0].y;
    for(int i = 1; i < num_points; i++) {
        info->x_min = PLUTOGFX_MIN(info->x_min, points[i].x);
        info->y_min = PLUTOGFX_MIN(info->y_min, points[i].y);
        info->x_max = PLUTOGFX_MAX(info->x_max, points[i].x);
        info->y_max = PLUTOGFX_MAX(info->y_max, points[i].y);
    }

    info->num_points = num_points;
    info->num_contours = outline->end_points.size;

    put_u16(glyf, info->num_contours);
    put_i16(glyf, info->x_min);
    put_i16(glyf, info->y_min);
    put_i16(glyf, info->x_max);
    put_i16(glyf, info->y_max);
    for(int i = 0; i < info->num_contours; i++)
        put_u16(glyf, outline->end_points.data[i]);
    put_u16(glyf, 0);

    int x = 0, y = 0;
    for(int i = 0; i < num_points; i++) {
        uint8_t flag = points[i].on_curve ? TT_ON_CURVE : 0;
        flag |= tt_coordinate_flag(points[i].x - x, TT_X_SHORT, TT_X_SAME_OR_POSITIVE);
        flag |= tt_coordinate_flag(points[i].y - y, TT_Y_SHORT, TT_Y_SAME_OR_POSITIVE);
        if(i == 0)
            flag |= TT_OVERLAP_SIMPLE;
        put_u8(glyf, flag);
        x = points[i].x;
        y = points[i].y;
    }

    x = 0;
    for(int i = 0; i < num_points; i++) {
        tt_put_coordinate(glyf, points[i].x - x, TT_X_SHORT, TT_X_SAME_OR_POSITIVE);
        x = points[i].x;
    }

    y = 0;
    for(int i = 0; i < num_points; i++) {
        tt_put_coordinate(glyf, points[i].y - y, TT_Y_SHORT, TT_Y_SAME_OR_POSITIVE);
        y = points[i].y;
    }

    while(glyf->size % 4) {
        put_u8(glyf, 0);
    }
}

static void tt_put_name_string(plutogfx_byte_array_t* strings, const char* text)
{
    for(const char* p = text; *p; p++) {
        put_u16(strings, (uint8_t)(*p));
    }
}

static void tt_put_name(plutogfx_byte_array_t* name, const char* font_name)
{
    static const int name_ids[] = {1, 2, 4, 6};

    plutogfx_byte_array_t strings;
    plutogfx_array_init(&strings);

    put_u16(name, 0);
    put_u16(name, 4);
    put_u16(name, 6 + 12 * 4);
    for(int i = 0; i < 4; i++) {
        const int offset = strings.size;
        tt_put_name_string(&strings, name_ids[i] == 2 ? "Regular" : font_name);
        put_u16(name, 3);
        put_u16(name, 1);
        put_u16(name, 0x409);
        put_u16(name, name_ids[i]);
        put_u16(name, strings.size - offset);
        put_u16(name, offset);
    }

    plutogfx_array_append(name, strings.data, strings.size);
    plutogfx_array_destroy(&strings);
}

typedef struct {
    uint32_t tag;
    plutogfx_byte_array_t data;
} tt_table_t;

enum {
    TT_GLYF,
    TT_HEAD,
    TT_HHEA,
    TT_HMTX,
    TT_LOCA,
    TT_MAXP,
    TT_NAME,
    TT_NUM_TABLES
};

static uint32_t tt_checksum(const uint8_t* data, int length)
{
    uint32_t sum = 0;
    for(int i = 0; i < length; i += 4) {
        uint32_t word = 0;
        for(int k = 0; k < 4; k++)
            word = word << 8 | (i + k < length ? data[i + k] : 0);
        sum += word;
    }

    return sum;
}

static void tt_put_sfnt(plutogfx_byte_array_t* sfnt, const tt_table_t* tables, int num_tables)
{
    const int directory_size = 12 + 16 * num_tables;

    assert(sfnt->size == 0);
    int capacity = directory_size;
    for(int i = 0; i < num_tables; i++)
        capacity += (tables[i].data.size + 3) & ~3;
    plutogfx_array_reserve(sfnt, capacity);

    int entry_selector = 0;
    while((2 << entry_selector) <= num_tables)
        entry_selector++;
    const int search_range = 16 << entry_selector;
    put_u32(sfnt, 0x00010000);
    put_u16(sfnt, num_tables);
    put_u16(sfnt, search_range);
    put_u16(sfnt, entry_selector);
    put_u16(sfnt, num_tables * 16 - search_range);

    int offset = directory_size;
    int head_offset = 0;
    for(int i = 0; i < num_tables; i++) {
        const tt_table_t* table = &tables[i];
        put_u32(sfnt, table->tag);
        put_u32(sfnt, tt_checksum(table->data.data, table->data.size));
        put_u32(sfnt, offset);
        put_u32(sfnt, table->data.size);
        if(table->tag == HB_TAG('h','e','a','d'))
            head_offset = offset;
        offset += (table->data.size + 3) & ~3;
    }

    for(int i = 0; i < num_tables; i++) {
        const int size = tables[i].data.size;
        plutogfx_array_append(sfnt, tables[i].data.data, size);
        put_zeros(sfnt, ((size + 3) & ~3) - size);
    }

    set_u32(sfnt, head_offset + 8, 0xB1B0AFBA - tt_checksum(sfnt->data, sfnt->size));
}

static bool is_name_char(char cc)
{
    return cc > 32 && cc < 127 && strchr("()<>[]{}/%#", cc) == NULL;
}

static void tt_get_postscript_name(const plutogfx_unscaled_font_t* unscaled, char* name, unsigned int size)
{
    unsigned int length = size;
    hb_ot_name_get_utf8(unscaled->face->hb, HB_OT_NAME_ID_POSTSCRIPT_NAME, HB_LANGUAGE_INVALID, &length, name);
    if(length == 0) {
        strcpy(name, "Font");
        return;
    }

    for(unsigned int i = 0; i < length; i++) {
        if(!is_name_char(name[i])) {
            name[i] = '-';
        }
    }
}

static void tt_generate_font(const plutogfx_unscaled_font_t* unscaled, const uint32_t* glyphs, int num_glyphs, const uint16_t* advances,
    plutogfx_byte_array_t* truetype, plutogfx_font_descriptor_t* descriptor)
{
    memset(descriptor, 0, sizeof(plutogfx_font_descriptor_t));

    tt_table_t tables[TT_NUM_TABLES];
    for(int i = 0; i < TT_NUM_TABLES; i++) {
        plutogfx_array_init(&tables[i].data);
    }

    tables[TT_GLYF].tag = HB_TAG('g','l','y','f');
    tables[TT_HEAD].tag = HB_TAG('h','e','a','d');
    tables[TT_HHEA].tag = HB_TAG('h','h','e','a');
    tables[TT_HMTX].tag = HB_TAG('h','m','t','x');
    tables[TT_LOCA].tag = HB_TAG('l','o','c','a');
    tables[TT_MAXP].tag = HB_TAG('m','a','x','p');
    tables[TT_NAME].tag = HB_TAG('n','a','m','e');

    plutogfx_byte_array_t* glyf = &tables[TT_GLYF].data;
    plutogfx_byte_array_t* hmtx = &tables[TT_HMTX].data;
    plutogfx_byte_array_t* loca = &tables[TT_LOCA].data;

    tt_outline_t outline;
    plutogfx_array_init(&outline.points);
    plutogfx_array_init(&outline.end_points);

    int x_min = 0, y_min = 0, x_max = 0, y_max = 0;
    int max_points = 0, max_contours = 0;
    int advance_max = 0, min_lsb = 0, min_rsb = 0, max_extent = 0;
    bool has_bounds = false;

    plutogfx_int_array_t offsets;
    plutogfx_array_init(&offsets);
    plutogfx_array_reserve(&offsets, num_glyphs + 1);

    hb_draw_funcs_t* funcs = tt_get_draw_funcs();
    for(int i = 0; i < num_glyphs; i++) {
        const uint32_t glyph = glyphs[i];
        outline.contour_start = 0;
        outline.current_x = outline.current_y = 0.f;
        plutogfx_array_clear(&outline.points);
        plutogfx_array_clear(&outline.end_points);
        if(!plutogfx_unscaled_font_has_color_glyph(unscaled, glyph))
            hb_font_draw_glyph(unscaled->hb, glyph, funcs, &outline);
        tt_outline_close_contour(&outline);

        tt_glyph_info_t glyph_info;
        plutogfx_array_push(&offsets, glyf->size);
        tt_put_glyph(glyf, &outline, &glyph_info);

        const int advance = advances[i];
        const int lsb = glyph_info.num_points ? glyph_info.x_min : 0;
        const int rsb = advance - glyph_info.x_max;

        put_u16(hmtx, advance);
        put_i16(hmtx, lsb);

        advance_max = PLUTOGFX_MAX(advance_max, advance);
        if(glyph_info.num_points == 0)
            continue;
        if(!has_bounds) {
            x_min = glyph_info.x_min;
            y_min = glyph_info.y_min;
            x_max = glyph_info.x_max;
            y_max = glyph_info.y_max;
            min_lsb = lsb;
            min_rsb = rsb;
            max_extent = glyph_info.x_max;
            has_bounds = true;
        } else {
            x_min = PLUTOGFX_MIN(x_min, glyph_info.x_min);
            y_min = PLUTOGFX_MIN(y_min, glyph_info.y_min);
            x_max = PLUTOGFX_MAX(x_max, glyph_info.x_max);
            y_max = PLUTOGFX_MAX(y_max, glyph_info.y_max);
            min_lsb = PLUTOGFX_MIN(min_lsb, lsb);
            min_rsb = PLUTOGFX_MIN(min_rsb, rsb);
            max_extent = PLUTOGFX_MAX(max_extent, glyph_info.x_max);
        }

        max_points = PLUTOGFX_MAX(max_points, glyph_info.num_points);
        max_contours = PLUTOGFX_MAX(max_contours, glyph_info.num_contours);
    }

    plutogfx_array_push(&offsets, glyf->size);

    const bool short_loca = glyf->size < 0x20000;
    for(int i = 0; i < offsets.size; i++) {
        if(short_loca) {
            put_u16(loca, offsets.data[i] / 2);
        } else {
            put_u32(loca, offsets.data[i]);
        }
    }

    plutogfx_array_destroy(&offsets);
    plutogfx_array_destroy(&outline.points);
    plutogfx_array_destroy(&outline.end_points);

    hb_font_extents_t extents;
    hb_font_get_extents_for_direction(unscaled->hb, HB_DIRECTION_LTR, &extents);

    plutogfx_byte_array_t* head = &tables[TT_HEAD].data;
    put_u32(head, 0x00010000);
    put_u32(head, 0x00010000);
    put_u32(head, 0);
    put_u32(head, 0x5F0F3CF5);
    put_u16(head, 0x000B);
    put_u16(head, unscaled->units_per_em);
    put_zeros(head, 16);
    put_i16(head, x_min);
    put_i16(head, y_min);
    put_i16(head, x_max);
    put_i16(head, y_max);
    put_u16(head, 0);
    put_u16(head, 8);
    put_u16(head, 2);
    put_u16(head, short_loca ? 0 : 1);
    put_u16(head, 0);

    plutogfx_byte_array_t* hhea = &tables[TT_HHEA].data;
    put_u32(hhea, 0x00010000);
    put_i16(hhea, tt_coordinate(extents.ascender));
    put_i16(hhea, tt_coordinate(extents.descender));
    put_i16(hhea, tt_coordinate(extents.line_gap));
    put_u16(hhea, advance_max);
    put_i16(hhea, min_lsb);
    put_i16(hhea, min_rsb);
    put_i16(hhea, max_extent);
    put_u16(hhea, 1);
    put_zeros(hhea, 2 + 2 + 8 + 2);
    put_u16(hhea, num_glyphs);

    plutogfx_byte_array_t* maxp = &tables[TT_MAXP].data;
    put_u32(maxp, 0x00010000);
    put_u16(maxp, num_glyphs);
    put_u16(maxp, max_points);
    put_u16(maxp, max_contours);
    put_zeros(maxp, 4);
    put_u16(maxp, 2);
    put_zeros(maxp, 16);

    plutogfx_byte_array_t* name = &tables[TT_NAME].data;
    tt_get_postscript_name(unscaled, descriptor->name, sizeof(descriptor->name));
    tt_put_name(name, descriptor->name);

    tt_put_sfnt(truetype, tables, TT_NUM_TABLES);
    for(int i = 0; i < TT_NUM_TABLES; i++) {
        plutogfx_array_destroy(&tables[i].data);
    }

    descriptor->bbox[0] = x_min;
    descriptor->bbox[1] = y_min;
    descriptor->bbox[2] = x_max;
    descriptor->bbox[3] = y_max;

    descriptor->ascent = extents.ascender;
    descriptor->descent = extents.descender;

    hb_position_t cap_height = 0;
    hb_ot_metrics_get_position_with_fallback(unscaled->hb, HB_OT_METRICS_TAG_CAP_HEIGHT, &cap_height);

    descriptor->cap_height = cap_height;
    descriptor->italic_angle = hb_style_get_value(unscaled->hb, HB_STYLE_TAG_SLANT_ANGLE);
}

void plutogfx_font_subset_to_truetype(const plutogfx_font_subset_t* subset,
    plutogfx_byte_array_t* truetype, plutogfx_font_descriptor_t* descriptor)
{
    const int num_glyphs = hb_map_get_population(subset->glyphs);
    uint32_t* face_glyphs = malloc(num_glyphs * sizeof(uint32_t));

    int index = -1;
    hb_codepoint_t face_glyph, subset_glyph;
    while(hb_map_next(subset->glyphs, &index, &face_glyph, &subset_glyph))
        face_glyphs[subset_glyph] = face_glyph;
    tt_generate_font(subset->unscaled, face_glyphs, num_glyphs, subset->advances.data, truetype, descriptor);
    free(face_glyphs);
}
