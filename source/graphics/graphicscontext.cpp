/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "graphicscontext.h"
#include "geometry.h"
#include "color.h"

#include <cmath>
#include <string>

namespace plutobook {

StrokeData::StrokeData(float lineWidth)
{
    m_data.line_width = lineWidth;
    m_data.line_cap = PLUTOGFX_LINE_CAP_BUTT;
    m_data.line_join = PLUTOGFX_LINE_JOIN_MITER;
    m_data.miter_limit = 10.f;
    m_data.dash_array = nullptr;
    m_data.dash_count = 0;
    m_data.dash_offset = 0.f;
}

StrokeData::StrokeData(const StrokeData& strokeData)
    : m_data(strokeData.m_data)
    , m_dashArray(strokeData.m_dashArray)
{
    m_data.dash_array = m_dashArray.data();
}

StrokeData& StrokeData::operator=(const StrokeData& strokeData)
{
    m_data = strokeData.m_data;
    m_dashArray = strokeData.m_dashArray;
    m_data.dash_array = m_dashArray.data();
    return *this;
}

void StrokeData::setDashArray(DashArray dashArray)
{
    m_dashArray = std::move(dashArray);
    m_data.dash_array = m_dashArray.data();
    m_data.dash_count = static_cast<int>(m_dashArray.size());
}

Paint::Paint()
{
    m_paint.color = PLUTOGFX_BLACK_COLOR;
    m_paint.shader = NULL;
    m_paint.opacity = 1.f;
    m_paint.blend_mode = PLUTOGFX_BLEND_MODE_NORMAL;
}

Paint::Paint(const Color& color, float opacity, BlendMode blendMode)
{
    m_paint.color = color.value();
    m_paint.shader = nullptr;
    m_paint.opacity = opacity;
    m_paint.blend_mode = static_cast<plutogfx_blend_mode_t>(blendMode);
}

Paint::Paint(plutogfx_shader_t* shader, float opacity, BlendMode blendMode)
{
    m_paint.color = PLUTOGFX_BLACK_COLOR;
    m_paint.shader = shader;
    m_paint.opacity = opacity;
    m_paint.blend_mode = static_cast<plutogfx_blend_mode_t>(blendMode);
}

Paint::Paint(const Paint& paint)
    : m_paint(paint.m_paint)
{
    plutogfx_shader_reference(m_paint.shader);
}

Paint::Paint(Paint&& paint)
    : m_paint(paint.m_paint)
{
    paint.m_paint.shader = nullptr;
}

Paint::~Paint()
{
    plutogfx_shader_destroy(m_paint.shader);
}

Paint& Paint::operator=(const Paint& paint)
{
    plutogfx_shader_reference(paint.m_paint.shader);
    plutogfx_shader_destroy(m_paint.shader);
    m_paint = paint.m_paint;
    return *this;
}

Paint& Paint::operator=(Paint&& paint)
{
    std::swap(m_paint, paint.m_paint);
    return *this;
}

GraphicsContext::GraphicsContext(plutogfx_canvas_t* canvas)
    : m_canvas(canvas)
{
}

void GraphicsContext::translate(float tx, float ty)
{
    plutogfx_canvas_translate(m_canvas, tx, ty);
}

void GraphicsContext::scale(float sx, float sy)
{
    plutogfx_canvas_scale(m_canvas, sx, sy);
}

void GraphicsContext::rotate(float angle)
{
    plutogfx_canvas_rotate(m_canvas, deg2rad(angle));
}

Transform GraphicsContext::getTransform() const
{
    Transform transform;
    plutogfx_canvas_get_matrix(m_canvas, &transform);
    return transform;
}

void GraphicsContext::addTransform(const Transform& transform)
{
    plutogfx_canvas_transform(m_canvas, &transform);
}

void GraphicsContext::setTransform(const Transform& transform)
{
    plutogfx_canvas_set_matrix(m_canvas, &transform);
}

void GraphicsContext::resetTransform()
{
    plutogfx_canvas_reset_matrix(m_canvas);
}

void GraphicsContext::fillRect(const Rect& rect, const Paint& paint)
{
    plutogfx_canvas_draw_rect(m_canvas, &rect, nullptr, paint.get());
}

void GraphicsContext::fillRoundedRect(const RoundedRect& rrect, const Paint& paint)
{
    if(!rrect.isRounded()) {
        fillRect(rrect.rect(), paint);
        return;
    }

    Path path;
    path.addRoundedRect(rrect);
    fillPath(path, FillRule::NonZero, paint);
}

void GraphicsContext::fillPath(const Path& path, FillRule fillRule, const Paint& paint)
{
    plutogfx_canvas_draw_path(m_canvas, path.get(), static_cast<plutogfx_fill_rule_t>(fillRule), nullptr, paint.get());
}

void GraphicsContext::strokeRect(const Rect& rect, const StrokeData& strokeData, const Paint& paint)
{
    plutogfx_canvas_draw_rect(m_canvas, &rect, strokeData.get(), paint.get());
}

void GraphicsContext::strokeRoundedRect(const RoundedRect& rrect, const StrokeData& strokeData, const Paint& paint)
{
    if(!rrect.isRounded()) {
        strokeRect(rrect.rect(), strokeData, paint);
        return;
    }

    Path path;
    path.addRoundedRect(rrect);
    strokePath(path, strokeData, paint);
}

void GraphicsContext::strokePath(const Path& path, const StrokeData& strokeData, const Paint& paint)
{
    plutogfx_canvas_draw_path(m_canvas, path.get(), PLUTOGFX_FILL_RULE_NON_ZERO, strokeData.get(), paint.get());
}

void GraphicsContext::clipRect(const Rect& rect)
{
    plutogfx_canvas_clip_rect(m_canvas, &rect);
}

void GraphicsContext::clipRoundedRect(const RoundedRect& rrect)
{
    if(!rrect.isRounded()) {
        clipRect(rrect.rect());
        return;
    }

    Path path;
    path.addRoundedRect(rrect);
    clipPath(path, FillRule::NonZero);
}

void GraphicsContext::clipPath(const Path& path, FillRule clipRule)
{
    plutogfx_canvas_clip_path(m_canvas, path.get(), static_cast<plutogfx_fill_rule_t>(clipRule));
}

void GraphicsContext::clipOutRect(const Rect& rect)
{
    Path path;
    path.addRect(rect);
    clipOutPath(path);
}

void GraphicsContext::clipOutRoundedRect(const RoundedRect& rrect)
{
    Path path;
    path.addRoundedRect(rrect);
    clipOutPath(path);
}

void GraphicsContext::clipOutPath(const Path& path)
{
    plutogfx_rect_t extents;
    plutogfx_canvas_get_clip_extents(m_canvas, &extents);

    plutogfx_matrix_t matrix;
    plutogfx_canvas_get_matrix(m_canvas, &matrix);
    plutogfx_matrix_invert(&matrix, &matrix);
    plutogfx_matrix_map_rect(&matrix, &extents, &extents);

    auto clip = plutogfx_path_create();
    plutogfx_path_add_rect(clip, extents.x, extents.y, extents.w, extents.h);
    plutogfx_path_add_path(clip, path.get(), nullptr);
    plutogfx_canvas_clip_path(m_canvas, clip, PLUTOGFX_FILL_RULE_EVEN_ODD);
    plutogfx_path_destroy(clip);
}

void GraphicsContext::save()
{
    plutogfx_canvas_save(m_canvas);
}

void GraphicsContext::restore()
{
    plutogfx_canvas_restore(m_canvas);
}

void GraphicsContext::pushLayer()
{
    plutogfx_canvas_push_layer(m_canvas, nullptr);
}

void GraphicsContext::popLayer(float opacity, BlendMode blendMode, plutogfx_picture_t* mask, MaskType maskType)
{
    plutogfx_composite_t composite;
    composite.opacity = opacity;
    composite.blend_mode = static_cast<plutogfx_blend_mode_t>(blendMode);
    composite.mask = mask;
    composite.mask_type = static_cast<plutogfx_mask_type_t>(maskType);
    composite.op = PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER;
    plutogfx_canvas_pop_layer(m_canvas, &composite);
}

void GraphicsContext::addLink(std::string_view url, const Rect& rect)
{
    if(!url.empty() && plutogfx_canvas_get_type(m_canvas) == PLUTOGFX_CANVAS_TYPE_PDF) {
        plutogfx_pdf_canvas_add_link(m_canvas, std::string(url).data(), &rect);
    }
}

void GraphicsContext::addDest(std::string_view name, const Point& location)
{
    if(!name.empty() && plutogfx_canvas_get_type(m_canvas) == PLUTOGFX_CANVAS_TYPE_PDF) {
        plutogfx_pdf_canvas_add_dest(m_canvas, std::string(name).data(), &location);
    }
}

void GraphicsContext::addBookmark(std::string_view title, int level, bool open, int order, const Point& location)
{
    if(!title.empty() && plutogfx_canvas_get_type(m_canvas) == PLUTOGFX_CANVAS_TYPE_PDF) {
        plutogfx_pdf_canvas_add_bookmark(m_canvas, std::string(title).data(), level, open, order, &location);
    }
}

} // namespace plutobook
