/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "svgboxmodel.h"
#include "svgresourcebox.h"

namespace plutobook {

bool SVGBlendInfo::requiresClipMask() const
{
    return m_clipper && m_clipper->requiresMasking();
}

bool SVGBlendInfo::requiresCompositing(SVGRenderMode mode) const
{
    return mode == SVGRenderMode::Painting && (m_masker || m_opacity < 1.f || m_blendMode > BlendMode::Normal);
}

SVGRenderState::SVGRenderState(const SVGBlendInfo& info, const Box* box, const SVGRenderState& parent, const Transform& localTransform)
    : SVGRenderState(info, box, &parent, parent.mode(), parent.context(), parent.currentTransform() * localTransform)
{
}

SVGRenderState::SVGRenderState(const SVGBlendInfo& info, const Box* box, const SVGRenderState& parent, SVGRenderMode mode, GraphicsContext& context)
    : SVGRenderState(info, box, &parent, mode, context, context.getTransform())
{
}

SVGRenderState::SVGRenderState(const SVGBlendInfo& info, const Box* box, const SVGRenderState* parent, SVGRenderMode mode, GraphicsContext& context, const Transform& currentTransform)
    : m_box(box), m_parent(parent), m_info(info), m_context(context), m_currentTransform(currentTransform)
    , m_mode(mode), m_requiresClipMask(info.requiresClipMask()), m_requiresCompositing(info.requiresCompositing(mode))
{
    m_context.save();
    m_context.setTransform(m_currentTransform);
    if(m_info.clipper() && !m_requiresClipMask)
        m_info.clipper()->applyClipPath(*this);
    if(m_requiresClipMask || m_requiresCompositing)
        m_context.pushLayer();
    if(m_requiresClipMask && m_requiresCompositing && m_info.masker()) {
        m_context.pushLayer();
    }
}

SVGRenderState::~SVGRenderState()
{
    const auto& element = to<SVGElement>(*m_box->node());
    if(m_parent && (element.isLinkSource() || element.isLinkDestination()))
        m_box->paintAnnotation(m_context, m_box->paintBoundingBox());
    if(m_requiresClipMask || m_requiresCompositing) {
        const auto* masker = m_requiresCompositing ? m_info.masker() : nullptr;
        if(m_requiresClipMask && masker) {
            auto clipMask = m_info.clipper()->recordClipMask(*this);
            m_context.popLayer(1.f, BlendMode::Normal, clipMask);
            plutogfx_picture_destroy(clipMask);
        }

        plutogfx_picture_t* mask = nullptr;
        auto maskType = MaskType::Alpha;
        if(masker) {
            mask = masker->recordMask(*this);
            maskType = masker->style()->maskType();
        } else if(m_requiresClipMask) {
            mask = m_info.clipper()->recordClipMask(*this);
        }

        auto opacity = m_requiresCompositing ? m_info.opacity() : 1.f;
        auto blendMode = m_requiresCompositing ? m_info.blendMode() : BlendMode::Normal;
        m_context.popLayer(opacity, blendMode, mask, maskType);
        plutogfx_picture_destroy(mask);
    }

    m_context.restore();
}

bool SVGRenderState::hasCycleReference(const Box* box) const
{
    auto current = this;
    do {
        if(box == current->box())
            return true;
        current = current->parent();
    } while(current);
    return false;
}

std::optional<Paint> SVGPaintServer::getPaint(const SVGRenderState& state) const
{
    if(!isRenderable())
        return std::nullopt;
    if(m_painter == nullptr)
        return Paint(m_color, m_opacity);
    if(auto shader = m_painter->getShader(state))
        return Paint(shader, m_opacity);
    return std::nullopt;
}

SVGBoxModel::SVGBoxModel(SVGElement* element, const RefPtr<BoxStyle>& style)
    : Box(element, style)
{
    setIsInline(false);
}

Rect SVGBoxModel::paintBoundingBox() const
{
    if(m_paintBoundingBox.isValid())
        return m_paintBoundingBox;
    m_paintBoundingBox = strokeBoundingBox();
    assert(m_paintBoundingBox.isValid());
    if(m_clipper)
        m_paintBoundingBox.intersect(m_clipper->clipBoundingBox(this));
    if(m_masker) {
        m_paintBoundingBox.intersect(m_masker->maskBoundingBox(this));
    }

    return m_paintBoundingBox;
}

void SVGBoxModel::build()
{
    m_clipper = element()->getClipper(style()->clipPath());
    m_masker = element()->getMasker(style()->mask());
    Box::build();
}

void SVGBoxModel::layout()
{
    m_paintBoundingBox = Rect::Invalid;
    for(auto child = firstChild(); child; child = child->nextSibling()) {
        if(auto box = to<SVGBoxModel>(child)) {
            box->layout();
        }
    }
}

} // namespace plutobook
