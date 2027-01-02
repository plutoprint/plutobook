#include "plutogfx-canvas.h"
#include "plutogfx-stream.h"
#include "plutogfx-shader.h"
#include "plutogfx-image.h"
#include "plutogfx-color-glyph.h"
#include "plutogfx-font-subset.h"

#include <math.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
    char* name;
    int page_object;
    plutogfx_point_t location;
} pdf_named_dest_t;

PLUTOGFX_ARRAY_TYPEDEF(pdf_named_dest_t, pdf_named_dest_array_t);

typedef struct {
    char* title;
    int level;
    bool open;
    int order;
    int page_object;
    plutogfx_point_t location;
} pdf_bookmark_t;

PLUTOGFX_ARRAY_TYPEDEF(pdf_bookmark_t, pdf_bookmark_array_t);

typedef struct {
    int object;
    plutogfx_blend_mode_t blend_mode : 16;
    unsigned char alpha;
    bool stroke;
} pdf_alpha_blend_entry_t;

PLUTOGFX_ARRAY_TYPEDEF(pdf_alpha_blend_entry_t, pdf_alpha_blend_entry_array_t);

typedef struct {
    plutogfx_image_t* image;
    int object;
} pdf_image_entry_t;

PLUTOGFX_ARRAY_TYPEDEF(pdf_image_entry_t, pdf_image_entry_array_t);

typedef struct {
    plutogfx_picture_t* picture;
    int object;
} pdf_picture_entry_t;

PLUTOGFX_ARRAY_TYPEDEF(pdf_picture_entry_t, pdf_picture_entry_array_t);

typedef struct {
    plutogfx_int_array_t gstates;
    plutogfx_int_array_t patterns;
    plutogfx_int_array_t images;
    plutogfx_int_array_t forms;
    plutogfx_int_array_t fonts;
} pdf_resources_t;

typedef struct {
    int object;
    plutogfx_font_subset_t* subset;
    plutogfx_int_array_t color_forms;
} pdf_font_t;

PLUTOGFX_ARRAY_TYPEDEF(pdf_font_t*, pdf_font_array_t);

typedef struct {
    uint32_t start;
    uint32_t end;
    bool save;
} pdf_clip_range_t;

PLUTOGFX_ARRAY_TYPEDEF(pdf_clip_range_t, pdf_clip_range_array_t);

typedef struct pdf_target {
    struct pdf_target* parent;
    plutogfx_output_stream_t* stream;
    plutogfx_rect_t extents;
    pdf_resources_t resources;
    pdf_clip_range_array_t clip_ranges;
    bool needs_group;
} pdf_target_t;

typedef struct {
    plutogfx_canvas_t base;
    plutogfx_pdf_profile_t profile;
    plutogfx_output_stream_t* output;
    pdf_target_t* page;
    pdf_target_t* target;

    pdf_named_dest_array_t named_dests;
    pdf_bookmark_array_t bookmarks;
    pdf_alpha_blend_entry_array_t alpha_blend_entries;
    pdf_image_entry_array_t image_entries;
    pdf_picture_entry_array_t picture_entries;

    pdf_font_array_t fonts;

    plutogfx_uint32_array_t xref_positions;
    plutogfx_int_array_t page_objects;
    plutogfx_int_array_t page_annotations;

    plutogfx_matrix_t page_matrix;

    float page_width;
    float page_height;

    int current_object;
    int page_root;

    int image_quality;
    int compression_level;

    char* title;
    char* author;
    char* subject;
    char* keywords;
    char* creator;
    char* producer;
    char* creation_date;
    char* modification_date;
} plutogfx_pdf_canvas_t;

static pdf_target_t* pdf_target_create(pdf_target_t* parent, const plutogfx_rect_t* extents)
{
    pdf_target_t* target = malloc(sizeof(pdf_target_t));
    target->parent = parent;
    target->stream = plutogfx_memory_stream_create();
    target->extents = *extents;
    plutogfx_array_init(&target->resources.gstates);
    plutogfx_array_init(&target->resources.patterns);
    plutogfx_array_init(&target->resources.images);
    plutogfx_array_init(&target->resources.forms);
    plutogfx_array_init(&target->resources.fonts);
    plutogfx_array_init(&target->clip_ranges);
    target->needs_group = false;
    return target;
}

static void pdf_target_destroy(pdf_target_t* target)
{
    plutogfx_output_stream_destroy(target->stream);
    plutogfx_array_destroy(&target->resources.gstates);
    plutogfx_array_destroy(&target->resources.patterns);
    plutogfx_array_destroy(&target->resources.images);
    plutogfx_array_destroy(&target->resources.forms);
    plutogfx_array_destroy(&target->resources.fonts);
    plutogfx_array_destroy(&target->clip_ranges);
    free(target);
}

static pdf_font_t* pdf_font_create(const plutogfx_font_t* font, int object)
{
    pdf_font_t* pdf_font = malloc(sizeof(pdf_font_t));
    pdf_font->object = object;
    pdf_font->subset = plutogfx_font_subset_create(font);
    plutogfx_array_init(&pdf_font->color_forms);
    return pdf_font;
}

static void pdf_font_destroy(pdf_font_t* pdf_font)
{
    plutogfx_font_subset_destroy(pdf_font->subset);
    plutogfx_array_destroy(&pdf_font->color_forms);
    free(pdf_font);
}

static void pdf_canvas_destroy(void* closure)
{
    plutogfx_pdf_canvas_t* canvas = closure;

    plutogfx_pdf_canvas_finish(&canvas->base);
    plutogfx_output_stream_destroy(canvas->output);
    while(canvas->target) {
        pdf_target_t* target = canvas->target;
        canvas->target = target->parent;
        pdf_target_destroy(target);
    }

    for(int i = 0; i < canvas->named_dests.size; i++)
        free(canvas->named_dests.data[i].name);
    plutogfx_array_destroy(&canvas->named_dests);
    for(int i = 0; i < canvas->bookmarks.size; i++)
        free(canvas->bookmarks.data[i].title);
    plutogfx_array_destroy(&canvas->bookmarks);
    plutogfx_array_destroy(&canvas->alpha_blend_entries);
    for(int i = 0; i < canvas->image_entries.size; i++)
        plutogfx_image_destroy(canvas->image_entries.data[i].image);
    plutogfx_array_destroy(&canvas->image_entries);
    for(int i = 0; i < canvas->picture_entries.size; i++)
        plutogfx_picture_destroy(canvas->picture_entries.data[i].picture);
    plutogfx_array_destroy(&canvas->picture_entries);
    for(int i = 0; i < canvas->fonts.size; i++)
        pdf_font_destroy(canvas->fonts.data[i]);
    plutogfx_array_destroy(&canvas->fonts);
    plutogfx_array_destroy(&canvas->xref_positions);
    plutogfx_array_destroy(&canvas->page_objects);
    plutogfx_array_destroy(&canvas->page_annotations);
    free(canvas->title);
    free(canvas->author);
    free(canvas->subject);
    free(canvas->keywords);
    free(canvas->creator);
    free(canvas->producer);
    free(canvas->creation_date);
    free(canvas->modification_date);
}

static void write_pdf_matrix(plutogfx_output_stream_t* stream, const plutogfx_matrix_t* matrix)
{
    if(matrix->a == 1.f && matrix->b == 0.f && matrix->c == 0.f
        && matrix->d == 1.f && matrix->e == 0.f && matrix->f == 0.f) {
        return;
    }

    plutogfx_output_stream_printf(stream, "%.8g %.8g %.8g %.8g %g %g cm\n",
                                  matrix->a, matrix->b, matrix->c,
                                  matrix->d, matrix->e, matrix->f);
}

typedef enum {
    PDF_PATH_TYPE_CLIP,
    PDF_PATH_TYPE_FILL,
    PDF_PATH_TYPE_STROKE
} pdf_path_type_t;

static void write_pdf_transformed_path(plutogfx_output_stream_t* stream, const plutogfx_path_t* path,
    plutogfx_fill_rule_t fill_rule, const plutogfx_matrix_t* matrix, pdf_path_type_t type)
{
    plutogfx_path_iterator_t it;
    if(type == PDF_PATH_TYPE_CLIP) {
        plutogfx_path_iterator_init(&it, path, matrix);
    } else {
        write_pdf_matrix(stream, matrix);
        plutogfx_path_iterator_init(&it, path, NULL);
    }

    plutogfx_point_t points[3];
    while(plutogfx_path_iterator_has_next(&it)) {
        switch(plutogfx_path_iterator_next(&it, points)) {
        case PLUTOGFX_PATH_COMMAND_MOVE_TO:
            plutogfx_output_stream_printf(stream, "%g %g m ", points[0].x, points[0].y);
            break;
        case PLUTOGFX_PATH_COMMAND_LINE_TO:
            plutogfx_output_stream_printf(stream, "%g %g l ", points[0].x, points[0].y);
            break;
        case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
            plutogfx_output_stream_printf(stream, "%g %g %g %g %g %g c ",
                                          points[0].x, points[0].y, points[1].x,
                                          points[1].y, points[2].x, points[2].y);
            break;
        case PLUTOGFX_PATH_COMMAND_CLOSE:
            plutogfx_output_stream_printf(stream, "h\n");
            break;
        }
    }

    const bool even_odd = fill_rule == PLUTOGFX_FILL_RULE_EVEN_ODD;
    switch(type) {
    case PDF_PATH_TYPE_CLIP:
        plutogfx_output_stream_printf(stream, even_odd ? "W* n\n" : "W n\n");
        break;
    case PDF_PATH_TYPE_FILL:
        plutogfx_output_stream_printf(stream, even_odd ? "f*\n" : "f\n");
        break;
    case PDF_PATH_TYPE_STROKE:
        plutogfx_output_stream_printf(stream, "S\n");
        break;
    }
}

static void pdf_target_begin_clip_range(pdf_target_t* target)
{
    if(target->clip_ranges.size > 0) {
        pdf_clip_range_t* range = &plutogfx_array_back(&target->clip_ranges);
        if(range->save) {
            range->start = target->stream->position;
            plutogfx_output_stream_printf(target->stream, "q\n");
            range->end = target->stream->position;
        }
    }

    const pdf_clip_range_t range = {target->stream->position, target->stream->position, false};
    plutogfx_array_push(&target->clip_ranges, range);
}

static void pdf_target_end_clip_range(pdf_target_t* target)
{
    plutogfx_array_back(&target->clip_ranges).end = target->stream->position;
}

static void pdf_canvas_save(void* closure)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL)
        return;
    const pdf_clip_range_t range = {0, 0, true};
    plutogfx_array_push(&canvas->target->clip_ranges, range);
}

static void pdf_canvas_restore(void* closure)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL)
        return;
    pdf_clip_range_array_t* clip_ranges = &canvas->target->clip_ranges;
    while(clip_ranges->size > 0) {
        const pdf_clip_range_t* range = &clip_ranges->data[--clip_ranges->size];
        if(range->save) {
            if(range->end > range->start)
                plutogfx_output_stream_printf(canvas->target->stream, "Q\n");
            break;
        }
    }
}

static void pdf_canvas_push_layer(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* bounds)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL)
        return;
    canvas->target = pdf_target_create(canvas->target, &state->extents);
    canvas->target->needs_group = bounds != NULL;
}

static int pdf_canvas_request_object(plutogfx_pdf_canvas_t* canvas)
{
    return ++canvas->current_object;
}

static int pdf_canvas_begin_object(plutogfx_pdf_canvas_t* canvas, int object)
{
    if(object < 0)
        object = pdf_canvas_request_object(canvas);
    if(object >= canvas->xref_positions.size)
        plutogfx_array_resize(&canvas->xref_positions, object + 1, 0);
    canvas->xref_positions.data[object] = canvas->output->position;
    plutogfx_output_stream_printf(canvas->output, "%d 0 obj\n", object);
    return object;
}

static void pdf_canvas_end_object(plutogfx_pdf_canvas_t* canvas)
{
    plutogfx_output_stream_printf(canvas->output, "endobj\n");
}

typedef struct {
    int object;
    int length_object;
    uint32_t start;
    bool compressed;
} pdf_stream_object_t;

static void pdf_canvas_begin_stream(plutogfx_pdf_canvas_t* canvas, pdf_stream_object_t* stream,
    int object, bool compressed, const char* format, ...) PLUTOGFX_PRINTF_FORMAT(5, 6);

static void pdf_canvas_begin_stream(plutogfx_pdf_canvas_t* canvas, pdf_stream_object_t* stream,
    int object, bool compressed, const char* format, ...)
{
    stream->object = pdf_canvas_begin_object(canvas, object);
    stream->length_object = pdf_canvas_request_object(canvas);
    stream->compressed = compressed && canvas->compression_level;
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Length %d 0 R\n",
                                  stream->length_object);
    if(stream->compressed)
        plutogfx_output_stream_printf(canvas->output, "/Filter /FlateDecode\n");
    if(format) {
        va_list args;
        va_start(args, format);
        plutogfx_output_stream_vprintf(canvas->output, format, args);
        va_end(args);
    }

    plutogfx_output_stream_printf(canvas->output,
                                  ">>\n"
                                  "stream\n");
    stream->start = canvas->output->position;
}

static void pdf_canvas_write_stream_data(plutogfx_pdf_canvas_t* canvas,
    const pdf_stream_object_t* stream, const uint8_t* data, uint32_t length)
{
    if(stream->compressed) {
        plutogfx_output_stream_write_compressed(canvas->output, data, length, canvas->compression_level);
    } else {
        plutogfx_output_stream_write(canvas->output, data, length);
    }
}

static void pdf_canvas_end_stream(plutogfx_pdf_canvas_t* canvas, const pdf_stream_object_t* stream)
{
    const uint32_t length = canvas->output->position - stream->start;
    plutogfx_output_stream_printf(canvas->output, "\nendstream\n");
    pdf_canvas_end_object(canvas);

    pdf_canvas_begin_object(canvas, stream->length_object);
    plutogfx_output_stream_printf(canvas->output, "%u\n", length);
    pdf_canvas_end_object(canvas);
}

static void write_pdf_resource_entries(plutogfx_output_stream_t* output,
    char prefix, const plutogfx_int_array_t* objects)
{
    for(int i = 0; i < objects->size; i++) {
        plutogfx_output_stream_printf(output, "/%c%d %d 0 R\n",
                                      prefix, objects->data[i], objects->data[i]);
    }
}

static int pdf_canvas_write_resources(plutogfx_pdf_canvas_t* canvas, const pdf_resources_t* resources)
{
    const int object = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output, "<<\n");
    if(resources->gstates.size > 0) {
        plutogfx_output_stream_printf(canvas->output, "/ExtGState <<\n");
        write_pdf_resource_entries(canvas->output, 'G', &resources->gstates);
        plutogfx_output_stream_printf(canvas->output, ">>\n");
    }

    if(resources->patterns.size > 0) {
        plutogfx_output_stream_printf(canvas->output, "/Pattern <<\n");
        write_pdf_resource_entries(canvas->output, 'P', &resources->patterns);
        plutogfx_output_stream_printf(canvas->output, ">>\n");
    }

    if(resources->images.size > 0 || resources->forms.size > 0) {
        plutogfx_output_stream_printf(canvas->output, "/XObject <<\n");
        write_pdf_resource_entries(canvas->output, 'I', &resources->images);
        write_pdf_resource_entries(canvas->output, 'X', &resources->forms);
        plutogfx_output_stream_printf(canvas->output, ">>\n");
    }

    if(resources->fonts.size > 0) {
        plutogfx_output_stream_printf(canvas->output, "/Font <<\n");
        write_pdf_resource_entries(canvas->output, 'F', &resources->fonts);
        plutogfx_output_stream_printf(canvas->output, ">>\n");
    }

    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);
    return object;
}

static void pdf_canvas_write_target_stream(plutogfx_pdf_canvas_t* canvas,
    const pdf_target_t* target, const pdf_stream_object_t* stream)
{
    uint8_t* data;
    const int length = plutogfx_memory_stream_get_content(target->stream, &data);
    pdf_canvas_write_stream_data(canvas, stream, data, length);
}

static int pdf_canvas_write_group(plutogfx_pdf_canvas_t* canvas, const pdf_target_t* layer, const char* group)
{
    const int resources = pdf_canvas_write_resources(canvas, &layer->resources);

    pdf_stream_object_t form_stream;
    pdf_canvas_begin_stream(canvas, &form_stream, -1, true,
                            "/Type /XObject\n"
                            "/Subtype /Form\n"
                            "/BBox [%g %g %g %g]\n"
                            "/Group << %s >>\n"
                            "/Resources %d 0 R\n",
                            layer->extents.x,
                            layer->extents.y,
                            layer->extents.x + layer->extents.w,
                            layer->extents.y + layer->extents.h,
                            group, resources);
    pdf_canvas_write_target_stream(canvas, layer, &form_stream);
    pdf_canvas_end_stream(canvas, &form_stream);
    return form_stream.object;
}

static int pdf_canvas_write_form(plutogfx_pdf_canvas_t* canvas, const pdf_target_t* layer)
{
    return pdf_canvas_write_group(canvas, layer, "/Type /Group /S /Transparency /I true /K false");
}

static int pdf_canvas_add_soft_mask_gstate(plutogfx_pdf_canvas_t* canvas, int group,
    plutogfx_mask_type_t type, bool inverted)
{
    const int gstate = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output, "<<\n/Type /ExtGState\n/SMask << /Type /Mask /S /%s /G %d 0 R%s >>\n>>\n",
                                  type == PLUTOGFX_MASK_TYPE_LUMINANCE ? "Luminosity" : "Alpha",
                                  group, inverted ? " /BC [1]" : "");
    pdf_canvas_end_object(canvas);

    plutogfx_array_push(&canvas->target->resources.gstates, gstate);
    return gstate;
}

static int pdf_canvas_add_inverted_mask_gstate(plutogfx_pdf_canvas_t* canvas, pdf_target_t* group)
{
    plutogfx_output_stream_printf(group->stream, "0 g\n%g %g %g %g re f\n",
                                  group->extents.x, group->extents.y, group->extents.w, group->extents.h);
    const int mask = pdf_canvas_write_group(canvas, group, "/Type /Group /S /Transparency /CS /DeviceGray");
    return pdf_canvas_add_soft_mask_gstate(canvas, mask, PLUTOGFX_MASK_TYPE_LUMINANCE, true);
}

static void pdf_canvas_add_form_resource(plutogfx_pdf_canvas_t* canvas, int form)
{
    plutogfx_int_array_t* forms = &canvas->target->resources.forms;
    for(int i = 0; i < forms->size; i++) {
        if(forms->data[i] == form) {
            return;
        }
    }

    plutogfx_array_push(forms, form);
}

static void pdf_canvas_draw_form(plutogfx_pdf_canvas_t* canvas, int form, int gstate, int mask_gstate)
{
    pdf_canvas_add_form_resource(canvas, form);
    plutogfx_output_stream_printf(canvas->target->stream, "q\n");
    if(gstate)
        plutogfx_output_stream_printf(canvas->target->stream, "/G%d gs\n", gstate);
    if(mask_gstate)
        plutogfx_output_stream_printf(canvas->target->stream, "/G%d gs\n", mask_gstate);
    plutogfx_output_stream_printf(canvas->target->stream, "/X%d Do\nQ\n", form);
}

static const char* to_pdf_blend_mode(plutogfx_blend_mode_t mode)
{
    switch(mode) {
    case PLUTOGFX_BLEND_MODE_MULTIPLY:
        return "Multiply";
    case PLUTOGFX_BLEND_MODE_SCREEN:
        return "Screen";
    case PLUTOGFX_BLEND_MODE_OVERLAY:
        return "Overlay";
    case PLUTOGFX_BLEND_MODE_DARKEN:
        return "Darken";
    case PLUTOGFX_BLEND_MODE_LIGHTEN:
        return "Lighten";
    case PLUTOGFX_BLEND_MODE_COLOR_DODGE:
        return "ColorDodge";
    case PLUTOGFX_BLEND_MODE_COLOR_BURN:
        return "ColorBurn";
    case PLUTOGFX_BLEND_MODE_HARD_LIGHT:
        return "HardLight";
    case PLUTOGFX_BLEND_MODE_SOFT_LIGHT:
        return "SoftLight";
    case PLUTOGFX_BLEND_MODE_DIFFERENCE:
        return "Difference";
    case PLUTOGFX_BLEND_MODE_EXCLUSION:
        return "Exclusion";
    case PLUTOGFX_BLEND_MODE_HUE:
        return "Hue";
    case PLUTOGFX_BLEND_MODE_SATURATION:
        return "Saturation";
    case PLUTOGFX_BLEND_MODE_COLOR:
        return "Color";
    case PLUTOGFX_BLEND_MODE_LUMINOSITY:
        return "Luminosity";
    default:
        return "Normal";
    }
}

static int pdf_canvas_add_alpha_blend_gstate(plutogfx_pdf_canvas_t* canvas,
    float opacity, plutogfx_blend_mode_t blend_mode, bool stroke)
{
    unsigned char alpha = lroundf(opacity * 255.f);
    if(alpha == 255 && blend_mode == PLUTOGFX_BLEND_MODE_NORMAL) {
        return 0;
    }

    if(blend_mode != PLUTOGFX_BLEND_MODE_NORMAL) {
        canvas->target->needs_group = true;
    }

    int gstate = 0;
    for(int i = 0; i < canvas->alpha_blend_entries.size; i++) {
        const pdf_alpha_blend_entry_t* entry = &canvas->alpha_blend_entries.data[i];
        if(entry->blend_mode == blend_mode && entry->alpha == alpha && entry->stroke == stroke) {
            gstate = entry->object;
            break;
        }
    }

    if(gstate == 0) {
        gstate = pdf_canvas_begin_object(canvas, -1);
        plutogfx_output_stream_printf(canvas->output,
                                      "<<\n"
                                      "/%s %g\n",
                                      stroke ? "CA" : "ca",
                                      alpha / 255.0);
        if(blend_mode != PLUTOGFX_BLEND_MODE_NORMAL)
            plutogfx_output_stream_printf(canvas->output, "/BM /%s\n", to_pdf_blend_mode(blend_mode));
        plutogfx_output_stream_printf(canvas->output, ">>\n");
        pdf_canvas_end_object(canvas);

        if(canvas->alpha_blend_entries.size == 256)
            plutogfx_array_clear(&canvas->alpha_blend_entries);
        plutogfx_array_ensure(&canvas->alpha_blend_entries, 1);
        pdf_alpha_blend_entry_t* entry = plutogfx_array_end(&canvas->alpha_blend_entries);
        entry->object = gstate;
        entry->blend_mode = blend_mode;
        entry->alpha = alpha;
        entry->stroke = stroke;
        canvas->alpha_blend_entries.size += 1;
    } else {
        const plutogfx_int_array_t* gstates = &canvas->target->resources.gstates;
        for(int i = 0; i < gstates->size; i++) {
            if(gstates->data[i] == gstate) {
                return gstate;
            }
        }
    }

    plutogfx_array_push(&canvas->target->resources.gstates, gstate);
    return gstate;
}

static int pdf_canvas_add_form_mask_gstate(plutogfx_pdf_canvas_t* canvas, int form, float opacity, bool inverted)
{
    pdf_target_t* target = canvas->target;
    canvas->target = pdf_target_create(target, &target->extents);
    const int opacity_gstate = pdf_canvas_add_alpha_blend_gstate(canvas, opacity, PLUTOGFX_BLEND_MODE_NORMAL, false);
    pdf_canvas_draw_form(canvas, form, opacity_gstate, 0);
    const int mask = pdf_canvas_write_form(canvas, canvas->target);
    pdf_target_destroy(canvas->target);
    canvas->target = target;
    if(!inverted)
        return pdf_canvas_add_soft_mask_gstate(canvas, mask, PLUTOGFX_MASK_TYPE_ALPHA, false);
    pdf_target_t* group = pdf_target_create(target, &target->extents);
    canvas->target = group;
    const int mask_gstate = pdf_canvas_add_soft_mask_gstate(canvas, mask, PLUTOGFX_MASK_TYPE_ALPHA, false);
    plutogfx_output_stream_printf(group->stream, "/G%d gs\n", mask_gstate);
    canvas->target = target;

    const int gstate = pdf_canvas_add_inverted_mask_gstate(canvas, group);
    pdf_target_destroy(group);
    return gstate;
}

static int pdf_canvas_take_destination(plutogfx_pdf_canvas_t* canvas, bool write_form)
{
    pdf_target_t* target = canvas->target;
    pdf_target_t* outside = pdf_target_create(target, &target->extents);

    uint8_t* data;
    plutogfx_memory_stream_get_content(target->stream, &data);

    int saves = 0;
    for(int i = 0; i < target->clip_ranges.size; i++) {
        const pdf_clip_range_t* range = &target->clip_ranges.data[i];
        if(!range->save) {
            plutogfx_output_stream_write(outside->stream, data + range->start, range->end - range->start);
        } else if(range->end > range->start) {
            saves++;
        }
    }

    const bool clipped = outside->stream->position > 0;

    int form = 0;
    if(write_form || clipped) {
        for(int i = 0; i < saves; i++)
            plutogfx_output_stream_printf(target->stream, "Q\n");
        form = pdf_canvas_write_form(canvas, target);
    }

    plutogfx_output_stream_t* stream = target->stream;
    target->stream = plutogfx_memory_stream_create();
    plutogfx_array_clear(&target->resources.gstates);
    plutogfx_array_clear(&target->resources.patterns);
    plutogfx_array_clear(&target->resources.images);
    plutogfx_array_clear(&target->resources.forms);
    plutogfx_array_clear(&target->resources.fonts);

    if(clipped) {
        const int mask_gstate = pdf_canvas_add_inverted_mask_gstate(canvas, outside);
        pdf_canvas_draw_form(canvas, form, 0, mask_gstate);
    }

    plutogfx_memory_stream_get_content(stream, &data);
    for(int i = 0; i < target->clip_ranges.size; i++) {
        pdf_clip_range_t* range = &target->clip_ranges.data[i];
        const uint32_t start = target->stream->position;
        plutogfx_output_stream_write(target->stream, data + range->start, range->end - range->start);
        range->start = start;
        range->end = target->stream->position;
    }

    plutogfx_output_stream_destroy(stream);
    pdf_target_destroy(outside);
    return form;
}

static int pdf_canvas_get_picture_form(plutogfx_pdf_canvas_t* canvas, plutogfx_picture_t* picture);

static int pdf_canvas_add_picture_mask_gstate(plutogfx_pdf_canvas_t* canvas, const plutogfx_composite_t* composite,
    const plutogfx_matrix_t* matrix, const plutogfx_rect_t* extents)
{
    const int form = pdf_canvas_get_picture_form(canvas, composite->mask);

    pdf_target_t* group = pdf_target_create(canvas->target, extents);
    plutogfx_array_push(&group->resources.forms, form);
    write_pdf_matrix(group->stream, matrix);
    plutogfx_output_stream_printf(group->stream, "/X%d Do\n", form);

    int mask;
    if(composite->mask_type == PLUTOGFX_MASK_TYPE_LUMINANCE) {
        mask = pdf_canvas_write_group(canvas, group, "/Type /Group /S /Transparency /CS /DeviceRGB");
    } else {
        mask = pdf_canvas_write_form(canvas, group);
    }

    pdf_target_destroy(group);
    return pdf_canvas_add_soft_mask_gstate(canvas, mask, composite->mask_type, false);
}

static int pdf_canvas_mask_form(plutogfx_pdf_canvas_t* canvas, int form, const plutogfx_composite_t* composite,
    const plutogfx_matrix_t* matrix, const plutogfx_rect_t* extents)
{
    if(composite->mask == NULL)
        return form;
    pdf_target_t* target = canvas->target;
    canvas->target = pdf_target_create(target, extents);
    const int mask_gstate = pdf_canvas_add_picture_mask_gstate(canvas, composite, matrix, extents);
    pdf_canvas_draw_form(canvas, form, 0, mask_gstate);
    const int masked_form = pdf_canvas_write_form(canvas, canvas->target);
    pdf_target_destroy(canvas->target);
    canvas->target = target;
    return masked_form;
}

static void merge_pdf_resource_objects(plutogfx_int_array_t* objects, const plutogfx_int_array_t* source)
{
    const int size = objects->size;
    for(int i = 0; i < source->size; i++) {
        bool found = false;
        for(int j = 0; j < size && !found; j++)
            found = objects->data[j] == source->data[i];
        if(!found) {
            plutogfx_array_push(objects, source->data[i]);
        }
    }
}

static void pdf_target_merge_layer(pdf_target_t* target, const pdf_target_t* layer)
{
    for(int i = 0; i < layer->clip_ranges.size; i++) {
        assert(!layer->clip_ranges.data[i].save);
    }

    merge_pdf_resource_objects(&target->resources.gstates, &layer->resources.gstates);
    merge_pdf_resource_objects(&target->resources.patterns, &layer->resources.patterns);
    merge_pdf_resource_objects(&target->resources.images, &layer->resources.images);
    merge_pdf_resource_objects(&target->resources.forms, &layer->resources.forms);
    merge_pdf_resource_objects(&target->resources.fonts, &layer->resources.fonts);

    uint8_t* data;
    const int length = plutogfx_memory_stream_get_content(layer->stream, &data);
    plutogfx_output_stream_printf(target->stream, "q\n");
    plutogfx_output_stream_write(target->stream, data, length);
    plutogfx_output_stream_printf(target->stream, "Q\n");
}

static void pdf_canvas_composite_layer(plutogfx_pdf_canvas_t* canvas, const pdf_target_t* layer,
    const plutogfx_composite_t* composite, const plutogfx_matrix_t* matrix)
{
    plutogfx_composite_operator_t op = composite->op;
    if(op == PLUTOGFX_COMPOSITE_OPERATOR_DEST)
        return;
    if(canvas->target == canvas->page)
        op = PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER;
    if(op == PLUTOGFX_COMPOSITE_OPERATOR_CLEAR) {
        pdf_canvas_take_destination(canvas, false);
        return;
    }

    if(layer->stream->position == 0) {
        if(op == PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER
            || op == PLUTOGFX_COMPOSITE_OPERATOR_DEST_OVER
            || op == PLUTOGFX_COMPOSITE_OPERATOR_DEST_OUT) {
            return;
        }
    }

    if(canvas->target != canvas->page && op == PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER
        && composite->blend_mode == PLUTOGFX_BLEND_MODE_NORMAL && composite->opacity == 1.f
        && composite->mask == NULL && !layer->needs_group) {
        pdf_target_merge_layer(canvas->target, layer);
        return;
    }

    int source = pdf_canvas_write_form(canvas, layer);
    int destination = 0;
    if(op != PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER) {
        destination = pdf_canvas_take_destination(canvas, op != PLUTOGFX_COMPOSITE_OPERATOR_SRC);
    }

    int gstate = 0;
    int mask_gstate = 0;
    switch(op) {
    case PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER:
    case PLUTOGFX_COMPOSITE_OPERATOR_SRC:
    case PLUTOGFX_COMPOSITE_OPERATOR_DEST_OVER:
        gstate = pdf_canvas_add_alpha_blend_gstate(canvas, composite->opacity, composite->blend_mode, false);
        if(composite->mask)
            mask_gstate = pdf_canvas_add_picture_mask_gstate(canvas, composite, matrix, &layer->extents);
        pdf_canvas_draw_form(canvas, source, gstate, mask_gstate);
        if(op == PLUTOGFX_COMPOSITE_OPERATOR_DEST_OVER)
            pdf_canvas_draw_form(canvas, destination, 0, 0);
        break;
    case PLUTOGFX_COMPOSITE_OPERATOR_SRC_IN:
    case PLUTOGFX_COMPOSITE_OPERATOR_SRC_OUT:
        source = pdf_canvas_mask_form(canvas, source, composite, matrix, &layer->extents);
        gstate = pdf_canvas_add_alpha_blend_gstate(canvas, composite->opacity, composite->blend_mode, false);
        mask_gstate = pdf_canvas_add_form_mask_gstate(canvas, destination, 1.f, op == PLUTOGFX_COMPOSITE_OPERATOR_SRC_OUT);
        pdf_canvas_draw_form(canvas, source, gstate, mask_gstate);
        break;
    case PLUTOGFX_COMPOSITE_OPERATOR_DEST_IN:
    case PLUTOGFX_COMPOSITE_OPERATOR_DEST_OUT:
        source = pdf_canvas_mask_form(canvas, source, composite, matrix, &layer->extents);
        mask_gstate = pdf_canvas_add_form_mask_gstate(canvas, source, composite->opacity, op == PLUTOGFX_COMPOSITE_OPERATOR_DEST_OUT);
        pdf_canvas_draw_form(canvas, destination, 0, mask_gstate);
        break;
    default:
        assert(false);
    }
}

static void pdf_canvas_pop_layer(void* closure, const plutogfx_canvas_state_t* state,
    const plutogfx_composite_t* composite)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL || canvas->target == canvas->page)
        return;
    pdf_target_t* layer = canvas->target;
    canvas->target = layer->parent;
    pdf_canvas_composite_layer(canvas, layer, composite, &state->matrix);
    pdf_target_destroy(layer);
}

static void pdf_canvas_clip_rect(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* rect)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL)
        return;
    plutogfx_point_t points[4] = {
        {rect->x, rect->y},
        {rect->x + rect->w, rect->y},
        {rect->x + rect->w, rect->y + rect->h},
        {rect->x, rect->y + rect->h}
    };

    plutogfx_matrix_map_points(&state->matrix, points, points, 4);

    const bool horizontal_first = points[0].y == points[1].y && points[1].x == points[2].x
                                  && points[2].y == points[3].y && points[3].x == points[0].x;
    const bool vertical_first = points[0].x == points[1].x && points[1].y == points[2].y
                                && points[2].x == points[3].x && points[3].y == points[0].y;

    plutogfx_output_stream_t* stream = canvas->target->stream;

    pdf_target_begin_clip_range(canvas->target);
    if(horizontal_first || vertical_first) {
        const float x = plutogfx_minf(points[0].x, points[2].x);
        const float y = plutogfx_minf(points[0].y, points[2].y);
        const float w = fabsf(points[2].x - points[0].x);
        const float h = fabsf(points[2].y - points[0].y);
        plutogfx_output_stream_printf(stream, "%g %g %g %g re W n\n", x, y, w, h);
    } else {
        plutogfx_output_stream_printf(stream, "%g %g m %g %g l %g %g l %g %g l h W n\n",
                                      points[0].x, points[0].y, points[1].x, points[1].y,
                                      points[2].x, points[2].y, points[3].x, points[3].y);
    }

    pdf_target_end_clip_range(canvas->target);
}

static void pdf_canvas_clip_path(void* closure, const plutogfx_canvas_state_t* state,
    const plutogfx_path_t* path, plutogfx_fill_rule_t clip_rule)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL)
        return;
    pdf_target_begin_clip_range(canvas->target);
    write_pdf_transformed_path(canvas->target->stream, path,
        clip_rule, &state->matrix, PDF_PATH_TYPE_CLIP);
    pdf_target_end_clip_range(canvas->target);
}

static int to_pdf_line_cap(plutogfx_line_cap_t cap)
{
    switch(cap) {
    case PLUTOGFX_LINE_CAP_BUTT:
        return 0;
    case PLUTOGFX_LINE_CAP_ROUND:
        return 1;
    case PLUTOGFX_LINE_CAP_SQUARE:
        return 2;
    }

    return 0;
}

static int to_pdf_line_join(plutogfx_line_join_t join)
{
    switch(join) {
    case PLUTOGFX_LINE_JOIN_MITER:
        return 0;
    case PLUTOGFX_LINE_JOIN_ROUND:
        return 1;
    case PLUTOGFX_LINE_JOIN_BEVEL:
        return 2;
    }

    return 0;
}

static void pdf_canvas_set_solid_paint(plutogfx_pdf_canvas_t* canvas,
    plutogfx_color_t color, float opacity, plutogfx_blend_mode_t blend_mode, bool stroke)
{
    plutogfx_output_stream_printf(canvas->target->stream,
                                  "%.3g %.3g %.3g %s\n",
                                  PLUTOGFX_COLOR_REDF(color), PLUTOGFX_COLOR_GREENF(color), PLUTOGFX_COLOR_BLUEF(color),
                                  stroke ? "RG" : "rg");
    int gstate = pdf_canvas_add_alpha_blend_gstate(canvas, opacity * PLUTOGFX_COLOR_ALPHAF(color), blend_mode, stroke);
    if(gstate) {
        plutogfx_output_stream_printf(canvas->target->stream, "/G%d gs\n", gstate);
    }
}

static plutogfx_gradient_stop_t gradient_stop_at(const plutogfx_gradient_shader_t* gradient, int index)
{
    if(gradient->stops[0].offset > 0.f) {
        if(index == 0) {
            plutogfx_gradient_stop_t stop = gradient->stops[0];
            stop.offset = 0.f;
            return stop;
        }

        --index;
    }

    if(index < gradient->nstops)
        return gradient->stops[index];
    plutogfx_gradient_stop_t stop = gradient->stops[gradient->nstops - 1];
    stop.offset = 1.f;
    return stop;
}

static int gradient_stop_count(const plutogfx_gradient_shader_t* gradient)
{
    int count = gradient->nstops;
    if(gradient->stops[0].offset > 0.f)
        count += 1;
    if(gradient->stops[gradient->nstops - 1].offset < 1.f)
        count += 1;
    return count;
}

static void write_pdf_gradient_color(plutogfx_output_stream_t* stream,
    plutogfx_color_t color, bool alpha)
{
    if(alpha) {
        plutogfx_output_stream_printf(stream, "[%.3g]", PLUTOGFX_COLOR_ALPHAF(color));
    } else {
        plutogfx_output_stream_printf(stream, "[%.3g %.3g %.3g]",
                                      PLUTOGFX_COLOR_REDF(color), PLUTOGFX_COLOR_GREENF(color), PLUTOGFX_COLOR_BLUEF(color));
    }
}

static int pdf_canvas_write_gradient_function(plutogfx_pdf_canvas_t* canvas,
    const plutogfx_gradient_shader_t* gradient, bool alpha)
{
    const int count = gradient_stop_count(gradient);
    const int object = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output, "<<\n/FunctionType 3\n/Domain [0 1]\n/Functions [\n");
    for(int i = 0; i < count - 1; i++) {
        const plutogfx_gradient_stop_t start = gradient_stop_at(gradient, i);
        const plutogfx_gradient_stop_t end = gradient_stop_at(gradient, i + 1);
        plutogfx_output_stream_printf(canvas->output, "<< /FunctionType 2 /Domain [0 1] /N 1 /C0 ");
        write_pdf_gradient_color(canvas->output, start.color, alpha);
        plutogfx_output_stream_printf(canvas->output, " /C1 ");
        write_pdf_gradient_color(canvas->output, end.color, alpha);
        plutogfx_output_stream_printf(canvas->output, " >>\n");
    }

    plutogfx_output_stream_printf(canvas->output, "]\n/Bounds [");
    for(int i = 1; i < count - 1; i++)
        plutogfx_output_stream_printf(canvas->output, " %g", gradient_stop_at(gradient, i).offset);
    plutogfx_output_stream_printf(canvas->output, " ]\n/Encode [");
    for(int i = 0; i < count - 1; i++)
        plutogfx_output_stream_printf(canvas->output, " 0 1");
    plutogfx_output_stream_printf(canvas->output, " ]\n>>\n");
    pdf_canvas_end_object(canvas);
    return object;
}

static int pdf_canvas_write_repeated_function(plutogfx_pdf_canvas_t* canvas,
    int function, int first, int last, bool reflect)
{
    const int object = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output, "<<\n/FunctionType 3\n/Domain [%d %d]\n/Functions [", first, last);
    for(int i = first; i < last; i++)
        plutogfx_output_stream_printf(canvas->output, " %d 0 R", function);
    plutogfx_output_stream_printf(canvas->output, " ]\n/Bounds [");
    for(int i = first + 1; i < last; i++)
        plutogfx_output_stream_printf(canvas->output, " %d", i);
    plutogfx_output_stream_printf(canvas->output, " ]\n/Encode [");
    for(int i = first; i < last; i++) {
        const bool reversed = reflect && (i % 2) != 0;
        plutogfx_output_stream_printf(canvas->output, reversed ? " 1 0" : " 0 1");
    }

    plutogfx_output_stream_printf(canvas->output, " ]\n>>\n");
    pdf_canvas_end_object(canvas);
    return object;
}

#define MAX_GRADIENT_PERIODS 1024

static float linear_gradient_parameter(const plutogfx_gradient_shader_t* gradient, const plutogfx_point_t* point)
{
    const float dx = gradient->values[2] - gradient->values[0];
    const float dy = gradient->values[3] - gradient->values[1];
    return ((point->x - gradient->values[0]) * dx + (point->y - gradient->values[1]) * dy) / (dx * dx + dy * dy);
}

static float radial_gradient_parameter(const plutogfx_gradient_shader_t* gradient, const plutogfx_point_t* point)
{
    const float cdx = gradient->values[0] - gradient->values[3];
    const float cdy = gradient->values[1] - gradient->values[4];
    const float r = gradient->values[2];
    const float px = point->x - gradient->values[3];
    const float py = point->y - gradient->values[4];

    const float a = cdx * cdx + cdy * cdy - r * r;
    const float b = px * cdx + py * cdy;
    const float c = px * px + py * py;
    if(a == 0)
        return b == 0 ? 0 : c / (2 * b);
    const float discriminant = b * b - a * c;
    if(discriminant < 0)
        return 0;
    const float root = sqrtf(discriminant);
    return plutogfx_maxf((b + root) / a, (b - root) / a);
}

typedef struct {
    int first;
    int last;
} pdf_gradient_domain_t;

static void compute_gradient_domain(const plutogfx_gradient_shader_t* gradient,
    const plutogfx_rect_t* extents, const plutogfx_matrix_t* matrix, pdf_gradient_domain_t* domain)
{
    if(gradient->spread_method == PLUTOGFX_SPREAD_METHOD_PAD) {
        domain->first = 0;
        domain->last = 1;
        return;
    }

    plutogfx_matrix_t inverse;
    plutogfx_matrix_invert(matrix, &inverse);
    const plutogfx_point_t corners[4] = {
        {extents->x, extents->y},
        {extents->x + extents->w, extents->y},
        {extents->x, extents->y + extents->h},
        {extents->x + extents->w, extents->y + extents->h}
    };

    const bool radial = gradient->base.type == PLUTOGFX_SHADER_TYPE_RADIAL_GRADIENT;

    float t0 = INFINITY;
    float t1 = -INFINITY;
    for(int i = 0; i < 4; i++) {
        plutogfx_point_t point;
        plutogfx_matrix_map_point(&inverse, corners + i, &point);
        const float t = radial ? radial_gradient_parameter(gradient, &point) : linear_gradient_parameter(gradient, &point);
        t0 = plutogfx_minf(t0, t);
        t1 = plutogfx_maxf(t1, t);
    }

    if(radial)
        t0 = 0;
    domain->first = plutogfx_clampf(floorf(t0), -MAX_GRADIENT_PERIODS, MAX_GRADIENT_PERIODS);
    domain->last = domain->first + plutogfx_clampf(ceilf(t1) - domain->first, 1, MAX_GRADIENT_PERIODS);
}

static int pdf_canvas_write_gradient_pattern(plutogfx_pdf_canvas_t* canvas, const plutogfx_gradient_shader_t* gradient,
    const pdf_gradient_domain_t* domain, const plutogfx_matrix_t* matrix, bool alpha)
{
    const bool radial = gradient->base.type == PLUTOGFX_SHADER_TYPE_RADIAL_GRADIENT;

    const int first = domain->first;
    const int last = domain->last;

    int function = pdf_canvas_write_gradient_function(canvas, gradient, alpha);
    if(gradient->spread_method != PLUTOGFX_SPREAD_METHOD_PAD) {
        function = pdf_canvas_write_repeated_function(canvas, function, first, last,
            gradient->spread_method == PLUTOGFX_SPREAD_METHOD_REFLECT);
    }

    const int object = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /Pattern\n"
                                  "/PatternType 2\n"
                                  "/Matrix [%.8g %.8g %.8g %.8g %g %g]\n"
                                  "/Shading <<\n"
                                  "/ShadingType %d\n"
                                  "/ColorSpace /%s\n",
                                  matrix->a, matrix->b, matrix->c, matrix->d, matrix->e, matrix->f,
                                  radial ? 3 : 2, alpha ? "DeviceGray" : "DeviceRGB");

    if(radial) {
        const float fx = gradient->values[3];
        const float fy = gradient->values[4];
        plutogfx_output_stream_printf(canvas->output, "/Coords [%g %g 0 %g %g %g]\n",
                                      fx, fy,
                                      fx + last * (gradient->values[0] - fx),
                                      fy + last * (gradient->values[1] - fy),
                                      last * gradient->values[2]);
    } else {
        const float x1 = gradient->values[0];
        const float y1 = gradient->values[1];
        const float dx = gradient->values[2] - x1;
        const float dy = gradient->values[3] - y1;
        plutogfx_output_stream_printf(canvas->output, "/Coords [%g %g %g %g]\n",
                                      x1 + first * dx, y1 + first * dy, x1 + last * dx, y1 + last * dy);
    }

    plutogfx_output_stream_printf(canvas->output,
                                  "/Extend [true true]\n"
                                  "/Domain [%d %d]\n"
                                  "/Function %d 0 R\n"
                                  ">>\n"
                                  ">>\n",
                                  first, last, function);
    pdf_canvas_end_object(canvas);
    return object;
}

static int pdf_canvas_write_gradient_mask(plutogfx_pdf_canvas_t* canvas, const plutogfx_gradient_shader_t* gradient,
    const pdf_gradient_domain_t* domain, const plutogfx_matrix_t* matrix, const plutogfx_rect_t* extents)
{
    const int pattern = pdf_canvas_write_gradient_pattern(canvas, gradient, domain, matrix, true);

    pdf_stream_object_t mask_stream;
    pdf_canvas_begin_stream(canvas, &mask_stream, -1, false,
                            "/Type /XObject\n"
                            "/Subtype /Form\n"
                            "/BBox [%g %g %g %g]\n"
                            "/Group << /S /Transparency /CS /DeviceGray >>\n"
                            "/Resources << /Pattern << /P%d %d 0 R >> >>\n",
                            extents->x, extents->y, extents->x + extents->w, extents->y + extents->h,
                            pattern, pattern);
    plutogfx_output_stream_printf(canvas->output, "/Pattern cs /P%d scn %g %g %g %g re f",
                                  pattern, extents->x, extents->y, extents->w, extents->h);
    pdf_canvas_end_stream(canvas, &mask_stream);
    return pdf_canvas_add_soft_mask_gstate(canvas, mask_stream.object, PLUTOGFX_MASK_TYPE_LUMINANCE, false);
}

static bool gradient_has_alpha(const plutogfx_gradient_shader_t* gradient)
{
    for(int i = 0; i < gradient->nstops; i++) {
        if(!PLUTOGFX_COLOR_IS_OPAQUE(gradient->stops[i].color)) {
            return true;
        }
    }

    return false;
}

static void pdf_canvas_compute_pattern_matrices(const plutogfx_pdf_canvas_t* canvas, const plutogfx_canvas_state_t* state,
    const plutogfx_matrix_t* local_matrix, plutogfx_matrix_t* device_matrix, plutogfx_matrix_t* pattern_matrix)
{
    plutogfx_matrix_multiply(device_matrix, local_matrix, &state->matrix);
    if(canvas->target == canvas->page) {
        plutogfx_matrix_multiply(pattern_matrix, device_matrix, &canvas->page_matrix);
    } else {
        *pattern_matrix = *device_matrix;
    }
}

static void pdf_canvas_set_gradient_paint(plutogfx_pdf_canvas_t* canvas, const plutogfx_canvas_state_t* state,
    const plutogfx_gradient_shader_t* gradient, float opacity, plutogfx_blend_mode_t blend_mode, bool stroke)
{
    plutogfx_matrix_t device_matrix, pattern_matrix;
    pdf_canvas_compute_pattern_matrices(canvas, state, &gradient->matrix, &device_matrix, &pattern_matrix);

    pdf_gradient_domain_t domain;
    compute_gradient_domain(gradient, &state->extents, &device_matrix, &domain);

    const int pattern = pdf_canvas_write_gradient_pattern(canvas, gradient, &domain, &pattern_matrix, false);
    plutogfx_array_push(&canvas->target->resources.patterns, pattern);
    plutogfx_output_stream_printf(canvas->target->stream,
                                  stroke ? "/Pattern CS /P%d SCN\n" : "/Pattern cs /P%d scn\n",
                                  pattern);

    const int gstate = pdf_canvas_add_alpha_blend_gstate(canvas, opacity, blend_mode, stroke);
    if(gstate)
        plutogfx_output_stream_printf(canvas->target->stream, "/G%d gs\n", gstate);
    if(gradient_has_alpha(gradient)) {
        plutogfx_output_stream_printf(canvas->target->stream, "/G%d gs\n",
            pdf_canvas_write_gradient_mask(canvas, gradient, &domain, &device_matrix, &state->extents));
    }
}

static const char* to_pdf_colorspace(plutogfx_colorspace_t colorspace)
{
    switch(colorspace) {
    case PLUTOGFX_COLORSPACE_GRAY:
        return "DeviceGray";
    case PLUTOGFX_COLORSPACE_RGB:
        return "DeviceRGB";
    default:
        assert(false);
    }

    return NULL;
}

static int pdf_canvas_write_jpeg_image(plutogfx_pdf_canvas_t* canvas,
    const uint8_t* data, uint32_t length, int width, int height, plutogfx_colorspace_t colorspace)
{
    pdf_stream_object_t image_stream;
    pdf_canvas_begin_stream(canvas, &image_stream, -1, false,
                            "/Type /XObject\n"
                            "/Subtype /Image\n"
                            "/Width %d\n"
                            "/Height %d\n"
                            "/ColorSpace /%s\n"
                            "/BitsPerComponent 8\n"
                            "/Filter /DCTDecode\n",
                            width, height, to_pdf_colorspace(colorspace));
    pdf_canvas_write_stream_data(canvas, &image_stream, data, length);
    pdf_canvas_end_stream(canvas, &image_stream);
    return image_stream.object;
}

static int pdf_canvas_write_reduced_quality_image(plutogfx_pdf_canvas_t* canvas, const plutogfx_image_t* image,
    uint32_t original_length, plutogfx_colorspace_t colorspace)
{
    if(canvas->image_quality >= 100) {
        return 0;
    }

    int object = 0;
    plutogfx_output_stream_t* stream = plutogfx_memory_stream_create();
    if(plutogfx_image_write_to_jpeg_stream(image, stream, canvas->image_quality)) {
        uint8_t* data;
        const uint32_t length = plutogfx_memory_stream_get_content(stream, &data);
        if(length < original_length) {
            object = pdf_canvas_write_jpeg_image(canvas, data, length, image->width, image->height, colorspace);
        }
    }

    plutogfx_output_stream_destroy(stream);
    return object;
}

static int pdf_canvas_write_image(plutogfx_pdf_canvas_t* canvas, const plutogfx_image_t* image)
{
    if(image->jpeg_data && image->jpeg_colorspace != PLUTOGFX_COLORSPACE_UNKNOWN) {
        const int object = pdf_canvas_write_reduced_quality_image(canvas, image, image->jpeg_length, image->jpeg_colorspace);
        if(object == 0)
            return pdf_canvas_write_jpeg_image(canvas, image->jpeg_data, image->jpeg_length, image->width, image->height, image->jpeg_colorspace);
        return object;
    }

    const uint8_t* pixels = plutogfx_image_get_pixels(image);
    const int width = plutogfx_image_get_width(image);
    const int height = plutogfx_image_get_height(image);
    const int stride = plutogfx_image_get_stride(image);

    const int count = width * height;

    uint8_t* rgb = malloc(count * 3);
    uint8_t* alpha = malloc(count);

    assert(rgb && alpha);

    uint8_t* rgb_it = rgb;
    uint8_t* alpha_it = alpha;

    bool has_alpha = false;
    for(int y = 0; y < height; y++) {
        const uint32_t* row = (const uint32_t*)(pixels + y * stride);
        for(int x = 0; x < width; x++) {
            PLUTOGFX_INIT_UNPACK_PIXEL(row[x], r, g, b, a);
            PLUTOGFX_UNPREMULTIPLY_PIXEL(r, g, b, a);
            *rgb_it++ = r;
            *rgb_it++ = g;
            *rgb_it++ = b;
            *alpha_it++ = a;
            if(a < 255) {
                has_alpha = true;
            }
        }
    }

    int smask = 0;
    if(has_alpha) {
        pdf_stream_object_t mask_stream;
        pdf_canvas_begin_stream(canvas, &mask_stream, -1, true,
                                "/Type /XObject\n"
                                "/Subtype /Image\n"
                                "/Width %d\n"
                                "/Height %d\n"
                                "/ColorSpace /DeviceGray\n"
                                "/BitsPerComponent 8\n",
                                width, height);
        pdf_canvas_write_stream_data(canvas, &mask_stream, alpha, count);
        pdf_canvas_end_stream(canvas, &mask_stream);
        smask = mask_stream.object;
    }

    plutogfx_output_stream_t* stream = plutogfx_memory_stream_create();
    plutogfx_output_stream_write_compressed(stream, rgb, count * 3, canvas->compression_level);

    uint8_t* data;
    const uint32_t length = plutogfx_memory_stream_get_content(stream, &data);

    int object = 0;
    if(smask == 0)
        object = pdf_canvas_write_reduced_quality_image(canvas, image, length, PLUTOGFX_COLORSPACE_RGB);
    if(object == 0) {
        char smask_buf[32];
        if(smask)
            snprintf(smask_buf, sizeof(smask_buf), "/SMask %d 0 R\n", smask);
        pdf_stream_object_t image_stream;
        pdf_canvas_begin_stream(canvas, &image_stream, -1, true,
                                "/Type /XObject\n"
                                "/Subtype /Image\n"
                                "/Width %d\n"
                                "/Height %d\n"
                                "/ColorSpace /DeviceRGB\n"
                                "/BitsPerComponent 8\n"
                                "%s",
                                width, height, smask ? smask_buf : "");
        plutogfx_output_stream_write(canvas->output, data, length);
        pdf_canvas_end_stream(canvas, &image_stream);
        object = image_stream.object;
    }

    plutogfx_output_stream_destroy(stream);
    free(rgb);
    free(alpha);
    return object;
}

static int pdf_canvas_get_image_object(plutogfx_pdf_canvas_t* canvas, plutogfx_image_t* image)
{
    for(int i = 0; i < canvas->image_entries.size; i++) {
        if(canvas->image_entries.data[i].image == image) {
            return canvas->image_entries.data[i].object;
        }
    }

    const int object = pdf_canvas_write_image(canvas, image);
    plutogfx_array_ensure(&canvas->image_entries, 1);
    pdf_image_entry_t* entry = plutogfx_array_end(&canvas->image_entries);
    entry->image = plutogfx_image_reference(image);
    entry->object = object;
    canvas->image_entries.size += 1;
    return object;
}

typedef struct {
    float x;
    float y;
} pdf_pattern_step_t;

static void compute_pattern_step(const plutogfx_rect_t* extents, const plutogfx_matrix_t* matrix,
    const plutogfx_rect_t* tile, pdf_pattern_step_t* step)
{
    plutogfx_matrix_t inverse;
    plutogfx_matrix_invert(matrix, &inverse);
    const plutogfx_point_t corners[4] = {
        {extents->x, extents->y},
        {extents->x + extents->w, extents->y},
        {extents->x, extents->y + extents->h},
        {extents->x + extents->w, extents->y + extents->h}
    };

    float x1 = tile->x, y1 = tile->y, x2 = tile->x + tile->w, y2 = tile->y + tile->h;
    for(int i = 0; i < 4; i++) {
        plutogfx_point_t point;
        plutogfx_matrix_map_point(&inverse, corners + i, &point);
        x1 = plutogfx_minf(x1, point.x);
        y1 = plutogfx_minf(y1, point.y);
        x2 = plutogfx_maxf(x2, point.x);
        y2 = plutogfx_maxf(y2, point.y);
    }

    step->x = ceilf(x2 - x1) + 1.f;
    step->y = ceilf(y2 - y1) + 1.f;
}

static void pdf_canvas_set_image_paint(plutogfx_pdf_canvas_t* canvas, const plutogfx_canvas_state_t* state,
    const plutogfx_image_shader_t* shader, float opacity, plutogfx_blend_mode_t blend_mode, bool stroke)
{
    plutogfx_matrix_t device_matrix, pattern_matrix;
    pdf_canvas_compute_pattern_matrices(canvas, state, &shader->matrix, &device_matrix, &pattern_matrix);

    const int width = plutogfx_image_get_width(shader->image);
    const int height = plutogfx_image_get_height(shader->image);

    pdf_pattern_step_t step = {width, height};
    if(shader->tile_mode == PLUTOGFX_TILE_MODE_NONE) {
        const plutogfx_rect_t tile = PLUTOGFX_MAKE_RECT(0, 0, width, height);
        compute_pattern_step(&state->extents, &device_matrix, &tile, &step);
    }

    const int image = pdf_canvas_get_image_object(canvas, shader->image);

    pdf_stream_object_t pattern_stream;
    pdf_canvas_begin_stream(canvas, &pattern_stream, -1, false,
                            "/Type /Pattern\n"
                            "/PatternType 1\n"
                            "/PaintType 1\n"
                            "/TilingType 1\n"
                            "/BBox [0 0 %d %d]\n"
                            "/XStep %g\n"
                            "/YStep %g\n"
                            "/Matrix [%.8g %.8g %.8g %.8g %g %g]\n"
                            "/Resources << /XObject << /I%d %d 0 R >> >>\n",
                            width, height, step.x, step.y,
                            pattern_matrix.a, pattern_matrix.b, pattern_matrix.c,
                            pattern_matrix.d, pattern_matrix.e, pattern_matrix.f,
                            image, image);
    plutogfx_output_stream_printf(canvas->output, "%d 0 0 %d 0 %d cm /I%d Do", width, -height, height, image);
    pdf_canvas_end_stream(canvas, &pattern_stream);

    plutogfx_array_push(&canvas->target->resources.patterns, pattern_stream.object);
    plutogfx_output_stream_printf(canvas->target->stream,
                                  stroke ? "/Pattern CS /P%d SCN\n" : "/Pattern cs /P%d scn\n",
                                  pattern_stream.object);

    const int gstate = pdf_canvas_add_alpha_blend_gstate(canvas, opacity, blend_mode, stroke);
    if(gstate) {
        plutogfx_output_stream_printf(canvas->target->stream, "/G%d gs\n", gstate);
    }
}

static int pdf_canvas_write_picture_form(plutogfx_pdf_canvas_t* canvas, plutogfx_picture_t* picture)
{
    plutogfx_rect_t extents;
    plutogfx_picture_get_extents(picture, &extents);

    pdf_target_t* form = pdf_target_create(canvas->target, &extents);
    canvas->target = form;

    plutogfx_canvas_save_state(&canvas->base, PLUTOGFX_CANVAS_LEVEL_SAVE);
    plutogfx_canvas_set_state(&canvas->base, &PLUTOGFX_IDENTITY_MATRIX, &extents);
    plutogfx_picture_playback(picture, &canvas->base);
    plutogfx_canvas_restore_state(&canvas->base);

    canvas->target = form->parent;
    const int object = pdf_canvas_write_form(canvas, form);
    pdf_target_destroy(form);
    return object;
}

static int pdf_canvas_get_picture_form(plutogfx_pdf_canvas_t* canvas, plutogfx_picture_t* picture)
{
    for(int i = 0; i < canvas->picture_entries.size; i++) {
        if(canvas->picture_entries.data[i].picture == picture) {
            return canvas->picture_entries.data[i].object;
        }
    }

    const int object = pdf_canvas_write_picture_form(canvas, picture);
    plutogfx_array_ensure(&canvas->picture_entries, 1);
    pdf_picture_entry_t* entry = plutogfx_array_end(&canvas->picture_entries);
    entry->picture = plutogfx_picture_reference(picture);
    entry->object = object;
    canvas->picture_entries.size += 1;
    return object;
}

static void pdf_canvas_set_picture_paint(plutogfx_pdf_canvas_t* canvas, const plutogfx_canvas_state_t* state,
    const plutogfx_picture_shader_t* shader, float opacity, plutogfx_blend_mode_t blend_mode, bool stroke)
{
    plutogfx_rect_t extents;
    plutogfx_picture_get_extents(shader->picture, &extents);
    if(extents.w <= 0.f || extents.h <= 0.f) {
        pdf_canvas_set_solid_paint(canvas, PLUTOGFX_TRANSPARENT_COLOR, opacity, blend_mode, stroke);
        return;
    }

    plutogfx_matrix_t device_matrix, pattern_matrix;
    pdf_canvas_compute_pattern_matrices(canvas, state, &shader->matrix, &device_matrix, &pattern_matrix);

    pdf_pattern_step_t step = {extents.w, extents.h};
    if(shader->tile_mode == PLUTOGFX_TILE_MODE_NONE) {
        compute_pattern_step(&state->extents, &device_matrix, &extents, &step);
    }

    const int form = pdf_canvas_get_picture_form(canvas, shader->picture);

    pdf_stream_object_t pattern_stream;
    pdf_canvas_begin_stream(canvas, &pattern_stream, -1, false,
                            "/Type /Pattern\n"
                            "/PatternType 1\n"
                            "/PaintType 1\n"
                            "/TilingType 1\n"
                            "/BBox [%g %g %g %g]\n"
                            "/XStep %g\n"
                            "/YStep %g\n"
                            "/Matrix [%.8g %.8g %.8g %.8g %g %g]\n"
                            "/Resources << /XObject << /X%d %d 0 R >> >>\n",
                            extents.x, extents.y, extents.x + extents.w, extents.y + extents.h,
                            step.x, step.y,
                            pattern_matrix.a, pattern_matrix.b, pattern_matrix.c,
                            pattern_matrix.d, pattern_matrix.e, pattern_matrix.f,
                            form, form);
    plutogfx_output_stream_printf(canvas->output, "/X%d Do", form);
    pdf_canvas_end_stream(canvas, &pattern_stream);

    plutogfx_array_push(&canvas->target->resources.patterns, pattern_stream.object);
    plutogfx_output_stream_printf(canvas->target->stream,
                                  stroke ? "/Pattern CS /P%d SCN\n" : "/Pattern cs /P%d scn\n",
                                  pattern_stream.object);

    const int gstate = pdf_canvas_add_alpha_blend_gstate(canvas, opacity, blend_mode, stroke);
    if(gstate) {
        plutogfx_output_stream_printf(canvas->target->stream, "/G%d gs\n", gstate);
    }
}

static void pdf_canvas_set_paint(plutogfx_pdf_canvas_t* canvas, const plutogfx_canvas_state_t* state,
    const plutogfx_paint_t* paint, const plutogfx_stroke_data_t* stroke_data)
{
    const bool stroke = stroke_data != NULL;

    if(paint->shader == NULL) {
        pdf_canvas_set_solid_paint(canvas, paint->color, paint->opacity, paint->blend_mode, stroke);
    } else if(paint->shader->type == PLUTOGFX_SHADER_TYPE_COLOR) {
        const plutogfx_color_shader_t* shader = (const plutogfx_color_shader_t*)(paint->shader);
        pdf_canvas_set_solid_paint(canvas, shader->color, paint->opacity, paint->blend_mode, stroke);
    } else if(paint->shader->type == PLUTOGFX_SHADER_TYPE_LINEAR_GRADIENT
        || paint->shader->type == PLUTOGFX_SHADER_TYPE_RADIAL_GRADIENT) {
        const plutogfx_gradient_shader_t* shader = (const plutogfx_gradient_shader_t*)(paint->shader);
        pdf_canvas_set_gradient_paint(canvas, state, shader, paint->opacity, paint->blend_mode, stroke);
    } else if(paint->shader->type == PLUTOGFX_SHADER_TYPE_IMAGE) {
        const plutogfx_image_shader_t* shader = (const plutogfx_image_shader_t*)(paint->shader);
        pdf_canvas_set_image_paint(canvas, state, shader, paint->opacity, paint->blend_mode, stroke);
    } else if(paint->shader->type == PLUTOGFX_SHADER_TYPE_PICTURE) {
        const plutogfx_picture_shader_t* shader = (const plutogfx_picture_shader_t*)(paint->shader);
        pdf_canvas_set_picture_paint(canvas, state, shader, paint->opacity, paint->blend_mode, stroke);
    } else {
        assert(false);
    }

    if(stroke) {
        if(stroke_data->line_width != 1.f)
            plutogfx_output_stream_printf(canvas->target->stream, "%g w\n", stroke_data->line_width);
        if(stroke_data->line_cap != PLUTOGFX_LINE_CAP_BUTT)
            plutogfx_output_stream_printf(canvas->target->stream, "%d J\n", to_pdf_line_cap(stroke_data->line_cap));
        if(stroke_data->line_join != PLUTOGFX_LINE_JOIN_MITER)
            plutogfx_output_stream_printf(canvas->target->stream, "%d j\n", to_pdf_line_join(stroke_data->line_join));
        if(stroke_data->line_join == PLUTOGFX_LINE_JOIN_MITER && stroke_data->miter_limit != 10.f) {
            plutogfx_output_stream_printf(canvas->target->stream, "%g M\n", stroke_data->miter_limit);
        }

        float dash_length = 0;
        for(int i = 0; i < stroke_data->dash_count; i++)
            dash_length += stroke_data->dash_array[i];
        if(dash_length > 0) {
            plutogfx_output_stream_printf(canvas->target->stream, "[ ");
            for(int i = 0; i < stroke_data->dash_count; i++)
                plutogfx_output_stream_printf(canvas->target->stream, "%g ", stroke_data->dash_array[i]);
            plutogfx_output_stream_printf(canvas->target->stream, "] %g d\n", stroke_data->dash_offset);
        }
    }
}

static void pdf_canvas_draw_rect(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_rect_t* rect,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL)
        return;
    plutogfx_output_stream_t* stream = canvas->target->stream;
    plutogfx_output_stream_printf(stream, "q\n");
    pdf_canvas_set_paint(canvas, state, paint, stroke_data);
    write_pdf_matrix(stream, &state->matrix);
    plutogfx_output_stream_printf(stream, "%g %g %g %g re %s\nQ\n",
                                  rect->x, rect->y, rect->w, rect->h,
                                  stroke_data ? "S" : "f");
}

static void pdf_canvas_draw_path(void* closure, const plutogfx_canvas_state_t* state,
    const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL)
        return;
    plutogfx_output_stream_printf(canvas->target->stream, "q\n");
    pdf_canvas_set_paint(canvas, state, paint, stroke_data);
    write_pdf_transformed_path(canvas->target->stream, path, fill_rule, &state->matrix,
        stroke_data ? PDF_PATH_TYPE_STROKE : PDF_PATH_TYPE_FILL);
    plutogfx_output_stream_printf(canvas->target->stream, "Q\n");
}

static void pdf_canvas_add_font_resource(plutogfx_pdf_canvas_t* canvas, const pdf_font_t* font)
{
    plutogfx_int_array_t* fonts = &canvas->target->resources.fonts;
    for(int i = 0; i < fonts->size; i++) {
        if(fonts->data[i] == font->object) {
            return;
        }
    }

    plutogfx_array_push(fonts, font->object);
}

static pdf_font_t* pdf_canvas_get_font(plutogfx_pdf_canvas_t* canvas, const plutogfx_font_t* font)
{
    for(int i = 0; i < canvas->fonts.size; i++) {
        pdf_font_t* pdf_font = canvas->fonts.data[i];
        if(plutogfx_unscaled_font_matches(pdf_font->subset->unscaled, font)) {
            return pdf_font;
        }
    }

    pdf_font_t* pdf_font = pdf_font_create(font, pdf_canvas_request_object(canvas));
    plutogfx_array_push(&canvas->fonts, pdf_font);
    return pdf_font;
}

typedef struct {
    float x;
    float y;
    bool started;
} pdf_text_pen_t;

#define PDF_TEXT_MIN_ADJUSTMENT 0.5f
#define PDF_TEXT_MAX_ADJUSTMENT 100000.f

static void write_pdf_text_glyphs(plutogfx_output_stream_t* stream, const plutogfx_font_subset_t* subset,
    const plutogfx_glyph_t* glyphs, int num_glyphs, float size, float slant, pdf_text_pen_t* pen)
{
    const float font_scale = size / subset->unscaled->units_per_em;
    const float text_scale = size / 1000.f;

    bool in_array = false;
    for(int i = 0; i < num_glyphs; i++) {
        const plutogfx_glyph_t* glyph = &glyphs[i];
        float adjustment = (glyph->x - pen->x) / text_scale;
        if(!pen->started || glyph->y != pen->y || fabsf(adjustment) > PDF_TEXT_MAX_ADJUSTMENT) {
            if(in_array) {
                plutogfx_output_stream_printf(stream, ")] TJ\n");
                in_array = false;
            }

            plutogfx_output_stream_printf(stream, "1 0 %g -1 %g %g Tm\n", slant, glyph->x, glyph->y);
            pen->x = glyph->x;
            pen->y = glyph->y;
            pen->started = true;
            adjustment = 0.f;
        }

        const bool adjust = fabsf(adjustment) >= PDF_TEXT_MIN_ADJUSTMENT;
        if(!in_array) {
            plutogfx_output_stream_printf(stream, "[");
            if(adjust)
                plutogfx_output_stream_printf(stream, "%g", -adjustment);
            plutogfx_output_stream_printf(stream, "(");
            in_array = true;
        } else if(adjust) {
            plutogfx_output_stream_printf(stream, ")%g(", -adjustment);
        }

        if(adjust)
            pen->x += adjustment * text_scale;
        plutogfx_output_stream_write_pdf_u16_escaped(stream, plutogfx_font_subset_map_glyph(subset, glyph->index));
        pen->x += plutogfx_unscaled_font_get_glyph_advance(subset->unscaled, glyph->index) * font_scale;
    }

    if(in_array) {
        plutogfx_output_stream_printf(stream, ")] TJ\n");
    }
}

static bool pdf_cluster_matches_to_unicode(const plutogfx_font_subset_t* subset,
    const plutogfx_glyph_run_t* glyph_run, const plutogfx_cluster_t* cluster)
{
    if(cluster->num_glyphs != 1)
        return false;
    const uint32_t face_glyph = glyph_run->glyphs[cluster->glyph_index].index;
    const uint32_t subset_glyph = plutogfx_font_subset_map_glyph(subset, face_glyph);

    const uint16_t* text = NULL;
    const int length = plutogfx_font_subset_get_glyph_text(subset, subset_glyph, &text);
    return length && length == cluster->text_length && memcmp(text, cluster->text, length * sizeof(uint16_t)) == 0;
}

static void pdf_canvas_write_glyph_run(plutogfx_pdf_canvas_t* canvas, const plutogfx_font_subset_t* subset, const plutogfx_glyph_run_t* glyph_run)
{
    plutogfx_output_stream_t* stream = canvas->target->stream;
    const plutogfx_glyph_t* glyphs = glyph_run->glyphs;
    const float size = plutogfx_font_get_size(glyph_run->font);
    const float slant = plutogfx_font_get_slant(glyph_run->font);

    pdf_text_pen_t pen = {0.f, 0.f, false};
    int pending = 0;

    plutogfx_cluster_iterator_t iterator;
    plutogfx_cluster_iterator_init(&iterator, glyph_run);
    while(plutogfx_cluster_iterator_has_next(&iterator)) {
        plutogfx_cluster_t cluster;
        plutogfx_cluster_iterator_next(&iterator, &cluster);
        if(pdf_cluster_matches_to_unicode(subset, glyph_run, &cluster))
            continue;
        write_pdf_text_glyphs(stream, subset, glyphs + pending, cluster.glyph_index - pending, size, slant, &pen);

        plutogfx_output_stream_printf(stream, "/Span << /ActualText <FEFF");
        for(int i = 0; i < cluster.text_length; i++)
            plutogfx_output_stream_write_pdf_u16_hex(stream, cluster.text[i]);
        plutogfx_output_stream_printf(stream, "> >> BDC\n");
        write_pdf_text_glyphs(stream, subset, glyphs + cluster.glyph_index, cluster.num_glyphs, size, slant, &pen);
        plutogfx_output_stream_printf(stream, "EMC\n");
        pending = cluster.glyph_index + cluster.num_glyphs;
    }

    write_pdf_text_glyphs(stream, subset, glyphs + pending, glyph_run->num_glyphs - pending, size, slant, &pen);
}

static int pdf_canvas_write_color_glyph_form(plutogfx_pdf_canvas_t* canvas, const plutogfx_unscaled_font_t* unscaled, uint32_t glyph)
{
    plutogfx_picture_t* picture = plutogfx_record_color_glyph(unscaled, glyph);
    if(picture == NULL)
        return 0;
    const int form = pdf_canvas_write_picture_form(canvas, picture);
    plutogfx_picture_destroy(picture);
    return form;
}

static int pdf_canvas_get_color_glyph_form(plutogfx_pdf_canvas_t* canvas, pdf_font_t* font, uint32_t face_glyph)
{
    const uint32_t subset_glyph = plutogfx_font_subset_map_glyph(font->subset, face_glyph);
    if(subset_glyph >= font->color_forms.size)
        plutogfx_array_resize(&font->color_forms, subset_glyph + 1, -1);
    if(font->color_forms.data[subset_glyph] == -1) {
        const int form = pdf_canvas_write_color_glyph_form(canvas, font->subset->unscaled, face_glyph);
        font->color_forms.data[subset_glyph] = form;
    }

    return font->color_forms.data[subset_glyph];
}

static void pdf_canvas_draw_color_glyphs(plutogfx_pdf_canvas_t* canvas, pdf_font_t* font, const plutogfx_glyph_run_t* glyph_run)
{
    const float scale = plutogfx_font_get_size(glyph_run->font) / font->subset->unscaled->units_per_em;
    const float slant = plutogfx_font_get_slant(glyph_run->font);
    for(int i = 0; i < glyph_run->num_glyphs; i++) {
        const plutogfx_glyph_t* glyph = &glyph_run->glyphs[i];
        const int form = pdf_canvas_get_color_glyph_form(canvas, font, glyph->index);
        if(form == 0)
            continue;
        pdf_canvas_add_form_resource(canvas, form);
        plutogfx_output_stream_printf(canvas->target->stream, "q\n%g 0 %g %g %g %g cm\n/X%d Do\nQ\n",
                                      scale, slant * scale, -scale, glyph->x, glyph->y, form);
    }
}

static void pdf_canvas_draw_glyphs(void* closure, const plutogfx_canvas_state_t* state, const plutogfx_glyph_run_t* glyph_run,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL || glyph_run->num_glyphs == 0) {
        return;
    }

    pdf_font_t* font = pdf_canvas_get_font(canvas, glyph_run->font);
    plutogfx_font_subset_add_glyph_run(font->subset, glyph_run);
    pdf_canvas_add_font_resource(canvas, font);

    plutogfx_output_stream_t* stream = canvas->target->stream;
    plutogfx_output_stream_printf(stream, "q\n");
    pdf_canvas_set_paint(canvas, state, paint, stroke_data);

    write_pdf_matrix(stream, &state->matrix);
    plutogfx_output_stream_printf(stream, "BT\n/F%d %g Tf\n", font->object, plutogfx_font_get_size(glyph_run->font));
    if(stroke_data)
        plutogfx_output_stream_printf(stream, "1 Tr\n");
    pdf_canvas_write_glyph_run(canvas, font->subset, glyph_run);
    plutogfx_output_stream_printf(stream, "ET\n");
    if(stroke_data == NULL && plutogfx_font_face_has_color(font->subset->unscaled->face))
        pdf_canvas_draw_color_glyphs(canvas, font, glyph_run);
    plutogfx_output_stream_printf(stream, "Q\n");
}

static int pdf_canvas_add_image_resource(plutogfx_pdf_canvas_t* canvas, plutogfx_image_t* image)
{
    const int object = pdf_canvas_get_image_object(canvas, image);
    plutogfx_int_array_t* images = &canvas->target->resources.images;
    for(int i = 0; i < images->size; i++) {
        if(images->data[i] == object) {
            return object;
        }
    }

    plutogfx_array_push(images, object);
    return object;
}

static void pdf_canvas_draw_image(void* closure, const plutogfx_canvas_state_t* state,
    plutogfx_image_t* image, const plutogfx_rect_t* src_rect, const plutogfx_rect_t* dst_rect,
    float opacity, plutogfx_blend_mode_t blend_mode)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL) {
        return;
    }

    const int object = pdf_canvas_add_image_resource(canvas, image);

    plutogfx_output_stream_printf(canvas->target->stream, "q\n");
    const int gstate = pdf_canvas_add_alpha_blend_gstate(canvas, opacity, blend_mode, false);
    if(gstate) {
        plutogfx_output_stream_printf(canvas->target->stream, "/G%d gs\n", gstate);
    }

    write_pdf_matrix(canvas->target->stream, &state->matrix);
    plutogfx_output_stream_printf(canvas->target->stream,
                                  "%g %g %g %g re W n\n",
                                  dst_rect->x, dst_rect->y,
                                  dst_rect->w, dst_rect->h);

    const int width = plutogfx_image_get_width(image);
    const int height = plutogfx_image_get_height(image);

    plutogfx_matrix_t image_matrix;
    plutogfx_matrix_init_translate(&image_matrix, dst_rect->x, dst_rect->y);
    plutogfx_matrix_scale(&image_matrix, dst_rect->w / src_rect->w, dst_rect->h / src_rect->h);
    plutogfx_matrix_translate(&image_matrix, -src_rect->x, -src_rect->y);
    plutogfx_matrix_translate(&image_matrix, 0, height);
    plutogfx_matrix_scale(&image_matrix, width, -height);

    write_pdf_matrix(canvas->target->stream, &image_matrix);
    plutogfx_output_stream_printf(canvas->target->stream, "/I%d Do\nQ\n", object);
}

static void pdf_canvas_draw_picture(void* closure, const plutogfx_canvas_state_t* state, plutogfx_picture_t* picture,
    float opacity, plutogfx_blend_mode_t blend_mode)
{
    plutogfx_pdf_canvas_t* canvas = closure;
    if(canvas->target == NULL)
        return;
    plutogfx_rect_t extents;
    plutogfx_picture_get_extents(picture, &extents);
    if(extents.w <= 0.f || extents.h <= 0.f)
        return;
    const int form = pdf_canvas_get_picture_form(canvas, picture);
    pdf_canvas_add_form_resource(canvas, form);

    plutogfx_output_stream_printf(canvas->target->stream, "q\n");
    const int gstate = pdf_canvas_add_alpha_blend_gstate(canvas, opacity, blend_mode, false);
    if(gstate) {
        plutogfx_output_stream_printf(canvas->target->stream, "/G%d gs\n", gstate);
    }

    write_pdf_matrix(canvas->target->stream, &state->matrix);
    plutogfx_output_stream_printf(canvas->target->stream, "/X%d Do\nQ\n", form);
}

static const plutogfx_canvas_backend_t pdf_canvas_backend = {
    pdf_canvas_destroy,
    pdf_canvas_save,
    pdf_canvas_restore,
    pdf_canvas_push_layer,
    pdf_canvas_pop_layer,
    pdf_canvas_clip_rect,
    pdf_canvas_clip_path,
    pdf_canvas_draw_rect,
    pdf_canvas_draw_path,
    pdf_canvas_draw_glyphs,
    pdf_canvas_draw_image,
    pdf_canvas_draw_picture
};

static void pdf_canvas_write_header(plutogfx_pdf_canvas_t* canvas)
{
    plutogfx_output_stream_printf(canvas->output, "%%PDF-1.7\n");
    plutogfx_output_stream_printf(canvas->output, "%%%c%c%c%c\n", 240, 159, 140, 145);

    canvas->page_root = pdf_canvas_request_object(canvas);
}

static void pdf_canvas_write_page_root(plutogfx_pdf_canvas_t* canvas)
{
    pdf_canvas_begin_object(canvas, canvas->page_root);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /Pages\n"
                                  "/Kids [\n");
    for(int i = 0; i < canvas->page_objects.size; i++)
        plutogfx_output_stream_printf(canvas->output,"%d 0 R\n", canvas->page_objects.data[i]);
    plutogfx_output_stream_printf(canvas->output, "]\n");
    plutogfx_output_stream_printf(canvas->output,
                                  "/Count %d\n"
                                  ">>\n", canvas->page_objects.size);
    pdf_canvas_end_object(canvas);
}

static int pdf_named_dest_compare(const void* a, const void* b)
{
    const pdf_named_dest_t* a_entry = (const pdf_named_dest_t*)a;
    const pdf_named_dest_t* b_entry = (const pdf_named_dest_t*)b;
    return strcmp(a_entry->name, b_entry->name);
}

static int pdf_canvas_write_dests_root(plutogfx_pdf_canvas_t* canvas)
{
    pdf_named_dest_array_t* named_dests = &canvas->named_dests;
    if(named_dests->size == 0)
        return 0;
    qsort(named_dests->data, named_dests->size, sizeof(named_dests->data[0]), pdf_named_dest_compare);

    int dests = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Names [\n");

    const char* prev_name = NULL;
    for(int i = 0; i < named_dests->size; i++) {
        const pdf_named_dest_t* named_dest = &named_dests->data[i];
        if(prev_name && strcmp(prev_name, named_dest->name) == 0)
            continue;
        plutogfx_output_stream_write_pdf_string(canvas->output, named_dest->name);
        plutogfx_output_stream_printf(canvas->output, " [%d 0 R /XYZ %g %g 0]\n",
                                      named_dest->page_object, named_dest->location.x, named_dest->location.y);
        prev_name = named_dest->name;
    }

    plutogfx_output_stream_printf(canvas->output,
                                  "]\n"
                                  ">>\n");
    pdf_canvas_end_object(canvas);
    return dests;
}

static int pdf_bookmark_compare(const void* a, const void* b)
{
    const pdf_bookmark_t* a_entry = (const pdf_bookmark_t*)a;
    const pdf_bookmark_t* b_entry = (const pdf_bookmark_t*)b;
    if(a_entry->page_object != b_entry->page_object)
        return a_entry->page_object < b_entry->page_object ? -1 : 1;
    return (a_entry->order > b_entry->order) - (a_entry->order < b_entry->order);
}

typedef struct {
    int object;
    int level;
    bool open;
    int parent;
    int prev;
    int next;
    int first;
    int last;
    int count;
} pdf_outline_item_t;

static void link_pdf_outline_items(pdf_outline_item_t* items, int num_items)
{
    for(int i = 1; i < num_items; i++) {
        int parent = i - 1;
        while(items[parent].level >= items[i].level)
            parent = items[parent].parent;
        items[i].parent = parent;
        items[i].prev = items[parent].last;
        if(items[i].prev) {
            items[items[i].prev].next = i;
        } else {
            items[parent].first = i;
        }

        items[parent].last = i;
    }

    for(int i = num_items - 1; i > 0; i--) {
        pdf_outline_item_t* parent = &items[items[i].parent];
        parent->count += 1;
        if(items[i].open) {
            parent->count += items[i].count;
        }
    }
}

static void write_pdf_outline_link(plutogfx_output_stream_t* output, const char* key,
    const pdf_outline_item_t* items, int index)
{
    if(index) {
        plutogfx_output_stream_printf(output, "/%s %d 0 R\n", key, items[index].object);
    }
}

static int pdf_canvas_write_outline_root(plutogfx_pdf_canvas_t* canvas, const pdf_outline_item_t* items)
{
    const pdf_outline_item_t* root = &items[0];
    pdf_canvas_begin_object(canvas, root->object);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /Outlines\n"
                                  "/First %d 0 R\n"
                                  "/Last %d 0 R\n"
                                  "/Count %d\n"
                                  ">>\n",
                                  items[root->first].object, items[root->last].object, root->count);
    pdf_canvas_end_object(canvas);
    return root->object;
}

static void pdf_canvas_write_outline_item(plutogfx_pdf_canvas_t* canvas,
    const pdf_outline_item_t* items, int index, const pdf_bookmark_t* bookmark)
{
    const pdf_outline_item_t* item = &items[index];
    pdf_canvas_begin_object(canvas, item->object);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Title (%s)\n"
                                  "/Parent %d 0 R\n"
                                  "/Dest [%d 0 R /XYZ %g %g 0]\n",
                                  bookmark->title, items[item->parent].object,
                                  bookmark->page_object, bookmark->location.x, bookmark->location.y);
    write_pdf_outline_link(canvas->output, "Prev", items, item->prev);
    write_pdf_outline_link(canvas->output, "Next", items, item->next);
    write_pdf_outline_link(canvas->output, "First", items, item->first);
    write_pdf_outline_link(canvas->output, "Last", items, item->last);
    if(item->count)
        plutogfx_output_stream_printf(canvas->output, "/Count %d\n", item->open ? item->count : -item->count);
    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);
}

static int pdf_canvas_write_outlines(plutogfx_pdf_canvas_t* canvas)
{
    pdf_bookmark_array_t* bookmarks = &canvas->bookmarks;
    if(bookmarks->size == 0)
        return 0;
    qsort(bookmarks->data, bookmarks->size, sizeof(bookmarks->data[0]), pdf_bookmark_compare);

    const int num_items = bookmarks->size + 1;
    pdf_outline_item_t* items = calloc(num_items, sizeof(pdf_outline_item_t));
    items[0].object = pdf_canvas_request_object(canvas);
    for(int i = 1; i < num_items; i++) {
        items[i].object = pdf_canvas_request_object(canvas);
        items[i].level = bookmarks->data[i - 1].level;
        items[i].open = bookmarks->data[i - 1].open;
    }

    link_pdf_outline_items(items, num_items);

    const int root_object = pdf_canvas_write_outline_root(canvas, items);
    for(int i = 1; i < num_items; i++)
        pdf_canvas_write_outline_item(canvas, items, i, &bookmarks->data[i - 1]);
    free(items);
    return root_object;
}

static int pdf_canvas_write_catalog(plutogfx_pdf_canvas_t* canvas)
{
    int dests = pdf_canvas_write_dests_root(canvas);
    int outlines = pdf_canvas_write_outlines(canvas);

    int catalog = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /Catalog\n"
                                  "/Pages %d 0 R\n",
                                  canvas->page_root);
    if(dests)
        plutogfx_output_stream_printf(canvas->output, "/Names << /Dests %d 0 R >>\n", dests);
    if(outlines)
        plutogfx_output_stream_printf(canvas->output, "/Outlines %d 0 R\n", outlines);
    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);
    return catalog;
}

static void write_pdf_info_entry(plutogfx_output_stream_t* output, const char* key, const char* value)
{
    if(value) {
        plutogfx_output_stream_printf(output, "/%s (%s)\n", key, value);
    }
}

static void write_pdf_date(plutogfx_output_stream_t* output, const char* key,
    int year, int month, int day, int hour, int minute, int second,
    char offset_sign, int offset_hour, int offset_minute)
{
    plutogfx_output_stream_printf(output, "/%s (D:%04d%02d%02d%02d%02d%02d", key, year, month, day, hour, minute, second);
    if(offset_sign)
        plutogfx_output_stream_printf(output, "%c%02d'%02d", offset_sign, offset_hour, offset_minute);
    plutogfx_output_stream_printf(output, ")\n");
}

static void write_pdf_current_date(plutogfx_output_stream_t* output, const char* key)
{
    const time_t now = time(NULL);
    struct tm local, utc;
#ifdef _WIN32
    localtime_s(&local, &now);
    gmtime_s(&utc, &now);
#else
    localtime_r(&now, &local);
    gmtime_r(&now, &utc);
#endif
    utc.tm_isdst = local.tm_isdst;

    const int offset = difftime(now, mktime(&utc)) / 60;
    write_pdf_date(output, key, local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
        local.tm_hour, local.tm_min, local.tm_sec,
        offset < 0 ? '-' : '+', abs(offset) / 60, abs(offset) % 60);
}

static void write_pdf_date_entry(plutogfx_output_stream_t* output, const char* key, const char* value)
{
    if(value == NULL) {
        write_pdf_current_date(output, key);
        return;
    }

    int index = 0;

    int year, month, day;
    int hour = 0, minute = 0, second = 0;
    const int count = sscanf(value, "%4d-%2d-%2d%nT%2d:%2d%n:%2d%n",
        &year, &month, &day, &index, &hour, &minute, &index, &second, &index);
    if(index == 0) {
        return;
    }

    char offset_sign = 0;
    int offset_hour = 0, offset_minute = 0;
    if(count > 4) {
        if(count == 6 && value[index] == '.') {
            do {
                index++;
            } while(value[index] >= '0' && value[index] <= '9');
        }

        if(value[index] == 'Z') {
            offset_sign = '+';
            index++;
        } else if(value[index] == '+' || value[index] == '-') {
            int length = 0;
            offset_sign = value[index++];
            if(sscanf(value + index, "%2d:%2d%n", &offset_hour, &offset_minute, &length) != 2)
                return;
            index += length;
        }
    }

    if(value[index] != '\0')
        return;
    if(year < 0 || month < 1 || month > 12 || day < 1 || day > 31
        || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59
        || offset_hour < 0 || offset_hour > 23 || offset_minute < 0 || offset_minute > 59) {
        return;
    }

    write_pdf_date(output, key, year, month, day, hour, minute, second, offset_sign, offset_hour, offset_minute);
}

static int pdf_canvas_write_info(plutogfx_pdf_canvas_t* canvas)
{
    int info = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output, "<<\n");
    write_pdf_info_entry(canvas->output, "Title", canvas->title);
    write_pdf_info_entry(canvas->output, "Author", canvas->author);
    write_pdf_info_entry(canvas->output, "Subject", canvas->subject);
    write_pdf_info_entry(canvas->output, "Keywords", canvas->keywords);
    write_pdf_info_entry(canvas->output, "Creator", canvas->creator);
    write_pdf_info_entry(canvas->output, "Producer", canvas->producer);
    write_pdf_date_entry(canvas->output, "CreationDate", canvas->creation_date);
    if(canvas->modification_date)
        write_pdf_date_entry(canvas->output, "ModDate", canvas->modification_date);
    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);
    return info;
}

static void pdf_canvas_write_trailer(plutogfx_pdf_canvas_t* canvas)
{
    pdf_canvas_write_page_root(canvas);

    int catalog = pdf_canvas_write_catalog(canvas);
    int info = pdf_canvas_write_info(canvas);

    const plutogfx_uint32_array_t* xref_positions = &canvas->xref_positions;
    const uint32_t startxref = canvas->output->position;
    plutogfx_output_stream_printf(canvas->output,
                                  "xref\n"
                                  "0 %d\n"
                                  "0000000000 65535 f \n",
                                  xref_positions->size);
    for(int i = 1; i < xref_positions->size; i++)
        plutogfx_output_stream_printf(canvas->output, "%010u 00000 n \n", xref_positions->data[i]);
    plutogfx_output_stream_printf(canvas->output,
                                  "trailer\n"
                                  "<<\n"
                                  "/Size %d\n"
                                  "/Root %d 0 R\n"
                                  "/Info %d 0 R\n"
                                  ">>\n"
                                  "startxref\n"
                                  "%u\n"
                                  "%%%%EOF\n",
                                  xref_positions->size, catalog, info, startxref);
}

#define PDF_CMAP_MAX_ENTRIES 100

static int pdf_canvas_write_to_unicode(plutogfx_pdf_canvas_t* canvas, const plutogfx_font_subset_t* subset)
{
    const int num_glyphs = subset->text_ranges.size;

    int num_entries = 0;
    for(int glyph = 0; glyph < num_glyphs; glyph++) {
        if(plutogfx_font_subset_has_glyph_text(subset, glyph)) {
            num_entries++;
        }
    }

    if(num_entries == 0)
        return 0;
    plutogfx_output_stream_t* cmap = plutogfx_memory_stream_create();
    plutogfx_output_stream_printf(cmap,
                                  "/CIDInit /ProcSet findresource begin\n"
                                  "12 dict begin\n"
                                  "begincmap\n"
                                  "/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def\n"
                                  "/CMapName /Adobe-Identity-UCS def\n"
                                  "/CMapType 2 def\n"
                                  "1 begincodespacerange\n"
                                  "<0000> <FFFF>\n"
                                  "endcodespacerange\n");

    int written = 0;
    for(int glyph = 0; glyph < num_glyphs; glyph++) {
        const uint16_t* text;
        int length = plutogfx_font_subset_get_glyph_text(subset, glyph, &text);
        if(length == 0)
            continue;
        if(written % PDF_CMAP_MAX_ENTRIES == 0) {
            const int remaining = num_entries - written;
            plutogfx_output_stream_printf(cmap, "%d beginbfchar\n",
                                          remaining < PDF_CMAP_MAX_ENTRIES ? remaining : PDF_CMAP_MAX_ENTRIES);
        }

        plutogfx_output_stream_printf(cmap, "<");
        plutogfx_output_stream_write_pdf_u16_hex(cmap, glyph);
        plutogfx_output_stream_printf(cmap, "> <");
        for(int i = 0; i < length; i++)
            plutogfx_output_stream_write_pdf_u16_hex(cmap, text[i]);
        plutogfx_output_stream_printf(cmap, ">\n");
        written++;
        if(written % PDF_CMAP_MAX_ENTRIES == 0 || written == num_entries) {
            plutogfx_output_stream_printf(cmap, "endbfchar\n");
        }
    }

    plutogfx_output_stream_printf(cmap,
                                  "endcmap\n"
                                  "CMapName currentdict /CMap defineresource pop\n"
                                  "end\n"
                                  "end\n");

    uint8_t* cmap_data;
    const int cmap_length = plutogfx_memory_stream_get_content(cmap, &cmap_data);

    pdf_stream_object_t cmap_stream;
    pdf_canvas_begin_stream(canvas, &cmap_stream, -1, true, NULL);
    pdf_canvas_write_stream_data(canvas, &cmap_stream, cmap_data, cmap_length);
    pdf_canvas_end_stream(canvas, &cmap_stream);
    plutogfx_output_stream_destroy(cmap);
    return cmap_stream.object;
}

#define PDF_SUBSET_TAG_LENGTH 6

static void pdf_make_subset_tag(const plutogfx_byte_array_t* truetype, char tag[PDF_SUBSET_TAG_LENGTH + 1])
{
    uint64_t hash = 0xcbf29ce484222325;
    for(int i = 0; i < truetype->size; i++) {
        hash ^= truetype->data[i];
        hash *= 0x100000001b3;
    }

    for(int i = 0; i < PDF_SUBSET_TAG_LENGTH; i++, hash /= 26)
        tag[i] = 'A' + hash % 26;
    tag[PDF_SUBSET_TAG_LENGTH] = '\0';
}

static void pdf_canvas_write_font(plutogfx_pdf_canvas_t* canvas, const pdf_font_t* font)
{
    plutogfx_font_subset_t* subset = font->subset;

    plutogfx_byte_array_t truetype;
    plutogfx_int_array_t advances;
    plutogfx_array_init(&truetype);
    plutogfx_array_init(&advances);

    plutogfx_font_descriptor_t descriptor;
    plutogfx_font_subset_to_truetype(subset, &truetype, &advances, &descriptor);

    pdf_stream_object_t font_file_stream;
    pdf_canvas_begin_stream(canvas, &font_file_stream, -1, true, "/Length1 %d\n", truetype.size);
    pdf_canvas_write_stream_data(canvas, &font_file_stream, truetype.data, truetype.size);
    pdf_canvas_end_stream(canvas, &font_file_stream);

    char tag[PDF_SUBSET_TAG_LENGTH + 1];
    pdf_make_subset_tag(&truetype, tag);
    plutogfx_array_destroy(&truetype);

    const float scale = 1000.f / subset->unscaled->units_per_em;

    const int descriptor_object = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /FontDescriptor\n"
                                  "/FontName /%s+%s\n"
                                  "/FontFile2 %d 0 R\n"
                                  "/Flags 4\n"
                                  "/FontBBox [%g %g %g %g]\n"
                                  "/ItalicAngle %g\n"
                                  "/Ascent %g\n"
                                  "/Descent %g\n"
                                  "/CapHeight %g\n"
                                  "/StemV 80\n"
                                  ">>\n",
                                  tag, descriptor.name, font_file_stream.object,
                                  descriptor.bbox[0] * scale, descriptor.bbox[1] * scale,
                                  descriptor.bbox[2] * scale, descriptor.bbox[3] * scale,
                                  descriptor.italic_angle, descriptor.ascent * scale,
                                  descriptor.descent * scale, descriptor.cap_height * scale);
    pdf_canvas_end_object(canvas);

    const int cid_font = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /Font\n"
                                  "/Subtype /CIDFontType2\n"
                                  "/BaseFont /%s+%s\n"
                                  "/CIDSystemInfo << /Registry (Adobe) /Ordering (Identity) /Supplement 0 >>\n"
                                  "/FontDescriptor %d 0 R\n"
                                  "/CIDToGIDMap /Identity\n"
                                  "/W [0 [",
                                  tag, descriptor.name, descriptor_object);
    for(int glyph = 0; glyph < advances.size; glyph++)
        plutogfx_output_stream_printf(canvas->output, " %g", advances.data[glyph] * scale);
    plutogfx_output_stream_printf(canvas->output, " ]]\n>>\n");
    pdf_canvas_end_object(canvas);
    plutogfx_array_destroy(&advances);

    plutogfx_font_subset_add_glyph_text_from_cmap(subset);
    const int to_unicode = pdf_canvas_write_to_unicode(canvas, subset);

    pdf_canvas_begin_object(canvas, font->object);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /Font\n"
                                  "/Subtype /Type0\n"
                                  "/BaseFont /%s+%s\n"
                                  "/Encoding /Identity-H\n"
                                  "/DescendantFonts [%d 0 R]\n",
                                  tag, descriptor.name, cid_font);
    if(to_unicode)
        plutogfx_output_stream_printf(canvas->output, "/ToUnicode %d 0 R\n", to_unicode);
    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);
}

static void pdf_canvas_write_fonts(plutogfx_pdf_canvas_t* canvas)
{
    for(int i = 0; i < canvas->fonts.size; i++) {
        pdf_canvas_write_font(canvas, canvas->fonts.data[i]);
    }
}

static plutogfx_canvas_t* pdf_canvas_create(plutogfx_output_stream_t* output, plutogfx_pdf_profile_t profile)
{
    plutogfx_pdf_canvas_t* canvas = malloc(sizeof(plutogfx_pdf_canvas_t));
    plutogfx_canvas_init(&canvas->base, PLUTOGFX_CANVAS_TYPE_PDF, &PLUTOGFX_EMPTY_RECT, &pdf_canvas_backend);
    plutogfx_array_init(&canvas->named_dests);
    plutogfx_array_init(&canvas->bookmarks);
    plutogfx_array_init(&canvas->alpha_blend_entries);
    plutogfx_array_init(&canvas->image_entries);
    plutogfx_array_init(&canvas->picture_entries);
    plutogfx_array_init(&canvas->xref_positions);

    plutogfx_array_init(&canvas->fonts);

    plutogfx_array_init(&canvas->page_objects);
    plutogfx_array_init(&canvas->page_annotations);

    plutogfx_matrix_init_identity(&canvas->page_matrix);

    canvas->profile = profile;
    canvas->output = output;
    canvas->page = NULL;
    canvas->target = NULL;

    canvas->page_width = 0;
    canvas->page_height = 0;

    canvas->current_object = 0;
    canvas->page_root = 0;

    canvas->image_quality = 100;
    canvas->compression_level = -1;

    canvas->title = NULL;
    canvas->author = NULL;
    canvas->subject = NULL;
    canvas->keywords = NULL;
    canvas->creator = NULL;
    canvas->producer = NULL;
    canvas->creation_date = NULL;
    canvas->modification_date = NULL;

    pdf_canvas_write_header(canvas);
    return &canvas->base;
}

plutogfx_canvas_t* plutogfx_pdf_canvas_create(const char* filename, plutogfx_pdf_profile_t profile)
{
    plutogfx_output_stream_t* output = plutogfx_output_stream_create_for_file(filename);
    if(output == NULL)
        return NULL;
    return pdf_canvas_create(output, profile);
}

plutogfx_canvas_t* plutogfx_pdf_canvas_create_for_stream(plutogfx_stream_write_func_t write_func,
    plutogfx_stream_close_func_t close_func, void* closure, plutogfx_pdf_profile_t profile)
{
    plutogfx_output_stream_t* output = plutogfx_output_stream_create(write_func, close_func, closure);
    if(output == NULL)
        return NULL;
    return pdf_canvas_create(output, profile);
}

static void pdf_canvas_write_page(plutogfx_pdf_canvas_t* canvas)
{
    const int page_object = plutogfx_array_back(&canvas->page_objects);

    const int contents = pdf_canvas_request_object(canvas);
    const int resources = pdf_canvas_write_resources(canvas, &canvas->page->resources);

    pdf_canvas_begin_object(canvas, page_object);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /Page\n"
                                  "/Parent %d 0 R\n"
                                  "/Contents %d 0 R\n"
                                  "/Resources %d 0 R\n"
                                  "/MediaBox [0 0 %g %g]\n"
                                  "/TrimBox [0 0 %g %g]\n",
                                  canvas->page_root, contents, resources,
                                  canvas->page_width, canvas->page_height,
                                  canvas->page_width, canvas->page_height);
    if(canvas->page_annotations.size > 0) {
        plutogfx_output_stream_printf(canvas->output, "/Annots [");
        for(int i = 0; i < canvas->page_annotations.size; i++)
            plutogfx_output_stream_printf(canvas->output, " %d 0 R", canvas->page_annotations.data[i]);
        plutogfx_output_stream_printf(canvas->output, " ]\n");
    }

    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);

    pdf_stream_object_t contents_stream;
    pdf_canvas_begin_stream(canvas, &contents_stream, contents, true, NULL);
    pdf_canvas_write_target_stream(canvas, canvas->page, &contents_stream);
    pdf_canvas_end_stream(canvas, &contents_stream);
}

void plutogfx_pdf_canvas_begin_page(plutogfx_canvas_t* canvas, float width, float height, int resolution)
{
    plutogfx_pdf_canvas_end_page(canvas);

    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    if(pdf_canvas->output->closed || width <= 0.f || height <= 0.f || resolution <= 0) {
        return;
    }

    const float scale = 72.f / resolution;

    plutogfx_matrix_init(&pdf_canvas->page_matrix, scale, 0, 0, -scale, 0, height);
    pdf_canvas->page_width = width;
    pdf_canvas->page_height = height;

    plutogfx_rect_t extents;
    plutogfx_rect_init_size(&extents, ceilf(width / scale), ceilf(height / scale));

    assert(canvas->states.size == 0);
    plutogfx_canvas_set_state(canvas, &PLUTOGFX_IDENTITY_MATRIX, &extents);

    assert(pdf_canvas->target == NULL);
    pdf_canvas->page = pdf_target_create(NULL, &extents);
    pdf_canvas->target = pdf_canvas->page;
    write_pdf_matrix(pdf_canvas->page->stream, &pdf_canvas->page_matrix);

    plutogfx_array_push(&pdf_canvas->page_objects, pdf_canvas_request_object(pdf_canvas));
}

void plutogfx_pdf_canvas_end_page(plutogfx_canvas_t* canvas)
{
    plutogfx_canvas_restore_to_count(canvas, 0);

    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    if(pdf_canvas->target == NULL) {
        return;
    }

    pdf_canvas_write_page(pdf_canvas);

    assert(pdf_canvas->target == pdf_canvas->page);
    pdf_target_destroy(pdf_canvas->page);
    pdf_canvas->page = NULL;
    pdf_canvas->target = NULL;

    plutogfx_array_clear(&pdf_canvas->page_annotations);
}

bool plutogfx_pdf_canvas_finish(plutogfx_canvas_t* canvas)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    if(!pdf_canvas->output->closed) {
        plutogfx_pdf_canvas_end_page(canvas);
        pdf_canvas_write_fonts(pdf_canvas);
        pdf_canvas_write_trailer(pdf_canvas);
    }

    return plutogfx_output_stream_close(pdf_canvas->output);
}

void plutogfx_pdf_canvas_add_link(plutogfx_canvas_t* canvas, const char* url, const plutogfx_rect_t* extents)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    if(pdf_canvas->target == NULL)
        return;
    plutogfx_matrix_t matrix;
    plutogfx_matrix_multiply(&matrix, &canvas->state.matrix, &pdf_canvas->page_matrix);

    plutogfx_rect_t rect;
    plutogfx_matrix_map_rect(&matrix, extents, &rect);

    int annotation = pdf_canvas_begin_object(pdf_canvas, -1);
    plutogfx_output_stream_printf(pdf_canvas->output, "<<\n/Type /Annot\n/Subtype /Link\n");
    plutogfx_output_stream_printf(pdf_canvas->output, "/Rect [%g %g %g %g]\n",
                                  rect.x, rect.y, rect.x + rect.w, rect.y + rect.h);
    plutogfx_output_stream_printf(pdf_canvas->output, "/Border [0 0 0]\n");
    if(url[0] == '#') {
        plutogfx_output_stream_printf(pdf_canvas->output, "/Dest ");
        plutogfx_output_stream_write_pdf_string(pdf_canvas->output, url + 1);
        plutogfx_output_stream_printf(pdf_canvas->output, "\n");
    } else {
        plutogfx_output_stream_printf(pdf_canvas->output, "/A <<\n/Type /Action\n/S /URI\n/URI ");
        plutogfx_output_stream_write_pdf_uri(pdf_canvas->output, url);
        plutogfx_output_stream_printf(pdf_canvas->output, "\n>>\n");
    }

    plutogfx_output_stream_printf(pdf_canvas->output, ">>\n");
    pdf_canvas_end_object(pdf_canvas);

    plutogfx_array_push(&pdf_canvas->page_annotations, annotation);
}

void plutogfx_pdf_canvas_add_dest(plutogfx_canvas_t* canvas, const char* name, const plutogfx_point_t* location)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    if(pdf_canvas->target == NULL)
        return;
    plutogfx_array_ensure(&pdf_canvas->named_dests, 1);
    pdf_named_dest_t* named_dest = plutogfx_array_end(&pdf_canvas->named_dests);
    named_dest->name = strdup(name);
    named_dest->page_object = plutogfx_array_back(&pdf_canvas->page_objects);

    plutogfx_matrix_t matrix;
    plutogfx_matrix_multiply(&matrix, &canvas->state.matrix, &pdf_canvas->page_matrix);
    plutogfx_matrix_map_point(&matrix, location, &named_dest->location);
    pdf_canvas->named_dests.size += 1;
}

void plutogfx_pdf_canvas_add_bookmark(plutogfx_canvas_t* canvas, const char* title,
    int level, bool open, int order, const plutogfx_point_t* location)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    if(pdf_canvas->target == NULL)
        return;
    pdf_bookmark_t bookmark;
    bookmark.title = strdup(title);
    bookmark.level = PLUTOGFX_MAX(level, 1);
    bookmark.open = open;
    bookmark.order = order;
    bookmark.page_object = plutogfx_array_back(&pdf_canvas->page_objects);

    plutogfx_matrix_t matrix;
    plutogfx_matrix_multiply(&matrix, &canvas->state.matrix, &pdf_canvas->page_matrix);
    plutogfx_matrix_map_point(&matrix, location, &bookmark.location);
    plutogfx_array_push(&pdf_canvas->bookmarks, bookmark);
}

#define PDF_CANVAS_DEFINE_METADATA_SETTER(name) \
void plutogfx_pdf_canvas_set_##name(plutogfx_canvas_t* canvas, const char* value) { \
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas); \
    free(pdf_canvas->name); \
    if(value) { \
        pdf_canvas->name = strdup(value); \
    } else { \
        pdf_canvas->name = NULL; \
    } \
}

PDF_CANVAS_DEFINE_METADATA_SETTER(title)
PDF_CANVAS_DEFINE_METADATA_SETTER(author)
PDF_CANVAS_DEFINE_METADATA_SETTER(subject)
PDF_CANVAS_DEFINE_METADATA_SETTER(keywords)
PDF_CANVAS_DEFINE_METADATA_SETTER(creator)
PDF_CANVAS_DEFINE_METADATA_SETTER(producer)
PDF_CANVAS_DEFINE_METADATA_SETTER(creation_date)
PDF_CANVAS_DEFINE_METADATA_SETTER(modification_date)

void plutogfx_pdf_canvas_set_image_quality(plutogfx_canvas_t* canvas, int quality)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    pdf_canvas->image_quality = PLUTOGFX_CLAMP(quality, 0, 100);
}

void plutogfx_pdf_canvas_set_compression_level(plutogfx_canvas_t* canvas, int level)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    pdf_canvas->compression_level = PLUTOGFX_CLAMP(level, -1, 9);
}
