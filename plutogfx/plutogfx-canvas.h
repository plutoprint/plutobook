#ifndef PLUTOGFX_CANVAS_H
#define PLUTOGFX_CANVAS_H

#include "plutogfx.h"
#include "plutogfx-atomic.h"
#include "plutogfx-array.h"

typedef struct {
    plutogfx_rect_t extents;
    plutogfx_matrix_t matrix;
} plutogfx_canvas_state_t;

typedef enum {
    PLUTOGFX_CANVAS_LEVEL_SAVE,
    PLUTOGFX_CANVAS_LEVEL_LAYER
} plutogfx_canvas_level_t;

typedef struct {
    plutogfx_canvas_state_t state;
    plutogfx_canvas_level_t level;
} plutogfx_canvas_saved_state_t;

PLUTOGFX_ARRAY_TYPEDEF(plutogfx_canvas_saved_state_t, plutogfx_canvas_state_array_t);

typedef struct {
    void (*destroy)(void* closure);

    void (*save)(void* closure);
    void (*restore)(void* closure);

    void (*push_layer)(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* bounds);
    void (*pop_layer)(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_composite_t* composite);

    void (*clip_rect)(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* rect);
    void (*clip_path)(void* closure, const plutogfx_canvas_state_t* state,
        const plutogfx_path_t* path, plutogfx_fill_rule_t clip_rule);

    void (*draw_rect)(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* rect,
        const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint);
    void (*draw_path)(void* closure, const plutogfx_canvas_state_t* state,
        const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule,
        const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint);

    void (*draw_glyphs)(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_glyph_run_t* glyph_run,
        const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint);

    void (*draw_image)(void* closure, const plutogfx_canvas_state_t* state, plutogfx_image_t* image,
        const plutogfx_rect_t* src_rect, const plutogfx_rect_t* dst_rect,
        float opacity, plutogfx_blend_mode_t blend_mode);
    void (*draw_picture)(void* closure, const plutogfx_canvas_state_t* state, plutogfx_picture_t* picture,
        float opacity, plutogfx_blend_mode_t blend_mode);

    void (*add_link)(void* closure, const plutogfx_canvas_state_t* state, const char* url, const plutogfx_rect_t* extents);
    void (*add_dest)(void* closure, const plutogfx_canvas_state_t* state, const char* name, const plutogfx_point_t* location);
    void (*add_bookmark)(void* closure, const plutogfx_canvas_state_t* state, const char* title,
        int level, bool open, int order, const plutogfx_point_t* location);
} plutogfx_canvas_backend_t;

struct _plutogfx_canvas {
    plutogfx_canvas_type_t type;
    const plutogfx_canvas_backend_t* backend;
    plutogfx_canvas_state_t state;
    plutogfx_canvas_state_array_t states;
};

void plutogfx_canvas_init(plutogfx_canvas_t* canvas, plutogfx_canvas_type_t type,
    const plutogfx_rect_t* extents, const plutogfx_canvas_backend_t* backend);

void plutogfx_canvas_save_state(plutogfx_canvas_t* canvas, plutogfx_canvas_level_t level);
void plutogfx_canvas_restore_state(plutogfx_canvas_t* canvas);

void plutogfx_canvas_set_state(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix, const plutogfx_rect_t* extents);

#endif // PLUTOGFX_CANVAS_H
