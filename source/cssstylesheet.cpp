/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "cssstylesheet.h"
#include "uastylesheet.h"
#include "cssparser.h"
#include "textresource.h"
#include "fontresource.h"
#include "document.h"
#include "boxstyle.h"

namespace plutobook {

class CSSPropertyData {
public:
    CSSPropertyData(uint32_t specificity, uint32_t position, uint32_t sequence, const CSSProperty& property)
        : m_id(property.id()), m_origin(property.origin()), m_important(property.important())
        , m_specificity(specificity), m_position(position), m_sequence(sequence), m_value(property.value())
    {}

    CSSPropertyID id() const { return m_id; }
    void setId(CSSPropertyID id) { m_id = id; }

    CSSStyleOrigin origin() const { return m_origin; }
    bool important() const { return m_important; }
    uint32_t specificity() const { return m_specificity; }
    uint32_t position() const { return m_position; }
    uint32_t sequence() const { return m_sequence; }
    const RefPtr<const CSSValue>& value() const { return m_value; }

    bool isLessThan(const CSSPropertyData& data) const;

private:
    CSSPropertyID m_id;
    CSSStyleOrigin m_origin;
    bool m_important;
    uint32_t m_specificity;
    uint32_t m_position;
    uint32_t m_sequence;
    RefPtr<const CSSValue> m_value;
};

inline bool CSSPropertyData::isLessThan(const CSSPropertyData& data) const
{
    if(m_important != data.important())
        return m_important < data.important();
    if(m_origin != data.origin())
        return m_origin < data.origin();
    if(m_specificity != data.specificity())
        return m_specificity < data.specificity();
    if(m_position != data.position())
        return m_position < data.position();
    return m_sequence < data.sequence();
}

using CSSPropertyDataList = std::vector<CSSPropertyData>;

class StyleBuilder {
public:
    StyleBuilder(const BoxStyle* parentStyle, PseudoType pseudoType)
        : m_parentStyle(parentStyle), m_pseudoType(pseudoType)
    {}

    void cascade(uint32_t specificity, uint32_t position, const CSSPropertyList& properties);
    void cascade(uint32_t specificity, uint32_t position, uint32_t sequence, const CSSPropertyList& properties);
    void cascade(uint32_t specificity, uint32_t position, uint32_t sequence, const CSSProperty& property);

    void buildStyle(BoxStyle* newStyle);
    FontDescription fontDescription() const;

protected:
    CSSPropertyDataList m_properties;
    const BoxStyle* m_parentStyle;
    PseudoType m_pseudoType;
    uint32_t m_sequence = 0;
};

void StyleBuilder::cascade(uint32_t specificity, uint32_t position, const CSSPropertyList& properties)
{
    for(const auto& property : properties) {
        cascade(specificity, position, m_sequence++, property);
    }
}

void StyleBuilder::cascade(uint32_t specificity, uint32_t position, uint32_t sequence, const CSSPropertyList& properties)
{
    for(const auto& property : properties) {
        cascade(specificity, position, sequence, property);
    }
}

void StyleBuilder::cascade(uint32_t specificity, uint32_t position, uint32_t sequence, const CSSProperty& property)
{
    CSSPropertyData data(specificity, position, sequence, property);
    auto predicate_func = [&property](const CSSPropertyData& item) {
        if(property.id() == CSSPropertyID::Custom && item.id() == CSSPropertyID::Custom) {
            const auto& a = to<CSSCustomPropertyValue>(*property.value());
            const auto& b = to<CSSCustomPropertyValue>(*item.value());
            return a.name() == b.name();
        }

        return property.id() == item.id();
    };

    auto it = std::find_if(m_properties.begin(), m_properties.end(), predicate_func);
    if(it == m_properties.end()) {
        m_properties.push_back(std::move(data));
    } else if(!data.isLessThan(*it)) {
        *it = std::move(data);
    }
}

static CSSPropertyID resolveToPhysicalProperty(CSSPropertyID id, int index)
{
    auto longhand = CSSProperty::shorthand(id);
    assert(longhand.size() == 4);
    return longhand[index];
}

static CSSPropertyID resolveDirectionAwareProperty(CSSPropertyID id, WritingDirection direction)
{
    switch(id) {
    case CSSPropertyID::BorderInlineStartColor:
        return resolveToPhysicalProperty(CSSPropertyID::BorderColor, direction.inlineStart());
    case CSSPropertyID::BorderInlineEndColor:
        return resolveToPhysicalProperty(CSSPropertyID::BorderColor, direction.inlineEnd());
    case CSSPropertyID::BorderBlockStartColor:
        return resolveToPhysicalProperty(CSSPropertyID::BorderColor, direction.blockStart());
    case CSSPropertyID::BorderBlockEndColor:
        return resolveToPhysicalProperty(CSSPropertyID::BorderColor, direction.blockEnd());
    case CSSPropertyID::BorderInlineStartStyle:
        return resolveToPhysicalProperty(CSSPropertyID::BorderStyle, direction.inlineStart());
    case CSSPropertyID::BorderInlineEndStyle:
        return resolveToPhysicalProperty(CSSPropertyID::BorderStyle, direction.inlineEnd());
    case CSSPropertyID::BorderBlockStartStyle:
        return resolveToPhysicalProperty(CSSPropertyID::BorderStyle, direction.blockStart());
    case CSSPropertyID::BorderBlockEndStyle:
        return resolveToPhysicalProperty(CSSPropertyID::BorderStyle, direction.blockEnd());
    case CSSPropertyID::BorderInlineStartWidth:
        return resolveToPhysicalProperty(CSSPropertyID::BorderWidth, direction.inlineStart());
    case CSSPropertyID::BorderInlineEndWidth:
        return resolveToPhysicalProperty(CSSPropertyID::BorderWidth, direction.inlineEnd());
    case CSSPropertyID::BorderBlockStartWidth:
        return resolveToPhysicalProperty(CSSPropertyID::BorderWidth, direction.blockStart());
    case CSSPropertyID::BorderBlockEndWidth:
        return resolveToPhysicalProperty(CSSPropertyID::BorderWidth, direction.blockEnd());
    case CSSPropertyID::MarginInlineStart:
        return resolveToPhysicalProperty(CSSPropertyID::Margin, direction.inlineStart());
    case CSSPropertyID::MarginInlineEnd:
        return resolveToPhysicalProperty(CSSPropertyID::Margin, direction.inlineEnd());
    case CSSPropertyID::MarginBlockStart:
        return resolveToPhysicalProperty(CSSPropertyID::Margin, direction.blockStart());
    case CSSPropertyID::MarginBlockEnd:
        return resolveToPhysicalProperty(CSSPropertyID::Margin, direction.blockEnd());
    case CSSPropertyID::PaddingInlineStart:
        return resolveToPhysicalProperty(CSSPropertyID::Padding, direction.inlineStart());
    case CSSPropertyID::PaddingInlineEnd:
        return resolveToPhysicalProperty(CSSPropertyID::Padding, direction.inlineEnd());
    case CSSPropertyID::PaddingBlockStart:
        return resolveToPhysicalProperty(CSSPropertyID::Padding, direction.blockStart());
    case CSSPropertyID::PaddingBlockEnd:
        return resolveToPhysicalProperty(CSSPropertyID::Padding, direction.blockEnd());
    case CSSPropertyID::InsetInlineStart:
        return resolveToPhysicalProperty(CSSPropertyID::Inset, direction.inlineStart());
    case CSSPropertyID::InsetInlineEnd:
        return resolveToPhysicalProperty(CSSPropertyID::Inset, direction.inlineEnd());
    case CSSPropertyID::InsetBlockStart:
        return resolveToPhysicalProperty(CSSPropertyID::Inset, direction.blockStart());
    case CSSPropertyID::InsetBlockEnd:
        return resolveToPhysicalProperty(CSSPropertyID::Inset, direction.blockEnd());
    case CSSPropertyID::BorderStartStartRadius:
        return resolveToPhysicalProperty(CSSPropertyID::BorderRadius, direction.startStart());
    case CSSPropertyID::BorderStartEndRadius:
        return resolveToPhysicalProperty(CSSPropertyID::BorderRadius, direction.startEnd());
    case CSSPropertyID::BorderEndStartRadius:
        return resolveToPhysicalProperty(CSSPropertyID::BorderRadius, direction.endStart());
    case CSSPropertyID::BorderEndEndRadius:
        return resolveToPhysicalProperty(CSSPropertyID::BorderRadius, direction.endEnd());
    case CSSPropertyID::InlineSize:
        return direction.isHorizontal() ? CSSPropertyID::Width : CSSPropertyID::Height;
    case CSSPropertyID::BlockSize:
        return direction.isHorizontal() ? CSSPropertyID::Height : CSSPropertyID::Width;
    case CSSPropertyID::MinInlineSize:
        return direction.isHorizontal() ? CSSPropertyID::MinWidth : CSSPropertyID::MinHeight;
    case CSSPropertyID::MinBlockSize:
        return direction.isHorizontal() ? CSSPropertyID::MinHeight : CSSPropertyID::MinWidth;
    case CSSPropertyID::MaxInlineSize:
        return direction.isHorizontal() ? CSSPropertyID::MaxWidth : CSSPropertyID::MaxHeight;
    case CSSPropertyID::MaxBlockSize:
        return direction.isHorizontal() ? CSSPropertyID::MaxHeight : CSSPropertyID::MaxWidth;
    default:
        return id;
    }
}

static CSSPropertyID resolveCascadeTarget(CSSPropertyID id, WritingDirection direction)
{
    switch(id) {
    case CSSPropertyID::Unknown:
        return CSSPropertyID::Unknown;
    case CSSPropertyID::ColumnBreakAfter:
    case CSSPropertyID::PageBreakAfter:
        return CSSPropertyID::BreakAfter;
    case CSSPropertyID::ColumnBreakBefore:
    case CSSPropertyID::PageBreakBefore:
        return CSSPropertyID::BreakBefore;
    case CSSPropertyID::ColumnBreakInside:
    case CSSPropertyID::PageBreakInside:
        return CSSPropertyID::BreakInside;
    default:
        return resolveDirectionAwareProperty(id, direction);
    }
}

void StyleBuilder::buildStyle(BoxStyle* newStyle)
{
    CSSPropertyDataList variables;
    std::vector<const CSSCustomPropertyValue*> customs;
    for(auto& property : m_properties) {
        if(is<CSSVariableReferenceValue>(*property.value())) {
            variables.push_back(property);
            property.setId(CSSPropertyID::Unknown);
        } else if(property.id() == CSSPropertyID::Custom) {
            const auto& custom = to<CSSCustomPropertyValue>(*property.value());
            const auto& name = custom.name();
            const auto& value = custom.value();
            if(value->isInitial()) {
                newStyle->setCustom(name, nullptr);
            } else if(!value->isInherit() && !value->isUnset()) {
                newStyle->setCustom(name, value);
                if(value->containsVariables()) {
                    customs.push_back(&custom);
                }
            }
        }
    }

    for(auto custom : customs) {
        newStyle->setCustom(custom->name(), custom->resolveVariables(newStyle));
    }

    for(const auto& variable : variables) {
        const auto& value = to<CSSVariableReferenceValue>(*variable.value());
        cascade(variable.specificity(), variable.position(), variable.sequence(), value.resolveVariables(newStyle));
    }

    newStyle->setFontDescription(fontDescription());
    for(const auto& property : m_properties) {
        switch(property.id()) {
        case CSSPropertyID::Color:
        case CSSPropertyID::LineHeight:
        case CSSPropertyID::Direction:
        case CSSPropertyID::WritingMode:
            newStyle->set(property.id(), *property.value());
            break;
        default:
            break;
        }
    }

    const WritingDirection direction(newStyle->writingMode(), newStyle->direction());
    for(auto& property : m_properties) {
        auto target = resolveCascadeTarget(property.id(), direction);
        if(target == property.id())
            continue;
        auto predicate_func = [target](const CSSPropertyData& item) {
            return target == item.id();
        };

        auto it = std::find_if(m_properties.begin(), m_properties.end(), predicate_func);
        if(it != m_properties.end()) {
            if(property.isLessThan(*it)) {
                target = CSSPropertyID::Unknown;
            } else {
                it->setId(CSSPropertyID::Unknown);
            }
        }

        property.setId(target);
    }

    for(const auto& property : m_properties) {
        switch(property.id()) {
        case CSSPropertyID::Unknown:
        case CSSPropertyID::Custom:
        case CSSPropertyID::FontFamily:
        case CSSPropertyID::FontSize:
        case CSSPropertyID::FontWeight:
        case CSSPropertyID::FontStretch:
        case CSSPropertyID::FontStyle:
        case CSSPropertyID::FontVariationSettings:
        case CSSPropertyID::Lang:
        case CSSPropertyID::Color:
        case CSSPropertyID::LineHeight:
        case CSSPropertyID::Direction:
        case CSSPropertyID::WritingMode:
            break;
        default:
            newStyle->set(property.id(), *property.value());
            break;
        }
    }
}

class FontDescriptionBuilder {
public:
    FontDescriptionBuilder(const BoxStyle* parentStyle, const CSSPropertyDataList& properties);

    FontFamilyList family() const;
    FontSelectionValue size() const;
    FontSelectionValue weight() const;
    FontSelectionValue stretch() const;
    FontSelectionValue style() const;
    FontVariationList variationSettings() const;
    GlobalString lang() const;

    FontDescription build() const;

private:
    const BoxStyle* m_parentStyle;
    RefPtr<const CSSValue> m_family;
    RefPtr<const CSSValue> m_size;
    RefPtr<const CSSValue> m_weight;
    RefPtr<const CSSValue> m_stretch;
    RefPtr<const CSSValue> m_style;
    RefPtr<const CSSValue> m_variationSettings;
    RefPtr<const CSSValue> m_lang;
};

FontDescriptionBuilder::FontDescriptionBuilder(const BoxStyle* parentStyle, const CSSPropertyDataList& properties)
    : m_parentStyle(parentStyle)
{
    for(const auto& property : properties) {
        if(is<CSSInheritValue>(*property.value())
            || is<CSSUnsetValue>(*property.value())) {
            continue;
        }

        switch(property.id()) {
        case CSSPropertyID::FontFamily:
            m_family = property.value();
            break;
        case CSSPropertyID::FontSize:
            m_size = property.value();
            break;
        case CSSPropertyID::FontWeight:
            m_weight = property.value();
            break;
        case CSSPropertyID::FontStretch:
            m_stretch = property.value();
            break;
        case CSSPropertyID::FontStyle:
            m_style = property.value();
            break;
        case CSSPropertyID::FontVariationSettings:
            m_variationSettings = property.value();
            break;
        case CSSPropertyID::Lang:
            m_lang = property.value();
            break;
        default:
            break;
        }
    }
}

FontFamilyList FontDescriptionBuilder::family() const
{
    if(m_family == nullptr)
        return m_parentStyle->fontFamily();
    if(is<CSSInitialValue>(*m_family))
        return FontFamilyList();
    FontFamilyList families;
    for(const auto& family : to<CSSListValue>(*m_family)) {
        const auto& name = to<CSSCustomIdentValue>(*family);
        families.push_front(name.value());
    }

    families.reverse();
    return families;
}

FontSelectionValue FontDescriptionBuilder::size() const
{
    if(m_size == nullptr)
        return m_parentStyle->fontSize();
    if(is<CSSInitialValue>(*m_size))
        return kMediumFontSize;
    if(auto ident = to<CSSIdentValue>(m_size)) {
        switch(ident->value()) {
        case CSSValueID::XxSmall:
            return kMediumFontSize * 0.6;
        case CSSValueID::XSmall:
            return kMediumFontSize * 0.75;
        case CSSValueID::Small:
            return kMediumFontSize * 0.89;
        case CSSValueID::Medium:
            return kMediumFontSize * 1.0;
        case CSSValueID::Large:
            return kMediumFontSize * 1.2;
        case CSSValueID::XLarge:
            return kMediumFontSize * 1.5;
        case CSSValueID::XxLarge:
            return kMediumFontSize * 2.0;
        case CSSValueID::XxxLarge:
            return kMediumFontSize * 3.0;
        case CSSValueID::Smaller:
            return m_parentStyle->fontSize() / 1.2;
        case CSSValueID::Larger:
            return m_parentStyle->fontSize() * 1.2;
        default:
            assert(false);
        }
    }

    return m_parentStyle->convertLengthOrPercent(*m_size, m_parentStyle->fontSize());
}

constexpr FontSelectionValue lighterFontWeight(FontSelectionValue weight)
{
    assert(weight >= kMinFontWeight && weight <= kMaxFontWeight);
    if(weight < FontSelectionValue(100))
        return weight;
    if(weight < FontSelectionValue(550))
        return FontSelectionValue(100);
    if(weight < FontSelectionValue(750))
        return FontSelectionValue(400);
    return FontSelectionValue(700);
}

constexpr FontSelectionValue bolderFontWeight(FontSelectionValue weight)
{
    assert(weight >= kMinFontWeight && weight <= kMaxFontWeight);
    if(weight < FontSelectionValue(350))
        return FontSelectionValue(400);
    if(weight < FontSelectionValue(550))
        return FontSelectionValue(700);
    if(weight < FontSelectionValue(900))
        return FontSelectionValue(900);
    return weight;
}

static FontSelectionValue convertFontWeightNumber(const CSSValue& value)
{
    return std::clamp<FontSelectionValue>(to<CSSNumberValue>(value).value(), kMinFontWeight, kMaxFontWeight);
}

FontSelectionValue FontDescriptionBuilder::weight() const
{
    if(m_weight == nullptr)
        return m_parentStyle->fontWeight();
    if(is<CSSInitialValue>(*m_weight))
        return kNormalFontWeight;
    if(auto ident = to<CSSIdentValue>(m_weight)) {
        switch(ident->value()) {
        case CSSValueID::Normal:
            return kNormalFontWeight;
        case CSSValueID::Bold:
            return kBoldFontWeight;
        case CSSValueID::Lighter:
            return lighterFontWeight(m_parentStyle->fontWeight());
        case CSSValueID::Bolder:
            return bolderFontWeight(m_parentStyle->fontWeight());
        default:
            assert(false);
        }
    }

    return convertFontWeightNumber(*m_weight);
}

static FontSelectionValue convertFontStretchIdent(const CSSValue& value)
{
    const auto& ident = to<CSSIdentValue>(value);
    switch(ident.value()) {
    case CSSValueID::UltraCondensed:
        return kUltraCondensedFontWidth;
    case CSSValueID::ExtraCondensed:
        return kExtraCondensedFontWidth;
    case CSSValueID::Condensed:
        return kCondensedFontWidth;
    case CSSValueID::SemiCondensed:
        return kSemiCondensedFontWidth;
    case CSSValueID::Normal:
        return kNormalFontWidth;
    case CSSValueID::SemiExpanded:
        return kSemiExpandedFontWidth;
    case CSSValueID::Expanded:
        return kExpandedFontWidth;
    case CSSValueID::ExtraExpanded:
        return kExtraExpandedFontWidth;
    case CSSValueID::UltraExpanded:
        return kUltraExpandedFontWidth;
    default:
        assert(false);
    }

    return kNormalFontWidth;
}

FontSelectionValue FontDescriptionBuilder::stretch() const
{
    if(m_stretch == nullptr)
        return m_parentStyle->fontStretch();
    if(is<CSSInitialValue>(*m_stretch))
        return kNormalFontWidth;
    if(auto percent = to<CSSPercentValue>(m_stretch))
        return percent->value();
    return convertFontStretchIdent(*m_stretch);
}

static FontSelectionValue convertFontStyleIdent(const CSSValue& value)
{
    const auto& ident = to<CSSIdentValue>(value);
    switch(ident.value()) {
    case CSSValueID::Normal:
        return kNormalFontSlope;
    case CSSValueID::Italic:
        return kItalicFontSlope;
    case CSSValueID::Oblique:
        return kObliqueFontSlope;
    default:
        assert(false);
    }

    return kNormalFontSlope;
}

static FontSelectionValue convertFontStyleAngle(const CSSValue& value)
{
    return std::clamp<FontSelectionValue>(to<CSSAngleValue>(value).valueInDegrees(), kMinFontSlope, kMaxFontSlope);
}

FontSelectionValue FontDescriptionBuilder::style() const
{
    if(m_style == nullptr)
        return m_parentStyle->fontStyle();
    if(is<CSSInitialValue>(*m_style))
        return kNormalFontSlope;
    if(auto ident = to<CSSIdentValue>(m_style))
        return convertFontStyleIdent(*ident);
    const auto& pair = to<CSSPairValue>(*m_style);
    const auto& ident = to<CSSIdentValue>(*pair.first());
    assert(ident.value() == CSSValueID::Oblique);
    return convertFontStyleAngle(*pair.second());
}

FontVariationList FontDescriptionBuilder::variationSettings() const
{
    if(m_variationSettings == nullptr)
        return m_parentStyle->fontVariationSettings();
    if(is<CSSInitialValue>(*m_variationSettings)
        || m_variationSettings->id() == CSSValueID::Normal) {
        return FontVariationList();
    }

    FontVariationList variationSettings;
    for(const auto& value : to<CSSListValue>(*m_variationSettings)) {
        const auto& variation = to<CSSFontVariationValue>(*value);
        variationSettings.emplace_front(variation.tag(), variation.value());
    }

    variationSettings.sort([](const auto& a, const auto& b) { return a.first < b.first; });
    variationSettings.unique([](const auto& a, const auto& b) { return a.first == b.first; });
    return variationSettings;
}

GlobalString FontDescriptionBuilder::lang() const
{
    if(m_lang == nullptr)
        return m_parentStyle->lang();
    if(is<CSSInitialValue>(*m_lang)
        || m_lang->id() == CSSValueID::Auto) {
        return emptyGlo;
    }

    return to<CSSCustomIdentValue>(*m_lang).value();
}

FontDescription FontDescriptionBuilder::build() const
{
    FontDescription description;
    description.families = family();
    description.data.size = size();
    description.data.request.weight = weight();
    description.data.request.width = stretch();
    description.data.request.slope = style();
    description.data.variations = variationSettings();
    description.data.lang = lang();
    return description;
}

FontDescription StyleBuilder::fontDescription() const
{
    return FontDescriptionBuilder(m_parentStyle, m_properties).build();
}

class ElementStyleBuilder final : public StyleBuilder {
public:
    ElementStyleBuilder(Element* element, PseudoType pseudoType, const SelectorFilter& selectorFilter, const BoxStyle* parentStyle);

    void add(const CSSRuleDataList* rules);
    RefPtr<BoxStyle> build();

private:
    Element* m_element;
    const SelectorFilter& m_selectorFilter;
};

ElementStyleBuilder::ElementStyleBuilder(Element* element, PseudoType pseudoType, const SelectorFilter& selectorFilter, const BoxStyle* parentStyle)
    : StyleBuilder(parentStyle, pseudoType)
    , m_element(element)
    , m_selectorFilter(selectorFilter)
{
}

void ElementStyleBuilder::add(const CSSRuleDataList* rules)
{
    if(rules) {
        for(const auto& rule : *rules) {
            if(rule.match(m_element, m_pseudoType, m_selectorFilter)) {
                cascade(rule.specificity(), rule.position(), rule.properties());
            }
        }
    }
}

RefPtr<BoxStyle> ElementStyleBuilder::build()
{
    if(m_pseudoType == PseudoType::None) {
        cascade(0, 0, m_element->presentationAttributeStyle());
        cascade(0, 0, m_element->inlineStyle());
    }

    if(m_properties.empty()) {
        if(m_pseudoType == PseudoType::None) {
            if(m_element->isRootNode() || m_parentStyle->isDisplayFlex())
                return BoxStyle::create(m_element, m_parentStyle, m_pseudoType, Display::Block);
            return BoxStyle::create(m_element, m_parentStyle, m_pseudoType, Display::Inline);
        }

        if(m_pseudoType == PseudoType::Marker)
            return BoxStyle::create(m_element, m_parentStyle, m_pseudoType, Display::Inline);
        return nullptr;
    }

    auto newStyle = BoxStyle::create(m_element, m_parentStyle, m_pseudoType, Display::Inline);
    buildStyle(newStyle.get());
    if(m_pseudoType == PseudoType::Marker) {
        newStyle->setDisplay(Display::Inline);
        newStyle->setPosition(Position::Static);
        newStyle->setFloating(Float::None);
    } else if(m_pseudoType == PseudoType::FirstLetter) {
        newStyle->setPosition(Position::Static);
        if(newStyle->isFloating()) {
            newStyle->setDisplay(Display::Block);
        } else {
            newStyle->setDisplay(Display::Inline);
        }
    }

    if(newStyle->display() == Display::None)
        return nullptr;
    if(newStyle->hasZIndex() && (newStyle->position() != Position::Static || m_parentStyle->isDisplayFlex()))
        newStyle->setHasEffectiveZIndex(true);
    if(newStyle->hasEffectiveZIndex() || m_element->isRootNode() || newStyle->position() == Position::Fixed
        || newStyle->hasBlendMode() || newStyle->hasTransform() || newStyle->hasOpacity()) {
        newStyle->setIsStackingContext(true);
    }

    if(newStyle->isFloating() || newStyle->isPositioned() || m_element->isRootNode() || m_parentStyle->isDisplayFlex()) {
        switch(newStyle->display()) {
        case Display::Inline:
        case Display::InlineBlock:
            newStyle->setDisplay(Display::Block);
            break;
        case Display::InlineTable:
            newStyle->setDisplay(Display::Table);
            break;
        case Display::InlineFlex:
            newStyle->setDisplay(Display::Flex);
            break;
        case Display::TableCaption:
        case Display::TableCell:
        case Display::TableColumn:
        case Display::TableColumnGroup:
        case Display::TableFooterGroup:
        case Display::TableHeaderGroup:
        case Display::TableRow:
        case Display::TableRowGroup:
            newStyle->setDisplay(Display::Block);
            break;
        default:
            break;
        }
    }

    if(newStyle->isPositioned() || m_parentStyle->isDisplayFlex())
        newStyle->setFloating(Float::None);
    return newStyle;
}

class PageStyleBuilder final : public StyleBuilder {
public:
    PageStyleBuilder(uint32_t pageIndex, PageMarginType marginType, const BoxStyle* parentStyle);

    void add(const CSSPageRuleDataList& rules);
    RefPtr<BoxStyle> build();

private:
    uint32_t m_pageIndex;
    PageMarginType m_marginType;
};

PageStyleBuilder::PageStyleBuilder(uint32_t pageIndex, PageMarginType marginType, const BoxStyle* parentStyle)
    : StyleBuilder(parentStyle, PseudoType::None)
    , m_pageIndex(pageIndex)
    , m_marginType(marginType)
{
}

void PageStyleBuilder::add(const CSSPageRuleDataList& rules)
{
    for(const auto& rule : rules) {
        if(rule.match(m_pageIndex, m_parentStyle->direction())) {
            if(m_marginType == PageMarginType::None) {
                cascade(rule.specificity(), rule.position(), rule.properties());
            } else {
                for(const auto& margin : rule.margins()) {
                    if(m_marginType == margin->marginType()) {
                        cascade(rule.specificity(), rule.position(), margin->properties());
                    }
                }
            }
        }
    }
}

RefPtr<BoxStyle> PageStyleBuilder::build()
{
    if(m_properties.empty()) {
        if(m_marginType == PageMarginType::None)
            return BoxStyle::create(m_parentStyle, m_pseudoType, Display::Block);
        return nullptr;
    }

    auto newStyle = BoxStyle::create(m_parentStyle, m_pseudoType, Display::Block);
    switch(m_marginType) {
    case PageMarginType::TopLeftCorner:
        newStyle->setTextAlign(TextAlign::Right);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::TopLeft:
        newStyle->setTextAlign(TextAlign::Left);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::TopCenter:
        newStyle->setTextAlign(TextAlign::Center);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::TopRight:
        newStyle->setTextAlign(TextAlign::Right);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::TopRightCorner:
        newStyle->setTextAlign(TextAlign::Left);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::RightTop:
        newStyle->setTextAlign(TextAlign::Center);
        newStyle->setVerticalAlignType(VerticalAlignType::Top);
        break;
    case PageMarginType::RightMiddle:
        newStyle->setTextAlign(TextAlign::Center);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::RightBottom:
        newStyle->setTextAlign(TextAlign::Center);
        newStyle->setVerticalAlignType(VerticalAlignType::Bottom);
        break;
    case PageMarginType::BottomRightCorner:
        newStyle->setTextAlign(TextAlign::Left);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::BottomRight:
        newStyle->setTextAlign(TextAlign::Right);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::BottomCenter:
        newStyle->setTextAlign(TextAlign::Center);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::BottomLeft:
        newStyle->setTextAlign(TextAlign::Left);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::BottomLeftCorner:
        newStyle->setTextAlign(TextAlign::Right);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::LeftBottom:
        newStyle->setTextAlign(TextAlign::Center);
        newStyle->setVerticalAlignType(VerticalAlignType::Bottom);
        break;
    case PageMarginType::LeftMiddle:
        newStyle->setTextAlign(TextAlign::Center);
        newStyle->setVerticalAlignType(VerticalAlignType::Middle);
        break;
    case PageMarginType::LeftTop:
        newStyle->setTextAlign(TextAlign::Center);
        newStyle->setVerticalAlignType(VerticalAlignType::Top);
        break;
    case PageMarginType::None:
        break;
    }

    buildStyle(newStyle.get());
    newStyle->setPosition(Position::Static);
    newStyle->setDisplay(Display::Block);
    newStyle->setFloating(Float::None);
    if(m_marginType != PageMarginType::None && newStyle->hasZIndex())
        newStyle->setHasEffectiveZIndex(true);
    newStyle->setIsStackingContext(true);
    return newStyle;
}

CSSStyleSheet::CSSStyleSheet(Document* document)
    : m_document(document)
    , m_idRules(document->heap())
    , m_classRules(document->heap())
    , m_tagRules(document->heap())
    , m_attributeRules(document->heap())
    , m_pseudoRules(document->heap())
    , m_universalRules(document->heap())
    , m_pageRules(document->heap())
    , m_fontFaces(document->heap())
{
}

CSSStyleSheet::~CSSStyleSheet() = default;

RefPtr<BoxStyle> CSSStyleSheet::styleForElement(Element* element, const SelectorFilter& selectorFilter, const BoxStyle* parentStyle) const
{
    ElementStyleBuilder builder(element, PseudoType::None, selectorFilter, parentStyle);
    for(const auto& className : element->classNames())
        builder.add(m_classRules.get(className));
    for(const auto& attribute : element->attributes())
        builder.add(m_attributeRules.get(element->foldCase(attribute.name())));
    builder.add(m_tagRules.get(element->foldTagNameCase()));
    builder.add(m_idRules.get(element->id()));
    builder.add(&m_universalRules);
    return builder.build();
}

RefPtr<BoxStyle> CSSStyleSheet::pseudoStyleForElement(Element* element, PseudoType pseudoType, const SelectorFilter& selectorFilter, const BoxStyle* parentStyle) const
{
    ElementStyleBuilder builder(element, pseudoType, selectorFilter, parentStyle);
    builder.add(m_pseudoRules.get(pseudoType));
    return builder.build();
}

RefPtr<BoxStyle> CSSStyleSheet::styleForPage(uint32_t pageIndex) const
{
    PageStyleBuilder builder(pageIndex, PageMarginType::None, m_document->rootStyle());
    builder.add(m_pageRules);
    return builder.build();
}

RefPtr<BoxStyle> CSSStyleSheet::styleForPageMargin(uint32_t pageIndex, PageMarginType marginType, const BoxStyle* pageStyle) const
{
    PageStyleBuilder builder(pageIndex, marginType, pageStyle);
    builder.add(m_pageRules);
    return builder.build();
}

RefPtr<FontData> CSSStyleSheet::getFontData(const GlobalString& family, const FontDataDescription& description) const
{
    auto it = m_fontFaces.find(family);
    if(it == m_fontFaces.end())
        return fontDataCache()->fontDataForFamily(family, description);
    FontSelectionAlgorithm algorithm(description.request);
    for(const auto& item : it->second) {
        algorithm.addCandidate(item.first);
    }

    RefPtr<SegmentedFontFace> face;
    for(const auto& item : it->second) {
        if(face == nullptr || algorithm.isCandidateBetter(item.first, face->description())) {
            face = item.second;
        }
    }

    return face->getFontData(description);
}

const CSSCounterStyle& CSSStyleSheet::getCounterStyle(const GlobalString& name)
{
    auto counterStyleMap = userAgentCounterStyleMap();
    if(m_counterStyleRules) {
        if(m_counterStyleMap == nullptr)
            m_counterStyleMap = CSSCounterStyleMap::create(m_document->heap(), *m_counterStyleRules, counterStyleMap);
        counterStyleMap = m_counterStyleMap.get();
    }

    if(auto counterStyle = counterStyleMap->findCounterStyle(name))
        return *counterStyle;
    return CSSCounterStyle::defaultStyle();
}

std::string CSSStyleSheet::getCounterText(int value, const GlobalString& listType)
{
    if(listType == decimalGlo)
        return CSSCounterStyle::generateDecimalRepresentation<false>(value);
    return getCounterStyle(listType).generateRepresentation(value);
}

std::string CSSStyleSheet::getMarkerText(int value, const GlobalString& listType)
{
    if(listType == decimalGlo)
        return CSSCounterStyle::generateDecimalRepresentation<true>(value);
    const auto& counterStyle = getCounterStyle(listType);
    std::string representation(counterStyle.prefix());
    representation += counterStyle.generateRepresentation(value);
    representation += counterStyle.suffix();
    return representation;
}

void CSSStyleSheet::parseStyle(std::string_view content, CSSStyleOrigin origin, const Url& baseUrl)
{
    if(content.empty())
        return;
    CSSParserContext context(origin, baseUrl);
    context.setCaseInsensitiveNames(m_document->isHTMLDocument());
    CSSParser parser(context, m_document->heap());
    addRules(parser.parseSheet(content));
}

void CSSStyleSheet::addRules(const CSSRuleList& rules)
{
    for(const auto& rule : rules) {
        switch(rule->type()) {
        case CSSRuleType::Style:
            addStyleRule(to<CSSStyleRule>(*rule));
            break;
        case CSSRuleType::Import:
            addImportRule(to<CSSImportRule>(*rule));
            break;
        case CSSRuleType::Page:
            addPageRule(to<CSSPageRule>(*rule));
            break;
        case CSSRuleType::FontFace:
            addFontFaceRule(to<CSSFontFaceRule>(*rule));
            break;
        case CSSRuleType::CounterStyle:
            addCounterStyleRule(to<CSSCounterStyleRule>(*rule));
            break;
        case CSSRuleType::Media:
            addMediaRule(to<CSSMediaRule>(*rule));
            break;
        default:
            break;
        }

        m_ruleCount += 1;
    }
}

void CSSStyleSheet::addStyleRule(CSSStyleRule& rule)
{
    for(const auto& selector : rule.selectors()) {
        uint32_t specificity = 0;
        for(const auto& complexSelector : selector) {
            specificity += complexSelector.specificity();
        }

        HeapString idName;
        HeapString className;
        GlobalString tagName;
        GlobalString attrName;
        PseudoType pseudoType = PseudoType::None;
        const auto& lastComplexSelector = selector.front();
        for(const auto& simpleSelector : lastComplexSelector.compoundSelector()) {
            switch(simpleSelector.matchType()) {
            case CSSSimpleSelector::MatchType::Id:
                idName = simpleSelector.value();
                break;
            case CSSSimpleSelector::MatchType::Class:
                className = simpleSelector.value();
                break;
            case CSSSimpleSelector::MatchType::Tag:
                tagName = simpleSelector.name();
                break;
            case CSSSimpleSelector::MatchType::AttributeContains:
            case CSSSimpleSelector::MatchType::AttributeDashEquals:
            case CSSSimpleSelector::MatchType::AttributeEndsWith:
            case CSSSimpleSelector::MatchType::AttributeEquals:
            case CSSSimpleSelector::MatchType::AttributeHas:
            case CSSSimpleSelector::MatchType::AttributeIncludes:
            case CSSSimpleSelector::MatchType::AttributeStartsWith:
                attrName = simpleSelector.name();
                break;
            case CSSSimpleSelector::MatchType::PseudoElementBefore:
            case CSSSimpleSelector::MatchType::PseudoElementAfter:
            case CSSSimpleSelector::MatchType::PseudoElementMarker:
            case CSSSimpleSelector::MatchType::PseudoElementFirstLetter:
            case CSSSimpleSelector::MatchType::PseudoElementFirstLine:
                pseudoType = simpleSelector.pseudoType();
                break;
            default:
                break;
            }
        }

        CSSRuleData ruleData(rule, selector, specificity, m_ruleCount);
        if(pseudoType > PseudoType::None) {
            m_pseudoRules.add(pseudoType, std::move(ruleData));
        } else if(!idName.empty()) {
            m_idRules.add(idName, std::move(ruleData));
        } else if(!className.empty()) {
            m_classRules.add(className, std::move(ruleData));
        } else if(!attrName.isEmpty()) {
            m_attributeRules.add(attrName, std::move(ruleData));
        } else if(!tagName.isEmpty()) {
            m_tagRules.add(tagName, std::move(ruleData));
        } else {
            m_universalRules.push_back(std::move(ruleData));
        }
    }
}

void CSSStyleSheet::addImportRule(CSSImportRule& rule)
{
    constexpr auto kMaxImportDepth = 256;
    if(m_importDepth < kMaxImportDepth && m_document->supportsMediaQueries(rule.queries())) {
        if(auto resource = m_document->fetchTextResource(rule.href())) {
            m_importDepth++;
            parseStyle(resource->text(), rule.origin(), rule.href());
            m_importDepth--;
        }
    }
}

void CSSStyleSheet::addPageRule(CSSPageRule& rule)
{
    const auto& selectors = rule.selectors();
    if(selectors.empty()) {
        m_pageRules.emplace_back(rule, nullptr, 0, m_ruleCount);
        return;
    }

    for(const auto& selector : selectors) {
        uint32_t specificity = 0;
        for(const auto& sel : selector) {
            switch(sel.matchType()) {
            case CSSSimpleSelector::MatchType::PseudoPageName:
                specificity += 0x10000;
                break;
            case CSSSimpleSelector::MatchType::PseudoPageFirst:
            case CSSSimpleSelector::MatchType::PseudoPageBlank:
                specificity += 0x100;
                break;
            case CSSSimpleSelector::MatchType::PseudoPageLeft:
            case CSSSimpleSelector::MatchType::PseudoPageRight:
            case CSSSimpleSelector::MatchType::PseudoPageNth:
                specificity += 0x1;
                break;
            default:
                assert(false);
            }
        }

        m_pageRules.emplace_back(rule, &selector, specificity, m_ruleCount);
    }
}

class CSSFontFaceBuilder {
public:
    explicit CSSFontFaceBuilder(const CSSPropertyList& properties);

    FontSelectionRange weight() const;
    FontSelectionRange stretch() const;
    FontSelectionRange style() const;

    FontFeatureList featureSettings() const;
    FontVariationList variationSettings() const;
    UnicodeRangeList unicodeRanges() const;

    GlobalString family() const;
    FontSelectionDescription description() const;

    RefPtr<SimpleFontFace> build(Document* document) const;

private:
    RefPtr<const CSSValue> m_src;
    RefPtr<const CSSValue> m_family;
    RefPtr<const CSSValue> m_weight;
    RefPtr<const CSSValue> m_stretch;
    RefPtr<const CSSValue> m_style;
    RefPtr<const CSSValue> m_featureSettings;
    RefPtr<const CSSValue> m_variationSettings;
    RefPtr<const CSSValue> m_unicodeRange;
};

CSSFontFaceBuilder::CSSFontFaceBuilder(const CSSPropertyList& properties)
{
    for(const auto& property : properties) {
        switch(property.id()) {
        case CSSPropertyID::Src:
            m_src = property.value();
            break;
        case CSSPropertyID::FontFamily:
            m_family = property.value();
            break;
        case CSSPropertyID::FontWeight:
            m_weight = property.value();
            break;
        case CSSPropertyID::FontStretch:
            m_stretch = property.value();
            break;
        case CSSPropertyID::FontStyle:
            m_style = property.value();
            break;
        case CSSPropertyID::UnicodeRange:
            m_unicodeRange = property.value();
            break;
        case CSSPropertyID::FontFeatureSettings:
            m_featureSettings = property.value();
            break;
        case CSSPropertyID::FontVariationSettings:
            m_variationSettings = property.value();
            break;
        default:
            assert(false);
        }
    }
}

FontSelectionRange CSSFontFaceBuilder::weight() const
{
    if(m_weight == nullptr)
        return FontSelectionRange(kNormalFontWeight);
    if(auto ident = to<CSSIdentValue>(m_weight)) {
        switch(ident->value()) {
        case CSSValueID::Normal:
            return FontSelectionRange(kNormalFontWeight);
        case CSSValueID::Bold:
            return FontSelectionRange(kBoldFontWeight);
        default:
            assert(false);
        }
    }

    const auto& pair = to<CSSPairValue>(*m_weight);
    auto startWeight = convertFontWeightNumber(*pair.first());
    auto endWeight = convertFontWeightNumber(*pair.second());
    if(startWeight > endWeight)
        return FontSelectionRange(endWeight, startWeight);
    return FontSelectionRange(startWeight, endWeight);
}

FontSelectionRange CSSFontFaceBuilder::stretch() const
{
    if(m_stretch == nullptr)
        return FontSelectionRange(kNormalFontWidth);
    if(auto ident = to<CSSIdentValue>(m_stretch))
        return FontSelectionRange(convertFontStretchIdent(*ident));
    const auto& pair = to<CSSPairValue>(*m_stretch);
    const auto& startPercent = to<CSSPercentValue>(*pair.first());
    const auto& endPercent = to<CSSPercentValue>(*pair.second());
    if(startPercent.value() > endPercent.value())
        return FontSelectionRange(endPercent.value(), startPercent.value());
    return FontSelectionRange(startPercent.value(), endPercent.value());
}

FontSelectionRange CSSFontFaceBuilder::style() const
{
    if(m_style == nullptr)
        return FontSelectionRange(kNormalFontSlope);
    if(auto ident = to<CSSIdentValue>(m_style))
        return FontSelectionRange(convertFontStyleIdent(*ident));
    const auto& list = to<CSSListValue>(*m_style);
    const auto& ident = to<CSSIdentValue>(*list.at(0));
    assert(list.size() == 3 && ident.value() == CSSValueID::Oblique);

    auto startAngle = convertFontStyleAngle(*list.at(1));
    auto endAngle = convertFontStyleAngle(*list.at(2));
    if(startAngle > endAngle)
        return FontSelectionRange(endAngle, startAngle);
    return FontSelectionRange(startAngle, endAngle);
}

FontFeatureList CSSFontFaceBuilder::featureSettings() const
{
    if(m_featureSettings == nullptr || m_featureSettings->id() == CSSValueID::Normal)
        return FontFeatureList();
    FontFeatureList featureSettings;
    for(const auto& value : to<CSSListValue>(*m_featureSettings)) {
        const auto& feature = to<CSSFontFeatureValue>(*value);
        featureSettings.emplace_front(feature.tag(), feature.value());
    }

    featureSettings.reverse();
    return featureSettings;
}

FontVariationList CSSFontFaceBuilder::variationSettings() const
{
    if(m_variationSettings == nullptr || m_variationSettings->id() == CSSValueID::Normal)
        return FontVariationList();
    FontVariationList variationSettings;
    for(const auto& value : to<CSSListValue>(*m_variationSettings)) {
        const auto& variation = to<CSSFontVariationValue>(*value);
        variationSettings.emplace_front(variation.tag(), variation.value());
    }

    variationSettings.reverse();
    return variationSettings;
}

UnicodeRangeList CSSFontFaceBuilder::unicodeRanges() const
{
    if(m_unicodeRange == nullptr)
        return UnicodeRangeList();
    UnicodeRangeList unicodeRanges;
    for(const auto& value : to<CSSListValue>(*m_unicodeRange)) {
        const auto& range = to<CSSUnicodeRangeValue>(*value);
        unicodeRanges.emplace_front(range.from(), range.to());
    }

    return unicodeRanges;
}

GlobalString CSSFontFaceBuilder::family() const
{
    if(auto family = to<CSSCustomIdentValue>(m_family))
        return family->value();
    return nullGlo;
}

FontSelectionDescription CSSFontFaceBuilder::description() const
{
    return FontSelectionDescription(weight(), stretch(), style());
}

static const HeapString& convertStringOrCustomIdent(const CSSValue& value)
{
    if(is<CSSStringValue>(value))
        return to<CSSStringValue>(value).value();
    return to<CSSCustomIdentValue>(value).value();
}

RefPtr<SimpleFontFace> CSSFontFaceBuilder::build(Document* document) const
{
    if(m_src == nullptr) {
        return nullptr;
    }

    FontFaceSourceList sources;
    for(const auto& value : to<CSSListValue>(*m_src)) {
        const auto& list = to<CSSListValue>(*value);
        if(auto function = to<CSSUnaryFunctionValue>(list.at(0))) {
            assert(function->id() == CSSFunctionID::Local);
            const auto& family = to<CSSCustomIdentValue>(*function->value());
            if(fontDataCache()->isFamilyAvailable(family.value())) {
                sources.emplace_front(family.value());
                break;
            }
        } else {
            const auto& url = to<CSSUrlValue>(*list.at(0));
            if(list.size() == 2) {
                const auto& function = to<CSSUnaryFunctionValue>(*list.at(1));
                assert(function.id() == CSSFunctionID::Format);
                const auto& format = convertStringOrCustomIdent(*function.value());
                if(!FontResource::supportsFormat(format.value())) {
                    continue;
                }
            }

            sources.emplace_front(url.value());
        }
    }

    sources.reverse();
    if(sources.empty())
        return nullptr;
    return SimpleFontFace::create(document, featureSettings(), variationSettings(), unicodeRanges(), std::move(sources));
}

void CSSStyleSheet::addFontFaceRule(CSSFontFaceRule& rule)
{
    CSSFontFaceBuilder builder(rule.properties());
    if(auto face = builder.build(m_document)) {
        const auto family = builder.family();
        const auto description = builder.description();
        auto& fontFace = m_fontFaces[family][description];
        if(fontFace == nullptr)
            fontFace = SegmentedFontFace::create(description);
        fontFace->add(std::move(face));
    }
}

void CSSStyleSheet::addCounterStyleRule(CSSCounterStyleRule& rule)
{
    assert(m_counterStyleMap == nullptr);
    if(m_counterStyleRules == nullptr)
        m_counterStyleRules = std::make_unique<CSSRuleList>(m_document->heap());
    m_counterStyleRules->push_back(rule);
}

void CSSStyleSheet::addMediaRule(CSSMediaRule& rule)
{
    if(m_document->supportsMediaQueries(rule.queries())) {
        addRules(rule.rules());
    }
}

static const CSSRuleList& userAgentRules()
{
    static CSSRuleList rules = []() {
        static Heap heap(1024 * 96);
        CSSParserContext context(CSSStyleOrigin::UserAgent);
        CSSParser parser(context, &heap);
        return parser.parseSheet(kUserAgentStyle);
    }();

    return rules;
}

void CSSStyleSheet::addUserAgentRules()
{
    assert(m_ruleCount == 0);
    if(m_document->isRootDocument()) {
        addRules(userAgentRules());
    }
}

} // namespace plutobook
