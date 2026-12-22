/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "imageresource.h"
#include "textresource.h"
#include "svgdocument.h"
#include "graphicscontext.h"
#include "stringutils.h"

#include "plutobook.hpp"

#include <cmath>

namespace plutobook {

RefPtr<ImageResource> ImageResource::create(Document* document, const Url& url)
{
    auto resource = ResourceLoader::loadUrl(url, document->customResourceFetcher());
    if(!resource.isNull()) {
        if(auto image = decode(document->book(), resource.content(), resource.contentLength(), resource.mimeType(), resource.textEncoding(), url.base())) {
            return adoptPtr(new (document->heap()) ImageResource(std::move(image)));
        }
    }

    plutobook_set_error_message("Unable to load image '%s': %s", ellipsize(url.value()).data(), plutobook_get_error_message());
    return nullptr;
}

RefPtr<Image> ImageResource::decode(Book* book, const char* data, size_t size, std::string_view mimeType, std::string_view textEncoding, std::string_view baseUrl)
{
    if(equalsIgnoringCase(mimeType, "image/svg+xml"))
        return SVGImage::create(book, TextResource::decode(data, size, mimeType, textEncoding), baseUrl);
    return BitmapImage::create(book, data, size);
}

bool ImageResource::supportsMimeType(std::string_view mimeType)
{
    return equalsIgnoringCase(mimeType, "image/jpeg")
        || equalsIgnoringCase(mimeType, "image/png")
#ifdef PLUTOBOOK_HAS_WEBP
        || equalsIgnoringCase(mimeType, "image/webp")
#endif
        || equalsIgnoringCase(mimeType, "image/svg+xml")
        || equalsIgnoringCase(mimeType, "image/gif")
        || equalsIgnoringCase(mimeType, "image/bmp");
}

RefPtr<BitmapImage> BitmapImage::create(Book* book, const char* data, size_t size)
{
    auto image = plutogfx_image_load_from_data(data, size);
    if(image == NULL) {
        plutobook_set_error_message("%s", plutogfx_get_error_message());
        return nullptr;
    }

    return adoptPtr(new (book->heap()) BitmapImage(image));
}

void Image::drawTiled(GraphicsContext& context, const Rect& destRect, const Rect& tileRect)
{
    const Size imageSize(size());
    if(imageSize.isEmpty() || destRect.isEmpty() || tileRect.isEmpty()) {
        return;
    }

    assert(tileRect.x >= 0 && tileRect.y >= 0);
    const Rect oneTileRect = {
        destRect.x - std::fmod(tileRect.x, tileRect.w),
        destRect.y - std::fmod(tileRect.y, tileRect.h),
        tileRect.w,
        tileRect.h
    };

    const Size scale(tileRect.w / imageSize.w, tileRect.h / imageSize.h);
    if(!oneTileRect.contains(destRect)) {
        drawPattern(context, destRect, scale, oneTileRect.origin());
        return;
    }

    const Rect srcRect = {
        (destRect.x - oneTileRect.x) / scale.w,
        (destRect.y - oneTileRect.y) / scale.h,
        destRect.w / scale.w,
        destRect.h / scale.h
    };

    draw(context, destRect, srcRect);
}

Size Image::computeConcreteSize(const Size& defaultObjectSize)
{
    float intrinsicWidth = 0;
    float intrinsicHeight = 0;
    float intrinsicRatio = 0;
    computeIntrinsicDimensions(intrinsicWidth, intrinsicHeight, intrinsicRatio);
    return computeConcreteObjectSize(intrinsicWidth, intrinsicHeight, intrinsicRatio, defaultObjectSize);
}

Size computeConcreteObjectSize(float intrinsicWidth, float intrinsicHeight, float intrinsicRatio, const Size& defaultObjectSize)
{
    if(intrinsicWidth > 0 && intrinsicHeight > 0) {
        return Size(intrinsicWidth, intrinsicHeight);
    }

    if(intrinsicWidth > 0 || intrinsicHeight > 0) {
        if(intrinsicRatio > 0) {
            if(intrinsicWidth > 0)
                return Size(intrinsicWidth, intrinsicWidth / intrinsicRatio);
            return Size(intrinsicHeight * intrinsicRatio, intrinsicHeight);
        }

        if(intrinsicWidth > 0)
            return Size(intrinsicWidth, defaultObjectSize.h);
        return Size(defaultObjectSize.w, intrinsicHeight);
    }

    if(intrinsicRatio > 0) {
        auto solutionWidth = defaultObjectSize.h * intrinsicRatio;
        auto solutionHeight = defaultObjectSize.w / intrinsicRatio;
        if(solutionWidth <= defaultObjectSize.w) {
            if(solutionHeight < defaultObjectSize.h) {
                auto areaOne = solutionWidth * defaultObjectSize.h;
                auto areaTwo = solutionHeight * defaultObjectSize.w;
                if(areaOne < areaTwo)
                    return Size(defaultObjectSize.w, solutionHeight);
                return Size(solutionWidth, defaultObjectSize.h);
            }

            return Size(solutionWidth, defaultObjectSize.h);
        }

        assert(solutionHeight <= defaultObjectSize.h);
        return Size(defaultObjectSize.w, solutionHeight);
    }

    return defaultObjectSize;
}

void BitmapImage::draw(GraphicsContext& context, const Rect& dstRect, const Rect& srcRect)
{
    if(dstRect.isEmpty() || srcRect.isEmpty()) {
        return;
    }

    plutogfx_canvas_draw_image(context.canvas(), m_image, &srcRect, &dstRect, 1.f, PLUTOGFX_BLEND_MODE_NORMAL);
}

void BitmapImage::drawPattern(GraphicsContext& context, const Rect& destRect, const Size& scale, const Point& phase)
{
    assert(!destRect.isEmpty() && !scale.isEmpty());

    plutogfx_matrix_t matrix;
    plutogfx_matrix_init(&matrix, scale.w, 0, 0, scale.h, phase.x, phase.y);

    auto shader = plutogfx_shader_create_for_image(m_image, PLUTOGFX_TILE_MODE_REPEAT, &matrix);
    plutogfx_paint_t paint = {PLUTOGFX_BLACK_COLOR, shader, 1.f, PLUTOGFX_BLEND_MODE_NORMAL};

    plutogfx_canvas_draw_rect(context.canvas(), &destRect, nullptr, &paint);
    plutogfx_shader_destroy(shader);
}

void BitmapImage::computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, float& intrinsicRatio)
{
    intrinsicWidth = plutogfx_image_get_width(m_image);
    intrinsicHeight = plutogfx_image_get_height(m_image);
    if(intrinsicHeight > 0) {
        intrinsicRatio = intrinsicWidth / intrinsicHeight;
    } else {
        intrinsicRatio = 0;
    }
}

Size BitmapImage::size() const
{
    auto width = plutogfx_image_get_width(m_image);
    auto height = plutogfx_image_get_height(m_image);

    return Size(width, height);
}

BitmapImage::~BitmapImage()
{
    plutogfx_image_destroy(m_image);
}

BitmapImage::BitmapImage(plutogfx_image_t* image)
    : m_image(image)
{
}

RefPtr<SVGImage> SVGImage::create(Book* book, std::string_view content, std::string_view baseUrl)
{
    auto document = SVGDocument::create(book, ResourceLoader::completeUrl(baseUrl));
    if(!document->parse(content))
        return nullptr;
    if(!document->rootElement()->isOfType(svgNs, svgTag)) {
        plutobook_set_error_message("invalid SVG image: root element must be <svg> in the \"http://www.w3.org/2000/svg\" namespace");
        return nullptr;
    }

    return adoptPtr(new (book->heap()) SVGImage(std::move(document)));
}

void SVGImage::draw(GraphicsContext& context, const Rect& dstRect, const Rect& srcRect)
{
    if(dstRect.isEmpty() || srcRect.isEmpty()) {
        return;
    }

    auto xScale = dstRect.w / srcRect.w;
    auto yScale = dstRect.h / srcRect.h;

    auto xOffset = dstRect.x - (srcRect.x * xScale);
    auto yOffset = dstRect.y - (srcRect.y * yScale);

    context.save();
    context.clipRect(dstRect);
    context.translate(xOffset, yOffset);
    context.scale(xScale, yScale);
    plutogfx_canvas_draw_picture(context.canvas(), picture(), 1.f, PLUTOGFX_BLEND_MODE_NORMAL);
    context.restore();
}

void SVGImage::drawPattern(GraphicsContext& context, const Rect& destRect, const Size& scale, const Point& phase)
{
    assert(!destRect.isEmpty() && !scale.isEmpty());

    plutogfx_matrix_t matrix;
    plutogfx_matrix_init(&matrix, scale.w, 0, 0, scale.h, phase.x, phase.y);

    auto shader = plutogfx_shader_create_for_picture(picture(), PLUTOGFX_TILE_MODE_REPEAT, &matrix);
    plutogfx_paint_t paint = {PLUTOGFX_BLACK_COLOR, shader, 1.f, PLUTOGFX_BLEND_MODE_NORMAL};

    plutogfx_canvas_draw_rect(context.canvas(), &destRect, nullptr, &paint);
    plutogfx_shader_destroy(shader);
}

void SVGImage::computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, float& intrinsicRatio)
{
    rootElement()->computeIntrinsicDimensions(intrinsicWidth, intrinsicHeight, intrinsicRatio);
}

void SVGImage::setContainerSize(const Size& size)
{
    m_document->setContainerSize(size.w, size.h);
}

Size SVGImage::size() const
{
    return Size(m_document->containerWidth(), m_document->containerHeight());
}

SVGImage::~SVGImage()
{
    for(const auto& [size, picture] : m_pictures) {
        plutogfx_picture_destroy(picture);
    }
}

SVGImage::SVGImage(std::unique_ptr<SVGDocument> document)
    : m_document(std::move(document))
    , m_pictures(m_document->heap())
{
    m_document->build();
}

SVGSVGElement* SVGImage::rootElement() const
{
    auto element = m_document->rootElement();
    assert(element && element->isOfType(svgNs, svgTag));
    return static_cast<SVGSVGElement*>(element);
}

plutogfx_picture_t* SVGImage::picture()
{
    const auto containerSize = size();
    for(const auto& [size, picture] : m_pictures) {
        if(size.w == containerSize.w && size.h == containerSize.h) {
            return picture;
        }
    }

    m_document->layout(nullptr);

    plutogfx_rect_t extents;
    plutogfx_rect_init(&extents, 0, 0, containerSize.w, containerSize.h);

    auto canvas = plutogfx_recording_canvas_create(&extents);
    GraphicsContext context(canvas);
    m_document->render(context, Rect::Infinite);

    auto picture = plutogfx_recording_canvas_finish(canvas);
    plutogfx_canvas_destroy(canvas);
    m_pictures.emplace_front(containerSize, picture);
    return picture;
}

} // namespace plutobook
