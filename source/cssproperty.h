/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_CSSPROPERTY_H
#define PLUTOBOOK_CSSPROPERTY_H

#include "pointer.h"
#include "globalstring.h"
#include "csstokenizer.h"
#include "color.h"
#include "url.h"

#include <span>
#include <vector>
#include <algorithm>

namespace plutobook {

enum class CSSPropertyID : uint16_t {
    Unknown,
    Custom,
    AdditiveSymbols,
    AlignContent,
    AlignItems,
    AlignSelf,
    AlignmentBaseline,
    Background,
    BackgroundAttachment,
    BackgroundClip,
    BackgroundColor,
    BackgroundImage,
    BackgroundOrigin,
    BackgroundPosition,
    BackgroundRepeat,
    BackgroundSize,
    BaselineShift,
    BlockSize,
    BookmarkLabel,
    BookmarkLevel,
    BookmarkState,
    Border,
    BorderBlock,
    BorderBlockColor,
    BorderBlockEnd,
    BorderBlockEndColor,
    BorderBlockEndStyle,
    BorderBlockEndWidth,
    BorderBlockStart,
    BorderBlockStartColor,
    BorderBlockStartStyle,
    BorderBlockStartWidth,
    BorderBlockStyle,
    BorderBlockWidth,
    BorderBottom,
    BorderBottomColor,
    BorderBottomLeftRadius,
    BorderBottomRightRadius,
    BorderBottomStyle,
    BorderBottomWidth,
    BorderCollapse,
    BorderColor,
    BorderEndEndRadius,
    BorderEndStartRadius,
    BorderHorizontalSpacing,
    BorderInline,
    BorderInlineColor,
    BorderInlineEnd,
    BorderInlineEndColor,
    BorderInlineEndStyle,
    BorderInlineEndWidth,
    BorderInlineStart,
    BorderInlineStartColor,
    BorderInlineStartStyle,
    BorderInlineStartWidth,
    BorderInlineStyle,
    BorderInlineWidth,
    BorderLeft,
    BorderLeftColor,
    BorderLeftStyle,
    BorderLeftWidth,
    BorderRadius,
    BorderRight,
    BorderRightColor,
    BorderRightStyle,
    BorderRightWidth,
    BorderSpacing,
    BorderStartEndRadius,
    BorderStartStartRadius,
    BorderStyle,
    BorderTop,
    BorderTopColor,
    BorderTopLeftRadius,
    BorderTopRightRadius,
    BorderTopStyle,
    BorderTopWidth,
    BorderVerticalSpacing,
    BorderWidth,
    Bottom,
    BoxSizing,
    BreakAfter,
    BreakBefore,
    BreakInside,
    CaptionSide,
    Clear,
    Clip,
    ClipPath,
    ClipRule,
    Color,
    ColumnBreakAfter,
    ColumnBreakBefore,
    ColumnBreakInside,
    ColumnCount,
    ColumnFill,
    ColumnGap,
    ColumnRule,
    ColumnRuleColor,
    ColumnRuleStyle,
    ColumnRuleWidth,
    ColumnSpan,
    ColumnWidth,
    Columns,
    Content,
    CounterIncrement,
    CounterReset,
    CounterSet,
    Cx,
    Cy,
    Direction,
    Display,
    DominantBaseline,
    EmptyCells,
    Fallback,
    Fill,
    FillOpacity,
    FillRule,
    Flex,
    FlexBasis,
    FlexDirection,
    FlexFlow,
    FlexGrow,
    FlexShrink,
    FlexWrap,
    Float,
    Font,
    FontFamily,
    FontFeatureSettings,
    FontKerning,
    FontSize,
    FontStretch,
    FontStyle,
    FontVariant,
    FontVariantCaps,
    FontVariantEastAsian,
    FontVariantEmoji,
    FontVariantLigatures,
    FontVariantNumeric,
    FontVariantPosition,
    FontVariationSettings,
    FontWeight,
    Gap,
    Height,
    HyphenateCharacter,
    Hyphens,
    InlineSize,
    Inset,
    InsetBlock,
    InsetBlockEnd,
    InsetBlockStart,
    InsetInline,
    InsetInlineEnd,
    InsetInlineStart,
    JustifyContent,
    Lang,
    Left,
    LetterSpacing,
    LineHeight,
    ListStyle,
    ListStyleImage,
    ListStylePosition,
    ListStyleType,
    Margin,
    MarginBlock,
    MarginBlockEnd,
    MarginBlockStart,
    MarginBottom,
    MarginInline,
    MarginInlineEnd,
    MarginInlineStart,
    MarginLeft,
    MarginRight,
    MarginTop,
    Marker,
    MarkerEnd,
    MarkerMid,
    MarkerStart,
    Mask,
    MaskType,
    MaxBlockSize,
    MaxHeight,
    MaxInlineSize,
    MaxWidth,
    MinBlockSize,
    MinHeight,
    MinInlineSize,
    MinWidth,
    MixBlendMode,
    Negative,
    ObjectFit,
    ObjectPosition,
    Opacity,
    Order,
    Orientation,
    Orphans,
    Outline,
    OutlineColor,
    OutlineOffset,
    OutlineStyle,
    OutlineWidth,
    Overflow,
    OverflowWrap,
    Pad,
    Padding,
    PaddingBlock,
    PaddingBlockEnd,
    PaddingBlockStart,
    PaddingBottom,
    PaddingInline,
    PaddingInlineEnd,
    PaddingInlineStart,
    PaddingLeft,
    PaddingRight,
    PaddingTop,
    Page,
    PageBreakAfter,
    PageBreakBefore,
    PageBreakInside,
    PageScale,
    PaintOrder,
    Position,
    Prefix,
    Quotes,
    R,
    Range,
    Right,
    RowGap,
    Rx,
    Ry,
    ShrinkToFit,
    Size,
    Src,
    StopColor,
    StopOpacity,
    Stroke,
    StrokeDasharray,
    StrokeDashoffset,
    StrokeLinecap,
    StrokeLinejoin,
    StrokeMiterlimit,
    StrokeOpacity,
    StrokeWidth,
    Suffix,
    Symbols,
    System,
    TabSize,
    TableLayout,
    TextAlign,
    TextAnchor,
    TextDecoration,
    TextDecorationColor,
    TextDecorationLine,
    TextDecorationStyle,
    TextIndent,
    TextOrientation,
    TextOverflow,
    TextTransform,
    TextUnderlineOffset,
    Top,
    Transform,
    TransformOrigin,
    UnicodeBidi,
    UnicodeRange,
    VectorEffect,
    VerticalAlign,
    Visibility,
    WhiteSpace,
    Widows,
    Width,
    WordBreak,
    WordSpacing,
    WritingMode,
    X,
    Y,
    ZIndex
};

using CSSShorthand = std::span<const CSSPropertyID>;

enum class CSSStyleOrigin : uint8_t {
    UserAgent,
    PresentationAttribute,
    Author,
    Inline,
    User
};

class CSSValue;

class CSSProperty {
public:
    CSSProperty(CSSPropertyID id, CSSStyleOrigin origin, bool important, RefPtr<const CSSValue> value)
        : m_id(id), m_origin(origin), m_important(important), m_value(std::move(value))
    {}

    CSSPropertyID id() const { return m_id; }
    CSSStyleOrigin origin() const { return m_origin; }
    bool important() const { return m_important; }
    const RefPtr<const CSSValue>& value() const { return m_value; }

    static CSSPropertyID id(std::string_view name);
    static CSSShorthand shorthand(CSSPropertyID id);

private:
    CSSPropertyID m_id;
    CSSStyleOrigin m_origin;
    bool m_important;
    RefPtr<const CSSValue> m_value;
};

using CSSPropertyList = std::pmr::vector<CSSProperty>;

enum class CSSValueID : uint16_t {
    Unknown,
    A3,
    A4,
    A5,
    Absolute,
    Additive,
    AfterEdge,
    All,
    AllPetiteCaps,
    AllSmallCaps,
    Alpha,
    Alphabetic,
    Anywhere,
    Auto,
    Avoid,
    AvoidColumn,
    AvoidPage,
    B4,
    B5,
    Balance,
    Baseline,
    BeforeEdge,
    Bevel,
    BidiOverride,
    Block,
    Bold,
    Bolder,
    BorderBox,
    Both,
    Bottom,
    BreakAll,
    BreakWord,
    Butt,
    Capitalize,
    Center,
    Central,
    Circle,
    Clip,
    CloseQuote,
    Closed,
    ClosestCorner,
    ClosestSide,
    Collapse,
    Color,
    ColorBurn,
    ColorDodge,
    Column,
    ColumnReverse,
    CommonLigatures,
    Condensed,
    Contain,
    ContentBox,
    Contextual,
    Cover,
    CurrentColor,
    Cyclic,
    Darken,
    Dashed,
    DiagonalFractions,
    Difference,
    Disc,
    DisclosureClosed,
    DisclosureOpen,
    DiscretionaryLigatures,
    Dotted,
    Double,
    Ellipse,
    Ellipsis,
    Embed,
    Emoji,
    End,
    Evenodd,
    Exclusion,
    Expanded,
    Extends,
    ExtraCondensed,
    ExtraExpanded,
    FarthestCorner,
    FarthestSide,
    Fill,
    FitContent,
    Fixed,
    Flex,
    FlexEnd,
    FlexStart,
    FullWidth,
    Groove,
    Hanging,
    HardLight,
    Hidden,
    Hide,
    HistoricalLigatures,
    HorizontalTb,
    Hue,
    Ideographic,
    Infinite,
    Inline,
    InlineBlock,
    InlineEnd,
    InlineFlex,
    InlineStart,
    InlineTable,
    Inset,
    Inside,
    Isolate,
    IsolateOverride,
    Italic,
    Jis04,
    Jis78,
    Jis83,
    Jis90,
    Justify,
    KeepAll,
    Landscape,
    Large,
    Larger,
    Ledger,
    Left,
    Legal,
    Letter,
    Lighten,
    Lighter,
    LineThrough,
    LiningNums,
    ListItem,
    Local,
    Lowercase,
    Ltr,
    Luminance,
    Luminosity,
    Manual,
    Markers,
    Mathematical,
    MaxContent,
    Medium,
    Middle,
    MinContent,
    Miter,
    Mixed,
    Multiply,
    NoChange,
    NoCloseQuote,
    NoCommonLigatures,
    NoContextual,
    NoDiscretionaryLigatures,
    NoHistoricalLigatures,
    None,
    NonScalingStroke,
    Nonzero,
    NoOpenQuote,
    NoRepeat,
    Normal,
    Nowrap,
    Numeric,
    Oblique,
    Off,
    OldstyleNums,
    On,
    Open,
    OpenQuote,
    Ordinal,
    Outset,
    Outside,
    Overlay,
    Overline,
    PaddingBox,
    Page,
    PetiteCaps,
    Portrait,
    Pre,
    PreLine,
    PreWrap,
    ProportionalNums,
    ProportionalWidth,
    Recto,
    Relative,
    Repeat,
    RepeatX,
    RepeatY,
    ResetSize,
    Ridge,
    Right,
    Round,
    Row,
    RowReverse,
    Rtl,
    Ruby,
    Saturation,
    ScaleDown,
    Screen,
    Scroll,
    SemiCondensed,
    SemiExpanded,
    Separate,
    Show,
    Simplified,
    SlashedZero,
    Small,
    SmallCaps,
    Smaller,
    SoftLight,
    Solid,
    Space,
    SpaceAround,
    SpaceBetween,
    SpaceEvenly,
    Square,
    StackedFractions,
    Start,
    Static,
    Stretch,
    Stroke,
    Sub,
    Super,
    Symbolic,
    Table,
    TableCaption,
    TableCell,
    TableColumn,
    TableColumnGroup,
    TableFooterGroup,
    TableHeaderGroup,
    TableRow,
    TableRowGroup,
    TabularNums,
    Text,
    TextAfterEdge,
    TextBeforeEdge,
    TextBottom,
    TextTop,
    Thick,
    Thin,
    TitlingCaps,
    Top,
    Traditional,
    UltraCondensed,
    UltraExpanded,
    Underline,
    Unicase,
    Unicode,
    Uppercase,
    Upright,
    UseScript,
    Verso,
    VerticalLr,
    VerticalRl,
    Visible,
    Wavy,
    Wrap,
    WrapReverse,
    XLarge,
    XSmall,
    XxLarge,
    XxSmall,
    XxxLarge,
    MaxCSSValueID
};

constexpr auto kNumCSSValueIDs = static_cast<int>(CSSValueID::MaxCSSValueID);

enum class CSSValueType {
    Initial,
    Inherit,
    Unset,
    Ident,
    CustomIdent,
    CustomProperty,
    VariableReference,
    Integer,
    Number,
    Percent,
    Angle,
    Length,
    Calc,
    Attr,
    String,
    LocalUrl,
    Url,
    Image,
    Color,
    Counter,
    FontFeature,
    FontVariation,
    UnicodeRange,
    Pair,
    Rect,
    List,
    Function,
    UnaryFunction
};

class BoxStyle;

class CSSValue : public HeapMember, public RefCounted<CSSValue> {
public:
    CSSValue() = default;
    virtual ~CSSValue() = default;
    virtual CSSValueType type() const = 0;
    virtual bool needsResolve() const { return false; }
    virtual RefPtr<const CSSValue> resolve(const BoxStyle* style) const { return this; }
    CSSValueID id() const;
};

using CSSValueList = std::pmr::vector<RefPtr<const CSSValue>>;

class CSSInitialValue final : public CSSValue {
public:
    static RefPtr<CSSInitialValue> create();

    CSSValueType type() const final { return CSSValueType::Initial; }

private:
    CSSInitialValue() = default;
    friend class CSSValuePool;
};

template<>
struct is_a<CSSInitialValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Initial; }
};

class CSSInheritValue final : public CSSValue {
public:
    static RefPtr<CSSInheritValue> create();

    CSSValueType type() const final { return CSSValueType::Inherit; }

private:
    CSSInheritValue() = default;
    friend class CSSValuePool;
};

template<>
struct is_a<CSSInheritValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Inherit; }
};

class CSSUnsetValue final : public CSSValue {
public:
    static RefPtr<CSSUnsetValue> create();

    CSSValueType type() const final { return CSSValueType::Unset; }

private:
    CSSUnsetValue() = default;
    friend class CSSValuePool;
};

template<>
struct is_a<CSSUnsetValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Unset; }
};

class CSSIdentValue final : public CSSValue {
public:
    static RefPtr<CSSIdentValue> create(CSSValueID value);

    CSSValueID value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::Ident; }

private:
    CSSIdentValue(CSSValueID value) : m_value(value) {}
    CSSValueID m_value;
    friend class CSSValuePool;
};

template<>
struct is_a<CSSIdentValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Ident; }
};

inline CSSValueID CSSValue::id() const
{
    if(auto ident = to<CSSIdentValue>(this))
        return ident->value();
    return CSSValueID::Unknown;
}

class CSSCustomIdentValue final : public CSSValue {
public:
    static RefPtr<CSSCustomIdentValue> create(Heap* heap, const GlobalString& value);

    const GlobalString& value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::CustomIdent; }

private:
    CSSCustomIdentValue(const GlobalString& value) : m_value(value) {}
    GlobalString m_value;
};

inline RefPtr<CSSCustomIdentValue> CSSCustomIdentValue::create(Heap* heap, const GlobalString& value)
{
    return adoptPtr(new (heap) CSSCustomIdentValue(value));
}

template<>
struct is_a<CSSCustomIdentValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::CustomIdent; }
};


using CSSVariableTokenList = std::pmr::vector<CSSToken>;

class CSSVariableData : public HeapMember, public RefCounted<CSSVariableData> {
public:
    static RefPtr<CSSVariableData> create(Heap* heap, CSSVariableTokenList tokens);
    static RefPtr<CSSVariableData> create(Heap* heap, const CSSTokenStream& value, bool containsVariables);

    bool substitute(const BoxStyle* style, CSSVariableTokenList& output) const;
    bool containsVariables() const { return m_containsVariables; }
    const CSSVariableTokenList& tokens() const { return m_tokens; }

    bool isKeyword(std::string_view name) const;

    bool isInitial() const;
    bool isInherit() const;
    bool isUnset() const;

private:
    CSSVariableData(bool containsVariables, CSSVariableTokenList tokens)
        : m_containsVariables(containsVariables), m_tokens(std::move(tokens))
    {}

    bool m_containsVariables;
    CSSVariableTokenList m_tokens;
};

inline RefPtr<CSSVariableData> CSSVariableData::create(Heap* heap, CSSVariableTokenList tokens)
{
    return adoptPtr(new (heap) CSSVariableData(false, std::move(tokens)));
}

class CSSCustomPropertyValue final : public CSSValue {
public:
    static RefPtr<CSSCustomPropertyValue> create(Heap* heap, const HeapString& name, RefPtr<CSSVariableData> value);

    const HeapString& name() const { return m_name; }
    const RefPtr<CSSVariableData>& value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::CustomProperty; }

    RefPtr<CSSVariableData> resolveVariables(const BoxStyle* style) const;

private:
    CSSCustomPropertyValue(const HeapString& name, RefPtr<CSSVariableData> value);
    HeapString m_name;
    RefPtr<CSSVariableData> m_value;
};

template<>
struct is_a<CSSCustomPropertyValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::CustomProperty; }
};

class CSSParserContext {
public:
    CSSParserContext(CSSStyleOrigin origin, Url&& baseUrl) = delete;
    explicit CSSParserContext(CSSStyleOrigin origin, const Url& baseUrl = aboutBlankUrl())
        : m_origin(origin), m_baseUrl(baseUrl)
    {}

    bool caseInsensitiveNames() const { return m_caseInsensitiveNames; }
    bool allowUnitlessLengths() const { return m_allowUnitlessLengths; }

    void setCaseInsensitiveNames(bool value) { m_caseInsensitiveNames = value; }
    void setAllowUnitlessLengths(bool value) { m_allowUnitlessLengths = value; }

    CSSStyleOrigin origin() const { return m_origin; }
    const Url& baseUrl() const { return m_baseUrl; }

    Url completeUrl(std::string_view url) const { return m_baseUrl.complete(url); }

private:
    bool m_caseInsensitiveNames = false;
    bool m_allowUnitlessLengths = false;
    CSSStyleOrigin m_origin;
    const Url& m_baseUrl;
};

class CSSVariableReferenceValue final : public CSSValue {
public:
    static RefPtr<CSSVariableReferenceValue> create(Heap* heap, const CSSParserContext& context, CSSPropertyID id, bool important, RefPtr<CSSVariableData> value);

    CSSPropertyID id() const { return m_id; }
    bool important() const { return m_important; }
    const RefPtr<CSSVariableData>& value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::VariableReference; }

    CSSPropertyList resolveVariables(const BoxStyle* style) const;

private:
    CSSVariableReferenceValue(const CSSParserContext& context, CSSPropertyID id, bool important, RefPtr<CSSVariableData> value);
    Url m_baseUrl;
    CSSStyleOrigin m_origin;
    bool m_caseInsensitiveNames;
    bool m_allowUnitlessLengths;
    bool m_important;
    CSSPropertyID m_id;
    RefPtr<CSSVariableData> m_value;
};

template<>
struct is_a<CSSVariableReferenceValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::VariableReference; }
};

class CSSIntegerValue final : public CSSValue {
public:
    static RefPtr<CSSIntegerValue> create(Heap* heap, int value);

    int value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::Integer; }

private:
    CSSIntegerValue(int value) : m_value(value) {}
    int m_value;
};

inline RefPtr<CSSIntegerValue> CSSIntegerValue::create(Heap* heap, int value)
{
    return adoptPtr(new (heap) CSSIntegerValue(value));
}

template<>
struct is_a<CSSIntegerValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Integer; }
};

class CSSNumberValue final : public CSSValue {
public:
    static RefPtr<CSSNumberValue> create(Heap* heap, float value);

    float value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::Number; }

private:
    CSSNumberValue(float value) : m_value(value) {}
    float m_value;
};

inline RefPtr<CSSNumberValue> CSSNumberValue::create(Heap* heap, float value)
{
    return adoptPtr(new (heap) CSSNumberValue(value));
}

template<>
struct is_a<CSSNumberValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Number; }
};

class CSSPercentValue final : public CSSValue {
public:
    static RefPtr<CSSPercentValue> create(Heap* heap, float value);

    float value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::Percent; }

private:
    CSSPercentValue(float value) : m_value(value) {}
    float m_value;
};

inline RefPtr<CSSPercentValue> CSSPercentValue::create(Heap* heap, float value)
{
    return adoptPtr(new (heap) CSSPercentValue(value));
}

template<>
struct is_a<CSSPercentValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Percent; }
};

class CSSAngleValue final : public CSSValue {
public:
    static RefPtr<CSSAngleValue> create(Heap* heap, float valueInDegrees);

    float valueInDegrees() const { return m_valueInDegrees; }
    CSSValueType type() const final { return CSSValueType::Angle; }

private:
    CSSAngleValue(float valueInDegrees) : m_valueInDegrees(valueInDegrees) {}
    float m_valueInDegrees;
};

inline RefPtr<CSSAngleValue> CSSAngleValue::create(Heap* heap, float valueInDegrees)
{
    return adoptPtr(new (heap) CSSAngleValue(valueInDegrees));
}

template<>
struct is_a<CSSAngleValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Angle; }
};

enum class CSSLengthUnit : uint8_t {
    None,
    Pixels,
    ViewportWidth,
    ViewportHeight,
    ViewportMin,
    ViewportMax,
    Ems,
    Rems,
    Exs,
    Rexs,
    Chs,
    Rchs,
    Ics,
    Rics,
    Caps,
    Rcaps,
    Lhs,
    Rlhs
};

class CSSLengthValue final : public CSSValue {
public:
    static RefPtr<CSSLengthValue> create(Heap* heap, float value, CSSLengthUnit unit);

    float value() const { return m_value; }
    CSSLengthUnit unit() const { return m_unit; }
    CSSValueType type() const final { return CSSValueType::Length; }
    bool needsResolve() const final { return m_unit != CSSLengthUnit::None && m_unit != CSSLengthUnit::Pixels; }
    RefPtr<const CSSValue> resolve(const BoxStyle* style) const final;

private:
    CSSLengthValue(float value, CSSLengthUnit unit)
        : m_value(value), m_unit(unit)
    {}

    float m_value;
    CSSLengthUnit m_unit;
};

inline RefPtr<CSSLengthValue> CSSLengthValue::create(Heap* heap, float value, CSSLengthUnit unit)
{
    return adoptPtr(new (heap) CSSLengthValue(value, unit));
}

template<>
struct is_a<CSSLengthValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Length; }
};

class Document;

class CSSLengthResolver {
public:
    explicit CSSLengthResolver(const BoxStyle* style);
    explicit CSSLengthResolver(const Document* document);

    float resolveLength(const CSSValue& value, float available = 0.f) const;
    float resolveLength(const CSSLengthValue& length) const;
    float resolveLength(float value, CSSLengthUnit unit) const;

private:
    float emFontSize() const;
    float remFontSize() const;

    float exFontSize() const;
    float rexFontSize() const;

    float chFontSize() const;
    float rchFontSize() const;

    float icFontSize() const;
    float ricFontSize() const;

    float capFontSize() const;
    float rcapFontSize() const;

    float lineHeight() const;
    float rootLineHeight() const;

    float viewportWidth() const;
    float viewportHeight() const;

    float viewportMin() const;
    float viewportMax() const;

    const BoxStyle* m_style;
    const Document* m_document;
};

enum class CSSCalcOperator : uint8_t {
    None,
    Add,
    Sub,
    Mul,
    Div,
    Min,
    Max,
    Clamp,
    Mod,
    Rem,
    RoundNearest,
    RoundUp,
    RoundDown,
    RoundToZero,
    Pow,
    Log,
    Hypot,
    Atan2,
    Abs,
    Sign,
    Sqrt,
    Exp,
    Sin,
    Cos,
    Tan,
    Asin,
    Acos,
    Atan
};

enum class CSSCalcType : uint8_t {
    Number,
    Angle,
    Length,
    Percent,
    LengthPercent
};

struct CSSCalc {
    explicit CSSCalc(CSSCalcOperator op) : op(op) {}
    CSSCalc(CSSCalcType type, float value, CSSLengthUnit unit = CSSLengthUnit::None)
        : type(type), unit(unit), value(value)
    {}

    CSSCalcOperator op = CSSCalcOperator::None;
    CSSCalcType type = CSSCalcType::Number;
    CSSLengthUnit unit = CSSLengthUnit::None;
    float value = 0;
};

using CSSCalcList = std::pmr::vector<CSSCalc>;

constexpr float kCalcInfinity = 1e9f;

float evaluateCalcValues(const CSSCalcList& values, const CSSLengthResolver* resolver = nullptr, float available = 100.f);

class CSSCalcValue final : public CSSValue {
public:
    static RefPtr<CSSCalcValue> create(Heap* heap, CSSCalcType resultType, bool allowNegativeValues, CSSCalcList values);

    CSSCalcType resultType() const { return m_resultType; }
    bool allowNegativeValues() const { return m_allowNegativeValues; }
    const CSSCalcList& values() const { return m_values; }
    CSSValueType type() const final { return CSSValueType::Calc; }
    bool needsResolve() const final;
    RefPtr<const CSSValue> resolve(const BoxStyle* style) const final;

    float evaluate(const CSSLengthResolver* resolver, float available = 100.f) const;

private:
    CSSCalcValue(CSSCalcType resultType, bool allowNegativeValues, CSSCalcList values)
        : m_resultType(resultType), m_allowNegativeValues(allowNegativeValues)
        , m_values(std::move(values))
    {}

    const CSSCalcType m_resultType;
    const bool m_allowNegativeValues;
    CSSCalcList m_values;
};

inline RefPtr<CSSCalcValue> CSSCalcValue::create(Heap* heap, CSSCalcType resultType, bool allowNegativeValues, CSSCalcList values)
{
    return adoptPtr(new (heap) CSSCalcValue(resultType, allowNegativeValues, std::move(values)));
}

inline bool containsRelativeCalcLength(const CSSCalcList& values)
{
    return std::ranges::any_of(values, [](const auto& item) {
        return item.type == CSSCalcType::Length && item.unit != CSSLengthUnit::Pixels;
    });
}

inline bool CSSCalcValue::needsResolve() const
{
    if(m_resultType == CSSCalcType::LengthPercent)
        return containsRelativeCalcLength(m_values);
    return true;
}

template<>
struct is_a<CSSCalcValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Calc; }
};

class CSSAttrValue final : public CSSValue {
public:
    static RefPtr<CSSAttrValue> create(Heap* heap, const GlobalString& name, const HeapString& fallback);

    const GlobalString& name() const { return m_name; }
    const HeapString& fallback() const { return m_fallback; }
    CSSValueType type() const final { return CSSValueType::Attr; }

private:
    CSSAttrValue(const GlobalString& name, const HeapString& fallback)
        : m_name(name), m_fallback(fallback)
    {}

    GlobalString m_name;
    HeapString m_fallback;
};

inline RefPtr<CSSAttrValue> CSSAttrValue::create(Heap* heap, const GlobalString& name, const HeapString& fallback)
{
    return adoptPtr(new (heap) CSSAttrValue(name, fallback));
}

template<>
struct is_a<CSSAttrValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Attr; }
};

class CSSStringValue final : public CSSValue {
public:
    static RefPtr<CSSStringValue> create(Heap* heap, const HeapString& value);

    const HeapString& value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::String; }

private:
    CSSStringValue(const HeapString& value) : m_value(value) {}
    HeapString m_value;
};

inline RefPtr<CSSStringValue> CSSStringValue::create(Heap* heap, const HeapString& value)
{
    return adoptPtr(new (heap) CSSStringValue(value));
}

template<>
struct is_a<CSSStringValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::String; }
};

class CSSLocalUrlValue final : public CSSValue {
public:
    static RefPtr<CSSLocalUrlValue> create(Heap* heap, const HeapString& value);

    const HeapString& value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::LocalUrl; }

private:
    CSSLocalUrlValue(const HeapString& value) : m_value(value) {}
    HeapString m_value;
};

inline RefPtr<CSSLocalUrlValue> CSSLocalUrlValue::create(Heap* heap, const HeapString& value)
{
    return adoptPtr(new (heap) CSSLocalUrlValue(value));
}

template<>
struct is_a<CSSLocalUrlValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::LocalUrl; }
};

class CSSUrlValue final : public CSSValue {
public:
    static RefPtr<CSSUrlValue> create(Heap* heap, Url value);

    const Url& value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::Url; }

private:
    CSSUrlValue(Url value) : m_value(std::move(value)) {}
    Url m_value;
};

inline RefPtr<CSSUrlValue> CSSUrlValue::create(Heap* heap, Url value)
{
    return adoptPtr(new (heap) CSSUrlValue(std::move(value)));
}

template<>
struct is_a<CSSUrlValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Url; }
};

class Image;

class CSSImageValue : public CSSValue {
public:
    virtual RefPtr<Image> image(const BoxStyle* style) const = 0;
    virtual bool hasImage(const BoxStyle* style) const;
    CSSValueType type() const final { return CSSValueType::Image; }
};

template<>
struct is_a<CSSImageValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Image; }
};

class CSSUrlImageValue final : public CSSImageValue {
public:
    static RefPtr<CSSUrlImageValue> create(Heap* heap, Url value);

    const Url& value() const { return m_value; }
    RefPtr<Image> image(const BoxStyle* style) const final;

private:
    CSSUrlImageValue(Url value);
    const Url m_value;
    mutable RefPtr<Image> m_image;
};

class CSSColorValue final : public CSSValue {
public:
    static RefPtr<CSSColorValue> create(Heap* heap, const Color& value);

    const Color& value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::Color; }

private:
    CSSColorValue(Color value) : m_value(value) {}
    Color m_value;
};

inline RefPtr<CSSColorValue> CSSColorValue::create(Heap* heap, const Color& value)
{
    return adoptPtr(new (heap) CSSColorValue(value));
}

template<>
struct is_a<CSSColorValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Color; }
};

class CSSCounterValue final : public CSSValue {
public:
    static RefPtr<CSSCounterValue> create(Heap* heap, const GlobalString& identifier, const GlobalString& listStyle, const HeapString& separator);

    const GlobalString& identifier() const { return m_identifier; }
    const GlobalString& listStyle() const { return m_listStyle; }
    const HeapString& separator() const { return m_separator; }
    CSSValueType type() const final { return CSSValueType::Counter; }

private:
    CSSCounterValue(const GlobalString& identifier, const GlobalString& listStyle, const HeapString& separator)
        : m_identifier(identifier), m_listStyle(listStyle), m_separator(separator)
    {}

    GlobalString m_identifier;
    GlobalString m_listStyle;
    HeapString m_separator;
};

inline RefPtr<CSSCounterValue> CSSCounterValue::create(Heap* heap, const GlobalString& identifier, const GlobalString& listStyle, const HeapString& separator)
{
    return adoptPtr(new (heap) CSSCounterValue(identifier, listStyle, separator));
}

template<>
struct is_a<CSSCounterValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Counter; }
};

class CSSFontFeatureValue final : public CSSValue {
public:
    static RefPtr<CSSFontFeatureValue> create(Heap* heap, const GlobalString& tag, int value);

    const GlobalString& tag() const { return m_tag; }
    int value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::FontFeature; }

private:
    CSSFontFeatureValue(const GlobalString& tag, int value)
        : m_tag(tag), m_value(value)
    {}

    GlobalString m_tag;
    int m_value;
};

inline RefPtr<CSSFontFeatureValue> CSSFontFeatureValue::create(Heap* heap, const GlobalString& tag, int value)
{
    return adoptPtr(new (heap) CSSFontFeatureValue(tag, value));
}

template<>
struct is_a<CSSFontFeatureValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::FontFeature; }
};

class CSSFontVariationValue final : public CSSValue {
public:
    static RefPtr<CSSFontVariationValue> create(Heap* heap, const GlobalString& tag, float value);

    const GlobalString& tag() const { return m_tag; }
    float value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::FontVariation; }

private:
    CSSFontVariationValue(const GlobalString& tag, float value)
        : m_tag(tag), m_value(value)
    {}

    GlobalString m_tag;
    float m_value;
};

inline RefPtr<CSSFontVariationValue> CSSFontVariationValue::create(Heap* heap, const GlobalString& tag, float value)
{
    return adoptPtr(new (heap) CSSFontVariationValue(tag, value));
}

template<>
struct is_a<CSSFontVariationValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::FontVariation; }
};

class CSSUnicodeRangeValue final : public CSSValue {
public:
    static RefPtr<CSSUnicodeRangeValue> create(Heap* heap, uint32_t from, uint32_t to);

    uint32_t from() const { return m_from; }
    uint32_t to() const { return m_to; }
    CSSValueType type() const final { return CSSValueType::UnicodeRange; }

private:
    CSSUnicodeRangeValue(uint32_t from, uint32_t to)
        : m_from(from), m_to(to)
    {}

    uint32_t m_from;
    uint32_t m_to;
};

inline RefPtr<CSSUnicodeRangeValue> CSSUnicodeRangeValue::create(Heap* heap, uint32_t from, uint32_t to)
{
    return adoptPtr(new (heap) CSSUnicodeRangeValue(from, to));
}

template<>
struct is_a<CSSUnicodeRangeValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::UnicodeRange; }
};

class CSSPairValue final : public CSSValue {
public:
    static RefPtr<CSSPairValue> create(Heap* heap, RefPtr<const CSSValue> first, RefPtr<const CSSValue> second);

    const RefPtr<const CSSValue>& first() const { return m_first; }
    const RefPtr<const CSSValue>& second() const { return m_second; }
    CSSValueType type() const final { return CSSValueType::Pair; }
    bool needsResolve() const final { return m_first->needsResolve() || m_second->needsResolve(); }
    RefPtr<const CSSValue> resolve(const BoxStyle* style) const final;

private:
    CSSPairValue(RefPtr<const CSSValue> first, RefPtr<const CSSValue> second)
        : m_first(std::move(first)), m_second(std::move(second))
    {}

    RefPtr<const CSSValue> m_first;
    RefPtr<const CSSValue> m_second;
};

inline RefPtr<CSSPairValue> CSSPairValue::create(Heap* heap, RefPtr<const CSSValue> first, RefPtr<const CSSValue> second)
{
    return adoptPtr(new (heap) CSSPairValue(std::move(first), std::move(second)));
}

template<>
struct is_a<CSSPairValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Pair; }
};

class CSSRectValue final : public CSSValue {
public:
    static RefPtr<CSSRectValue> create(Heap* heap, RefPtr<const CSSValue> top, RefPtr<const CSSValue> right, RefPtr<const CSSValue> bottom, RefPtr<const CSSValue> left);

    const RefPtr<const CSSValue>& top() const { return m_top; }
    const RefPtr<const CSSValue>& right() const { return m_right; }
    const RefPtr<const CSSValue>& bottom() const { return m_bottom; }
    const RefPtr<const CSSValue>& left() const { return m_left; }
    CSSValueType type() const final { return CSSValueType::Rect; }
    bool needsResolve() const final;
    RefPtr<const CSSValue> resolve(const BoxStyle* style) const final;

private:
    CSSRectValue(RefPtr<const CSSValue> top, RefPtr<const CSSValue> right, RefPtr<const CSSValue> bottom, RefPtr<const CSSValue> left)
        : m_top(std::move(top)), m_right(std::move(right)), m_bottom(std::move(bottom)), m_left(std::move(left))
    {}

    RefPtr<const CSSValue> m_top;
    RefPtr<const CSSValue> m_right;
    RefPtr<const CSSValue> m_bottom;
    RefPtr<const CSSValue> m_left;
};

inline bool CSSRectValue::needsResolve() const
{
    return m_top->needsResolve() || m_right->needsResolve()
        || m_bottom->needsResolve() || m_left->needsResolve();
}

inline RefPtr<CSSRectValue> CSSRectValue::create(Heap* heap, RefPtr<const CSSValue> top, RefPtr<const CSSValue> right, RefPtr<const CSSValue> bottom, RefPtr<const CSSValue> left)
{
    return adoptPtr(new (heap) CSSRectValue(std::move(top), std::move(right), std::move(bottom), std::move(left)));
}

template<>
struct is_a<CSSRectValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Rect; }
};

class CSSListValue : public CSSValue {
public:
    static RefPtr<CSSListValue> create(Heap* heap, CSSValueList values);

    using Iterator = CSSValueList::const_iterator;
    Iterator begin() const { return m_values.begin(); }
    Iterator end() const { return m_values.end(); }

    const RefPtr<const CSSValue>& front() const { return m_values.front(); }
    const RefPtr<const CSSValue>& back() const { return m_values.back(); }
    const RefPtr<const CSSValue>& at(size_t index) const { return m_values.at(index); }
    const CSSValueList& values() const { return m_values; }
    size_t size() const { return m_values.size(); }
    bool empty() const { return m_values.empty(); }
    CSSValueType type() const override { return CSSValueType::List; }
    bool needsResolve() const final;
    RefPtr<const CSSValue> resolve(const BoxStyle* style) const override;

protected:
    CSSListValue(CSSValueList values) : m_values(std::move(values)) {}
    CSSValueList resolveValues(const BoxStyle* style) const;
    CSSValueList m_values;
};

inline RefPtr<CSSListValue> CSSListValue::create(Heap* heap, CSSValueList values)
{
    return adoptPtr(new (heap) CSSListValue(std::move(values)));
}

inline bool CSSListValue::needsResolve() const
{
    return std::ranges::any_of(m_values, [](const auto& value) { return value->needsResolve(); });
}

template<>
struct is_a<CSSListValue> {
    static bool check(const CSSValue& value) {
        return value.type() == CSSValueType::List
            || value.type() == CSSValueType::Function;
    }
};

enum class CSSFunctionID {
    Element,
    Format,
    Leader,
    LinearGradient,
    Local,
    Matrix,
    Qrcode,
    RadialGradient,
    RepeatingLinearGradient,
    RepeatingRadialGradient,
    Rotate,
    Running,
    Scale,
    ScaleX,
    ScaleY,
    Skew,
    SkewX,
    SkewY,
    Translate,
    TranslateX,
    TranslateY
};

class CSSFunctionValue final : public CSSListValue {
public:
    static RefPtr<CSSFunctionValue> create(Heap* heap, CSSFunctionID id, CSSValueList values);

    CSSFunctionID id() const { return m_id; }
    CSSValueType type() const final { return CSSValueType::Function; }
    RefPtr<const CSSValue> resolve(const BoxStyle* style) const final;

private:
    CSSFunctionValue(CSSFunctionID id, CSSValueList values)
        : CSSListValue(std::move(values))
        , m_id(id)
    {}

    CSSFunctionID m_id;
};

inline RefPtr<CSSFunctionValue> CSSFunctionValue::create(Heap* heap, CSSFunctionID id, CSSValueList values)
{
    return adoptPtr(new (heap) CSSFunctionValue(id, std::move(values)));
}

template<>
struct is_a<CSSFunctionValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::Function; }
};

class CSSGradientValue final : public CSSImageValue {
public:
    static RefPtr<CSSGradientValue> create(Heap* heap, CSSFunctionID id, RefPtr<const CSSValue> geometry, RefPtr<const CSSValue> stops);

    CSSFunctionID id() const { return m_id; }
    const RefPtr<const CSSValue>& geometry() const { return m_geometry; }
    const RefPtr<const CSSValue>& stops() const { return m_stops; }
    RefPtr<Image> image(const BoxStyle* style) const final;
    bool hasImage(const BoxStyle* style) const final { return true; }
    bool needsResolve() const final { return m_geometry->needsResolve() || m_stops->needsResolve(); }
    RefPtr<const CSSValue> resolve(const BoxStyle* style) const final;

private:
    CSSGradientValue(CSSFunctionID id, RefPtr<const CSSValue> geometry, RefPtr<const CSSValue> stops);
    CSSFunctionID m_id;
    RefPtr<const CSSValue> m_geometry;
    RefPtr<const CSSValue> m_stops;
};

class CSSUnaryFunctionValue final : public CSSValue {
public:
    static RefPtr<CSSUnaryFunctionValue> create(Heap* heap, CSSFunctionID id, RefPtr<const CSSValue> value);

    CSSFunctionID id() const { return m_id; }
    const RefPtr<const CSSValue>& value() const { return m_value; }
    CSSValueType type() const final { return CSSValueType::UnaryFunction; }

private:
    CSSUnaryFunctionValue(CSSFunctionID id, RefPtr<const CSSValue> value)
        : m_id(id), m_value(std::move(value))
    {}

    CSSFunctionID m_id;
    RefPtr<const CSSValue> m_value;
};

inline RefPtr<CSSUnaryFunctionValue> CSSUnaryFunctionValue::create(Heap* heap, CSSFunctionID id, RefPtr<const CSSValue> value)
{
    return adoptPtr(new (heap) CSSUnaryFunctionValue(id, std::move(value)));
}

template<>
struct is_a<CSSUnaryFunctionValue> {
    static bool check(const CSSValue& value) { return value.type() == CSSValueType::UnaryFunction; }
};

} // namespace plutobook

#endif // PLUTOBOOK_CSSPROPERTY_H
