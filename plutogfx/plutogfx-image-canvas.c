#ifdef PLUTOGFX_HAS_CAIRO

#include "plutogfx-canvas.h"
#include "plutogfx-color-glyph.h"
#include "plutogfx-image.h"
#include "plutogfx-shader.h"
#include "plutogfx-font.h"

#include <cairo.h>
#include <hb.h>
#include <math.h>

PLUTOGFX_ARRAY_TYPEDEF(plutogfx_picture_t*, plutogfx_picture_array_t);

typedef struct {
    plutogfx_unscaled_font_t* unscaled;
    cairo_font_face_t* cairo_face;
    hb_map_t* color_glyph_map;
    plutogfx_picture_array_t color_glyphs;
} image_canvas_font_t;

PLUTOGFX_ARRAY_TYPEDEF(image_canvas_font_t*, image_canvas_font_array_t);

typedef struct {
    plutogfx_canvas_t base;
    plutogfx_image_t* image;
    cairo_t* cairo;
    image_canvas_font_array_t fonts;
} plutogfx_image_canvas_t;

static void image_canvas_font_destroy(image_canvas_font_t* canvas_font);

static void image_canvas_destroy(void* closure)
{
    plutogfx_image_canvas_t* canvas = closure;
    for(int i = 0; i < canvas->fonts.size; i++)
        image_canvas_font_destroy(canvas->fonts.data[i]);
    plutogfx_array_destroy(&canvas->fonts);
    cairo_destroy(canvas->cairo);
    plutogfx_image_destroy(canvas->image);
}

static void image_canvas_save(void* closure)
{
    plutogfx_image_canvas_t* canvas = closure;
    cairo_save(canvas->cairo);
}

static void image_canvas_restore(void* closure)
{
    plutogfx_image_canvas_t* canvas = closure;
    cairo_restore(canvas->cairo);
}

static void image_canvas_push_layer(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* bounds)
{
    double x1 = floor(state->extents.x);
    double y1 = floor(state->extents.y);
    double x2 = ceil(state->extents.x + state->extents.w);
    double y2 = ceil(state->extents.y + state->extents.h);

    plutogfx_image_canvas_t* canvas = closure;
    cairo_save(canvas->cairo);
    cairo_identity_matrix(canvas->cairo);
    cairo_rectangle(canvas->cairo, x1, y1, x2 - x1, y2 - y1);
    cairo_clip(canvas->cairo);
    cairo_push_group(canvas->cairo);
}

static cairo_operator_t to_cairo_blend_operator(plutogfx_blend_mode_t blend_mode)
{
    switch(blend_mode) {
    case PLUTOGFX_BLEND_MODE_NORMAL:
        return CAIRO_OPERATOR_OVER;
    case PLUTOGFX_BLEND_MODE_MULTIPLY:
        return CAIRO_OPERATOR_MULTIPLY;
    case PLUTOGFX_BLEND_MODE_SCREEN:
        return CAIRO_OPERATOR_SCREEN;
    case PLUTOGFX_BLEND_MODE_OVERLAY:
        return CAIRO_OPERATOR_OVERLAY;
    case PLUTOGFX_BLEND_MODE_DARKEN:
        return CAIRO_OPERATOR_DARKEN;
    case PLUTOGFX_BLEND_MODE_LIGHTEN:
        return CAIRO_OPERATOR_LIGHTEN;
    case PLUTOGFX_BLEND_MODE_COLOR_DODGE:
        return CAIRO_OPERATOR_COLOR_DODGE;
    case PLUTOGFX_BLEND_MODE_COLOR_BURN:
        return CAIRO_OPERATOR_COLOR_BURN;
    case PLUTOGFX_BLEND_MODE_HARD_LIGHT:
        return CAIRO_OPERATOR_HARD_LIGHT;
    case PLUTOGFX_BLEND_MODE_SOFT_LIGHT:
        return CAIRO_OPERATOR_SOFT_LIGHT;
    case PLUTOGFX_BLEND_MODE_DIFFERENCE:
        return CAIRO_OPERATOR_DIFFERENCE;
    case PLUTOGFX_BLEND_MODE_EXCLUSION:
        return CAIRO_OPERATOR_EXCLUSION;
    case PLUTOGFX_BLEND_MODE_HUE:
        return CAIRO_OPERATOR_HSL_HUE;
    case PLUTOGFX_BLEND_MODE_SATURATION:
        return CAIRO_OPERATOR_HSL_SATURATION;
    case PLUTOGFX_BLEND_MODE_COLOR:
        return CAIRO_OPERATOR_HSL_COLOR;
    case PLUTOGFX_BLEND_MODE_LUMINOSITY:
        return CAIRO_OPERATOR_HSL_LUMINOSITY;
    }

    return CAIRO_OPERATOR_OVER;
}

static cairo_operator_t to_cairo_operator(const plutogfx_composite_t* composite)
{
    switch(composite->op) {
    case PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER:
        break;
    case PLUTOGFX_COMPOSITE_OPERATOR_CLEAR:
        return CAIRO_OPERATOR_CLEAR;
    case PLUTOGFX_COMPOSITE_OPERATOR_SRC:
        return CAIRO_OPERATOR_SOURCE;
    case PLUTOGFX_COMPOSITE_OPERATOR_DEST:
        return CAIRO_OPERATOR_DEST;
    case PLUTOGFX_COMPOSITE_OPERATOR_DEST_OVER:
        return CAIRO_OPERATOR_DEST_OVER;
    case PLUTOGFX_COMPOSITE_OPERATOR_SRC_IN:
        return CAIRO_OPERATOR_IN;
    case PLUTOGFX_COMPOSITE_OPERATOR_DEST_IN:
        return CAIRO_OPERATOR_DEST_IN;
    case PLUTOGFX_COMPOSITE_OPERATOR_SRC_OUT:
        return CAIRO_OPERATOR_OUT;
    case PLUTOGFX_COMPOSITE_OPERATOR_DEST_OUT:
        return CAIRO_OPERATOR_DEST_OUT;
    }

    return to_cairo_blend_operator(composite->blend_mode);
}

static void luminance_to_alpha(cairo_surface_t* surface)
{
    uint8_t* data = cairo_image_surface_get_data(surface);
    const int width = cairo_image_surface_get_width(surface);
    const int height = cairo_image_surface_get_height(surface);
    const int stride = cairo_image_surface_get_stride(surface);
    for(int y = 0; y < height; y++) {
        uint32_t* row = (uint32_t*)(data + y * stride);
        for(int x = 0; x < width; x++) {
            const uint32_t r = (row[x] >> 16) & 0xFF;
            const uint32_t g = (row[x] >> 8) & 0xFF;
            const uint32_t b = row[x] & 0xFF;
            row[x] = ((r * 13933 + g * 46871 + b * 4732) >> 16) << 24;
        }
    }
}

static void image_canvas_render_picture(plutogfx_image_canvas_t* canvas, cairo_surface_t* surface,
    plutogfx_picture_t* picture, const plutogfx_matrix_t* matrix, const plutogfx_rect_t* extents, float opacity)
{
    cairo_t* cairo = canvas->cairo;
    canvas->cairo = cairo_create(surface);

    plutogfx_canvas_save_state(&canvas->base, PLUTOGFX_CANVAS_LEVEL_SAVE);
    plutogfx_canvas_set_state(&canvas->base, matrix, extents);
    plutogfx_canvas_draw_picture(&canvas->base, picture, opacity, PLUTOGFX_BLEND_MODE_NORMAL);
    plutogfx_canvas_restore_state(&canvas->base);

    cairo_destroy(canvas->cairo);
    canvas->cairo = cairo;
}

static void image_canvas_mask_layer(plutogfx_image_canvas_t* canvas,
    const plutogfx_matrix_t* matrix, const plutogfx_composite_t* composite)
{
    double x1, y1, x2, y2;
    cairo_clip_extents(canvas->cairo, &x1, &y1, &x2, &y2);

    const int x = (int)floor(x1);
    const int y = (int)floor(y1);
    const int w = (int)ceil(x2) - x;
    const int h = (int)ceil(y2) - y;
    if(w <= 0 || h <= 0) {
        return;
    }

    const bool luminance = composite->mask_type == PLUTOGFX_MASK_TYPE_LUMINANCE;
    cairo_surface_t* mask = cairo_image_surface_create(luminance ? CAIRO_FORMAT_ARGB32 : CAIRO_FORMAT_A8, w, h);
    cairo_surface_set_device_offset(mask, -x, -y);

    const plutogfx_rect_t extents = PLUTOGFX_MAKE_RECT(x, y, w, h);
    image_canvas_render_picture(canvas, mask, composite->mask, matrix, &extents, 1.f);

    if(luminance) {
        cairo_surface_flush(mask);
        luminance_to_alpha(mask);
        cairo_surface_mark_dirty(mask);
    }

    cairo_set_source_surface(canvas->cairo, mask, 0, 0);
    cairo_set_operator(canvas->cairo, CAIRO_OPERATOR_DEST_IN);
    cairo_paint(canvas->cairo);
    cairo_surface_destroy(mask);
}

static void image_canvas_reduce_layer_by_alpha(plutogfx_image_canvas_t* canvas, float opacity)
{
    cairo_set_source_rgba(canvas->cairo, 0, 0, 0, opacity);
    cairo_set_operator(canvas->cairo, CAIRO_OPERATOR_DEST_IN);
    cairo_paint(canvas->cairo);
}

static void image_canvas_pop_layer(void* closure, const plutogfx_canvas_state_t* state,
    const plutogfx_composite_t* composite)
{
    plutogfx_image_canvas_t* canvas = closure;

    cairo_identity_matrix(canvas->cairo);
    cairo_reset_clip(canvas->cairo);
    if(composite->mask) {
        image_canvas_mask_layer(canvas, &state->matrix, composite);
    }

    float opacity = composite->opacity;
    if(composite->op == PLUTOGFX_COMPOSITE_OPERATOR_CLEAR) {
        opacity = 1.f;
    } else if(composite->op == PLUTOGFX_COMPOSITE_OPERATOR_SRC && opacity < 1.f) {
        image_canvas_reduce_layer_by_alpha(canvas, opacity);
        opacity = 1.f;
    }

    cairo_pattern_t* layer = cairo_pop_group(canvas->cairo);
    cairo_restore(canvas->cairo);

    cairo_save(canvas->cairo);
    cairo_identity_matrix(canvas->cairo);
    cairo_set_source(canvas->cairo, layer);
    cairo_set_operator(canvas->cairo, to_cairo_operator(composite));
    cairo_paint_with_alpha(canvas->cairo, opacity);
    cairo_restore(canvas->cairo);
    cairo_pattern_destroy(layer);
}

static void image_canvas_set_matrix(plutogfx_image_canvas_t* canvas, const plutogfx_matrix_t* matrix)
{
    cairo_matrix_t cairo_matrix;
    cairo_matrix_init(&cairo_matrix, matrix->a, matrix->b, matrix->c, matrix->d, matrix->e, matrix->f);
    cairo_set_matrix(canvas->cairo, &cairo_matrix);
}

static void image_canvas_clip_rect(void* closure, const plutogfx_canvas_state_t* state,
    const plutogfx_rect_t* rect)
{
    plutogfx_image_canvas_t* canvas = closure;
    image_canvas_set_matrix(canvas, &state->matrix);
    cairo_rectangle(canvas->cairo, rect->x, rect->y, rect->w, rect->h);
    cairo_clip(canvas->cairo);
}

static cairo_fill_rule_t to_cairo_fill_rule(plutogfx_fill_rule_t fill_rule)
{
    switch(fill_rule) {
    case PLUTOGFX_FILL_RULE_NON_ZERO:
        return CAIRO_FILL_RULE_WINDING;
    case PLUTOGFX_FILL_RULE_EVEN_ODD:
        return CAIRO_FILL_RULE_EVEN_ODD;
    }

    return CAIRO_FILL_RULE_WINDING;
}

static void image_canvas_add_path(plutogfx_image_canvas_t* canvas, const plutogfx_path_t* path)
{
    plutogfx_path_iterator_t it;
    plutogfx_path_iterator_init(&it, path, NULL);

    plutogfx_point_t points[3];
    while(plutogfx_path_iterator_has_next(&it)) {
        switch(plutogfx_path_iterator_next(&it, points)) {
        case PLUTOGFX_PATH_COMMAND_MOVE_TO:
            cairo_move_to(canvas->cairo, points[0].x, points[0].y);
            break;
        case PLUTOGFX_PATH_COMMAND_LINE_TO:
            cairo_line_to(canvas->cairo, points[0].x, points[0].y);
            break;
        case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
            cairo_curve_to(canvas->cairo, points[0].x, points[0].y, points[1].x, points[1].y, points[2].x, points[2].y);
            break;
        case PLUTOGFX_PATH_COMMAND_CLOSE:
            cairo_close_path(canvas->cairo);
            break;
        }
    }
}

static void image_canvas_clip_path(void* closure, const plutogfx_canvas_state_t* state,
    const plutogfx_path_t* path, plutogfx_fill_rule_t clip_rule)
{
    plutogfx_image_canvas_t* canvas = closure;
    image_canvas_set_matrix(canvas, &state->matrix);
    image_canvas_add_path(canvas, path);
    cairo_set_fill_rule(canvas->cairo, to_cairo_fill_rule(clip_rule));
    cairo_clip(canvas->cairo);
}

static cairo_extend_t to_cairo_extend(plutogfx_spread_method_t spread_method)
{
    switch(spread_method) {
    case PLUTOGFX_SPREAD_METHOD_PAD:
        return CAIRO_EXTEND_PAD;
    case PLUTOGFX_SPREAD_METHOD_REFLECT:
        return CAIRO_EXTEND_REFLECT;
    case PLUTOGFX_SPREAD_METHOD_REPEAT:
        return CAIRO_EXTEND_REPEAT;
    }

    return CAIRO_EXTEND_PAD;
}

static cairo_pattern_t* create_solid_pattern(plutogfx_color_t color, float opacity)
{
    return cairo_pattern_create_rgba(PLUTOGFX_COLOR_REDF(color), PLUTOGFX_COLOR_GREENF(color),
        PLUTOGFX_COLOR_BLUEF(color), PLUTOGFX_COLOR_ALPHAF(color) * opacity);
}

static bool set_pattern_matrix(cairo_pattern_t* pattern, const plutogfx_matrix_t* matrix)
{
    cairo_matrix_t cairo_matrix;
    cairo_matrix_init(&cairo_matrix, matrix->a, matrix->b, matrix->c, matrix->d, matrix->e, matrix->f);
    if(cairo_matrix_invert(&cairo_matrix) != CAIRO_STATUS_SUCCESS)
        return false;
    cairo_pattern_set_matrix(pattern, &cairo_matrix);
    return true;
}

static cairo_pattern_t* create_gradient_pattern(const plutogfx_gradient_shader_t* gradient, float opacity)
{
    cairo_pattern_t* pattern;
    if(gradient->base.type == PLUTOGFX_SHADER_TYPE_LINEAR_GRADIENT) {
        pattern = cairo_pattern_create_linear(gradient->values[0], gradient->values[1],
            gradient->values[2], gradient->values[3]);
    } else {
        pattern = cairo_pattern_create_radial(gradient->values[3], gradient->values[4], 0,
            gradient->values[0], gradient->values[1], gradient->values[2]);
    }

    for(int i = 0; i < gradient->nstops; i++) {
        const plutogfx_gradient_stop_t* stop = &gradient->stops[i];
        cairo_pattern_add_color_stop_rgba(pattern, stop->offset,
            PLUTOGFX_COLOR_REDF(stop->color), PLUTOGFX_COLOR_GREENF(stop->color),
            PLUTOGFX_COLOR_BLUEF(stop->color), PLUTOGFX_COLOR_ALPHAF(stop->color) * opacity);
    }

    cairo_pattern_set_extend(pattern, to_cairo_extend(gradient->spread_method));
    if(!set_pattern_matrix(pattern, &gradient->matrix)) {
        cairo_pattern_destroy(pattern);
        return NULL;
    }

    return pattern;
}

static cairo_surface_t* create_image_surface(plutogfx_image_t* image)
{
    return cairo_image_surface_create_for_data(image->pixels, CAIRO_FORMAT_ARGB32,
        image->width, image->height, image->stride);
}

static cairo_surface_t* reduce_surface_by_alpha(cairo_surface_t* surface, float opacity)
{
    const int width = cairo_image_surface_get_width(surface);
    const int height = cairo_image_surface_get_height(surface);
    cairo_surface_t* alpha_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cairo = cairo_create(alpha_surface);
    cairo_set_source_surface(cairo, surface, 0, 0);
    cairo_set_operator(cairo, CAIRO_OPERATOR_SOURCE);
    cairo_paint_with_alpha(cairo, opacity);
    cairo_destroy(cairo);
    cairo_surface_destroy(surface);
    return alpha_surface;
}

static cairo_pattern_t* create_image_pattern(const plutogfx_image_shader_t* shader, float opacity)
{
    cairo_surface_t* surface = create_image_surface(shader->image);
    if(opacity < 1.f)
        surface = reduce_surface_by_alpha(surface, opacity);

    cairo_pattern_t* pattern = cairo_pattern_create_for_surface(surface);
    cairo_surface_destroy(surface);

    if(shader->tile_mode == PLUTOGFX_TILE_MODE_REPEAT)
        cairo_pattern_set_extend(pattern, CAIRO_EXTEND_REPEAT);
    if(!set_pattern_matrix(pattern, &shader->matrix)) {
        cairo_pattern_destroy(pattern);
        return NULL;
    }

    return pattern;
}

static cairo_pattern_t* image_canvas_create_picture_pattern(plutogfx_image_canvas_t* canvas,
    const plutogfx_picture_shader_t* shader, float opacity)
{
    plutogfx_rect_t extents;
    plutogfx_picture_get_extents(shader->picture, &extents);
    if(extents.w <= 0.f || extents.h <= 0.f)
        return NULL;
    const cairo_rectangle_t bounds = {extents.x, extents.y, extents.w, extents.h};
    cairo_surface_t* recording = cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, &bounds);
    image_canvas_render_picture(canvas, recording, shader->picture, &PLUTOGFX_IDENTITY_MATRIX, &extents, opacity);

    cairo_pattern_t* pattern = cairo_pattern_create_for_surface(recording);
    cairo_surface_destroy(recording);

    if(shader->tile_mode == PLUTOGFX_TILE_MODE_REPEAT)
        cairo_pattern_set_extend(pattern, CAIRO_EXTEND_REPEAT);
    if(!set_pattern_matrix(pattern, &shader->matrix)) {
        cairo_pattern_destroy(pattern);
        return NULL;
    }

    return pattern;
}

static cairo_pattern_t* image_canvas_create_pattern(plutogfx_image_canvas_t* canvas, const plutogfx_paint_t* paint)
{
    if(paint->shader == NULL) {
        return create_solid_pattern(paint->color, paint->opacity);
    }

    if(paint->shader->type == PLUTOGFX_SHADER_TYPE_COLOR) {
        const plutogfx_color_shader_t* shader = (const plutogfx_color_shader_t*)(paint->shader);
        return create_solid_pattern(shader->color, paint->opacity);
    }

    if(paint->shader->type == PLUTOGFX_SHADER_TYPE_LINEAR_GRADIENT
        || paint->shader->type == PLUTOGFX_SHADER_TYPE_RADIAL_GRADIENT) {
        const plutogfx_gradient_shader_t* shader = (const plutogfx_gradient_shader_t*)(paint->shader);
        return create_gradient_pattern(shader, paint->opacity);
    }

    if(paint->shader->type == PLUTOGFX_SHADER_TYPE_IMAGE) {
        const plutogfx_image_shader_t* shader = (const plutogfx_image_shader_t*)(paint->shader);
        return create_image_pattern(shader, paint->opacity);
    }

    if(paint->shader->type == PLUTOGFX_SHADER_TYPE_PICTURE) {
        const plutogfx_picture_shader_t* shader = (const plutogfx_picture_shader_t*)(paint->shader);
        return image_canvas_create_picture_pattern(canvas, shader, paint->opacity);
    }

    return NULL;
}

static cairo_line_cap_t to_cairo_line_cap(plutogfx_line_cap_t line_cap)
{
    switch(line_cap) {
    case PLUTOGFX_LINE_CAP_BUTT:
        return CAIRO_LINE_CAP_BUTT;
    case PLUTOGFX_LINE_CAP_ROUND:
        return CAIRO_LINE_CAP_ROUND;
    case PLUTOGFX_LINE_CAP_SQUARE:
        return CAIRO_LINE_CAP_SQUARE;
    }

    return CAIRO_LINE_CAP_BUTT;
}

static cairo_line_join_t to_cairo_line_join(plutogfx_line_join_t line_join)
{
    switch(line_join) {
    case PLUTOGFX_LINE_JOIN_MITER:
        return CAIRO_LINE_JOIN_MITER;
    case PLUTOGFX_LINE_JOIN_ROUND:
        return CAIRO_LINE_JOIN_ROUND;
    case PLUTOGFX_LINE_JOIN_BEVEL:
        return CAIRO_LINE_JOIN_BEVEL;
    }

    return CAIRO_LINE_JOIN_MITER;
}

static bool image_canvas_set_paint(plutogfx_image_canvas_t* canvas, const plutogfx_paint_t* paint)
{
    cairo_pattern_t* pattern = image_canvas_create_pattern(canvas, paint);
    if(pattern == NULL)
        return false;
    cairo_set_operator(canvas->cairo, to_cairo_blend_operator(paint->blend_mode));
    cairo_set_source(canvas->cairo, pattern);
    cairo_pattern_destroy(pattern);
    return true;
}

static void image_canvas_set_stroke_data(plutogfx_image_canvas_t* canvas, const plutogfx_stroke_data_t* stroke_data)
{
    cairo_set_line_width(canvas->cairo, stroke_data->line_width);
    cairo_set_line_cap(canvas->cairo, to_cairo_line_cap(stroke_data->line_cap));
    cairo_set_line_join(canvas->cairo, to_cairo_line_join(stroke_data->line_join));
    cairo_set_miter_limit(canvas->cairo, stroke_data->miter_limit);

    float dash_length = 0;
    for(int i = 0; i < stroke_data->dash_count; i++)
        dash_length += stroke_data->dash_array[i];
    if(dash_length > 0) {
        double* dashes = malloc(stroke_data->dash_count * sizeof(double));
        for(int i = 0; i < stroke_data->dash_count; i++)
            dashes[i] = stroke_data->dash_array[i];
        cairo_set_dash(canvas->cairo, dashes, stroke_data->dash_count, stroke_data->dash_offset);
        free(dashes);
    }
}

static void image_canvas_paint_path(plutogfx_image_canvas_t* canvas, plutogfx_fill_rule_t fill_rule,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    if(!image_canvas_set_paint(canvas, paint)) {
        cairo_new_path(canvas->cairo);
        return;
    }

    if(stroke_data) {
        image_canvas_set_stroke_data(canvas, stroke_data);
        cairo_stroke(canvas->cairo);
    } else {
        cairo_set_fill_rule(canvas->cairo, to_cairo_fill_rule(fill_rule));
        cairo_fill(canvas->cairo);
    }
}

static void image_canvas_draw_rect(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* rect,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_image_canvas_t* canvas = closure;
    cairo_save(canvas->cairo);
    image_canvas_set_matrix(canvas, &state->matrix);
    cairo_rectangle(canvas->cairo, rect->x, rect->y, rect->w, rect->h);
    image_canvas_paint_path(canvas, PLUTOGFX_FILL_RULE_NON_ZERO, stroke_data, paint);
    cairo_restore(canvas->cairo);
}

static void image_canvas_draw_path(void* closure, const plutogfx_canvas_state_t* state,
    const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_image_canvas_t* canvas = closure;
    cairo_save(canvas->cairo);
    image_canvas_set_matrix(canvas, &state->matrix);
    image_canvas_add_path(canvas, path);
    image_canvas_paint_path(canvas, fill_rule, stroke_data, paint);
    cairo_restore(canvas->cairo);
}

static void cairo_move_to_func(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x, float y, void* user_data)
{
    cairo_move_to(draw_data, x, y);
}

static void cairo_line_to_func(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x, float y, void* user_data)
{
    cairo_line_to(draw_data, x, y);
}

static void cairo_quad_to_func(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x1, float y1, float x2, float y2, void* user_data)
{
    const float cx1 = state->current_x + 2.f / 3.f * (x1 - state->current_x);
    const float cy1 = state->current_y + 2.f / 3.f * (y1 - state->current_y);
    const float cx2 = x2 + 2.f / 3.f * (x1 - x2);
    const float cy2 = y2 + 2.f / 3.f * (y1 - y2);
    cairo_curve_to(draw_data, cx1, cy1, cx2, cy2, x2, y2);
}

static void cairo_cubic_to_func(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x1, float y1, float x2, float y2, float x3, float y3, void* user_data)
{
    cairo_curve_to(draw_data, x1, y1, x2, y2, x3, y3);
}

static void cairo_close_path_func(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state, void* user_data)
{
    cairo_close_path(draw_data);
}

static hb_draw_funcs_t* create_cairo_draw_funcs(void)
{
    hb_draw_funcs_t* funcs = hb_draw_funcs_create();
    hb_draw_funcs_set_move_to_func(funcs, cairo_move_to_func, NULL, NULL);
    hb_draw_funcs_set_line_to_func(funcs, cairo_line_to_func, NULL, NULL);
    hb_draw_funcs_set_quadratic_to_func(funcs, cairo_quad_to_func, NULL, NULL);
    hb_draw_funcs_set_cubic_to_func(funcs, cairo_cubic_to_func, NULL, NULL);
    hb_draw_funcs_set_close_path_func(funcs, cairo_close_path_func, NULL, NULL);
    hb_draw_funcs_make_immutable(funcs);
    return funcs;
}

PLUTOGFX_DEFINE_STATIC_GETTER(hb_draw_funcs_t, get_cairo_draw_funcs, create_cairo_draw_funcs, hb_draw_funcs_destroy)

static const cairo_user_data_key_t unscaled_font_key;

static cairo_status_t render_glyph(cairo_scaled_font_t* scaled_font, unsigned long glyph,
    cairo_t* cr, cairo_text_extents_t* extents)
{
    cairo_font_face_t* face = cairo_scaled_font_get_font_face(scaled_font);
    plutogfx_unscaled_font_t* unscaled = cairo_font_face_get_user_data(face, &unscaled_font_key);
    if(unscaled == NULL)
        return CAIRO_STATUS_USER_FONT_ERROR;
    const double scale = 1.0 / unscaled->units_per_em;
    cairo_scale(cr, scale, -scale);
    hb_font_draw_glyph(unscaled->hb, glyph, get_cairo_draw_funcs(), cr);
    cairo_fill(cr);
    return CAIRO_STATUS_SUCCESS;
}

static cairo_font_face_t* create_cairo_font_face(plutogfx_unscaled_font_t* unscaled)
{
    cairo_font_face_t* face = cairo_user_font_face_create();
    cairo_user_font_face_set_render_glyph_func(face, render_glyph);
    cairo_font_face_set_user_data(face, &unscaled_font_key, unscaled, NULL);
    return face;
}

static image_canvas_font_t* image_canvas_font_create(const plutogfx_font_t* font)
{
    image_canvas_font_t* canvas_font = malloc(sizeof(image_canvas_font_t));
    canvas_font->unscaled = plutogfx_unscaled_font_create(font);
    canvas_font->cairo_face = create_cairo_font_face(canvas_font->unscaled);
    canvas_font->color_glyph_map = NULL;
    plutogfx_array_init(&canvas_font->color_glyphs);
    return canvas_font;
}

static void image_canvas_font_destroy(image_canvas_font_t* canvas_font)
{
    for(int i = 0; i < canvas_font->color_glyphs.size; i++)
        plutogfx_picture_destroy(canvas_font->color_glyphs.data[i]);
    plutogfx_array_destroy(&canvas_font->color_glyphs);
    hb_map_destroy(canvas_font->color_glyph_map);
    cairo_font_face_set_user_data(canvas_font->cairo_face, &unscaled_font_key, NULL, NULL);
    cairo_font_face_destroy(canvas_font->cairo_face);
    plutogfx_unscaled_font_destroy(canvas_font->unscaled);
    free(canvas_font);
}

static image_canvas_font_t* image_canvas_get_font(plutogfx_image_canvas_t* canvas, const plutogfx_font_t* font)
{
    for(int i = 0; i < canvas->fonts.size; i++) {
        image_canvas_font_t* canvas_font = canvas->fonts.data[i];
        if(plutogfx_unscaled_font_matches(canvas_font->unscaled, font)) {
            return canvas_font;
        }
    }

    image_canvas_font_t* canvas_font = image_canvas_font_create(font);
    plutogfx_array_push(&canvas->fonts, canvas_font);
    return canvas_font;
}

static plutogfx_picture_t* image_canvas_font_get_color_glyph(image_canvas_font_t* canvas_font, uint32_t glyph)
{
    if(canvas_font->color_glyph_map == NULL)
        canvas_font->color_glyph_map = hb_map_create();
    const hb_codepoint_t index = hb_map_get(canvas_font->color_glyph_map, glyph);
    if(index != HB_MAP_VALUE_INVALID)
        return canvas_font->color_glyphs.data[index];
    hb_map_set(canvas_font->color_glyph_map, glyph, canvas_font->color_glyphs.size);
    plutogfx_picture_t* picture = plutogfx_record_color_glyph(canvas_font->unscaled, glyph);
    plutogfx_array_push(&canvas_font->color_glyphs, picture);
    return picture;
}

static void image_canvas_set_font(plutogfx_image_canvas_t* canvas, image_canvas_font_t* canvas_font, const plutogfx_font_t* font)
{
    const double size = plutogfx_font_get_size(font);
    const double slant = plutogfx_font_get_slant(font);

    cairo_matrix_t font_matrix;
    cairo_matrix_init(&font_matrix, size, 0, -slant * size, size, 0, 0);
    cairo_set_font_face(canvas->cairo, canvas_font->cairo_face);
    cairo_set_font_matrix(canvas->cairo, &font_matrix);
}

static void image_canvas_paint_glyphs(plutogfx_image_canvas_t* canvas, image_canvas_font_t* canvas_font,
    const plutogfx_glyph_run_t* glyph_run, const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    if(!image_canvas_set_paint(canvas, paint))
        return;
    int num_glyphs = 0;
    cairo_glyph_t* glyphs = cairo_glyph_allocate(glyph_run->num_glyphs);
    for(int i = 0; i < glyph_run->num_glyphs; i++) {
        const plutogfx_glyph_t* glyph = &glyph_run->glyphs[i];
        if(stroke_data == NULL && plutogfx_unscaled_font_has_color_glyph(canvas_font->unscaled, glyph->index))
            continue;
        glyphs[num_glyphs].index = glyph->index;
        glyphs[num_glyphs].x = glyph->x;
        glyphs[num_glyphs].y = glyph->y;
        num_glyphs++;
    }

    image_canvas_set_font(canvas, canvas_font, glyph_run->font);
    if(stroke_data) {
        image_canvas_set_stroke_data(canvas, stroke_data);
        cairo_glyph_path(canvas->cairo, glyphs, num_glyphs);
        cairo_stroke(canvas->cairo);
    } else {
        cairo_show_glyphs(canvas->cairo, glyphs, num_glyphs);
    }

    cairo_glyph_free(glyphs);
}

static void image_canvas_paint_color_glyphs(plutogfx_image_canvas_t* canvas, image_canvas_font_t* canvas_font,
    const plutogfx_glyph_run_t* glyph_run, const plutogfx_paint_t* paint)
{
    const float scale = plutogfx_font_get_size(glyph_run->font) / canvas_font->unscaled->units_per_em;
    const float slant = plutogfx_font_get_slant(glyph_run->font);
    for(int i = 0; i < glyph_run->num_glyphs; i++) {
        const plutogfx_glyph_t* glyph = &glyph_run->glyphs[i];
        plutogfx_picture_t* picture = image_canvas_font_get_color_glyph(canvas_font, glyph->index);
        if(picture == NULL)
            continue;
        plutogfx_matrix_t matrix;
        plutogfx_matrix_init(&matrix, scale, 0, slant * scale, -scale, glyph->x, glyph->y);

        plutogfx_canvas_save(&canvas->base);
        plutogfx_canvas_transform(&canvas->base, &matrix);
        plutogfx_canvas_draw_picture(&canvas->base, picture, paint->opacity, paint->blend_mode);
        plutogfx_canvas_restore(&canvas->base);
    }
}

static void image_canvas_draw_glyphs(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_glyph_run_t* glyph_run,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_image_canvas_t* canvas = closure;
    if(glyph_run->num_glyphs == 0)
        return;
    image_canvas_font_t* canvas_font = image_canvas_get_font(canvas, glyph_run->font);
    cairo_save(canvas->cairo);
    image_canvas_set_matrix(canvas, &state->matrix);
    image_canvas_paint_glyphs(canvas, canvas_font, glyph_run, stroke_data, paint);
    cairo_restore(canvas->cairo);

    if(stroke_data == NULL && plutogfx_font_face_has_color(canvas_font->unscaled->face)) {
        image_canvas_paint_color_glyphs(canvas, canvas_font, glyph_run, paint);
    }
}

static void image_canvas_draw_image(void* closure, const plutogfx_canvas_state_t* state, plutogfx_image_t* image,
    const plutogfx_rect_t* src_rect, const plutogfx_rect_t* dst_rect,
    float opacity, plutogfx_blend_mode_t blend_mode)
{
    plutogfx_image_canvas_t* canvas = closure;
    cairo_save(canvas->cairo);
    image_canvas_set_matrix(canvas, &state->matrix);
    cairo_rectangle(canvas->cairo, dst_rect->x, dst_rect->y, dst_rect->w, dst_rect->h);
    cairo_clip(canvas->cairo);

    cairo_translate(canvas->cairo, dst_rect->x, dst_rect->y);
    cairo_scale(canvas->cairo, dst_rect->w / src_rect->w, dst_rect->h / src_rect->h);
    cairo_translate(canvas->cairo, -src_rect->x, -src_rect->y);

    cairo_surface_t* surface = create_image_surface(image);
    cairo_set_source_surface(canvas->cairo, surface, 0, 0);
    cairo_surface_destroy(surface);

    cairo_set_operator(canvas->cairo, to_cairo_blend_operator(blend_mode));
    cairo_paint_with_alpha(canvas->cairo, opacity);
    cairo_restore(canvas->cairo);
}

static void image_canvas_draw_picture(void* closure, const plutogfx_canvas_state_t* state, plutogfx_picture_t* picture,
    float opacity, plutogfx_blend_mode_t blend_mode)
{
    plutogfx_image_canvas_t* canvas = closure;
    plutogfx_rect_t extents;
    plutogfx_picture_get_extents(picture, &extents);

    const bool compositing = opacity < 1.f || blend_mode != PLUTOGFX_BLEND_MODE_NORMAL;
    if(compositing) {
        plutogfx_canvas_push_layer(&canvas->base, &extents);
    } else {
        plutogfx_canvas_save(&canvas->base);
        plutogfx_canvas_clip_rect(&canvas->base, &extents);
    }

    plutogfx_picture_playback(picture, &canvas->base);
    if(compositing) {
        plutogfx_composite_t composite;
        composite.opacity = opacity;
        composite.blend_mode = blend_mode;
        composite.mask = NULL;
        composite.mask_type = PLUTOGFX_MASK_TYPE_ALPHA;
        composite.op = PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER;
        plutogfx_canvas_pop_layer(&canvas->base, &composite);
    } else {
        plutogfx_canvas_restore(&canvas->base);
    }
}

static const plutogfx_canvas_backend_t image_canvas_backend = {
    image_canvas_destroy,
    image_canvas_save,
    image_canvas_restore,
    image_canvas_push_layer,
    image_canvas_pop_layer,
    image_canvas_clip_rect,
    image_canvas_clip_path,
    image_canvas_draw_rect,
    image_canvas_draw_path,
    image_canvas_draw_glyphs,
    image_canvas_draw_image,
    image_canvas_draw_picture,
    NULL,
    NULL,
    NULL
};

plutogfx_canvas_t* plutogfx_image_canvas_create(int width, int height)
{
    plutogfx_image_t* image = plutogfx_image_create(width, height);
    if(image == NULL) {
        return NULL;
    }

    cairo_surface_t* surface = create_image_surface(image);
    cairo_t* cairo = cairo_create(surface);
    cairo_surface_destroy(surface);

    const cairo_status_t status = cairo_status(cairo);
    if(status != CAIRO_STATUS_SUCCESS) {
        plutogfx_set_error_message("cairo error: %s", cairo_status_to_string(status));
        cairo_destroy(cairo);
        plutogfx_image_destroy(image);
        return NULL;
    }

    const plutogfx_rect_t extents = PLUTOGFX_MAKE_RECT(0, 0, width, height);

    plutogfx_image_canvas_t* canvas = malloc(sizeof(plutogfx_image_canvas_t));
    plutogfx_canvas_init(&canvas->base, PLUTOGFX_CANVAS_TYPE_IMAGE, &extents, &image_canvas_backend);
    canvas->image = image;
    canvas->cairo = cairo;
    plutogfx_array_init(&canvas->fonts);
    return &canvas->base;
}

const uint8_t* plutogfx_image_canvas_get_pixels(const plutogfx_canvas_t* canvas)
{
    const plutogfx_image_canvas_t* image_canvas = (const plutogfx_image_canvas_t*)(canvas);
    return image_canvas->image->pixels;
}

int plutogfx_image_canvas_get_width(const plutogfx_canvas_t* canvas)
{
    const plutogfx_image_canvas_t* image_canvas = (const plutogfx_image_canvas_t*)(canvas);
    return image_canvas->image->width;
}

int plutogfx_image_canvas_get_height(const plutogfx_canvas_t* canvas)
{
    const plutogfx_image_canvas_t* image_canvas = (const plutogfx_image_canvas_t*)(canvas);
    return image_canvas->image->height;
}

int plutogfx_image_canvas_get_stride(const plutogfx_canvas_t* canvas)
{
    const plutogfx_image_canvas_t* image_canvas = (const plutogfx_image_canvas_t*)(canvas);
    return image_canvas->image->stride;
}

bool plutogfx_image_canvas_write_to_file(const plutogfx_canvas_t* canvas,
    const char* filename, plutogfx_image_format_t format, int quality)
{
    const plutogfx_image_canvas_t* image_canvas = (const plutogfx_image_canvas_t*)(canvas);
    return plutogfx_image_write_to_file(image_canvas->image, filename, format, quality);
}

bool plutogfx_image_canvas_write_to_stream(const plutogfx_canvas_t* canvas,
    plutogfx_stream_write_func_t write_func, void* closure,
    plutogfx_image_format_t format, int quality)
{
    const plutogfx_image_canvas_t* image_canvas = (const plutogfx_image_canvas_t*)(canvas);
    return plutogfx_image_write_to_stream(image_canvas->image, write_func, closure, format, quality);
}

#else

#include "plutogfx.h"

plutogfx_canvas_t* plutogfx_image_canvas_create(int width, int height)
{
    plutogfx_set_error_message("image canvas is not available: built without cairo");
    return NULL;
}

const uint8_t* plutogfx_image_canvas_get_pixels(const plutogfx_canvas_t* canvas)
{
    return NULL;
}

int plutogfx_image_canvas_get_width(const plutogfx_canvas_t* canvas)
{
    return 0;
}

int plutogfx_image_canvas_get_height(const plutogfx_canvas_t* canvas)
{
    return 0;
}

int plutogfx_image_canvas_get_stride(const plutogfx_canvas_t* canvas)
{
    return 0;
}

bool plutogfx_image_canvas_write_to_file(const plutogfx_canvas_t* canvas,
    const char* filename, plutogfx_image_format_t format, int quality)
{
    plutogfx_set_error_message("image canvas is not available: built without cairo");
    return false;
}

bool plutogfx_image_canvas_write_to_stream(const plutogfx_canvas_t* canvas,
    plutogfx_stream_write_func_t write_func, void* closure,
    plutogfx_image_format_t format, int quality)
{
    plutogfx_set_error_message("image canvas is not available: built without cairo");
    return false;
}

#endif // PLUTOGFX_HAS_CAIRO
