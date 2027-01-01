/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_IMAGERESOURCE_H
#define PLUTOBOOK_IMAGERESOURCE_H

#include "resource.h"
#include "geometry.h"

#include <memory>
#include <forward_list>

namespace plutobook {

class Image;
class Document;
class Book;

class ImageResource final : public Resource {
public:
    static std::unique_ptr<ImageResource> create(Document* document, const Url& url);
    static RefPtr<Image> decode(Book* book, const char* data, size_t size,
        std::string_view mimeType, std::string_view textEncoding, std::string_view baseUrl);
    static bool supportsMimeType(std::string_view mimeType);
    const RefPtr<Image>& image() const { return m_image; }
    Type type() const final { return Type::Image; }

private:
    ImageResource(RefPtr<Image> image) : m_image(std::move(image)) {}
    RefPtr<Image> m_image;
    friend class Heap;
};

template<>
struct is_a<ImageResource> {
    static bool check(const Resource& value) { return value.type() == Resource::Type::Image; }
};

class GraphicsContext;

class Image : public HeapMember, public RefCounted<Image> {
public:
    Image() = default;
    virtual ~Image() = default;

    virtual bool isBitmapImage() const { return false; }
    virtual bool isSVGImage() const { return false; }

    void drawTiled(GraphicsContext& context, const Rect& destRect, const Rect& tileRect);

    virtual void draw(GraphicsContext& context, const Rect& dstRect, const Rect& srcRect) = 0;
    virtual void drawPattern(GraphicsContext& context, const Rect& destRect, const Size& scale, const Point& phase) = 0;
    virtual void computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, float& intrinsicRatio) = 0;

    Size computeConcreteSize(const Size& defaultObjectSize);

    virtual void setContainerSize(const Size& size) = 0;
    virtual Size size() const = 0;
};

Size computeConcreteObjectSize(float intrinsicWidth, float intrinsicHeight, float intrinsicRatio, const Size& defaultObjectSize);

class BitmapImage final : public Image {
public:
    static RefPtr<BitmapImage> create(Book* book, const char* data, size_t size);

    bool isBitmapImage() const final { return true; }

    void draw(GraphicsContext& context, const Rect& dstRect, const Rect& srcRect) final;
    void drawPattern(GraphicsContext& context, const Rect& destRect, const Size& scale, const Point& phase) final;
    void computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, float& intrinsicRatio) final;

    void setContainerSize(const Size& size) final {};
    Size size() const final;

    ~BitmapImage() final;

private:
    BitmapImage(plutogfx_image_t* image);
    plutogfx_image_t* m_image;
    friend class Heap;
};

template<>
struct is_a<BitmapImage> {
    static bool check(const Image& value) { return value.isBitmapImage(); }
};

class SVGDocument;
class SVGSVGElement;

using SizeAndPicture = std::pair<Size, plutogfx_picture_t*>;
using SizeAndPictureList = std::forward_list<SizeAndPicture>;

class SVGImage final : public Image {
public:
    static RefPtr<SVGImage> create(Book* book, std::string_view content, std::string_view baseUrl);

    bool isSVGImage() const final { return true; }

    void draw(GraphicsContext& context, const Rect& dstRect, const Rect& srcRect) final;
    void drawPattern(GraphicsContext& context, const Rect& destRect, const Size& scale, const Point& phase) final;
    void computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, float& intrinsicRatio) final;

    void setContainerSize(const Size& size) final;
    Size size() const final;

    ~SVGImage() final;

private:
    SVGImage(std::unique_ptr<SVGDocument> document);
    SVGSVGElement* rootElement() const;
    plutogfx_picture_t* picture();
    std::unique_ptr<SVGDocument> m_document;
    SizeAndPictureList m_pictures;
    friend class Heap;
};

template<>
struct is_a<SVGImage> {
    static bool check(const Image& value) { return value.isSVGImage(); }
};

} // namespace plutobook

#endif // PLUTOBOOK_IMAGERESOURCE_H
