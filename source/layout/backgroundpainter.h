/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_BACKGROUNDPAINTER_H
#define PLUTOBOOK_BACKGROUNDPAINTER_H

#include "boxstyle.h"

namespace plutobook {

class BoxModel;
class PaintInfo;
class CSSListValue;

class BackgroundPainter {
public:
    explicit BackgroundPainter(const BoxStyle* style);

    void paint(const PaintInfo& info, const Rect& borderRect, const BoxModel* box, bool includeLeftEdge, bool includeRightEdge) const;

private:
    RefPtr<Image> backgroundImageAt(size_t index) const;
    std::pair<BackgroundRepeat, BackgroundRepeat> backgroundRepeatAt(size_t index) const;
    BackgroundAttachment backgroundAttachmentAt(size_t index) const;
    BackgroundBox backgroundOriginAt(size_t index) const;
    BackgroundBox backgroundClipAt(size_t index) const;
    Point backgroundPositionAt(size_t index, float width, float height) const;
    BackgroundSize backgroundSizeAt(size_t index) const;

    void paintLayer(const PaintInfo& info, const Rect& borderRect, const BoxModel* box, const Color& backgroundColor, size_t index, bool includeLeftEdge, bool includeRightEdge) const;
    void paintImage(const PaintInfo& info, const Rect& borderRect, const BoxModel* box, const RefPtr<Image>& backgroundImage, size_t index) const;

    const BoxStyle* m_style;
    const CSSListValue* m_images{nullptr};
    const CSSListValue* m_repeats{nullptr};
    const CSSListValue* m_attachments{nullptr};
    const CSSListValue* m_origins{nullptr};
    const CSSListValue* m_clips{nullptr};
    const CSSListValue* m_positions{nullptr};
    const CSSListValue* m_sizes{nullptr};
};

} // namespace plutobook

#endif // PLUTOBOOK_BACKGROUNDPAINTER_H
