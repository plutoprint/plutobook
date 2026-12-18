#include "plutogfx-canvas.h"

#include <assert.h>

plutogfx_canvas_type_t plutogfx_canvas_get_type(const plutogfx_canvas_t* canvas)
{
    return canvas->type;
}

plutogfx_canvas_t* plutogfx_canvas_reference(plutogfx_canvas_t* canvas)
{
    plutogfx_increment_reference(canvas);
    return canvas;
}

int plutogfx_canvas_get_reference_count(const plutogfx_canvas_t* canvas)
{
    return plutogfx_get_reference_count(canvas);
}

void plutogfx_canvas_destroy(plutogfx_canvas_t* canvas)
{
    if(plutogfx_destroy_reference(canvas)) {
        plutogfx_array_destroy(&canvas->states);
        canvas->backend->destroy(canvas);
    }
}

void plutogfx_canvas_init(plutogfx_canvas_t* canvas, plutogfx_canvas_type_t type, const plutogfx_canvas_backend_t* backend)
{
    plutogfx_init_reference(canvas);
    plutogfx_array_init(&canvas->states);
    canvas->type = type;
    canvas->backend = backend;
    canvas->state.extents = PLUTOGFX_EMPTY_RECT;
    canvas->state.matrix = PLUTOGFX_IDENTITY_MATRIX;
}

void plutogfx_canvas_save_state(plutogfx_canvas_t* canvas)
{
    plutogfx_array_push(&canvas->states, canvas->state);
}

void plutogfx_canvas_restore_state(plutogfx_canvas_t* canvas)
{
    assert(canvas->states.size > 0);
    canvas->states.size -= 1;
    canvas->state = canvas->states.data[canvas->states.size];
}

void plutogfx_canvas_set_state(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix, const plutogfx_rect_t* extents)
{
    if(matrix)
        canvas->state.matrix = *matrix;
    if(extents) {
        canvas->state.extents = *extents;
    }
}

void plutogfx_canvas_get_clip_extents(const plutogfx_canvas_t* canvas, plutogfx_rect_t* extents)
{
    *extents = canvas->state.extents;
}

void plutogfx_canvas_translate(plutogfx_canvas_t* canvas, float tx, float ty)
{
    plutogfx_matrix_translate(&canvas->state.matrix, tx, ty);
}

void plutogfx_canvas_scale(plutogfx_canvas_t* canvas, float sx, float sy)
{
    plutogfx_matrix_scale(&canvas->state.matrix, sx, sy);
}

void plutogfx_canvas_rotate(plutogfx_canvas_t* canvas, float angle)
{
    plutogfx_matrix_rotate(&canvas->state.matrix, angle);
}

void plutogfx_canvas_transform(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix)
{
    plutogfx_matrix_multiply(&canvas->state.matrix, matrix, &canvas->state.matrix);
}

void plutogfx_canvas_set_matrix(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix)
{
    canvas->state.matrix = *matrix;
}

void plutogfx_canvas_get_matrix(const plutogfx_canvas_t* canvas, plutogfx_matrix_t* matrix)
{
    *matrix = canvas->state.matrix;
}

void plutogfx_canvas_reset_matrix(plutogfx_canvas_t* canvas)
{
    canvas->state.matrix = PLUTOGFX_IDENTITY_MATRIX;
}

void plutogfx_canvas_save(plutogfx_canvas_t* canvas)
{
    plutogfx_canvas_save_state(canvas);
    canvas->backend->save(canvas);
}

void plutogfx_canvas_restore(plutogfx_canvas_t* canvas)
{
    if(canvas->states.size == 0)
        return;
    canvas->backend->restore(canvas);
    plutogfx_canvas_restore_state(canvas);
}

int plutogfx_canvas_get_save_count(const plutogfx_canvas_t* canvas)
{
    return canvas->states.size + 1;
}

void plutogfx_canvas_restore_to_count(plutogfx_canvas_t* canvas, int count)
{
    if(count < 1)
        count = 1;
    while(canvas->states.size + 1 > count) {
        plutogfx_canvas_restore(canvas);
    }
}

void plutogfx_canvas_push_layer(plutogfx_canvas_t* canvas, const plutogfx_rect_t* bounds)
{
    plutogfx_canvas_save_state(canvas);
    if(bounds) {
        plutogfx_rect_t device_bounds;
        plutogfx_matrix_map_rect(&canvas->state.matrix, bounds, &device_bounds);
        plutogfx_rect_intersect(&canvas->state.extents, &canvas->state.extents, &device_bounds);
    }

    canvas->backend->push_layer(canvas, &canvas->state, bounds);
}

void plutogfx_canvas_pop_layer(plutogfx_canvas_t* canvas, const plutogfx_composite_t* composite)
{
    if(canvas->states.size == 0)
        return;
    plutogfx_canvas_restore_state(canvas);
    canvas->backend->pop_layer(canvas, &canvas->state, composite);
}

void plutogfx_canvas_clip_rect(plutogfx_canvas_t* canvas, const plutogfx_rect_t* rect)
{
    plutogfx_rect_t extents;
    plutogfx_matrix_map_rect(&canvas->state.matrix, rect, &extents);
    plutogfx_rect_intersect(&canvas->state.extents, &canvas->state.extents, &extents);

    canvas->backend->clip_rect(canvas, &canvas->state, rect);
}

void plutogfx_canvas_clip_path(plutogfx_canvas_t* canvas, const plutogfx_path_t* path, plutogfx_fill_rule_t clip_rule)
{
    plutogfx_rect_t extents;
    plutogfx_path_extents(path, &canvas->state.matrix, &extents, true);
    plutogfx_rect_intersect(&canvas->state.extents, &canvas->state.extents, &extents);

    canvas->backend->clip_path(canvas, &canvas->state, path, clip_rule);
}

void plutogfx_canvas_draw_rect(plutogfx_canvas_t* canvas, const plutogfx_rect_t* rect,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    canvas->backend->draw_rect(canvas, &canvas->state, rect, stroke_data, paint);
}

void plutogfx_canvas_draw_path(plutogfx_canvas_t* canvas,
    const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    canvas->backend->draw_path(canvas, &canvas->state, path, fill_rule, stroke_data, paint);
}

void plutogfx_canvas_draw_glyphs(plutogfx_canvas_t* canvas, const plutogfx_glyph_run_t* glyph_run,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    if(canvas->backend->draw_glyphs) {
        canvas->backend->draw_glyphs(canvas, &canvas->state, glyph_run, stroke_data, paint);
    }
}

void plutogfx_canvas_draw_image(plutogfx_canvas_t* canvas, plutogfx_image_t* image,
    const plutogfx_rect_t* src_rect, const plutogfx_rect_t* dst_rect,
    float opacity, plutogfx_blend_mode_t blend_mode)
{
    canvas->backend->draw_image(canvas, &canvas->state, image, src_rect, dst_rect, opacity, blend_mode);
}

void plutogfx_canvas_add_link(plutogfx_canvas_t* canvas, const char* url, const plutogfx_rect_t* extents)
{
    if(canvas->backend->add_link) {
        canvas->backend->add_link(canvas, &canvas->state, url, extents);
    }
}

void plutogfx_canvas_add_dest(plutogfx_canvas_t* canvas, const char* name, const plutogfx_point_t* location)
{
    if(canvas->backend->add_dest) {
        canvas->backend->add_dest(canvas, &canvas->state, name, location);
    }
}
