/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "cssproperty.h"
#include "cssparser.h"
#include "document.h"
#include "boxstyle.h"
#include "imageresource.h"
#include "styleimage.h"
#include "stringutils.h"

#include <cmath>

namespace plutobook {

constexpr bool isCustomPropertyName(std::string_view name)
{
    return name.length() > 2 && name[0] == '-' && name[1] == '-';
}

CSSPropertyID CSSProperty::id(std::string_view name)
{
    if(isCustomPropertyName(name))
        return CSSPropertyID::Custom;
    static const struct {
        const char* name;
        CSSPropertyID value;
    } table[] = {
        {"-pluto-lang", CSSPropertyID::Lang},
        {"-pluto-page-scale", CSSPropertyID::PageScale},
        {"-pluto-shrink-to-fit", CSSPropertyID::ShrinkToFit},
        {"additive-symbols", CSSPropertyID::AdditiveSymbols},
        {"align-content", CSSPropertyID::AlignContent},
        {"align-items", CSSPropertyID::AlignItems},
        {"align-self", CSSPropertyID::AlignSelf},
        {"alignment-baseline", CSSPropertyID::AlignmentBaseline},
        {"background", CSSPropertyID::Background},
        {"background-attachment", CSSPropertyID::BackgroundAttachment},
        {"background-clip", CSSPropertyID::BackgroundClip},
        {"background-color", CSSPropertyID::BackgroundColor},
        {"background-image", CSSPropertyID::BackgroundImage},
        {"background-origin", CSSPropertyID::BackgroundOrigin},
        {"background-position", CSSPropertyID::BackgroundPosition},
        {"background-repeat", CSSPropertyID::BackgroundRepeat},
        {"background-size", CSSPropertyID::BackgroundSize},
        {"baseline-shift", CSSPropertyID::BaselineShift},
        {"block-size", CSSPropertyID::BlockSize},
        {"bookmark-label", CSSPropertyID::BookmarkLabel},
        {"bookmark-level", CSSPropertyID::BookmarkLevel},
        {"bookmark-state", CSSPropertyID::BookmarkState},
        {"border", CSSPropertyID::Border},
        {"border-block", CSSPropertyID::BorderBlock},
        {"border-block-color", CSSPropertyID::BorderBlockColor},
        {"border-block-end", CSSPropertyID::BorderBlockEnd},
        {"border-block-end-color", CSSPropertyID::BorderBlockEndColor},
        {"border-block-end-style", CSSPropertyID::BorderBlockEndStyle},
        {"border-block-end-width", CSSPropertyID::BorderBlockEndWidth},
        {"border-block-start", CSSPropertyID::BorderBlockStart},
        {"border-block-start-color", CSSPropertyID::BorderBlockStartColor},
        {"border-block-start-style", CSSPropertyID::BorderBlockStartStyle},
        {"border-block-start-width", CSSPropertyID::BorderBlockStartWidth},
        {"border-block-style", CSSPropertyID::BorderBlockStyle},
        {"border-block-width", CSSPropertyID::BorderBlockWidth},
        {"border-bottom", CSSPropertyID::BorderBottom},
        {"border-bottom-color", CSSPropertyID::BorderBottomColor},
        {"border-bottom-left-radius", CSSPropertyID::BorderBottomLeftRadius},
        {"border-bottom-right-radius", CSSPropertyID::BorderBottomRightRadius},
        {"border-bottom-style", CSSPropertyID::BorderBottomStyle},
        {"border-bottom-width", CSSPropertyID::BorderBottomWidth},
        {"border-collapse", CSSPropertyID::BorderCollapse},
        {"border-color", CSSPropertyID::BorderColor},
        {"border-end-end-radius", CSSPropertyID::BorderEndEndRadius},
        {"border-end-start-radius", CSSPropertyID::BorderEndStartRadius},
        {"border-horizontal-spacing", CSSPropertyID::BorderHorizontalSpacing},
        {"border-inline", CSSPropertyID::BorderInline},
        {"border-inline-color", CSSPropertyID::BorderInlineColor},
        {"border-inline-end", CSSPropertyID::BorderInlineEnd},
        {"border-inline-end-color", CSSPropertyID::BorderInlineEndColor},
        {"border-inline-end-style", CSSPropertyID::BorderInlineEndStyle},
        {"border-inline-end-width", CSSPropertyID::BorderInlineEndWidth},
        {"border-inline-start", CSSPropertyID::BorderInlineStart},
        {"border-inline-start-color", CSSPropertyID::BorderInlineStartColor},
        {"border-inline-start-style", CSSPropertyID::BorderInlineStartStyle},
        {"border-inline-start-width", CSSPropertyID::BorderInlineStartWidth},
        {"border-inline-style", CSSPropertyID::BorderInlineStyle},
        {"border-inline-width", CSSPropertyID::BorderInlineWidth},
        {"border-left", CSSPropertyID::BorderLeft},
        {"border-left-color", CSSPropertyID::BorderLeftColor},
        {"border-left-style", CSSPropertyID::BorderLeftStyle},
        {"border-left-width", CSSPropertyID::BorderLeftWidth},
        {"border-radius", CSSPropertyID::BorderRadius},
        {"border-right", CSSPropertyID::BorderRight},
        {"border-right-color", CSSPropertyID::BorderRightColor},
        {"border-right-style", CSSPropertyID::BorderRightStyle},
        {"border-right-width", CSSPropertyID::BorderRightWidth},
        {"border-spacing", CSSPropertyID::BorderSpacing},
        {"border-start-end-radius", CSSPropertyID::BorderStartEndRadius},
        {"border-start-start-radius", CSSPropertyID::BorderStartStartRadius},
        {"border-style", CSSPropertyID::BorderStyle},
        {"border-top", CSSPropertyID::BorderTop},
        {"border-top-color", CSSPropertyID::BorderTopColor},
        {"border-top-left-radius", CSSPropertyID::BorderTopLeftRadius},
        {"border-top-right-radius", CSSPropertyID::BorderTopRightRadius},
        {"border-top-style", CSSPropertyID::BorderTopStyle},
        {"border-top-width", CSSPropertyID::BorderTopWidth},
        {"border-vertical-spacing", CSSPropertyID::BorderVerticalSpacing},
        {"border-width", CSSPropertyID::BorderWidth},
        {"bottom", CSSPropertyID::Bottom},
        {"box-sizing", CSSPropertyID::BoxSizing},
        {"break-after", CSSPropertyID::BreakAfter},
        {"break-before", CSSPropertyID::BreakBefore},
        {"break-inside", CSSPropertyID::BreakInside},
        {"caption-side", CSSPropertyID::CaptionSide},
        {"clear", CSSPropertyID::Clear},
        {"clip", CSSPropertyID::Clip},
        {"clip-path", CSSPropertyID::ClipPath},
        {"clip-rule", CSSPropertyID::ClipRule},
        {"color", CSSPropertyID::Color},
        {"column-break-after", CSSPropertyID::ColumnBreakAfter},
        {"column-break-before", CSSPropertyID::ColumnBreakBefore},
        {"column-break-inside", CSSPropertyID::ColumnBreakInside},
        {"column-count", CSSPropertyID::ColumnCount},
        {"column-fill", CSSPropertyID::ColumnFill},
        {"column-gap", CSSPropertyID::ColumnGap},
        {"column-rule", CSSPropertyID::ColumnRule},
        {"column-rule-color", CSSPropertyID::ColumnRuleColor},
        {"column-rule-style", CSSPropertyID::ColumnRuleStyle},
        {"column-rule-width", CSSPropertyID::ColumnRuleWidth},
        {"column-span", CSSPropertyID::ColumnSpan},
        {"column-width", CSSPropertyID::ColumnWidth},
        {"columns", CSSPropertyID::Columns},
        {"content", CSSPropertyID::Content},
        {"counter-increment", CSSPropertyID::CounterIncrement},
        {"counter-reset", CSSPropertyID::CounterReset},
        {"counter-set", CSSPropertyID::CounterSet},
        {"cx", CSSPropertyID::Cx},
        {"cy", CSSPropertyID::Cy},
        {"direction", CSSPropertyID::Direction},
        {"display", CSSPropertyID::Display},
        {"dominant-baseline", CSSPropertyID::DominantBaseline},
        {"empty-cells", CSSPropertyID::EmptyCells},
        {"fallback", CSSPropertyID::Fallback},
        {"fill", CSSPropertyID::Fill},
        {"fill-opacity", CSSPropertyID::FillOpacity},
        {"fill-rule", CSSPropertyID::FillRule},
        {"flex", CSSPropertyID::Flex},
        {"flex-basis", CSSPropertyID::FlexBasis},
        {"flex-direction", CSSPropertyID::FlexDirection},
        {"flex-flow", CSSPropertyID::FlexFlow},
        {"flex-grow", CSSPropertyID::FlexGrow},
        {"flex-shrink", CSSPropertyID::FlexShrink},
        {"flex-wrap", CSSPropertyID::FlexWrap},
        {"float", CSSPropertyID::Float},
        {"font", CSSPropertyID::Font},
        {"font-family", CSSPropertyID::FontFamily},
        {"font-feature-settings", CSSPropertyID::FontFeatureSettings},
        {"font-kerning", CSSPropertyID::FontKerning},
        {"font-size", CSSPropertyID::FontSize},
        {"font-stretch", CSSPropertyID::FontStretch},
        {"font-style", CSSPropertyID::FontStyle},
        {"font-variant", CSSPropertyID::FontVariant},
        {"font-variant-caps", CSSPropertyID::FontVariantCaps},
        {"font-variant-east-asian", CSSPropertyID::FontVariantEastAsian},
        {"font-variant-emoji", CSSPropertyID::FontVariantEmoji},
        {"font-variant-ligatures", CSSPropertyID::FontVariantLigatures},
        {"font-variant-numeric", CSSPropertyID::FontVariantNumeric},
        {"font-variant-position", CSSPropertyID::FontVariantPosition},
        {"font-variation-settings", CSSPropertyID::FontVariationSettings},
        {"font-weight", CSSPropertyID::FontWeight},
        {"gap", CSSPropertyID::Gap},
        {"height", CSSPropertyID::Height},
        {"hyphenate-character", CSSPropertyID::HyphenateCharacter},
        {"hyphens", CSSPropertyID::Hyphens},
        {"inline-size", CSSPropertyID::InlineSize},
        {"inset", CSSPropertyID::Inset},
        {"inset-block", CSSPropertyID::InsetBlock},
        {"inset-block-end", CSSPropertyID::InsetBlockEnd},
        {"inset-block-start", CSSPropertyID::InsetBlockStart},
        {"inset-inline", CSSPropertyID::InsetInline},
        {"inset-inline-end", CSSPropertyID::InsetInlineEnd},
        {"inset-inline-start", CSSPropertyID::InsetInlineStart},
        {"justify-content", CSSPropertyID::JustifyContent},
        {"left", CSSPropertyID::Left},
        {"letter-spacing", CSSPropertyID::LetterSpacing},
        {"line-height", CSSPropertyID::LineHeight},
        {"list-style", CSSPropertyID::ListStyle},
        {"list-style-image", CSSPropertyID::ListStyleImage},
        {"list-style-position", CSSPropertyID::ListStylePosition},
        {"list-style-type", CSSPropertyID::ListStyleType},
        {"margin", CSSPropertyID::Margin},
        {"margin-block", CSSPropertyID::MarginBlock},
        {"margin-block-end", CSSPropertyID::MarginBlockEnd},
        {"margin-block-start", CSSPropertyID::MarginBlockStart},
        {"margin-bottom", CSSPropertyID::MarginBottom},
        {"margin-inline", CSSPropertyID::MarginInline},
        {"margin-inline-end", CSSPropertyID::MarginInlineEnd},
        {"margin-inline-start", CSSPropertyID::MarginInlineStart},
        {"margin-left", CSSPropertyID::MarginLeft},
        {"margin-right", CSSPropertyID::MarginRight},
        {"margin-top", CSSPropertyID::MarginTop},
        {"marker", CSSPropertyID::Marker},
        {"marker-end", CSSPropertyID::MarkerEnd},
        {"marker-mid", CSSPropertyID::MarkerMid},
        {"marker-start", CSSPropertyID::MarkerStart},
        {"mask", CSSPropertyID::Mask},
        {"mask-type", CSSPropertyID::MaskType},
        {"max-block-size", CSSPropertyID::MaxBlockSize},
        {"max-height", CSSPropertyID::MaxHeight},
        {"max-inline-size", CSSPropertyID::MaxInlineSize},
        {"max-width", CSSPropertyID::MaxWidth},
        {"min-block-size", CSSPropertyID::MinBlockSize},
        {"min-height", CSSPropertyID::MinHeight},
        {"min-inline-size", CSSPropertyID::MinInlineSize},
        {"min-width", CSSPropertyID::MinWidth},
        {"mix-blend-mode", CSSPropertyID::MixBlendMode},
        {"negative", CSSPropertyID::Negative},
        {"object-fit", CSSPropertyID::ObjectFit},
        {"object-position", CSSPropertyID::ObjectPosition},
        {"opacity", CSSPropertyID::Opacity},
        {"order", CSSPropertyID::Order},
        {"orphans", CSSPropertyID::Orphans},
        {"outline", CSSPropertyID::Outline},
        {"outline-color", CSSPropertyID::OutlineColor},
        {"outline-offset", CSSPropertyID::OutlineOffset},
        {"outline-style", CSSPropertyID::OutlineStyle},
        {"outline-width", CSSPropertyID::OutlineWidth},
        {"overflow", CSSPropertyID::Overflow},
        {"overflow-wrap", CSSPropertyID::OverflowWrap},
        {"pad", CSSPropertyID::Pad},
        {"padding", CSSPropertyID::Padding},
        {"padding-block", CSSPropertyID::PaddingBlock},
        {"padding-block-end", CSSPropertyID::PaddingBlockEnd},
        {"padding-block-start", CSSPropertyID::PaddingBlockStart},
        {"padding-bottom", CSSPropertyID::PaddingBottom},
        {"padding-inline", CSSPropertyID::PaddingInline},
        {"padding-inline-end", CSSPropertyID::PaddingInlineEnd},
        {"padding-inline-start", CSSPropertyID::PaddingInlineStart},
        {"padding-left", CSSPropertyID::PaddingLeft},
        {"padding-right", CSSPropertyID::PaddingRight},
        {"padding-top", CSSPropertyID::PaddingTop},
        {"page", CSSPropertyID::Page},
        {"page-break-after", CSSPropertyID::PageBreakAfter},
        {"page-break-before", CSSPropertyID::PageBreakBefore},
        {"page-break-inside", CSSPropertyID::PageBreakInside},
        {"paint-order", CSSPropertyID::PaintOrder},
        {"position", CSSPropertyID::Position},
        {"prefix", CSSPropertyID::Prefix},
        {"quotes", CSSPropertyID::Quotes},
        {"r", CSSPropertyID::R},
        {"range", CSSPropertyID::Range},
        {"right", CSSPropertyID::Right},
        {"row-gap", CSSPropertyID::RowGap},
        {"rx", CSSPropertyID::Rx},
        {"ry", CSSPropertyID::Ry},
        {"size", CSSPropertyID::Size},
        {"src", CSSPropertyID::Src},
        {"stop-color", CSSPropertyID::StopColor},
        {"stop-opacity", CSSPropertyID::StopOpacity},
        {"stroke", CSSPropertyID::Stroke},
        {"stroke-dasharray", CSSPropertyID::StrokeDasharray},
        {"stroke-dashoffset", CSSPropertyID::StrokeDashoffset},
        {"stroke-linecap", CSSPropertyID::StrokeLinecap},
        {"stroke-linejoin", CSSPropertyID::StrokeLinejoin},
        {"stroke-miterlimit", CSSPropertyID::StrokeMiterlimit},
        {"stroke-opacity", CSSPropertyID::StrokeOpacity},
        {"stroke-width", CSSPropertyID::StrokeWidth},
        {"suffix", CSSPropertyID::Suffix},
        {"symbols", CSSPropertyID::Symbols},
        {"system", CSSPropertyID::System},
        {"tab-size", CSSPropertyID::TabSize},
        {"table-layout", CSSPropertyID::TableLayout},
        {"text-align", CSSPropertyID::TextAlign},
        {"text-anchor", CSSPropertyID::TextAnchor},
        {"text-decoration", CSSPropertyID::TextDecoration},
        {"text-decoration-color", CSSPropertyID::TextDecorationColor},
        {"text-decoration-line", CSSPropertyID::TextDecorationLine},
        {"text-decoration-style", CSSPropertyID::TextDecorationStyle},
        {"text-indent", CSSPropertyID::TextIndent},
        {"text-orientation", CSSPropertyID::TextOrientation},
        {"text-overflow", CSSPropertyID::TextOverflow},
        {"text-transform", CSSPropertyID::TextTransform},
        {"text-underline-offset", CSSPropertyID::TextUnderlineOffset},
        {"top", CSSPropertyID::Top},
        {"transform", CSSPropertyID::Transform},
        {"transform-origin", CSSPropertyID::TransformOrigin},
        {"unicode-bidi", CSSPropertyID::UnicodeBidi},
        {"unicode-range", CSSPropertyID::UnicodeRange},
        {"vector-effect", CSSPropertyID::VectorEffect},
        {"vertical-align", CSSPropertyID::VerticalAlign},
        {"visibility", CSSPropertyID::Visibility},
        {"white-space", CSSPropertyID::WhiteSpace},
        {"widows", CSSPropertyID::Widows},
        {"width", CSSPropertyID::Width},
        {"word-break", CSSPropertyID::WordBreak},
        {"word-spacing", CSSPropertyID::WordSpacing},
        {"word-wrap", CSSPropertyID::OverflowWrap},
        {"writing-mode", CSSPropertyID::WritingMode},
        {"x", CSSPropertyID::X},
        {"y", CSSPropertyID::Y},
        {"z-index", CSSPropertyID::ZIndex}
    };

    char lowerName[64];
    if(name.length() >= sizeof(lowerName))
        return CSSPropertyID::Unknown;
    for(size_t i = 0; i < name.length(); ++i)
        lowerName[i] = toLower(name[i]);
    lowerName[name.length()] = '\0';

    auto compare_func = [](const auto& item, const char* name) {
        return std::strcmp(item.name, name) < 0;
    };

    auto it = std::lower_bound(table, std::end(table), lowerName, compare_func);
    if(it != std::end(table) && std::strcmp(it->name, lowerName) == 0)
        return it->value;
    return CSSPropertyID::Unknown;
}

CSSShorthand CSSProperty::shorthand(CSSPropertyID id)
{
    switch(id) {
    case CSSPropertyID::BorderColor: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderTopColor,
            CSSPropertyID::BorderRightColor,
            CSSPropertyID::BorderBottomColor,
            CSSPropertyID::BorderLeftColor
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderInlineColor: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderInlineStartColor,
            CSSPropertyID::BorderInlineEndColor
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderBlockColor: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderBlockStartColor,
            CSSPropertyID::BorderBlockEndColor
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderStyle: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderTopStyle,
            CSSPropertyID::BorderRightStyle,
            CSSPropertyID::BorderBottomStyle,
            CSSPropertyID::BorderLeftStyle
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderInlineStyle: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderInlineStartStyle,
            CSSPropertyID::BorderInlineEndStyle
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderBlockStyle: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderBlockStartStyle,
            CSSPropertyID::BorderBlockEndStyle
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderWidth: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderTopWidth,
            CSSPropertyID::BorderRightWidth,
            CSSPropertyID::BorderBottomWidth,
            CSSPropertyID::BorderLeftWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderInlineWidth: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderInlineStartWidth,
            CSSPropertyID::BorderInlineEndWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderBlockWidth: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderBlockStartWidth,
            CSSPropertyID::BorderBlockEndWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderTop: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderTopColor,
            CSSPropertyID::BorderTopStyle,
            CSSPropertyID::BorderTopWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderRight: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderRightColor,
            CSSPropertyID::BorderRightStyle,
            CSSPropertyID::BorderRightWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderBottom: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderBottomColor,
            CSSPropertyID::BorderBottomStyle,
            CSSPropertyID::BorderBottomWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderLeft: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderLeftColor,
            CSSPropertyID::BorderLeftStyle,
            CSSPropertyID::BorderLeftWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Border: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderTopWidth,
            CSSPropertyID::BorderRightWidth,
            CSSPropertyID::BorderBottomWidth,
            CSSPropertyID::BorderLeftWidth,
            CSSPropertyID::BorderTopStyle,
            CSSPropertyID::BorderRightStyle,
            CSSPropertyID::BorderBottomStyle,
            CSSPropertyID::BorderLeftStyle,
            CSSPropertyID::BorderTopColor,
            CSSPropertyID::BorderRightColor,
            CSSPropertyID::BorderBottomColor,
            CSSPropertyID::BorderLeftColor
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderInlineStart: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderInlineStartWidth,
            CSSPropertyID::BorderInlineStartStyle,
            CSSPropertyID::BorderInlineStartColor
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderInlineEnd: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderInlineEndWidth,
            CSSPropertyID::BorderInlineEndStyle,
            CSSPropertyID::BorderInlineEndColor
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderBlockStart: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderBlockStartWidth,
            CSSPropertyID::BorderBlockStartStyle,
            CSSPropertyID::BorderBlockStartColor
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderBlockEnd: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderBlockEndWidth,
            CSSPropertyID::BorderBlockEndStyle,
            CSSPropertyID::BorderBlockEndColor
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderInline: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderInlineStartColor,
            CSSPropertyID::BorderInlineStartStyle,
            CSSPropertyID::BorderInlineStartWidth,
            CSSPropertyID::BorderInlineEndColor,
            CSSPropertyID::BorderInlineEndStyle,
            CSSPropertyID::BorderInlineEndWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderBlock: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderBlockStartColor,
            CSSPropertyID::BorderBlockStartStyle,
            CSSPropertyID::BorderBlockStartWidth,
            CSSPropertyID::BorderBlockEndColor,
            CSSPropertyID::BorderBlockEndStyle,
            CSSPropertyID::BorderBlockEndWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderRadius: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderTopLeftRadius,
            CSSPropertyID::BorderTopRightRadius,
            CSSPropertyID::BorderBottomRightRadius,
            CSSPropertyID::BorderBottomLeftRadius
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::BorderSpacing: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BorderHorizontalSpacing,
            CSSPropertyID::BorderVerticalSpacing
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Padding: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::PaddingTop,
            CSSPropertyID::PaddingRight,
            CSSPropertyID::PaddingBottom,
            CSSPropertyID::PaddingLeft
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::PaddingInline: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::PaddingInlineStart,
            CSSPropertyID::PaddingInlineEnd
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::PaddingBlock: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::PaddingBlockStart,
            CSSPropertyID::PaddingBlockEnd
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Margin: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::MarginTop,
            CSSPropertyID::MarginRight,
            CSSPropertyID::MarginBottom,
            CSSPropertyID::MarginLeft
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::MarginInline: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::MarginInlineStart,
            CSSPropertyID::MarginInlineEnd
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::MarginBlock: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::MarginBlockStart,
            CSSPropertyID::MarginBlockEnd
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Inset: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::Top,
            CSSPropertyID::Right,
            CSSPropertyID::Bottom,
            CSSPropertyID::Left
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::InsetInline: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::InsetInlineStart,
            CSSPropertyID::InsetInlineEnd
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::InsetBlock: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::InsetBlockStart,
            CSSPropertyID::InsetBlockEnd
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Outline: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::OutlineColor,
            CSSPropertyID::OutlineStyle,
            CSSPropertyID::OutlineWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Background: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::BackgroundColor,
            CSSPropertyID::BackgroundImage,
            CSSPropertyID::BackgroundRepeat,
            CSSPropertyID::BackgroundAttachment,
            CSSPropertyID::BackgroundOrigin,
            CSSPropertyID::BackgroundClip,
            CSSPropertyID::BackgroundPosition,
            CSSPropertyID::BackgroundSize
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::ListStyle: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::ListStyleType,
            CSSPropertyID::ListStylePosition,
            CSSPropertyID::ListStyleImage
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::ColumnRule: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::ColumnRuleColor,
            CSSPropertyID::ColumnRuleStyle,
            CSSPropertyID::ColumnRuleWidth
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::FlexFlow: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::FlexDirection,
            CSSPropertyID::FlexWrap
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Flex: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::FlexGrow,
            CSSPropertyID::FlexShrink,
            CSSPropertyID::FlexBasis
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Gap: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::RowGap,
            CSSPropertyID::ColumnGap
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Columns: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::ColumnWidth,
            CSSPropertyID::ColumnCount
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Font: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::FontStyle,
            CSSPropertyID::FontWeight,
            CSSPropertyID::FontVariantCaps,
            CSSPropertyID::FontStretch,
            CSSPropertyID::FontSize,
            CSSPropertyID::LineHeight,
            CSSPropertyID::FontFamily
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::FontVariant: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::FontVariantCaps,
            CSSPropertyID::FontVariantEastAsian,
            CSSPropertyID::FontVariantEmoji,
            CSSPropertyID::FontVariantLigatures,
            CSSPropertyID::FontVariantNumeric,
            CSSPropertyID::FontVariantPosition
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::TextDecoration: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::TextDecorationLine,
            CSSPropertyID::TextDecorationStyle,
            CSSPropertyID::TextDecorationColor
        };

        return CSSShorthand(data);
    }

    case CSSPropertyID::Marker: {
        static const CSSPropertyID data[] = {
            CSSPropertyID::MarkerStart,
            CSSPropertyID::MarkerMid,
            CSSPropertyID::MarkerEnd
        };

        return CSSShorthand(data);
    }

    default:
        return CSSShorthand();
    }
}

CSSLengthResolver::CSSLengthResolver(const Document* document)
    : m_style(nullptr), m_document(document)
{
}

CSSLengthResolver::CSSLengthResolver(const BoxStyle* style)
    : m_style(style), m_document(style->document())
{
}

float CSSLengthResolver::resolveLength(const CSSValue& value, float available) const
{
    if(is<CSSLengthValue>(value))
        return resolveLength(to<CSSLengthValue>(value));
    return to<CSSCalcValue>(value).evaluate(this, available);
}

float CSSLengthResolver::resolveLength(const CSSLengthValue& length) const
{
    return resolveLength(length.value(), length.unit());
}

float CSSLengthResolver::resolveLength(float value, CSSLengthUnit unit) const
{
    switch(unit) {
    case CSSLengthUnit::None:
    case CSSLengthUnit::Pixels:
        return value;
    case CSSLengthUnit::ViewportWidth:
        return value * viewportWidth() / 100.f;
    case CSSLengthUnit::ViewportHeight:
        return value * viewportHeight() / 100.f;
    case CSSLengthUnit::ViewportMin:
        return value * viewportMin() / 100.f;
    case CSSLengthUnit::ViewportMax:
        return value * viewportMax() / 100.f;
    case CSSLengthUnit::Ems:
        return value * emFontSize();
    case CSSLengthUnit::Rems:
        return value * remFontSize();
    case CSSLengthUnit::Exs:
        return value * exFontSize();
    case CSSLengthUnit::Rexs:
        return value * rexFontSize();
    case CSSLengthUnit::Chs:
        return value * chFontSize();
    case CSSLengthUnit::Rchs:
        return value * rchFontSize();
    case CSSLengthUnit::Ics:
        return value * icFontSize();
    case CSSLengthUnit::Rics:
        return value * ricFontSize();
    case CSSLengthUnit::Caps:
        return value * capFontSize();
    case CSSLengthUnit::Rcaps:
        return value * rcapFontSize();
    case CSSLengthUnit::Lhs:
        return value * lineHeight();
    case CSSLengthUnit::Rlhs:
        return value * rootLineHeight();
    default:
        assert(false);
    }

    return 0.f;
}

float CSSLengthResolver::emFontSize() const
{
    if(m_style)
        return m_style->fontSize();
    return 0.f;
}

float CSSLengthResolver::remFontSize() const
{
    if(auto style = m_document->rootStyle())
        return style->fontSize();
    return 0.f;
}

float CSSLengthResolver::exFontSize() const
{
    if(m_style)
        return m_style->exFontSize();
    return 0.f;
}

float CSSLengthResolver::rexFontSize() const
{
    if(auto style = m_document->rootStyle())
        return style->exFontSize();
    return 0.f;
}

float CSSLengthResolver::chFontSize() const
{
    if(m_style)
        return m_style->chFontSize();
    return 0.f;
}

float CSSLengthResolver::rchFontSize() const
{
    if(auto style = m_document->rootStyle())
        return style->chFontSize();
    return 0.f;
}

float CSSLengthResolver::icFontSize() const
{
    if(m_style)
        return m_style->icFontSize();
    return 0.f;
}

float CSSLengthResolver::ricFontSize() const
{
    if(auto style = m_document->rootStyle())
        return style->icFontSize();
    return 0.f;
}

float CSSLengthResolver::capFontSize() const
{
    if(m_style)
        return m_style->capFontSize();
    return 0.f;
}

float CSSLengthResolver::rcapFontSize() const
{
    if(auto style = m_document->rootStyle())
        return style->capFontSize();
    return 0.f;
}

float CSSLengthResolver::lineHeight() const
{
    if(m_style)
        return m_style->lineHeightValue();
    return 0.f;
}

float CSSLengthResolver::rootLineHeight() const
{
    if(auto style = m_document->rootStyle())
        return style->lineHeightValue();
    return 0.f;
}

float CSSLengthResolver::viewportWidth() const
{
    return m_document->viewportWidth();
}

float CSSLengthResolver::viewportHeight() const
{
    return m_document->viewportHeight();
}

float CSSLengthResolver::viewportMin() const
{
    return std::min(m_document->viewportWidth(), m_document->viewportHeight());
}

float CSSLengthResolver::viewportMax() const
{
    return std::max(m_document->viewportWidth(), m_document->viewportHeight());
}

static float evaluateCalcItem(const CSSCalc& item, const CSSLengthResolver* resolver, float available)
{
    switch(item.type) {
    case CSSCalcType::Number:
    case CSSCalcType::Angle:
        return item.value;
    case CSSCalcType::Length:
        if(resolver)
            return resolver->resolveLength(item.value, item.unit);
        assert(item.unit == CSSLengthUnit::Pixels);
        return item.value;
    case CSSCalcType::Percent:
        return item.value * available / 100.f;
    case CSSCalcType::LengthPercent:
        assert(false);
    }

    return 0.f;
}

static float countSteps(float value, float step)
{
    constexpr auto tolerance = 1e-6f;
    auto count = value / step;
    auto nearest = std::round(count);
    if(std::abs(count - nearest) < std::abs(count) * tolerance)
        return nearest;
    return count;
}

static float popCalcValue(std::vector<float>& stack)
{
    assert(!stack.empty());
    auto value = stack.back();
    stack.pop_back();
    return value;
}

static float evaluateCalcOperator(CSSCalcOperator op, std::vector<float>& stack)
{
    auto right = popCalcValue(stack);
    switch(op) {
    case CSSCalcOperator::Abs:
        return std::abs(right);
    case CSSCalcOperator::Sign:
        return (right > 0.f) - (right < 0.f);
    case CSSCalcOperator::Sqrt:
        return std::sqrt(right);
    case CSSCalcOperator::Exp:
        return std::exp(right);
    case CSSCalcOperator::Sin:
        return std::sin(right);
    case CSSCalcOperator::Cos:
        return std::cos(right);
    case CSSCalcOperator::Tan:
        return std::tan(right);
    case CSSCalcOperator::Asin:
        return std::asin(right);
    case CSSCalcOperator::Acos:
        return std::acos(right);
    case CSSCalcOperator::Atan:
        return std::atan(right);
    default:
        break;
    }

    auto left = popCalcValue(stack);
    switch(op) {
    case CSSCalcOperator::Add:
        return left + right;
    case CSSCalcOperator::Sub:
        return left - right;
    case CSSCalcOperator::Mul:
        return left * right;
    case CSSCalcOperator::Div:
        return left / right;
    case CSSCalcOperator::Min:
        return std::min(left, right);
    case CSSCalcOperator::Max:
        return std::max(left, right);
    case CSSCalcOperator::Mod:
        return left - right * std::floor(countSteps(left, right));
    case CSSCalcOperator::Rem:
        return left - right * std::trunc(countSteps(left, right));
    case CSSCalcOperator::RoundNearest:
        return std::abs(right) * std::floor(countSteps(left, std::abs(right)) + 0.5f);
    case CSSCalcOperator::RoundUp:
        return std::abs(right) * std::ceil(countSteps(left, std::abs(right)));
    case CSSCalcOperator::RoundDown:
        return std::abs(right) * std::floor(countSteps(left, std::abs(right)));
    case CSSCalcOperator::RoundToZero:
        return right * std::trunc(countSteps(left, right));
    case CSSCalcOperator::Pow:
        return std::pow(left, right);
    case CSSCalcOperator::Log:
        return std::log(left) / std::log(right);
    case CSSCalcOperator::Hypot:
        return std::hypot(left, right);
    case CSSCalcOperator::Atan2:
        return std::atan2(left, right);
    default:
        assert(false);
    }

    return 0.f;
}

float evaluateCalcValues(const CSSCalcList& values, const CSSLengthResolver* resolver, float available)
{
    std::vector<float> stack;
    stack.reserve(values.size());
    for(const auto& item : values) {
        if(item.op == CSSCalcOperator::None) {
            stack.push_back(evaluateCalcItem(item, resolver, available));
        } else {
            stack.push_back(evaluateCalcOperator(item.op, stack));
        }
    }

    assert(stack.size() == 1);
    auto result = stack.back();
    if(std::isnan(result))
        return 0.f;
    return std::clamp(result, -kCalcInfinity, kCalcInfinity);
}

float CSSCalcValue::evaluate(const CSSLengthResolver* resolver, float available) const
{
    auto result = evaluateCalcValues(m_values, resolver, available);
    if(result < 0.f && !m_allowNegativeValues)
        return 0.f;
    return result;
}

using CSSIdentValueList = std::pmr::vector<RefPtr<CSSIdentValue>>;

class CSSValuePool {
public:
    CSSValuePool();

    RefPtr<CSSInitialValue> initialValue() const { return m_initialValue; }
    RefPtr<CSSInheritValue> inheritValue() const { return m_inheritValue; }
    RefPtr<CSSUnsetValue> unsetValue() const { return m_unsetValue; }

    RefPtr<CSSIdentValue> identValue(CSSValueID id) const;

private:
    Heap m_heap;
    RefPtr<CSSInitialValue> m_initialValue;
    RefPtr<CSSInheritValue> m_inheritValue;
    RefPtr<CSSUnsetValue> m_unsetValue;
    CSSIdentValueList m_identValues;
};

CSSValuePool::CSSValuePool()
    : m_heap(1024 * 8)
    , m_initialValue(adoptPtr(new (&m_heap) CSSInitialValue))
    , m_inheritValue(adoptPtr(new (&m_heap) CSSInheritValue))
    , m_unsetValue(adoptPtr(new (&m_heap) CSSUnsetValue))
    , m_identValues(kNumCSSValueIDs, &m_heap)
{
    assert(CSSValueID::Unknown == static_cast<CSSValueID>(0));
    for(int i = 1; i < kNumCSSValueIDs; ++i) {
        const auto id = static_cast<CSSValueID>(i);
        m_identValues[i] = adoptPtr(new (&m_heap) CSSIdentValue(id));
    }
}

RefPtr<const CSSValue> CSSLengthValue::resolve(const BoxStyle* style) const
{
    if(!needsResolve())
        return this;
    return CSSLengthValue::create(style->heap(), style->convertLength(*this), CSSLengthUnit::Pixels);
}

RefPtr<const CSSValue> CSSCalcValue::resolve(const BoxStyle* style) const
{
    if(!needsResolve())
        return this;
    const CSSLengthResolver resolver(style);
    if(m_resultType == CSSCalcType::LengthPercent) {
        CSSCalcList values(m_values, style->heap());
        for(auto& item : values) {
            if(item.type == CSSCalcType::Length) {
                item.value = resolver.resolveLength(item.value, item.unit);
                item.unit = CSSLengthUnit::Pixels;
            }
        }

        return CSSCalcValue::create(style->heap(), m_resultType, m_allowNegativeValues, std::move(values));
    }

    const auto result = evaluate(&resolver);
    switch(m_resultType) {
    case CSSCalcType::Number:
        return CSSLengthValue::create(style->heap(), result, CSSLengthUnit::None);
    case CSSCalcType::Length:
        return CSSLengthValue::create(style->heap(), result, CSSLengthUnit::Pixels);
    case CSSCalcType::Percent:
        return CSSPercentValue::create(style->heap(), result);
    default:
        assert(false);
    }

    return nullptr;
}

RefPtr<const CSSValue> CSSPairValue::resolve(const BoxStyle* style) const
{
    if(!needsResolve())
        return this;
    auto first = m_first->resolve(style);
    auto second = m_second->resolve(style);
    return CSSPairValue::create(style->heap(), std::move(first), std::move(second));
}

RefPtr<const CSSValue> CSSRectValue::resolve(const BoxStyle* style) const
{
    if(!needsResolve())
        return this;
    auto top = m_top->resolve(style);
    auto right = m_right->resolve(style);
    auto bottom = m_bottom->resolve(style);
    auto left = m_left->resolve(style);
    return CSSRectValue::create(style->heap(), std::move(top), std::move(right), std::move(bottom), std::move(left));
}

CSSValueList CSSListValue::resolveValues(const BoxStyle* style) const
{
    CSSValueList values(style->heap());
    for(const auto& value : m_values)
        values.push_back(value->resolve(style));
    return values;
}

RefPtr<const CSSValue> CSSListValue::resolve(const BoxStyle* style) const
{
    if(!needsResolve())
        return this;
    return CSSListValue::create(style->heap(), resolveValues(style));
}

RefPtr<const CSSValue> CSSFunctionValue::resolve(const BoxStyle* style) const
{
    if(!needsResolve())
        return this;
    return CSSFunctionValue::create(style->heap(), m_id, resolveValues(style));
}

RefPtr<CSSIdentValue> CSSValuePool::identValue(CSSValueID id) const
{
    return m_identValues[static_cast<int>(id)];
}

static CSSValuePool* cssValuePool()
{
    static CSSValuePool valuePool;
    return &valuePool;
}

RefPtr<CSSInitialValue> CSSInitialValue::create()
{
    return cssValuePool()->initialValue();
}

RefPtr<CSSInheritValue> CSSInheritValue::create()
{
    return cssValuePool()->inheritValue();
}

RefPtr<CSSUnsetValue> CSSUnsetValue::create()
{
    return cssValuePool()->unsetValue();
}

RefPtr<CSSIdentValue> CSSIdentValue::create(CSSValueID value)
{
    return cssValuePool()->identValue(value);
}

static bool hasValidVariables(CSSTokenStream input);

static bool isValidVariableRef(CSSTokenStream input)
{
    input.consumeWhitespace();
    if(input->type() != CSSToken::Type::Ident || !isCustomPropertyName(input->data()))
        return false;
    input.consumeIncludingWhitespace();
    if(input.consumeCommaIncludingWhitespace())
        return hasValidVariables(input);
    return input.empty();
}

static bool hasValidVariables(CSSTokenStream input)
{
    while(!input.empty()) {
        if(input->type() == CSSToken::Type::Function && equalsIgnoringCase("var", input->data())) {
            auto block = input.consumeBlock();
            if(!isValidVariableRef(block))
                return false;
            continue;
        }

        input.consume();
    }

    return true;
}

RefPtr<CSSVariableData> CSSVariableData::create(Heap* heap, const CSSTokenStream& value, bool containsVariables)
{
    if(containsVariables && !hasValidVariables(value))
        return nullptr;
    CSSVariableTokenList tokens(heap);
    tokens.assign(value.begin(), value.end());
    for(auto& token : tokens) {
        if(!token.m_data.empty()) {
            token.m_data = heap->createString(token.data());
        }
    }

    return adoptPtr(new (heap) CSSVariableData(containsVariables, std::move(tokens)));
}

enum class CSSVariableResult : uint8_t {
    Valid,
    Invalid,
    Cyclic
};

using CSSVariableReferences = std::vector<const CSSVariableData*>;

static CSSVariableResult substituteVariableTokens(CSSTokenStream input, const BoxStyle* style, CSSVariableTokenList& output, CSSVariableReferences& references);

static CSSVariableResult substituteVariableData(const CSSVariableData* variable, const BoxStyle* style, CSSVariableTokenList& output, CSSVariableReferences& references)
{
    const auto& tokens = variable->tokens();
    if(!variable->containsVariables()) {
        output.insert(output.end(), tokens.begin(), tokens.end());
        return CSSVariableResult::Valid;
    }

    CSSTokenStream input(tokens.data(), tokens.size());
    return substituteVariableTokens(input, style, output, references);
}

static CSSVariableResult substituteVariableReference(CSSTokenStream input, const BoxStyle* style, CSSVariableTokenList& output, CSSVariableReferences& references)
{
    input.consumeWhitespace();
    assert(input->type() == CSSToken::Type::Ident && isCustomPropertyName(input->data()));

    auto name = input->data();
    input.consumeIncludingWhitespace();
    assert(input.empty() || input->type() == CSSToken::Type::Comma);

    if(auto reference = style->getCustom(name)) {
        if(std::find(references.begin(), references.end(), reference) != references.end())
            return CSSVariableResult::Cyclic;
        auto mark = output.size();
        references.push_back(reference);
        auto result = substituteVariableData(reference, style, output, references);
        references.pop_back();

        if(result != CSSVariableResult::Invalid)
            return result;
        output.erase(output.begin() + mark, output.end());
    }

    if(!input.consumeCommaIncludingWhitespace())
        return CSSVariableResult::Invalid;
    return substituteVariableTokens(input, style, output, references);
}

static CSSVariableResult substituteVariableTokens(CSSTokenStream input, const BoxStyle* style, CSSVariableTokenList& output, CSSVariableReferences& references)
{
    constexpr size_t kMaxSubstitutionTokens = 65536;

    while(!input.empty()) {
        if(input->type() == CSSToken::Type::Function && equalsIgnoringCase("var", input->data())) {
            auto block = input.consumeBlock();
            auto result = substituteVariableReference(block, style, output, references);
            if(result != CSSVariableResult::Valid)
                return result;
            if(output.size() > kMaxSubstitutionTokens)
                return CSSVariableResult::Invalid;
            continue;
        }

        output.push_back(*input);
        input.consume();
    }

    return CSSVariableResult::Valid;
}

bool CSSVariableData::substitute(const BoxStyle* style, CSSVariableTokenList& output) const
{
    CSSVariableReferences references;
    return substituteVariableData(this, style, output, references) == CSSVariableResult::Valid;
}

bool CSSVariableData::isKeyword(std::string_view name) const
{
    if(m_containsVariables || m_tokens.size() != 1)
        return false;
    const auto& token = m_tokens.front();
    return token.type() == CSSToken::Type::Ident
        && equalsIgnoringCase(name, token.data());
}

bool CSSVariableData::isInitial() const
{
    return isKeyword("initial");
}

bool CSSVariableData::isInherit() const
{
    return isKeyword("inherit");
}

bool CSSVariableData::isUnset() const
{
    return isKeyword("unset");
}

RefPtr<CSSCustomPropertyValue> CSSCustomPropertyValue::create(Heap* heap, const HeapString& name, RefPtr<CSSVariableData> value)
{
    return adoptPtr(new (heap) CSSCustomPropertyValue(name, std::move(value)));
}

CSSCustomPropertyValue::CSSCustomPropertyValue(const HeapString& name, RefPtr<CSSVariableData> value)
    : m_name(name), m_value(std::move(value))
{
}

RefPtr<CSSVariableData> CSSCustomPropertyValue::resolveVariables(const BoxStyle* style) const
{
    assert(m_value->containsVariables());
    CSSVariableTokenList tokens;
    if(!m_value->substitute(style, tokens))
        return nullptr;
    return CSSVariableData::create(style->heap(), std::move(tokens));
}

RefPtr<CSSVariableReferenceValue> CSSVariableReferenceValue::create(Heap* heap, const CSSParserContext& context, CSSPropertyID id, bool important, RefPtr<CSSVariableData> value)
{
    return adoptPtr(new (heap) CSSVariableReferenceValue(context, id, important, std::move(value)));
}

CSSPropertyList CSSVariableReferenceValue::resolveVariables(const BoxStyle* style) const
{
    CSSVariableTokenList tokens;
    if(!m_value->substitute(style, tokens))
        tokens.clear();
    CSSTokenStream input(tokens.data(), tokens.size());
    CSSParserContext context(m_origin, m_baseUrl);
    context.setCaseInsensitiveNames(m_caseInsensitiveNames);
    context.setAllowUnitlessLengths(m_allowUnitlessLengths);
    CSSParser parser(context, style->heap());
    return parser.parseSubstitutedValue(input, m_id, m_important);
}

CSSVariableReferenceValue::CSSVariableReferenceValue(const CSSParserContext& context, CSSPropertyID id, bool important, RefPtr<CSSVariableData> value)
    : m_baseUrl(context.baseUrl())
    , m_origin(context.origin())
    , m_caseInsensitiveNames(context.caseInsensitiveNames())
    , m_allowUnitlessLengths(context.allowUnitlessLengths())
    , m_important(important)
    , m_id(id)
    , m_value(std::move(value))
{
}

bool CSSImageValue::hasImage(const BoxStyle* style) const
{
    return image(style) != nullptr;
}

RefPtr<CSSUrlImageValue> CSSUrlImageValue::create(Heap* heap, Url value)
{
    return adoptPtr(new (heap) CSSUrlImageValue(std::move(value)));
}

RefPtr<Image> CSSUrlImageValue::image(const BoxStyle* style) const
{
    if(m_image == nullptr) {
        if(auto resource = style->document()->fetchImageResource(m_value)) {
            m_image = resource->image();
        }
    }

    return m_image;
}

CSSUrlImageValue::CSSUrlImageValue(Url value)
    : m_value(std::move(value))
{
}

RefPtr<CSSGradientValue> CSSGradientValue::create(Heap* heap, CSSFunctionID id, RefPtr<const CSSValue> geometry, RefPtr<const CSSValue> stops)
{
    return adoptPtr(new (heap) CSSGradientValue(id, std::move(geometry), std::move(stops)));
}

RefPtr<const CSSValue> CSSGradientValue::resolve(const BoxStyle* style) const
{
    if(!needsResolve())
        return this;
    auto geometry = m_geometry->resolve(style);
    auto stops = m_stops->resolve(style);
    return CSSGradientValue::create(style->heap(), m_id, std::move(geometry), std::move(stops));
}

RefPtr<Image> CSSGradientValue::image(const BoxStyle* style) const
{
    return StyleGradientImage::create(style, *this);
}

CSSGradientValue::CSSGradientValue(CSSFunctionID id, RefPtr<const CSSValue> geometry, RefPtr<const CSSValue> stops)
    : m_id(id), m_geometry(std::move(geometry)), m_stops(std::move(stops))
{
}

} // namespace plutobook
