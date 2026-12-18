#include "plutogfx-path.h"
#include "plutogfx-parser-utils.h"

#include <math.h>

void plutogfx_path_iterator_init(plutogfx_path_iterator_t* it,
    const plutogfx_path_t* path, const plutogfx_matrix_t* matrix)
{
    it->matrix = matrix;
    it->elements = path->elements.data;
    it->size = path->elements.size;
    it->index = 0;
}

bool plutogfx_path_iterator_has_next(const plutogfx_path_iterator_t* it)
{
    return it->index < it->size;
}

plutogfx_path_command_t plutogfx_path_iterator_next(plutogfx_path_iterator_t* it, plutogfx_point_t points[3])
{
    const plutogfx_path_element_t* elements = it->elements + it->index;
    switch(elements[0].header.command) {
    case PLUTOGFX_PATH_COMMAND_MOVE_TO:
    case PLUTOGFX_PATH_COMMAND_LINE_TO:
    case PLUTOGFX_PATH_COMMAND_CLOSE:
        points[0] = elements[1].point;
        if(it->matrix) plutogfx_matrix_map_points(it->matrix, points, points, 1);
        break;
    case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
        points[0] = elements[1].point;
        points[1] = elements[2].point;
        points[2] = elements[3].point;
        if(it->matrix) plutogfx_matrix_map_points(it->matrix, points, points, 3);
        break;
    }

    it->index += elements[0].header.length;
    return elements[0].header.command;
}

plutogfx_path_t* plutogfx_path_create(void)
{
    plutogfx_path_t* path = malloc(sizeof(plutogfx_path_t));
    plutogfx_init_reference(path);
    path->num_points = 0;
    path->start_point = PLUTOGFX_EMPTY_POINT;
    plutogfx_array_init(&path->elements);
    return path;
}

plutogfx_path_t* plutogfx_path_clone(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix)
{
    plutogfx_path_t* clone = plutogfx_path_create();
    plutogfx_path_add_path(clone, path, matrix);
    return clone;
}

plutogfx_path_t* plutogfx_path_reference(plutogfx_path_t* path)
{
    plutogfx_increment_reference(path);
    return path;
}

int plutogfx_path_get_reference_count(plutogfx_path_t* path)
{
    return plutogfx_get_reference_count(path);
}

void plutogfx_path_destroy(plutogfx_path_t* path)
{
    if(plutogfx_destroy_reference(path)) {
        plutogfx_array_destroy(&path->elements);
        free(path);
    }
}

int plutogfx_path_get_elements(plutogfx_path_t* path, const plutogfx_path_element_t** elements)
{
    if(elements)
        *elements = path->elements.data;
    return path->elements.size;
}

static plutogfx_path_element_t* plutogfx_path_add_command(plutogfx_path_t* path,
    plutogfx_path_command_t command, int num_points)
{
    const int length = num_points + 1;
    plutogfx_array_ensure(&path->elements, length);
    plutogfx_path_element_t* elements = plutogfx_array_end(&path->elements);
    elements->header.command = command;
    elements->header.length = length;
    path->elements.size += length;
    path->num_points += num_points;
    return elements + 1;
}

void plutogfx_path_move_to(plutogfx_path_t* path, float x, float y)
{
    plutogfx_path_element_t* elements = plutogfx_path_add_command(path, PLUTOGFX_PATH_COMMAND_MOVE_TO, 1);
    elements[0].point = PLUTOGFX_MAKE_POINT(x, y);
    path->start_point = PLUTOGFX_MAKE_POINT(x, y);
}

void plutogfx_path_line_to(plutogfx_path_t* path, float x, float y)
{
    if(path->elements.size == 0)
        plutogfx_path_move_to(path, 0, 0);
    plutogfx_path_element_t* elements = plutogfx_path_add_command(path, PLUTOGFX_PATH_COMMAND_LINE_TO, 1);
    elements[0].point = PLUTOGFX_MAKE_POINT(x, y);
}

void plutogfx_path_quad_to(plutogfx_path_t* path, float x1, float y1, float x2, float y2)
{
    float current_x, current_y;
    plutogfx_path_get_current_point(path, &current_x, &current_y);
    float cp1x = 2.f / 3.f * x1 + 1.f / 3.f * current_x;
    float cp1y = 2.f / 3.f * y1 + 1.f / 3.f * current_y;
    float cp2x = 2.f / 3.f * x1 + 1.f / 3.f * x2;
    float cp2y = 2.f / 3.f * y1 + 1.f / 3.f * y2;
    plutogfx_path_cubic_to(path, cp1x, cp1y, cp2x, cp2y, x2, y2);
}

void plutogfx_path_cubic_to(plutogfx_path_t* path, float x1, float y1, float x2, float y2, float x3, float y3)
{
    if(path->elements.size == 0)
        plutogfx_path_move_to(path, 0, 0);
    plutogfx_path_element_t* elements = plutogfx_path_add_command(path, PLUTOGFX_PATH_COMMAND_CUBIC_TO, 3);
    elements[0].point = PLUTOGFX_MAKE_POINT(x1, y1);
    elements[1].point = PLUTOGFX_MAKE_POINT(x2, y2);
    elements[2].point = PLUTOGFX_MAKE_POINT(x3, y3);
}

void plutogfx_path_arc_to(plutogfx_path_t* path, float rx, float ry, float angle,
    bool large_arc_flag, bool sweep_flag, float x, float y)
{
    float current_x, current_y;
    plutogfx_path_get_current_point(path, &current_x, &current_y);
    if(current_x == x && current_y == y)
        return;
    if(rx == 0.f || ry == 0.f) {
        plutogfx_path_line_to(path, x, y);
        return;
    }

    if(rx < 0.f) rx = -rx;
    if(ry < 0.f) ry = -ry;

    float dx = (current_x - x) * 0.5f;
    float dy = (current_y - y) * 0.5f;

    plutogfx_matrix_t matrix;
    plutogfx_matrix_init_rotate(&matrix, -angle);
    plutogfx_matrix_map(&matrix, dx, dy, &dx, &dy);

    float rxrx = rx * rx;
    float ryry = ry * ry;
    float dxdx = dx * dx;
    float dydy = dy * dy;
    float radius = dxdx / rxrx + dydy / ryry;
    if(radius > 1.f) {
        rx *= sqrtf(radius);
        ry *= sqrtf(radius);
    }

    plutogfx_matrix_init_scale(&matrix, 1.f / rx, 1.f / ry);
    plutogfx_matrix_rotate(&matrix, -angle);

    float x1, y1;
    float x2, y2;
    plutogfx_matrix_map(&matrix, current_x, current_y, &x1, &y1);
    plutogfx_matrix_map(&matrix, x, y, &x2, &y2);

    float dx1 = x2 - x1;
    float dy1 = y2 - y1;
    float d = dx1 * dx1 + dy1 * dy1;
    float scale_sq = 1.f / d - 0.25f;
    if(scale_sq < 0.f) scale_sq = 0.f;
    float scale = sqrtf(scale_sq);
    if(sweep_flag == large_arc_flag)
        scale = -scale;
    dx1 *= scale;
    dy1 *= scale;

    float cx1 = 0.5f * (x1 + x2) - dy1;
    float cy1 = 0.5f * (y1 + y2) + dx1;

    float th1 = atan2f(y1 - cy1, x1 - cx1);
    float th2 = atan2f(y2 - cy1, x2 - cx1);
    float th_arc = th2 - th1;
    if(th_arc < 0.f && sweep_flag)
        th_arc += PLUTOGFX_TWO_PI;
    else if(th_arc > 0.f && !sweep_flag)
        th_arc -= PLUTOGFX_TWO_PI;
    plutogfx_matrix_init_rotate(&matrix, angle);
    plutogfx_matrix_scale(&matrix, rx, ry);
    int segments = (int)(ceilf(fabsf(th_arc / (PLUTOGFX_HALF_PI + 0.001f))));
    for(int i = 0; i < segments; i++) {
        float th_start = th1 + i * th_arc / segments;
        float th_end = th1 + (i + 1) * th_arc / segments;
        float t = (8.f / 6.f) * tanf(0.25f * (th_end - th_start));

        float x3 = cosf(th_end) + cx1;
        float y3 = sinf(th_end) + cy1;

        float cp2x = x3 + t * sinf(th_end);
        float cp2y = y3 - t * cosf(th_end);

        float cp1x = cosf(th_start) - t * sinf(th_start);
        float cp1y = sinf(th_start) + t * cosf(th_start);

        cp1x += cx1;
        cp1y += cy1;

        plutogfx_matrix_map(&matrix, cp1x, cp1y, &cp1x, &cp1y);
        plutogfx_matrix_map(&matrix, cp2x, cp2y, &cp2x, &cp2y);
        plutogfx_matrix_map(&matrix, x3, y3, &x3, &y3);

        plutogfx_path_cubic_to(path, cp1x, cp1y, cp2x, cp2y, x3, y3);
    }
}

void plutogfx_path_close(plutogfx_path_t* path)
{
    if(path->elements.size == 0)
        return;
    plutogfx_path_element_t* elements = plutogfx_path_add_command(path, PLUTOGFX_PATH_COMMAND_CLOSE, 1);
    elements[0].point = path->start_point;
}

void plutogfx_path_get_current_point(const plutogfx_path_t* path, float* x, float* y)
{
    float xx = 0.f;
    float yy = 0.f;
    if(path->num_points > 0) {
        xx = path->elements.data[path->elements.size - 1].point.x;
        yy = path->elements.data[path->elements.size - 1].point.y;
    }

    if(x) *x = xx;
    if(y) *y = yy;
}

void plutogfx_path_reserve(plutogfx_path_t* path, int count)
{
    plutogfx_array_ensure(&path->elements, count);
}

void plutogfx_path_reset(plutogfx_path_t* path)
{
    plutogfx_array_clear(&path->elements);
    path->start_point = PLUTOGFX_EMPTY_POINT;
    path->num_points = 0;
}

void plutogfx_path_add_rect(plutogfx_path_t* path, float x, float y, float w, float h)
{
    plutogfx_path_reserve(path, 6 * 2);
    plutogfx_path_move_to(path, x, y);
    plutogfx_path_line_to(path, x + w, y);
    plutogfx_path_line_to(path, x + w, y + h);
    plutogfx_path_line_to(path, x, y + h);
    plutogfx_path_line_to(path, x, y);
    plutogfx_path_close(path);
}

void plutogfx_path_add_round_rect(plutogfx_path_t* path, float x, float y, float w, float h, float rx, float ry)
{
    rx = plutogfx_minf(rx, w * 0.5f);
    ry = plutogfx_minf(ry, h * 0.5f);
    if(rx == 0.f && ry == 0.f) {
        plutogfx_path_add_rect(path, x, y, w, h);
        return;
    }

    float right = x + w;
    float bottom = y + h;

    float cpx = rx * PLUTOGFX_KAPPA;
    float cpy = ry * PLUTOGFX_KAPPA;

    plutogfx_path_reserve(path, 6 * 2 + 4 * 4);
    plutogfx_path_move_to(path, x, y+ry);
    plutogfx_path_cubic_to(path, x, y+ry-cpy, x+rx-cpx, y, x+rx, y);
    plutogfx_path_line_to(path, right-rx, y);
    plutogfx_path_cubic_to(path, right-rx+cpx, y, right, y+ry-cpy, right, y+ry);
    plutogfx_path_line_to(path, right, bottom-ry);
    plutogfx_path_cubic_to(path, right, bottom-ry+cpy, right-rx+cpx, bottom, right-rx, bottom);
    plutogfx_path_line_to(path, x+rx, bottom);
    plutogfx_path_cubic_to(path, x+rx-cpx, bottom, x, bottom-ry+cpy, x, bottom-ry);
    plutogfx_path_line_to(path, x, y+ry);
    plutogfx_path_close(path);
}

void plutogfx_path_add_ellipse(plutogfx_path_t* path, float cx, float cy, float rx, float ry)
{
    float left = cx - rx;
    float top = cy - ry;
    float right = cx + rx;
    float bottom = cy + ry;

    float cpx = rx * PLUTOGFX_KAPPA;
    float cpy = ry * PLUTOGFX_KAPPA;

    plutogfx_path_reserve(path, 2 * 2 + 4 * 4);
    plutogfx_path_move_to(path, cx, top);
    plutogfx_path_cubic_to(path, cx+cpx, top, right, cy-cpy, right, cy);
    plutogfx_path_cubic_to(path, right, cy+cpy, cx+cpx, bottom, cx, bottom);
    plutogfx_path_cubic_to(path, cx-cpx, bottom, left, cy+cpy, left, cy);
    plutogfx_path_cubic_to(path, left, cy-cpy, cx-cpx, top, cx, top);
    plutogfx_path_close(path);
}

void plutogfx_path_add_circle(plutogfx_path_t* path, float cx, float cy, float r)
{
    plutogfx_path_add_ellipse(path, cx, cy, r, r);
}

void plutogfx_path_add_path(plutogfx_path_t* path, const plutogfx_path_t* source, const plutogfx_matrix_t* matrix)
{
    if(source->elements.size == 0)
        return;
    if(matrix == NULL) {
        plutogfx_array_append(&path->elements, source->elements.data, source->elements.size);
        path->start_point = source->start_point;
        path->num_points += source->num_points;
        return;
    }

    plutogfx_path_iterator_t it;
    plutogfx_path_iterator_init(&it, source, matrix);

    plutogfx_point_t points[3];
    plutogfx_array_ensure(&path->elements, source->elements.size);
    while(plutogfx_path_iterator_has_next(&it)) {
        switch(plutogfx_path_iterator_next(&it, points)) {
        case PLUTOGFX_PATH_COMMAND_MOVE_TO:
            plutogfx_path_move_to(path, points[0].x, points[0].y);
            break;
        case PLUTOGFX_PATH_COMMAND_LINE_TO:
            plutogfx_path_line_to(path, points[0].x, points[0].y);
            break;
        case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
            plutogfx_path_cubic_to(path, points[0].x, points[0].y, points[1].x,
                points[1].y, points[2].x, points[2].y);
            break;
        case PLUTOGFX_PATH_COMMAND_CLOSE:
            plutogfx_path_close(path);
            break;
        }
    }
}

void plutogfx_path_transform(plutogfx_path_t* path, const plutogfx_matrix_t* matrix)
{
    plutogfx_matrix_map_point(matrix, &path->start_point, &path->start_point);

    plutogfx_path_element_t* elements = path->elements.data;
    for(int i = 0; i < path->elements.size; i += elements[i].header.length) {
        switch(elements[i].header.command) {
        case PLUTOGFX_PATH_COMMAND_MOVE_TO:
        case PLUTOGFX_PATH_COMMAND_LINE_TO:
        case PLUTOGFX_PATH_COMMAND_CLOSE:
            plutogfx_matrix_map_point(matrix, &elements[i + 1].point, &elements[i + 1].point);
            break;
        case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
            plutogfx_matrix_map_point(matrix, &elements[i + 1].point, &elements[i + 1].point);
            plutogfx_matrix_map_point(matrix, &elements[i + 2].point, &elements[i + 2].point);
            plutogfx_matrix_map_point(matrix, &elements[i + 3].point, &elements[i + 3].point);
            break;
        }
    }
}

typedef struct {
    float x1;
    float y1;
    float x2;
    float y2;
} bounds_t;

static void extend_bounds(bounds_t* bounds, const plutogfx_point_t* point)
{
    bounds->x1 = plutogfx_minf(bounds->x1, point->x);
    bounds->y1 = plutogfx_minf(bounds->y1, point->y);
    bounds->x2 = plutogfx_maxf(bounds->x2, point->x);
    bounds->y2 = plutogfx_maxf(bounds->y2, point->y);
}

static float cubic_value(float a, float b, float c, float d, float t)
{
    const float u = 1.f - t;
    return (u * u * u * a)
        + (3.f * u * u * t * b)
        + (3.f * u * t * t * c)
        + (t * t * t * d);
}

static int cubic_extrema(float a, float b, float c, float d, float roots[2])
{
    const float qa = -a + 3.f * b - 3.f * c + d;
    const float qb = 2.f * (a - 2.f * b + c);
    const float qc = b - a;

    float t[2];
    int count = 0;
    if(qa == 0.f) {
        if(qb != 0.f) {
            t[count++] = -qc / qb;
        }
    } else {
        const float discriminant = qb * qb - 4.f * qa * qc;
        if(discriminant >= 0.f) {
            const float q = -0.5f * (qb + copysignf(sqrtf(discriminant), qb));
            t[count++] = q / qa;
            if(q != 0.f) {
                t[count++] = qc / q;
            }
        }
    }

    int num_roots = 0;
    for(int i = 0; i < count; i++) {
        if(t[i] > 0.f && t[i] < 1.f) {
            roots[num_roots++] = t[i];
        }
    }

    return num_roots;
}

static void cubic_axis_bounds(float a, float b, float c, float d, float* min, float* max)
{
    float roots[2];
    const int num_roots = cubic_extrema(a, b, c, d, roots);
    for(int i = 0; i < num_roots; i++) {
        const float value = cubic_value(a, b, c, d, roots[i]);
        *min = plutogfx_minf(*min, value);
        *max = plutogfx_maxf(*max, value);
    }
}

void plutogfx_path_extents(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix,
    plutogfx_rect_t* extents, bool tight)
{
    bounds_t bounds = {0, 0, 0, 0};

    plutogfx_path_iterator_t it;
    plutogfx_path_iterator_init(&it, path, matrix);

    plutogfx_point_t current_point = {0, 0};
    plutogfx_point_t points[3];

    bool is_first_point = true;
    while(plutogfx_path_iterator_has_next(&it)) {
        const plutogfx_path_command_t command = plutogfx_path_iterator_next(&it, points);
        if(is_first_point) {
            bounds.x1 = bounds.x2 = points[0].x;
            bounds.y1 = bounds.y2 = points[0].y;
            is_first_point = false;
        }

        switch(command) {
            case PLUTOGFX_PATH_COMMAND_MOVE_TO:
            case PLUTOGFX_PATH_COMMAND_LINE_TO:
            case PLUTOGFX_PATH_COMMAND_CLOSE:
                extend_bounds(&bounds, &points[0]);
                current_point = points[0];
                break;
            case PLUTOGFX_PATH_COMMAND_CUBIC_TO: {
                if(tight) {
                    cubic_axis_bounds(current_point.x, points[0].x, points[1].x, points[2].x, &bounds.x1, &bounds.x2);
                    cubic_axis_bounds(current_point.y, points[0].y, points[1].y, points[2].y, &bounds.y1, &bounds.y2);
                } else {
                    extend_bounds(&bounds, &points[0]);
                    extend_bounds(&bounds, &points[1]);
                }

                extend_bounds(&bounds, &points[2]);
                current_point = points[2];
                break;
            }
        }
    }

    plutogfx_rect_init_extents(extents, bounds.x1, bounds.y1, bounds.x2, bounds.y2);
}

static float point_distance(const plutogfx_point_t* a, const plutogfx_point_t* b)
{
    return hypotf(b->x - a->x, b->y - a->y);
}

typedef struct {
    plutogfx_point_t p0;
    plutogfx_point_t p1;
    plutogfx_point_t p2;
    plutogfx_point_t p3;
} bezier_t;

static plutogfx_point_t mid_point(const plutogfx_point_t* a, const plutogfx_point_t* b)
{
    return PLUTOGFX_MAKE_POINT((a->x + b->x) * 0.5f, (a->y + b->y) * 0.5f);
}

static void split_bezier(const bezier_t* b, bezier_t* first, bezier_t* second)
{
    const plutogfx_point_t p12 = mid_point(&b->p1, &b->p2);
    first->p0 = b->p0;
    first->p1 = mid_point(&b->p0, &b->p1);
    first->p2 = mid_point(&first->p1, &p12);
    second->p3 = b->p3;
    second->p2 = mid_point(&b->p2, &b->p3);
    second->p1 = mid_point(&p12, &second->p2);
    first->p3 = second->p0 = mid_point(&first->p2, &second->p1);
}

static float bezier_length(const bezier_t* b, int depth)
{
    const float chord = point_distance(&b->p0, &b->p3);
    const float polygon = point_distance(&b->p0, &b->p1) + point_distance(&b->p1, &b->p2) + point_distance(&b->p2, &b->p3);
    if(polygon - chord <= 0.01f * polygon || depth == 16)
        return (2.f * chord + polygon) / 3.f;
    bezier_t first, second;
    split_bezier(b, &first, &second);
    return bezier_length(&first, depth + 1) + bezier_length(&second, depth + 1);
}

float plutogfx_path_length(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix)
{
    float length = 0.f;

    plutogfx_path_iterator_t it;
    plutogfx_path_iterator_init(&it, path, matrix);

    plutogfx_point_t current_point = {0, 0};
    plutogfx_point_t points[3];
    while(plutogfx_path_iterator_has_next(&it)) {
        switch(plutogfx_path_iterator_next(&it, points)) {
            case PLUTOGFX_PATH_COMMAND_MOVE_TO:
                current_point = points[0];
                break;
            case PLUTOGFX_PATH_COMMAND_LINE_TO:
            case PLUTOGFX_PATH_COMMAND_CLOSE:
                length += point_distance(&current_point, &points[0]);
                current_point = points[0];
                break;
            case PLUTOGFX_PATH_COMMAND_CUBIC_TO: {
                const bezier_t b = {current_point, points[0], points[1], points[2]};
                length += bezier_length(&b, 0);
                current_point = points[2];
                break;
            }
        }
    }

    return length;
}

typedef struct {
    float start;
    float length;
    bezier_t curve;
} measure_segment_t;

PLUTOGFX_ARRAY_TYPEDEF(measure_segment_t, measure_segment_array_t);

struct _plutogfx_path_measure {
    measure_segment_array_t segments;
    float length;
};

static bezier_t line_bezier(const plutogfx_point_t* p0, const plutogfx_point_t* p3)
{
    const float dx = (p3->x - p0->x) / 3.f;
    const float dy = (p3->y - p0->y) / 3.f;
    const bezier_t b = {
        *p0,
        PLUTOGFX_MAKE_POINT(p0->x + dx, p0->y + dy),
        PLUTOGFX_MAKE_POINT(p3->x - dx, p3->y - dy),
        *p3
    };

    return b;
}

static void measure_add_segment(plutogfx_path_measure_t* measure, const bezier_t* curve, float length)
{
    if(length == 0.f)
        return;
    measure_segment_t segment;
    segment.start = measure->length;
    segment.length = length;
    segment.curve = *curve;
    plutogfx_array_push(&measure->segments, segment);
    measure->length += length;
}

static void measure_add_cubic(plutogfx_path_measure_t* measure, const bezier_t* b, int depth)
{
    const float chord = point_distance(&b->p0, &b->p3);
    const float polygon = point_distance(&b->p0, &b->p1) + point_distance(&b->p1, &b->p2) + point_distance(&b->p2, &b->p3);
    if(polygon - chord <= 0.01f * polygon || depth == 16) {
        measure_add_segment(measure, b, (2.f * chord + polygon) / 3.f);
        return;
    }

    bezier_t first, second;
    split_bezier(b, &first, &second);
    measure_add_cubic(measure, &first, depth + 1);
    measure_add_cubic(measure, &second, depth + 1);
}

plutogfx_path_measure_t* plutogfx_path_measure_create(void)
{
    plutogfx_path_measure_t* measure = malloc(sizeof(plutogfx_path_measure_t));
    plutogfx_array_init(&measure->segments);
    measure->length = 0.f;
    return measure;
}

void plutogfx_path_measure_add_path(plutogfx_path_measure_t* measure,
    const plutogfx_path_t* path, const plutogfx_matrix_t* matrix)
{
    plutogfx_path_iterator_t it;
    plutogfx_path_iterator_init(&it, path, matrix);

    plutogfx_point_t current_point = {0, 0};
    plutogfx_point_t points[3];
    while(plutogfx_path_iterator_has_next(&it)) {
        switch(plutogfx_path_iterator_next(&it, points)) {
            case PLUTOGFX_PATH_COMMAND_MOVE_TO:
                current_point = points[0];
                break;
            case PLUTOGFX_PATH_COMMAND_LINE_TO:
            case PLUTOGFX_PATH_COMMAND_CLOSE: {
                const bezier_t line = line_bezier(&current_point, &points[0]);
                measure_add_segment(measure, &line, point_distance(&current_point, &points[0]));
                current_point = points[0];
                break;
            }

            case PLUTOGFX_PATH_COMMAND_CUBIC_TO: {
                const bezier_t b = {current_point, points[0], points[1], points[2]};
                measure_add_cubic(measure, &b, 0);
                current_point = points[2];
                break;
            }
        }
    }
}

float plutogfx_path_measure_get_length(const plutogfx_path_measure_t* measure)
{
    return measure->length;
}

static float cubic_derivative(float a, float b, float c, float d, float t)
{
    const float u = 1.f - t;
    return (3.f * u * u * (b - a))
        + (6.f * u * t * (c - b))
        + (3.f * t * t * (d - c));
}

bool plutogfx_path_measure_get_point(const plutogfx_path_measure_t* measure, float distance,
    plutogfx_point_t* point, float* angle)
{
    const measure_segment_array_t* segments = &measure->segments;
    if(segments->size == 0 || distance < 0.f || distance > measure->length)
        return false;
    int low = 0;
    int high = segments->size - 1;
    while(low < high) {
        const int middle = (low + high) / 2;
        const measure_segment_t* segment = &segments->data[middle];
        if(distance > segment->start + segment->length) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    const measure_segment_t* segment = &segments->data[low];
    const float t = plutogfx_minf((distance - segment->start) / segment->length, 1.f);
    const bezier_t* b = &segment->curve;
    point->x = cubic_value(b->p0.x, b->p1.x, b->p2.x, b->p3.x, t);
    point->y = cubic_value(b->p0.y, b->p1.y, b->p2.y, b->p3.y, t);
    float dx = cubic_derivative(b->p0.x, b->p1.x, b->p2.x, b->p3.x, t);
    float dy = cubic_derivative(b->p0.y, b->p1.y, b->p2.y, b->p3.y, t);
    if(dx == 0.f && dy == 0.f) {
        dx = b->p3.x - b->p0.x;
        dy = b->p3.y - b->p0.y;
    }

    if(angle)
        *angle = atan2f(dy, dx);
    return true;
}

void plutogfx_path_measure_reset(plutogfx_path_measure_t* measure)
{
    plutogfx_array_clear(&measure->segments);
    measure->length = 0.f;
}

void plutogfx_path_measure_destroy(plutogfx_path_measure_t* measure)
{
    if(measure == NULL)
        return;
    plutogfx_array_destroy(&measure->segments);
    free(measure);
}

static inline bool parse_arc_flag(const char** begin, const char* end, bool* flag)
{
    if(plutogfx_skip_delim(begin, end, '0'))
        *flag = 0;
    else if(plutogfx_skip_delim(begin, end, '1'))
        *flag = 1;
    else
        return false;
    plutogfx_skip_ws_or_comma(begin, end, NULL);
    return true;
}

static inline bool parse_path_coordinates(const char** begin, const char* end,
    float values[6], int offset, int count)
{
    for(int i = 0; i < count; i++) {
        if(!plutogfx_parse_number(begin, end, values + offset + i))
            return false;
        plutogfx_skip_ws_or_comma(begin, end, NULL);
    }

    return true;
}

bool plutogfx_path_parse(plutogfx_path_t* path, const char* data, int length)
{
    plutogfx_path_reset(path);
    if(length == -1)
        length = strlen(data);
    const char* it = data;
    const char* end = it + length;

    float values[6];
    bool flags[2];

    float start_x = 0;
    float start_y = 0;
    float current_x = 0;
    float current_y = 0;
    float last_control_x = 0;
    float last_control_y = 0;

    char command = 0;
    char last_command = 0;
    plutogfx_skip_ws(&it, end);
    while(it < end) {
        bool has_command = false;
        if(PLUTOGFX_IS_ALPHA(*it)) {
            command = *it++;
            has_command = true;
            plutogfx_skip_ws(&it, end);
        }

        if(!last_command && !(command == 'M' || command == 'm'))
            return false;
        if(command == 'M' || command == 'm') {
            if(!parse_path_coordinates(&it, end, values, 0, 2))
                return false;
            if(command == 'm') {
                values[0] += current_x;
                values[1] += current_y;
            }

            plutogfx_path_move_to(path, values[0], values[1]);
            current_x = start_x = values[0];
            current_y = start_y = values[1];
            command = command == 'm' ? 'l' : 'L';
        } else if(command == 'L' || command == 'l') {
            if(!parse_path_coordinates(&it, end, values, 0, 2))
                return false;
            if(command == 'l') {
                values[0] += current_x;
                values[1] += current_y;
            }

            plutogfx_path_line_to(path, values[0], values[1]);
            current_x = values[0];
            current_y = values[1];
        } else if(command == 'H' || command == 'h') {
            if(!parse_path_coordinates(&it, end, values, 0, 1))
                return false;
            if(command == 'h') {
                values[0] += current_x;
            }

            plutogfx_path_line_to(path, values[0], current_y);
            current_x = values[0];
        } else if(command == 'V' || command == 'v') {
            if(!parse_path_coordinates(&it, end, values, 1, 1))
                return false;
            if(command == 'v') {
                values[1] += current_y;
            }

            plutogfx_path_line_to(path, current_x, values[1]);
            current_y = values[1];
        } else if(command == 'Q' || command == 'q') {
            if(!parse_path_coordinates(&it, end, values, 0, 4))
                return false;
            if(command == 'q') {
                values[0] += current_x;
                values[1] += current_y;
                values[2] += current_x;
                values[3] += current_y;
            }

            plutogfx_path_quad_to(path, values[0], values[1], values[2], values[3]);
            last_control_x = values[0];
            last_control_y = values[1];
            current_x = values[2];
            current_y = values[3];
        } else if(command == 'C' || command == 'c') {
            if(!parse_path_coordinates(&it, end, values, 0, 6))
                return false;
            if(command == 'c') {
                values[0] += current_x;
                values[1] += current_y;
                values[2] += current_x;
                values[3] += current_y;
                values[4] += current_x;
                values[5] += current_y;
            }

            plutogfx_path_cubic_to(path, values[0], values[1], values[2],
                values[3], values[4], values[5]);
            last_control_x = values[2];
            last_control_y = values[3];
            current_x = values[4];
            current_y = values[5];
        } else if(command == 'T' || command == 't') {
            if(last_command != 'Q' && last_command != 'q'
                && last_command != 'T' && last_command != 't') {
                values[0] = current_x;
                values[1] = current_y;
            } else {
                values[0] = 2 * current_x - last_control_x;
                values[1] = 2 * current_y - last_control_y;
            }

            if(!parse_path_coordinates(&it, end, values, 2, 2))
                return false;
            if(command == 't') {
                values[2] += current_x;
                values[3] += current_y;
            }

            plutogfx_path_quad_to(path, values[0], values[1], values[2], values[3]);
            last_control_x = values[0];
            last_control_y = values[1];
            current_x = values[2];
            current_y = values[3];
        } else if(command == 'S' || command == 's') {
            if(last_command != 'C' && last_command != 'c'
                && last_command != 'S' && last_command != 's') {
                values[0] = current_x;
                values[1] = current_y;
            } else {
                values[0] = 2 * current_x - last_control_x;
                values[1] = 2 * current_y - last_control_y;
            }

            if(!parse_path_coordinates(&it, end, values, 2, 4))
                return false;
            if(command == 's') {
                values[2] += current_x;
                values[3] += current_y;
                values[4] += current_x;
                values[5] += current_y;
            }

            plutogfx_path_cubic_to(path, values[0], values[1], values[2],
                values[3], values[4], values[5]);
            last_control_x = values[2];
            last_control_y = values[3];
            current_x = values[4];
            current_y = values[5];
        } else if(command == 'A' || command == 'a') {
            if(!parse_path_coordinates(&it, end, values, 0, 3)
                || !parse_arc_flag(&it, end, &flags[0])
                || !parse_arc_flag(&it, end, &flags[1])
                || !parse_path_coordinates(&it, end, values, 3, 2)) {
                return false;
            }

            if(command == 'a') {
                values[3] += current_x;
                values[4] += current_y;
            }

            plutogfx_path_arc_to(path, values[0], values[1], PLUTOGFX_DEG2RAD(values[2]),
                flags[0], flags[1], values[3], values[4]);
            current_x = values[3];
            current_y = values[4];
        } else if(command == 'Z' || command == 'z') {
            if(!has_command)
                return false;
            plutogfx_path_close(path);
            current_x = start_x;
            current_y = start_y;
        } else {
            return false;
        }

        last_command = command;
    }

    return true;
}
