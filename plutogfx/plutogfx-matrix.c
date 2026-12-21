#include "plutogfx.h"
#include "plutogfx-parser-utils.h"

#include <math.h>
#include <string.h>

void plutogfx_matrix_init(plutogfx_matrix_t* matrix, float a, float b, float c, float d, float e, float f)
{
    matrix->a = a; matrix->b = b;
    matrix->c = c; matrix->d = d;
    matrix->e = e; matrix->f = f;
}

void plutogfx_matrix_init_identity(plutogfx_matrix_t* matrix)
{
    plutogfx_matrix_init(matrix, 1, 0, 0, 1, 0, 0);
}

void plutogfx_matrix_init_translate(plutogfx_matrix_t* matrix, float tx, float ty)
{
    plutogfx_matrix_init(matrix, 1, 0, 0, 1, tx, ty);
}

void plutogfx_matrix_init_scale(plutogfx_matrix_t* matrix, float sx, float sy)
{
    plutogfx_matrix_init(matrix, sx, 0, 0, sy, 0, 0);
}

void plutogfx_matrix_init_rotate(plutogfx_matrix_t* matrix, float angle)
{
    float c = cosf(angle);
    float s = sinf(angle);
    plutogfx_matrix_init(matrix, c, s, -s, c, 0, 0);
}

void plutogfx_matrix_init_shear(plutogfx_matrix_t* matrix, float shx, float shy)
{
    plutogfx_matrix_init(matrix, 1, tanf(shy), tanf(shx), 1, 0, 0);
}

void plutogfx_matrix_translate(plutogfx_matrix_t* matrix, float tx, float ty)
{
    plutogfx_matrix_t m;
    plutogfx_matrix_init_translate(&m, tx, ty);
    plutogfx_matrix_multiply(matrix, &m, matrix);
}

void plutogfx_matrix_scale(plutogfx_matrix_t* matrix, float sx, float sy)
{
    plutogfx_matrix_t m;
    plutogfx_matrix_init_scale(&m, sx, sy);
    plutogfx_matrix_multiply(matrix, &m, matrix);
}

void plutogfx_matrix_rotate(plutogfx_matrix_t* matrix, float angle)
{
    plutogfx_matrix_t m;
    plutogfx_matrix_init_rotate(&m, angle);
    plutogfx_matrix_multiply(matrix, &m, matrix);
}

void plutogfx_matrix_shear(plutogfx_matrix_t* matrix, float shx, float shy)
{
    plutogfx_matrix_t m;
    plutogfx_matrix_init_shear(&m, shx, shy);
    plutogfx_matrix_multiply(matrix, &m, matrix);
}

void plutogfx_matrix_multiply(plutogfx_matrix_t* matrix,
    const plutogfx_matrix_t* left, const plutogfx_matrix_t* right)
{
    float a = left->a * right->a + left->b * right->c;
    float b = left->a * right->b + left->b * right->d;
    float c = left->c * right->a + left->d * right->c;
    float d = left->c * right->b + left->d * right->d;
    float e = left->e * right->a + left->f * right->c + right->e;
    float f = left->e * right->b + left->f * right->d + right->f;
    plutogfx_matrix_init(matrix, a, b, c, d, e, f);
}

float plutogfx_matrix_determinant(const plutogfx_matrix_t* matrix)
{
    return (matrix->a * matrix->d - matrix->b * matrix->c);
}

bool plutogfx_matrix_is_invertible(const plutogfx_matrix_t* matrix)
{
    return isnormal(plutogfx_matrix_determinant(matrix));
}

void plutogfx_matrix_invert(const plutogfx_matrix_t* matrix, plutogfx_matrix_t* inverse)
{
    float det = (matrix->a * matrix->d - matrix->b * matrix->c);
    if(!isnormal(det)) {
        plutogfx_matrix_init_identity(inverse);
    } else {
        float inv_det = 1.f / det;
        float a = matrix->a * inv_det;
        float b = matrix->b * inv_det;
        float c = matrix->c * inv_det;
        float d = matrix->d * inv_det;
        float e = (matrix->c * matrix->f - matrix->d * matrix->e) * inv_det;
        float f = (matrix->b * matrix->e - matrix->a * matrix->f) * inv_det;
        plutogfx_matrix_init(inverse, d, -b, -c, a, e, f);
    }
}

void plutogfx_matrix_map(const plutogfx_matrix_t* matrix, float x, float y, float* xx, float* yy)
{
    *xx = x * matrix->a + y * matrix->c + matrix->e;
    *yy = x * matrix->b + y * matrix->d + matrix->f;
}

void plutogfx_matrix_map_point(const plutogfx_matrix_t* matrix,
    const plutogfx_point_t* src, plutogfx_point_t* dst)
{
    plutogfx_matrix_map(matrix, src->x, src->y, &dst->x, &dst->y);
}

void plutogfx_matrix_map_points(const plutogfx_matrix_t* matrix,
    const plutogfx_point_t* src, plutogfx_point_t* dst, int count)
{
    for(int i = 0; i < count; ++i) {
        plutogfx_matrix_map_point(matrix, &src[i], &dst[i]);
    }
}

void plutogfx_matrix_map_rect(const plutogfx_matrix_t* matrix,
    const plutogfx_rect_t* src, plutogfx_rect_t* dst)
{
    plutogfx_point_t points[4] = {
        {src->x, src->y},
        {src->x + src->w, src->y},
        {src->x + src->w, src->y + src->h},
        {src->x, src->y + src->h}
    };

    plutogfx_matrix_map_points(matrix, points, points, 4);

    float l = points[0].x;
    float t = points[0].y;
    float r = points[0].x;
    float b = points[0].y;

    for(int i = 1; i < 4; i++) {
        l = plutogfx_minf(l, points[i].x);
        t = plutogfx_minf(t, points[i].y);
        r = plutogfx_maxf(r, points[i].x);
        b = plutogfx_maxf(b, points[i].y);
    }

    plutogfx_rect_init_extents(dst, l, t, r, b);
}

static int parse_matrix_parameters(const char** begin, const char* end,
    float values[6], int required, int optional)
{
    if(!plutogfx_skip_ws_and_delim(begin, end, '('))
        return 0;
    int count = 0;
    int max_count = required + optional;
    bool has_trailing_comma = false;
    for(; count < max_count; ++count) {
        if(!plutogfx_parse_number(begin, end, values + count))
            break;
        plutogfx_skip_ws_or_comma(begin, end, &has_trailing_comma);
    }

    if(!has_trailing_comma && (count == required || count == max_count)
        && plutogfx_skip_delim(begin, end, ')')) {
        return count;
    }

    return 0;
}

bool plutogfx_matrix_parse(plutogfx_matrix_t* matrix, const char* data, int length)
{
    float values[6];
    plutogfx_matrix_init_identity(matrix);
    if(length == -1)
        length = strlen(data);
    const char* it = data;
    const char* end = it + length;
    bool has_trailing_comma = false;
    plutogfx_skip_ws(&it, end);
    while(it < end) {
        if(plutogfx_skip_string(&it, end, "matrix")) {
            int count = parse_matrix_parameters(&it, end, values, 6, 0);
            if(count == 0)
                return false;
            plutogfx_matrix_t m = { values[0], values[1], values[2], values[3], values[4], values[5] };
            plutogfx_matrix_multiply(matrix, &m, matrix);
        } else if(plutogfx_skip_string(&it, end, "translate")) {
            int count = parse_matrix_parameters(&it, end, values, 1, 1);
            if(count == 0)
                return false;
            if(count == 1) {
                plutogfx_matrix_translate(matrix, values[0], 0);
            } else {
                plutogfx_matrix_translate(matrix, values[0], values[1]);
            }
        } else if(plutogfx_skip_string(&it, end, "scale")) {
            int count = parse_matrix_parameters(&it, end, values, 1, 1);
            if(count == 0)
                return false;
            if(count == 1) {
                plutogfx_matrix_scale(matrix, values[0], values[0]);
            } else {
                plutogfx_matrix_scale(matrix, values[0], values[1]);
            }
        } else if(plutogfx_skip_string(&it, end, "rotate")) {
            int count = parse_matrix_parameters(&it, end, values, 1, 2);
            if(count == 0)
                return false;
            if(count == 3)
                plutogfx_matrix_translate(matrix, values[1], values[2]);
            plutogfx_matrix_rotate(matrix, PLUTOGFX_DEG2RAD(values[0]));
            if(count == 3) {
                plutogfx_matrix_translate(matrix, -values[1], -values[2]);
            }
        } else if(plutogfx_skip_string(&it, end, "skewX")) {
            int count = parse_matrix_parameters(&it, end, values, 1, 0);
            if(count == 0)
                return false;
            plutogfx_matrix_shear(matrix, PLUTOGFX_DEG2RAD(values[0]), 0);
        } else if(plutogfx_skip_string(&it, end, "skewY")) {
            int count = parse_matrix_parameters(&it, end, values, 1, 0);
            if(count == 0)
                return false;
            plutogfx_matrix_shear(matrix, 0, PLUTOGFX_DEG2RAD(values[0]));
        } else {
            return false;
        }

        plutogfx_skip_ws_or_comma(&it, end, &has_trailing_comma);
    }

    return !has_trailing_comma;
}
