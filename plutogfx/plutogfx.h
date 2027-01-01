#ifndef PLUTOGFX_H
#define PLUTOGFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PLUTOGFX_PI      3.14159265358979323846f
#define PLUTOGFX_TWO_PI  6.28318530717958647693f
#define PLUTOGFX_HALF_PI 1.57079632679489661923f
#define PLUTOGFX_SQRT2   1.41421356237309504880f
#define PLUTOGFX_KAPPA   0.55228474983079339840f

#define PLUTOGFX_DEG2RAD(x) ((x) * (PLUTOGFX_PI / 180.0f))
#define PLUTOGFX_RAD2DEG(x) ((x) * (180.0f / PLUTOGFX_PI))

#define PLUTOGFX_MIN(a, b) ((a) < (b) ? (a) : (b))
#define PLUTOGFX_MAX(a, b) ((a) > (b) ? (a) : (b))
#define PLUTOGFX_CLAMP(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))

static inline float plutogfx_minf(float a, float b) { return PLUTOGFX_MIN(a, b); }
static inline float plutogfx_maxf(float a, float b) { return PLUTOGFX_MAX(a, b); }
static inline float plutogfx_clampf(float v, float lo, float hi) { return PLUTOGFX_CLAMP(v, lo, hi); }

#if defined(__GNUC__)
#define PLUTOGFX_PRINTF_FORMAT(fmt, args) __attribute__((format(printf, fmt, args)))
#else
#define PLUTOGFX_PRINTF_FORMAT(fmt, args)
#endif

void plutogfx_set_error_message(const char* format, ...) PLUTOGFX_PRINTF_FORMAT(1, 2);
const char* plutogfx_get_error_message(void);
void plutogfx_clear_error_message(void);

typedef void (*plutogfx_destroy_func_t)(void* closure);

typedef bool (*plutogfx_stream_write_func_t)(void* closure, const void* data, uint32_t length);
typedef bool (*plutogfx_stream_close_func_t)(void* closure);

typedef enum {
    PLUTOGFX_FILE_MODE_READ,
    PLUTOGFX_FILE_MODE_WRITE
} plutogfx_file_mode_t;

void* plutogfx_stream_fopen(const char* filename, plutogfx_file_mode_t mode);
bool plutogfx_stream_fwrite(void* stream, const void* data, uint32_t length);
bool plutogfx_stream_fclose(void* stream);

bool plutogfx_read_file(const char* filename, void** data, uint32_t* length);

typedef enum plutogfx_text_encoding {
    PLUTOGFX_TEXT_ENCODING_LATIN1,
    PLUTOGFX_TEXT_ENCODING_UTF8,
    PLUTOGFX_TEXT_ENCODING_UTF16,
    PLUTOGFX_TEXT_ENCODING_UTF32
} plutogfx_text_encoding_t;

typedef struct plutogfx_text_iterator {
    const void* text;
    int length;
    plutogfx_text_encoding_t encoding;
    int index;
} plutogfx_text_iterator_t;

typedef unsigned int plutogfx_codepoint_t;

int plutogfx_codepoint_to_utf16(plutogfx_codepoint_t codepoint, uint16_t utf16[2]);
int plutogfx_codepoint_to_utf8(plutogfx_codepoint_t codepoint, uint8_t utf8[4]);

void plutogfx_text_iterator_init(plutogfx_text_iterator_t* it,
    const void* text, int length, plutogfx_text_encoding_t encoding);

bool plutogfx_text_iterator_has_next(const plutogfx_text_iterator_t* it);
plutogfx_codepoint_t plutogfx_text_iterator_next(plutogfx_text_iterator_t* it);

typedef uint32_t plutogfx_color_t;

#define PLUTOGFX_MAKE_RGBA(r, g, b, a) \
    ((plutogfx_color_t)(((uint32_t)(a) << 24) | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b)))
#define PLUTOGFX_MAKE_RGB(r, g, b) PLUTOGFX_MAKE_RGBA(r, g, b, 255)

#define PLUTOGFX_COLOR_ALPHA(color) (((color) >> 24) & 0xFF)
#define PLUTOGFX_COLOR_RED(color)   (((color) >> 16) & 0xFF)
#define PLUTOGFX_COLOR_GREEN(color) (((color) >>  8) & 0xFF)
#define PLUTOGFX_COLOR_BLUE(color)  (((color) >>  0) & 0xFF)

#define PLUTOGFX_COLOR_ALPHAF(color) (PLUTOGFX_COLOR_ALPHA(color) / 255.f)
#define PLUTOGFX_COLOR_REDF(color)   (PLUTOGFX_COLOR_RED(color) / 255.f)
#define PLUTOGFX_COLOR_GREENF(color) (PLUTOGFX_COLOR_GREEN(color) / 255.f)
#define PLUTOGFX_COLOR_BLUEF(color)  (PLUTOGFX_COLOR_BLUE(color) / 255.f)

#define PLUTOGFX_COLOR_IS_OPAQUE(color)      (PLUTOGFX_COLOR_ALPHA(color) == 255)
#define PLUTOGFX_COLOR_IS_TRANSPARENT(color) (PLUTOGFX_COLOR_ALPHA(color) == 0)

#define PLUTOGFX_TRANSPARENT_COLOR 0x00000000u
#define PLUTOGFX_BLACK_COLOR       0xFF000000u
#define PLUTOGFX_BLUE_COLOR        0xFF0000FFu
#define PLUTOGFX_GREEN_COLOR       0xFF00FF00u
#define PLUTOGFX_CYAN_COLOR        0xFF00FFFFu
#define PLUTOGFX_RED_COLOR         0xFFFF0000u
#define PLUTOGFX_MAGENTA_COLOR     0xFFFF00FFu
#define PLUTOGFX_YELLOW_COLOR      0xFFFFFF00u
#define PLUTOGFX_WHITE_COLOR       0xFFFFFFFFu

plutogfx_color_t plutogfx_color_from_rgbaf(float r, float g, float b, float a);
plutogfx_color_t plutogfx_color_from_hsla(float h, float s, float l, float a);

plutogfx_color_t plutogfx_color_with_alpha(plutogfx_color_t color, int alpha);
plutogfx_color_t plutogfx_color_multiply_alpha(plutogfx_color_t color, float factor);

bool plutogfx_color_from_name(plutogfx_color_t* color, const char* name, int length);
int plutogfx_color_parse(plutogfx_color_t* color, const char* data, int length);

typedef struct {
    float x;
    float y;
} plutogfx_point_t;

#define PLUTOGFX_MAKE_POINT(x, y) ((plutogfx_point_t){x, y})
#define PLUTOGFX_EMPTY_POINT PLUTOGFX_MAKE_POINT(0, 0)

typedef struct {
    float x;
    float y;
    float w;
    float h;
} plutogfx_rect_t;

#define PLUTOGFX_MAKE_RECT(x, y, w, h) ((plutogfx_rect_t){x, y, w, h})

#define PLUTOGFX_EMPTY_RECT PLUTOGFX_MAKE_RECT(0, 0, 0, 0)
#define PLUTOGFX_INVALID_RECT PLUTOGFX_MAKE_RECT(0, 0, -1, -1)

#define PLUTOGFX_IS_EMPTY_RECT(rect) ((rect)->w <= 0.f || (rect)->h <= 0.f)
#define PLUTOGFX_IS_VALID_RECT(rect) ((rect)->w >= 0.f && (rect)->h >= 0.f)

void plutogfx_rect_init(plutogfx_rect_t* rect, float x, float y, float w, float h);
void plutogfx_rect_init_empty(plutogfx_rect_t* rect);
void plutogfx_rect_init_size(plutogfx_rect_t* rect, float w, float h);
void plutogfx_rect_init_extents(plutogfx_rect_t* rect, float l, float t, float r, float b);

void plutogfx_rect_intersect(plutogfx_rect_t* rect,
    const plutogfx_rect_t* left, const plutogfx_rect_t* right);
void plutogfx_rect_unite(plutogfx_rect_t* rect,
    const plutogfx_rect_t* left, const plutogfx_rect_t* right);

typedef struct {
    float a;
    float b;
    float c;
    float d;
    float e;
    float f;
} plutogfx_matrix_t;

#define PLUTOGFX_MAKE_MATRIX(a, b, c, d, e, f) ((plutogfx_matrix_t){a, b, c, d, e, f})
#define PLUTOGFX_MAKE_SCALE(x, y) PLUTOGFX_MAKE_MATRIX(x, 0, 0, y, 0, 0)
#define PLUTOGFX_MAKE_TRANSLATE(x, y) PLUTOGFX_MAKE_MATRIX(1, 0, 0, 1, x, y)
#define PLUTOGFX_IDENTITY_MATRIX PLUTOGFX_MAKE_MATRIX(1, 0, 0, 1, 0, 0)

void plutogfx_matrix_init(plutogfx_matrix_t* matrix, float a, float b, float c, float d, float e, float f);
void plutogfx_matrix_init_identity(plutogfx_matrix_t* matrix);
void plutogfx_matrix_init_translate(plutogfx_matrix_t* matrix, float tx, float ty);
void plutogfx_matrix_init_scale(plutogfx_matrix_t* matrix, float sx, float sy);
void plutogfx_matrix_init_rotate(plutogfx_matrix_t* matrix, float angle);
void plutogfx_matrix_init_shear(plutogfx_matrix_t* matrix, float shx, float shy);

void plutogfx_matrix_translate(plutogfx_matrix_t* matrix, float tx, float ty);
void plutogfx_matrix_scale(plutogfx_matrix_t* matrix, float sx, float sy);
void plutogfx_matrix_rotate(plutogfx_matrix_t* matrix, float angle);
void plutogfx_matrix_shear(plutogfx_matrix_t* matrix, float shx, float shy);
void plutogfx_matrix_multiply(plutogfx_matrix_t* matrix,
    const plutogfx_matrix_t* left, const plutogfx_matrix_t* right);
float plutogfx_matrix_determinant(const plutogfx_matrix_t* matrix);
bool plutogfx_matrix_is_invertible(const plutogfx_matrix_t* matrix);
void plutogfx_matrix_invert(const plutogfx_matrix_t* matrix, plutogfx_matrix_t* inverse);
void plutogfx_matrix_map(const plutogfx_matrix_t* matrix, float x, float y, float* xx, float* yy);
void plutogfx_matrix_map_point(const plutogfx_matrix_t* matrix,
    const plutogfx_point_t* src, plutogfx_point_t* dst);
void plutogfx_matrix_map_points(const plutogfx_matrix_t* matrix,
    const plutogfx_point_t* src, plutogfx_point_t* dst, int count);
void plutogfx_matrix_map_rect(const plutogfx_matrix_t* matrix,
    const plutogfx_rect_t* src, plutogfx_rect_t* dst);

bool plutogfx_matrix_parse(plutogfx_matrix_t* matrix, const char* data, int length);

typedef struct _plutogfx_path plutogfx_path_t;

typedef enum {
    PLUTOGFX_PATH_COMMAND_MOVE_TO,
    PLUTOGFX_PATH_COMMAND_LINE_TO,
    PLUTOGFX_PATH_COMMAND_CUBIC_TO,
    PLUTOGFX_PATH_COMMAND_CLOSE
} plutogfx_path_command_t;

typedef union {
    struct {
        plutogfx_path_command_t command;
        int length;
    } header;
    plutogfx_point_t point;
} plutogfx_path_element_t;

typedef struct {
    const plutogfx_matrix_t* matrix;
    const plutogfx_path_element_t* elements;
    int size;
    int index;
} plutogfx_path_iterator_t;

void plutogfx_path_iterator_init(plutogfx_path_iterator_t* it,
    const plutogfx_path_t* path, const plutogfx_matrix_t* matrix);
bool plutogfx_path_iterator_has_next(const plutogfx_path_iterator_t* it);
plutogfx_path_command_t plutogfx_path_iterator_next(plutogfx_path_iterator_t* it, plutogfx_point_t points[3]);

plutogfx_path_t* plutogfx_path_create(void);
plutogfx_path_t* plutogfx_path_clone(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix);
void plutogfx_path_destroy(plutogfx_path_t* path);

int plutogfx_path_get_elements(plutogfx_path_t* path, const plutogfx_path_element_t** elements);

void plutogfx_path_move_to(plutogfx_path_t* path, float x, float y);
void plutogfx_path_line_to(plutogfx_path_t* path, float x, float y);
void plutogfx_path_quad_to(plutogfx_path_t* path, float x1, float y1, float x2, float y2);
void plutogfx_path_cubic_to(plutogfx_path_t* path, float x1, float y1, float x2, float y2, float x3, float y3);
void plutogfx_path_arc_to(plutogfx_path_t* path, float rx, float ry, float angle,
    bool large_arc_flag, bool sweep_flag, float x, float y);
void plutogfx_path_close(plutogfx_path_t* path);
void plutogfx_path_get_current_point(const plutogfx_path_t* path, float* x, float* y);
void plutogfx_path_reserve(plutogfx_path_t* path, int count);
void plutogfx_path_reset(plutogfx_path_t* path);
void plutogfx_path_add_rect(plutogfx_path_t* path, float x, float y, float w, float h);
void plutogfx_path_add_round_rect(plutogfx_path_t* path, float x, float y, float w, float h, float rx, float ry);
void plutogfx_path_add_ellipse(plutogfx_path_t* path, float cx, float cy, float rx, float ry);
void plutogfx_path_add_circle(plutogfx_path_t* path, float cx, float cy, float r);
void plutogfx_path_add_path(plutogfx_path_t* path, const plutogfx_path_t* source, const plutogfx_matrix_t* matrix);

void plutogfx_path_transform(plutogfx_path_t* path, const plutogfx_matrix_t* matrix);

void plutogfx_path_extents(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix,
    plutogfx_rect_t* extents, bool tight);
float plutogfx_path_length(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix);

typedef struct _plutogfx_path_measure plutogfx_path_measure_t;

plutogfx_path_measure_t* plutogfx_path_measure_create(void);
void plutogfx_path_measure_add_path(plutogfx_path_measure_t* measure,
    const plutogfx_path_t* path, const plutogfx_matrix_t* matrix);
float plutogfx_path_measure_get_length(const plutogfx_path_measure_t* measure);
bool plutogfx_path_measure_get_point(const plutogfx_path_measure_t* measure, float distance,
    plutogfx_point_t* point, float* angle);
void plutogfx_path_measure_reset(plutogfx_path_measure_t* measure);
void plutogfx_path_measure_destroy(plutogfx_path_measure_t* measure);

bool plutogfx_path_parse(plutogfx_path_t* path, const char* data, int length);

typedef struct _plutogfx_image plutogfx_image_t;

plutogfx_image_t* plutogfx_image_load_from_png(const void* data, uint32_t length);
plutogfx_image_t* plutogfx_image_load_from_jpeg(const void* data, uint32_t length);
plutogfx_image_t* plutogfx_image_load_from_webp(const void* data, uint32_t length);
plutogfx_image_t* plutogfx_image_load_from_data(const void* data, uint32_t length);

typedef enum {
    PLUTOGFX_IMAGE_FORMAT_PNG,
    PLUTOGFX_IMAGE_FORMAT_JPEG,
    PLUTOGFX_IMAGE_FORMAT_WEBP
} plutogfx_image_format_t;

bool plutogfx_image_write_to_file(const plutogfx_image_t* image,
    const char* filename, plutogfx_image_format_t format, int quality);

bool plutogfx_image_write_to_stream(const plutogfx_image_t* image,
    plutogfx_stream_write_func_t write_func, void* closure,
    plutogfx_image_format_t format, int quality);

plutogfx_image_t* plutogfx_image_reference(plutogfx_image_t* image);
int plutogfx_image_get_reference_count(const plutogfx_image_t* image);
void plutogfx_image_destroy(plutogfx_image_t* image);

const uint8_t* plutogfx_image_get_pixels(const plutogfx_image_t* image);
int plutogfx_image_get_width(const plutogfx_image_t* image);
int plutogfx_image_get_height(const plutogfx_image_t* image);
int plutogfx_image_get_stride(const plutogfx_image_t* image);

typedef struct _plutogfx_picture plutogfx_picture_t;

plutogfx_picture_t* plutogfx_picture_reference(plutogfx_picture_t* picture);
int plutogfx_picture_get_reference_count(const plutogfx_picture_t* picture);
void plutogfx_picture_destroy(plutogfx_picture_t* picture);
void plutogfx_picture_get_extents(const plutogfx_picture_t* picture, plutogfx_rect_t* extents);

typedef enum {
    PLUTOGFX_SPREAD_METHOD_PAD,
    PLUTOGFX_SPREAD_METHOD_REFLECT,
    PLUTOGFX_SPREAD_METHOD_REPEAT
} plutogfx_spread_method_t;

typedef enum {
    PLUTOGFX_TILE_MODE_NONE,
    PLUTOGFX_TILE_MODE_REPEAT
} plutogfx_tile_mode_t;

typedef struct {
    float offset;
    plutogfx_color_t color;
} plutogfx_gradient_stop_t;

typedef enum {
    PLUTOGFX_SHADER_TYPE_COLOR,
    PLUTOGFX_SHADER_TYPE_LINEAR_GRADIENT,
    PLUTOGFX_SHADER_TYPE_RADIAL_GRADIENT,
    PLUTOGFX_SHADER_TYPE_IMAGE,
    PLUTOGFX_SHADER_TYPE_PICTURE
} plutogfx_shader_type_t;

typedef struct _plutogfx_shader plutogfx_shader_t;

plutogfx_shader_t* plutogfx_shader_create_color(plutogfx_color_t color);

plutogfx_shader_t* plutogfx_shader_create_linear_gradient(float x1, float y1, float x2, float y2,
    const plutogfx_gradient_stop_t* stops, int nstops,
    plutogfx_spread_method_t spread_method, const plutogfx_matrix_t* matrix);
plutogfx_shader_t* plutogfx_shader_create_radial_gradient(float cx, float cy, float r, float fx, float fy,
    const plutogfx_gradient_stop_t* stops, int nstops,
    plutogfx_spread_method_t spread_method, const plutogfx_matrix_t* matrix);

plutogfx_shader_t* plutogfx_shader_create_for_image(plutogfx_image_t* image,
    plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix);
plutogfx_shader_t* plutogfx_shader_create_for_picture(plutogfx_picture_t* picture,
    plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix);

plutogfx_shader_type_t plutogfx_shader_get_type(const plutogfx_shader_t* shader);

plutogfx_shader_t* plutogfx_shader_reference(plutogfx_shader_t* shader);
int plutogfx_shader_get_reference_count(const plutogfx_shader_t* shader);
void plutogfx_shader_destroy(plutogfx_shader_t* shader);

typedef enum {
    PLUTOGFX_BLEND_MODE_NORMAL,
    PLUTOGFX_BLEND_MODE_MULTIPLY,
    PLUTOGFX_BLEND_MODE_SCREEN,
    PLUTOGFX_BLEND_MODE_OVERLAY,
    PLUTOGFX_BLEND_MODE_DARKEN,
    PLUTOGFX_BLEND_MODE_LIGHTEN,
    PLUTOGFX_BLEND_MODE_COLOR_DODGE,
    PLUTOGFX_BLEND_MODE_COLOR_BURN,
    PLUTOGFX_BLEND_MODE_HARD_LIGHT,
    PLUTOGFX_BLEND_MODE_SOFT_LIGHT,
    PLUTOGFX_BLEND_MODE_DIFFERENCE,
    PLUTOGFX_BLEND_MODE_EXCLUSION,
    PLUTOGFX_BLEND_MODE_HUE,
    PLUTOGFX_BLEND_MODE_SATURATION,
    PLUTOGFX_BLEND_MODE_COLOR,
    PLUTOGFX_BLEND_MODE_LUMINOSITY
} plutogfx_blend_mode_t;

typedef enum {
    PLUTOGFX_LINE_CAP_BUTT,
    PLUTOGFX_LINE_CAP_ROUND,
    PLUTOGFX_LINE_CAP_SQUARE
} plutogfx_line_cap_t;

typedef enum {
    PLUTOGFX_LINE_JOIN_MITER,
    PLUTOGFX_LINE_JOIN_ROUND,
    PLUTOGFX_LINE_JOIN_BEVEL
} plutogfx_line_join_t;

typedef struct {
    float line_width;
    plutogfx_line_cap_t line_cap;
    plutogfx_line_join_t line_join;
    float miter_limit;
    const float* dash_array;
    int dash_count;
    float dash_offset;
} plutogfx_stroke_data_t;

typedef struct {
    plutogfx_color_t color;
    plutogfx_shader_t* shader;
    float opacity;
    plutogfx_blend_mode_t blend_mode;
} plutogfx_paint_t;

typedef struct _plutogfx_font_face plutogfx_font_face_t;

plutogfx_font_face_t* plutogfx_font_face_create_from_data(const void* data, uint32_t length, int index,
    plutogfx_destroy_func_t destroy_func, void* closure);
plutogfx_font_face_t* plutogfx_font_face_create_from_file(const char* filename, int index);

bool plutogfx_font_face_has_color(const plutogfx_font_face_t* face);

plutogfx_font_face_t* plutogfx_font_face_reference(plutogfx_font_face_t* face);
int plutogfx_font_face_get_reference_count(const plutogfx_font_face_t* face);
void plutogfx_font_face_destroy(plutogfx_font_face_t* face);

typedef enum plutogfx_glyph_presentation {
    PLUTOGFX_GLYPH_PRESENTATION_ANY,
    PLUTOGFX_GLYPH_PRESENTATION_TEXT,
    PLUTOGFX_GLYPH_PRESENTATION_EMOJI
} plutogfx_glyph_presentation_t;

typedef struct {
    float weight;
    float width;
    float slope;
} plutogfx_fontdb_request_t;

typedef struct _plutogfx_fontdb plutogfx_fontdb_t;

plutogfx_fontdb_t* plutogfx_fontdb_create(void);
void plutogfx_fontdb_destroy(plutogfx_fontdb_t* db);

int plutogfx_fontdb_add_file(plutogfx_fontdb_t* db, const char* filename);
int plutogfx_fontdb_add_dir(plutogfx_fontdb_t* db, const char* dir);
int plutogfx_fontdb_add_system_fonts(plutogfx_fontdb_t* db);

bool plutogfx_fontdb_set_generic_family(plutogfx_fontdb_t* db, const char* generic, const char* family);

plutogfx_font_face_t* plutogfx_fontdb_match_local(plutogfx_fontdb_t* db, const char* name);
plutogfx_font_face_t* plutogfx_fontdb_match_family(plutogfx_fontdb_t* db, const char* family,
    const plutogfx_fontdb_request_t* request);
plutogfx_font_face_t* plutogfx_fontdb_match_text(plutogfx_fontdb_t* db, const uint16_t* text, int length,
    const char* generic, const char* language, plutogfx_glyph_presentation_t presentation,
    const plutogfx_fontdb_request_t* request);

#define PLUTOGFX_FONT_TAG(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

typedef struct {
    uint32_t tag;
    int value;
} plutogfx_font_feature_t;

typedef struct {
    uint32_t tag;
    float value;
} plutogfx_font_variation_t;

bool plutogfx_font_feature_from_string(const char* str, int length, plutogfx_font_feature_t* feature);
bool plutogfx_font_variation_from_string(const char* str, int length, plutogfx_font_variation_t* variation);

typedef struct {
    float ascent;
    float descent;
    float line_gap;
    float x_height;
    float cap_height;
    float underline_position;
    float underline_thickness;
    float strikeout_position;
    float strikeout_thickness;
} plutogfx_font_metrics_t;

typedef struct _plutogfx_font plutogfx_font_t;

plutogfx_font_t* plutogfx_font_create(plutogfx_font_face_t* face, float size, float slant, float embolden,
    const plutogfx_font_variation_t* variations, int num_variations);

plutogfx_font_face_t* plutogfx_font_get_face(const plutogfx_font_t* font);
float plutogfx_font_get_size(const plutogfx_font_t* font);
float plutogfx_font_get_slant(const plutogfx_font_t* font);
float plutogfx_font_get_embolden(const plutogfx_font_t* font);
void plutogfx_font_get_metrics(const plutogfx_font_t* font, plutogfx_font_metrics_t* metrics);

uint32_t plutogfx_font_get_glyph(const plutogfx_font_t* font, uint32_t codepoint);
float plutogfx_font_get_glyph_advance(const plutogfx_font_t* font, uint32_t glyph);

plutogfx_font_t* plutogfx_font_reference(plutogfx_font_t* font);
int plutogfx_font_get_reference_count(const plutogfx_font_t* font);
void plutogfx_font_destroy(plutogfx_font_t* font);

typedef enum {
    PLUTOGFX_TEXT_DIRECTION_LTR,
    PLUTOGFX_TEXT_DIRECTION_RTL
} plutogfx_text_direction_t;

typedef struct {
    plutogfx_text_direction_t direction;
    const char* script;
    const char* language;
    const plutogfx_font_feature_t* features;
    int num_features;
} plutogfx_text_shape_options_t;

typedef struct {
    uint32_t index;
    uint32_t cluster;
    float advance;
    float x_offset;
    float y_offset;
} plutogfx_text_shape_glyph_t;

typedef struct _plutogfx_text_shaper plutogfx_text_shaper_t;

plutogfx_text_shaper_t* plutogfx_text_shaper_create(void);
void plutogfx_text_shaper_destroy(plutogfx_text_shaper_t* shaper);

const plutogfx_text_shape_glyph_t* plutogfx_shape_text(plutogfx_text_shaper_t* shaper, const plutogfx_text_shape_options_t* options,
    const plutogfx_font_t* font, const uint16_t* text, int text_length, int offset, int length, int* num_glyphs);

typedef struct {
    uint32_t index, cluster;
    float x, y;
} plutogfx_glyph_t;

typedef struct {
    plutogfx_font_t* font;
    const uint16_t* text;
    int text_length;
    const plutogfx_glyph_t* glyphs;
    int num_glyphs;
} plutogfx_glyph_run_t;

typedef struct {
    const uint16_t* text;
    int text_length;
    int glyph_index;
    int num_glyphs;
} plutogfx_cluster_t;

typedef struct {
    const plutogfx_glyph_run_t* glyph_run;
    int glyph_index;
} plutogfx_cluster_iterator_t;

void plutogfx_cluster_iterator_init(plutogfx_cluster_iterator_t* it, const plutogfx_glyph_run_t* glyph_run);
bool plutogfx_cluster_iterator_has_next(const plutogfx_cluster_iterator_t* it);
void plutogfx_cluster_iterator_next(plutogfx_cluster_iterator_t* it, plutogfx_cluster_t* cluster);

typedef enum {
    PLUTOGFX_MASK_TYPE_ALPHA,
    PLUTOGFX_MASK_TYPE_LUMINANCE
} plutogfx_mask_type_t;

typedef enum {
    PLUTOGFX_FILL_RULE_NON_ZERO,
    PLUTOGFX_FILL_RULE_EVEN_ODD
} plutogfx_fill_rule_t;

typedef enum {
    PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER,
    PLUTOGFX_COMPOSITE_OPERATOR_CLEAR,
    PLUTOGFX_COMPOSITE_OPERATOR_SRC,
    PLUTOGFX_COMPOSITE_OPERATOR_DEST,
    PLUTOGFX_COMPOSITE_OPERATOR_DEST_OVER,
    PLUTOGFX_COMPOSITE_OPERATOR_SRC_IN,
    PLUTOGFX_COMPOSITE_OPERATOR_DEST_IN,
    PLUTOGFX_COMPOSITE_OPERATOR_SRC_OUT,
    PLUTOGFX_COMPOSITE_OPERATOR_DEST_OUT
} plutogfx_composite_operator_t;

typedef struct {
    float opacity;
    plutogfx_blend_mode_t blend_mode;
    plutogfx_picture_t* mask;
    plutogfx_mask_type_t mask_type;
    plutogfx_composite_operator_t op;
} plutogfx_composite_t;

typedef enum {
    PLUTOGFX_CANVAS_TYPE_IMAGE,
    PLUTOGFX_CANVAS_TYPE_PDF,
    PLUTOGFX_CANVAS_TYPE_RECORDING
} plutogfx_canvas_type_t;

typedef struct _plutogfx_canvas plutogfx_canvas_t;

plutogfx_canvas_type_t plutogfx_canvas_get_type(const plutogfx_canvas_t* canvas);
void plutogfx_canvas_destroy(plutogfx_canvas_t* canvas);

void plutogfx_canvas_get_clip_extents(const plutogfx_canvas_t* canvas, plutogfx_rect_t* extents);

void plutogfx_canvas_translate(plutogfx_canvas_t* canvas, float tx, float ty);
void plutogfx_canvas_scale(plutogfx_canvas_t* canvas, float sx, float sy);
void plutogfx_canvas_rotate(plutogfx_canvas_t* canvas, float angle);
void plutogfx_canvas_transform(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix);

void plutogfx_canvas_set_matrix(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix);
void plutogfx_canvas_get_matrix(const plutogfx_canvas_t* canvas, plutogfx_matrix_t* matrix);

void plutogfx_canvas_reset_matrix(plutogfx_canvas_t* canvas);

void plutogfx_canvas_save(plutogfx_canvas_t* canvas);
void plutogfx_canvas_restore(plutogfx_canvas_t* canvas);

int plutogfx_canvas_get_save_count(const plutogfx_canvas_t* canvas);
void plutogfx_canvas_restore_to_count(plutogfx_canvas_t* canvas, int count);

void plutogfx_canvas_push_layer(plutogfx_canvas_t* canvas, const plutogfx_rect_t* bounds);
void plutogfx_canvas_pop_layer(plutogfx_canvas_t* canvas, const plutogfx_composite_t* composite);

void plutogfx_canvas_clip_rect(plutogfx_canvas_t* canvas, const plutogfx_rect_t* rect);
void plutogfx_canvas_clip_path(plutogfx_canvas_t* canvas,
    const plutogfx_path_t* path, plutogfx_fill_rule_t clip_rule);

void plutogfx_canvas_draw_rect(plutogfx_canvas_t* canvas, const plutogfx_rect_t* rect,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint);

void plutogfx_canvas_draw_path(plutogfx_canvas_t* canvas,
    const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint);

void plutogfx_canvas_draw_glyphs(plutogfx_canvas_t* canvas, const plutogfx_glyph_run_t* glyph_run,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint);

void plutogfx_canvas_draw_image(plutogfx_canvas_t* canvas, plutogfx_image_t* image,
    const plutogfx_rect_t* src_rect, const plutogfx_rect_t* dst_rect,
    float opacity, plutogfx_blend_mode_t blend_mode);

void plutogfx_canvas_draw_picture(plutogfx_canvas_t* canvas, plutogfx_picture_t* picture,
    float opacity, plutogfx_blend_mode_t blend_mode);

void plutogfx_picture_playback(const plutogfx_picture_t* picture, plutogfx_canvas_t* canvas);

plutogfx_canvas_t* plutogfx_image_canvas_create(int width, int height);

const uint8_t* plutogfx_image_canvas_get_pixels(const plutogfx_canvas_t* canvas);
int plutogfx_image_canvas_get_width(const plutogfx_canvas_t* canvas);
int plutogfx_image_canvas_get_height(const plutogfx_canvas_t* canvas);
int plutogfx_image_canvas_get_stride(const plutogfx_canvas_t* canvas);

bool plutogfx_image_canvas_write_to_file(const plutogfx_canvas_t* canvas,
    const char* filename, plutogfx_image_format_t format, int quality);

bool plutogfx_image_canvas_write_to_stream(const plutogfx_canvas_t* canvas,
    plutogfx_stream_write_func_t write_func, void* closure,
    plutogfx_image_format_t format, int quality);

plutogfx_canvas_t* plutogfx_recording_canvas_create(const plutogfx_rect_t* extents);
plutogfx_picture_t* plutogfx_recording_canvas_finish(plutogfx_canvas_t* canvas);

typedef enum {
    PLUTOGFX_PDF_PROFILE_NONE,
    PLUTOGFX_PDF_PROFILE_A_2B,
    PLUTOGFX_PDF_PROFILE_A_3B
} plutogfx_pdf_profile_t;

plutogfx_canvas_t* plutogfx_pdf_canvas_create(const char* filename, plutogfx_pdf_profile_t profile);
plutogfx_canvas_t* plutogfx_pdf_canvas_create_for_stream(plutogfx_stream_write_func_t write_func,
    plutogfx_stream_close_func_t close_func, void* closure, plutogfx_pdf_profile_t profile);

void plutogfx_pdf_canvas_begin_page(plutogfx_canvas_t* canvas, float width, float height, int resolution);
void plutogfx_pdf_canvas_end_page(plutogfx_canvas_t* canvas);
bool plutogfx_pdf_canvas_finish(plutogfx_canvas_t* canvas);

void plutogfx_pdf_canvas_add_link(plutogfx_canvas_t* canvas, const char* url, const plutogfx_rect_t* extents);
void plutogfx_pdf_canvas_add_dest(plutogfx_canvas_t* canvas, const char* name, const plutogfx_point_t* location);
void plutogfx_pdf_canvas_add_bookmark(plutogfx_canvas_t* canvas, const char* title,
    int level, bool open, int order, const plutogfx_point_t* location);

void plutogfx_pdf_canvas_set_title(plutogfx_canvas_t* canvas, const char* value);
void plutogfx_pdf_canvas_set_author(plutogfx_canvas_t* canvas, const char* value);
void plutogfx_pdf_canvas_set_subject(plutogfx_canvas_t* canvas, const char* value);
void plutogfx_pdf_canvas_set_keywords(plutogfx_canvas_t* canvas, const char* value);
void plutogfx_pdf_canvas_set_creator(plutogfx_canvas_t* canvas, const char* value);
void plutogfx_pdf_canvas_set_producer(plutogfx_canvas_t* canvas, const char* value);
void plutogfx_pdf_canvas_set_creation_date(plutogfx_canvas_t* canvas, const char* value);
void plutogfx_pdf_canvas_set_modification_date(plutogfx_canvas_t* canvas, const char* value);

void plutogfx_pdf_canvas_set_compression_level(plutogfx_canvas_t* canvas, int level);
void plutogfx_pdf_canvas_set_image_quality(plutogfx_canvas_t* canvas, int quality);

#ifdef __cplusplus
}
#endif

#endif /* PLUTOGFX_H */
