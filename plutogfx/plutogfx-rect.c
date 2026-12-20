#include "plutogfx.h"

void plutogfx_rect_init(plutogfx_rect_t* rect, float x, float y, float w, float h)
{
    rect->x = x; rect->y = y;
    rect->w = w; rect->h = h;
}

void plutogfx_rect_init_empty(plutogfx_rect_t* rect)
{
    plutogfx_rect_init(rect, 0, 0, 0, 0);
}

void plutogfx_rect_init_size(plutogfx_rect_t* rect, float w, float h)
{
    plutogfx_rect_init(rect, 0, 0, w, h);
}

void plutogfx_rect_init_extents(plutogfx_rect_t* rect, float l, float t, float r, float b)
{
    plutogfx_rect_init(rect, l, t, r - l, b - t);
}

void plutogfx_rect_intersect(plutogfx_rect_t* rect,
    const plutogfx_rect_t* left, const plutogfx_rect_t* right)
{
    float l = plutogfx_maxf(left->x, right->x);
    float t = plutogfx_maxf(left->y, right->y);
    float r = plutogfx_minf(left->x + left->w, right->x + right->w);
    float b = plutogfx_minf(left->y + left->h, right->y + right->h);

    if(l < r && t < b) {
        plutogfx_rect_init_extents(rect, l, t, r, b);
    } else {
        plutogfx_rect_init_empty(rect);
    }
}

void plutogfx_rect_unite(plutogfx_rect_t* rect,
    const plutogfx_rect_t* left, const plutogfx_rect_t* right)
{
    float l = plutogfx_minf(left->x, right->x);
    float t = plutogfx_minf(left->y, right->y);
    float r = plutogfx_maxf(left->x + left->w, right->x + right->w);
    float b = plutogfx_maxf(left->y + left->h, right->y + right->h);

    plutogfx_rect_init_extents(rect, l, t, r, b);
}
