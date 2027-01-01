/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_STYLEIMAGE_H
#define PLUTOBOOK_STYLEIMAGE_H

#include "imageresource.h"

namespace plutobook {

class BoxStyle;
class CSSGradientValue;

class StyleGradientImage final : public Image {
public:
    static RefPtr<StyleGradientImage> create(const BoxStyle* style, const CSSGradientValue& value);

    void draw(GraphicsContext& context, const Rect& dstRect, const Rect& srcRect) final;
    void drawPattern(GraphicsContext& context, const Rect& destRect, const Size& scale, const Point& phase) final;
    void computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, float& intrinsicRatio) final;

    void setContainerSize(const Size& size) final { m_size = size; }
    Size size() const final { return m_size; }

    ~StyleGradientImage() final;

private:
    StyleGradientImage(const BoxStyle* style, const CSSGradientValue& value);

    Point calculateLinearDirection() const;
    Size calculateRadialRadius(const Point& center) const;

    plutogfx_shader_t* createLinearShader(const Transform& matrix) const;
    plutogfx_shader_t* createRadialShader(const Transform& matrix) const;
    plutogfx_shader_t* createShader(const Transform& matrix) const;

    RefPtr<const BoxStyle> m_style;
    RefPtr<const CSSGradientValue> m_value;
    Size m_size;
    friend class Heap;
};

} // namespace plutobook

#endif // PLUTOBOOK_STYLEIMAGE_H
