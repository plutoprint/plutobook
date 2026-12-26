/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "box.h"
#include "boxlayer.h"
#include "flexiblebox.h"
#include "listitembox.h"
#include "tablebox.h"
#include "linebox.h"
#include "borderpainter.h"
#include "graphicscontext.h"
#include "imageresource.h"
#include "document.h"

#include <cmath>

namespace plutobook {

Box::Box(Node* node, const RefPtr<BoxStyle>& style)
    : m_node(node), m_style(style)
{
    if(node) {
        node->setBox(this);
    }
}

Box::~Box()
{
    auto child = m_firstChild;
    while(child) {
        auto nextChild = child->nextSibling();
        child->setParentBox(nullptr);
        child->setNextSibling(nullptr);
        child->setPrevSibling(nullptr);
        delete child;
        child = nextChild;
    }

    if(m_parentBox)
        m_parentBox->removeChild(this);
    if(m_node) {
        m_node->setBox(nullptr);
    }
}

void Box::addChild(Box* newChild)
{
    appendChild(newChild);
}

void Box::insertChild(Box* newChild, Box* nextChild)
{
    if(nextChild == nullptr) {
        appendChild(newChild);
        return;
    }

    assert(nextChild->parentBox() == this);
    assert(newChild->parentBox() == nullptr);
    assert(newChild->nextSibling() == nullptr);
    assert(newChild->prevSibling() == nullptr);

    auto prevChild = nextChild->prevSibling();
    nextChild->setPrevSibling(newChild);
    assert(m_lastChild != prevChild);
    if(prevChild == nullptr) {
        assert(m_firstChild == nextChild);
        m_firstChild = newChild;
    } else {
        assert(m_firstChild != nextChild);
        prevChild->setNextSibling(newChild);
    }

    newChild->setParentBox(this);
    newChild->setNextSibling(nextChild);
    newChild->setPrevSibling(prevChild);
}

void Box::appendChild(Box* newChild)
{
    assert(newChild->parentBox() == nullptr);
    assert(newChild->nextSibling() == nullptr);
    assert(newChild->prevSibling() == nullptr);
    newChild->setParentBox(this);
    if(m_lastChild == nullptr) {
        assert(m_firstChild == nullptr);
        m_firstChild = m_lastChild = newChild;
        return;
    }

    newChild->setPrevSibling(m_lastChild);
    m_lastChild->setNextSibling(newChild);
    m_lastChild = newChild;
}

void Box::removeChild(Box* child)
{
    assert(child->parentBox() == this);
    auto nextChild = child->nextSibling();
    auto prevChild = child->prevSibling();
    if(nextChild)
        nextChild->setPrevSibling(prevChild);
    if(prevChild) {
        prevChild->setNextSibling(nextChild);
    }

    if(m_firstChild == child)
        m_firstChild = nextChild;
    if(m_lastChild == child) {
        m_lastChild = prevChild;
    }

    child->setParentBox(nullptr);
    child->setPrevSibling(nullptr);
    child->setNextSibling(nullptr);
}

void Box::moveChildrenTo(Box* newParent)
{
    auto child = m_firstChild;
    while(child) {
        auto nextChild = child->nextSibling();
        removeChild(child);
        newParent->appendChild(child);
        child = nextChild;
    }
}

Box* Box::create(Node* node, const RefPtr<BoxStyle>& style)
{
    if(style->pseudoType() == PseudoType::Marker) {
        if(style->listStylePosition() == ListStylePosition::Inside)
            return new (style->heap()) InsideListMarkerBox(style);
        return new (style->heap()) OutsideListMarkerBox(style);
    }

    switch(style->display()) {
    case Display::Inline:
        return new (style->heap()) InlineBox(node, style);
    case Display::Block:
    case Display::InlineBlock:
        return new (style->heap()) BlockFlowBox(node, style);
    case Display::Flex:
    case Display::InlineFlex:
        return new (style->heap()) FlexibleBox(node, style);
    case Display::Table:
    case Display::InlineTable:
        return new (style->heap()) TableBox(node, style);
    case Display::ListItem:
        return new (style->heap()) ListItemBox(node, style);
    case Display::TableCell:
        return new (style->heap()) TableCellBox(node, style);
    case Display::TableRow:
        return new (style->heap()) TableRowBox(node, style);
    case Display::TableCaption:
        return new (style->heap()) TableCaptionBox(node, style);
    case Display::TableColumn:
    case Display::TableColumnGroup:
        return new (style->heap()) TableColumnBox(node, style);
    case Display::TableRowGroup:
    case Display::TableHeaderGroup:
    case Display::TableFooterGroup:
        return new (style->heap()) TableSectionBox(node, style);
    default:
        assert(false);
    }

    return nullptr;
}

Box* Box::createAnonymous(Display display, const BoxStyle* parentStyle)
{
    auto newBox = create(nullptr, BoxStyle::create(parentStyle, display));
    newBox->setIsAnonymous(true);
    return newBox;
}

BlockFlowBox* Box::createAnonymousBlock(const BoxStyle* parentStyle)
{
    auto newStyle = BoxStyle::create(parentStyle, Display::Block);
    auto newBlock = new (newStyle->heap()) BlockFlowBox(nullptr, newStyle);
    newBlock->setIsAnonymousBlock(true);
    newBlock->setIsAnonymous(true);
    return newBlock;
}

bool Box::canContainPositionedBox(const Box* box) const
{
    if(box->style()->position() == Position::Absolute)
        return m_canContainFixedPositionedBoxes || style()->position() != Position::Static;
    assert(box->style()->position() == Position::Fixed);
    return m_canContainFixedPositionedBoxes;
}

BlockBox* Box::containingBlock() const
{
    auto parent = parentBox();
    if(!isPositioned()) {
        while(parent && !parent->isBlockBox())
            parent = parent->parentBox();
        return to<BlockBox>(parent);
    }

    while(parent && !parent->canContainPositionedBox(this)) {
        parent = parent->parentBox();
    }

    if(parent && !parent->isBlockBox())
        parent = parent->containingBlock();
    while(parent && parent->isAnonymous())
        parent = parent->containingBlock();
    return to<BlockBox>(parent);
}

BoxModel* Box::containingBox() const
{
    auto parent = parentBox();
    if(isPositioned()) {
        while(parent && !parent->canContainPositionedBox(this)) {
            parent = parent->parentBox();
        }
    }

    return to<BoxModel>(parent);
}

BoxLayer* Box::enclosingLayer() const
{
    for(auto current = this; current; current = current->parentBox()) {
        if(current->hasLayer()) {
            return to<BoxModel>(*current).layer();
        }
    }

    return nullptr;
}

BoxView* Box::view() const
{
    return document()->box();
}

bool Box::isBodyBox() const
{
    return m_node && m_node->isOfType(xhtmlNs, bodyTag);
}

bool Box::isRootBox() const
{
    return m_node && m_node->isRootNode();
}

void Box::paintLinkDestination(GraphicsContext& context, const Rect& rect) const
{
    const auto* element = to<Element>(m_node);
    if(element && element->isLinkDestination()) {
        context.addDest(element->id(), rect.origin());
    }
}

void Box::paintLinkSource(GraphicsContext& context, const Rect& rect) const
{
    const auto* element = to<Element>(m_node);
    if(element && element->isLinkSource()) {
        const auto& baseUrl = element->document()->baseUrl();
        auto completeUrl = element->getUrlAttribute(hrefAttr);
        auto fragmentName = completeUrl.fragment();
        if(!fragmentName.empty() && equalsIgnoringFragment(completeUrl, baseUrl)) {
            context.addLink(fragmentName, rect);
        } else {
            context.addLink(completeUrl.value(), rect);
        }
    }
}

void Box::paintAnnotation(GraphicsContext& context, const Rect& rect) const
{
    paintLinkDestination(context, rect);
    paintLinkSource(context, rect);
}

static bool startsOnPage(const PaintInfo& info, const Rect& rect)
{
    const auto& pageRect = info.rect();
    return rect.y < pageRect.bottom() && (rect.y >= pageRect.y || pageRect.y <= 0.f);
}

void Box::paintAnnotation(const PaintInfo& info, const Rect& rect) const
{
    if(startsOnPage(info, rect))
        paintLinkDestination(*info, rect);
    if(!style()->isVisibilityHidden()) {
        paintLinkSource(*info, rect);
    }
}

static bool isRepeatedOnPages(const Box* box)
{
    while(box) {
        if(box->isFixedPositioned() || box->isPageMarginBox())
            return true;
        if(box->isTableHeader() || box->isTableFooter())
            return true;
        box = box->parentBox();
    }

    return false;
}

void Box::paintBookmark(const PaintInfo& info, const Rect& rect) const
{
    if(style()->isVisibilityHidden())
        return;
    const auto* element = to<Element>(m_node);
    if(element == nullptr || !startsOnPage(info, rect))
        return;
    const auto* bookmark = document()->getBookmark(element);
    if(bookmark == nullptr || isRepeatedOnPages(this))
        return;
    info->addBookmark(bookmark->title, bookmark->level, bookmark->open, bookmark->order, rect.origin());
}

void Box::build()
{
    auto child = m_firstChild;
    while(child) {
        child->build();
        child = child->nextSibling();
    }
}

static void writeIndent(std::ostream& o, int indent)
{
    for(int i = 0; i < indent; i++) {
        o << ' ';
    }
}

static void writeNewline(std::ostream& o)
{
    o << '\n';
}

void Box::serializeStartTag(std::ostream& o, int indent, bool selfClosing, const Box* box, const LineBox* line)
{
    writeIndent(o, indent);

    o << '<' << (line ? line->name() : box->name());
    if(auto element = to<Element>(box->node())) {
        o << ':' << element->tagName();
        if(element->hasID()) {
            o << '#' << element->id();
        }
    } else {
        switch(box->style()->pseudoType()) {
        case PseudoType::Before:
            o << "::before";
            break;
        case PseudoType::After:
            o << "::after";
            break;
        case PseudoType::Marker:
            o << "::marker";
            break;
        case PseudoType::FirstLetter:
            o << "::first-letter";
            break;
        default:
            break;
        }
    }

    if(box->isAnonymous())
        o << " anonymous";
    if(box->isPositioned() && !box->isBoxView()) {
        o << " positioned";
    } else if(box->isFloating()) {
        o << " floating";
    }

    auto rect = line ? line->rect() : box->paintBoundingBox();
    if(!rect.isEmpty()) {
        o << " rect=\'";
        o << rect.x;
        o << ' ';
        o << rect.y;
        o << ' ';
        o << rect.w;
        o << ' ';
        o << rect.h;
        o << '\'';
    }

    if(selfClosing) {
        o << "/>";
    } else {
        o << '>';
        if(!line || !line->isTextLineBox()) {
            writeNewline(o);
        }
    }
}

void Box::serializeEndTag(std::ostream& o, int indent, bool selfClosing, const Box* box, const LineBox* line)
{
    if(selfClosing) {
        writeNewline(o);
    } else {
        auto name = line ? line->name() : box->name();
        if(!line || !line->isTextLineBox()) {
            writeIndent(o, indent);
        }

        o << "</" << name << ">\n";
    }
}

void Box::serialize(std::ostream& o, int indent) const
{
    serializeStartTag(o, indent, !m_firstChild, this, nullptr);
    serializeChildren(o, indent + 2);
    serializeEndTag(o, indent, !m_firstChild, this, nullptr);
}

void Box::serializeChildren(std::ostream& o, int indent) const
{
    auto child = m_firstChild;
    while(child) {
        child->serialize(o, indent);
        child = child->nextSibling();
    }
}

BoxModel::BoxModel(Node* node, const RefPtr<BoxStyle>& style)
    : Box(node, style)
{
    setIsInline(style->isDisplayInlineType());
}

BoxModel::~BoxModel() = default;

void BoxModel::addChild(Box* newChild)
{
    if(!newChild->isTableCellBox() && !newChild->isTableRowBox()
        && !newChild->isTableCaptionBox() && !newChild->isTableColumnBox()
        && !newChild->isTableSectionBox()) {
        appendChild(newChild);
        return;
    }

    auto lastTable = lastChild();
    if(lastTable && lastTable->isAnonymous() && lastTable->isTableBox()) {
        lastTable->addChild(newChild);
        return;
    }

    auto newTable = createAnonymous(Display::Table, style());
    appendChild(newTable);
    newTable->addChild(newChild);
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

void BoxModel::paintBackgroundImage(const PaintInfo& info, const Rect& borderRect, const BoxStyle* backgroundStyle, const RefPtr<Image>& backgroundImage) const
{
    Rect positioningArea(0, 0, borderRect.w, borderRect.h);
    auto backgroundOrigin = backgroundStyle->backgroundOrigin();
    if(backgroundOrigin == BackgroundBox::PaddingBox || backgroundOrigin == BackgroundBox::ContentBox) {
        auto topWidth = borderTop();
        auto rightWidth = borderRight();
        auto bottomWidth = borderBottom();
        auto leftWidth = borderLeft();
        if(backgroundOrigin == BackgroundBox::ContentBox) {
            topWidth += paddingTop();
            rightWidth += paddingRight();
            bottomWidth += paddingBottom();
            leftWidth += paddingLeft();
        }

        positioningArea.shrink(topWidth, rightWidth, bottomWidth, leftWidth);
    }

    auto tileSize = computeBackgroundImageTileSize(backgroundImage, backgroundStyle->backgroundSize(), positioningArea.size());
    if(tileSize.isEmpty())
        return;
    auto backgroundPosition = backgroundStyle->backgroundPosition();
    const Point positionOffset = {
        backgroundPosition.x().calcMin(positioningArea.w - tileSize.w),
        backgroundPosition.y().calcMin(positioningArea.h - tileSize.h)
    };

    Rect tileRect(tileSize);
    Rect destRect(borderRect);

    auto backgroundRepeat = backgroundStyle->backgroundRepeat();
    if(backgroundRepeat == BackgroundRepeat::Repeat || backgroundRepeat == BackgroundRepeat::RepeatX) {
        tileRect.x = tileRect.w - std::fmod(positionOffset.x + positioningArea.x, tileRect.w);
    } else {
        destRect.x += std::max(0.f, positionOffset.x + positioningArea.x);
        tileRect.x = -std::min(0.f, positionOffset.x + positioningArea.x);
        destRect.w = tileRect.w - tileRect.x;
    }

    if(backgroundRepeat == BackgroundRepeat::Repeat || backgroundRepeat == BackgroundRepeat::RepeatY) {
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

void BoxModel::paintBackgroundStyle(const PaintInfo& info, const Rect& borderRect, const BoxStyle* backgroundStyle, bool includeLeftEdge, bool includeRightEdge) const
{
    auto backgroundColor = backgroundStyle->backgroundColor();
    auto backgroundImage = backgroundStyle->backgroundImage();
    if(backgroundImage == nullptr && !backgroundColor.alpha())
        return;
    auto clipRect = style()->getBorderRoundedRect(borderRect, includeLeftEdge, includeRightEdge);
    auto backgroundClip = backgroundStyle->backgroundClip();
    if(backgroundClip == BackgroundBox::PaddingBox || backgroundClip == BackgroundBox::ContentBox) {
        auto topWidth = borderTop();
        auto rightWidth = borderRight();
        auto bottomWidth = borderBottom();
        auto leftWidth = borderLeft();
        if(backgroundClip == BackgroundBox::ContentBox) {
            topWidth += paddingTop();
            rightWidth += paddingRight();
            bottomWidth += paddingBottom();
            leftWidth += paddingLeft();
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

    info->fillRect(borderRect, backgroundColor);
    if(backgroundImage) {
        paintBackgroundImage(info, borderRect, backgroundStyle, backgroundImage);
    }

    if(clipping) {
        info->restore();
    }
}

void BoxModel::paintBackground(const PaintInfo& info, const Rect& borderRect, bool includeLeftEdge, bool includeRightEdge) const
{
    if(!isBackgroundStolen()) {
        paintBackgroundStyle(info, borderRect, style(), includeLeftEdge, includeRightEdge);
    }
}

void BoxModel::paintBorder(const PaintInfo& info, const Rect& borderRect, bool includeLeftEdge, bool includeRightEdge) const
{
    BorderPainter::paintBorder(info, borderRect, style(), includeLeftEdge, includeRightEdge);
}

void BoxModel::paintOutline(const PaintInfo& info, const Rect& borderRect) const
{
    if(!style()->isVisibilityHidden())
        BorderPainter::paintOutline(info, borderRect, style());
    paintAnnotation(info, borderRect);
}

void BoxModel::paint(const PaintInfo& info, const Point& offset, PaintPhase phase)
{
    assert(false);
}

void BoxModel::paintLayer(GraphicsContext& context, const Rect& rect)
{
    m_layer->paint(context, rect);
}

void BoxModel::updateLayerGeometry()
{
    m_layer->updateGeometry();
}

Point BoxModel::relativePositionOffset() const
{
    auto container = containingBlock();
    auto availableWidth = containingBlockWidthForContent(container);
    auto availableHeight = containingBlockHeightForContent(container);

    auto leftLength = style()->left();
    auto rightLength = style()->right();
    auto topLength = style()->top();
    auto bottomLength = style()->bottom();

    Point offset;
    if(!leftLength.isAuto() && (rightLength.isAuto() || container->style()->isLeftToRightDirection())) {
        offset.x = leftLength.calc(availableWidth);
    } else if(!rightLength.isAuto()) {
        offset.x = -rightLength.calc(availableWidth);
    }

    if(!topLength.isAuto() && (availableHeight || !topLength.isPercent())) {
        offset.y = topLength.calc(availableHeight.value_or(0.f));
    } else if(!bottomLength.isAuto() && (availableHeight || !bottomLength.isPercent())) {
        offset.y = -bottomLength.calc(availableHeight.value_or(0.f));
    }

    if(isContinuation() && isAnonymousBlock()) {
        auto prevBlock = prevSibling();
        assert(prevBlock && prevBlock->isAnonymousBlock());

        auto inlineBox = to<InlineBox>(prevBlock->lastChild());
        while(inlineBox && inlineBox->hasContinuation()) {
            if(inlineBox->isRelativePositioned())
                offset += inlineBox->relativePositionOffset();
            inlineBox = to<InlineBox>(inlineBox->lastChild());
        }
    }

    return offset;
}

float BoxModel::containingBlockWidthForPositioned(const BoxModel* container) const
{
    if(container->isBoxView())
        return document()->containerWidth();
    if(auto box = to<BoxFrame>(container))
        return box->paddingBoxWidth();
    return to<InlineBox>(*container).innerPaddingBoxWidth();
}

float BoxModel::containingBlockHeightForPositioned(const BoxModel* container) const
{
    if(container->isBoxView())
        return document()->containerHeight();
    if(auto box = to<BoxFrame>(container))
        return box->paddingBoxHeight();
    return to<InlineBox>(*container).innerPaddingBoxHeight();
}

float BoxModel::containingBlockWidthForContent(const BlockBox* container) const
{
    if(isTableCaptionBox())
        return container->width();
    return container->availableWidth();
}

std::optional<float> BoxModel::containingBlockHeightForContent(const BlockBox* container) const
{
    return container->availableHeight();
}

void BoxModel::updateMarginWidths(float containerWidth)
{
    m_marginTop = style()->marginTop().calcMin(containerWidth);
    m_marginBottom = style()->marginBottom().calcMin(containerWidth);
    m_marginLeft = style()->marginLeft().calcMin(containerWidth);
    m_marginRight = style()->marginRight().calcMin(containerWidth);
}

void BoxModel::updatePaddingWidths(float containerWidth)
{
    if(isBorderCollapsed()) {
        m_paddingTop = m_paddingBottom = 0;
        m_paddingLeft = m_paddingRight = 0;
    } else {
        m_paddingTop = style()->paddingTop().calcMin(containerWidth);
        m_paddingBottom = style()->paddingBottom().calcMin(containerWidth);
        m_paddingLeft = style()->paddingLeft().calcMin(containerWidth);
        m_paddingRight = style()->paddingRight().calcMin(containerWidth);
    }
}

void BoxModel::updateMarginAndPaddingWidths(float containerWidth)
{
    updateMarginWidths(containerWidth);
    updatePaddingWidths(containerWidth);
}

void BoxModel::computeBorderWidths(float& borderTop, float& borderBottom, float& borderLeft, float& borderRight) const
{
    assert(!isBorderCollapsed());
    auto [top, right, bottom, left] = style()->getBorderWidths();
    borderTop = top;
    borderRight = right;
    borderBottom = bottom;
    borderLeft = left;
}

float BoxModel::borderTop() const
{
    if(m_borderTop < 0)
        computeBorderWidths(m_borderTop, m_borderBottom, m_borderLeft, m_borderRight);
    return m_borderTop;
}

float BoxModel::borderBottom() const
{
    if(m_borderBottom < 0)
        computeBorderWidths(m_borderTop, m_borderBottom, m_borderLeft, m_borderRight);
    return m_borderBottom;
}

float BoxModel::borderLeft() const
{
    if(m_borderLeft < 0)
        computeBorderWidths(m_borderTop, m_borderBottom, m_borderLeft, m_borderRight);
    return m_borderLeft;
}

float BoxModel::borderRight() const
{
    if(m_borderRight < 0)
        computeBorderWidths(m_borderTop, m_borderBottom, m_borderLeft, m_borderRight);
    return m_borderRight;
}

void BoxModel::build()
{
    if(requiresLayer()) {
        assert(!hasLayer());
        m_layer = BoxLayer::create(this);
        setHasLayer(true);
    }

    Box::build();
}

BoxFrame::BoxFrame(Node* node, const RefPtr<BoxStyle>& style)
    : BoxModel(node, style)
{
    setHasTransform(style->hasTransform());
    setCanContainFixedPositionedBoxes(hasTransform());
    switch(style->position()) {
    case Position::Static:
    case Position::Relative:
        setIsPositioned(false);
        break;
    default:
        setIsPositioned(true);
        break;
    }

    setIsOverflowHidden(style->isOverflowHidden());
    switch(style->floating()) {
    case Float::None:
        setIsFloating(false);
        break;
    default:
        setIsFloating(true);
        break;
    }
}

bool BoxFrame::requiresLayer() const
{
    return isPositioned() || isRelativePositioned() || isOverflowHidden() || hasColumnFlowBox() || style()->isStackingContext();
}

bool BoxFrame::isStretchedFlexItem(bool isRowDirection) const
{
    if(!isFlexItem())
        return false;
    auto parent = parentBox();
    assert(parent && parent->isFlexibleBox());
    auto parentStyle = parent->style();

    if(isRowDirection != parentStyle->isRowFlexDirection())
        return false;
    if(parentStyle->flexWrap() != FlexWrap::Nowrap) {
        return false;
    }

    auto marginStartLength = isRowDirection ? style()->marginTop() : style()->marginLeft();
    auto marginEndLength = isRowDirection ? style()->marginBottom(): style()->marginRight();
    if(marginStartLength.isAuto() || marginEndLength.isAuto()) {
        return false;
    }

    auto alignSelf = style()->alignSelf();
    if(alignSelf == AlignItem::Auto)
        alignSelf = parentStyle->alignItems();
    return alignSelf == AlignItem::Stretch;
}

bool BoxFrame::isStretchedRowFlexItem() const
{
    return isStretchedFlexItem(true);
}

bool BoxFrame::isStretchedColumnFlexItem() const
{
    return isStretchedFlexItem(false);
}

bool BoxFrame::isColumnFlexItem() const
{
    return isFlexItem() && parentBox()->style()->isColumnFlexDirection();
}

BoxFrame::~BoxFrame() = default;

void BoxFrame::setLine(std::unique_ptr<ReplacedLineBox> line)
{
    m_line = std::move(line);
}

bool BoxFrame::isOverrideHeightDefinite() const
{
    assert(hasOverrideHeight());
    if(isTableCellBox())
        return style()->height().isFixed() || !containingBlock()->style()->height().isAuto();
    if(isColumnFlexItem()) {
        auto flexBasis = style()->flexBasis();
        if(flexBasis.isAuto())
            flexBasis = style()->height();
        return flexBasis.isFixed() || containingBlock()->availableHeight();
    }

    return true;
}

std::pair<float, float> BoxFrame::computePreferredWidths() const
{
    return {0, 0};
}

void BoxFrame::computeIntrinsicWidths(float& minWidth, float& maxWidth) const
{
    assert(false);
}

float BoxFrame::minIntrinsicWidth() const
{
    if(m_minIntrinsicWidth < 0) {
        m_minIntrinsicWidth = m_maxIntrinsicWidth = 0;
        computeIntrinsicWidths(m_minIntrinsicWidth, m_maxIntrinsicWidth);
    }

    return m_minIntrinsicWidth;
}

float BoxFrame::maxIntrinsicWidth() const
{
    if(m_maxIntrinsicWidth < 0) {
        m_minIntrinsicWidth = m_maxIntrinsicWidth = 0;
        computeIntrinsicWidths(m_minIntrinsicWidth, m_maxIntrinsicWidth);
    }

    return m_maxIntrinsicWidth;
}

float BoxFrame::adjustBorderBoxWidth(float width) const
{
    if(style()->boxSizing() == BoxSizing::ContentBox)
        return width + borderAndPaddingWidth();
    return std::max(width, borderAndPaddingWidth());
}

float BoxFrame::adjustBorderBoxHeight(float height) const
{
    if(style()->boxSizing() == BoxSizing::ContentBox)
        return height + borderAndPaddingHeight();
    return std::max(height, borderAndPaddingHeight());
}

float BoxFrame::adjustContentBoxWidth(float width) const
{
    if(style()->boxSizing() == BoxSizing::BorderBox)
        width -= borderAndPaddingWidth();
    return std::max(0.f, width);
}

float BoxFrame::adjustContentBoxHeight(float height) const
{
    if(style()->boxSizing() == BoxSizing::BorderBox)
        height -= borderAndPaddingHeight();
    return std::max(0.f, height);
}

void BoxFrame::computeHorizontalStaticDistance(Length& leftLength, Length& rightLength, const BoxModel* container, float containerWidth) const
{
    if(!leftLength.isAuto() || !rightLength.isAuto())
        return;
    auto parent = parentBox();
    if(parent->style()->direction() == Direction::Ltr) {
        auto staticPosition = layer()->staticLeft() - container->borderLeft();
        for(; parent && parent != container; parent = parent->containingBox()) {
            if(auto box = to<BoxFrame>(parent)) {
                staticPosition += box->x();
                if(box->isRelativePositioned()) {
                    staticPosition += box->relativePositionOffset().x;
                }
            }
        }

        leftLength = Length(Length::Type::Fixed, staticPosition);
    } else {
        auto staticPosition = layer()->staticLeft() + containerWidth + container->borderLeft();
        while(parent && !parent->isBoxFrame())
            parent = parent->parentBox();
        if(auto box = to<BoxFrame>(parent))
            staticPosition -= box->width();
        for(; parent && parent != container; parent = parent->containingBox()) {
            if(auto box = to<BoxFrame>(parent)) {
                staticPosition -= box->x();
                if(box->isRelativePositioned()) {
                    staticPosition -= box->relativePositionOffset().x;
                }
            }
        }

        rightLength = Length(Length::Type::Fixed, staticPosition);
    }
}

void BoxFrame::computeVerticalStaticDistance(Length& topLength, Length& bottomLength, const BoxModel* container) const
{
    if(topLength.isAuto() && bottomLength.isAuto()) {
        topLength = Length(Length::Type::Fixed, computeStaticTop(container));
    } else if(isAbsolutePositioned() && container->isPaginatedView()) {
        auto pageHeight = document()->containerHeight();
        if(pageHeight > 0.f) {
            auto staticTop = computeStaticTop(container);
            auto pageOffset = std::floor(staticTop / pageHeight) * pageHeight;
            if(pageOffset > 0) {
                if(!topLength.isAuto())
                    topLength = Length(Length::Type::Fixed, topLength.calc(pageHeight) + pageOffset);
                if(!bottomLength.isAuto()) {
                    bottomLength = Length(Length::Type::Fixed, bottomLength.calc(pageHeight) - pageOffset);
                }
            }
        }
    }
}

float BoxFrame::computeStaticTop(const BoxModel* container) const
{
    auto staticTop = layer()->staticTop() - container->borderTop();
    for(auto parent = parentBox(); parent && parent != container; parent = parent->containingBox()) {
        if(auto box = to<BoxFrame>(parent)) {
            staticTop += box->y();
            if(box->isRelativePositioned()) {
                staticTop += box->relativePositionOffset().y;
            }
        }
    }

    return staticTop;
}

void BoxFrame::computeHorizontalMargins(float& marginLeft, float& marginRight, float childWidth) const
{
    if(isFlexItem() || isTableCellBox())
        return;
    auto container = containingBlock();
    auto containerWidth = containingBlockWidthForContent(container);

    auto marginLeftLength = style()->marginLeft();
    auto marginRightLength = style()->marginRight();
    if(isInline() || isFloating()) {
        marginLeft = marginLeftLength.calcMin(containerWidth);
        marginRight = marginRightLength.calcMin(containerWidth);
        return;
    }

    if(auto block = to<BlockFlowBox>(container)) {
        if(block->containsFloats() && avoidsFloats()) {
            containerWidth = block->availableWidthForLine(y());
        }
    }

    if(childWidth < containerWidth) {
        if(marginLeftLength.isAuto() && marginRightLength.isAuto()) {
            marginLeft = std::max(0.f, (containerWidth - childWidth) / 2.f);
            marginRight = containerWidth - childWidth - marginLeft;
            return;
        }

        if(marginRightLength.isAuto()) {
            marginLeft = marginLeftLength.calc(containerWidth);
            marginRight = containerWidth - childWidth - marginLeft;
            return;
        }

        if(marginLeftLength.isAuto()) {
            marginRight = marginRightLength.calc(containerWidth);
            marginLeft = containerWidth - childWidth - marginRight;
            return;
        }
    }

    marginLeft = marginLeftLength.calcMin(containerWidth);
    marginRight = marginRightLength.calcMin(containerWidth);
}

void BoxFrame::computeVerticalMargins(float& marginTop, float& marginBottom) const
{
    if(isFlexItem() || isTableCellBox())
        return;
    auto containerWidth = containingBlockWidthForContent();
    marginTop = style()->marginTop().calcMin(containerWidth);
    marginBottom = style()->marginBottom().calcMin(containerWidth);
}

bool BoxFrame::sizesWidthToFitContent() const
{
    if(isFloating() || isInline())
        return true;
    if(isFlexItem())
        return !isStretchedColumnFlexItem();
    return isTableBox();
}

float BoxFrame::shrinkToFitWidth(float availableWidth) const
{
    return std::min(maxIntrinsicWidth(), std::max(availableWidth, minIntrinsicWidth()));
}

float BoxFrame::computeStretchFitWidth() const
{
    if(isPositioned()) {
        auto container = containingBox();
        auto containerWidth = containingBlockWidthForPositioned(container);

        auto leftLength = style()->left();
        auto rightLength = style()->right();
        computeHorizontalStaticDistance(leftLength, rightLength, container, containerWidth);

        auto marginLeft = style()->marginLeft().calcMin(containerWidth);
        auto marginRight = style()->marginRight().calcMin(containerWidth);
        auto insetWidth = leftLength.calcMin(containerWidth) + rightLength.calcMin(containerWidth);
        return std::max(0.f, containerWidth - insetWidth - marginLeft - marginRight - borderAndPaddingWidth());
    }

    auto container = containingBlock();
    auto containerWidth = containingBlockWidthForContent(container);
    auto marginLeft = style()->marginLeft().calcMin(containerWidth);
    auto marginRight = style()->marginRight().calcMin(containerWidth);

    auto width = containerWidth - marginLeft - marginRight;
    if(auto block = to<BlockFlowBox>(container)) {
        if(block->containsFloats() && !isInline() && !isFloating() && avoidsFloats()) {
            width = block->shrinkWidthToAvoidFloats(width, marginLeft, marginRight, y());
        }
    }

    return std::max(0.f, width - borderAndPaddingWidth());
}

float BoxFrame::computeIntrinsicWidthUsing(const Length& widthLength) const
{
    if(widthLength.isMinContent())
        return minIntrinsicWidth();
    if(widthLength.isMaxContent()) {
        return maxIntrinsicWidth();
    }

    return shrinkToFitWidth(computeStretchFitWidth());
}

std::optional<float> BoxFrame::computeWidthUsing(const Length& widthLength) const
{
    if(widthLength.isFixed())
        return adjustContentBoxWidth(widthLength.value());
    if(widthLength.isPercent()) {
        if(isPositioned())
            return adjustContentBoxWidth(widthLength.calc(containingBlockWidthForPositioned()));
        return adjustContentBoxWidth(widthLength.calc(containingBlockWidthForContent()));
    }

    if(widthLength.isIntrinsic())
        return computeIntrinsicWidthUsing(widthLength);
    return std::nullopt;
}

std::optional<float> BoxFrame::computeHeightUsing(const Length& heightLength) const
{
    if(heightLength.isFixed())
        return adjustContentBoxHeight(heightLength.value());
    if(heightLength.isPercent()) {
        if(isPositioned())
            return adjustContentBoxHeight(heightLength.calc(containingBlockHeightForPositioned()));
        if(auto availableHeight = containingBlockHeightForContent()) {
            return adjustContentBoxHeight(heightLength.calc(availableHeight.value()));
        }
    }

    return std::nullopt;
}

float BoxFrame::constrainWidth(float width) const
{
    if(auto maxWidth = computeWidthUsing(style()->maxWidth()))
        width = std::min(width, maxWidth.value());
    if(auto minWidth = computeWidthUsing(style()->minWidth()))
        width = std::max(width, minWidth.value());
    if(isTableBox())
        width = std::max(width, minIntrinsicWidth());
    return std::max(0.f, width);
}

float BoxFrame::constrainHeight(float height) const
{
    if(auto maxHeight = computeHeightUsing(style()->maxHeight()))
        height = std::min(height, maxHeight.value());
    if(auto minHeight = computeHeightUsing(style()->minHeight()))
        height = std::max(height, minHeight.value());
    return std::max(0.f, height);
}

void BoxFrame::computeWidth(float& x, float& width, float& marginLeft, float& marginRight) const
{
    assert(false);
}

void BoxFrame::computeHeight(float& y, float& height, float& marginTop, float& marginBottom) const
{
    assert(false);
}

void BoxFrame::updateWidth()
{
    computeWidth(m_x, m_width, m_marginLeft, m_marginRight);
}

void BoxFrame::updateHeight()
{
    computeHeight(m_y, m_height, m_marginTop, m_marginBottom);
}

float BoxFrame::maxMarginTop(bool positive) const
{
    return positive ? std::max(0.f, m_marginTop) : -std::min(0.f, m_marginTop);
}

float BoxFrame::maxMarginBottom(bool positive) const
{
    return positive ? std::max(0.f, m_marginBottom) : -std::min(0.f, m_marginBottom);
}

float BoxFrame::collapsedMarginTop() const
{
    return maxMarginTop(true) - maxMarginTop(false);
}

float BoxFrame::collapsedMarginBottom() const
{
    return maxMarginBottom(true) - maxMarginBottom(false);
}

void BoxFrame::updateOverflowRect()
{
    Rect borderRect(0, 0, m_width, m_height);
    auto outlineEdge = style()->getOutlineEdge();
    if(outlineEdge.isRenderable()) {
        borderRect.inflate(outlineEdge.width() + style()->outlineOffset());
    }

    m_overflowTop = std::min(0.f, borderRect.y);
    m_overflowBottom = std::max(m_height, borderRect.bottom());
    m_overflowLeft = std::min(0.f, borderRect.x);
    m_overflowRight = std::max(m_width, borderRect.right());
}

void BoxFrame::addOverflowRect(const BoxFrame* child, float dx, float dy)
{
    if(child->hasLayer())
        return;
    auto overflowRect = child->visualOverflowRect();
    overflowRect.translate(dx, dy);
    addOverflowRect(overflowRect);
}

void BoxFrame::addOverflowRect(float top, float bottom, float left, float right)
{
    m_overflowTop = std::min(top, m_overflowTop);
    m_overflowBottom = std::max(bottom, m_overflowBottom);
    m_overflowLeft = std::min(left, m_overflowLeft);
    m_overflowRight = std::max(right, m_overflowRight);
}

void BoxFrame::addOverflowRect(const Rect& overflowRect)
{
    addOverflowRect(overflowRect.y, overflowRect.bottom(), overflowRect.x, overflowRect.right());
}

void BoxFrame::paintOutlines(const PaintInfo& info, const Point& offset)
{
    Rect borderRect(offset, size());
    paintOutline(info, borderRect);
    paintBookmark(info, borderRect);
}

void BoxFrame::paintDecorations(const PaintInfo& info, const Point& offset)
{
    Rect borderRect(offset, size());
    paintBackground(info, borderRect);
    paintBorder(info, borderRect);
}

void BoxFrame::layout(FragmentBuilder* fragmentainer)
{
    assert(false);
}

} // namespace plutobook
