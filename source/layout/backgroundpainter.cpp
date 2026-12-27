/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "backgroundpainter.h"
#include "imageresource.h"
#include "graphicscontext.h"
#include "cssproperty.h"
#include "boxview.h"

#include <cmath>

namespace plutobook {

static const CSSListValue* getLayerList(const BoxStyle* style, CSSPropertyID id)
{
    return to<CSSListValue>(style->get(id));
}

BackgroundPainter::BackgroundPainter(const BoxStyle* style)
    : m_style(style)
{
    m_images = getLayerList(style, CSSPropertyID::BackgroundImage);
    if(m_images == nullptr && !style->backgroundColor().isVisible())
        return;
    m_repeats = getLayerList(style, CSSPropertyID::BackgroundRepeat);
    m_attachments = getLayerList(style, CSSPropertyID::BackgroundAttachment);
    m_origins = getLayerList(style, CSSPropertyID::BackgroundOrigin);
    m_clips = getLayerList(style, CSSPropertyID::BackgroundClip);
    m_positions = getLayerList(style, CSSPropertyID::BackgroundPosition);
    m_sizes = getLayerList(style, CSSPropertyID::BackgroundSize);
}

static const CSSValue* getLayerValue(const CSSListValue* values, size_t index)
{
    if(values == nullptr)
        return nullptr;
    const auto& value = values->at(index % values->size());
    if(is<CSSInitialValue>(*value))
        return nullptr;
    return value.get();
}

RefPtr<Image> BackgroundPainter::backgroundImageAt(size_t index) const
{
    auto value = getLayerValue(m_images, index);
    if(value == nullptr)
        return nullptr;
    return m_style->convertImageOrNone(*value);
}

std::pair<BackgroundRepeat, BackgroundRepeat> BackgroundPainter::backgroundRepeatAt(size_t index) const
{
    auto value = getLayerValue(m_repeats, index);
    if(value == nullptr)
        return {BackgroundRepeat::Repeat, BackgroundRepeat::Repeat};
    const auto& pair = to<CSSPairValue>(*value);
    auto repeatX = BoxStyle::convertBackgroundRepeat(*pair.first());
    auto repeatY = BoxStyle::convertBackgroundRepeat(*pair.second());
    return {repeatX, repeatY};
}

BackgroundAttachment BackgroundPainter::backgroundAttachmentAt(size_t index) const
{
    auto value = getLayerValue(m_attachments, index);
    if(value == nullptr)
        return BackgroundAttachment::Scroll;
    return BoxStyle::convertBackgroundAttachment(*value);
}

BackgroundBox BackgroundPainter::backgroundOriginAt(size_t index) const
{
    auto value = getLayerValue(m_origins, index);
    if(value == nullptr)
        return BackgroundBox::PaddingBox;
    return BoxStyle::convertBackgroundBox(*value);
}

BackgroundBox BackgroundPainter::backgroundClipAt(size_t index) const
{
    auto value = getLayerValue(m_clips, index);
    if(value == nullptr)
        return BackgroundBox::BorderBox;
    return BoxStyle::convertBackgroundBox(*value);
}

LengthPoint BackgroundPainter::backgroundPositionAt(size_t index) const
{
    auto value = getLayerValue(m_positions, index);
    if(value == nullptr)
        return LengthPoint(Length::ZeroFixed);
    return m_style->convertPositionCoordinate(*value);
}

BackgroundSize BackgroundPainter::backgroundSizeAt(size_t index) const
{
    auto value = getLayerValue(m_sizes, index);
    if(value == nullptr)
        return BackgroundSize(Length::Auto, Length::Auto);
    return m_style->convertBackgroundSize(*value);
}

static Size computeBackgroundImageTileSize(const RefPtr<Image>& backgroundImage, const BackgroundSize& backgroundSize, const Size& positioningAreaSize)
{
    float intrinsicWidth = 0;
    float intrinsicHeight = 0;
    float intrinsicRatio = 0;
    backgroundImage->computeIntrinsicDimensions(intrinsicWidth, intrinsicHeight, intrinsicRatio);

    auto concreteSize = computeConcreteObjectSize(intrinsicWidth, intrinsicHeight, intrinsicRatio, positioningAreaSize);
    if(backgroundSize.type() == BackgroundSize::Type::Contain || backgroundSize.type() == BackgroundSize::Type::Cover) {
        if(intrinsicRatio <= 0)
            return positioningAreaSize;
        if(concreteSize.isEmpty())
            return Size(0, 0);
        auto xScale = positioningAreaSize.w / concreteSize.w;
        auto yScale = positioningAreaSize.h / concreteSize.h;
        auto scale = backgroundSize.type() == BackgroundSize::Type::Contain ? std::min(xScale, yScale) : std::max(xScale, yScale);
        return Size(concreteSize.w * scale, concreteSize.h * scale);
    }

    assert(backgroundSize.type() == BackgroundSize::Type::Length);
    const auto& widthLength = backgroundSize.width();
    const auto& heightLength = backgroundSize.height();

    auto tileWidth = positioningAreaSize.w;
    auto tileHeight = positioningAreaSize.h;
    if(widthLength.isFixed()) {
        tileWidth = widthLength.value();
    } else if(widthLength.isPercent()) {
        tileWidth = widthLength.calc(positioningAreaSize.w);
    }

    if(heightLength.isFixed()) {
        tileHeight = heightLength.value();
    } else if(heightLength.isPercent()) {
        tileHeight = heightLength.calc(positioningAreaSize.h);
    }

    if(widthLength.isAuto() && !heightLength.isAuto()) {
        if(intrinsicRatio > 0)
            return Size(tileHeight * intrinsicRatio, tileHeight);
        if(intrinsicWidth > 0)
            return Size(intrinsicWidth, tileHeight);
        return Size(tileWidth, tileHeight);
    }

    if(!widthLength.isAuto() && heightLength.isAuto()) {
        if(intrinsicRatio > 0)
            return Size(tileWidth, tileWidth / intrinsicRatio);
        if(intrinsicHeight > 0)
            return Size(tileWidth, intrinsicHeight);
        return Size(tileWidth, tileHeight);
    }

    if(widthLength.isAuto() && heightLength.isAuto())
        return concreteSize;
    return Size(tileWidth, tileHeight);
}

void BackgroundPainter::paintImage(const PaintInfo& info, const Rect& borderRect, const BoxModel* box, const RefPtr<Image>& backgroundImage, size_t index) const
{
    Rect positioningArea(0, 0, borderRect.w, borderRect.h);
    auto backgroundOrigin = backgroundOriginAt(index);
    auto backgroundAttachment = backgroundAttachmentAt(index);
    if(backgroundAttachment == BackgroundAttachment::Fixed) {
        positioningArea = box->view()->backgroundRect();
        positioningArea.translate(-borderRect.x, -borderRect.y);
    } else if(backgroundOrigin == BackgroundBox::PaddingBox || backgroundOrigin == BackgroundBox::ContentBox) {
        auto topWidth = box->borderTop();
        auto rightWidth = box->borderRight();
        auto bottomWidth = box->borderBottom();
        auto leftWidth = box->borderLeft();
        if(backgroundOrigin == BackgroundBox::ContentBox) {
            topWidth += box->paddingTop();
            rightWidth += box->paddingRight();
            bottomWidth += box->paddingBottom();
            leftWidth += box->paddingLeft();
        }

        positioningArea.shrink(topWidth, rightWidth, bottomWidth, leftWidth);
    }

    auto backgroundSize = backgroundSizeAt(index);
    auto tileSize = computeBackgroundImageTileSize(backgroundImage, backgroundSize, positioningArea.size());
    if(tileSize.isEmpty())
        return;
    const auto [repeatX, repeatY] = backgroundRepeatAt(index);
    if(repeatX == BackgroundRepeat::Round) {
        const auto width = positioningArea.w / std::max(1.f, std::round(positioningArea.w / tileSize.w));
        if(repeatY != BackgroundRepeat::Round && backgroundSize.height().isAuto())
            tileSize.h *= width / tileSize.w;
        tileSize.w = width;
    }

    if(repeatY == BackgroundRepeat::Round) {
        const auto height = positioningArea.h / std::max(1.f, std::round(positioningArea.h / tileSize.h));
        if(repeatX != BackgroundRepeat::Round && backgroundSize.width().isAuto())
            tileSize.w *= height / tileSize.h;
        tileSize.h = height;
    }

    if(tileSize.isEmpty())
        return;
    auto backgroundPosition = backgroundPositionAt(index);
    const Point positionOffset = {
        backgroundPosition.x().calcMin(positioningArea.w - tileSize.w),
        backgroundPosition.y().calcMin(positioningArea.h - tileSize.h)
    };

    Rect tileRect(tileSize);
    Rect destRect(borderRect);
    if(repeatX != BackgroundRepeat::NoRepeat) {
        tileRect.x = tileRect.w - std::fmod(positionOffset.x + positioningArea.x, tileRect.w);
    } else {
        destRect.x += std::max(0.f, positionOffset.x + positioningArea.x);
        tileRect.x = -std::min(0.f, positionOffset.x + positioningArea.x);
        destRect.w = tileRect.w - tileRect.x;
    }

    if(repeatY != BackgroundRepeat::NoRepeat) {
        tileRect.y = tileRect.h - std::fmod(positionOffset.y + positioningArea.y, tileRect.h);
    } else {
        destRect.y += std::max(0.f, positionOffset.y + positioningArea.y);
        tileRect.y = -std::min(0.f, positionOffset.y + positioningArea.y);
        destRect.h = tileRect.h - tileRect.y;
    }

    if(destRect.isEmpty())
        return;
    destRect.intersect(borderRect);
    if(info.shouldPaintRect(destRect)) {
        backgroundImage->setContainerSize(tileRect.size());
        backgroundImage->drawTiled(*info, destRect, tileRect);
    }
}

void BackgroundPainter::paintLayer(const PaintInfo& info, const Rect& borderRect, const BoxModel* box, const Color& backgroundColor, size_t index, bool includeLeftEdge, bool includeRightEdge) const
{
    auto backgroundImage = backgroundImageAt(index);
    if(backgroundImage == nullptr && !backgroundColor.isVisible())
        return;
    auto clipRect = box->style()->getBorderRoundedRect(borderRect, includeLeftEdge, includeRightEdge);
    auto backgroundClip = backgroundClipAt(index);
    if(backgroundClip == BackgroundBox::PaddingBox || backgroundClip == BackgroundBox::ContentBox) {
        auto topWidth = box->borderTop();
        auto rightWidth = box->borderRight();
        auto bottomWidth = box->borderBottom();
        auto leftWidth = box->borderLeft();
        if(backgroundClip == BackgroundBox::ContentBox) {
            topWidth += box->paddingTop();
            rightWidth += box->paddingRight();
            bottomWidth += box->paddingBottom();
            leftWidth += box->paddingLeft();
        }

        if(!includeLeftEdge)
            leftWidth = 0.f;
        if(!includeRightEdge)
            rightWidth = 0.f;
        clipRect.shrink(topWidth, rightWidth, bottomWidth, leftWidth);
    }

    if(!info.shouldPaintRect(clipRect.rect()))
        return;
    auto clipping = backgroundClip == BackgroundBox::PaddingBox || backgroundClip == BackgroundBox::ContentBox || clipRect.isRounded();
    if(clipping) {
        info->save();
        info->clipRoundedRect(clipRect);
    }

    if(backgroundColor.isVisible())
        info->fillRect(borderRect, backgroundColor);
    if(backgroundImage) {
        paintImage(info, borderRect, box, backgroundImage, index);
    }

    if(clipping) {
        info->restore();
    }
}

void BackgroundPainter::paint(const PaintInfo& info, const Rect& borderRect, const BoxModel* box, bool includeLeftEdge, bool includeRightEdge) const
{
    const auto layerCount = m_images ? m_images->size() : 1;

    auto backgroundColor = m_style->backgroundColor();
    for(auto index = layerCount; index > 0; --index) {
        paintLayer(info, borderRect, box, backgroundColor, index - 1, includeLeftEdge, includeRightEdge);
        backgroundColor = Color::Transparent;
    }
}

} // namespace plutobook
