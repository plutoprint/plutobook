#ifndef PLUTOGFX_SHADER_H
#define PLUTOGFX_SHADER_H

#include "plutogfx.h"
#include "plutogfx-atomic.h"

struct _plutogfx_shader {
    plutogfx_ref_count_t ref_count;
    plutogfx_shader_type_t type;
};

typedef struct {
    plutogfx_shader_t base;
    plutogfx_color_t color;
} plutogfx_color_shader_t;

typedef struct {
    plutogfx_shader_t base;
    float values[5];
    plutogfx_gradient_stop_t* stops;
    int nstops;
    plutogfx_spread_method_t spread_method;
    plutogfx_matrix_t matrix;
} plutogfx_gradient_shader_t;

typedef struct {
    plutogfx_shader_t base;
    plutogfx_image_t* image;
    plutogfx_tile_mode_t tile_mode;
    plutogfx_matrix_t matrix;
} plutogfx_image_shader_t;

typedef struct {
    plutogfx_shader_t base;
    plutogfx_picture_t* picture;
    plutogfx_tile_mode_t tile_mode;
    plutogfx_matrix_t matrix;
} plutogfx_picture_shader_t;

#endif // PLUTOGFX_SHADER_H
