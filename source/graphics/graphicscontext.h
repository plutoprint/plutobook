/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_GRAPHICSCONTEXT_H
#define PLUTOBOOK_GRAPHICSCONTEXT_H

#include "plutogfx.h"

#include <string_view>
#include <vector>

namespace plutobook {

enum class BlendMode : uint8_t {
    Normal = PLUTOGFX_BLEND_MODE_NORMAL,
    Multiply = PLUTOGFX_BLEND_MODE_MULTIPLY,
    Screen = PLUTOGFX_BLEND_MODE_SCREEN,
    Overlay = PLUTOGFX_BLEND_MODE_OVERLAY,
    Darken = PLUTOGFX_BLEND_MODE_DARKEN,
    Lighten = PLUTOGFX_BLEND_MODE_LIGHTEN,
    ColorDodge = PLUTOGFX_BLEND_MODE_COLOR_DODGE,
    ColorBurn = PLUTOGFX_BLEND_MODE_COLOR_BURN,
    HardLight = PLUTOGFX_BLEND_MODE_HARD_LIGHT,
    SoftLight = PLUTOGFX_BLEND_MODE_SOFT_LIGHT,
    Difference = PLUTOGFX_BLEND_MODE_DIFFERENCE,
    Exclusion = PLUTOGFX_BLEND_MODE_EXCLUSION,
    Hue = PLUTOGFX_BLEND_MODE_HUE,
    Saturation = PLUTOGFX_BLEND_MODE_SATURATION,
    Color = PLUTOGFX_BLEND_MODE_COLOR,
    Luminosity = PLUTOGFX_BLEND_MODE_LUMINOSITY
};

enum class MaskType : uint8_t {
    Alpha = PLUTOGFX_MASK_TYPE_ALPHA,
    Luminance = PLUTOGFX_MASK_TYPE_LUMINANCE
};

enum class FillRule : uint8_t {
    NonZero = PLUTOGFX_FILL_RULE_NON_ZERO,
    EvenOdd = PLUTOGFX_FILL_RULE_EVEN_ODD
};

enum class LineCap : uint8_t {
    Butt = PLUTOGFX_LINE_CAP_BUTT,
    Round = PLUTOGFX_LINE_CAP_ROUND,
    Square = PLUTOGFX_LINE_CAP_SQUARE
};

enum class LineJoin : uint8_t {
    Miter = PLUTOGFX_LINE_JOIN_MITER,
    Round = PLUTOGFX_LINE_JOIN_ROUND,
    Bevel = PLUTOGFX_LINE_JOIN_BEVEL
};

enum class SpreadMethod : uint8_t {
    Pad = PLUTOGFX_SPREAD_METHOD_PAD,
    Reflect = PLUTOGFX_SPREAD_METHOD_REFLECT,
    Repeat = PLUTOGFX_SPREAD_METHOD_REPEAT
};

using DashArray = std::vector<float>;

class StrokeData {
public:
    explicit StrokeData(float lineWidth = 1.f);

    void setLineWidth(float lineWidth) { m_data.line_width = lineWidth; }
    float lineWidth() const { return m_data.line_width; }

    void setMiterLimit(float miterLimit) { m_data.miter_limit = miterLimit; }
    float miterLimit() const { return m_data.miter_limit; }

    void setDashOffset(float dashOffset) { m_data.dash_offset = dashOffset; }
    float dashOffset() const { return m_data.dash_offset; }

    void setDashArray(DashArray dashArray) { m_dashArray = std::move(dashArray); }
    const DashArray& dashArray() const { return m_dashArray; }

    void setLineCap(LineCap lineCap) { m_data.line_cap = static_cast<plutogfx_line_cap_t>(lineCap); }
    LineCap lineCap() const { return static_cast<LineCap>(m_data.line_cap); }

    void setLineJoin(LineJoin lineJoin) { m_data.line_join = static_cast<plutogfx_line_join_t>(lineJoin); }
    LineJoin lineJoin() const { return static_cast<LineJoin>(m_data.line_join); }

    const plutogfx_stroke_data_t* get() const {
        m_data.dash_array = m_dashArray.data();
        m_data.dash_count = static_cast<int>(m_dashArray.size());
        return &m_data;
    }

private:
    mutable plutogfx_stroke_data_t m_data;
    DashArray m_dashArray;
};

inline StrokeData::StrokeData(float lineWidth)
{
    m_data.line_width = lineWidth;
    m_data.line_cap = PLUTOGFX_LINE_CAP_BUTT;
    m_data.line_join = PLUTOGFX_LINE_JOIN_MITER;
    m_data.miter_limit = 10.f;
    m_data.dash_array = nullptr;
    m_data.dash_count = 0;
    m_data.dash_offset = 0.f;
}

class Color;

class Paint {
public:
    Paint(const Color& color, float opacity = 1.f, BlendMode blendMode = BlendMode::Normal);
    Paint(plutogfx_shader_t* shader, float opacity = 1.f, BlendMode blendMode = BlendMode::Normal);

    Paint(const Paint& paint);
    Paint(Paint&& paint);
    ~Paint();

    Paint& operator=(const Paint& paint);
    Paint& operator=(Paint&& paint);

    const plutogfx_paint_t* get() const { return &m_paint; }

private:
    plutogfx_paint_t m_paint;
};

class Transform;
class Rect;
class RoundedRect;
class Path;
class Point;

class GraphicsContext {
public:
    explicit GraphicsContext(plutogfx_canvas_t* canvas);
    GraphicsContext(const GraphicsContext&) = delete;
    GraphicsContext& operator=(const GraphicsContext&) = delete;

    void translate(float tx, float ty);
    void scale(float sx, float sy);
    void rotate(float angle);

    Transform getTransform() const;
    void addTransform(const Transform& transform);
    void setTransform(const Transform& transform);
    void resetTransform();

    void fillRect(const Rect& rect, const Paint& paint);
    void fillRoundedRect(const RoundedRect& rrect, const Paint& paint);
    void fillPath(const Path& path, FillRule fillRule, const Paint& paint);

    void strokeRect(const Rect& rect, const StrokeData& strokeData, const Paint& paint);
    void strokeRoundedRect(const RoundedRect& rrect, const StrokeData& strokeData, const Paint& paint);
    void strokePath(const Path& path, const StrokeData& strokeData, const Paint& paint);

    void clipRect(const Rect& rect);
    void clipRoundedRect(const RoundedRect& rrect);
    void clipPath(const Path& path, FillRule clipRule);

    void clipOutRect(const Rect& rect);
    void clipOutRoundedRect(const RoundedRect& rrect);
    void clipOutPath(const Path& path);

    void save();
    void restore();

    void pushLayer();
    void popLayer(float opacity = 1.f, BlendMode blendMode = BlendMode::Normal,
        plutogfx_picture_t* mask = nullptr, MaskType maskType = MaskType::Alpha);

    void addLink(std::string_view url, const Rect& rect);
    void addDest(std::string_view name, const Point& location);
    void addBookmark(std::string_view title, int level, bool open, int order, const Point& location);

    plutogfx_canvas_t* canvas() const { return m_canvas; }

private:
    plutogfx_canvas_t* m_canvas;
};

} // namespace plutobook

#endif // PLUTOBOOK_GRAPHICSCONTEXT_H
