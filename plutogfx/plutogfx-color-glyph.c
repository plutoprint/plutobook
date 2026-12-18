#include "plutogfx-color-glyph.h"
#include "plutogfx-otsvg.h"

#include <hb-ot.h>
#include <zlib.h>

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void push_transform(hb_paint_funcs_t* funcs, void* paint_data,
    float xx, float yx, float xy, float yy, float dx, float dy, void* user_data)
{
    plutogfx_canvas_t* canvas = paint_data;
    plutogfx_matrix_t matrix = PLUTOGFX_MAKE_MATRIX(xx, yx, xy, yy, dx, dy);
    plutogfx_canvas_save(canvas);
    plutogfx_canvas_transform(canvas, &matrix);
}

static void pop_transform(hb_paint_funcs_t* funcs, void* paint_data, void* user_data)
{
    plutogfx_canvas_t* canvas = paint_data;
    plutogfx_canvas_restore(canvas);
}

static hb_bool_t paint_image(hb_paint_funcs_t* funcs, void* paint_data, hb_blob_t* blob,
    unsigned int width, unsigned int height, hb_tag_t format, float slant, hb_glyph_extents_t* extents, void* user_data)
{
    if(format != HB_PAINT_IMAGE_FORMAT_PNG) {
        return false;
    }

    unsigned int length = 0;
    const char* data = hb_blob_get_data(blob, &length);
    plutogfx_image_t* image = plutogfx_image_load_from_png((const uint8_t*)(data), length);
    if(image == NULL) {
        return false;
    }

    float image_width = plutogfx_image_get_width(image);
    float image_height = plutogfx_image_get_height(image);
    if(image_width <= 0 || image_height <= 0) {
        plutogfx_image_destroy(image);
        return false;
    }

    plutogfx_canvas_t* canvas = paint_data;
    plutogfx_canvas_save(canvas);
    plutogfx_canvas_translate(canvas, extents->x_bearing, extents->y_bearing);
    plutogfx_canvas_scale(canvas, extents->width / image_width, extents->height / image_height);

    plutogfx_rect_t rect = PLUTOGFX_MAKE_RECT(0, 0, image_width, image_height);
    plutogfx_canvas_draw_image(canvas, image, &rect, &rect, 1.f, PLUTOGFX_BLEND_MODE_NORMAL);
    plutogfx_canvas_restore(canvas);
    plutogfx_image_destroy(image);
    return true;
}

static void path_move_to(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x, float y, void* user_data)
{
    plutogfx_path_move_to(draw_data, x, y);
}

static void path_line_to(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x, float y, void* user_data)
{
    plutogfx_path_line_to(draw_data, x, y);
}

static void path_quad_to(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x1, float y1, float x2, float y2, void* user_data)
{
    plutogfx_path_quad_to(draw_data, x1, y1, x2, y2);
}

static void path_cubic_to(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x1, float y1, float x2, float y2, float x3, float y3, void* user_data)
{
    plutogfx_path_cubic_to(draw_data, x1, y1, x2, y2, x3, y3);
}

static void path_close(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state, void* user_data)
{
    plutogfx_path_close(draw_data);
}

static hb_draw_funcs_t* create_draw_funcs(void)
{
    hb_draw_funcs_t* funcs = hb_draw_funcs_create();
    hb_draw_funcs_set_move_to_func(funcs, path_move_to, NULL, NULL);
    hb_draw_funcs_set_line_to_func(funcs, path_line_to, NULL, NULL);
    hb_draw_funcs_set_quadratic_to_func(funcs, path_quad_to, NULL, NULL);
    hb_draw_funcs_set_cubic_to_func(funcs, path_cubic_to, NULL, NULL);
    hb_draw_funcs_set_close_path_func(funcs, path_close, NULL, NULL);
    hb_draw_funcs_make_immutable(funcs);
    return funcs;
}

PLUTOGFX_DEFINE_STATIC_GETTER(hb_draw_funcs_t, get_draw_funcs, create_draw_funcs, hb_draw_funcs_destroy)

static void push_clip_glyph(hb_paint_funcs_t* funcs, void* paint_data,
    hb_codepoint_t glyph, hb_font_t* font, void* user_data)
{
    plutogfx_canvas_t* canvas = paint_data;
    plutogfx_path_t* path = plutogfx_path_create();
    hb_font_draw_glyph(font, glyph, get_draw_funcs(), path);

    plutogfx_canvas_save(canvas);
    plutogfx_canvas_clip_path(canvas, path, PLUTOGFX_FILL_RULE_NON_ZERO);
    plutogfx_path_destroy(path);
}

static void push_clip_rectangle(hb_paint_funcs_t* funcs, void* paint_data,
    float xmin, float ymin, float xmax, float ymax, void* user_data)
{
    plutogfx_canvas_t* canvas = paint_data;
    plutogfx_rect_t rect = PLUTOGFX_MAKE_RECT(xmin, ymin, xmax - xmin, ymax - ymin);
    plutogfx_canvas_save(canvas);
    plutogfx_canvas_clip_rect(canvas, &rect);
}

static void pop_clip(hb_paint_funcs_t* funcs, void* paint_data, void* user_data)
{
    plutogfx_canvas_t* canvas = paint_data;
    plutogfx_canvas_restore(canvas);
}

static void fill_clip(plutogfx_canvas_t* canvas, const plutogfx_paint_t* paint)
{
    plutogfx_matrix_t matrix;
    plutogfx_canvas_get_matrix(canvas, &matrix);

    plutogfx_matrix_t inverse;
    plutogfx_matrix_invert(&matrix, &inverse);

    plutogfx_rect_t rect;
    plutogfx_canvas_get_clip_extents(canvas, &rect);
    plutogfx_matrix_map_rect(&inverse, &rect, &rect);
    plutogfx_canvas_draw_rect(canvas, &rect, NULL, paint);
}

static plutogfx_color_t make_color(hb_color_t value)
{
    return PLUTOGFX_MAKE_RGBA(hb_color_get_red(value),
                              hb_color_get_green(value),
                              hb_color_get_blue(value),
                              hb_color_get_alpha(value));
}

static void paint_color(hb_paint_funcs_t* funcs, void* paint_data,
    hb_bool_t is_foreground, hb_color_t color, void* user_data)
{
    plutogfx_canvas_t* canvas = paint_data;
    plutogfx_paint_t paint;
    paint.color = make_color(color);
    paint.shader = NULL;
    paint.opacity = 1.f;
    paint.blend_mode = PLUTOGFX_BLEND_MODE_NORMAL;
    fill_clip(canvas, &paint);
}

static void fill_clip_with_shader(plutogfx_canvas_t* canvas, plutogfx_shader_t* shader)
{
    if(shader == NULL)
        return;
    plutogfx_paint_t paint;
    paint.color = PLUTOGFX_BLACK_COLOR;
    paint.shader = shader;
    paint.opacity = 1.f;
    paint.blend_mode = PLUTOGFX_BLEND_MODE_NORMAL;
    fill_clip(canvas, &paint);
}

static bool color_stops_share_offset(const hb_color_stop_t* stops, unsigned int count)
{
    for(unsigned int i = 1; i < count; i++) {
        if(stops[i].offset != stops[0].offset) {
            return false;
        }
    }

    return true;
}

static bool give_color_line_length(hb_color_stop_t* stops, unsigned int* count, hb_paint_extend_t extend)
{
    if(!color_stops_share_offset(stops, *count))
        return true;
    if(extend != HB_PAINT_EXTEND_PAD)
        return false;
    hb_color_stop_t first = stops[0];
    hb_color_stop_t last = stops[*count - 1];
    unsigned int length = 0;
    stops[length] = first;
    stops[length++].offset = first.offset - 0.5f;
    if(*count > 1) {
        stops[length++] = first;
        stops[length++] = last;
    }

    stops[length] = last;
    stops[length++].offset = first.offset + 0.5f;
    *count = length;
    return true;
}

static void sort_color_stops(hb_color_stop_t* stops, unsigned int count)
{
    for(unsigned int i = 1; i < count; i++) {
        hb_color_stop_t stop = stops[i];
        unsigned int j = i;
        while(j > 0 && stops[j - 1].offset > stop.offset) {
            stops[j] = stops[j - 1];
            --j;
        }

        stops[j] = stop;
    }
}

static void normalize_color_stops(hb_color_stop_t* stops, unsigned int count, float* min, float* max)
{
    *min = stops[0].offset;
    *max = stops[count - 1].offset;
    if(*min == *max)
        return;
    for(unsigned int i = 0; i < count; i++) {
        stops[i].offset = (stops[i].offset - *min) / (*max - *min);
    }
}

static unsigned int mix_color_channel(hb_color_t c0, hb_color_t c1, float w0, float w1, float a, int shift)
{
    float value = (w0 * ((c0 >> shift) & 0xFF) + w1 * ((c1 >> shift) & 0xFF)) / a + 0.5f;
    if(value < 0.f)
        return 0;
    if(value > 255.f)
        return 255;
    return (unsigned int)(value);
}

static hb_color_t clear_alpha(hb_color_t color)
{
    return color & ~(hb_color_t)(0xFF);
}

static hb_color_t interpolate_color(hb_color_t c0, hb_color_t c1, float t)
{
    float a0 = hb_color_get_alpha(c0);
    float a1 = hb_color_get_alpha(c1);
    if(a0 == a1) {
        return HB_COLOR(mix_color_channel(c0, c1, 1.f - t, t, 1.f, 24),
                        mix_color_channel(c0, c1, 1.f - t, t, 1.f, 16),
                        mix_color_channel(c0, c1, 1.f - t, t, 1.f, 8),
                        hb_color_get_alpha(c0));
    }

    float w0 = (1.f - t) * a0;
    float w1 = t * a1;
    float a = w0 + w1;
    if(a <= 0.f)
        return clear_alpha(a0 > a1 ? c0 : c1);
    return HB_COLOR(mix_color_channel(c0, c1, w0, w1, a, 24),
                    mix_color_channel(c0, c1, w0, w1, a, 16),
                    mix_color_channel(c0, c1, w0, w1, a, 8),
                    a < 255.f ? (unsigned int)(a + 0.5f) : 255);
}

static uint8_t channel_diff(uint32_t c1, uint32_t c2, int shift)
{
    int a = (c1 >> shift) & 0xFF;
    int b = (c2 >> shift) & 0xFF;
    return (uint8_t)(a > b ? a - b : b - a);
}

static hb_color_stop_t* premultiply_color_stops(hb_color_stop_t* stops, unsigned int* count)
{
    unsigned int length = *count;
    bool differ = false;
    for(unsigned int i = 1; i < length && !differ; i++)
        differ = hb_color_get_alpha(stops[i].color) != hb_color_get_alpha(stops[0].color);
    if(!differ || length > INT_MAX / 16 / sizeof(hb_color_stop_t))
        return stops;
    unsigned int max_segments = length > 256 ? 1 : 16;
    hb_color_stop_t* out = malloc(length * (max_segments > 2 ? max_segments : 2) * sizeof(hb_color_stop_t));
    if(out == NULL)
        return stops;
    unsigned int size = 0;
    for(unsigned int i = 0; i < length; i++) {
        const hb_color_stop_t* stop = &stops[i];
        const hb_color_stop_t* next = i + 1 < length ? &stops[i + 1] : NULL;
        unsigned int a = hb_color_get_alpha(stop->color);
        unsigned int next_a = next ? hb_color_get_alpha(next->color) : 0;
        if(a == 0) {
            unsigned int prev_a = i > 0 ? hb_color_get_alpha(stops[i - 1].color) : 0;
            if(prev_a) {
                out[size] = *stop;
                out[size++].color = clear_alpha(stops[i - 1].color);
            }

            if(next_a) {
                out[size] = *stop;
                out[size++].color = clear_alpha(next->color);
            }

            if(!prev_a && !next_a)
                out[size++] = *stop;
            continue;
        }

        out[size++] = *stop;
        if(next_a == 0 || next_a == a || next->offset == stop->offset)
            continue;
        unsigned int dc = 0;
        for(int shift = 8; shift <= 24; shift += 8) {
            uint8_t diff = channel_diff(stop->color, next->color, shift);
            if(diff > dc) {
                dc = diff;
            }
        }

        unsigned int da = a > next_a ? a - next_a : next_a - a;
        unsigned int segments = (dc * da + 2039) / 2040;
        if(segments > max_segments)
            segments = max_segments;
        for(unsigned int k = 1; k < segments; k++) {
            float u = k / (float)(segments);
            out[size].offset = stop->offset + u * (next->offset - stop->offset);
            out[size].is_foreground = false;
            out[size++].color = interpolate_color(stop->color, next->color, u);
        }
    }

    free(stops);
    *count = size;
    return out;
}

static hb_color_stop_t* load_color_stops(hb_color_line_t* color_line, unsigned int* count, float* min, float* max)
{
    unsigned int length = hb_color_line_get_color_stops(color_line, 0, NULL, NULL);
    if(length == 0 || length > INT_MAX / sizeof(hb_color_stop_t))
        return NULL;
    hb_color_stop_t* stops = malloc((length < 4 ? 4 : length) * sizeof(hb_color_stop_t));
    if(stops == NULL)
        return NULL;
    hb_color_line_get_color_stops(color_line, 0, &length, stops);
    if(!give_color_line_length(stops, &length, hb_color_line_get_extend(color_line))) {
        free(stops);
        return NULL;
    }

    sort_color_stops(stops, length);
    normalize_color_stops(stops, length, min, max);
    stops = premultiply_color_stops(stops, &length);
    *count = length;
    return stops;
}

static plutogfx_gradient_stop_t* make_gradient_stops(const hb_color_stop_t* stops, unsigned int count)
{
    plutogfx_gradient_stop_t* gradient_stops = malloc(count * sizeof(plutogfx_gradient_stop_t));
    if(gradient_stops == NULL)
        return NULL;
    for(unsigned int i = 0; i < count; i++) {
        gradient_stops[i].offset = stops[i].offset;
        gradient_stops[i].color = make_color(stops[i].color);
    }

    return gradient_stops;
}

static plutogfx_spread_method_t resolve_spread_method(hb_paint_extend_t extend)
{
    switch(extend) {
    case HB_PAINT_EXTEND_REPEAT:
        return PLUTOGFX_SPREAD_METHOD_REPEAT;
    case HB_PAINT_EXTEND_REFLECT:
        return PLUTOGFX_SPREAD_METHOD_REFLECT;
    default:
        return PLUTOGFX_SPREAD_METHOD_PAD;
    }
}

static void paint_linear_gradient(hb_paint_funcs_t* funcs, void* paint_data, hb_color_line_t* color_line,
    float x0, float y0, float x1, float y1, float x2, float y2, void* user_data)
{
    unsigned int count;
    float min, max;
    hb_color_stop_t* stops = load_color_stops(color_line, &count, &min, &max);
    if(stops == NULL)
        return;
    float q2x = x2 - x0;
    float q2y = y2 - y0;
    float s = q2x * q2x + q2y * q2y;
    if(s >= 1e-6f) {
        float q1x = x1 - x0;
        float q1y = y1 - y0;
        if(q1x * q2y == q1y * q2x) {
            x1 = x0;
            y1 = y0;
        } else {
            float k = (q2x * q1x + q2y * q1y) / s;
            x1 -= k * q2x;
            y1 -= k * q2y;
        }
    }

    float gx0 = x0 + min * (x1 - x0);
    float gy0 = y0 + min * (y1 - y0);
    float gx1 = x0 + max * (x1 - x0);
    float gy1 = y0 + max * (y1 - y0);
    if(gx0 != gx1 || gy0 != gy1) {
        plutogfx_gradient_stop_t* gradient_stops = make_gradient_stops(stops, count);
        if(gradient_stops) {
            plutogfx_canvas_t* canvas = paint_data;
            hb_paint_extend_t extend = hb_color_line_get_extend(color_line);
            plutogfx_shader_t* shader = plutogfx_shader_create_linear_gradient(gx0, gy0, gx1, gy1,
                gradient_stops, count, resolve_spread_method(extend), &PLUTOGFX_IDENTITY_MATRIX);
            fill_clip_with_shader(canvas, shader);
            plutogfx_shader_destroy(shader);
            free(gradient_stops);
        }
    }

    free(stops);
}

static bool cut_color_stops(hb_color_stop_t* stops, unsigned int* count, float from, float to)
{
    unsigned int length = *count;
    if(length == 0 || from >= to || from >= stops[length - 1].offset || to <= stops[0].offset)
        return false;
    if(to < stops[length - 1].offset) {
        unsigned int j = 1;
        while(stops[j].offset < to)
            j++;
        if(stops[j].offset > to) {
            float t = (to - stops[j - 1].offset) / (stops[j].offset - stops[j - 1].offset);
            stops[j].color = interpolate_color(stops[j - 1].color, stops[j].color, t);
            stops[j].is_foreground = false;
            stops[j].offset = to;
        }

        length = j + 1;
    }

    unsigned int first = 0;
    if(from > stops[0].offset) {
        first = length - 2;
        while(first > 0 && stops[first].offset > from)
            first--;
        if(stops[first].offset < from) {
            float t = (from - stops[first].offset) / (stops[first + 1].offset - stops[first].offset);
            stops[first].color = interpolate_color(stops[first].color, stops[first + 1].color, t);
            stops[first].is_foreground = false;
            stops[first].offset = from;
        }
    }

    for(unsigned int i = 0; first + i < length; i++) {
        stops[i] = stops[first + i];
        stops[i].offset = (stops[i].offset - from) / (to - from);
    }

    *count = length - first;
    return true;
}

static bool resolve_radial_circles(hb_color_stop_t* stops, unsigned int* count, hb_paint_extend_t extend,
    float* x0, float* y0, float* r0, float* x1, float* y1, float* r1)
{
    float dx = *x1 - *x0;
    float dy = *y1 - *y0;
    float dr = *r1 - *r0;
    if(dr == 0.f && ((dx == 0.f && dy == 0.f) || *r0 <= 0.f))
        return false;
    if(*r0 >= 0.f && *r1 >= 0.f)
        return true;
    if(dr == 0.f || *count == 0)
        return false;
    float tip = -*r0 / dr;
    if(!isfinite(tip))
        return false;
    float from = 0.f;
    float to = 1.f;
    if(extend == HB_PAINT_EXTEND_REPEAT || extend == HB_PAINT_EXTEND_REFLECT) {
        float periods = dr > 0.f ? ceilf(tip) : floorf(tip) - 1.f;
        if(extend == HB_PAINT_EXTEND_REFLECT && fmodf(periods, 2.f) != 0.f)
            periods += dr > 0.f ? 1.f : -1.f;
        from += periods;
        to += periods;
    } else if(tip > 0.f && tip < 1.f) {
        if(dr > 0.f) {
            from = tip;
        } else {
            to = tip;
        }

        if(!cut_color_stops(stops, count, from, to)) {
            return false;
        }
    } else {
        if(*count < 2)
            return false;
        hb_color_t color = stops[dr > 0.f ? *count - 1 : 0].color;
        for(int i = 0; i < 2; i++) {
            stops[i].offset = i;
            stops[i].is_foreground = false;
            stops[i].color = color;
        }

        *count = 2;
        from = dr > 0.f ? tip : tip - 1.f;
        to = from + 1.f;
    }

    float x = *x0;
    float y = *y0;
    float r = *r0;
    *x0 = x + from * dx;
    *y0 = y + from * dy;
    *r0 = fmaxf(r + from * dr, 0.f);
    *x1 = x + to * dx;
    *y1 = y + to * dy;
    *r1 = fmaxf(r + to * dr, 0.f);
    return true;
}

static void paint_radial_gradient(hb_paint_funcs_t* funcs, void* paint_data, hb_color_line_t* color_line,
    float x0, float y0, float r0, float x1, float y1, float r1, void* user_data)
{
    unsigned int count;
    float min, max;
    hb_color_stop_t* stops = load_color_stops(color_line, &count, &min, &max);
    if(stops == NULL)
        return;
    float gx0 = x0 + min * (x1 - x0);
    float gy0 = y0 + min * (y1 - y0);
    float gr0 = r0 + min * (r1 - r0);
    float gx1 = x0 + max * (x1 - x0);
    float gy1 = y0 + max * (y1 - y0);
    float gr1 = r0 + max * (r1 - r0);
    hb_paint_extend_t extend = hb_color_line_get_extend(color_line);
    if(resolve_radial_circles(stops, &count, extend, &gx0, &gy0, &gr0, &gx1, &gy1, &gr1)) {
        plutogfx_gradient_stop_t* gradient_stops = make_gradient_stops(stops, count);
        if(gradient_stops) {
            plutogfx_canvas_t* canvas = paint_data;
            plutogfx_shader_t* shader = plutogfx_shader_create_radial_gradient(gx1, gy1, gr1, gx0, gy0,
                gradient_stops, count, resolve_spread_method(extend), &PLUTOGFX_IDENTITY_MATRIX);
            fill_clip_with_shader(canvas, shader);
            plutogfx_shader_destroy(shader);
            free(gradient_stops);
        }
    }

    free(stops);
}

static void push_group(hb_paint_funcs_t* funcs, void* paint_data, void* user_data)
{
    plutogfx_canvas_t* canvas = paint_data;
    plutogfx_canvas_push_layer(canvas, NULL);
}

static plutogfx_blend_mode_t resolve_blend_mode(hb_paint_composite_mode_t mode)
{
    switch(mode) {
    case HB_PAINT_COMPOSITE_MODE_MULTIPLY:
        return PLUTOGFX_BLEND_MODE_MULTIPLY;
    case HB_PAINT_COMPOSITE_MODE_SCREEN:
        return PLUTOGFX_BLEND_MODE_SCREEN;
    case HB_PAINT_COMPOSITE_MODE_OVERLAY:
        return PLUTOGFX_BLEND_MODE_OVERLAY;
    case HB_PAINT_COMPOSITE_MODE_DARKEN:
        return PLUTOGFX_BLEND_MODE_DARKEN;
    case HB_PAINT_COMPOSITE_MODE_LIGHTEN:
        return PLUTOGFX_BLEND_MODE_LIGHTEN;
    case HB_PAINT_COMPOSITE_MODE_COLOR_DODGE:
        return PLUTOGFX_BLEND_MODE_COLOR_DODGE;
    case HB_PAINT_COMPOSITE_MODE_COLOR_BURN:
        return PLUTOGFX_BLEND_MODE_COLOR_BURN;
    case HB_PAINT_COMPOSITE_MODE_HARD_LIGHT:
        return PLUTOGFX_BLEND_MODE_HARD_LIGHT;
    case HB_PAINT_COMPOSITE_MODE_SOFT_LIGHT:
        return PLUTOGFX_BLEND_MODE_SOFT_LIGHT;
    case HB_PAINT_COMPOSITE_MODE_DIFFERENCE:
        return PLUTOGFX_BLEND_MODE_DIFFERENCE;
    case HB_PAINT_COMPOSITE_MODE_EXCLUSION:
        return PLUTOGFX_BLEND_MODE_EXCLUSION;
    case HB_PAINT_COMPOSITE_MODE_HSL_HUE:
        return PLUTOGFX_BLEND_MODE_HUE;
    case HB_PAINT_COMPOSITE_MODE_HSL_SATURATION:
        return PLUTOGFX_BLEND_MODE_SATURATION;
    case HB_PAINT_COMPOSITE_MODE_HSL_COLOR:
        return PLUTOGFX_BLEND_MODE_COLOR;
    case HB_PAINT_COMPOSITE_MODE_HSL_LUMINOSITY:
        return PLUTOGFX_BLEND_MODE_LUMINOSITY;
    default:
        return PLUTOGFX_BLEND_MODE_NORMAL;
    }
}

static plutogfx_composite_operator_t resolve_composite_operator(hb_paint_composite_mode_t mode)
{
    switch(mode) {
    case HB_PAINT_COMPOSITE_MODE_CLEAR:
        return PLUTOGFX_COMPOSITE_OPERATOR_CLEAR;
    case HB_PAINT_COMPOSITE_MODE_SRC:
        return PLUTOGFX_COMPOSITE_OPERATOR_SRC;
    case HB_PAINT_COMPOSITE_MODE_DEST:
        return PLUTOGFX_COMPOSITE_OPERATOR_DEST;
    case HB_PAINT_COMPOSITE_MODE_DEST_OVER:
        return PLUTOGFX_COMPOSITE_OPERATOR_DEST_OVER;
    case HB_PAINT_COMPOSITE_MODE_SRC_IN:
        return PLUTOGFX_COMPOSITE_OPERATOR_SRC_IN;
    case HB_PAINT_COMPOSITE_MODE_DEST_IN:
        return PLUTOGFX_COMPOSITE_OPERATOR_DEST_IN;
    case HB_PAINT_COMPOSITE_MODE_SRC_OUT:
        return PLUTOGFX_COMPOSITE_OPERATOR_SRC_OUT;
    case HB_PAINT_COMPOSITE_MODE_DEST_OUT:
        return PLUTOGFX_COMPOSITE_OPERATOR_DEST_OUT;
    default:
        return PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER;
    }
}

static void pop_group(hb_paint_funcs_t* funcs, void* paint_data, hb_paint_composite_mode_t mode, void* user_data)
{
    plutogfx_canvas_t* canvas = paint_data;
    plutogfx_composite_t composite;
    composite.opacity = 1.f;
    composite.blend_mode = resolve_blend_mode(mode);
    composite.mask = NULL;
    composite.mask_type = PLUTOGFX_MASK_TYPE_ALPHA;
    composite.op = resolve_composite_operator(mode);
    plutogfx_canvas_pop_layer(canvas, &composite);
}

static hb_paint_funcs_t* create_paint_funcs(void)
{
    hb_paint_funcs_t* funcs = hb_paint_funcs_create();
    hb_paint_funcs_set_push_transform_func(funcs, push_transform, NULL, NULL);
    hb_paint_funcs_set_pop_transform_func(funcs, pop_transform, NULL, NULL);
    hb_paint_funcs_set_image_func(funcs, paint_image, NULL, NULL);
    hb_paint_funcs_set_push_clip_glyph_func(funcs, push_clip_glyph, NULL, NULL);
    hb_paint_funcs_set_push_clip_rectangle_func(funcs, push_clip_rectangle, NULL, NULL);
    hb_paint_funcs_set_pop_clip_func(funcs, pop_clip, NULL, NULL);
    hb_paint_funcs_set_color_func(funcs, paint_color, NULL, NULL);
    hb_paint_funcs_set_linear_gradient_func(funcs, paint_linear_gradient, NULL, NULL);
    hb_paint_funcs_set_radial_gradient_func(funcs, paint_radial_gradient, NULL, NULL);
    hb_paint_funcs_set_push_group_func(funcs, push_group, NULL, NULL);
    hb_paint_funcs_set_pop_group_func(funcs, pop_group, NULL, NULL);
    hb_paint_funcs_make_immutable(funcs);
    return funcs;
}

PLUTOGFX_DEFINE_STATIC_GETTER(hb_paint_funcs_t, get_paint_funcs, create_paint_funcs, hb_paint_funcs_destroy)

#define GZIP_MAX_INFLATED_LENGTH (16 * 1024 * 1024)

static hb_blob_t* inflate_gzip(hb_blob_t* blob)
{
    unsigned int length = 0;
    const uint8_t* data = (const uint8_t*)(hb_blob_get_data(blob, &length));
    if(length < 18)
        return NULL;
    uint32_t size = data[length - 4] | data[length - 3] << 8
        | (uint32_t)(data[length - 2]) << 16 | (uint32_t)(data[length - 1]) << 24;
    if(size == 0 || size > GZIP_MAX_INFLATED_LENGTH)
        return NULL;
    uint8_t* buffer = malloc(size);
    if(buffer == NULL)
        return NULL;
    z_stream stream = {0};
    if(inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK) {
        free(buffer);
        return NULL;
    }

    stream.next_in = (Bytef*)(data);
    stream.avail_in = length;
    stream.next_out = buffer;
    stream.avail_out = size;

    int status = inflate(&stream, Z_FINISH);
    uLong inflated_length = stream.total_out;

    inflateEnd(&stream);
    if(status != Z_STREAM_END) {
        free(buffer);
        return NULL;
    }

    return hb_blob_create((const char*)(buffer), inflated_length, HB_MEMORY_MODE_READONLY, buffer, free);
}

static hb_blob_t* load_svg_blob(hb_face_t* face, uint32_t glyph)
{
    hb_blob_t* blob = hb_ot_color_glyph_reference_svg(face, glyph);

    unsigned int length = 0;
    const uint8_t* data = (const uint8_t*)(hb_blob_get_data(blob, &length));
    if(length == 0 || length > INT_MAX) {
        hb_blob_destroy(blob);
        return NULL;
    }

    if(length < 3 || data[0] != 0x1F || data[1] != 0x8B || data[2] != 0x08)
        return blob;
    hb_blob_t* inflated = inflate_gzip(blob);
    hb_blob_destroy(blob);
    return inflated;
}

static void destroy_blob(void* closure)
{
    hb_blob_destroy(closure);
}

static plutogfx_otsvg_document_t* load_svg_document(const plutogfx_unscaled_font_t* unscaled, uint32_t glyph)
{
    hb_face_t* face = unscaled->face->hb;
    if(hb_ot_color_glyph_has_paint(face, glyph)
        || hb_ot_color_glyph_get_layers(face, glyph, 0, NULL, NULL)) {
        return NULL;
    }

    hb_blob_t* blob = load_svg_blob(face, glyph);
    if(blob == NULL) {
        return NULL;
    }

    char id[16];
    snprintf(id, sizeof(id), "glyph%u", glyph);

    float upem = unscaled->units_per_em;

    unsigned int length = 0;
    const char* data = hb_blob_get_data(blob, &length);
    return plutogfx_otsvg_document_load_from_data(data, length, id, upem, upem, destroy_blob, blob);
}

static bool resolve_palette_color(void* closure, const char* name, int length, plutogfx_color_t* color)
{
    const plutogfx_font_face_t* face = closure;
    if(length <= 5 || strncmp(name, "color", 5) != 0)
        return false;
    unsigned int index = 0;
    for(int i = 5; i < length; i++) {
        if(name[i] < '0' || name[i] > '9' || index > 0xFFFF)
            return false;
        index = index * 10 + (name[i] - '0');
    }

    unsigned int count = 1;
    hb_color_t value = 0;
    hb_ot_color_palette_get_colors(face->hb, 0, index, &count, &value);
    if(count == 0) {
        return false;
    }

    *color = make_color(value);
    return true;
}

plutogfx_picture_t* plutogfx_record_color_glyph(const plutogfx_unscaled_font_t* unscaled, uint32_t glyph)
{
    if(!plutogfx_unscaled_font_has_color_glyph(unscaled, glyph)) {
        return NULL;
    }

    plutogfx_rect_t extents;
    plutogfx_otsvg_document_t* svg = load_svg_document(unscaled, glyph);
    if(svg == NULL) {
        hb_glyph_extents_t glyph_extents;
        if(!hb_font_get_glyph_extents(unscaled->hb, glyph, &glyph_extents))
            return NULL;
        extents.x = glyph_extents.x_bearing;
        extents.y = glyph_extents.y_bearing + glyph_extents.height;
        extents.w = glyph_extents.width;
        extents.h = -glyph_extents.height;
    } else {
        plutogfx_rect_t svg_extents;
        plutogfx_otsvg_document_extents(svg, &svg_extents);
        extents.x = svg_extents.x;
        extents.y = -(svg_extents.y + svg_extents.h);
        extents.w = svg_extents.w;
        extents.h = svg_extents.h;
    }

    plutogfx_canvas_t* canvas = plutogfx_recording_canvas_create(&extents);
    if(svg == NULL) {
        hb_font_paint_glyph(unscaled->hb, glyph, get_paint_funcs(), canvas, 0, HB_COLOR(0, 0, 0, 255));
    } else {
        plutogfx_matrix_t matrix = PLUTOGFX_MAKE_SCALE(1, -1);
        plutogfx_otsvg_document_render(svg, canvas, &matrix, PLUTOGFX_BLACK_COLOR, resolve_palette_color, unscaled->face);
        plutogfx_otsvg_document_destroy(svg);
    }

    plutogfx_picture_t* picture = plutogfx_recording_canvas_finish(canvas);
    plutogfx_canvas_destroy(canvas);
    return picture;
}
