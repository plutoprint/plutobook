#ifndef PLUTOGFX_OTSVG_H
#define PLUTOGFX_OTSVG_H

#include "plutogfx.h"

typedef struct _plutogfx_otsvg_document plutogfx_otsvg_document_t;

plutogfx_otsvg_document_t* plutogfx_otsvg_document_load_from_data(const char* data, int length,
    const char* id, float width, float height, plutogfx_destroy_func_t destroy_func, void* closure);
plutogfx_otsvg_document_t* plutogfx_otsvg_document_load_from_file(const char* filename,
    const char* id, float width, float height);

typedef bool (*plutogfx_otsvg_palette_func_t)(void* closure, const char* name, int length, plutogfx_color_t* color);

void plutogfx_otsvg_document_render(const plutogfx_otsvg_document_t* document, plutogfx_canvas_t* canvas,
    const plutogfx_matrix_t* matrix, plutogfx_color_t current_color,
    plutogfx_otsvg_palette_func_t palette_func, void* closure);

void plutogfx_otsvg_document_extents(const plutogfx_otsvg_document_t* document, plutogfx_rect_t* extents);

float plutogfx_otsvg_document_get_width(const plutogfx_otsvg_document_t* document);
float plutogfx_otsvg_document_get_height(const plutogfx_otsvg_document_t* document);

void plutogfx_otsvg_document_destroy(plutogfx_otsvg_document_t* document);

#endif // PLUTOGFX_OTSVG_H
