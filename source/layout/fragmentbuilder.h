/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_FRAGMENTBUILDER_H
#define PLUTOBOOK_FRAGMENTBUILDER_H

#include "box.h"

namespace plutobook {

enum class FragmentType {
    Column,
    Page
};

enum FragmentBoundaryRule { AssociateWithFormerFragment, AssociateWithLatterFragment };

class FragmentBuilder {
public:
    FragmentBuilder() = default;
    virtual ~FragmentBuilder() = default;

    virtual FragmentType fragmentType() const = 0;

    virtual float fragmentHeightForOffset(float offset) const = 0;
    virtual float fragmentRemainingHeightForOffset(float offset, FragmentBoundaryRule rule) const = 0;

    virtual void addForcedFragmentBreak(float offset) {}
    virtual void setFragmentBreak(float offset, float spaceShortage) {}
    virtual void updateMinimumFragmentHeight(float offset, float minHeight) {}

    float nextFragmentBoundary(float offset, FragmentBoundaryRule rule) const;

    float applyForcedFragmentBreak(float offset);

    float applyFragmentBreakBefore(const BoxFrame* child, float offset);
    float applyFragmentBreakAfter(const BoxFrame* child, float offset);
    float applyFragmentBreakInside(const BoxFrame* child, float offset);

    float adjustOffsetInFragmentFlow(float offset, float height, float unbreakableHeight);

    void enterFragment(float offset) { m_fragmentOffset += offset; }
    void leaveFragment(float offset) { m_fragmentOffset -= offset; }

    double fragmentOffset() const { return m_fragmentOffset; }

    bool alwaysBreakBefore(const BoxFrame* child) const;
    bool alwaysBreakAfter(const BoxFrame* child) const;
    bool avoidsBreakInside(const BoxFrame* child) const;

    bool hasForcedBreakBefore(const Box* box) const;
    bool hasForcedBreakAfter(const Box* box) const;

    bool alwaysBreakBetween(BreakBetween between) const;
    bool avoidsBreakInside(BreakInside inside) const;

    bool isAtFragmentFlowStart(float offset) const;

private:
    double m_fragmentOffset = 0;
};

inline bool FragmentBuilder::isAtFragmentFlowStart(float offset) const
{
    return offset + m_fragmentOffset <= kEpsilon;
}

constexpr auto kFragmentBoundaryTolerance = 1.f / 8.f;

constexpr bool isAtFragmentBoundary(float remainingHeight, float fragmentHeight)
{
    return remainingHeight <= fragmentHeight && (remainingHeight <= kEpsilon || fragmentHeight - remainingHeight <= kFragmentBoundaryTolerance);
}

inline bool isPageFragmentainer(const FragmentBuilder* fragmentainer)
{
    return fragmentainer && fragmentainer->fragmentType() == FragmentType::Page;
}

} // namespace plutobook

#endif // PLUTOBOOK_FRAGMENTBUILDER_H
