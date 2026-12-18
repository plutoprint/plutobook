/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "svgresourcebox.h"
#include "svggeometrybox.h"

#include <cairo.h>

namespace plutobook {

SVGResourceMarkerBox::SVGResourceMarkerBox(SVGMarkerElement* element, const RefPtr<BoxStyle>& style)
    : SVGResourceContainerBox(element, style)
{
    setIsOverflowHidden(style->isOverflowHidden());
}

Point SVGResourceMarkerBox::refPoint() const
{
    SVGLengthContext lengthContext(element());
    const Point refPoint = {
        lengthContext.valueForLength(element()->refX()),
        lengthContext.valueForLength(element()->refY())
    };

    return refPoint;
}

Size SVGResourceMarkerBox::markerSize() const
{
    SVGLengthContext lengthContext(element());
    const Size markerSize = {
        lengthContext.valueForLength(element()->markerWidth()),
        lengthContext.valueForLength(element()->markerHeight())
    };

    return markerSize;
}

Transform SVGResourceMarkerBox::markerTransform(const Point& origin, float angle, float strokeWidth) const
{
    const auto& orient = element()->orient();
    auto transform = Transform::makeTranslate(origin.x, origin.y);
    if(orient.orientType() == SVGAngle::OrientType::Angle) {
        transform.rotate(orient.value());
    } else {
        transform.rotate(angle);
    }

    auto reference = m_localTransform.mapPoint(refPoint());
    if(element()->markerUnits() == SVGMarkerUnitsTypeStrokeWidth)
        transform.scale(strokeWidth);
    transform.translate(-reference);
    return transform * m_localTransform;
}

Rect SVGResourceMarkerBox::markerBoundingBox(const Point& origin, float angle, float strokeWidth) const
{
    return markerTransform(origin, angle, strokeWidth).mapRect(paintBoundingBox());
}

void SVGResourceMarkerBox::renderMarker(const SVGRenderState& state, const Point& origin, float angle, float strokeWidth) const
{
    if(state.hasCycleReference(this) || element()->hasEmptyViewBox())
        return;
    SVGBlendInfo blendInfo(m_clipper, m_masker, style());
    SVGRenderState newState(blendInfo, this, state, markerTransform(origin, angle, strokeWidth));
    if(isOverflowHidden())
        newState->clipRect(element()->getClipRect(markerSize()));
    renderChildren(newState);
}

void SVGResourceMarkerBox::layout()
{
    m_localTransform = element()->viewBoxToViewTransform(markerSize());
    SVGResourceContainerBox::layout();
}

SVGResourceClipperBox::SVGResourceClipperBox(SVGClipPathElement* element, const RefPtr<BoxStyle>& style)
    : SVGResourceContainerBox(element, style)
{
}

bool SVGResourceClipperBox::requiresMasking() const
{
    if(m_clipper != nullptr)
        return true;
    const SVGGeometryBox* prevClipShape = nullptr;
    for(auto child = firstChild(); child; child = child->nextSibling()) {
        if(child->style()->isVisibilityHidden())
            continue;
        const SVGGeometryBox* clipShape = nullptr;
        if(auto container = to<SVGTransformableContainerBox>(child)) {
            if(container->element()->tagName() != useTag)
                continue;
            if(container->clipper())
                return true;
            clipShape = to<SVGGeometryBox>(container->firstChild());
        } else {
            if(child->isSVGTextBox())
                return true;
            clipShape = to<SVGGeometryBox>(child);
        }

        if(clipShape == nullptr)
            continue;
        if(prevClipShape || clipShape->clipper())
            return true;
        prevClipShape = clipShape;
    }

    return false;
}

Rect SVGResourceClipperBox::clipBoundingBox(const Box* box) const
{
    auto clipBoundingBox = paintBoundingBox();
    if(element()->clipPathUnits() == SVGUnitsTypeObjectBoundingBox) {
        const auto bbox = box->fillBoundingBox();
        clipBoundingBox.x = clipBoundingBox.x * bbox.w + bbox.x;
        clipBoundingBox.y = clipBoundingBox.y * bbox.h + bbox.y;
        clipBoundingBox.w = clipBoundingBox.w * bbox.w;
        clipBoundingBox.h = clipBoundingBox.h * bbox.h;
    }

    return element()->transform().mapRect(clipBoundingBox);
}

static Transform makeObjectBoundingBoxTransform(const Rect& rect)
{
    return Transform(rect.w, 0, 0, rect.h, rect.x, rect.y);
}

void SVGResourceClipperBox::applyClipPath(const SVGRenderState& state) const
{
    auto transform = element()->transform();
    if(element()->clipPathUnits() == SVGUnitsTypeObjectBoundingBox) {
        transform.multiply(makeObjectBoundingBoxTransform(state.fillBoundingBox()));
    }

    for(auto child = firstChild(); child; child = child->nextSibling()) {
        if(child->style()->isVisibilityHidden())
            continue;
        Transform clipTransform(transform);
        const SVGGeometryBox* clipShape = nullptr;
        if(auto container = to<SVGTransformableContainerBox>(child)) {
            if(container->element()->tagName() != useTag)
                continue;
            clipTransform.multiply(container->localTransform());
            clipShape = to<SVGGeometryBox>(container->firstChild());
        } else {
            clipShape = to<SVGGeometryBox>(child);
        }

        if(clipShape == nullptr)
            continue;
        auto path = clipShape->path().transformed(clipTransform * clipShape->localTransform());
        state->clipPath(path, clipShape->style()->clipRule());
        return;
    }

    state->clipRect(Rect(0, 0, 0, 0));
}

plutogfx_picture_t* SVGResourceClipperBox::recordClipMask(const SVGRenderState& state) const
{
    if(state.hasCycleReference(this))
        return nullptr;
    const auto bounds = state.paintBoundingBox();
    auto canvas = plutogfx_recording_canvas_create(&bounds);
    {
        GraphicsContext context(canvas);
        context.addTransform(element()->transform());
        if(element()->clipPathUnits() == SVGUnitsTypeObjectBoundingBox) {
            context.addTransform(makeObjectBoundingBoxTransform(state.fillBoundingBox()));
        }

        SVGBlendInfo blendInfo(m_clipper, nullptr, 1.f, BlendMode::Normal);
        SVGRenderState newState(blendInfo, this, state, SVGRenderMode::Clipping, context);
        renderChildren(newState);
    }

    auto picture = plutogfx_recording_canvas_finish(canvas);
    plutogfx_canvas_destroy(canvas);
    return picture;
}

SVGResourceMaskerBox::SVGResourceMaskerBox(SVGMaskElement* element, const RefPtr<BoxStyle>& style)
    : SVGResourceContainerBox(element, style)
{
}

Rect SVGResourceMaskerBox::maskBoundingBox(const Box* box) const
{
    auto maskBoundingBox = paintBoundingBox();
    if(element()->maskContentUnits() == SVGUnitsTypeObjectBoundingBox) {
        const auto bbox = box->fillBoundingBox();
        maskBoundingBox.x = maskBoundingBox.x * bbox.w + bbox.x;
        maskBoundingBox.y = maskBoundingBox.y * bbox.h + bbox.y;
        maskBoundingBox.w = maskBoundingBox.w * bbox.w;
        maskBoundingBox.h = maskBoundingBox.h * bbox.h;
    }

    SVGLengthContext lengthContext(element(), element()->maskUnits());
    Rect maskRect = {
        lengthContext.valueForLength(element()->x()),
        lengthContext.valueForLength(element()->y()),
        lengthContext.valueForLength(element()->width()),
        lengthContext.valueForLength(element()->height())
    };

    if(element()->maskUnits() == SVGUnitsTypeObjectBoundingBox) {
        const auto bbox = box->fillBoundingBox();
        maskRect.x = maskRect.x * bbox.w + bbox.x;
        maskRect.y = maskRect.y * bbox.h + bbox.y;
        maskRect.w = maskRect.w * bbox.w;
        maskRect.h = maskRect.h * bbox.h;
    }

    return maskBoundingBox.intersected(maskRect);
}

plutogfx_picture_t* SVGResourceMaskerBox::recordMask(const SVGRenderState& state) const
{
    if(state.hasCycleReference(this))
        return nullptr;
    SVGLengthContext lengthContext(element(), element()->maskUnits());
    Rect maskRect {
        lengthContext.valueForLength(element()->x()),
        lengthContext.valueForLength(element()->y()),
        lengthContext.valueForLength(element()->width()),
        lengthContext.valueForLength(element()->height())
    };

    if(element()->maskUnits() == SVGUnitsTypeObjectBoundingBox) {
        const auto bbox = state.fillBoundingBox();
        maskRect.x = maskRect.x * bbox.w + bbox.x;
        maskRect.y = maskRect.y * bbox.h + bbox.y;
        maskRect.w = maskRect.w * bbox.w;
        maskRect.h = maskRect.h * bbox.h;
    }

    const auto bounds = state.paintBoundingBox();
    auto canvas = plutogfx_recording_canvas_create(&bounds);
    if(!maskRect.isEmpty()) {
        GraphicsContext context(canvas);
        context.clipRect(maskRect);
        if(element()->maskContentUnits() == SVGUnitsTypeObjectBoundingBox) {
            context.addTransform(makeObjectBoundingBoxTransform(state.fillBoundingBox()));
        }

        SVGBlendInfo blendInfo(m_clipper, m_masker, 1.f, BlendMode::Normal);
        SVGRenderState newState(blendInfo, this, state, state.mode(), context);
        renderChildren(newState);
    }

    auto picture = plutogfx_recording_canvas_finish(canvas);
    plutogfx_canvas_destroy(canvas);
    return picture;
}

SVGResourcePaintServerBox::SVGResourcePaintServerBox(SVGElement* element, const RefPtr<BoxStyle>& style)
    : SVGResourceContainerBox(element, style)
{
}

SVGResourcePatternBox::SVGResourcePatternBox(SVGPatternElement* element, const RefPtr<BoxStyle>& style)
    : SVGResourcePaintServerBox(element, style)
{
}

plutogfx_shader_t* SVGResourcePatternBox::getShader(const SVGRenderState& state) const
{
    if(state.hasCycleReference(this))
        return nullptr;
    if(m_attributes.viewBox().isValid() && m_attributes.viewBox().isEmpty())
        return nullptr;
    auto patternContentBox = to<SVGResourcePatternBox>(m_attributes.patternContentElement()->box());
    if(patternContentBox == nullptr || !patternContentBox->firstChild())
        return nullptr;
    SVGLengthContext lengthContext(element(), m_attributes.patternUnits());
    Rect patternRect {
        lengthContext.valueForLength(m_attributes.x()),
        lengthContext.valueForLength(m_attributes.y()),
        lengthContext.valueForLength(m_attributes.width()),
        lengthContext.valueForLength(m_attributes.height())
    };

    if(m_attributes.patternUnits() == SVGUnitsTypeObjectBoundingBox) {
        const auto bbox = state.fillBoundingBox();
        patternRect.x = patternRect.x * bbox.w + bbox.x;
        patternRect.y = patternRect.y * bbox.h + bbox.y;
        patternRect.w = patternRect.w * bbox.w;
        patternRect.h = patternRect.h * bbox.h;
    }

    if(patternRect.isEmpty())
        return nullptr;
    const Rect tileRect(patternRect.size());
    auto canvas = plutogfx_recording_canvas_create(&tileRect);

    GraphicsContext context(canvas);
    if(m_attributes.viewBox().isValid()) {
        context.addTransform(m_attributes.preserveAspectRatio().getTransform(m_attributes.viewBox(), patternRect.size()));
    } else if(m_attributes.patternContentUnits() == SVGUnitsTypeObjectBoundingBox) {
        const auto bbox = state.fillBoundingBox();
        context.scale(bbox.w, bbox.h);
    }

    SVGBlendInfo blendInfo(m_clipper, m_masker, 1.f, BlendMode::Normal);
    SVGRenderState newState(blendInfo, this, state, SVGRenderMode::Painting, context);
    patternContentBox->renderChildren(newState);

    Transform patternTransform(m_attributes.patternTransform());
    patternTransform.translate(patternRect.origin());

    auto picture = plutogfx_recording_canvas_finish(canvas);
    auto shader = plutogfx_shader_create_for_picture(picture, PLUTOGFX_TILE_MODE_REPEAT, &patternTransform);
    plutogfx_picture_destroy(picture);
    plutogfx_canvas_destroy(canvas);
    return shader;
}

void SVGResourcePatternBox::build()
{
    m_attributes = element()->collectPatternAttributes();
    SVGResourcePaintServerBox::build();
}

SVGGradientStopBox::SVGGradientStopBox(SVGStopElement* element, const RefPtr<BoxStyle>& style)
    : Box(element, style)
{
}

SVGResourceGradientBox::SVGResourceGradientBox(SVGGradientElement* element, const RefPtr<BoxStyle>& style)
    : SVGResourcePaintServerBox(element, style)
{
}

SVGResourceLinearGradientBox::SVGResourceLinearGradientBox(SVGLinearGradientElement* element, const RefPtr<BoxStyle>& style)
    : SVGResourceGradientBox(element, style)
{
}

static std::vector<plutogfx_gradient_stop_t> buildGradientStops(const SVGGradientElement* element)
{
    std::vector<plutogfx_gradient_stop_t> gradientStops;
    gradientStops.reserve(2);

    float previousOffset = 0.f;
    for(auto child = element->firstChild(); child; child = child->nextSibling()) {
        if(child->isOfType(svgNs, stopTag)) {
            auto stopElement = static_cast<const SVGStopElement*>(child);
            auto stopColor = stopElement->stopColorIncludingOpacity();
            auto offset = std::max(previousOffset, stopElement->offset());
            gradientStops.push_back({offset, stopColor.value()});
            previousOffset = offset;
        }
    }

    return gradientStops;
}

plutogfx_shader_t* SVGResourceLinearGradientBox::getShader(const SVGRenderState& state) const
{
    auto gradientStops = buildGradientStops(m_attributes.gradientContentElement());

    SVGLengthContext lengthContext(element(), m_attributes.gradientUnits());
    auto x1 = lengthContext.valueForLength(m_attributes.x1());
    auto y1 = lengthContext.valueForLength(m_attributes.y1());
    auto x2 = lengthContext.valueForLength(m_attributes.x2());
    auto y2 = lengthContext.valueForLength(m_attributes.y2());

    auto gradientTransform = m_attributes.gradientTransform();
    if(m_attributes.gradientUnits() == SVGUnitsTypeObjectBoundingBox)
        gradientTransform.postMultiply(makeObjectBoundingBoxTransform(state.fillBoundingBox()));
    return plutogfx_shader_create_linear_gradient(x1, y1, x2, y2, gradientStops.data(), gradientStops.size(),
        static_cast<plutogfx_spread_method_t>(m_attributes.spreadMethod()), &gradientTransform);
}

void SVGResourceLinearGradientBox::build()
{
    m_attributes = element()->collectGradientAttributes();
    SVGResourceGradientBox::build();
}

SVGResourceRadialGradientBox::SVGResourceRadialGradientBox(SVGRadialGradientElement* element, const RefPtr<BoxStyle>& style)
    : SVGResourceGradientBox(element, style)
{
}

plutogfx_shader_t* SVGResourceRadialGradientBox::getShader(const SVGRenderState& state) const
{
    auto gradientStops = buildGradientStops(m_attributes.gradientContentElement());

    SVGLengthContext lengthContext(element(), m_attributes.gradientUnits());
    auto cx = lengthContext.valueForLength(m_attributes.cx());
    auto cy = lengthContext.valueForLength(m_attributes.cy());
    auto r = lengthContext.valueForLength(m_attributes.r());
    auto fx = lengthContext.valueForLength(m_attributes.fx());
    auto fy = lengthContext.valueForLength(m_attributes.fy());

    auto gradientTransform = m_attributes.gradientTransform();
    if(m_attributes.gradientUnits() == SVGUnitsTypeObjectBoundingBox)
        gradientTransform.postMultiply(makeObjectBoundingBoxTransform(state.fillBoundingBox()));
    return plutogfx_shader_create_radial_gradient(cx, cy, r, fx, fy, gradientStops.data(), gradientStops.size(),
        static_cast<plutogfx_spread_method_t>(m_attributes.spreadMethod()), &gradientTransform);
}

void SVGResourceRadialGradientBox::build()
{
    m_attributes = element()->collectGradientAttributes();
    SVGResourceGradientBox::build();
}

} // namespace plutobook
