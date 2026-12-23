/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "fragmentbuilder.h"

#include <cmath>

namespace plutobook {

float FragmentBuilder::nextFragmentBoundary(float offset, FragmentBoundaryRule rule) const
{
    auto remainingHeight = fragmentRemainingHeightForOffset(offset, rule);
    auto boundary = offset + remainingHeight;
    if(boundary - offset < remainingHeight)
        boundary = std::nextafter(boundary, boundary + 1.f);
    return boundary;
}

float FragmentBuilder::applyForcedFragmentBreak(float offset)
{
    auto fragmentHeight = fragmentHeightForOffset(offset);
    addForcedFragmentBreak(offset);
    if(fragmentHeight > 0.f) {
        auto rule = AssociateWithFormerFragment;
        if(isAtFragmentFlowStart(offset))
            rule = AssociateWithLatterFragment;
        offset = nextFragmentBoundary(offset, rule);
    }

    return offset;
}

float FragmentBuilder::applyFragmentBreakBefore(const BoxFrame* child, float offset)
{
    if(!alwaysBreakBefore(child))
        return offset;
    return applyForcedFragmentBreak(offset);
}

float FragmentBuilder::applyFragmentBreakAfter(const BoxFrame* child, float offset)
{
    if(!alwaysBreakAfter(child))
        return offset;
    return applyForcedFragmentBreak(offset);
}

float FragmentBuilder::applyFragmentBreakInside(const BoxFrame* child, float offset)
{
    if(!avoidsBreakInside(child))
        return offset;
    return adjustOffsetInFragmentFlow(offset, child->height(), child->height());
}

float FragmentBuilder::adjustOffsetInFragmentFlow(float offset, float height, float unbreakableHeight)
{
    auto fragmentHeight = fragmentHeightForOffset(offset);
    if(unbreakableHeight > 0.f)
        updateMinimumFragmentHeight(offset, unbreakableHeight);
    if(fragmentHeight <= 0.f)
        return offset;
    auto remainingHeight = fragmentRemainingHeightForOffset(offset, AssociateWithLatterFragment);
    auto isAtFragmentStart = isNearlyEqual(remainingHeight, fragmentHeight);
    if(height <= remainingHeight + kEpsilon) {
        if(isAtFragmentStart && !isAtFragmentFlowStart(offset))
            setFragmentBreak(offset, height);
        return offset;
    }

    setFragmentBreak(offset, height - remainingHeight);
    if(!isAtFragmentStart && unbreakableHeight > remainingHeight + kEpsilon && unbreakableHeight <= fragmentHeight + kEpsilon)
        return nextFragmentBoundary(offset, AssociateWithLatterFragment);
    return offset;
}

static bool hasInFlowContentBefore(const Box* box)
{
    while(box) {
        const auto* parent = box->parentBox();
        if(parent == nullptr)
            return false;
        if(!box->isFirstInFlowChild())
            return true;
        if(parent->isFloatingOrPositioned() || parent->isMultiColumnFlowBox())
            return false;
        box = parent;
    }

    return false;
}

static bool hasInFlowContentAfter(const Box* box)
{
    while(box) {
        const auto* parent = box->parentBox();
        if(parent == nullptr)
            return false;
        if(!box->isLastInFlowChild())
            return true;
        if(parent->isFloatingOrPositioned() || parent->isMultiColumnFlowBox())
            return false;
        box = parent;
    }

    return false;
}

static bool hasBlockLevelChildren(const Box* box)
{
    if(box->isBlockFlowBox())
        return !box->isChildrenInline();
    return box->isFlexibleBox() || box->isTableBox()
        || box->isTableSectionBox() || box->isTableRowBox();
}

static bool receivesPropagatedBreaks(const Box* box)
{
    const auto* parent = box->parentBox();
    if(parent == nullptr)
        return true;
    if(box->isFloatingOrPositioned() || box->isMultiColumnFlowBox())
        return false;
    return hasBlockLevelChildren(box) && hasBlockLevelChildren(parent);
}

static bool propagatesBreakBefore(const Box* box)
{
    if(auto parent = box->parentBox())
        return box->isFirstInFlowChild() && receivesPropagatedBreaks(parent);
    return false;
}

static bool propagatesBreakAfter(const Box* box)
{
    if(auto parent = box->parentBox())
        return box->isLastInFlowChild() && receivesPropagatedBreaks(parent);
    return false;
}

bool FragmentBuilder::hasForcedBreakBefore(const Box* box) const
{
    if(alwaysBreakBetween(box->style()->breakBefore()))
        return true;
    if(receivesPropagatedBreaks(box)) {
        for(auto child = box->firstChild(); child; child = child->nextSibling()) {
            if(child->isFirstInFlowChild() && hasForcedBreakBefore(child)) {
                return true;
            }
        }
    }

    return false;
}

bool FragmentBuilder::hasForcedBreakAfter(const Box* box) const
{
    if(alwaysBreakBetween(box->style()->breakAfter()))
        return true;
    if(receivesPropagatedBreaks(box)) {
        for(auto child = box->lastChild(); child; child = child->prevSibling()) {
            if(child->isLastInFlowChild() && hasForcedBreakAfter(child)) {
                return true;
            }
        }
    }

    return false;
}

bool FragmentBuilder::alwaysBreakBefore(const BoxFrame* child) const
{
    return !propagatesBreakBefore(child) && hasForcedBreakBefore(child) && hasInFlowContentBefore(child);
}

bool FragmentBuilder::alwaysBreakAfter(const BoxFrame* child) const
{
    return !propagatesBreakAfter(child) && hasForcedBreakAfter(child) && hasInFlowContentAfter(child);
}

bool FragmentBuilder::avoidsBreakInside(const BoxFrame* child) const
{
    return child->isReplaced() || avoidsBreakInside(child->style()->breakInside());
}

bool FragmentBuilder::alwaysBreakBetween(BreakBetween between) const
{
    if(fragmentType() == FragmentType::Column)
        return between == BreakBetween::Column;
    return between >= BreakBetween::Page;
}

bool FragmentBuilder::avoidsBreakInside(BreakInside inside) const
{
    if(fragmentType() == FragmentType::Page)
        return inside == BreakInside::Avoid || inside == BreakInside::AvoidPage;
    return inside == BreakInside::Avoid || inside == BreakInside::AvoidColumn;
}

} // namespace plutobook
