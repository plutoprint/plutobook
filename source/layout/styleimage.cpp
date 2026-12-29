/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "styleimage.h"
#include "graphicscontext.h"
#include "cssproperty.h"
#include "boxstyle.h"

#include <cmath>

namespace plutobook {

struct GradientStop {
    Color color;
    float position = 0.f;
    bool isAuto = false;
    bool isHint = false;
};

using GradientStops = std::vector<GradientStop>;

static uint8_t mixColorComponent(uint8_t a, uint8_t b, float t)
{
    return std::lround(a + (b - a) * t);
}

static Color mixColors(const Color& a, const Color& b, float t)
{
    const auto alpha = a.alpha() + (b.alpha() - a.alpha()) * t;
    const auto weight = alpha > 0.f ? b.alpha() * t / alpha : t;
    auto red = mixColorComponent(a.red(), b.red(), weight);
    auto green = mixColorComponent(a.green(), b.green(), weight);
    auto blue = mixColorComponent(a.blue(), b.blue(), weight);
    return Color(red, green, blue, mixColorComponent(a.alpha(), b.alpha(), t));
}

static void addBlendedStops(GradientStops& stops, const GradientStop& start, const GradientStop& end, float midpoint)
{
    auto startColor = start.color;
    auto endColor = end.color;
    if(!startColor.isVisible())
        startColor = endColor.colorWithAlpha(0.f);
    if(!endColor.isVisible()) {
        endColor = startColor.colorWithAlpha(0.f);
    }

    const auto length = end.position - start.position;
    if(stops.empty() || stops.back().color.value() != startColor.value())
        stops.push_back({startColor, start.position});
    if(midpoint <= 0.f) {
        stops.push_back({endColor, start.position});
    } else if(midpoint >= 1.f) {
        stops.push_back({startColor, end.position});
    } else if(midpoint != 0.5f || startColor.alpha() != endColor.alpha()) {
        constexpr auto kBlendCount = 16;
        const auto exponent = std::log(midpoint) / std::log(0.5f);
        for(int i = 1; i < kBlendCount; ++i) {
            const auto t = static_cast<float>(i) / kBlendCount;
            const auto position = start.position + length * std::pow(t, exponent);
            stops.push_back({mixColors(startColor, endColor, t), position});
        }
    }

    stops.push_back({endColor, end.position});
}

static GradientStops blendGradientStops(const GradientStops& stops)
{
    if(stops.size() == 1)
        return stops;
    GradientStops blendedStops;
    for(size_t i = 1; i < stops.size(); ++i) {
        const auto& start = stops[i - 1];
        if(!stops[i].isHint) {
            addBlendedStops(blendedStops, start, stops[i], 0.5f);
            continue;
        }

        const auto& end = stops[i + 1];
        const auto length = end.position - start.position;
        const auto midpoint = length > 0.f ? (stops[i].position - start.position) / length : 0.5f;
        addBlendedStops(blendedStops, start, end, midpoint);
        ++i;
    }

    return blendedStops;
}

static GradientStops repeatGradientStops(const GradientStops& stops, float length)
{
    constexpr auto kMaxRepeatCount = 1024;
    const auto start = stops.front().position;
    const auto period = stops.back().position - start;
    if(period * kMaxRepeatCount <= length) {
        const auto& color = stops.back().color;
        return {{color, 0.f}, {color, length}};
    }

    GradientStops repeatedStops;
    for(int i = -std::ceil(start / period); start + period * i < length; ++i) {
        for(const auto& stop : stops) {
            repeatedStops.push_back({stop.color, stop.position + period * i});
        }
    }

    return repeatedStops;
}

static GradientStops resolveGradientStops(const BoxStyle* style, const CSSGradientValue& value, float lineLength)
{
    GradientStops stops;
    for(const auto& item : to<CSSListValue>(*value.stops())) {
        auto& stop = stops.emplace_back();
        if(!is<CSSPairValue>(*item)) {
            stop.position = style->convertLengthOrPercent(*item, lineLength);
            stop.isHint = true;
            continue;
        }

        const auto& pair = to<CSSPairValue>(*item);
        auto position = style->convertLengthOrPercentOrAuto(*pair.second());
        stop.color = style->convertColor(*pair.first());
        stop.isAuto = position.isAuto();
        if(!stop.isAuto) {
            stop.position = position.calc(lineLength);
        }
    }

    if(stops.back().isAuto) {
        stops.back().position = lineLength;
        stops.back().isAuto = false;
    }

    size_t previous = 0;
    for(size_t i = 1; i < stops.size(); ++i) {
        if(stops[i].isAuto)
            continue;
        const auto start = stops[previous].position;
        const auto end = std::max(start, stops[i].position);
        const auto step = (end - start) / (i - previous);
        for(size_t j = previous + 1; j < i; ++j)
            stops[j].position = start + step * (j - previous);
        stops[i].position = end;
        previous = i;
    }

    return blendGradientStops(stops);
}

static std::vector<plutogfx_gradient_stop_t> buildGradientStops(const GradientStops& stops, float start, float end)
{
    std::vector<plutogfx_gradient_stop_t> gradientStops;
    for(const auto& stop : stops) {
        const auto offset = (stop.position - start) / (end - start);
        gradientStops.push_back({offset, stop.color.value()});
    }

    return gradientStops;
}

static void clipGradientStops(std::vector<plutogfx_gradient_stop_t>& stops)
{
    while(stops.size() > 1 && stops[1].offset <= 0.f)
        stops.erase(stops.begin());
    if(stops.size() > 1 && stops[0].offset < 0.f) {
        const auto t = stops[0].offset / (stops[0].offset - stops[1].offset);
        const auto color = mixColors(Color(stops[0].color), Color(stops[1].color), t);
        stops[0] = {0.f, color.value()};
    }
}

RefPtr<StyleGradientImage> StyleGradientImage::create(const BoxStyle* style, const CSSGradientValue& value)
{
    return adoptPtr(new (style->heap()) StyleGradientImage(style, value));
}

StyleGradientImage::~StyleGradientImage() = default;

StyleGradientImage::StyleGradientImage(const BoxStyle* style, const CSSGradientValue& value)
    : m_style(style), m_value(value)
{
}

void StyleGradientImage::draw(GraphicsContext& context, const Rect& dstRect, const Rect& srcRect)
{
    if(dstRect.isEmpty() || srcRect.isEmpty()) {
        return;
    }

    auto xScale = dstRect.w / srcRect.w;
    auto yScale = dstRect.h / srcRect.h;

    auto xOffset = dstRect.x - (srcRect.x * xScale);
    auto yOffset = dstRect.y - (srcRect.y * yScale);

    context.fillRect(dstRect, createShader({xScale, 0, 0, yScale, xOffset, yOffset}));
}

void StyleGradientImage::drawPattern(GraphicsContext& context, const Rect& destRect, const Size& scale, const Point& phase)
{
    assert(!destRect.isEmpty() && !scale.isEmpty());

    const Rect tileRect(m_size);
    auto tileCanvas = plutogfx_recording_canvas_create(&tileRect);
    GraphicsContext tileContext(tileCanvas);
    tileContext.fillRect(tileRect, createShader(Transform()));

    auto picture = plutogfx_recording_canvas_finish(tileCanvas);
    plutogfx_canvas_destroy(tileCanvas);

    const Transform matrix(scale.w, 0, 0, scale.h, phase.x, phase.y);
    context.fillRect(destRect, plutogfx_shader_create_for_picture(picture, PLUTOGFX_TILE_MODE_REPEAT, &matrix));
    plutogfx_picture_destroy(picture);
}

void StyleGradientImage::computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, float& intrinsicRatio)
{
    intrinsicWidth = 0;
    intrinsicHeight = 0;
    intrinsicRatio = 0;
}

Point StyleGradientImage::calculateLinearDirection() const
{
    const auto& geometry = *m_value->geometry();
    if(is<CSSAngleValue>(geometry)) {
        const auto angle = deg2rad(to<CSSAngleValue>(geometry).valueInDegrees());
        return Point(std::sin(angle), -std::cos(angle));
    }

    const auto& pair = to<CSSPairValue>(geometry);
    const auto& horizontal = to<CSSIdentValue>(*pair.first());
    const auto& vertical = to<CSSIdentValue>(*pair.second());

    Point direction;
    if(horizontal.value() == CSSValueID::Left) {
        direction.x = -m_size.h;
    } else if(horizontal.value() == CSSValueID::Right) {
        direction.x = m_size.h;
    }

    if(vertical.value() == CSSValueID::Top) {
        direction.y = -m_size.w;
    } else if(vertical.value() == CSSValueID::Bottom) {
        direction.y = m_size.w;
    }

    const auto length = std::hypot(direction.x, direction.y);
    if(length == 0.f)
        return Point(0, -1);
    return Point(direction.x / length, direction.y / length);
}

plutogfx_shader_t* StyleGradientImage::createLinearShader(const Transform& matrix) const
{
    const auto lineDirection = calculateLinearDirection();
    const auto lineLength = std::abs(m_size.w * lineDirection.x) + std::abs(m_size.h * lineDirection.y);

    auto stops = resolveGradientStops(m_style.get(), *m_value, lineLength);
    if(m_value->id() == CSSFunctionID::RepeatingLinearGradient) {
        stops = repeatGradientStops(stops, lineLength);
    }

    const auto start = std::min(stops.front().position, 0.f);
    const auto end = std::max(stops.back().position, lineLength);

    const auto gradientStops = buildGradientStops(stops, start, end);

    const auto x = (m_size.w - lineLength * lineDirection.x) / 2.f;
    const auto y = (m_size.h - lineLength * lineDirection.y) / 2.f;
    const auto x1 = x + start * lineDirection.x;
    const auto y1 = y + start * lineDirection.y;
    const auto x2 = x + end * lineDirection.x;
    const auto y2 = y + end * lineDirection.y;

    return plutogfx_shader_create_linear_gradient(x1, y1, x2, y2,
        gradientStops.data(), gradientStops.size(), PLUTOGFX_SPREAD_METHOD_PAD, &matrix);
}

Size StyleGradientImage::calculateRadialRadius(const Point& center) const
{
    const auto& geometry = to<CSSListValue>(*m_value->geometry());
    const auto& shape = to<CSSIdentValue>(*geometry.at(0));
    const auto& size = *geometry.at(1);
    if(is<CSSPairValue>(size)) {
        assert(shape.value() == CSSValueID::Ellipse);
        const auto& pair = to<CSSPairValue>(size);
        auto width = m_style->convertLengthOrPercent(*pair.first(), m_size.w);
        auto height = m_style->convertLengthOrPercent(*pair.second(), m_size.h);
        return Size(width, height);
    }

    if(!is<CSSIdentValue>(size)) {
        assert(shape.value() == CSSValueID::Circle);
        auto radius = m_style->convertLengthValue(size);
        return Size(radius, radius);
    }

    const auto& extent = to<CSSIdentValue>(size);

    const auto isCorner = extent.value() == CSSValueID::ClosestCorner || extent.value() == CSSValueID::FarthestCorner;
    const auto isClosest = extent.value() == CSSValueID::ClosestCorner || extent.value() == CSSValueID::ClosestSide;

    const auto left = std::abs(center.x);
    const auto right = std::abs(m_size.w - center.x);
    const auto top = std::abs(center.y);
    const auto bottom = std::abs(m_size.h - center.y);

    const auto width = isClosest ? std::min(left, right) : std::max(left, right);
    const auto height = isClosest ? std::min(top, bottom) : std::max(top, bottom);

    if(shape.value() == CSSValueID::Circle) {
        float radius;
        if(isCorner)
            radius = std::hypot(width, height);
        else if(isClosest)
            radius = std::min(width, height);
        else
            radius = std::max(width, height);
        return Size(radius, radius);
    }

    assert(shape.value() == CSSValueID::Ellipse);
    const auto scale = isCorner ? kSqrt2 : 1.f;
    return Size(width * scale, height * scale);
}

plutogfx_shader_t* StyleGradientImage::createRadialShader(const Transform& matrix) const
{
    const auto& geometry = to<CSSListValue>(*m_value->geometry());
    const auto& position = *geometry.at(2);

    const auto center = m_style->convertPositionCoordinate(position, m_size.w, m_size.h);
    const auto radius = calculateRadialRadius(center);
    if(radius.isEmpty()) {
        const auto& stops = to<CSSListValue>(*m_value->stops());
        const auto& lastStop = to<CSSPairValue>(*stops.back());
        return plutogfx_shader_create_color(m_style->convertColor(*lastStop.first()).value());
    }

    auto stops = resolveGradientStops(m_style.get(), *m_value, radius.w);
    if(m_value->id() == CSSFunctionID::RepeatingRadialGradient) {
        const auto width = std::max(center.x, m_size.w - center.x);
        const auto height = std::max(center.y, m_size.h - center.y);
        stops = repeatGradientStops(stops, std::hypot(width, height * radius.w / radius.h));
    }

    const auto end = std::max(stops.back().position, radius.w);

    auto gradientStops = buildGradientStops(stops, 0.f, end);
    clipGradientStops(gradientStops);

    Transform transform(1, 0, 0, radius.h / radius.w, center.x, center.y);
    transform.postMultiply(matrix);

    return plutogfx_shader_create_radial_gradient(0, 0, end, 0, 0,
        gradientStops.data(), gradientStops.size(), PLUTOGFX_SPREAD_METHOD_PAD, &transform);
}

plutogfx_shader_t* StyleGradientImage::createShader(const Transform& matrix) const
{
    switch(m_value->id()) {
    case CSSFunctionID::RadialGradient:
    case CSSFunctionID::RepeatingRadialGradient:
        return createRadialShader(matrix);
    default:
        return createLinearShader(matrix);
    }
}

} // namespace plutobook
