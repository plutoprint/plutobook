#include "plutogfx-canvas.h"

#include <stdlib.h>
#include <string.h>

#define PICTURE_BLOCK_SIZE 256
#define PICTURE_ALIGNMENT _Alignof(max_align_t)

typedef struct picture_block {
    struct picture_block* next;
    size_t capacity;
    size_t size;
    max_align_t data[];
} picture_block_t;

typedef enum {
    PICTURE_COMMAND_SAVE,
    PICTURE_COMMAND_RESTORE,
    PICTURE_COMMAND_PUSH_LAYER,
    PICTURE_COMMAND_POP_LAYER,
    PICTURE_COMMAND_CLIP_RECT,
    PICTURE_COMMAND_CLIP_PATH,
    PICTURE_COMMAND_DRAW_RECT,
    PICTURE_COMMAND_DRAW_PATH,
    PICTURE_COMMAND_DRAW_GLYPHS,
    PICTURE_COMMAND_DRAW_IMAGE,
    PICTURE_COMMAND_ADD_LINK,
    PICTURE_COMMAND_ADD_DEST
} picture_command_type_t;

typedef struct picture_command {
    struct picture_command* next;
    picture_command_type_t type;
    plutogfx_matrix_t* matrix;
} picture_command_t;

typedef struct {
    picture_command_t base;
    plutogfx_rect_t* bounds;
} picture_push_layer_t;

typedef struct {
    picture_command_t base;
    plutogfx_composite_t composite;
} picture_pop_layer_t;

typedef struct {
    picture_command_t base;
    plutogfx_rect_t rect;
} picture_clip_rect_t;

typedef struct {
    picture_command_t base;
    plutogfx_path_t* path;
    plutogfx_fill_rule_t clip_rule;
} picture_clip_path_t;

typedef struct {
    picture_command_t base;
    plutogfx_rect_t rect;
    plutogfx_stroke_data_t* stroke_data;
    plutogfx_paint_t* paint;
} picture_draw_rect_t;

typedef struct {
    picture_command_t base;
    plutogfx_path_t* path;
    plutogfx_fill_rule_t fill_rule;
    plutogfx_stroke_data_t* stroke_data;
    plutogfx_paint_t* paint;
} picture_draw_path_t;

typedef struct {
    picture_command_t base;
    plutogfx_glyph_run_t glyph_run;
    plutogfx_stroke_data_t* stroke_data;
    plutogfx_paint_t* paint;
} picture_draw_glyphs_t;

typedef struct {
    picture_command_t base;
    plutogfx_image_t* image;
    plutogfx_rect_t src_rect;
    plutogfx_rect_t dst_rect;
    float opacity;
    plutogfx_blend_mode_t blend_mode;
} picture_draw_image_t;

typedef struct {
    picture_command_t base;
    char* url;
    plutogfx_rect_t extents;
} picture_add_link_t;

typedef struct {
    picture_command_t base;
    char* name;
    plutogfx_point_t location;
} picture_add_dest_t;

struct _plutogfx_picture {
    plutogfx_ref_count_t ref_count;
    plutogfx_rect_t extents;
    picture_command_t* head;
    picture_command_t* tail;
    picture_block_t* blocks;
};

static plutogfx_picture_t* picture_create(const plutogfx_rect_t* extents)
{
    plutogfx_picture_t* picture = malloc(sizeof(plutogfx_picture_t));
    plutogfx_init_reference(picture);
    picture->extents = *extents;
    picture->head = NULL;
    picture->tail = NULL;
    picture->blocks = NULL;
    return picture;
}

static void* picture_alloc(plutogfx_picture_t* picture, size_t size)
{
    size = (size + PICTURE_ALIGNMENT - 1) & ~(PICTURE_ALIGNMENT - 1);
    picture_block_t* block = picture->blocks;
    if(block == NULL || block->size + size > block->capacity) {
        size_t capacity = PLUTOGFX_MAX(size, PICTURE_BLOCK_SIZE);
        block = malloc(sizeof(picture_block_t) + capacity);
        block->next = picture->blocks;
        block->capacity = capacity;
        block->size = 0;
        picture->blocks = block;
    }

    void* data = (char*)(block->data) + block->size;
    block->size += size;
    return data;
}

static void* picture_copy(plutogfx_picture_t* picture, const void* data, size_t size)
{
    if(data == NULL)
        return NULL;
    void* copy = picture_alloc(picture, size);
    memcpy(copy, data, size);
    return copy;
}

static void* picture_add_command(plutogfx_picture_t* picture, picture_command_type_t type,
    const plutogfx_matrix_t* matrix, size_t size)
{
    picture_command_t* command = picture_alloc(picture, size);
    command->next = NULL;
    command->type = type;
    command->matrix = picture_copy(picture, matrix, sizeof(plutogfx_matrix_t));
    if(picture->tail) {
        picture->tail->next = command;
    } else {
        picture->head = command;
    }

    picture->tail = command;
    return command;
}

static plutogfx_stroke_data_t* picture_copy_stroke_data(plutogfx_picture_t* picture, const plutogfx_stroke_data_t* stroke_data)
{
    if(stroke_data == NULL)
        return NULL;
    plutogfx_stroke_data_t* copy = picture_copy(picture, stroke_data, sizeof(plutogfx_stroke_data_t));
    copy->dash_array = picture_copy(picture, stroke_data->dash_array, stroke_data->dash_count * sizeof(float));
    return copy;
}

static plutogfx_paint_t* picture_copy_paint(plutogfx_picture_t* picture, const plutogfx_paint_t* paint)
{
    if(paint == NULL)
        return NULL;
    plutogfx_paint_t* copy = picture_copy(picture, paint, sizeof(plutogfx_paint_t));
    copy->shader = plutogfx_shader_reference(copy->shader);
    return copy;
}

static void picture_destroy_paint(plutogfx_paint_t* paint)
{
    if(paint && paint->shader) {
        plutogfx_shader_destroy(paint->shader);
    }
}

plutogfx_picture_t* plutogfx_picture_reference(plutogfx_picture_t* picture)
{
    plutogfx_increment_reference(picture);
    return picture;
}

int plutogfx_picture_get_reference_count(const plutogfx_picture_t* picture)
{
    return plutogfx_get_reference_count(picture);
}

void plutogfx_picture_destroy(plutogfx_picture_t* picture)
{
    if(!plutogfx_destroy_reference(picture))
        return;
    for(picture_command_t* command = picture->head; command; command = command->next) {
        switch(command->type) {
        case PICTURE_COMMAND_POP_LAYER: {
            picture_pop_layer_t* cmd = (picture_pop_layer_t*)(command);
            plutogfx_picture_destroy(cmd->composite.mask);
            break;
        }

        case PICTURE_COMMAND_CLIP_PATH: {
            picture_clip_path_t* cmd = (picture_clip_path_t*)(command);
            plutogfx_path_destroy(cmd->path);
            break;
        }

        case PICTURE_COMMAND_DRAW_RECT: {
            picture_draw_rect_t* cmd = (picture_draw_rect_t*)(command);
            picture_destroy_paint(cmd->paint);
            break;
        }

        case PICTURE_COMMAND_DRAW_PATH: {
            picture_draw_path_t* cmd = (picture_draw_path_t*)(command);
            plutogfx_path_destroy(cmd->path);
            picture_destroy_paint(cmd->paint);
            break;
        }

        case PICTURE_COMMAND_DRAW_GLYPHS: {
            picture_draw_glyphs_t* cmd = (picture_draw_glyphs_t*)(command);
            plutogfx_font_destroy(cmd->glyph_run.font);
            picture_destroy_paint(cmd->paint);
            break;
        }

        case PICTURE_COMMAND_DRAW_IMAGE: {
            picture_draw_image_t* cmd = (picture_draw_image_t*)(command);
            plutogfx_image_destroy(cmd->image);
            break;
        }

        default:
            break;
        }
    }

    picture_block_t* block = picture->blocks;
    while(block) {
        picture_block_t* next = block->next;
        free(block);
        block = next;
    }

    free(picture);
}

void plutogfx_picture_get_extents(const plutogfx_picture_t* picture, plutogfx_rect_t* extents)
{
    *extents = picture->extents;
}

static void picture_playback(const plutogfx_picture_t* picture, plutogfx_canvas_t* canvas, const plutogfx_matrix_t* base)
{
    for(const picture_command_t* command = picture->head; command; command = command->next) {
        if(command->matrix) {
            plutogfx_matrix_t matrix;
            plutogfx_matrix_multiply(&matrix, command->matrix, base);
            plutogfx_canvas_set_matrix(canvas, &matrix);
        }

        switch(command->type) {
        case PICTURE_COMMAND_SAVE:
            plutogfx_canvas_save(canvas);
            break;
        case PICTURE_COMMAND_RESTORE:
            plutogfx_canvas_restore(canvas);
            break;
        case PICTURE_COMMAND_PUSH_LAYER: {
            const picture_push_layer_t* cmd = (const picture_push_layer_t*)(command);
            plutogfx_canvas_push_layer(canvas, cmd->bounds);
            break;
        }

        case PICTURE_COMMAND_POP_LAYER: {
            const picture_pop_layer_t* cmd = (const picture_pop_layer_t*)(command);
            plutogfx_canvas_pop_layer(canvas, &cmd->composite);
            break;
        }

        case PICTURE_COMMAND_CLIP_RECT: {
            const picture_clip_rect_t* cmd = (const picture_clip_rect_t*)(command);
            plutogfx_canvas_clip_rect(canvas, &cmd->rect);
            break;
        }

        case PICTURE_COMMAND_CLIP_PATH: {
            const picture_clip_path_t* cmd = (const picture_clip_path_t*)(command);
            plutogfx_canvas_clip_path(canvas, cmd->path, cmd->clip_rule);
            break;
        }

        case PICTURE_COMMAND_DRAW_RECT: {
            const picture_draw_rect_t* cmd = (const picture_draw_rect_t*)(command);
            plutogfx_canvas_draw_rect(canvas, &cmd->rect, cmd->stroke_data, cmd->paint);
            break;
        }

        case PICTURE_COMMAND_DRAW_PATH: {
            const picture_draw_path_t* cmd = (const picture_draw_path_t*)(command);
            plutogfx_canvas_draw_path(canvas, cmd->path, cmd->fill_rule, cmd->stroke_data, cmd->paint);
            break;
        }

        case PICTURE_COMMAND_DRAW_GLYPHS: {
            const picture_draw_glyphs_t* cmd = (const picture_draw_glyphs_t*)(command);
            plutogfx_canvas_draw_glyphs(canvas, &cmd->glyph_run, cmd->stroke_data, cmd->paint);
            break;
        }

        case PICTURE_COMMAND_DRAW_IMAGE: {
            const picture_draw_image_t* cmd = (const picture_draw_image_t*)(command);
            plutogfx_canvas_draw_image(canvas, cmd->image, &cmd->src_rect, &cmd->dst_rect, cmd->opacity, cmd->blend_mode);
            break;
        }

        case PICTURE_COMMAND_ADD_LINK: {
            const picture_add_link_t* cmd = (const picture_add_link_t*)(command);
            plutogfx_canvas_add_link(canvas, cmd->url, &cmd->extents);
            break;
        }

        case PICTURE_COMMAND_ADD_DEST: {
            const picture_add_dest_t* cmd = (const picture_add_dest_t*)(command);
            plutogfx_canvas_add_dest(canvas, cmd->name, &cmd->location);
            break;
        }

        default:
            break;
        }
    }
}

void plutogfx_canvas_draw_picture(plutogfx_canvas_t* canvas, plutogfx_picture_t* picture,
    float opacity, plutogfx_blend_mode_t blend_mode)
{
    plutogfx_matrix_t base;
    plutogfx_canvas_get_matrix(canvas, &base);

    const bool layered = opacity < 1.f || blend_mode != PLUTOGFX_BLEND_MODE_NORMAL;
    if(layered) {
        plutogfx_canvas_push_layer(canvas, &picture->extents);
    } else {
        plutogfx_canvas_save(canvas);
        plutogfx_canvas_clip_rect(canvas, &picture->extents);
    }

    picture_playback(picture, canvas, &base);
    if(layered) {
        plutogfx_composite_t composite;
        composite.opacity = opacity;
        composite.blend_mode = blend_mode;
        composite.mask = NULL;
        composite.mask_type = PLUTOGFX_MASK_TYPE_ALPHA;
        composite.op = PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER;
        plutogfx_canvas_pop_layer(canvas, &composite);
    } else {
        plutogfx_canvas_restore(canvas);
    }
}

typedef struct {
    plutogfx_canvas_t base;
    plutogfx_picture_t* picture;
    plutogfx_byte_array_t levels;
} plutogfx_recording_canvas_t;

enum {
    RECORDING_LEVEL_SAVE,
    RECORDING_LEVEL_LAYER
};

static void recording_canvas_destroy(void* closure)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture)
        plutogfx_picture_destroy(canvas->picture);
    plutogfx_array_destroy(&canvas->levels);
    free(canvas);
}

static void recording_canvas_save(void* closure)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_add_command(canvas->picture, PICTURE_COMMAND_SAVE, NULL, sizeof(picture_command_t));
    plutogfx_array_push(&canvas->levels, RECORDING_LEVEL_SAVE);
}

static void recording_canvas_restore(void* closure)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_add_command(canvas->picture, PICTURE_COMMAND_RESTORE, NULL, sizeof(picture_command_t));
    if(canvas->levels.size > 0) {
        canvas->levels.size -= 1;
    }
}

static void recording_canvas_push_layer(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* bounds)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_push_layer_t* cmd = picture_add_command(canvas->picture, PICTURE_COMMAND_PUSH_LAYER, &state->matrix, sizeof(picture_push_layer_t));
    cmd->bounds = picture_copy(canvas->picture, bounds, sizeof(plutogfx_rect_t));
    plutogfx_array_push(&canvas->levels, RECORDING_LEVEL_LAYER);
}

static void recording_canvas_pop_layer(void* closure, const plutogfx_canvas_state_t* state,
    const plutogfx_composite_t* composite)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_pop_layer_t* cmd = picture_add_command(canvas->picture, PICTURE_COMMAND_POP_LAYER, &state->matrix, sizeof(picture_pop_layer_t));
    cmd->composite = *composite;
    cmd->composite.mask = plutogfx_picture_reference(cmd->composite.mask);
    if(canvas->levels.size > 0) {
        canvas->levels.size -= 1;
    }
}

static void recording_canvas_clip_rect(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* rect)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_clip_rect_t* cmd = picture_add_command(canvas->picture, PICTURE_COMMAND_CLIP_RECT, &state->matrix, sizeof(picture_clip_rect_t));
    cmd->rect = *rect;
}

static void recording_canvas_clip_path(void* closure, const plutogfx_canvas_state_t* state,
    const plutogfx_path_t* path, plutogfx_fill_rule_t clip_rule)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_clip_path_t* cmd = picture_add_command(canvas->picture, PICTURE_COMMAND_CLIP_PATH, &state->matrix, sizeof(picture_clip_path_t));
    cmd->path = plutogfx_path_clone(path, NULL);
    cmd->clip_rule = clip_rule;
}

static void recording_canvas_draw_rect(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* rect,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_draw_rect_t* cmd = picture_add_command(canvas->picture, PICTURE_COMMAND_DRAW_RECT, &state->matrix, sizeof(picture_draw_rect_t));
    cmd->rect = *rect;
    cmd->stroke_data = picture_copy_stroke_data(canvas->picture, stroke_data);
    cmd->paint = picture_copy_paint(canvas->picture, paint);
}

static void recording_canvas_draw_path(void* closure, const plutogfx_canvas_state_t* state,
    const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_draw_path_t* cmd = picture_add_command(canvas->picture, PICTURE_COMMAND_DRAW_PATH, &state->matrix, sizeof(picture_draw_path_t));
    cmd->path = plutogfx_path_clone(path, NULL);
    cmd->fill_rule = fill_rule;
    cmd->stroke_data = picture_copy_stroke_data(canvas->picture, stroke_data);
    cmd->paint = picture_copy_paint(canvas->picture, paint);
}

static void recording_canvas_draw_glyphs(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_glyph_run_t* glyph_run,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_draw_glyphs_t* cmd = picture_add_command(canvas->picture, PICTURE_COMMAND_DRAW_GLYPHS, &state->matrix, sizeof(picture_draw_glyphs_t));
    cmd->glyph_run.font = plutogfx_font_reference(glyph_run->font);
    cmd->glyph_run.text = picture_copy(canvas->picture, glyph_run->text, glyph_run->text_length * sizeof(uint16_t));
    cmd->glyph_run.text_length = glyph_run->text_length;
    cmd->glyph_run.glyphs = picture_copy(canvas->picture, glyph_run->glyphs, glyph_run->num_glyphs * sizeof(plutogfx_glyph_t));
    cmd->glyph_run.num_glyphs = glyph_run->num_glyphs;
    cmd->stroke_data = picture_copy_stroke_data(canvas->picture, stroke_data);
    cmd->paint = picture_copy_paint(canvas->picture, paint);
}

static void recording_canvas_draw_image(void* closure, const plutogfx_canvas_state_t* state, plutogfx_image_t* image,
    const plutogfx_rect_t* src_rect, const plutogfx_rect_t* dst_rect,
    float opacity, plutogfx_blend_mode_t blend_mode)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_draw_image_t* cmd = picture_add_command(canvas->picture, PICTURE_COMMAND_DRAW_IMAGE, &state->matrix, sizeof(picture_draw_image_t));
    cmd->image = plutogfx_image_reference(image);
    cmd->src_rect = *src_rect;
    cmd->dst_rect = *dst_rect;
    cmd->opacity = opacity;
    cmd->blend_mode = blend_mode;
}

static void recording_canvas_add_link(void* closure, const plutogfx_canvas_state_t* state,
    const char* url, const plutogfx_rect_t* extents)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_add_link_t* cmd = picture_add_command(canvas->picture, PICTURE_COMMAND_ADD_LINK, &state->matrix, sizeof(picture_add_link_t));
    cmd->url = picture_copy(canvas->picture, url, strlen(url) + 1);
    cmd->extents = *extents;
}

static void recording_canvas_add_dest(void* closure, const plutogfx_canvas_state_t* state,
    const char* name, const plutogfx_point_t* location)
{
    plutogfx_recording_canvas_t* canvas = closure;
    if(canvas->picture == NULL)
        return;
    picture_add_dest_t* cmd = picture_add_command(canvas->picture, PICTURE_COMMAND_ADD_DEST, &state->matrix, sizeof(picture_add_dest_t));
    cmd->name = picture_copy(canvas->picture, name, strlen(name) + 1);
    cmd->location = *location;
}

static const plutogfx_canvas_backend_t recording_canvas_backend = {
    recording_canvas_destroy,
    recording_canvas_save,
    recording_canvas_restore,
    recording_canvas_push_layer,
    recording_canvas_pop_layer,
    recording_canvas_clip_rect,
    recording_canvas_clip_path,
    recording_canvas_draw_rect,
    recording_canvas_draw_path,
    recording_canvas_draw_glyphs,
    recording_canvas_draw_image,
    recording_canvas_add_link,
    recording_canvas_add_dest
};

plutogfx_canvas_t* plutogfx_recording_canvas_create(const plutogfx_rect_t* extents)
{
    plutogfx_recording_canvas_t* canvas = malloc(sizeof(plutogfx_recording_canvas_t));
    plutogfx_canvas_init(&canvas->base, PLUTOGFX_CANVAS_TYPE_RECORDING, &recording_canvas_backend);
    plutogfx_canvas_set_state(&canvas->base, NULL, extents);
    canvas->picture = picture_create(extents);
    plutogfx_array_init(&canvas->levels);
    return &canvas->base;
}

plutogfx_picture_t* plutogfx_recording_canvas_finish(plutogfx_canvas_t* canvas)
{
    plutogfx_recording_canvas_t* recording = (plutogfx_recording_canvas_t*)(canvas);
    plutogfx_picture_t* picture = recording->picture;
    if(picture == NULL)
        return NULL;
    while(recording->levels.size > 0) {
        if(plutogfx_array_back(&recording->levels) == RECORDING_LEVEL_LAYER) {
            picture_pop_layer_t* cmd = picture_add_command(picture, PICTURE_COMMAND_POP_LAYER, NULL, sizeof(picture_pop_layer_t));
            cmd->composite.opacity = 1.f;
            cmd->composite.blend_mode = PLUTOGFX_BLEND_MODE_NORMAL;
            cmd->composite.mask = NULL;
            cmd->composite.mask_type = PLUTOGFX_MASK_TYPE_ALPHA;
            cmd->composite.op = PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER;
        } else {
            picture_add_command(picture, PICTURE_COMMAND_RESTORE, NULL, sizeof(picture_command_t));
        }

        recording->levels.size -= 1;
    }

    recording->picture = NULL;
    return picture;
}
