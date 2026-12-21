#include "plutogfx-shader.h"

#include <stdlib.h>

static void* plutogfx_shader_create(plutogfx_shader_type_t type, size_t size)
{
    plutogfx_shader_t* paint = malloc(size);
    plutogfx_init_reference(paint);
    paint->type = type;
    return paint;
}

plutogfx_shader_t* plutogfx_shader_create_color(plutogfx_color_t color)
{
    plutogfx_color_shader_t* solid = plutogfx_shader_create(PLUTOGFX_SHADER_TYPE_COLOR,
        sizeof(plutogfx_color_shader_t));
    solid->color = color;
    return &solid->base;
}

static plutogfx_gradient_shader_t* plutogfx_gradient_create(plutogfx_shader_type_t type,
    const plutogfx_gradient_stop_t* stops, int nstops,
    plutogfx_spread_method_t spread_method, const plutogfx_matrix_t* matrix)
{
    plutogfx_gradient_shader_t* gradient = plutogfx_shader_create(type,
        sizeof(plutogfx_gradient_shader_t) + nstops * sizeof(plutogfx_gradient_stop_t));

    gradient->stops = (plutogfx_gradient_stop_t*)(gradient + 1);
    gradient->nstops = nstops;
    gradient->spread_method = spread_method;
    gradient->matrix = *matrix;

    float prev_offset = 0.f;
    for(int i = 0; i < nstops; ++i) {
        const plutogfx_gradient_stop_t* stop = stops + i;
        gradient->stops[i].offset = plutogfx_maxf(prev_offset, plutogfx_clampf(stop->offset, 0.f, 1.f));
        gradient->stops[i].color = stop->color;
        prev_offset = gradient->stops[i].offset;
    }

    return gradient;
}

plutogfx_shader_t* plutogfx_shader_create_linear_gradient(float x1, float y1, float x2, float y2,
    const plutogfx_gradient_stop_t* stops, int nstops,
    plutogfx_spread_method_t spread_method, const plutogfx_matrix_t* matrix)
{
    if(nstops <= 0 || !plutogfx_matrix_is_invertible(matrix))
        return NULL;
    if(nstops == 1 || (x1 == x2 && y1 == y2)) {
        return plutogfx_shader_create_color(stops[nstops - 1].color);
    }

    plutogfx_gradient_shader_t* gradient = plutogfx_gradient_create(PLUTOGFX_SHADER_TYPE_LINEAR_GRADIENT,
        stops, nstops, spread_method, matrix);
    gradient->values[0] = x1;
    gradient->values[1] = y1;
    gradient->values[2] = x2;
    gradient->values[3] = y2;
    return &gradient->base;
}

plutogfx_shader_t* plutogfx_shader_create_radial_gradient(float cx, float cy, float r, float fx, float fy,
    const plutogfx_gradient_stop_t* stops, int nstops,
    plutogfx_spread_method_t spread_method, const plutogfx_matrix_t* matrix)
{
    if(nstops <= 0 || !plutogfx_matrix_is_invertible(matrix))
        return NULL;
    if(nstops == 1 || r <= 0.f) {
        return plutogfx_shader_create_color(stops[nstops - 1].color);
    }

    plutogfx_gradient_shader_t* gradient = plutogfx_gradient_create(PLUTOGFX_SHADER_TYPE_RADIAL_GRADIENT,
        stops, nstops, spread_method, matrix);
    gradient->values[0] = cx;
    gradient->values[1] = cy;
    gradient->values[2] = r;
    gradient->values[3] = fx;
    gradient->values[4] = fy;
    return &gradient->base;
}

plutogfx_shader_t* plutogfx_shader_create_for_image(plutogfx_image_t* image,
    plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix)
{
    if(!plutogfx_matrix_is_invertible(matrix))
        return NULL;
    plutogfx_image_shader_t* pattern = plutogfx_shader_create(PLUTOGFX_SHADER_TYPE_IMAGE,
        sizeof(plutogfx_image_shader_t));
    pattern->image = plutogfx_image_reference(image);
    pattern->tile_mode = tile_mode;
    pattern->matrix = *matrix;
    return &pattern->base;
}

plutogfx_shader_t* plutogfx_shader_create_for_picture(plutogfx_picture_t* picture,
    plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix)
{
    if(!plutogfx_matrix_is_invertible(matrix))
        return NULL;
    plutogfx_picture_shader_t* pattern = plutogfx_shader_create(PLUTOGFX_SHADER_TYPE_PICTURE,
        sizeof(plutogfx_picture_shader_t));
    pattern->picture = plutogfx_picture_reference(picture);
    pattern->tile_mode = tile_mode;
    pattern->matrix = *matrix;
    return &pattern->base;
}

plutogfx_shader_type_t plutogfx_shader_get_type(const plutogfx_shader_t* shader)
{
    return shader->type;
}

plutogfx_shader_t* plutogfx_shader_reference(plutogfx_shader_t* shader)
{
    plutogfx_increment_reference(shader);
    return shader;
}

int plutogfx_shader_get_reference_count(const plutogfx_shader_t* shader)
{
    return plutogfx_get_reference_count(shader);
}

void plutogfx_shader_destroy(plutogfx_shader_t* shader)
{
    if(plutogfx_destroy_reference(shader)) {
        if(shader->type == PLUTOGFX_SHADER_TYPE_IMAGE) {
            plutogfx_image_shader_t* pattern = (plutogfx_image_shader_t*)(shader);
            plutogfx_image_destroy(pattern->image);
        } else if(shader->type == PLUTOGFX_SHADER_TYPE_PICTURE) {
            plutogfx_picture_shader_t* pattern = (plutogfx_picture_shader_t*)(shader);
            plutogfx_picture_destroy(pattern->picture);
        }

        free(shader);
    }
}
