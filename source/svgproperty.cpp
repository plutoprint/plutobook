/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "svgproperty.h"
#include "svgdocument.h"
#include "stringutils.h"
#include "boxstyle.h"

#include <cmath>

namespace plutobook {

constexpr void skipLeadingSpaces(std::string_view& input)
{
    while(!input.empty() && isSpace(input.front())) {
        input.remove_prefix(1);
    }
}

constexpr void skipTrailingSpaces(std::string_view& input)
{
    while(!input.empty() && isSpace(input.back())) {
        input.remove_suffix(1);
    }
}

constexpr void skipLeadingAndTrailingSpaces(std::string_view& input)
{
    skipLeadingSpaces(input);
    skipTrailingSpaces(input);
}

constexpr bool skipOptionalSpaces(std::string_view& input)
{
    while(!input.empty() && isSpace(input.front()))
        input.remove_prefix(1);
    return !input.empty();
}

constexpr bool skipOptionalSpacesOrDelimiter(std::string_view& input, char delimiter)
{
    if(!input.empty() && !isSpace(input.front()) && delimiter != input.front())
        return false;
    if(skipOptionalSpaces(input)) {
        if(delimiter == input.front()) {
            input.remove_prefix(1);
            skipOptionalSpaces(input);
        }
    }

    return !input.empty();
}

constexpr bool skipOptionalSpacesOrComma(std::string_view& input)
{
    return skipOptionalSpacesOrDelimiter(input, ',');
}

constexpr bool skipString(std::string_view& input, std::string_view value)
{
    if(input.size() >= value.size() && value == input.substr(0, value.size())) {
        input.remove_prefix(value.size());
        return true;
    }

    return false;
}

static bool parseNumber(std::string_view& input, float& output)
{
    constexpr auto maxValue = std::numeric_limits<float>::max();

    float integer = 0;
    float fraction = 0;
    float exponent = 0;
    int sign = 1;

    if(!input.empty() && input.front() == '+') {
        input.remove_prefix(1);
    } else if(!input.empty() && input.front() == '-') {
        input.remove_prefix(1);
        sign = -1;
    }

    if(input.empty() || (!isDigit(input.front()) && input.front() != '.'))
        return false;
    if(isDigit(input.front())) {
        do {
            integer = 10.f * integer + (input.front() - '0');
            input.remove_prefix(1);
        } while(!input.empty() && isDigit(input.front()));
        if(integer > maxValue) {
            return false;
        }
    }

    if(!input.empty() && input.front() == '.') {
        input.remove_prefix(1);
        if(input.empty() || !isDigit(input.front()))
            return false;
        float scale = 1.f;
        do {
            scale *= 0.1f;
            fraction += scale * (input.front() - '0');
            input.remove_prefix(1);
        } while(!input.empty() && isDigit(input.front()));
    }

    if(input.size() > 1 && (input[0] == 'e' || input[0] == 'E')
        && (input[1] != 'x' && input[1] != 'm'))
    {
        input.remove_prefix(1);
        bool exponentIsNegative = false;
        if(!input.empty() && input.front() == '+')
            input.remove_prefix(1);
        else if(!input.empty() && input.front() == '-') {
            input.remove_prefix(1);
            exponentIsNegative = true;
        }

        if(input.empty() || !isDigit(input.front()))
            return false;
        do {
            exponent = 10.f * exponent + (input.front() - '0');
            input.remove_prefix(1);
        } while(!input.empty() && isDigit(input.front()));
        if(exponentIsNegative)
            exponent = -exponent;
        if(exponent > std::numeric_limits<float>::max_exponent10) {
            return false;
        }
    }

    output = sign * (integer + fraction);
    if(exponent)
        output *= std::pow(10.f, exponent);
    return output >= -maxValue && output <= maxValue;
}

bool SVGString::parse(std::string_view input)
{
    skipLeadingAndTrailingSpaces(input);
    m_value.assign(input);
    return true;
}

bool SVGEnumerationBase::parse(std::string_view input)
{
    skipLeadingAndTrailingSpaces(input);
    for(const auto& entry : m_entries) {
        if(input == entry.second) {
            m_value = entry.first;
            return true;
        }
    }

    return false;
}

template<>
const SVGEnumerationEntries& getEnumerationEntries<SVGUnitsType>()
{
    static const SVGEnumerationEntries entries = {
        {SVGUnitsTypeUserSpaceOnUse, "userSpaceOnUse"},
        {SVGUnitsTypeObjectBoundingBox, "objectBoundingBox"}
    };

    return entries;
}

template<>
const SVGEnumerationEntries& getEnumerationEntries<SVGMarkerUnitsType>()
{
    static const SVGEnumerationEntries entries = {
        {SVGMarkerUnitsTypeUserSpaceOnUse, "userSpaceOnUse"},
        {SVGMarkerUnitsTypeStrokeWidth, "strokeWidth"}
    };

    return entries;
}

template<>
const SVGEnumerationEntries& getEnumerationEntries<SVGSpreadMethodType>()
{
    static const SVGEnumerationEntries entries = {
        {SVGSpreadMethodTypePad, "pad"},
        {SVGSpreadMethodTypeReflect, "reflect"},
        {SVGSpreadMethodTypeRepeat, "repeat"}
    };

    return entries;
}

template<>
const SVGEnumerationEntries& getEnumerationEntries<SVGLengthAdjustType>()
{
    static const SVGEnumerationEntries entries = {
        {SVGLengthAdjustSpacing, "spacing"},
        {SVGLengthAdjustSpacingAndGlyphs, "spacingAndGlyphs"}
    };

    return entries;
}

bool SVGAngle::parse(std::string_view input)
{
    skipLeadingAndTrailingSpaces(input);
    if(input == "auto") {
        m_value = 0.f;
        m_orientType = OrientType::Auto;
        return true;
    }

    if(input == "auto-start-reverse") {
        m_value = 0.f;
        m_orientType = OrientType::AutoStartReverse;
        return true;
    }

    float value = 0.f;
    if(!parseNumber(input, value))
        return false;
    if(!input.empty()) {
        if(input == "rad")
            value *= 180.f / kPi;
        else if(input == "grad")
            value *= 360.f / 400.f;
        else if(input == "turn")
            value *= 360.f;
        else if(input != "deg") {
            return false;
        }
    }

    m_value = value;
    m_orientType = OrientType::Angle;
    return true;
}

bool SVGLength::parse(std::string_view input)
{
    float value = 0.f;
    skipLeadingAndTrailingSpaces(input);
    if(!parseNumber(input, value))
        return false;
    if(value < 0.f && m_negativeMode == SVGLengthNegativeValuesMode::Forbid)
        return false;
    if(input.empty()) {
        m_value = value;
        m_type = SVGLengthType::Number;
        return true;
    }

    static const struct {
        std::string_view name;
        SVGLengthType type;
    } entries[] = {
        {"%", SVGLengthType::Percentage},
        {"em", SVGLengthType::Ems},
        {"ex", SVGLengthType::Exs},
        {"px", SVGLengthType::Pixels},
        {"cm", SVGLengthType::Centimeters},
        {"mm", SVGLengthType::Millimeters},
        {"in", SVGLengthType::Inches},
        {"pt", SVGLengthType::Points},
        {"pc", SVGLengthType::Picas}
    };

    for(const auto& entry : entries) {
        if(input == entry.name) {
            m_value = value;
            m_type = entry.type;
            return true;
        }
    }

    return false;
}

static const BoxStyle* styleForLengthResolving(const Element* element)
{
    const ContainerNode* current = element;
    while(current) {
        if(auto style = current->style())
            return style;
        current = current->parentNode();
    }

    return nullptr;
}

float SVGLengthContext::valueForLength(const SVGLength& length) const
{
    if(length.type() == SVGLengthType::Percentage) {
        return valueForPercentage(length.value(), length.direction());
    }

    constexpr auto dpi = 96.f;
    switch(length.type()) {
    case SVGLengthType::Number:
    case SVGLengthType::Pixels:
        return length.value();
    case SVGLengthType::Centimeters:
        return length.value() * dpi / 2.54f;
    case SVGLengthType::Millimeters:
        return length.value() * dpi / 25.4f;
    case SVGLengthType::Inches:
        return length.value() * dpi;
    case SVGLengthType::Points:
        return length.value() * dpi / 72.f;
    case SVGLengthType::Picas:
        return length.value() * dpi / 6.f;
    default:
        break;
    }

    if(auto style = styleForLengthResolving(m_element)) {
        switch(length.type()) {
        case SVGLengthType::Ems:
            return length.value() * style->fontSize();
        case SVGLengthType::Exs:
            return length.value() * style->exFontSize();
        default:
            assert(false);
        }
    }

    return 0.f;
}

float SVGLengthContext::valueForLength(const Length& length, SVGLengthDirection direction) const
{
    if(length.isPercent()) {
        return valueForPercentage(length.value(), direction);
    }

    assert(length.isFixed());
    return length.value();
}

float SVGLengthContext::valueForPercentage(float value, SVGLengthDirection direction) const
{
    if(m_unitType == SVGUnitsTypeUserSpaceOnUse)
        return value * viewportDimension(direction) / 100.f;
    return value / 100.f;
}

float SVGLengthContext::viewportDimension(SVGLengthDirection direction) const
{
    auto viewportSize = m_element->currentViewportSize();
    switch(direction) {
    case SVGLengthDirection::Horizontal:
        return viewportSize.w;
    case SVGLengthDirection::Vertical:
        return viewportSize.h;
    default:
        return std::hypot(viewportSize.w, viewportSize.h) / kSqrt2;
    }
}

bool SVGLengthList::parse(std::string_view input)
{
    m_values.clear();
    skipLeadingSpaces(input);
    while(!input.empty()) {
        size_t count = 0;
        while(count < input.length() && input[count] != ',' && !isSpace(input[count]))
            ++count;
        if(count == 0)
            break;
        SVGLength value(m_direction, m_negativeMode);
        if(!value.parse(input.substr(0, count)))
            return false;
        input.remove_prefix(count);
        skipOptionalSpacesOrComma(input);
        m_values.push_back(value);
    }

    return true;
}

bool SVGNumber::parse(std::string_view input)
{
    float value = 0.f;
    skipLeadingAndTrailingSpaces(input);
    if(!parseNumber(input, value))
        return false;
    if(!input.empty())
        return false;
    m_value = value;
    return true;
}

bool SVGNumberPercentage::parse(std::string_view input)
{
    float value = 0.f;
    skipLeadingAndTrailingSpaces(input);
    if(!parseNumber(input, value))
        return false;
    if(!input.empty() && input.front() == '%') {
        value /= 100.f;
        input.remove_prefix(1);
    }

    if(!input.empty())
        return false;
    m_value = value;
    return true;
}

bool SVGNumberList::parse(std::string_view input)
{
    m_values.clear();
    skipLeadingSpaces(input);
    while(!input.empty()) {
        float value = 0.f;
        if(!parseNumber(input, value))
            return false;
        skipOptionalSpacesOrComma(input);
        m_values.push_back(value);
    }

    return true;
}

bool SVGPath::parse(std::string_view input)
{
    return m_value.parse(input.data(), input.length());
}

bool SVGPoint::parse(std::string_view input)
{
    Point value;
    skipLeadingAndTrailingSpaces(input);
    if(!parseNumber(input, value.x)
        || !skipOptionalSpaces(input)
        || !parseNumber(input, value.y)
        || !input.empty()) {
        return false;
    }

    m_value = value;
    return true;
}

bool SVGPointList::parse(std::string_view input)
{
    m_values.clear();
    skipLeadingSpaces(input);
    while(!input.empty()) {
        Point value;
        if(!parseNumber(input, value.x)
            || !skipOptionalSpacesOrComma(input)
            || !parseNumber(input, value.y)) {
            return false;
        }

        m_values.push_back(value);
        skipOptionalSpacesOrComma(input);
    }

    return true;
}

bool SVGRect::parse(std::string_view input)
{
    Rect value;
    skipLeadingAndTrailingSpaces(input);
    if(!parseNumber(input, value.x)
        || !skipOptionalSpacesOrComma(input)
        || !parseNumber(input, value.y)
        || !skipOptionalSpacesOrComma(input)
        || !parseNumber(input, value.w)
        || !skipOptionalSpacesOrComma(input)
        || !parseNumber(input, value.h)
        || !input.empty()) {
        return false;
    }

    if(value.w < 0.f || value.h < 0.f)
        return false;
    m_value = value;
    return true;
}

bool SVGTransform::parse(std::string_view input)
{
    return m_value.parse(input.data(), input.length());
}

bool SVGPreserveAspectRatio::parse(std::string_view input)
{
    auto alignType = AlignType::xMidYMid;
    skipLeadingSpaces(input);
    if(skipString(input, "none"))
        alignType = AlignType::None;
    else if(skipString(input, "xMinYMin"))
        alignType = AlignType::xMinYMin;
    else if(skipString(input, "xMidYMin"))
        alignType = AlignType::xMidYMin;
    else if(skipString(input, "xMaxYMin"))
        alignType = AlignType::xMaxYMin;
    else if(skipString(input, "xMinYMid"))
        alignType = AlignType::xMinYMid;
    else if(skipString(input, "xMidYMid"))
        alignType = AlignType::xMidYMid;
    else if(skipString(input, "xMaxYMid"))
        alignType = AlignType::xMaxYMid;
    else if(skipString(input, "xMinYMax"))
        alignType = AlignType::xMinYMax;
    else if(skipString(input, "xMidYMax"))
        alignType = AlignType::xMidYMax;
    else if(skipString(input, "xMaxYMax"))
        alignType = AlignType::xMaxYMax;
    else {
        return false;
    }

    auto meetOrSlice = MeetOrSlice::Meet;
    skipOptionalSpaces(input);
    if(skipString(input, "meet")) {
        meetOrSlice = MeetOrSlice::Meet;
    } else if(skipString(input, "slice")) {
        meetOrSlice = MeetOrSlice::Slice;
    }

    if(alignType == AlignType::None)
        meetOrSlice = MeetOrSlice::Meet;
    skipOptionalSpaces(input);
    if(!input.empty())
        return false;
    m_alignType = alignType;
    m_meetOrSlice = meetOrSlice;
    return true;
}

Rect SVGPreserveAspectRatio::getClipRect(const Rect& viewBoxRect, const Size& viewportSize) const
{
    if(viewBoxRect.isEmpty() || viewportSize.isEmpty())
        return Rect(0, 0, viewportSize.w, viewportSize.h);
    if(m_alignType == AlignType::None)
        return viewBoxRect;
    auto xScale = viewportSize.w / viewBoxRect.w;
    auto yScale = viewportSize.h / viewBoxRect.h;
    auto scale = (m_meetOrSlice == MeetOrSlice::Meet) ? std::min(xScale, yScale) : std::max(xScale, yScale);
    auto xOffset = -viewBoxRect.x * scale;
    auto yOffset = -viewBoxRect.y * scale;
    auto viewWidth = viewBoxRect.w * scale;
    auto viewHeight = viewBoxRect.h * scale;
    switch(m_alignType) {
    case AlignType::xMidYMin:
    case AlignType::xMidYMid:
    case AlignType::xMidYMax:
        xOffset += (viewportSize.w - viewWidth) * 0.5f;
        break;
    case AlignType::xMaxYMin:
    case AlignType::xMaxYMid:
    case AlignType::xMaxYMax:
        xOffset += (viewportSize.w - viewWidth);
        break;
    default:
        break;
    }

    switch(m_alignType) {
    case AlignType::xMinYMid:
    case AlignType::xMidYMid:
    case AlignType::xMaxYMid:
        yOffset += (viewportSize.h - viewHeight) * 0.5f;
        break;
    case AlignType::xMinYMax:
    case AlignType::xMidYMax:
    case AlignType::xMaxYMax:
        yOffset += (viewportSize.h - viewHeight);
        break;
    default:
        break;
    }

    return Rect(-xOffset / scale, -yOffset / scale, viewportSize.w / scale, viewportSize.h / scale);
}

Transform SVGPreserveAspectRatio::getTransform(const Rect& viewBoxRect, const Size& viewportSize) const
{
    if(viewBoxRect.isEmpty() || viewportSize.isEmpty())
        return Transform::Identity;
    auto xScale = viewportSize.w / viewBoxRect.w;
    auto yScale = viewportSize.h / viewBoxRect.h;
    if(m_alignType == AlignType::None) {
        return Transform(xScale, 0, 0, yScale, -viewBoxRect.x * xScale, -viewBoxRect.y * yScale);
    }

    auto scale = (m_meetOrSlice == MeetOrSlice::Meet) ? std::min(xScale, yScale) : std::max(xScale, yScale);
    auto xOffset = -viewBoxRect.x * scale;
    auto yOffset = -viewBoxRect.y * scale;
    auto viewWidth = viewBoxRect.w * scale;
    auto viewHeight = viewBoxRect.h * scale;
    switch(m_alignType) {
    case AlignType::xMidYMin:
    case AlignType::xMidYMid:
    case AlignType::xMidYMax:
        xOffset += (viewportSize.w - viewWidth) * 0.5f;
        break;
    case AlignType::xMaxYMin:
    case AlignType::xMaxYMid:
    case AlignType::xMaxYMax:
        xOffset += (viewportSize.w - viewWidth);
        break;
    default:
        break;
    }

    switch(m_alignType) {
    case AlignType::xMinYMid:
    case AlignType::xMidYMid:
    case AlignType::xMaxYMid:
        yOffset += (viewportSize.h - viewHeight) * 0.5f;
        break;
    case AlignType::xMinYMax:
    case AlignType::xMidYMax:
    case AlignType::xMaxYMax:
        yOffset += (viewportSize.h - viewHeight);
        break;
    default:
        break;
    }

    return Transform(scale, 0, 0, scale, xOffset, yOffset);
}

void SVGPreserveAspectRatio::transformRect(Rect& dstRect, Rect& srcRect) const
{
    if(m_alignType == AlignType::None || dstRect.isEmpty() || srcRect.isEmpty())
        return;
    auto viewSize = dstRect.size();
    auto imageSize = srcRect.size();
    if(m_meetOrSlice == MeetOrSlice::Meet) {
        auto scale = imageSize.h / imageSize.w;
        if(viewSize.h > viewSize.w * scale) {
            dstRect.h = viewSize.w * scale;
            switch(m_alignType) {
            case AlignType::xMinYMid:
            case AlignType::xMidYMid:
            case AlignType::xMaxYMid:
                dstRect.y += (viewSize.h - dstRect.h) * 0.5f;
                break;
            case AlignType::xMinYMax:
            case AlignType::xMidYMax:
            case AlignType::xMaxYMax:
                dstRect.y += viewSize.h - dstRect.h;
                break;
            default:
                break;
            }
        }

        if(viewSize.w > viewSize.h / scale) {
            dstRect.w = viewSize.h / scale;
            switch(m_alignType) {
            case AlignType::xMidYMin:
            case AlignType::xMidYMid:
            case AlignType::xMidYMax:
                dstRect.x += (viewSize.w - dstRect.w) * 0.5f;
                break;
            case AlignType::xMaxYMin:
            case AlignType::xMaxYMid:
            case AlignType::xMaxYMax:
                dstRect.x += viewSize.w - dstRect.w;
                break;
            default:
                break;
            }
        }
    } else if(m_meetOrSlice == MeetOrSlice::Slice) {
        auto scale = imageSize.h / imageSize.w;
        if(viewSize.h < viewSize.w * scale) {
            srcRect.h = viewSize.h * (imageSize.w / viewSize.w);
            switch(m_alignType) {
            case AlignType::xMinYMid:
            case AlignType::xMidYMid:
            case AlignType::xMaxYMid:
                srcRect.y += (imageSize.h - srcRect.h) * 0.5f;
                break;
            case AlignType::xMinYMax:
            case AlignType::xMidYMax:
            case AlignType::xMaxYMax:
                srcRect.y += imageSize.h - srcRect.h;
                break;
            default:
                break;
            }
        }

        if(viewSize.w < viewSize.h / scale) {
            srcRect.w = viewSize.w * (imageSize.h / viewSize.h);
            switch(m_alignType) {
            case AlignType::xMidYMin:
            case AlignType::xMidYMid:
            case AlignType::xMidYMax:
                srcRect.x += (imageSize.w - srcRect.w) * 0.5f;
                break;
            case AlignType::xMaxYMin:
            case AlignType::xMaxYMid:
            case AlignType::xMaxYMax:
                srcRect.x += imageSize.w - srcRect.w;
                break;
            default:
                break;
            }
        }
    }
}

} // namespace plutobook
