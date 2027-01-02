/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "cssparser.h"
#include "csstokenizer.h"
#include "stringutils.h"
#include "document.h"

#include <numbers>
#include <algorithm>
#include <cmath>

namespace plutobook {

CSSParser::CSSParser(const CSSParserContext& context, Heap* heap)
    : m_heap(heap), m_context(context)
{
}

CSSRuleList CSSParser::parseSheet(std::string_view content)
{
    CSSRuleList rules;
    CSSTokenizer tokenizer(content);
    CSSTokenStream input(tokenizer.tokenize());
    consumeRuleList(input, rules);
    return rules;
}

CSSPropertyList CSSParser::parseStyle(std::string_view content)
{
    CSSPropertyList properties;
    CSSTokenizer tokenizer(content);
    CSSTokenStream input(tokenizer.tokenize());
    consumeDeclarationList(input, properties, CSSRuleType::Style);
    return properties;
}

CSSMediaQueryList CSSParser::parseMediaQueries(std::string_view content)
{
    CSSMediaQueryList queries;
    CSSTokenizer tokenizer(content);
    CSSTokenStream input(tokenizer.tokenize());
    consumeMediaQueries(input, queries);
    return queries;
}

CSSPropertyList CSSParser::parseSubstitutedValue(CSSTokenStream input, CSSPropertyID id, bool important)
{
    CSSPropertyList properties;
    if(consumeDescriptor(input, properties, id, important)) {
        return properties;
    }

    assert(properties.empty());
    addExpandedProperty(properties, id, important, CSSUnsetValue::create());
    return properties;
}

template<typename T>
struct CSSIdentEntry {
    template<unsigned int N>
    constexpr CSSIdentEntry(const char(&name)[N], T value)
        : name(name), value(value), length(N - 1)
    {}

    const char* name;
    const T value;
    const int length;
};

using CSSIdentValueEntry = CSSIdentEntry<CSSValueID>;

constexpr bool identMatches(const char* name, int length, std::string_view ident)
{
    if(length != ident.length())
        return false;
    for(int i = 0; i < length; ++i) {
        auto cc = name[i];
        assert(!isUpper(cc));
        if(cc != toLower(ident[i])) {
            return false;
        }
    }

    return true;
}

template<unsigned int N>
constexpr bool identMatches(const char(&name)[N], std::string_view ident)
{
    return identMatches(name, N - 1, ident);
}

template<typename T, unsigned int N>
constexpr std::optional<T> matchIdent(const CSSIdentEntry<T>(&table)[N], std::string_view ident)
{
    for(const auto& entry : table) {
        if(identMatches(entry.name, entry.length, ident)) {
            return entry.value;
        }
    }

    return std::nullopt;
}

template<unsigned int N>
static bool consumeIdentIncludingWhitespace(CSSTokenStream& input, const char(&name)[N])
{
    if(input->type() == CSSToken::Type::Ident && identMatches(name, input->data())) {
        input.consumeIncludingWhitespace();
        return true;
    }

    return false;
}

static CSSMediaQuery::Restrictor consumeMediaRestrictor(CSSTokenStream& input)
{
    if(consumeIdentIncludingWhitespace(input, "only"))
        return CSSMediaQuery::Restrictor::Only;
    if(consumeIdentIncludingWhitespace(input, "not"))
        return CSSMediaQuery::Restrictor::Not;
    return CSSMediaQuery::Restrictor::None;
}

static CSSMediaQuery::Type consumeMediaType(CSSTokenStream& input)
{
    if(input->type() != CSSToken::Type::Ident)
        return CSSMediaQuery::Type::None;
    auto name = input->data();
    if(identMatches("only", name) || identMatches("not", name) || identMatches("and", name)
        || identMatches("or", name) || identMatches("layer", name)) {
        return CSSMediaQuery::Type::None;
    }

    input.consumeIncludingWhitespace();
    if(identMatches("all", name))
        return CSSMediaQuery::Type::All;
    if(identMatches("print", name))
        return CSSMediaQuery::Type::Print;
    if(identMatches("screen", name))
        return CSSMediaQuery::Type::Screen;
    return CSSMediaQuery::Type::Unknown;
}

bool CSSParser::consumeMediaFeature(CSSTokenStream& input, CSSMediaFeatureList& features)
{
    if(input->type() != CSSToken::Type::LeftParenthesis)
        return false;
    auto block = input.consumeBlock();
    block.consumeWhitespace();
    if(block->type() != CSSToken::Type::Ident)
        return false;
    static constexpr CSSIdentEntry<CSSPropertyID> table[] = {
        {"width", CSSPropertyID::Width},
        {"min-width", CSSPropertyID::MinWidth},
        {"max-width", CSSPropertyID::MaxWidth},
        {"height", CSSPropertyID::Height},
        {"min-height", CSSPropertyID::MinHeight},
        {"max-height", CSSPropertyID::MaxHeight},
        {"orientation", CSSPropertyID::Orientation}
    };

    auto id = matchIdent(table, block->data());
    if(id == std::nullopt)
        return false;
    block.consumeIncludingWhitespace();
    if(block->type() != CSSToken::Type::Colon)
        return false;
    block.consumeIncludingWhitespace();

    RefPtr<CSSValue> value;
    switch(id.value()) {
    case CSSPropertyID::Width:
    case CSSPropertyID::MinWidth:
    case CSSPropertyID::MaxWidth:
    case CSSPropertyID::Height:
    case CSSPropertyID::MinHeight:
    case CSSPropertyID::MaxHeight:
        value = consumeLength(block, false, false);
        break;
    case CSSPropertyID::Orientation:
        value = consumeOrientation(block);
        break;
    default:
        assert(false);
    }

    if(value == nullptr || !block.empty())
        return false;
    features.emplace_front(*id, std::move(value));
    input.consumeWhitespace();
    return true;
}

bool CSSParser::consumeMediaFeatures(CSSTokenStream& input, CSSMediaFeatureList& features)
{
    do {
        if(!consumeMediaFeature(input, features))
            return false;
    } while(consumeIdentIncludingWhitespace(input, "and"));
    return true;
}

bool CSSParser::consumeMediaQuery(CSSTokenStream& input, CSSMediaQueryList& queries)
{
    auto restrictor = consumeMediaRestrictor(input);
    auto type = consumeMediaType(input);
    if(type == CSSMediaQuery::Type::None
        && restrictor == CSSMediaQuery::Restrictor::Only) {
        return false;
    }

    CSSMediaFeatureList features;
    if(type == CSSMediaQuery::Type::None
        && restrictor == CSSMediaQuery::Restrictor::Not) {
        if(!consumeMediaFeature(input, features))
            return false;
    } else if(type == CSSMediaQuery::Type::None
        || consumeIdentIncludingWhitespace(input, "and")) {
        if(!consumeMediaFeatures(input, features)) {
            return false;
        }
    }

    if(!input.empty())
        return false;
    queries.emplace_front(restrictor, type, std::move(features));
    return true;
}

void CSSParser::consumeMediaQueries(CSSTokenStream& input, CSSMediaQueryList& queries)
{
    input.consumeWhitespace();
    if(!input.empty()) {
        do {
            auto stream = input.consumeComponentsUntil<CSSToken::Type::Comma>();
            if(!consumeMediaQuery(stream, queries))
                queries.push_front(CSSMediaQuery::notAll());
        } while(input.consumeCommaIncludingWhitespace());
    }
}

RefPtr<CSSRule> CSSParser::consumeRule(CSSTokenStream& input)
{
    if(input->type() == CSSToken::Type::AtKeyword)
        return consumeAtRule(input);
    return consumeStyleRule(input);
}

RefPtr<CSSRule> CSSParser::consumeAtRule(CSSTokenStream& input)
{
    assert(input->type() == CSSToken::Type::AtKeyword);
    auto name = input->data();
    input.consumeIncludingWhitespace();
    auto prelude = input.consumeComponentsUntil<CSSToken::Type::LeftCurlyBracket, CSSToken::Type::Semicolon>();
    if(input->type() == CSSToken::Type::LeftCurlyBracket) {
        auto block = input.consumeBlock();
        if(identMatches("font-face", name))
            return consumeFontFaceRule(prelude, block);
        if(identMatches("media", name))
            return consumeMediaRule(prelude, block);
        if(identMatches("counter-style", name))
            return consumeCounterStyleRule(prelude, block);
        if(identMatches("page", name))
            return consumePageRule(prelude, block);
        return nullptr;
    }

    if(input->type() == CSSToken::Type::Semicolon)
        input.consume();
    if(identMatches("import", name))
        return consumeImportRule(prelude);
    if(identMatches("namespace", name))
        return consumeNamespaceRule(prelude);
    return nullptr;
}

RefPtr<CSSStyleRule> CSSParser::consumeStyleRule(CSSTokenStream& input)
{
    auto prelude = input.consumeComponentsUntil<CSSToken::Type::LeftCurlyBracket>();
    if(input.empty())
        return nullptr;
    CSSSelectorList selectors;
    auto block = input.consumeBlock();
    if(!consumeSelectorList(prelude, selectors, false))
        return nullptr;
    CSSPropertyList properties;
    consumeDeclarationList(block, properties, CSSRuleType::Style);
    return m_heap->createRef<CSSStyleRule>(std::move(selectors), std::move(properties));
}

static const CSSToken* consumeUrlToken(CSSTokenStream& input)
{
    if(input->type() == CSSToken::Type::Url) {
        auto token = input.begin();
        input.consumeIncludingWhitespace();
        return token;
    }

    if(input->type() == CSSToken::Type::Function && identMatches("url", input->data())) {
        CSSTokenStreamGuard guard(input);
        auto block = input.consumeBlock();
        block.consumeWhitespace();
        if(block->type() == CSSToken::Type::BadString)
            return nullptr;
        assert(block->type() == CSSToken::Type::String);
        auto token = block.begin();
        block.consumeIncludingWhitespace();
        if(block.empty()) {
            input.consumeWhitespace();
            guard.release();
            return token;
        }
    }

    return nullptr;
}

static const CSSToken* consumeStringOrUrlToken(CSSTokenStream& input)
{
    if(input->type() == CSSToken::Type::String) {
        auto token = input.begin();
        input.consumeIncludingWhitespace();
        return token;
    }

    return consumeUrlToken(input);
}

RefPtr<CSSImportRule> CSSParser::consumeImportRule(CSSTokenStream& input)
{
    auto token = consumeStringOrUrlToken(input);
    if(token == nullptr)
        return nullptr;
    CSSMediaQueryList queries;
    consumeMediaQueries(input, queries);
    return m_heap->createRef<CSSImportRule>(m_context.origin(), m_context.completeUrl(token->data()), std::move(queries));
}

RefPtr<CSSNamespaceRule> CSSParser::consumeNamespaceRule(CSSTokenStream& input)
{
    GlobalString prefix;
    if(input->type() == CSSToken::Type::Ident) {
        prefix = GlobalString(input->data());
        input.consumeIncludingWhitespace();
    }

    auto token = consumeStringOrUrlToken(input);
    if(token == nullptr || !input.empty())
        return nullptr;
    GlobalString uri(token->data());
    if(prefix.isEmpty()) {
        m_defaultNamespace = uri;
    } else {
        m_namespaces.insert_or_assign(prefix, uri);
    }

    return m_heap->createRef<CSSNamespaceRule>(prefix, uri);
}

RefPtr<CSSMediaRule> CSSParser::consumeMediaRule(CSSTokenStream& prelude, CSSTokenStream& block)
{
    CSSMediaQueryList queries;
    consumeMediaQueries(prelude, queries);

    CSSRuleList rules;
    consumeRuleList(block, rules);
    return m_heap->createRef<CSSMediaRule>(std::move(queries), std::move(rules));
}

RefPtr<CSSFontFaceRule> CSSParser::consumeFontFaceRule(CSSTokenStream& prelude, CSSTokenStream& block)
{
    if(!prelude.empty())
        return nullptr;
    CSSPropertyList properties;
    consumeDeclarationList(block, properties, CSSRuleType::FontFace);
    return m_heap->createRef<CSSFontFaceRule>(std::move(properties));
}

static bool isPredefinedSymbolMarkerName(const GlobalString& name)
{
    if(name == decimalGlo)
        return true;
    static const GlobalString table[] = {
        "disc"_glo, "square"_glo, "circle"_glo,
        "disclosure-open"_glo, "disclosure-closed"_glo
    };

    for(const auto& item : table) {
        if(item == name) {
            return true;
        }
    }

    return false;
}

static std::optional<GlobalString> consumeCounterStyleNameIdent(CSSTokenStream& input, const CSSParserContext& context)
{
    if(input->type() != CSSToken::Type::Ident || identMatches("none", input->data()))
        return std::nullopt;
    GlobalString name(input->data());
    input.consumeIncludingWhitespace();
    if(context.origin() == CSSStyleOrigin::UserAgent) {
        assert(name == name.foldCase());
        return name;
    }

    auto predefinedName = name.foldCase();
    if(isPredefinedSymbolMarkerName(predefinedName))
        return predefinedName;
    if(userAgentCounterStyles()->findStyle(predefinedName))
        return predefinedName;
    return name;
}

RefPtr<CSSCounterStyleRule> CSSParser::consumeCounterStyleRule(CSSTokenStream& prelude, CSSTokenStream& block)
{
    auto name = consumeCounterStyleNameIdent(prelude, m_context);
    if(name == std::nullopt)
        return nullptr;
    if(m_context.origin() != CSSStyleOrigin::UserAgent && isPredefinedSymbolMarkerName(name.value())) {
        return nullptr;
    }

    if(!prelude.empty())
        return nullptr;
    CSSPropertyList properties;
    consumeDeclarationList(block, properties, CSSRuleType::CounterStyle);
    return m_heap->createRef<CSSCounterStyleRule>(name.value(), std::move(properties));
}

RefPtr<CSSPageRule> CSSParser::consumePageRule(CSSTokenStream& prelude, CSSTokenStream& block)
{
    CSSPageSelectorList selectors;
    if(!consumePageSelectorList(prelude, selectors))
        return nullptr;
    CSSPageMarginRuleList margins;
    CSSPropertyList properties;
    while(!block.empty()) {
        switch(block->type()) {
        case CSSToken::Type::Whitespace:
        case CSSToken::Type::Semicolon:
            block.consume();
            break;
        case CSSToken::Type::AtKeyword:
            if(auto margin = consumePageMarginRule(block))
                margins.push_back(std::move(margin));
            break;
        default:
            consumeDeclaration(block, properties, CSSRuleType::Page);
            break;
        }
    }

    return m_heap->createRef<CSSPageRule>(std::move(selectors), std::move(margins), std::move(properties));
}

static void consumeErroneousAtRule(CSSTokenStream& input)
{
    input.consumeComponentsUntil<CSSToken::Type::LeftCurlyBracket, CSSToken::Type::Semicolon>();
    if(input->type() == CSSToken::Type::LeftCurlyBracket) {
        input.consumeBlock();
    } else if(input->type() == CSSToken::Type::Semicolon) {
        input.consume();
    }
}

RefPtr<CSSPageMarginRule> CSSParser::consumePageMarginRule(CSSTokenStream& input)
{
    assert(input->type() == CSSToken::Type::AtKeyword);
    static constexpr CSSIdentEntry<PageMarginType> table[] = {
        {"top-left-corner", PageMarginType::TopLeftCorner},
        {"top-left", PageMarginType::TopLeft},
        {"top-center", PageMarginType::TopCenter},
        {"top-right", PageMarginType::TopRight},
        {"top-right-corner", PageMarginType::TopRightCorner},
        {"bottom-left-corner", PageMarginType::BottomLeftCorner},
        {"bottom-left", PageMarginType::BottomLeft},
        {"bottom-center", PageMarginType::BottomCenter},
        {"bottom-right", PageMarginType::BottomRight},
        {"bottom-right-corner", PageMarginType::BottomRightCorner},
        {"left-top", PageMarginType::LeftTop},
        {"left-middle", PageMarginType::LeftMiddle},
        {"left-bottom", PageMarginType::LeftBottom},
        {"right-top", PageMarginType::RightTop},
        {"right-middle", PageMarginType::RightMiddle},
        {"right-bottom", PageMarginType::RightBottom}
    };

    auto marginType = matchIdent(table, input->data());
    if(marginType == std::nullopt) {
        consumeErroneousAtRule(input);
        return nullptr;
    }

    input.consumeIncludingWhitespace();
    if(input->type() != CSSToken::Type::LeftCurlyBracket) {
        consumeErroneousAtRule(input);
        return nullptr;
    }

    auto block = input.consumeBlock();
    CSSPropertyList properties;
    consumeDeclarationList(block, properties, CSSRuleType::PageMargin);
    return m_heap->createRef<CSSPageMarginRule>(marginType.value(), std::move(properties));
}

void CSSParser::consumeRuleList(CSSTokenStream& input, CSSRuleList& rules)
{
    while(!input.empty()) {
        input.consumeWhitespace();
        if(input->type() == CSSToken::Type::CDC
            || input->type() == CSSToken::Type::CDO) {
            input.consume();
            continue;
        }

        if(auto rule = consumeRule(input)) {
            rules.push_back(std::move(rule));
        }
    }
}

bool CSSParser::consumePageSelectorList(CSSTokenStream& input, CSSPageSelectorList& selectors)
{
    if(!input.empty()) {
        do {
            CSSPageSelector selector;
            if(!consumePageSelector(input, selector))
                return false;
            selectors.push_front(std::move(selector));
        } while(input.consumeCommaIncludingWhitespace());
    }

    return input.empty();
}

bool CSSParser::consumePageSelector(CSSTokenStream& input, CSSPageSelector& selector)
{
    if(input->type() != CSSToken::Type::Ident
        && input->type() != CSSToken::Type::Colon) {
        return false;
    }

    if(input->type() == CSSToken::Type::Ident) {
        selector.emplace_front(CSSSimpleSelector::MatchType::PseudoPageName, GlobalString(input->data()));
        input.consumeIncludingWhitespace();
    }

    while(input->type() == CSSToken::Type::Colon) {
        input.consumeIncludingWhitespace();
        if(input->type() == CSSToken::Type::Function) {
            if(!identMatches("nth", input->data()))
                return false;
            auto block = input.consumeBlock();
            block.consumeWhitespace();
            CSSSimpleSelector::MatchPattern pattern;
            if(!consumeMatchPattern(block, pattern))
                return false;
            block.consumeWhitespace();
            if(!block.empty())
                return false;
            selector.emplace_front(CSSSimpleSelector::MatchType::PseudoPageNth, pattern);
            input.consumeWhitespace();
            continue;
        }

        if(input->type() != CSSToken::Type::Ident)
            return false;
        static constexpr CSSIdentEntry<CSSSimpleSelector::MatchType> table[] = {
            {"first", CSSSimpleSelector::MatchType::PseudoPageFirst},
            {"left", CSSSimpleSelector::MatchType::PseudoPageLeft},
            {"right", CSSSimpleSelector::MatchType::PseudoPageRight},
            {"blank", CSSSimpleSelector::MatchType::PseudoPageBlank}
        };

        auto matchType = matchIdent(table, input->data());
        if(matchType == std::nullopt)
            return false;
        selector.emplace_front(matchType.value());
        input.consumeIncludingWhitespace();
    }

    return true;
}

bool CSSParser::consumeSelectorList(CSSTokenStream& input, CSSSelectorList& selectors, bool relative)
{
    do {
        CSSSelector selector;
        if(!consumeSelector(input, selector, relative))
            return false;
        selectors.push_front(std::move(selector));
    } while(input.consumeCommaIncludingWhitespace());
    return input.empty();
}

bool CSSParser::consumeSelector(CSSTokenStream& input, CSSSelector& selector, bool relative)
{
    auto combinator = CSSComplexSelector::Combinator::None;
    if(relative) {
        consumeCombinator(input, combinator);
    }

    do {
        bool failed = false;
        CSSCompoundSelector sel;
        if(!consumeCompoundSelector(input, sel, failed))
            return !failed ? combinator == CSSComplexSelector::Combinator::Descendant : false;
        selector.emplace_front(combinator, std::move(sel));
    } while(consumeCombinator(input, combinator));
    return true;
}

bool CSSParser::consumeCompoundSelector(CSSTokenStream& input, CSSCompoundSelector& selector, bool& failed)
{
    if(!consumeTagSelector(input, selector)) {
        if(m_defaultNamespace != starGlo)
            selector.emplace_front(CSSSimpleSelector::MatchType::Namespace, m_defaultNamespace);
        if(!consumeSimpleSelector(input, selector, failed)) {
            return false;
        }
    }

    while(consumeSimpleSelector(input, selector, failed));
    return !failed;
}

bool CSSParser::consumeSimpleSelector(CSSTokenStream& input, CSSCompoundSelector& selector, bool& failed)
{
    if(input->type() == CSSToken::Type::Hash)
        failed = !consumeIdSelector(input, selector);
    else if(input->type() == CSSToken::Type::Delim && input->delim() == '.')
        failed = !consumeClassSelector(input, selector);
    else if(input->type() == CSSToken::Type::LeftSquareBracket)
        failed = !consumeAttributeSelector(input, selector);
    else if(input->type() == CSSToken::Type::Colon)
        failed = !consumePseudoSelector(input, selector);
    else
        return false;
    return !failed;
}

bool CSSParser::consumeTagSelector(CSSTokenStream& input, CSSCompoundSelector& selector)
{
    GlobalString name;
    CSSTokenStreamGuard guard(input);
    if(input->type() == CSSToken::Type::Ident) {
        name = GlobalString(input->data());
        input.consume();
    } else if(input->type() == CSSToken::Type::Delim && input->delim() == '*') {
        name = starGlo;
        input.consume();
    } else {
        return false;
    }

    auto namespaceURI = m_defaultNamespace;
    if(input->type() == CSSToken::Type::Delim && input->delim() == '|') {
        input.consume();
        namespaceURI = determineNamespace(name);
        if(input->type() == CSSToken::Type::Ident) {
            name = GlobalString(input->data());
            input.consume();
        } else if(input->type() == CSSToken::Type::Delim && input->delim() == '*') {
            name = starGlo;
            input.consume();
        } else {
            return false;
        }
    }

    if(namespaceURI != starGlo)
        selector.emplace_front(CSSSimpleSelector::MatchType::Namespace, namespaceURI);
    if(name == starGlo) {
        selector.emplace_front(CSSSimpleSelector::MatchType::Universal);
    } else {
        if(m_context.caseInsensitiveNames())
            name = name.foldCase();
        selector.emplace_front(CSSSimpleSelector::MatchType::Tag, name);
    }

    guard.release();
    return true;
}

bool CSSParser::consumeIdSelector(CSSTokenStream& input, CSSCompoundSelector& selector)
{
    assert(input->type() == CSSToken::Type::Hash);
    if(input->hashType() == CSSToken::HashType::Identifier) {
        selector.emplace_front(CSSSimpleSelector::MatchType::Id, m_heap->createString(input->data()));
        input.consume();
        return true;
    }

    return false;
}

bool CSSParser::consumeClassSelector(CSSTokenStream& input, CSSCompoundSelector& selector)
{
    assert(input->type() == CSSToken::Type::Delim);
    input.consume();
    if(input->type() == CSSToken::Type::Ident) {
        selector.emplace_front(CSSSimpleSelector::MatchType::Class, m_heap->createString(input->data()));
        input.consume();
        return true;
    }

    return false;
}

bool CSSParser::consumeAttributeSelector(CSSTokenStream& input, CSSCompoundSelector& selector)
{
    assert(input->type() == CSSToken::Type::LeftSquareBracket);
    auto block = input.consumeBlock();
    block.consumeWhitespace();
    if(block->type() != CSSToken::Type::Ident)
        return false;
    GlobalString name(block->data());
    if(m_context.caseInsensitiveNames())
        name = name.foldCase();
    block.consumeIncludingWhitespace();
    if(block.empty()) {
        selector.emplace_front(CSSSimpleSelector::MatchType::AttributeHas, name);
        return true;
    }

    if(block->type() != CSSToken::Type::Delim)
        return false;
    CSSSimpleSelector::MatchType matchType;
    switch(block->delim()) {
    case '=':
        matchType = CSSSimpleSelector::MatchType::AttributeEquals;
        break;
    case '~':
        matchType = CSSSimpleSelector::MatchType::AttributeIncludes;
        break;
    case '*':
        matchType = CSSSimpleSelector::MatchType::AttributeContains;
        break;
    case '|':
        matchType = CSSSimpleSelector::MatchType::AttributeDashEquals;
        break;
    case '^':
        matchType = CSSSimpleSelector::MatchType::AttributeStartsWith;
        break;
    case '$':
        matchType = CSSSimpleSelector::MatchType::AttributeEndsWith;
        break;
    default:
        return false;
    }

    if(matchType != CSSSimpleSelector::MatchType::AttributeEquals) {
        block.consume();
        if(block->type() != CSSToken::Type::Delim || block->delim() != '=') {
            return false;
        }
    }

    block.consumeIncludingWhitespace();
    if(block->type() != CSSToken::Type::Ident && block->type() != CSSToken::Type::String)
        return false;
    auto value = m_heap->createString(block->data());
    block.consumeIncludingWhitespace();

    CaseMode caseMode = CaseMode::Exact;
    if(block->type() == CSSToken::Type::Ident) {
        if(identMatches("i", block->data())) {
            caseMode = CaseMode::Ignore;
        } else if(identMatches("s", block->data())) {
            caseMode = CaseMode::Exact;
        } else {
            return false;
        }

        block.consumeIncludingWhitespace();
    }

    if(!block.empty())
        return false;
    selector.emplace_front(matchType, caseMode, name, value);
    return true;
}

bool CSSParser::consumePseudoSelector(CSSTokenStream& input, CSSCompoundSelector& selector)
{
    assert(input->type() == CSSToken::Type::Colon);
    input.consume();
    if(input->type() == CSSToken::Type::Colon) {
        input.consume();
        if(input->type() != CSSToken::Type::Ident)
            return false;
        static constexpr CSSIdentEntry<CSSSimpleSelector::MatchType> table[] = {
            {"after", CSSSimpleSelector::MatchType::PseudoElementAfter},
            {"before", CSSSimpleSelector::MatchType::PseudoElementBefore},
            {"first-letter", CSSSimpleSelector::MatchType::PseudoElementFirstLetter},
            {"first-line", CSSSimpleSelector::MatchType::PseudoElementFirstLine},
            {"marker", CSSSimpleSelector::MatchType::PseudoElementMarker}
        };

        auto matchType = matchIdent(table, input->data());
        if(matchType == std::nullopt)
            return false;
        selector.emplace_front(matchType.value());
        input.consume();
        return true;
    }

    if(input->type() == CSSToken::Type::Ident) {
        static constexpr CSSIdentEntry<CSSSimpleSelector::MatchType> table[] = {
            {"active", CSSSimpleSelector::MatchType::PseudoClassActive},
            {"any-link", CSSSimpleSelector::MatchType::PseudoClassAnyLink},
            {"checked", CSSSimpleSelector::MatchType::PseudoClassChecked},
            {"disabled", CSSSimpleSelector::MatchType::PseudoClassDisabled},
            {"empty", CSSSimpleSelector::MatchType::PseudoClassEmpty},
            {"enabled", CSSSimpleSelector::MatchType::PseudoClassEnabled},
            {"first-child", CSSSimpleSelector::MatchType::PseudoClassFirstChild},
            {"first-of-type", CSSSimpleSelector::MatchType::PseudoClassFirstOfType},
            {"focus", CSSSimpleSelector::MatchType::PseudoClassFocus},
            {"focus-visible", CSSSimpleSelector::MatchType::PseudoClassFocusVisible},
            {"focus-within", CSSSimpleSelector::MatchType::PseudoClassFocusWithin},
            {"hover", CSSSimpleSelector::MatchType::PseudoClassHover},
            {"last-child", CSSSimpleSelector::MatchType::PseudoClassLastChild},
            {"last-of-type", CSSSimpleSelector::MatchType::PseudoClassLastOfType},
            {"link", CSSSimpleSelector::MatchType::PseudoClassLink},
            {"local-link", CSSSimpleSelector::MatchType::PseudoClassLocalLink},
            {"only-child", CSSSimpleSelector::MatchType::PseudoClassOnlyChild},
            {"only-of-type", CSSSimpleSelector::MatchType::PseudoClassOnlyOfType},
            {"root", CSSSimpleSelector::MatchType::PseudoClassRoot},
            {"scope", CSSSimpleSelector::MatchType::PseudoClassScope},
            {"target", CSSSimpleSelector::MatchType::PseudoClassTarget},
            {"target-within", CSSSimpleSelector::MatchType::PseudoClassTargetWithin},
            {"visited", CSSSimpleSelector::MatchType::PseudoClassVisited},
            {"after", CSSSimpleSelector::MatchType::PseudoElementAfter},
            {"before", CSSSimpleSelector::MatchType::PseudoElementBefore},
            {"first-letter", CSSSimpleSelector::MatchType::PseudoElementFirstLetter},
            {"first-line", CSSSimpleSelector::MatchType::PseudoElementFirstLine}
        };

        auto matchType = matchIdent(table, input->data());
        if(matchType == std::nullopt)
            return false;
        selector.emplace_front(matchType.value());
        input.consume();
        return true;
    }

    if(input->type() == CSSToken::Type::Function) {
        static constexpr CSSIdentEntry<CSSSimpleSelector::MatchType> table[] = {
            {"is", CSSSimpleSelector::MatchType::PseudoClassIs},
            {"not", CSSSimpleSelector::MatchType::PseudoClassNot},
            {"has", CSSSimpleSelector::MatchType::PseudoClassHas},
            {"where", CSSSimpleSelector::MatchType::PseudoClassWhere},
            {"lang", CSSSimpleSelector::MatchType::PseudoClassLang},
            {"nth-child", CSSSimpleSelector::MatchType::PseudoClassNthChild},
            {"nth-last-child", CSSSimpleSelector::MatchType::PseudoClassNthLastChild},
            {"nth-last-of-type", CSSSimpleSelector::MatchType::PseudoClassNthLastOfType},
            {"nth-of-type", CSSSimpleSelector::MatchType::PseudoClassNthOfType}
        };

        auto matchType = matchIdent(table, input->data());
        if(matchType == std::nullopt)
            return false;
        auto block = input.consumeBlock();
        block.consumeWhitespace();
        switch(matchType.value()) {
        case CSSSimpleSelector::MatchType::PseudoClassIs:
        case CSSSimpleSelector::MatchType::PseudoClassNot:
        case CSSSimpleSelector::MatchType::PseudoClassHas:
        case CSSSimpleSelector::MatchType::PseudoClassWhere: {
            CSSSelectorList subSelectors;
            if(!consumeSelectorList(block, subSelectors, matchType == CSSSimpleSelector::MatchType::PseudoClassHas))
                return false;
            selector.emplace_front(*matchType, std::move(subSelectors));
            break;
        }

        case CSSSimpleSelector::MatchType::PseudoClassLang: {
            if(block->type() != CSSToken::Type::Ident)
                return false;
            selector.emplace_front(*matchType, m_heap->createString(block->data()));
            block.consume();
            break;
        }

        case CSSSimpleSelector::MatchType::PseudoClassNthChild:
        case CSSSimpleSelector::MatchType::PseudoClassNthLastChild:
        case CSSSimpleSelector::MatchType::PseudoClassNthOfType:
        case CSSSimpleSelector::MatchType::PseudoClassNthLastOfType: {
            CSSSimpleSelector::MatchPattern pattern;
            if(!consumeMatchPattern(block, pattern))
                return false;
            selector.emplace_front(*matchType, pattern);
            break;
        }

        default:
            assert(false);
        }

        block.consumeWhitespace();
        return block.empty();
    }

    return false;
}

bool CSSParser::consumeCombinator(CSSTokenStream& input, CSSComplexSelector::Combinator& combinator)
{
    combinator = CSSComplexSelector::Combinator::None;
    while(input->type() == CSSToken::Type::Whitespace) {
        combinator = CSSComplexSelector::Combinator::Descendant;
        input.consume();
    }

    if(input->type() == CSSToken::Type::Delim) {
        if(input->delim() == '+') {
            combinator = CSSComplexSelector::Combinator::DirectAdjacent;
            input.consumeIncludingWhitespace();
            return true;
        }

        if(input->delim() == '~') {
            combinator = CSSComplexSelector::Combinator::InDirectAdjacent;
            input.consumeIncludingWhitespace();
            return true;
        }

        if(input->delim() == '>') {
            combinator = CSSComplexSelector::Combinator::Child;
            input.consumeIncludingWhitespace();
            return true;
        }
    }

    return combinator == CSSComplexSelector::Combinator::Descendant;
}

bool CSSParser::consumeMatchPattern(CSSTokenStream& input, CSSSimpleSelector::MatchPattern& pattern)
{
    if(input->type() == CSSToken::Type::Number) {
        if(input->numberType() != CSSToken::NumberType::Integer)
            return false;
        pattern = std::make_pair(0, input->integer());
        input.consume();
        return true;
    }

    if(input->type() == CSSToken::Type::Ident) {
        if(identMatches("odd", input->data())) {
            pattern = std::make_pair(2, 1);
            input.consume();
            return true;
        }

        if(identMatches("even", input->data())) {
            pattern = std::make_pair(2, 0);
            input.consume();
            return true;
        }
    }

    std::string_view data;
    if(input->type() == CSSToken::Type::Delim) {
        if(input->delim() != '+')
            return false;
        input.consume();
        if(input->type() != CSSToken::Type::Ident)
            return false;
        pattern.first = 1;
        data = input->data();
        input.consume();
    } else if(input->type() == CSSToken::Type::Ident) {
        data = input->data();
        if(data.front() == '-') {
            pattern.first = -1;
            data.remove_prefix(1);
        } else {
            pattern.first = 1;
        }

        input.consume();
    } else if(input->type() == CSSToken::Type::Dimension) {
        if(input->numberType() != CSSToken::NumberType::Integer)
            return false;
        pattern.first = input->integer();
        data = input->data();
        input.consume();
    }

    if(data.empty() || !equals(data.front(), 'n', CaseMode::Ignore))
        return false;
    data.remove_prefix(1);

    auto sign = CSSToken::NumberSign::None;
    if(!data.empty()) {
        if(data.front() != '-')
            return false;
        data.remove_prefix(1);

        sign = CSSToken::NumberSign::Minus;
        if(!data.empty()) {
            double value = 0;
            for(char cc : data) {
                if(!isDigit(cc))
                    return false;
                value = value * 10.0 + (cc - '0');
            }

            pattern.second = clampTo<int>(-value);
            return true;
        }
    }

    input.consumeWhitespace();
    if(sign == CSSToken::NumberSign::None && input->type() == CSSToken::Type::Delim) {
        auto delim = input->delim();
        if(delim == '+')
            sign = CSSToken::NumberSign::Plus;
        else if(delim == '-')
            sign = CSSToken::NumberSign::Minus;
        else
            return false;
        input.consumeIncludingWhitespace();
    }

    if(sign == CSSToken::NumberSign::None && input->type() != CSSToken::Type::Number) {
        pattern.second = 0;
        return true;
    }

    if(input->type() != CSSToken::Type::Number || input->numberType() != CSSToken::NumberType::Integer)
        return false;
    if((sign == CSSToken::NumberSign::None) == (input->numberSign() == CSSToken::NumberSign::None))
        return false;
    pattern.second = input->integer();
    if(sign == CSSToken::NumberSign::Minus)
        pattern.second = -pattern.second;
    input.consume();
    return true;
}

bool CSSParser::consumeFontFaceDescriptor(CSSTokenStream& input, CSSPropertyList& properties, CSSPropertyID id)
{
    RefPtr<CSSValue> value;
    switch(id) {
    case CSSPropertyID::Src:
        value = consumeFontFaceSrc(input);
        break;
    case CSSPropertyID::FontFamily:
        value = consumeFontFamilyName(input);
        break;
    case CSSPropertyID::FontWeight:
        value = consumeFontFaceWeight(input);
        break;
    case CSSPropertyID::FontStretch:
        value = consumeFontFaceStretch(input);
        break;
    case CSSPropertyID::FontStyle:
        value = consumeFontFaceStyle(input);
        break;
    case CSSPropertyID::UnicodeRange:
        value = consumeFontFaceUnicodeRange(input);
        break;
    case CSSPropertyID::FontFeatureSettings:
        value = consumeFontFeatureSettings(input);
        break;
    case CSSPropertyID::FontVariationSettings:
        value = consumeFontVariationSettings(input);
        break;
    default:
        return false;
    }

    input.consumeWhitespace();
    if(value && input.empty()) {
        addProperty(properties, id, false, std::move(value));
        return true;
    }

    return false;
}

bool CSSParser::consumeCounterStyleDescriptor(CSSTokenStream& input, CSSPropertyList& properties, CSSPropertyID id)
{
    RefPtr<CSSValue> value;
    switch(id) {
    case CSSPropertyID::System:
        value = consumeCounterStyleSystem(input);
        break;
    case CSSPropertyID::Negative:
        value = consumeCounterStyleNegative(input);
        break;
    case CSSPropertyID::Prefix:
    case CSSPropertyID::Suffix:
        value = consumeCounterStyleSymbol(input);
        break;
    case CSSPropertyID::Range:
        value = consumeCounterStyleRange(input);
        break;
    case CSSPropertyID::Pad:
        value = consumeCounterStylePad(input);
        break;
    case CSSPropertyID::Fallback:
        value = consumeCounterStyleName(input);
        break;
    case CSSPropertyID::Symbols:
        value = consumeCounterStyleSymbols(input);
        break;
    case CSSPropertyID::AdditiveSymbols:
        value = consumeCounterStyleAdditiveSymbols(input);
        break;
    default:
        return false;
    }

    input.consumeWhitespace();
    if(value && input.empty()) {
        addProperty(properties, id, false, std::move(value));
        return true;
    }

    return false;
}

static RefPtr<CSSValue> consumeWideKeyword(CSSTokenStream& input)
{
    if(input->type() != CSSToken::Type::Ident) {
        return nullptr;
    }

    if(identMatches("initial", input->data())) {
        input.consumeIncludingWhitespace();
        return CSSInitialValue::create();
    }

    if(identMatches("inherit", input->data())) {
        input.consumeIncludingWhitespace();
        return CSSInheritValue::create();
    }

    if(identMatches("unset", input->data())) {
        input.consumeIncludingWhitespace();
        return CSSUnsetValue::create();
    }

    return nullptr;
}

bool CSSParser::consumeDescriptor(CSSTokenStream& input, CSSPropertyList& properties, CSSPropertyID id, bool important)
{
    input.consumeWhitespace();
    if(input.empty()) {
        return false;
    }

    if(auto value = consumeWideKeyword(input)) {
        if(!input.empty())
            return false;
        addExpandedProperty(properties, id, important, std::move(value));
        return true;
    }

    switch(id) {
    case CSSPropertyID::BorderTop:
    case CSSPropertyID::BorderRight:
    case CSSPropertyID::BorderBottom:
    case CSSPropertyID::BorderLeft:
    case CSSPropertyID::BorderBlockStart:
    case CSSPropertyID::BorderInlineEnd:
    case CSSPropertyID::BorderBlockEnd:
    case CSSPropertyID::BorderInlineStart:
    case CSSPropertyID::FlexFlow:
    case CSSPropertyID::ColumnRule:
    case CSSPropertyID::Outline:
    case CSSPropertyID::TextDecoration:
        return consumeShorthand(input, properties, id, important);
    case CSSPropertyID::Inset:
    case CSSPropertyID::Margin:
    case CSSPropertyID::Padding:
    case CSSPropertyID::BorderColor:
    case CSSPropertyID::BorderStyle:
    case CSSPropertyID::BorderWidth:
        return consume4Shorthand(input, properties, id, important);
    case CSSPropertyID::Gap:
    case CSSPropertyID::BorderSpacing:
    case CSSPropertyID::InsetBlock:
    case CSSPropertyID::InsetInline:
    case CSSPropertyID::MarginBlock:
    case CSSPropertyID::MarginInline:
    case CSSPropertyID::PaddingBlock:
    case CSSPropertyID::PaddingInline:
    case CSSPropertyID::BorderBlockColor:
    case CSSPropertyID::BorderInlineColor:
    case CSSPropertyID::BorderBlockStyle:
    case CSSPropertyID::BorderInlineStyle:
    case CSSPropertyID::BorderBlockWidth:
    case CSSPropertyID::BorderInlineWidth:
        return consume2Shorthand(input, properties, id, important);
    case CSSPropertyID::Border:
    case CSSPropertyID::BorderBlock:
    case CSSPropertyID::BorderInline:
        return consumeBorder(input, properties, id, important);
    case CSSPropertyID::Background:
        return consumeBackground(input, properties, important);
    case CSSPropertyID::Font:
        return consumeFont(input, properties, important);
    case CSSPropertyID::FontVariant:
        return consumeFontVariant(input, properties, important);
    case CSSPropertyID::BorderRadius:
        return consumeBorderRadius(input, properties, important);
    case CSSPropertyID::Columns:
        return consumeColumns(input, properties, important);
    case CSSPropertyID::Flex:
        return consumeFlex(input, properties, important);
    case CSSPropertyID::ListStyle:
        return consumeListStyle(input, properties, important);
    case CSSPropertyID::Marker:
        return consumeMarker(input, properties, important);
    default:
        break;
    }

    if(auto value = consumeLonghand(input, id)) {
        input.consumeWhitespace();
        if(input.empty()) {
            addProperty(properties, id, important, std::move(value));
            return true;
        }
    }

    return false;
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

RefPtr<CSSVariableData> CSSParser::createVariableData(const CSSTokenStream& value, bool containsVariables)
{
    if(containsVariables && !hasValidVariables(value))
        return nullptr;
    CSSVariableTokenList tokens;
    tokens.assign(value.begin(), value.end());
    for(auto& token : tokens) {
        if(!token.m_data.empty()) {
            token.m_data = m_heap->createString(token.data());
        }
    }

    return m_heap->createRef<CSSVariableData>(containsVariables, std::move(tokens));
}

bool CSSParser::consumeDeclaration(CSSTokenStream& input, CSSPropertyList& properties, CSSRuleType ruleType)
{
    auto stream = input.consumeComponentsUntil<CSSToken::Type::Semicolon>();
    if(stream->type() != CSSToken::Type::Ident)
        return false;
    auto name = stream->data();
    auto id = CSSProperty::id(name);
    if(id == CSSPropertyID::Unknown)
        return false;
    stream.consumeIncludingWhitespace();
    if(stream->type() != CSSToken::Type::Colon)
        return false;
    stream.consumeIncludingWhitespace();

    auto valueBegin = stream.begin();
    auto valueEnd = stream.end();
    while(valueEnd > valueBegin && valueEnd[-1].type() == CSSToken::Type::Whitespace) {
        --valueEnd;
    }

    bool important = false;
    if(valueEnd > valueBegin && valueEnd[-1].type() == CSSToken::Type::Ident && identMatches("important", valueEnd[-1].data())) {
        auto it = valueEnd - 1;
        while(it > valueBegin && it[-1].type() == CSSToken::Type::Whitespace)
            --it;
        if(it > valueBegin && it[-1].type() == CSSToken::Type::Delim && it[-1].delim() == '!') {
            important = true;
            valueEnd = it - 1;
            while(valueEnd > valueBegin && valueEnd[-1].type() == CSSToken::Type::Whitespace) {
                --valueEnd;
            }
        }
    }

    bool containsVariables = false;
    for(auto it = valueBegin; it < valueEnd; ++it) {
        if(it->type() == CSSToken::Type::Function && identMatches("var", it->data())) {
            containsVariables = true;
            break;
        }
    }

    CSSTokenStream value(valueBegin, valueEnd);
    if(containsVariables || id == CSSPropertyID::Custom) {
        if(ruleType == CSSRuleType::FontFace || ruleType == CSSRuleType::CounterStyle)
            return false;
        auto data = createVariableData(value, containsVariables);
        if(data == nullptr)
            return false;
        if(id == CSSPropertyID::Custom) {
            auto custom = m_heap->createRef<CSSCustomPropertyValue>(m_heap->createString(name), std::move(data));
            addProperty(properties, id, important, std::move(custom));
        } else {
            auto variable = m_heap->createRef<CSSVariableReferenceValue>(m_context, id, important, std::move(data));
            addProperty(properties, id, important, std::move(variable));
        }

        return true;
    }

    if(value.empty() || (important && (ruleType == CSSRuleType::FontFace || ruleType == CSSRuleType::CounterStyle)))
        return false;
    switch(ruleType) {
    case CSSRuleType::FontFace:
        return consumeFontFaceDescriptor(value, properties, id);
    case CSSRuleType::CounterStyle:
        return consumeCounterStyleDescriptor(value, properties, id);
    default:
        return consumeDescriptor(value, properties, id, important);
    }
}

void CSSParser::consumeDeclarationList(CSSTokenStream& input, CSSPropertyList& properties, CSSRuleType ruleType)
{
    while(!input.empty()) {
        switch(input->type()) {
        case CSSToken::Type::Whitespace:
        case CSSToken::Type::Semicolon:
            input.consume();
            break;
        case CSSToken::Type::AtKeyword:
            consumeErroneousAtRule(input);
            break;
        default:
            consumeDeclaration(input, properties, ruleType);
            break;
        }
    }
}

void CSSParser::addProperty(CSSPropertyList& properties, CSSPropertyID id, bool important, RefPtr<CSSValue> value)
{
    if(value == nullptr) {
        value = CSSInitialValue::create();
    }

    properties.emplace_back(id, m_context.origin(), important, std::move(value));
}

void CSSParser::addExpandedProperty(CSSPropertyList& properties, CSSPropertyID id, bool important, RefPtr<CSSValue> value)
{
    auto longhand = CSSProperty::shorthand(id);
    if(longhand.empty()) {
        addProperty(properties, id, important, std::move(value));
        return;
    }

    size_t index = 0;
    do {
        addProperty(properties, longhand[index++], important, value);
    } while(index < longhand.size());
}

template<unsigned int N>
static CSSValueID matchIdent(const CSSTokenStream& input, const CSSIdentValueEntry(&table)[N])
{
    if(input->type() == CSSToken::Type::Ident) {
        if(auto id = matchIdent(table, input->data())) {
            return id.value();
        }
    }

    return CSSValueID::Unknown;
}

template<unsigned int N>
static RefPtr<CSSIdentValue> consumeIdent(CSSTokenStream& input, const CSSIdentValueEntry(&table)[N])
{
    auto id = matchIdent(input, table);
    if(id == CSSValueID::Unknown)
        return nullptr;
    input.consumeIncludingWhitespace();
    return CSSIdentValue::create(id);
}

RefPtr<CSSIdentValue> CSSParser::consumeFontStyleIdent(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"normal", CSSValueID::Normal},
        {"italic", CSSValueID::Italic},
        {"oblique", CSSValueID::Oblique}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSIdentValue> CSSParser::consumeFontStretchIdent(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"normal", CSSValueID::Normal},
        {"ultra-condensed", CSSValueID::UltraCondensed},
        {"extra-condensed", CSSValueID::ExtraCondensed},
        {"condensed", CSSValueID::Condensed},
        {"semi-condensed", CSSValueID::SemiCondensed},
        {"semi-expanded", CSSValueID::SemiExpanded},
        {"expanded", CSSValueID::Expanded},
        {"extra-expanded", CSSValueID::ExtraExpanded},
        {"ultra-expanded", CSSValueID::UltraExpanded}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSIdentValue> CSSParser::consumeFontVariantCapsIdent(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"small-caps", CSSValueID::SmallCaps},
        {"all-small-caps", CSSValueID::AllSmallCaps},
        {"petite-caps", CSSValueID::PetiteCaps},
        {"all-petite-caps", CSSValueID::AllPetiteCaps},
        {"unicase", CSSValueID::Unicase},
        {"titling-caps", CSSValueID::TitlingCaps}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSIdentValue> CSSParser::consumeFontVariantEmojiIdent(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"text", CSSValueID::Text},
        {"emoji", CSSValueID::Emoji},
        {"unicode", CSSValueID::Unicode}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSIdentValue> CSSParser::consumeFontVariantPositionIdent(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"sub", CSSValueID::Sub},
        {"super", CSSValueID::Super}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSIdentValue> CSSParser::consumeFontVariantEastAsianIdent(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"jis78", CSSValueID::Jis78},
        {"jis83", CSSValueID::Jis83},
        {"jis90", CSSValueID::Jis90},
        {"jis04", CSSValueID::Jis04},
        {"simplified", CSSValueID::Simplified},
        {"traditional", CSSValueID::Traditional},
        {"full-width", CSSValueID::FullWidth},
        {"proportional-width", CSSValueID::ProportionalWidth},
        {"ruby", CSSValueID::Ruby}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSIdentValue> CSSParser::consumeFontVariantLigaturesIdent(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"common-ligatures", CSSValueID::CommonLigatures},
        {"no-common-ligatures", CSSValueID::NoCommonLigatures},
        {"historical-ligatures", CSSValueID::HistoricalLigatures},
        {"no-historical-ligatures", CSSValueID::NoHistoricalLigatures},
        {"discretionary-ligatures", CSSValueID::DiscretionaryLigatures},
        {"no-discretionary-ligatures", CSSValueID::NoDiscretionaryLigatures},
        {"contextual", CSSValueID::Contextual},
        {"no-contextual", CSSValueID::NoContextual}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSIdentValue> CSSParser::consumeFontVariantNumericIdent(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"lining-nums", CSSValueID::LiningNums},
        {"oldstyle-nums", CSSValueID::OldstyleNums},
        {"proportional-nums", CSSValueID::ProportionalNums},
        {"tabular-nums", CSSValueID::TabularNums},
        {"diagonal-fractions", CSSValueID::DiagonalFractions},
        {"stacked-fractions", CSSValueID::StackedFractions},
        {"ordinal", CSSValueID::Ordinal},
        {"slashed-zero", CSSValueID::SlashedZero}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSValue> CSSParser::consumeNone(CSSTokenStream& input)
{
    if(consumeIdentIncludingWhitespace(input, "none"))
        return CSSIdentValue::create(CSSValueID::None);
    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeAuto(CSSTokenStream& input)
{
    if(consumeIdentIncludingWhitespace(input, "auto"))
        return CSSIdentValue::create(CSSValueID::Auto);
    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeNormal(CSSTokenStream& input)
{
    if(consumeIdentIncludingWhitespace(input, "normal"))
        return CSSIdentValue::create(CSSValueID::Normal);
    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeNoneOrAuto(CSSTokenStream& input)
{
    if(auto value = consumeNone(input))
        return value;
    return consumeAuto(input);
}

RefPtr<CSSValue> CSSParser::consumeNoneOrNormal(CSSTokenStream& input)
{
    if(auto value = consumeNone(input))
        return value;
    return consumeNormal(input);
}

static std::optional<float> consumeConstantCalc(CSSTokenStream& input, CSSCalcType expectedType, bool allowNegativeValues);

static int roundCalcToInteger(float value)
{
    return clampTo<int>(std::floor(value + 0.5));
}

static std::optional<int> consumeRawInteger(CSSTokenStream& input, bool allowNegativeValues)
{
    if(auto number = consumeConstantCalc(input, CSSCalcType::Number, allowNegativeValues))
        return roundCalcToInteger(number.value());
    if(input->type() != CSSToken::Type::Number || input->numberType() != CSSToken::NumberType::Integer || (input->integer() < 0 && !allowNegativeValues))
        return std::nullopt;
    auto value = input->integer();
    input.consumeIncludingWhitespace();
    return value;
}

RefPtr<CSSValue> CSSParser::consumeInteger(CSSTokenStream& input, bool allowNegativeValues)
{
    if(auto integer = consumeRawInteger(input, allowNegativeValues))
        return m_heap->createRef<CSSIntegerValue>(integer.value());
    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeIntegerOrAuto(CSSTokenStream& input, bool allowNegativeValues)
{
    if(auto value = consumeAuto(input))
        return value;
    return consumeInteger(input, allowNegativeValues);
}

RefPtr<CSSValue> CSSParser::consumePositiveInteger(CSSTokenStream& input)
{
    if(auto number = consumeConstantCalc(input, CSSCalcType::Number, false))
        return m_heap->createRef<CSSIntegerValue>(std::max(1, roundCalcToInteger(number.value())));
    if(input->type() != CSSToken::Type::Number || input->numberType() != CSSToken::NumberType::Integer || input->integer() < 1)
        return nullptr;
    auto value = input->integer();
    input.consumeIncludingWhitespace();
    return m_heap->createRef<CSSIntegerValue>(value);
}

RefPtr<CSSValue> CSSParser::consumePositiveIntegerOrAuto(CSSTokenStream& input)
{
    if(auto value = consumeAuto(input))
        return value;
    return consumePositiveInteger(input);
}

RefPtr<CSSValue> CSSParser::consumePositiveIntegerOrNone(CSSTokenStream& input)
{
    if(auto value = consumeNone(input))
        return value;
    return consumePositiveInteger(input);
}

static std::optional<float> consumeRawNumber(CSSTokenStream& input, bool allowNegativeValues)
{
    if(auto number = consumeConstantCalc(input, CSSCalcType::Number, allowNegativeValues))
        return number;
    if(input->type() != CSSToken::Type::Number || (input->number() < 0 && !allowNegativeValues))
        return std::nullopt;
    auto value = input->number();
    input.consumeIncludingWhitespace();
    return value;
}

RefPtr<CSSValue> CSSParser::consumeNumber(CSSTokenStream& input, bool allowNegativeValues)
{
    if(auto number = consumeRawNumber(input, allowNegativeValues))
        return m_heap->createRef<CSSNumberValue>(number.value());
    return nullptr;
}

static std::optional<float> consumeRawPercent(CSSTokenStream& input, bool allowNegativeValues)
{
    if(auto percent = consumeConstantCalc(input, CSSCalcType::Percent, allowNegativeValues))
        return percent;
    if(input->type() != CSSToken::Type::Percentage || (input->number() < 0 && !allowNegativeValues))
        return std::nullopt;
    auto value = input->number();
    input.consumeIncludingWhitespace();
    return value;
}

RefPtr<CSSValue> CSSParser::consumePercent(CSSTokenStream& input, bool allowNegativeValues)
{
    if(auto percent = consumeRawPercent(input, allowNegativeValues))
        return m_heap->createRef<CSSPercentValue>(percent.value());
    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeNumberOrPercent(CSSTokenStream& input, bool allowNegativeValues)
{
    if(auto value = consumeNumber(input, allowNegativeValues))
        return value;
    return consumePercent(input, allowNegativeValues);
}

static constexpr float degreesToRadians(float degrees)
{
    return degrees * std::numbers::pi_v<float> / 180.f;
}

static constexpr float radiansToDegrees(float radians)
{
    return radians * 180.f / std::numbers::pi_v<float>;
}

static std::optional<double> matchAngleFactor(std::string_view name)
{
    static constexpr CSSIdentEntry<double> table[] = {
        {"deg", 1.0},
        {"rad", 180.0 / std::numbers::pi},
        {"grad", 360.0 / 400.0},
        {"turn", 360.0}
    };

    return matchIdent(table, name);
}

static std::optional<float> consumeRawAngle(CSSTokenStream& input)
{
    if(auto angle = consumeConstantCalc(input, CSSCalcType::Angle, true))
        return radiansToDegrees(angle.value());
    if(input->type() != CSSToken::Type::Dimension)
        return std::nullopt;
    auto factor = matchAngleFactor(input->data());
    if(factor == std::nullopt)
        return std::nullopt;
    auto value = input->number() * factor.value();
    input.consumeIncludingWhitespace();
    return value;
}

RefPtr<CSSValue> CSSParser::consumeAngle(CSSTokenStream& input)
{
    if(input->type() == CSSToken::Type::Number && input->number() == 0) {
        input.consumeIncludingWhitespace();
        return m_heap->createRef<CSSAngleValue>(0.f);
    }

    if(auto angle = consumeRawAngle(input))
        return m_heap->createRef<CSSAngleValue>(angle.value());
    return nullptr;
}

struct LengthConversion {
    CSSLengthUnit unit;
    double factor = 1.0;
};

static std::optional<LengthConversion> matchLengthConversion(std::string_view name)
{
    constexpr auto pixelsPerInch = 96.0;
    static constexpr CSSIdentEntry<LengthConversion> table[] = {
        {"px", {CSSLengthUnit::Pixels}},
        {"pt", {CSSLengthUnit::Pixels, pixelsPerInch / 72.0}},
        {"pc", {CSSLengthUnit::Pixels, pixelsPerInch / 6.0}},
        {"in", {CSSLengthUnit::Pixels, pixelsPerInch}},
        {"cm", {CSSLengthUnit::Pixels, pixelsPerInch / 2.54}},
        {"mm", {CSSLengthUnit::Pixels, pixelsPerInch / 25.4}},
        {"q", {CSSLengthUnit::Pixels, pixelsPerInch / 101.6}},
        {"vw", {CSSLengthUnit::ViewportWidth}},
        {"vh", {CSSLengthUnit::ViewportHeight}},
        {"vmin", {CSSLengthUnit::ViewportMin}},
        {"vmax", {CSSLengthUnit::ViewportMax}},
        {"em", {CSSLengthUnit::Ems}},
        {"rem", {CSSLengthUnit::Rems}},
        {"ex", {CSSLengthUnit::Exs}},
        {"rex", {CSSLengthUnit::Rexs}},
        {"ch", {CSSLengthUnit::Chs}},
        {"rch", {CSSLengthUnit::Rchs}},
        {"ic", {CSSLengthUnit::Ics}},
        {"ric", {CSSLengthUnit::Rics}},
        {"cap", {CSSLengthUnit::Caps}},
        {"rcap", {CSSLengthUnit::Rcaps}},
        {"lh", {CSSLengthUnit::Lhs}},
        {"rlh", {CSSLengthUnit::Rlhs}}
    };

    return matchIdent(table, name);
}

static std::optional<CSSCalcOperator> matchCalcFunction(std::string_view name)
{
    static constexpr CSSIdentEntry<CSSCalcOperator> table[] = {
        {"calc", CSSCalcOperator::None},
        {"clamp", CSSCalcOperator::Clamp},
        {"min", CSSCalcOperator::Min},
        {"max", CSSCalcOperator::Max},
        {"mod", CSSCalcOperator::Mod},
        {"rem", CSSCalcOperator::Rem},
        {"pow", CSSCalcOperator::Pow},
        {"log", CSSCalcOperator::Log},
        {"hypot", CSSCalcOperator::Hypot},
        {"atan2", CSSCalcOperator::Atan2},
        {"abs", CSSCalcOperator::Abs},
        {"sign", CSSCalcOperator::Sign},
        {"sqrt", CSSCalcOperator::Sqrt},
        {"exp", CSSCalcOperator::Exp},
        {"sin", CSSCalcOperator::Sin},
        {"cos", CSSCalcOperator::Cos},
        {"tan", CSSCalcOperator::Tan},
        {"asin", CSSCalcOperator::Asin},
        {"acos", CSSCalcOperator::Acos},
        {"atan", CSSCalcOperator::Atan}
    };

    return matchIdent(table, name);
}

static std::optional<CSSCalcOperator> consumeRoundingStrategy(CSSTokenStream& input)
{
    if(input->type() != CSSToken::Type::Ident)
        return CSSCalcOperator::RoundNearest;
    static constexpr CSSIdentEntry<CSSCalcOperator> table[] = {
        {"nearest", CSSCalcOperator::RoundNearest},
        {"up", CSSCalcOperator::RoundUp},
        {"down", CSSCalcOperator::RoundDown},
        {"to-zero", CSSCalcOperator::RoundToZero}
    };

    auto op = matchIdent(table, input->data());
    input.consumeIncludingWhitespace();
    if(input.consumeCommaIncludingWhitespace())
        return op;
    return std::nullopt;
}

static std::optional<CSSCalcOperator> consumeCalcFunction(CSSTokenStream& input, std::string_view name)
{
    if(name.empty())
        return CSSCalcOperator::None;
    if(identMatches("round", name))
        return consumeRoundingStrategy(input);
    return matchCalcFunction(name);
}

static std::optional<float> matchCalcConstant(std::string_view name)
{
    static constexpr CSSIdentEntry<float> table[] = {
        {"pi", std::numbers::pi_v<float>},
        {"e", std::numbers::e_v<float>},
        {"infinity", kCalcInfinity},
        {"-infinity", -kCalcInfinity}
    };

    return matchIdent(table, name);
}

static CSSCalcOperator convertCalcDelim(const CSSToken& token)
{
    switch(token.delim()) {
    case '+':
        return CSSCalcOperator::Add;
    case '-':
        return CSSCalcOperator::Sub;
    case '*':
        return CSSCalcOperator::Mul;
    case '/':
        return CSSCalcOperator::Div;
    default:
        return CSSCalcOperator::None;
    }
}

static bool appendCalcFunction(CSSCalcOperator op, size_t argumentCount, CSSCalcList& values)
{
    switch(op) {
    case CSSCalcOperator::None:
        return argumentCount == 1;
    case CSSCalcOperator::Clamp:
        values.emplace_back(CSSCalcOperator::Min);
        values.emplace_back(CSSCalcOperator::Max);
        return argumentCount == 3;
    case CSSCalcOperator::Min:
    case CSSCalcOperator::Max:
        values.insert(values.end(), argumentCount - 1, CSSCalc(op));
        return true;
    case CSSCalcOperator::Hypot:
        values.insert(values.end(), argumentCount - 1, CSSCalc(op));
        values.emplace_back(CSSCalcOperator::Abs);
        return true;
    case CSSCalcOperator::RoundNearest:
    case CSSCalcOperator::RoundUp:
    case CSSCalcOperator::RoundDown:
    case CSSCalcOperator::RoundToZero:
        if(argumentCount == 1)
            values.emplace_back(CSSCalcType::Number, 1.f);
        values.emplace_back(op);
        return argumentCount <= 2;
    case CSSCalcOperator::Log:
        if(argumentCount == 1)
            values.emplace_back(CSSCalcType::Number, std::numbers::e_v<float>);
        values.emplace_back(op);
        return argumentCount <= 2;
    case CSSCalcOperator::Mod:
    case CSSCalcOperator::Rem:
    case CSSCalcOperator::Pow:
    case CSSCalcOperator::Atan2:
        values.emplace_back(op);
        return argumentCount == 2;
    default:
        values.emplace_back(op);
        return argumentCount == 1;
    }
}

static bool consumeCalcBlock(CSSTokenStream& input, CSSTokenList& stack, CSSCalcList& values)
{
    assert(input->type() == CSSToken::Type::Function || input->type() == CSSToken::Type::LeftParenthesis);
    stack.push_back(*input);
    auto name = input->data();
    auto block = input.consumeBlock();
    block.consumeWhitespace();
    auto op = consumeCalcFunction(block, name);
    if(op == std::nullopt || block.empty())
        return false;
    while(!block.empty()) {
        const auto& token = *block;
        if(token.type() == CSSToken::Type::Number) {
            values.emplace_back(CSSCalcType::Number, token.number());
            block.consumeIncludingWhitespace();
        } else if(token.type() == CSSToken::Type::Percentage) {
            values.emplace_back(CSSCalcType::Percent, token.number());
            block.consumeIncludingWhitespace();
        } else if(token.type() == CSSToken::Type::Dimension) {
            if(auto conversion = matchLengthConversion(token.data())) {
                values.emplace_back(CSSCalcType::Length, token.number() * conversion->factor, conversion->unit);
            } else if(auto factor = matchAngleFactor(token.data())) {
                values.emplace_back(CSSCalcType::Angle, degreesToRadians(token.number() * factor.value()));
            } else {
                return false;
            }

            block.consumeIncludingWhitespace();
        } else if(token.type() == CSSToken::Type::Ident) {
            auto constant = matchCalcConstant(token.data());
            if(constant == std::nullopt)
                return false;
            values.emplace_back(CSSCalcType::Number, constant.value());
            block.consumeIncludingWhitespace();
        } else if(token.type() == CSSToken::Type::Delim) {
            auto token_op = convertCalcDelim(token);
            if(token_op == CSSCalcOperator::None)
                return false;
            while(!stack.empty()) {
                if(stack.back().type() != CSSToken::Type::Delim)
                    break;
                auto stack_op = convertCalcDelim(stack.back());
                if((token_op == CSSCalcOperator::Mul || token_op == CSSCalcOperator::Div)
                    && (stack_op == CSSCalcOperator::Add || stack_op == CSSCalcOperator::Sub)) {
                    break;
                }

                values.emplace_back(stack_op);
                stack.pop_back();
            }

            stack.push_back(token);
            block.consumeIncludingWhitespace();
        } else if(token.type() == CSSToken::Type::Function || token.type() == CSSToken::Type::LeftParenthesis) {
            if(!consumeCalcBlock(block, stack, values))
                return false;
            block.consumeWhitespace();
        } else if(token.type() == CSSToken::Type::Comma) {
            while(!stack.empty()) {
                if(stack.back().type() != CSSToken::Type::Delim)
                    break;
                values.emplace_back(convertCalcDelim(stack.back()));
                stack.pop_back();
            }

            if(stack.empty() || stack.back().type() == CSSToken::Type::LeftParenthesis)
                return false;
            stack.push_back(token);
            block.consumeIncludingWhitespace();
        } else {
            return false;
        }
    }

    size_t commaCount = 0;
    while(!stack.empty()) {
        if(stack.back().type() == CSSToken::Type::Delim) {
            values.emplace_back(convertCalcDelim(stack.back()));
        } else if(stack.back().type() == CSSToken::Type::Comma) {
            ++commaCount;
        } else {
            break;
        }

        stack.pop_back();
    }

    if(stack.empty())
        return false;
    stack.pop_back();
    return appendCalcFunction(op.value(), commaCount + 1, values);
}

static std::optional<CSSCalcType> combineCalcTypes(CSSCalcType left, CSSCalcType right)
{
    if(left == right)
        return left;
    if(left <= CSSCalcType::Angle || right <= CSSCalcType::Angle)
        return std::nullopt;
    return CSSCalcType::LengthPercent;
}

static std::optional<CSSCalcType> computeCalcResultType(CSSCalcOperator op, std::vector<CSSCalcType>& stack)
{
    if(stack.empty())
        return std::nullopt;
    auto right = stack.back();
    stack.pop_back();
    switch(op) {
    case CSSCalcOperator::Abs:
        return right;
    case CSSCalcOperator::Sign:
        if(right == CSSCalcType::LengthPercent)
            return std::nullopt;
        return CSSCalcType::Number;
    case CSSCalcOperator::Sin:
    case CSSCalcOperator::Cos:
    case CSSCalcOperator::Tan:
        if(right == CSSCalcType::Number || right == CSSCalcType::Angle)
            return CSSCalcType::Number;
        return std::nullopt;
    case CSSCalcOperator::Asin:
    case CSSCalcOperator::Acos:
    case CSSCalcOperator::Atan:
        if(right == CSSCalcType::Number)
            return CSSCalcType::Angle;
        return std::nullopt;
    case CSSCalcOperator::Sqrt:
    case CSSCalcOperator::Exp:
        if(right == CSSCalcType::Number)
            return CSSCalcType::Number;
        return std::nullopt;
    default:
        break;
    }

    if(stack.empty())
        return std::nullopt;
    auto left = stack.back();
    stack.pop_back();
    switch(op) {
    case CSSCalcOperator::Mul:
        if(left == CSSCalcType::Number)
            return right;
        if(right == CSSCalcType::Number)
            return left;
        return std::nullopt;
    case CSSCalcOperator::Div:
        if(right == CSSCalcType::Number)
            return left;
        if(left == right && left != CSSCalcType::LengthPercent)
            return CSSCalcType::Number;
        return std::nullopt;
    case CSSCalcOperator::Pow:
    case CSSCalcOperator::Log:
        if(left == CSSCalcType::Number && right == CSSCalcType::Number)
            return CSSCalcType::Number;
        return std::nullopt;
    case CSSCalcOperator::Atan2:
        if(left == right && left != CSSCalcType::LengthPercent)
            return CSSCalcType::Angle;
        return std::nullopt;
    default:
        return combineCalcTypes(left, right);
    }
}

static std::optional<CSSCalcType> computeCalcResultType(const CSSCalcList& values)
{
    std::vector<CSSCalcType> stack;
    for(const auto& item : values) {
        if(item.op == CSSCalcOperator::None) {
            stack.push_back(item.type);
        } else if(auto type = computeCalcResultType(item.op, stack)) {
            stack.push_back(type.value());
        } else {
            return std::nullopt;
        }
    }

    if(stack.size() != 1)
        return std::nullopt;
    return stack.back();
}

static std::optional<CSSCalcType> consumeCalcValues(CSSTokenStream& input, CSSCalcList& values)
{
    if(input->type() != CSSToken::Type::Function)
        return std::nullopt;
    CSSTokenList stack;
    if(!consumeCalcBlock(input, stack, values)) {
        return std::nullopt;
    }

    while(!stack.empty()) {
        if(stack.back().type() == CSSToken::Type::Delim)
            values.emplace_back(convertCalcDelim(stack.back()));
        stack.pop_back();
    }

    input.consumeWhitespace();
    return computeCalcResultType(values);
}

static std::optional<float> consumeConstantCalc(CSSTokenStream& input, CSSCalcType expectedType, bool allowNegativeValues)
{
    CSSCalcList values;
    CSSTokenStreamGuard guard(input);
    auto resultType = consumeCalcValues(input, values);
    if(resultType != expectedType || containsRelativeCalcLength(values))
        return std::nullopt;
    auto result = evaluateCalcValues(values);
    guard.release();
    if(result < 0.f && !allowNegativeValues)
        return 0.f;
    return result;
}

RefPtr<CSSValue> CSSParser::consumeCalc(CSSTokenStream& input, bool allowNegativeValues, bool allowUnitlessLengths, bool allowPercentages)
{
    CSSCalcList values;
    CSSTokenStreamGuard guard(input);
    auto resultType = consumeCalcValues(input, values);
    if(resultType == std::nullopt || resultType == CSSCalcType::Angle)
        return nullptr;
    allowUnitlessLengths |= m_context.allowUnitlessLengths();
    if(resultType == CSSCalcType::Number && !allowUnitlessLengths)
        return nullptr;
    if(resultType >= CSSCalcType::Percent && !allowPercentages)
        return nullptr;
    guard.release();
    return m_heap->createRef<CSSCalcValue>(resultType.value(), allowNegativeValues, std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeLength(CSSTokenStream& input, bool allowNegativeValues, bool allowUnitlessLengths)
{
    if(auto value = consumeCalc(input, allowNegativeValues, allowUnitlessLengths, false))
        return value;
    if(input->type() != CSSToken::Type::Dimension && input->type() != CSSToken::Type::Number)
        return nullptr;
    auto value = input->number();
    if(value < 0.0 && !allowNegativeValues)
        return nullptr;
    if(input->type() == CSSToken::Type::Number) {
        if(value && !allowUnitlessLengths && !m_context.allowUnitlessLengths())
            return nullptr;
        input.consumeIncludingWhitespace();
        return m_heap->createRef<CSSLengthValue>(value, CSSLengthUnit::None);
    }

    auto conversion = matchLengthConversion(input->data());
    if(conversion == std::nullopt)
        return nullptr;
    input.consumeIncludingWhitespace();
    return m_heap->createRef<CSSLengthValue>(value * conversion->factor, conversion->unit);
}

RefPtr<CSSValue> CSSParser::consumeLengthOrPercent(CSSTokenStream& input, bool allowNegativeValues, bool allowUnitlessLengths)
{
    if(auto value = consumePercent(input, allowNegativeValues))
        return value;
    if(auto value = consumeCalc(input, allowNegativeValues, allowUnitlessLengths, true))
        return value;
    return consumeLength(input, allowNegativeValues, allowUnitlessLengths);
}

RefPtr<CSSValue> CSSParser::consumeLengthOrAuto(CSSTokenStream& input, bool allowNegativeValues, bool allowUnitlessLengths)
{
    if(auto value = consumeAuto(input))
        return value;
    return consumeLength(input, allowNegativeValues, allowUnitlessLengths);
}

RefPtr<CSSValue> CSSParser::consumeLengthOrNormal(CSSTokenStream& input, bool allowNegativeValues, bool allowUnitlessLengths)
{
    if(auto value = consumeNormal(input))
        return value;
    return consumeLength(input, allowNegativeValues, allowUnitlessLengths);
}

RefPtr<CSSValue> CSSParser::consumeLengthOrPercentOrAuto(CSSTokenStream& input, bool allowNegativeValues, bool allowUnitlessLengths)
{
    if(auto value = consumeAuto(input))
        return value;
    return consumeLengthOrPercent(input, allowNegativeValues, allowUnitlessLengths);
}

RefPtr<CSSValue> CSSParser::consumeLengthOrPercentOrNormal(CSSTokenStream& input, bool allowNegativeValues, bool allowUnitlessLengths)
{
    if(auto value = consumeNormal(input))
        return value;
    return consumeLengthOrPercent(input, allowNegativeValues, allowUnitlessLengths);
}

RefPtr<CSSValue> CSSParser::consumeWidthOrHeight(CSSTokenStream& input, bool allowUnitlessLengths)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"min-content", CSSValueID::MinContent},
        {"max-content", CSSValueID::MaxContent},
        {"fit-content", CSSValueID::FitContent}
    };

    if(auto value = consumeIdent(input, table))
        return value;
    return consumeLengthOrPercent(input, false, allowUnitlessLengths);
}

RefPtr<CSSValue> CSSParser::consumeWidthOrHeightOrAuto(CSSTokenStream& input, bool allowUnitlessLengths)
{
    if(auto value = consumeAuto(input))
        return value;
    return consumeWidthOrHeight(input, allowUnitlessLengths);
}

RefPtr<CSSValue> CSSParser::consumeWidthOrHeightOrNone(CSSTokenStream& input, bool allowUnitlessLengths)
{
    if(auto value = consumeNone(input))
        return value;
    return consumeWidthOrHeight(input, allowUnitlessLengths);
}

RefPtr<CSSValue> CSSParser::consumeString(CSSTokenStream& input)
{
    if(input->type() == CSSToken::Type::String) {
        auto value = m_heap->createString(input->data());
        input.consumeIncludingWhitespace();
        return m_heap->createRef<CSSStringValue>(value);
    }

    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeStringOrAuto(CSSTokenStream& input)
{
    if(auto value = consumeAuto(input))
        return value;
    return consumeString(input);
}

RefPtr<CSSValue> CSSParser::consumeCustomIdent(CSSTokenStream& input)
{
    if(input->type() == CSSToken::Type::Ident) {
        auto value = GlobalString(input->data());
        input.consumeIncludingWhitespace();
        return m_heap->createRef<CSSCustomIdentValue>(value);
    }

    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeStringOrCustomIdent(CSSTokenStream& input)
{
    if(auto value = consumeString(input))
        return value;
    return consumeCustomIdent(input);
}

RefPtr<CSSValue> CSSParser::consumeCustomIdentOrAuto(CSSTokenStream& input)
{
    if(auto value = consumeAuto(input))
        return value;
    return consumeCustomIdent(input);
}

RefPtr<CSSValue> CSSParser::consumeAttr(CSSTokenStream& input)
{
    if(input->type() != CSSToken::Type::Function || !identMatches("attr", input->data()))
        return nullptr;
    CSSTokenStreamGuard guard(input);
    auto block = input.consumeBlock();
    block.consumeWhitespace();
    if(block->type() != CSSToken::Type::Ident)
        return nullptr;
    GlobalString name(block->data());
    if(m_context.caseInsensitiveNames()) {
        name = name.foldCase();
    }

    block.consumeIncludingWhitespace();
    if(block->type() == CSSToken::Type::Ident) {
        if(!identMatches("url", block->data()) && !identMatches("string", block->data()))
            return nullptr;
        block.consumeIncludingWhitespace();
    }

    HeapString fallback;
    if(block.consumeCommaIncludingWhitespace()) {
        if(block->type() != CSSToken::Type::String)
            return nullptr;
        fallback = m_heap->createString(block->data());
        block.consumeIncludingWhitespace();
    }

    if(!block.empty())
        return nullptr;
    input.consumeWhitespace();
    guard.release();
    return m_heap->createRef<CSSAttrValue>(name, fallback);
}

RefPtr<CSSValue> CSSParser::consumeLocalUrl(CSSTokenStream& input)
{
    if(auto token = consumeUrlToken(input))
        return m_heap->createRef<CSSLocalUrlValue>(m_heap->createString(token->data()));
    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeLocalUrlOrAttr(CSSTokenStream &input)
{
    if(auto value = consumeAttr(input))
        return value;
    return consumeLocalUrl(input);
}

RefPtr<CSSValue> CSSParser::consumeLocalUrlOrNone(CSSTokenStream& input)
{
    if(auto value = consumeNone(input))
        return value;
    return consumeLocalUrl(input);
}

RefPtr<CSSValue> CSSParser::consumeUrl(CSSTokenStream& input)
{
    if(auto token = consumeUrlToken(input))
        return m_heap->createRef<CSSUrlValue>(m_context.completeUrl(token->data()));
    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeUrlOrNone(CSSTokenStream& input)
{
    if(auto value = consumeNone(input))
        return value;
    return consumeUrl(input);
}

RefPtr<CSSValue> CSSParser::consumeImage(CSSTokenStream& input)
{
    if(auto token = consumeUrlToken(input))
        return m_heap->createRef<CSSUrlImageValue>(m_context.completeUrl(token->data()));
    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeImageOrNone(CSSTokenStream& input)
{
    if(auto value = consumeNone(input))
        return value;
    return consumeImage(input);
}

RefPtr<CSSValue> CSSParser::consumeLinearGradientGeometry(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry horizontalTable[] = {
        {"left", CSSValueID::Left},
        {"right", CSSValueID::Right}
    };

    static constexpr CSSIdentValueEntry verticalTable[] = {
        {"top", CSSValueID::Top},
        {"bottom", CSSValueID::Bottom}
    };

    if(auto angle = consumeAngle(input)) {
        if(!input.consumeCommaIncludingWhitespace())
            return nullptr;
        return angle;
    }

    if(!consumeIdentIncludingWhitespace(input, "to"))
        return m_heap->createRef<CSSAngleValue>(180.f);
    RefPtr<CSSValue> horizontal;
    RefPtr<CSSValue> vertical;
    for(int index = 0; index < 2; ++index) {
        if(horizontal == nullptr && (horizontal = consumeIdent(input, horizontalTable)))
            continue;
        if(vertical == nullptr && (vertical = consumeIdent(input, verticalTable)))
            continue;
        break;
    }

    if(horizontal == nullptr && vertical == nullptr)
        return nullptr;
    if(!input.consumeCommaIncludingWhitespace())
        return nullptr;
    if(horizontal == nullptr)
        horizontal = CSSIdentValue::create(CSSValueID::Center);
    if(vertical == nullptr)
        vertical = CSSIdentValue::create(CSSValueID::Center);
    return m_heap->createRef<CSSPairValue>(std::move(horizontal), std::move(vertical));
}

RefPtr<CSSValue> CSSParser::consumeRadialGradientGeometry(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry shapeTable[] = {
        {"circle", CSSValueID::Circle},
        {"ellipse", CSSValueID::Ellipse}
    };

    static constexpr CSSIdentValueEntry extentTable[] = {
        {"closest-corner", CSSValueID::ClosestCorner},
        {"closest-side", CSSValueID::ClosestSide},
        {"farthest-corner", CSSValueID::FarthestCorner},
        {"farthest-side", CSSValueID::FarthestSide}
    };

    RefPtr<CSSValue> radius;
    RefPtr<CSSValue> size;

    auto shape = consumeIdent(input, shapeTable);
    auto extent = consumeIdent(input, extentTable);
    if(extent == nullptr) {
        if((radius = consumeLength(input, false, false))) {
            if(auto height = consumeLengthOrPercent(input, false, false))
                size = m_heap->createRef<CSSPairValue>(std::move(radius), std::move(height));
        } else if(auto width = consumeLengthOrPercent(input, false, false)) {
            auto height = consumeLengthOrPercent(input, false, false);
            if(height == nullptr)
                return nullptr;
            size = m_heap->createRef<CSSPairValue>(std::move(width), std::move(height));
        }
    }

    if(shape == nullptr)
        shape = consumeIdent(input, shapeTable);
    if(size && shape && shape->value() == CSSValueID::Circle)
        return nullptr;
    if(radius && shape && shape->value() == CSSValueID::Ellipse) {
        return nullptr;
    }

    RefPtr<CSSValue> position;
    if(consumeIdentIncludingWhitespace(input, "at")) {
        position = consumeObjectPosition(input);
        if(position == nullptr) {
            return nullptr;
        }
    }

    if((shape || extent || radius || size || position) && !input.consumeCommaIncludingWhitespace()) {
        return nullptr;
    }

    auto resolveShape = [&]() -> RefPtr<CSSValue> {
        if(shape)
            return shape;
        if(radius)
            return CSSIdentValue::create(CSSValueID::Circle);
        return CSSIdentValue::create(CSSValueID::Ellipse);
    };

    auto resolveSize = [&]() -> RefPtr<CSSValue> {
        if(radius)
            return radius;
        if(size)
            return size;
        if(extent)
            return extent;
        return CSSIdentValue::create(CSSValueID::FarthestCorner);
    };

    auto resolvePosition = [&]() -> RefPtr<CSSValue> {
        if(position)
            return position;
        auto center = CSSIdentValue::create(CSSValueID::Center);
        return m_heap->createRef<CSSPairValue>(center, center);
    };

    CSSValueList values;
    values.push_back(resolveShape());
    values.push_back(resolveSize());
    values.push_back(resolvePosition());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeGradientStops(CSSTokenStream& input)
{
    CSSValueList values;
    do {
        if(!values.empty()) {
            if(auto hint = consumeLengthOrPercent(input, true, false)) {
                values.push_back(std::move(hint));
                if(!input.consumeCommaIncludingWhitespace()) {
                    return nullptr;
                }
            }
        }

        auto color = consumeColor(input);
        if(color == nullptr)
            return nullptr;
        auto start = consumeLengthOrPercent(input, true, false);
        auto end = consumeLengthOrPercent(input, true, false);
        if(start == nullptr)
            start = CSSIdentValue::create(CSSValueID::Auto);
        values.push_back(m_heap->createRef<CSSPairValue>(color, std::move(start)));
        if(end) {
            values.push_back(m_heap->createRef<CSSPairValue>(color, std::move(end)));
        }
    } while(input.consumeCommaIncludingWhitespace());
    if(!input.empty())
        return nullptr;
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeGradient(CSSTokenStream& input)
{
    static constexpr CSSIdentEntry<CSSFunctionID> table[] = {
        {"linear-gradient", CSSFunctionID::LinearGradient},
        {"radial-gradient", CSSFunctionID::RadialGradient},
        {"repeating-linear-gradient", CSSFunctionID::RepeatingLinearGradient},
        {"repeating-radial-gradient", CSSFunctionID::RepeatingRadialGradient}
    };

    if(input->type() != CSSToken::Type::Function)
        return nullptr;
    auto id = matchIdent(table, input->data());
    if(id == std::nullopt)
        return nullptr;
    CSSTokenStreamGuard guard(input);
    auto block = input.consumeBlock();
    block.consumeWhitespace();

    RefPtr<CSSValue> geometry;
    switch(id.value()) {
    case CSSFunctionID::RadialGradient:
    case CSSFunctionID::RepeatingRadialGradient:
        geometry = consumeRadialGradientGeometry(block);
        break;
    default:
        geometry = consumeLinearGradientGeometry(block);
        break;
    }

    if(geometry == nullptr)
        return nullptr;
    auto stops = consumeGradientStops(block);
    if(stops == nullptr)
        return nullptr;
    input.consumeWhitespace();
    guard.release();
    return m_heap->createRef<CSSGradientValue>(id.value(), std::move(geometry), std::move(stops));
}

RefPtr<CSSValue> CSSParser::consumeBackgroundImage(CSSTokenStream& input)
{
    if(auto value = consumeGradient(input))
        return value;
    return consumeImageOrNone(input);
}

static std::optional<Color> parseHexColor(std::string_view data)
{
    for(auto cc : data) {
        if(!isHexDigit(cc)) {
            return std::nullopt;
        }
    }

    uint8_t r, g, b, a = 255;
    if(data.size() == 3 || data.size() == 4) {
        r = toHexByte(data[0], data[0]);
        g = toHexByte(data[1], data[1]);
        b = toHexByte(data[2], data[2]);
        if(data.size() == 4) {
            a = toHexByte(data[3], data[3]);
        }
    } else if(data.size() == 6 || data.size() == 8) {
        r = toHexByte(data[0], data[1]);
        g = toHexByte(data[2], data[3]);
        b = toHexByte(data[4], data[5]);
        if(data.size() == 8) {
            a = toHexByte(data[6], data[7]);
        }
    } else {
        return std::nullopt;
    }

    return Color(r, g, b, a);
}

static std::optional<float> consumeColorComponent(CSSTokenStream& input, float maximum)
{
    if(consumeIdentIncludingWhitespace(input, "none"))
        return 0.f;
    if(auto number = consumeRawNumber(input, true))
        return std::clamp(number.value() / maximum, 0.f, 1.f);
    if(auto percent = consumeRawPercent(input, true))
        return std::clamp(percent.value() / 100.f, 0.f, 1.f);
    return std::nullopt;
}

static bool consumeAlphaDelimiter(CSSTokenStream& input, bool isLegacySyntax)
{
    if(isLegacySyntax)
        return input.consumeCommaIncludingWhitespace();
    return input.consumeSlashIncludingWhitespace();
}

static std::optional<float> consumeAlpha(CSSTokenStream& input, bool isLegacySyntax)
{
    if(input.empty())
        return 1.f;
    if(!consumeAlphaDelimiter(input, isLegacySyntax))
        return std::nullopt;
    return consumeColorComponent(input, 1.f);
}

static std::optional<Color> consumeRgb(CSSTokenStream& input)
{
    auto red = consumeColorComponent(input, 255.f);
    auto isLegacySyntax = input.consumeCommaIncludingWhitespace();
    auto green = consumeColorComponent(input, 255.f);
    if(isLegacySyntax && !input.consumeCommaIncludingWhitespace())
        return std::nullopt;
    auto blue = consumeColorComponent(input, 255.f);
    auto alpha = consumeAlpha(input, isLegacySyntax);
    if(!red || !green || !blue || !alpha)
        return std::nullopt;
    return Color(*red, *green, *blue, *alpha);
}

static std::optional<float> consumeHue(CSSTokenStream& input)
{
    if(consumeIdentIncludingWhitespace(input, "none"))
        return 0.f;
    auto hue = consumeRawNumber(input, true);
    if(hue == std::nullopt)
        hue = consumeRawAngle(input);
    if(hue == std::nullopt)
        return std::nullopt;
    auto value = std::fmod(hue.value(), 360.f);
    if(value < 0.f)
        return value + 360.f;
    return value;
}

static float computeHslComponent(float h, float s, float l, float n)
{
    auto k = fmodf(n + h / 30.f, 12.f);
    auto a = s * std::min(l, 1.f - l);
    return l - a * std::max(-1.f, std::min(1.f, std::min(k - 3.f, 9.f - k)));
}

static std::optional<Color> consumeHsl(CSSTokenStream& input)
{
    auto h = consumeHue(input);
    auto isLegacySyntax = input.consumeCommaIncludingWhitespace();
    auto s = consumeColorComponent(input, 100.f);
    if(isLegacySyntax && !input.consumeCommaIncludingWhitespace())
        return std::nullopt;
    auto l = consumeColorComponent(input, 100.f);
    auto a = consumeAlpha(input, isLegacySyntax);
    if(!h || !s || !l || !a)
        return std::nullopt;
    auto r = computeHslComponent(*h, *s, *l, 0);
    auto g = computeHslComponent(*h, *s, *l, 8);
    auto b = computeHslComponent(*h, *s, *l, 4);
    return Color(r, g, b, *a);
}

static float computeHwbComponent(float hue, float white, float black, float n)
{
    auto component = computeHslComponent(hue, 1.0f, 0.5f, n);
    return component * (1.f - white - black) + white;
}

static std::optional<Color> consumeHwb(CSSTokenStream& input)
{
    auto hue = consumeHue(input);
    auto white = consumeColorComponent(input, 100.f);
    auto black = consumeColorComponent(input, 100.f);
    auto alpha = consumeAlpha(input, false);
    if(!hue || !white || !black || !alpha) {
        return std::nullopt;
    }

    auto sum = *white + *black;
    if(sum > 1.f) {
        *white /= sum;
        *black /= sum;
    }

    auto red = computeHwbComponent(*hue, *white, *black, 0);
    auto green = computeHwbComponent(*hue, *white, *black, 8);
    auto blue = computeHwbComponent(*hue, *white, *black, 4);
    return Color(red, green, blue, *alpha);
}

static float linearToSrgb(float value)
{
    if(value <= 0.0031308f)
        return value * 12.92f;
    return 1.055f * std::pow(value, 1.f / 2.4f) - 0.055f;
}

static Color oklabToColor(float lightness, float a, float b, float alpha)
{
    lightness = std::clamp(lightness, 0.f, 1.f);
    auto l = lightness + 0.3963377774f * a + 0.2158037573f * b;
    auto m = lightness - 0.1055613458f * a - 0.0638541728f * b;
    auto s = lightness - 0.0894841775f * a - 1.2914855480f * b;

    l = l * l * l;
    m = m * m * m;
    s = s * s * s;

    auto red = 4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s;
    auto green = -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s;
    auto blue = -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s;
    return Color(linearToSrgb(red), linearToSrgb(green), linearToSrgb(blue), alpha);
}

static std::optional<float> consumeOklabComponent(CSSTokenStream& input, float maximum)
{
    if(consumeIdentIncludingWhitespace(input, "none"))
        return 0.f;
    if(auto percent = consumeRawPercent(input, true))
        return percent.value() * maximum / 100.f;
    return consumeRawNumber(input, true);
}

static std::optional<Color> consumeOklab(CSSTokenStream& input)
{
    auto lightness = consumeOklabComponent(input, 1.f);
    auto a = consumeOklabComponent(input, 0.4f);
    auto b = consumeOklabComponent(input, 0.4f);
    auto alpha = consumeAlpha(input, false);
    if(!lightness || !a || !b || !alpha)
        return std::nullopt;
    return oklabToColor(*lightness, *a, *b, *alpha);
}

static std::optional<Color> consumeOklch(CSSTokenStream& input)
{
    auto lightness = consumeOklabComponent(input, 1.f);
    auto chroma = consumeOklabComponent(input, 0.4f);
    auto hue = consumeHue(input);
    auto alpha = consumeAlpha(input, false);
    if(!lightness || !chroma || !hue || !alpha)
        return std::nullopt;
    auto radians = degreesToRadians(*hue);
    auto a = std::max(0.f, *chroma) * std::cos(radians);
    auto b = std::max(0.f, *chroma) * std::sin(radians);
    return oklabToColor(*lightness, a, b, *alpha);
}

static std::optional<Color> consumeColorFunction(CSSTokenStream& input)
{
    auto name = input->data();
    auto block = input.consumeBlock();
    block.consumeWhitespace();

    const auto color = [&]() -> std::optional<Color> {
        if(identMatches("rgb", name) || identMatches("rgba", name))
            return consumeRgb(block);
        if(identMatches("hsl", name) || identMatches("hsla", name))
            return consumeHsl(block);
        if(identMatches("hwb", name))
            return consumeHwb(block);
        if(identMatches("oklab", name))
            return consumeOklab(block);
        if(identMatches("oklch", name))
            return consumeOklch(block);
        return std::nullopt;
    }();

    if(block.empty())
        return color;
    return std::nullopt;
}

RefPtr<CSSValue> CSSParser::consumeColor(CSSTokenStream& input)
{
    if(consumeIdentIncludingWhitespace(input, "currentcolor"))
        return CSSIdentValue::create(CSSValueID::CurrentColor);
    if(consumeIdentIncludingWhitespace(input, "transparent")) {
        return m_heap->createRef<CSSColorValue>(Color::Transparent);
    }

    CSSTokenStreamGuard guard(input);
    const auto color = [&]() -> std::optional<Color> {
        if(input->type() == CSSToken::Type::Function) {
            auto result = consumeColorFunction(input);
            input.consumeWhitespace();
            return result;
        }
        if(input->type() == CSSToken::Type::Hash) {
            auto result = parseHexColor(input->data());
            input.consumeIncludingWhitespace();
            return result;
        }
        if(input->type() == CSSToken::Type::Ident) {
            auto result = Color::fromName(input->data());
            input.consumeIncludingWhitespace();
            return result;
        }
        return std::nullopt;
    }();

    if(color == std::nullopt)
        return nullptr;
    guard.release();
    return m_heap->createRef<CSSColorValue>(color.value());
}

RefPtr<CSSValue> CSSParser::consumePaint(CSSTokenStream& input)
{
    if(auto value = consumeNone(input))
        return value;
    auto first = consumeLocalUrl(input);
    if(first == nullptr)
        return consumeColor(input);
    auto second = consumeNone(input);
    if(second == nullptr)
        second = consumeColor(input);
    if(second == nullptr)
        return first;
    return m_heap->createRef<CSSPairValue>(std::move(first), std::move(second));
}

RefPtr<CSSValue> CSSParser::consumeListStyleType(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"none", CSSValueID::None},
        {"disc", CSSValueID::Disc},
        {"circle", CSSValueID::Circle},
        {"square", CSSValueID::Square},
        {"disclosure-open", CSSValueID::DisclosureOpen},
        {"disclosure-closed", CSSValueID::DisclosureClosed}
    };

    if(auto value = consumeIdent(input, table))
        return value;
    if(auto name = consumeCounterStyleNameIdent(input, m_context))
        return m_heap->createRef<CSSCustomIdentValue>(name.value());
    return consumeString(input);
}

RefPtr<CSSValue> CSSParser::consumeQuotes(CSSTokenStream& input)
{
    if(auto value = consumeNoneOrAuto(input))
        return value;
    CSSValueList values;
    do {
        auto first = consumeString(input);
        if(first == nullptr)
            return nullptr;
        auto second = consumeString(input);
        if(second == nullptr)
            return nullptr;
        values.push_back(m_heap->createRef<CSSPairValue>(std::move(first), std::move(second)));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeContent(CSSTokenStream& input)
{
    if(auto value = consumeNoneOrNormal(input))
        return value;
    CSSValueList values;
    do {
        auto value = consumeString(input);
        if(value == nullptr)
            value = consumeImage(input);
        if(value == nullptr)
            value = consumeAttr(input);
        if(value == nullptr && input->type() == CSSToken::Type::Ident) {
            static constexpr CSSIdentValueEntry table[] = {
                {"open-quote", CSSValueID::OpenQuote},
                {"close-quote", CSSValueID::CloseQuote},
                {"no-open-quote", CSSValueID::NoOpenQuote},
                {"no-close-quote", CSSValueID::NoCloseQuote}
            };

            value = consumeIdent(input, table);
        }

        if(value == nullptr && input->type() == CSSToken::Type::Function) {
            auto name = input->data();
            auto block = input.consumeBlock();
            block.consumeWhitespace();
            if(identMatches("leader", name))
                value = consumeContentLeader(block);
            else if(identMatches("element", name))
                value = consumeContentElement(block);
            else if(identMatches("counter", name))
                value = consumeContentCounter(block, false);
            else if(identMatches("counters", name))
                value = consumeContentCounter(block, true);
            else if(identMatches("-pluto-qrcode", name))
                value = consumeContentQrCode(block);
            input.consumeWhitespace();
        }

        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeContentLeader(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"dotted", CSSValueID::Dotted},
        {"solid", CSSValueID::Solid},
        {"space", CSSValueID::Space}
    };

    auto value = consumeString(input);
    if(value == nullptr)
        value = consumeIdent(input, table);
    if(value == nullptr || !input.empty())
        return nullptr;
    return m_heap->createRef<CSSUnaryFunctionValue>(CSSFunctionID::Leader, std::move(value));
}

RefPtr<CSSValue> CSSParser::consumeContentElement(CSSTokenStream& input)
{
    auto value = consumeCustomIdent(input);
    if(value == nullptr || !input.empty())
        return nullptr;
    return m_heap->createRef<CSSUnaryFunctionValue>(CSSFunctionID::Element, std::move(value));
}

RefPtr<CSSValue> CSSParser::consumeContentCounter(CSSTokenStream& input, bool counters)
{
    if(input->type() != CSSToken::Type::Ident)
        return nullptr;
    auto identifier = GlobalString(input->data());
    input.consumeIncludingWhitespace();
    HeapString separator;
    if(counters) {
        if(!input.consumeCommaIncludingWhitespace())
            return nullptr;
        if(input->type() != CSSToken::Type::String)
            return nullptr;
        separator = m_heap->createString(input->data());
        input.consumeIncludingWhitespace();
    }

    auto listStyle = decimalGlo;
    if(input.consumeCommaIncludingWhitespace()) {
        auto name = consumeCounterStyleNameIdent(input, m_context);
        if(name == std::nullopt)
            return nullptr;
        listStyle = name.value();
    }

    if(!input.empty())
        return nullptr;
    return m_heap->createRef<CSSCounterValue>(identifier, listStyle, separator);
}

RefPtr<CSSValue> CSSParser::consumeContentQrCode(CSSTokenStream& input)
{
    auto text = consumeString(input);
    if(text == nullptr)
        return nullptr;
    CSSValueList values;
    values.push_back(std::move(text));
    if(input.consumeCommaIncludingWhitespace()) {
        auto fill = consumeColor(input);
        if(fill == nullptr)
            return nullptr;
        values.push_back(std::move(fill));
        input.consumeWhitespace();
    }

    if(!input.empty())
        return nullptr;
    return m_heap->createRef<CSSFunctionValue>(CSSFunctionID::Qrcode, std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeCounter(CSSTokenStream& input, bool increment)
{
    if(auto value = consumeNone(input))
        return value;
    CSSValueList values;
    do {
        auto name = consumeCustomIdent(input);
        if(name == nullptr)
            return nullptr;
        auto value = consumeInteger(input, true);
        if(value == nullptr)
            value = m_heap->createRef<CSSIntegerValue>(increment ? 1 : 0);
        values.push_back(m_heap->createRef<CSSPairValue>(std::move(name), std::move(value)));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeSize(CSSTokenStream& input)
{
    if(auto value = consumeAuto(input))
        return value;
    if(auto width = consumeLength(input, false, false)) {
        auto height = consumeLength(input, false, false);
        if(height == nullptr)
            height = width;
        return m_heap->createRef<CSSPairValue>(std::move(width), std::move(height));
    }

    RefPtr<CSSValue> size;
    RefPtr<CSSValue> orientation;
    for(int index = 0; index < 2; ++index) {
        static constexpr CSSIdentValueEntry table[] = {
            {"a3", CSSValueID::A3},
            {"a4", CSSValueID::A4},
            {"a5", CSSValueID::A5},
            {"b4", CSSValueID::B4},
            {"b5", CSSValueID::B5},
            {"ledger", CSSValueID::Ledger},
            {"legal", CSSValueID::Legal},
            {"letter", CSSValueID::Letter}
        };

        if(size == nullptr && (size = consumeIdent(input, table)))
            continue;
        if(orientation == nullptr && (orientation = consumeOrientation(input))) {
            continue;
        }

        break;
    }

    if(size == nullptr && orientation == nullptr)
        return nullptr;
    if(size == nullptr)
        return orientation;
    if(orientation == nullptr)
        return size;
    return m_heap->createRef<CSSPairValue>(std::move(size), std::move(orientation));
}

RefPtr<CSSValue> CSSParser::consumeContentText(CSSTokenStream& input)
{
    consumeIdentIncludingWhitespace(input, "text");
    if(!input.empty())
        return nullptr;
    return CSSIdentValue::create(CSSValueID::Text);
}

RefPtr<CSSValue> CSSParser::consumeBookmarkLabel(CSSTokenStream& input)
{
    CSSValueList values;
    do {
        auto value = consumeString(input);
        if(value == nullptr)
            value = consumeAttr(input);
        if(value == nullptr && input->type() == CSSToken::Type::Function) {
            auto name = input->data();
            auto block = input.consumeBlock();
            block.consumeWhitespace();
            if(identMatches("content", name))
                value = consumeContentText(block);
            else if(identMatches("counter", name))
                value = consumeContentCounter(block, false);
            else if(identMatches("counters", name))
                value = consumeContentCounter(block, true);
            input.consumeWhitespace();
        }

        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeBookmarkState(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"open", CSSValueID::Open},
        {"closed", CSSValueID::Closed}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSValue> CSSParser::consumeOrientation(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"portrait", CSSValueID::Portrait},
        {"landscape", CSSValueID::Landscape}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSValue> CSSParser::consumeFontSize(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"xx-small", CSSValueID::XxSmall},
        {"x-small", CSSValueID::XSmall},
        {"small", CSSValueID::Small},
        {"medium", CSSValueID::Medium},
        {"large", CSSValueID::Large},
        {"x-large", CSSValueID::XLarge},
        {"xx-large", CSSValueID::XxLarge},
        {"xxx-large", CSSValueID::XxxLarge},
        {"smaller", CSSValueID::Smaller},
        {"larger", CSSValueID::Larger}
    };

    if(auto value = consumeIdent(input, table))
        return value;
    return consumeLengthOrPercent(input, false, false);
}

RefPtr<CSSValue> CSSParser::consumeFontWeight(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"normal", CSSValueID::Normal},
        {"bold", CSSValueID::Bold},
        {"bolder", CSSValueID::Bolder},
        {"lighter", CSSValueID::Lighter}
    };

    if(auto value = consumeIdent(input, table))
        return value;
    if(input->type() == CSSToken::Type::Number && (input->number() < 1 || input->number() > 1000))
        return nullptr;
    return consumeNumber(input, false);
}

RefPtr<CSSValue> CSSParser::consumeFontStyle(CSSTokenStream& input)
{
    auto ident = consumeFontStyleIdent(input);
    if(ident == nullptr)
        return nullptr;
    if(ident->value() == CSSValueID::Oblique) {
        if(auto angle = consumeAngle(input)) {
            return m_heap->createRef<CSSPairValue>(std::move(ident), std::move(angle));
        }
    }

    return ident;
}

RefPtr<CSSValue> CSSParser::consumeFontStretch(CSSTokenStream& input)
{
    if(auto value = consumeFontStretchIdent(input))
        return value;
    return consumePercent(input, false);
}

RefPtr<CSSValue> CSSParser::consumeFontFamilyName(CSSTokenStream& input)
{
    if(input->type() == CSSToken::Type::String) {
        auto value = GlobalString(input->data());
        input.consumeIncludingWhitespace();
        return m_heap->createRef<CSSCustomIdentValue>(value);
    }

    std::string value;
    while(input->type() == CSSToken::Type::Ident) {
        if(!value.empty())
            value += ' ';
        value += input->data();
        input.consumeIncludingWhitespace();
    }

    if(value.empty())
        return nullptr;
    return m_heap->createRef<CSSCustomIdentValue>(GlobalString(value));
}

RefPtr<CSSValue> CSSParser::consumeFontFamily(CSSTokenStream& input)
{
    CSSValueList values;
    do {
        auto value = consumeFontFamilyName(input);
        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
    } while(input.consumeCommaIncludingWhitespace());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeFontFeature(CSSTokenStream& input)
{
    constexpr auto kTagLength = 4;
    if(input->type() != CSSToken::Type::String)
        return nullptr;
    if(input->data().length() != kTagLength)
        return nullptr;
    for(auto cc : input->data()) {
        if(cc < 0x20 || cc > 0x7E) {
            return nullptr;
        }
    }

    GlobalString tag(input->data());
    input.consumeIncludingWhitespace();

    int value = 1;
    if(auto integer = consumeRawInteger(input, true)) {
        value = integer.value();
    } else if(input->type() == CSSToken::Type::Ident) {
        static constexpr CSSIdentValueEntry table[] = {
            {"on", CSSValueID::On},
            {"off", CSSValueID::Off}
        };

        switch(matchIdent(input, table)) {
        case CSSValueID::On:
            value = 1;
            break;
        case CSSValueID::Off:
            value = 0;
            break;
        default:
            return nullptr;
        };

        input.consumeIncludingWhitespace();
    }

    return m_heap->createRef<CSSFontFeatureValue>(tag, value);
}

RefPtr<CSSValue> CSSParser::consumeFontFeatureSettings(CSSTokenStream& input)
{
    if(auto value = consumeNormal(input))
        return value;
    CSSValueList values;
    do {
        auto value = consumeFontFeature(input);
        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
    } while(input.consumeCommaIncludingWhitespace());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeFontVariation(CSSTokenStream& input)
{
    constexpr auto kTagLength = 4;
    if(input->type() != CSSToken::Type::String)
        return nullptr;
    if(input->data().length() != kTagLength)
        return nullptr;
    for(auto cc : input->data()) {
        if(cc < 0x20 || cc > 0x7E) {
            return nullptr;
        }
    }

    GlobalString tag(input->data());
    input.consumeIncludingWhitespace();
    if(auto number = consumeRawNumber(input, true))
        return m_heap->createRef<CSSFontVariationValue>(tag, number.value());
    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeFontVariationSettings(CSSTokenStream& input)
{
    if(auto value = consumeNormal(input))
        return value;
    CSSValueList values;
    do {
        auto value = consumeFontVariation(input);
        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
    } while(input.consumeCommaIncludingWhitespace());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeFontVariantCaps(CSSTokenStream& input)
{
    if(auto value = consumeNormal(input))
        return value;
    return consumeFontVariantCapsIdent(input);
}

RefPtr<CSSValue> CSSParser::consumeFontVariantEmoji(CSSTokenStream& input)
{
    if(auto value = consumeNormal(input))
        return value;
    return consumeFontVariantEmojiIdent(input);
}

RefPtr<CSSValue> CSSParser::consumeFontVariantPosition(CSSTokenStream& input)
{
    if(auto value = consumeNormal(input))
        return value;
    return consumeFontVariantPositionIdent(input);
}

RefPtr<CSSValue> CSSParser::consumeFontVariantEastAsian(CSSTokenStream& input)
{
    if(auto value = consumeNormal(input)) {
        return value;
    }

    bool consumedEastAsianVariant = false;
    bool consumedEastAsianWidth = false;
    bool consumedEastAsianRuby = false;

    CSSValueList values;
    do {
        auto ident = consumeFontVariantEastAsianIdent(input);
        if(ident == nullptr)
            return nullptr;
        switch(ident->value()) {
        case CSSValueID::Jis78:
        case CSSValueID::Jis83:
        case CSSValueID::Jis90:
        case CSSValueID::Jis04:
        case CSSValueID::Simplified:
        case CSSValueID::Traditional:
            if(consumedEastAsianVariant)
                return nullptr;
            consumedEastAsianVariant = true;
            break;
        case CSSValueID::FullWidth:
        case CSSValueID::ProportionalWidth:
            if(consumedEastAsianWidth)
                return nullptr;
            consumedEastAsianWidth = true;
            break;
        case CSSValueID::Ruby:
            if(consumedEastAsianRuby)
                return nullptr;
            consumedEastAsianRuby = true;
            break;
        default:
            assert(false);
        }

        values.push_back(std::move(ident));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeFontVariantLigatures(CSSTokenStream& input)
{
    if(auto value = consumeNoneOrNormal(input)) {
        return value;
    }

    bool consumedCommonLigatures = false;
    bool consumedHistoricalLigatures = false;
    bool consumedDiscretionaryLigatures = false;
    bool consumedContextualLigatures = false;

    CSSValueList values;
    do {
        auto ident = consumeFontVariantLigaturesIdent(input);
        if(ident == nullptr)
            return nullptr;
        switch(ident->value()) {
        case CSSValueID::CommonLigatures:
        case CSSValueID::NoCommonLigatures:
            if(consumedCommonLigatures)
                return nullptr;
            consumedCommonLigatures = true;
            break;
        case CSSValueID::HistoricalLigatures:
        case CSSValueID::NoHistoricalLigatures:
            if(consumedHistoricalLigatures)
                return nullptr;
            consumedHistoricalLigatures = true;
            break;
        case CSSValueID::DiscretionaryLigatures:
        case CSSValueID::NoDiscretionaryLigatures:
            if(consumedDiscretionaryLigatures)
                return nullptr;
            consumedDiscretionaryLigatures = true;
            break;
        case CSSValueID::Contextual:
        case CSSValueID::NoContextual:
            if(consumedContextualLigatures)
                return nullptr;
            consumedContextualLigatures = true;
            break;
        default:
            assert(false);
        }

        values.push_back(std::move(ident));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeFontVariantNumeric(CSSTokenStream& input)
{
    if(auto value = consumeNormal(input)) {
        return value;
    }

    bool consumedNumericFigure = false;
    bool consumedNumericSpacing = false;
    bool consumedNumericFraction = false;
    bool consumedOrdinal = false;
    bool consumedSlashedZero = false;

    CSSValueList values;
    do {
        auto ident = consumeFontVariantNumericIdent(input);
        if(ident == nullptr)
            return nullptr;
        switch(ident->value()) {
        case CSSValueID::LiningNums:
        case CSSValueID::OldstyleNums:
            if(consumedNumericFigure)
                return nullptr;
            consumedNumericFigure = true;
            break;
        case CSSValueID::ProportionalNums:
        case CSSValueID::TabularNums:
            if(consumedNumericSpacing)
                return nullptr;
            consumedNumericSpacing = true;
            break;
        case CSSValueID::DiagonalFractions:
        case CSSValueID::StackedFractions:
            if(consumedNumericFraction)
                return nullptr;
            consumedNumericFraction = true;
            break;
        case CSSValueID::Ordinal:
            if(consumedOrdinal)
                return nullptr;
            consumedOrdinal = true;
            break;
        case CSSValueID::SlashedZero:
            if(consumedSlashedZero)
                return nullptr;
            consumedSlashedZero = true;
            break;
        default:
            assert(false);
        }

        values.push_back(std::move(ident));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeLineWidth(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"thin", CSSValueID::Thin},
        {"medium", CSSValueID::Medium},
        {"thick", CSSValueID::Thick}
    };

    if(auto value = consumeIdent(input, table))
        return value;
    return consumeLength(input, false, false);
}

RefPtr<CSSValue> CSSParser::consumeBorderRadiusValue(CSSTokenStream& input)
{
    auto first = consumeLengthOrPercent(input, false, false);
    if(first == nullptr)
        return nullptr;
    auto second = consumeLengthOrPercent(input, false, false);
    if(second == nullptr)
        second = first;
    return m_heap->createRef<CSSPairValue>(std::move(first), std::move(second));
}

RefPtr<CSSValue> CSSParser::consumeClip(CSSTokenStream& input)
{
    if(auto value = consumeAuto(input))
        return value;
    if(input->type() != CSSToken::Type::Function || !identMatches("rect", input->data())) {
        return nullptr;
    }

    auto block = input.consumeBlock();
    block.consumeWhitespace();
    auto top = consumeLengthOrPercentOrAuto(block, true, false);
    if(top == nullptr) {
        return nullptr;
    }

    auto requiresComma = block.consumeCommaIncludingWhitespace();

    auto right = consumeLengthOrPercentOrAuto(block, true, false);
    if(right == nullptr)
        return nullptr;
    if(requiresComma && !block.consumeCommaIncludingWhitespace())
        return nullptr;
    auto bottom = consumeLengthOrPercentOrAuto(block, true, false);
    if(bottom == nullptr)
        return nullptr;
    if(requiresComma && !block.consumeCommaIncludingWhitespace())
        return nullptr;
    auto left = consumeLengthOrPercentOrAuto(block, true, false);
    if(left == nullptr || !block.empty())
        return nullptr;
    return m_heap->createRef<CSSRectValue>(std::move(top), std::move(right), std::move(bottom), std::move(left));
}

RefPtr<CSSValue> CSSParser::consumeDashList(CSSTokenStream& input)
{
    if(auto value = consumeNone(input))
        return value;
    CSSValueList values;
    do {
        auto value = consumeLengthOrPercent(input, false, true);
        if(value == nullptr || (input.consumeCommaIncludingWhitespace() && input.empty()))
            return nullptr;
        values.push_back(std::move(value));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumePosition(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"static", CSSValueID::Static},
        {"relative", CSSValueID::Relative},
        {"absolute", CSSValueID::Absolute},
        {"fixed", CSSValueID::Fixed}
    };

    if(auto value = consumeIdent(input, table))
        return value;
    if(input->type() != CSSToken::Type::Function || !identMatches("running", input->data()))
        return nullptr;
    CSSTokenStreamGuard guard(input);
    auto block = input.consumeBlock();
    block.consumeWhitespace();
    auto value = consumeCustomIdent(block);
    if(value == nullptr || !block.empty())
        return nullptr;
    input.consumeWhitespace();
    guard.release();
    return m_heap->createRef<CSSUnaryFunctionValue>(CSSFunctionID::Running, std::move(value));
}

RefPtr<CSSValue> CSSParser::consumeVerticalAlign(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"baseline", CSSValueID::Baseline},
        {"sub", CSSValueID::Sub},
        {"super", CSSValueID::Super},
        {"text-top", CSSValueID::TextTop},
        {"text-bottom", CSSValueID::TextBottom},
        {"middle", CSSValueID::Middle},
        {"top", CSSValueID::Top},
        {"bottom", CSSValueID::Bottom}
    };

    if(auto value = consumeIdent(input, table))
        return value;
    return consumeLengthOrPercent(input, true, false);
}

RefPtr<CSSValue> CSSParser::consumeBaselineShift(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"baseline", CSSValueID::Baseline},
        {"sub", CSSValueID::Sub},
        {"super", CSSValueID::Super}
    };

    if(auto value = consumeIdent(input, table))
        return value;
    return consumeLengthOrPercent(input, true, false);
}

RefPtr<CSSValue> CSSParser::consumeTextDecorationLine(CSSTokenStream& input)
{
    if(auto value = consumeNone(input))
        return value;
    static constexpr CSSIdentValueEntry table[] = {
        {"underline", CSSValueID::Underline},
        {"overline", CSSValueID::Overline},
        {"line-through", CSSValueID::LineThrough}
    };

    bool consumedUnderline = false;
    bool consumedOverline = false;
    bool consumedLineThrough = false;

    CSSValueList values;
    do {
        auto ident = consumeIdent(input, table);
        if(ident == nullptr)
            break;
        switch(ident->value()) {
        case CSSValueID::Underline:
            if(consumedUnderline)
                return nullptr;
            consumedUnderline = true;
            break;
        case CSSValueID::Overline:
            if(consumedOverline)
                return nullptr;
            consumedOverline = true;
            break;
        case CSSValueID::LineThrough:
            if(consumedLineThrough)
                return nullptr;
            consumedLineThrough = true;
            break;
        default:
            assert(false);
        }

        values.push_back(std::move(ident));
    } while(!input.empty());
    if(values.empty())
        return nullptr;
    return m_heap->createRef<CSSListValue>(std::move(values));
}

static RefPtr<CSSIdentValue> consumePositionKeyword(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"left", CSSValueID::Left},
        {"right", CSSValueID::Right},
        {"top", CSSValueID::Top},
        {"bottom", CSSValueID::Bottom},
        {"center", CSSValueID::Center}
    };

    return consumeIdent(input, table);
}

RefPtr<CSSValue> CSSParser::consumePositionComponent(CSSTokenStream& input)
{
    if(auto value = consumePositionKeyword(input))
        return value;
    return consumeLengthOrPercent(input, true, false);
}

RefPtr<CSSValue> CSSParser::consumePositionCoordinate(CSSTokenStream& input)
{
    CSSTokenStreamGuard guard(input);
    auto first = consumePositionComponent(input);
    if(first == nullptr)
        return nullptr;
    auto second = consumePositionComponent(input);
    if(second == nullptr) {
        second = CSSIdentValue::create(CSSValueID::Center);
    }

    if(first->id() == CSSValueID::Top || first->id() == CSSValueID::Bottom) {
        switch(second->id()) {
        case CSSValueID::Left:
        case CSSValueID::Right:
        case CSSValueID::Center:
            std::swap(first, second);
            break;
        default:
            return nullptr;
        }
    } else if(second->id() == CSSValueID::Left || second->id() == CSSValueID::Right) {
        switch(first->id()) {
        case CSSValueID::Top:
        case CSSValueID::Bottom:
        case CSSValueID::Center:
            std::swap(first, second);
            break;
        default:
            return nullptr;
        }
    }

    guard.release();
    return m_heap->createRef<CSSPairValue>(std::move(first), std::move(second));
}

RefPtr<CSSValue> CSSParser::consumeBackgroundSize(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"contain", CSSValueID::Contain},
        {"cover", CSSValueID::Cover}
    };

    if(auto value = consumeIdent(input, table))
        return value;
    auto first = consumeLengthOrPercentOrAuto(input, false, false);
    if(first == nullptr)
        return nullptr;
    auto second = consumeLengthOrPercentOrAuto(input, false, false);
    if(second == nullptr)
        second = CSSIdentValue::create(CSSValueID::Auto);
    return m_heap->createRef<CSSPairValue>(std::move(first), std::move(second));
}

static bool isHorizontalEdge(const CSSValue& value)
{
    return value.id() == CSSValueID::Left || value.id() == CSSValueID::Right;
}

static bool isVerticalEdge(const CSSValue& value)
{
    return value.id() == CSSValueID::Top || value.id() == CSSValueID::Bottom;
}

RefPtr<CSSValue> CSSParser::consumePositionWithOffsets(CSSTokenStream& input, bool allowThreeValues)
{
    CSSTokenStreamGuard guard(input);
    RefPtr<CSSValue> first = consumePositionKeyword(input);
    if(first == nullptr)
        return nullptr;
    auto firstOffset = consumeLengthOrPercent(input, true, false);
    RefPtr<CSSValue> second = consumePositionKeyword(input);
    if(second == nullptr)
        return nullptr;
    auto secondOffset = consumeLengthOrPercent(input, true, false);
    if(firstOffset == nullptr && secondOffset == nullptr)
        return nullptr;
    if(!allowThreeValues && (firstOffset == nullptr || secondOffset == nullptr))
        return nullptr;
    if(isVerticalEdge(*first) || isHorizontalEdge(*second)) {
        std::swap(first, second);
        std::swap(firstOffset, secondOffset);
    }

    if(isVerticalEdge(*first) || isHorizontalEdge(*second))
        return nullptr;
    if(firstOffset) {
        if(first->id() == CSSValueID::Center)
            return nullptr;
        first = m_heap->createRef<CSSPairValue>(std::move(first), std::move(firstOffset));
    }

    if(secondOffset) {
        if(second->id() == CSSValueID::Center)
            return nullptr;
        second = m_heap->createRef<CSSPairValue>(std::move(second), std::move(secondOffset));
    }

    guard.release();
    return m_heap->createRef<CSSPairValue>(std::move(first), std::move(second));
}

RefPtr<CSSValue> CSSParser::consumeBackgroundPosition(CSSTokenStream& input)
{
    if(auto value = consumePositionWithOffsets(input, true))
        return value;
    return consumePositionCoordinate(input);
}

RefPtr<CSSValue> CSSParser::consumeObjectPosition(CSSTokenStream& input)
{
    if(auto value = consumePositionWithOffsets(input, false))
        return value;
    return consumePositionCoordinate(input);
}

RefPtr<CSSValue> CSSParser::consumeBackgroundRepeat(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry axisTable[] = {
        {"repeat-x", CSSValueID::RepeatX},
        {"repeat-y", CSSValueID::RepeatY}
    };

    if(auto axis = consumeIdent(input, axisTable)) {
        auto repeat = CSSIdentValue::create(CSSValueID::Repeat);
        auto noRepeat = CSSIdentValue::create(CSSValueID::NoRepeat);
        if(axis->value() == CSSValueID::RepeatX)
            return m_heap->createRef<CSSPairValue>(std::move(repeat), std::move(noRepeat));
        return m_heap->createRef<CSSPairValue>(std::move(noRepeat), std::move(repeat));
    }

    static constexpr CSSIdentValueEntry table[] = {
        {"repeat", CSSValueID::Repeat},
        {"round", CSSValueID::Round},
        {"no-repeat", CSSValueID::NoRepeat}
    };

    auto first = consumeIdent(input, table);
    if(first == nullptr)
        return nullptr;
    auto second = consumeIdent(input, table);
    if(second == nullptr)
        second = first;
    return m_heap->createRef<CSSPairValue>(std::move(first), std::move(second));
}

RefPtr<CSSValue> CSSParser::consumeBackgroundLayer(CSSTokenStream& input, CSSPropertyID id)
{
    switch(id) {
    case CSSPropertyID::BackgroundImage:
        return consumeBackgroundImage(input);
    case CSSPropertyID::BackgroundPosition:
        return consumeBackgroundPosition(input);
    case CSSPropertyID::BackgroundSize:
        return consumeBackgroundSize(input);
    case CSSPropertyID::BackgroundRepeat:
        return consumeBackgroundRepeat(input);
    case CSSPropertyID::BackgroundAttachment: {
        static constexpr CSSIdentValueEntry table[] = {
            {"scroll", CSSValueID::Scroll},
            {"fixed", CSSValueID::Fixed},
            {"local", CSSValueID::Local}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::BackgroundClip:
    case CSSPropertyID::BackgroundOrigin: {
        static constexpr CSSIdentValueEntry table[] = {
            {"border-box", CSSValueID::BorderBox},
            {"padding-box", CSSValueID::PaddingBox},
            {"content-box", CSSValueID::ContentBox}
        };

        return consumeIdent(input, table);
    }

    default:
        assert(false);
    }

    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeBackgroundLayers(CSSTokenStream& input, CSSPropertyID id)
{
    CSSValueList values;
    do {
        auto value = consumeBackgroundLayer(input, id);
        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
    } while(input.consumeCommaIncludingWhitespace());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeTransformValue(CSSTokenStream& input)
{
    if(input->type() != CSSToken::Type::Function)
        return nullptr;
    static constexpr CSSIdentEntry<CSSFunctionID> table[] = {
        {"skew", CSSFunctionID::Skew},
        {"skewx", CSSFunctionID::SkewX},
        {"skewy", CSSFunctionID::SkewY},
        {"scale", CSSFunctionID::Scale},
        {"scalex", CSSFunctionID::ScaleX},
        {"scaley", CSSFunctionID::ScaleY},
        {"translate", CSSFunctionID::Translate},
        {"translatex", CSSFunctionID::TranslateX},
        {"translatey", CSSFunctionID::TranslateY},
        {"rotate", CSSFunctionID::Rotate},
        {"matrix", CSSFunctionID::Matrix}
    };

    auto id = matchIdent(table, input->data());
    if(id == std::nullopt)
        return nullptr;
    CSSValueList values;
    auto block = input.consumeBlock();
    block.consumeWhitespace();
    switch(id.value()) {
    case CSSFunctionID::Skew:
    case CSSFunctionID::SkewX:
    case CSSFunctionID::SkewY:
    case CSSFunctionID::Rotate: {
        auto value = consumeAngle(block);
        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
        if(id.value() == CSSFunctionID::Skew && block.consumeCommaIncludingWhitespace()) {
            auto value = consumeAngle(block);
            if(value == nullptr)
                return nullptr;
            values.push_back(std::move(value));
        }

        break;
    }

    case CSSFunctionID::Scale:
    case CSSFunctionID::ScaleX:
    case CSSFunctionID::ScaleY: {
        auto value = consumeNumberOrPercent(block, true);
        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
        if(id.value() == CSSFunctionID::Scale && block.consumeCommaIncludingWhitespace()) {
            auto value = consumeNumberOrPercent(block, true);
            if(value == nullptr)
                return nullptr;
            values.push_back(std::move(value));
        }

        break;
    }

    case CSSFunctionID::Translate:
    case CSSFunctionID::TranslateX:
    case CSSFunctionID::TranslateY: {
        auto value = consumeLengthOrPercent(block, true, false);
        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
        if(id.value() == CSSFunctionID::Translate && block.consumeCommaIncludingWhitespace()) {
            auto value = consumeLengthOrPercent(block, true, false);
            if(value == nullptr)
                return nullptr;
            values.push_back(std::move(value));
        }

        break;
    }

    case CSSFunctionID::Matrix: {
        for(int i = 0; i < 6; ++i) {
            auto value = consumeNumber(block, true);
            if(value == nullptr)
                return nullptr;
            if(i < 5 && !block.consumeCommaIncludingWhitespace())
                return nullptr;
            values.push_back(std::move(value));
        }

        break;
    }

    default:
        return nullptr;
    }

    if(!block.empty())
        return nullptr;
    input.consumeWhitespace();
    return m_heap->createRef<CSSFunctionValue>(*id, std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeTransform(CSSTokenStream& input)
{
    if(auto value = consumeNone(input))
        return value;
    CSSValueList values;
    do {
        auto value = consumeTransformValue(input);
        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumePaintOrder(CSSTokenStream& input)
{
    if(auto value = consumeNormal(input))
        return value;
    static constexpr CSSIdentValueEntry table[] = {
        {"fill", CSSValueID::Fill},
        {"stroke", CSSValueID::Stroke},
        {"markers", CSSValueID::Markers}
    };

    CSSValueList values;
    do {
        auto value = consumeIdent(input, table);
        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeLonghand(CSSTokenStream& input, CSSPropertyID id)
{
    switch(id) {
    case CSSPropertyID::FlexGrow:
    case CSSPropertyID::FlexShrink:
    case CSSPropertyID::StrokeMiterlimit:
        return consumeNumber(input, false);
    case CSSPropertyID::TabSize:
        return consumeLength(input, false, true);
    case CSSPropertyID::OutlineOffset:
        return consumeLength(input, true, false);
    case CSSPropertyID::BorderHorizontalSpacing:
    case CSSPropertyID::BorderVerticalSpacing:
        return consumeLength(input, false, false);
    case CSSPropertyID::Order:
        return consumeInteger(input, true);
    case CSSPropertyID::Widows:
    case CSSPropertyID::Orphans:
        return consumePositiveInteger(input);
    case CSSPropertyID::ColumnCount:
        return consumePositiveIntegerOrAuto(input);
    case CSSPropertyID::BookmarkLevel:
        return consumePositiveIntegerOrNone(input);
    case CSSPropertyID::BookmarkLabel:
        return consumeBookmarkLabel(input);
    case CSSPropertyID::BookmarkState:
        return consumeBookmarkState(input);
    case CSSPropertyID::ZIndex:
        return consumeIntegerOrAuto(input, true);
    case CSSPropertyID::X:
    case CSSPropertyID::Y:
    case CSSPropertyID::Cx:
    case CSSPropertyID::Cy:
    case CSSPropertyID::TextIndent:
        return consumeLengthOrPercent(input, true, false);
    case CSSPropertyID::R:
    case CSSPropertyID::Rx:
    case CSSPropertyID::Ry:
    case CSSPropertyID::PaddingTop:
    case CSSPropertyID::PaddingRight:
    case CSSPropertyID::PaddingBottom:
    case CSSPropertyID::PaddingLeft:
    case CSSPropertyID::PaddingInlineEnd:
    case CSSPropertyID::PaddingInlineStart:
    case CSSPropertyID::PaddingBlockEnd:
    case CSSPropertyID::PaddingBlockStart:
        return consumeLengthOrPercent(input, false, false);
    case CSSPropertyID::StrokeWidth:
        return consumeLengthOrPercent(input, false, true);
    case CSSPropertyID::StrokeDashoffset:
        return consumeLengthOrPercent(input, true, true);
    case CSSPropertyID::Opacity:
    case CSSPropertyID::FillOpacity:
    case CSSPropertyID::StrokeOpacity:
    case CSSPropertyID::StopOpacity:
        return consumeNumberOrPercent(input, false);
    case CSSPropertyID::PageScale:
        return consumeNumberOrPercent(input, false);
    case CSSPropertyID::Bottom:
    case CSSPropertyID::Left:
    case CSSPropertyID::Right:
    case CSSPropertyID::Top:
    case CSSPropertyID::InsetBlockStart:
    case CSSPropertyID::InsetBlockEnd:
    case CSSPropertyID::InsetInlineStart:
    case CSSPropertyID::InsetInlineEnd:
    case CSSPropertyID::MarginTop:
    case CSSPropertyID::MarginRight:
    case CSSPropertyID::MarginBottom:
    case CSSPropertyID::MarginLeft:
    case CSSPropertyID::MarginInlineEnd:
    case CSSPropertyID::MarginInlineStart:
    case CSSPropertyID::MarginBlockEnd:
    case CSSPropertyID::MarginBlockStart:
    case CSSPropertyID::TextUnderlineOffset:
        return consumeLengthOrPercentOrAuto(input, true, false);
    case CSSPropertyID::Width:
    case CSSPropertyID::Height:
    case CSSPropertyID::MinWidth:
    case CSSPropertyID::MinHeight:
    case CSSPropertyID::InlineSize:
    case CSSPropertyID::BlockSize:
    case CSSPropertyID::MinInlineSize:
    case CSSPropertyID::MinBlockSize:
    case CSSPropertyID::FlexBasis:
        return consumeWidthOrHeightOrAuto(input, false);
    case CSSPropertyID::MaxWidth:
    case CSSPropertyID::MaxHeight:
    case CSSPropertyID::MaxInlineSize:
    case CSSPropertyID::MaxBlockSize:
        return consumeWidthOrHeightOrNone(input, false);
    case CSSPropertyID::Fill:
    case CSSPropertyID::Stroke:
        return consumePaint(input);
    case CSSPropertyID::BorderBottomWidth:
    case CSSPropertyID::BorderLeftWidth:
    case CSSPropertyID::BorderRightWidth:
    case CSSPropertyID::BorderTopWidth:
    case CSSPropertyID::BorderBlockStartWidth:
    case CSSPropertyID::BorderBlockEndWidth:
    case CSSPropertyID::BorderInlineStartWidth:
    case CSSPropertyID::BorderInlineEndWidth:
        return consumeLineWidth(input);
    case CSSPropertyID::LineHeight:
        return consumeLengthOrPercentOrNormal(input, false, true);
    case CSSPropertyID::LetterSpacing:
    case CSSPropertyID::WordSpacing:
        return consumeLengthOrNormal(input, true, false);
    case CSSPropertyID::OutlineWidth:
    case CSSPropertyID::ColumnRuleWidth:
        return consumeLineWidth(input);
    case CSSPropertyID::RowGap:
    case CSSPropertyID::ColumnGap:
        return consumeLengthOrNormal(input, false, false);
    case CSSPropertyID::ColumnWidth:
        return consumeLengthOrAuto(input, false, false);
    case CSSPropertyID::Quotes:
        return consumeQuotes(input);
    case CSSPropertyID::HyphenateCharacter:
        return consumeStringOrAuto(input);
    case CSSPropertyID::Clip:
        return consumeClip(input);
    case CSSPropertyID::Size:
        return consumeSize(input);
    case CSSPropertyID::Page:
    case CSSPropertyID::Lang:
        return consumeCustomIdentOrAuto(input);
    case CSSPropertyID::FontWeight:
        return consumeFontWeight(input);
    case CSSPropertyID::FontStretch:
        return consumeFontStretch(input);
    case CSSPropertyID::FontStyle:
        return consumeFontStyle(input);
    case CSSPropertyID::FontSize:
        return consumeFontSize(input);
    case CSSPropertyID::FontFamily:
        return consumeFontFamily(input);
    case CSSPropertyID::FontFeatureSettings:
        return consumeFontFeatureSettings(input);
    case CSSPropertyID::FontVariationSettings:
        return consumeFontVariationSettings(input);
    case CSSPropertyID::FontVariantCaps:
        return consumeFontVariantCaps(input);
    case CSSPropertyID::FontVariantEmoji:
        return consumeFontVariantEmoji(input);
    case CSSPropertyID::FontVariantPosition:
        return consumeFontVariantPosition(input);
    case CSSPropertyID::FontVariantEastAsian:
        return consumeFontVariantEastAsian(input);
    case CSSPropertyID::FontVariantLigatures:
        return consumeFontVariantLigatures(input);
    case CSSPropertyID::FontVariantNumeric:
        return consumeFontVariantNumeric(input);
    case CSSPropertyID::BorderBottomLeftRadius:
    case CSSPropertyID::BorderBottomRightRadius:
    case CSSPropertyID::BorderTopLeftRadius:
    case CSSPropertyID::BorderTopRightRadius:
    case CSSPropertyID::BorderEndStartRadius:
    case CSSPropertyID::BorderEndEndRadius:
    case CSSPropertyID::BorderStartStartRadius:
    case CSSPropertyID::BorderStartEndRadius:
        return consumeBorderRadiusValue(input);
    case CSSPropertyID::Color:
    case CSSPropertyID::BackgroundColor:
    case CSSPropertyID::TextDecorationColor:
    case CSSPropertyID::StopColor:
    case CSSPropertyID::OutlineColor:
    case CSSPropertyID::ColumnRuleColor:
    case CSSPropertyID::BorderBottomColor:
    case CSSPropertyID::BorderLeftColor:
    case CSSPropertyID::BorderRightColor:
    case CSSPropertyID::BorderTopColor:
    case CSSPropertyID::BorderBlockEndColor:
    case CSSPropertyID::BorderInlineStartColor:
    case CSSPropertyID::BorderInlineEndColor:
    case CSSPropertyID::BorderBlockStartColor:
        return consumeColor(input);
    case CSSPropertyID::ClipPath:
    case CSSPropertyID::MarkerEnd:
    case CSSPropertyID::MarkerMid:
    case CSSPropertyID::MarkerStart:
    case CSSPropertyID::Mask:
        return consumeLocalUrlOrNone(input);
    case CSSPropertyID::ListStyleImage:
        return consumeImageOrNone(input);
    case CSSPropertyID::Content:
        return consumeContent(input);
    case CSSPropertyID::CounterReset:
    case CSSPropertyID::CounterSet:
        return consumeCounter(input, false);
    case CSSPropertyID::CounterIncrement:
        return consumeCounter(input, true);
    case CSSPropertyID::ListStyleType:
        return consumeListStyleType(input);
    case CSSPropertyID::StrokeDasharray:
        return consumeDashList(input);
    case CSSPropertyID::BaselineShift:
        return consumeBaselineShift(input);
    case CSSPropertyID::Position:
        return consumePosition(input);
    case CSSPropertyID::VerticalAlign:
        return consumeVerticalAlign(input);
    case CSSPropertyID::TextDecorationLine:
        return consumeTextDecorationLine(input);
    case CSSPropertyID::BackgroundAttachment:
    case CSSPropertyID::BackgroundClip:
    case CSSPropertyID::BackgroundImage:
    case CSSPropertyID::BackgroundOrigin:
    case CSSPropertyID::BackgroundPosition:
    case CSSPropertyID::BackgroundRepeat:
    case CSSPropertyID::BackgroundSize:
        return consumeBackgroundLayers(input, id);
    case CSSPropertyID::ObjectPosition:
        return consumeObjectPosition(input);
    case CSSPropertyID::TransformOrigin:
        return consumePositionCoordinate(input);
    case CSSPropertyID::Transform:
        return consumeTransform(input);
    case CSSPropertyID::PaintOrder:
        return consumePaintOrder(input);
    case CSSPropertyID::FontKerning: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"normal", CSSValueID::Normal},
            {"none", CSSValueID::None}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::BorderCollapse: {
        static constexpr CSSIdentValueEntry table[] = {
            {"collapse", CSSValueID::Collapse},
            {"separate", CSSValueID::Separate}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::BorderTopStyle:
    case CSSPropertyID::BorderRightStyle:
    case CSSPropertyID::BorderBottomStyle:
    case CSSPropertyID::BorderLeftStyle:
    case CSSPropertyID::BorderBlockStartStyle:
    case CSSPropertyID::BorderInlineEndStyle:
    case CSSPropertyID::BorderBlockEndStyle:
    case CSSPropertyID::BorderInlineStartStyle:
    case CSSPropertyID::ColumnRuleStyle:
    case CSSPropertyID::OutlineStyle: {
        static constexpr CSSIdentValueEntry table[] = {
            {"none", CSSValueID::None},
            {"hidden", CSSValueID::Hidden},
            {"inset", CSSValueID::Inset},
            {"groove", CSSValueID::Groove},
            {"ridge", CSSValueID::Ridge},
            {"outset", CSSValueID::Outset},
            {"dotted", CSSValueID::Dotted},
            {"dashed", CSSValueID::Dashed},
            {"solid", CSSValueID::Solid},
            {"double", CSSValueID::Double}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::BoxSizing: {
        static constexpr CSSIdentValueEntry table[] = {
            {"border-box", CSSValueID::BorderBox},
            {"content-box", CSSValueID::ContentBox}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::CaptionSide: {
        static constexpr CSSIdentValueEntry table[] = {
            {"top", CSSValueID::Top},
            {"bottom", CSSValueID::Bottom}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::Clear: {
        static constexpr CSSIdentValueEntry table[] = {
            {"none", CSSValueID::None},
            {"left", CSSValueID::Left},
            {"right", CSSValueID::Right},
            {"both", CSSValueID::Both},
            {"inline-start", CSSValueID::InlineStart},
            {"inline-end", CSSValueID::InlineEnd}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::EmptyCells: {
        static constexpr CSSIdentValueEntry table[] = {
            {"show", CSSValueID::Show},
            {"hide", CSSValueID::Hide}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::FillRule:
    case CSSPropertyID::ClipRule: {
        static constexpr CSSIdentValueEntry table[] = {
            {"nonzero", CSSValueID::Nonzero},
            {"evenodd", CSSValueID::Evenodd}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::Float: {
        static constexpr CSSIdentValueEntry table[] = {
            {"none", CSSValueID::None},
            {"left", CSSValueID::Left},
            {"right", CSSValueID::Right},
            {"inline-start", CSSValueID::InlineStart},
            {"inline-end", CSSValueID::InlineEnd}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::Hyphens: {
        static constexpr CSSIdentValueEntry table[] = {
            {"none", CSSValueID::None},
            {"auto", CSSValueID::Auto},
            {"manual", CSSValueID::Manual}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::ListStylePosition: {
        static constexpr CSSIdentValueEntry table[] = {
            {"inside", CSSValueID::Inside},
            {"outside", CSSValueID::Outside}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::WordBreak: {
        static constexpr CSSIdentValueEntry table[] = {
            {"normal", CSSValueID::Normal},
            {"keep-all", CSSValueID::KeepAll},
            {"break-all", CSSValueID::BreakAll},
            {"break-word", CSSValueID::BreakWord}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::OverflowWrap: {
        static constexpr CSSIdentValueEntry table[] = {
            {"normal", CSSValueID::Normal},
            {"anywhere", CSSValueID::Anywhere},
            {"break-word", CSSValueID::BreakWord}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::Overflow: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"visible", CSSValueID::Visible},
            {"hidden", CSSValueID::Hidden},
            {"scroll", CSSValueID::Scroll}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::BreakBefore:
    case CSSPropertyID::BreakAfter: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"avoid", CSSValueID::Avoid},
            {"avoid-column", CSSValueID::AvoidColumn},
            {"avoid-page", CSSValueID::AvoidPage},
            {"column", CSSValueID::Column},
            {"page", CSSValueID::Page},
            {"left", CSSValueID::Left},
            {"right", CSSValueID::Right},
            {"recto", CSSValueID::Recto},
            {"verso", CSSValueID::Verso}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::BreakInside: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"avoid", CSSValueID::Avoid},
            {"avoid-column", CSSValueID::AvoidColumn},
            {"avoid-page", CSSValueID::AvoidPage}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::ColumnBreakBefore:
    case CSSPropertyID::ColumnBreakAfter: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"always", CSSValueID::Column},
            {"avoid", CSSValueID::Avoid}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::PageBreakBefore:
    case CSSPropertyID::PageBreakAfter: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"always", CSSValueID::Page},
            {"avoid", CSSValueID::Avoid},
            {"left", CSSValueID::Left},
            {"right", CSSValueID::Right}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::ColumnBreakInside:
    case CSSPropertyID::PageBreakInside: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"avoid", CSSValueID::Avoid}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::StrokeLinecap: {
        static constexpr CSSIdentValueEntry table[] = {
            {"butt", CSSValueID::Butt},
            {"round", CSSValueID::Round},
            {"square", CSSValueID::Square}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::StrokeLinejoin: {
        static constexpr CSSIdentValueEntry table[] = {
            {"miter", CSSValueID::Miter},
            {"round", CSSValueID::Round},
            {"bevel", CSSValueID::Bevel}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::TableLayout: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"fixed", CSSValueID::Fixed}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::AlignmentBaseline: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"baseline", CSSValueID::Baseline},
            {"before-edge", CSSValueID::BeforeEdge},
            {"text-before-edge", CSSValueID::TextBeforeEdge},
            {"middle", CSSValueID::Middle},
            {"central", CSSValueID::Central},
            {"after-edge", CSSValueID::AfterEdge},
            {"text-after-edge", CSSValueID::TextAfterEdge},
            {"ideographic", CSSValueID::Ideographic},
            {"alphabetic", CSSValueID::Alphabetic},
            {"hanging", CSSValueID::Hanging},
            {"mathematical", CSSValueID::Mathematical}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::DominantBaseline: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"use-script", CSSValueID::UseScript},
            {"no-change", CSSValueID::NoChange},
            {"reset-size", CSSValueID::ResetSize},
            {"ideographic", CSSValueID::Ideographic},
            {"alphabetic", CSSValueID::Alphabetic},
            {"hanging", CSSValueID::Hanging},
            {"mathematical", CSSValueID::Mathematical},
            {"central", CSSValueID::Central},
            {"middle", CSSValueID::Middle},
            {"text-after-edge", CSSValueID::TextAfterEdge},
            {"text-before-edge", CSSValueID::TextBeforeEdge}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::TextAlign: {
        static constexpr CSSIdentValueEntry table[] = {
            {"left", CSSValueID::Left},
            {"right", CSSValueID::Right},
            {"center", CSSValueID::Center},
            {"justify", CSSValueID::Justify},
            {"start", CSSValueID::Start},
            {"end", CSSValueID::End}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::WritingMode: {
        static constexpr CSSIdentValueEntry table[] = {
            {"horizontal-tb", CSSValueID::HorizontalTb},
            {"vertical-rl", CSSValueID::VerticalRl},
            {"vertical-lr", CSSValueID::VerticalLr},
            {"sideways-rl", CSSValueID::VerticalRl},
            {"sideways-lr", CSSValueID::VerticalLr},
            {"lr-tb", CSSValueID::HorizontalTb},
            {"rl-tb", CSSValueID::HorizontalTb},
            {"lr", CSSValueID::HorizontalTb},
            {"rl", CSSValueID::HorizontalTb},
            {"tb-rl", CSSValueID::VerticalRl},
            {"tb", CSSValueID::VerticalLr}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::TextOrientation: {
        static constexpr CSSIdentValueEntry table[] = {
            {"mixed", CSSValueID::Mixed},
            {"upright", CSSValueID::Upright}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::TextAnchor: {
        static constexpr CSSIdentValueEntry table[] = {
            {"start", CSSValueID::Start},
            {"middle", CSSValueID::Middle},
            {"end", CSSValueID::End}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::TextDecorationStyle: {
        static constexpr CSSIdentValueEntry table[] = {
            {"solid", CSSValueID::Solid},
            {"double", CSSValueID::Double},
            {"dotted", CSSValueID::Dotted},
            {"dashed", CSSValueID::Dashed},
            {"wavy", CSSValueID::Wavy}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::TextOverflow: {
        static constexpr CSSIdentValueEntry table[] = {
            {"clip", CSSValueID::Clip},
            {"ellipsis", CSSValueID::Ellipsis}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::TextTransform: {
        static constexpr CSSIdentValueEntry table[] = {
            {"none", CSSValueID::None},
            {"capitalize", CSSValueID::Capitalize},
            {"uppercase", CSSValueID::Uppercase},
            {"lowercase", CSSValueID::Lowercase}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::MixBlendMode: {
        static constexpr CSSIdentValueEntry table[] = {
            {"normal", CSSValueID::Normal},
            {"multiply", CSSValueID::Multiply},
            {"screen", CSSValueID::Screen},
            {"overlay", CSSValueID::Overlay},
            {"darken", CSSValueID::Darken},
            {"lighten", CSSValueID::Lighten},
            {"color-dodge", CSSValueID::ColorDodge},
            {"color-burn", CSSValueID::ColorBurn},
            {"hard-light", CSSValueID::HardLight},
            {"soft-light", CSSValueID::SoftLight},
            {"difference", CSSValueID::Difference},
            {"exclusion", CSSValueID::Exclusion},
            {"hue", CSSValueID::Hue},
            {"saturation", CSSValueID::Saturation},
            {"color", CSSValueID::Color},
            {"luminosity", CSSValueID::Luminosity}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::MaskType: {
        static constexpr CSSIdentValueEntry table[] = {
            {"luminance", CSSValueID::Luminance},
            {"alpha", CSSValueID::Alpha}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::VectorEffect: {
        static constexpr CSSIdentValueEntry table[] = {
            {"none", CSSValueID::None},
            {"non-scaling-stroke", CSSValueID::NonScalingStroke}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::Visibility: {
        static constexpr CSSIdentValueEntry table[] = {
            {"visible", CSSValueID::Visible},
            {"hidden", CSSValueID::Hidden},
            {"collapse", CSSValueID::Collapse}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::Display: {
        static constexpr CSSIdentValueEntry table[] = {
            {"none", CSSValueID::None},
            {"block", CSSValueID::Block},
            {"flex", CSSValueID::Flex},
            {"inline", CSSValueID::Inline},
            {"inline-block", CSSValueID::InlineBlock},
            {"inline-flex", CSSValueID::InlineFlex},
            {"inline-table", CSSValueID::InlineTable},
            {"list-item", CSSValueID::ListItem},
            {"table", CSSValueID::Table},
            {"table-caption", CSSValueID::TableCaption},
            {"table-cell", CSSValueID::TableCell},
            {"table-column", CSSValueID::TableColumn},
            {"table-column-group", CSSValueID::TableColumnGroup},
            {"table-footer-group", CSSValueID::TableFooterGroup},
            {"table-header-group", CSSValueID::TableHeaderGroup},
            {"table-row", CSSValueID::TableRow},
            {"table-row-group", CSSValueID::TableRowGroup}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::FlexDirection: {
        static constexpr CSSIdentValueEntry table[] = {
            {"row", CSSValueID::Row},
            {"row-reverse", CSSValueID::RowReverse},
            {"column", CSSValueID::Column},
            {"column-reverse", CSSValueID::ColumnReverse}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::FlexWrap: {
        static constexpr CSSIdentValueEntry table[] = {
            {"nowrap", CSSValueID::Nowrap},
            {"wrap", CSSValueID::Wrap},
            {"wrap-reverse", CSSValueID::WrapReverse}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::WhiteSpace: {
        static constexpr CSSIdentValueEntry table[] = {
            {"normal", CSSValueID::Normal},
            {"pre", CSSValueID::Pre},
            {"pre-wrap", CSSValueID::PreWrap},
            {"pre-line", CSSValueID::PreLine},
            {"nowrap", CSSValueID::Nowrap}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::Direction: {
        static constexpr CSSIdentValueEntry table[] = {
            {"ltr", CSSValueID::Ltr},
            {"rtl", CSSValueID::Rtl}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::UnicodeBidi: {
        static constexpr CSSIdentValueEntry table[] = {
            {"normal", CSSValueID::Normal},
            {"embed", CSSValueID::Embed},
            {"bidi-override", CSSValueID::BidiOverride},
            {"isolate", CSSValueID::Isolate},
            {"isolate-override", CSSValueID::IsolateOverride}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::ColumnSpan: {
        static constexpr CSSIdentValueEntry table[] = {
            {"none", CSSValueID::None},
            {"all", CSSValueID::All}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::ColumnFill: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"balance", CSSValueID::Balance}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::ShrinkToFit: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"none", CSSValueID::None}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::JustifyContent: {
        static constexpr CSSIdentValueEntry table[] = {
            {"flex-start", CSSValueID::FlexStart},
            {"flex-end", CSSValueID::FlexEnd},
            {"center", CSSValueID::Center},
            {"space-between", CSSValueID::SpaceBetween},
            {"space-around", CSSValueID::SpaceAround},
            {"space-evenly", CSSValueID::SpaceEvenly}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::AlignContent: {
        static constexpr CSSIdentValueEntry table[] = {
            {"flex-start", CSSValueID::FlexStart},
            {"flex-end", CSSValueID::FlexEnd},
            {"center", CSSValueID::Center},
            {"space-between", CSSValueID::SpaceBetween},
            {"space-around", CSSValueID::SpaceAround},
            {"space-evenly", CSSValueID::SpaceEvenly},
            {"stretch", CSSValueID::Stretch}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::AlignItems: {
        static constexpr CSSIdentValueEntry table[] = {
            {"flex-start", CSSValueID::FlexStart},
            {"flex-end", CSSValueID::FlexEnd},
            {"center", CSSValueID::Center},
            {"baseline", CSSValueID::Baseline},
            {"stretch", CSSValueID::Stretch}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::AlignSelf: {
        static constexpr CSSIdentValueEntry table[] = {
            {"auto", CSSValueID::Auto},
            {"flex-start", CSSValueID::FlexStart},
            {"flex-end", CSSValueID::FlexEnd},
            {"center", CSSValueID::Center},
            {"baseline", CSSValueID::Baseline},
            {"stretch", CSSValueID::Stretch}
        };

        return consumeIdent(input, table);
    }

    case CSSPropertyID::ObjectFit: {
        static constexpr CSSIdentValueEntry table[] = {
            {"fill", CSSValueID::Fill},
            {"contain", CSSValueID::Contain},
            {"cover", CSSValueID::Cover},
            {"none", CSSValueID::None},
            {"scale-down", CSSValueID::ScaleDown}
        };

        return consumeIdent(input, table);
    }

    default:
        return nullptr;
    }
}

bool CSSParser::consumeFlex(CSSTokenStream& input, CSSPropertyList& properties, bool important)
{
    if(consumeIdentIncludingWhitespace(input, "none")) {
        if(!input.empty())
            return false;
        addProperty(properties, CSSPropertyID::FlexGrow, important, m_heap->createRef<CSSNumberValue>(0.0));
        addProperty(properties, CSSPropertyID::FlexShrink, important, m_heap->createRef<CSSNumberValue>(0.0));
        addProperty(properties, CSSPropertyID::FlexBasis, important, CSSIdentValue::create(CSSValueID::Auto));
        return true;
    }

    RefPtr<CSSValue> grow;
    RefPtr<CSSValue> shrink;
    RefPtr<CSSValue> basis;
    for(int index = 0; index < 3; ++index) {
        if(auto number = consumeRawNumber(input, false)) {
            if(grow == nullptr)
                grow = m_heap->createRef<CSSNumberValue>(number.value());
            else if(shrink == nullptr)
                shrink = m_heap->createRef<CSSNumberValue>(number.value());
            else if(number.value() == 0.f)
                basis = m_heap->createRef<CSSLengthValue>(0.0, CSSLengthUnit::None);
            else
                return false;
            continue;
        }

        if(basis == nullptr && (basis = consumeWidthOrHeightOrAuto(input, false))) {
            if(index == 1 && !input.empty())
                return false;
            continue;
        }

        break;
    }

    if(grow == nullptr)
        grow = m_heap->createRef<CSSNumberValue>(1.0);
    if(shrink == nullptr)
        shrink = m_heap->createRef<CSSNumberValue>(1.0);
    if(basis == nullptr) {
        basis = m_heap->createRef<CSSPercentValue>(0.0);
    }

    if(!input.empty())
        return false;
    addProperty(properties, CSSPropertyID::FlexGrow, important, std::move(grow));
    addProperty(properties, CSSPropertyID::FlexShrink, important, std::move(shrink));
    addProperty(properties, CSSPropertyID::FlexBasis, important, std::move(basis));
    return true;
}

bool CSSParser::consumeBackground(CSSTokenStream& input, CSSPropertyList& properties, bool important)
{
    CSSValueList images;
    CSSValueList repeats;
    CSSValueList attachments;
    CSSValueList origins;
    CSSValueList clips;
    CSSValueList positions;
    CSSValueList sizes;

    RefPtr<CSSValue> color;
    do {
        if(color != nullptr)
            return false;
        RefPtr<CSSValue> image;
        RefPtr<CSSValue> repeat;
        RefPtr<CSSValue> attachment;
        RefPtr<CSSValue> origin;
        RefPtr<CSSValue> clip;
        RefPtr<CSSValue> position;
        RefPtr<CSSValue> size;
        do {
            if(position == nullptr && (position = consumeBackgroundPosition(input))) {
                if(input.consumeSlashIncludingWhitespace()) {
                    if(size == nullptr && (size = consumeBackgroundSize(input)))
                        continue;
                    return false;
                }

                continue;
            }

            if(image == nullptr && (image = consumeBackgroundImage(input)))
                continue;
            if(repeat == nullptr && (repeat = consumeBackgroundRepeat(input)))
                continue;
            if(attachment == nullptr && (attachment = consumeBackgroundLayer(input, CSSPropertyID::BackgroundAttachment)))
                continue;
            if(origin == nullptr && (origin = consumeBackgroundLayer(input, CSSPropertyID::BackgroundOrigin)))
                continue;
            if(clip == nullptr && (clip = consumeBackgroundLayer(input, CSSPropertyID::BackgroundClip)))
                continue;
            if(color == nullptr && (color = consumeColor(input)))
                continue;
            return false;
        } while(!input.empty() && input->type() != CSSToken::Type::Comma);

        if(clip == nullptr)
            clip = origin;
        images.push_back(std::move(image));
        repeats.push_back(std::move(repeat));
        attachments.push_back(std::move(attachment));
        origins.push_back(std::move(origin));
        clips.push_back(std::move(clip));
        positions.push_back(std::move(position));
        sizes.push_back(std::move(size));
    } while(input.consumeCommaIncludingWhitespace());

    auto addLayerProperty = [&](CSSPropertyID id, CSSValueList&& values) {
        auto isNull = [](const auto& value) { return value == nullptr; };
        if(std::ranges::all_of(values, isNull)) {
            addProperty(properties, id, important, CSSInitialValue::create());
        } else {
            std::ranges::replace_if(values, isNull, CSSInitialValue::create());
            addProperty(properties, id, important, m_heap->createRef<CSSListValue>(std::move(values)));
        }
    };

    addProperty(properties, CSSPropertyID::BackgroundColor, important, std::move(color));
    addLayerProperty(CSSPropertyID::BackgroundImage, std::move(images));
    addLayerProperty(CSSPropertyID::BackgroundRepeat, std::move(repeats));
    addLayerProperty(CSSPropertyID::BackgroundAttachment, std::move(attachments));
    addLayerProperty(CSSPropertyID::BackgroundOrigin, std::move(origins));
    addLayerProperty(CSSPropertyID::BackgroundClip, std::move(clips));
    addLayerProperty(CSSPropertyID::BackgroundPosition, std::move(positions));
    addLayerProperty(CSSPropertyID::BackgroundSize, std::move(sizes));
    return true;
}

bool CSSParser::consumeColumns(CSSTokenStream& input, CSSPropertyList& properties, bool important)
{
    RefPtr<CSSValue> width;
    RefPtr<CSSValue> count;
    for(int index = 0; index < 2; ++index) {
        if(consumeIdentIncludingWhitespace(input, "auto"))
            continue;
        if(width == nullptr && (width = consumeLength(input, false, false)))
            continue;
        if(count == nullptr && (count = consumePositiveInteger(input)))
            continue;
        break;
    }

    if(!input.empty())
        return false;
    addProperty(properties, CSSPropertyID::ColumnWidth, important, std::move(width));
    addProperty(properties, CSSPropertyID::ColumnCount, important, std::move(count));
    return true;
}

bool CSSParser::consumeListStyle(CSSTokenStream& input, CSSPropertyList& properties, bool important)
{
    RefPtr<CSSValue> none;
    RefPtr<CSSValue> position;
    RefPtr<CSSValue> image;
    RefPtr<CSSValue> type;
    while(!input.empty()) {
        if(none == nullptr && (none = consumeNone(input)))
            continue;
        if(position == nullptr && (position = consumeLonghand(input, CSSPropertyID::ListStylePosition)))
            continue;
        if(image == nullptr && (image = consumeLonghand(input, CSSPropertyID::ListStyleImage)))
            continue;
        if(type == nullptr && (type = consumeLonghand(input, CSSPropertyID::ListStyleType)))
            continue;
        return false;
    }

    if(none) {
        if(!type) {
            type = none;
        } else if(!image) {
            image = none;
        } else {
            return false;
        }
    }

    addProperty(properties, CSSPropertyID::ListStyleType, important, std::move(type));
    addProperty(properties, CSSPropertyID::ListStylePosition, important, std::move(position));
    addProperty(properties, CSSPropertyID::ListStyleImage, important, std::move(image));
    return true;
}

bool CSSParser::consumeFont(CSSTokenStream& input, CSSPropertyList& properties, bool important)
{
    RefPtr<CSSValue> style;
    RefPtr<CSSValue> weight;
    RefPtr<CSSValue> variant;
    RefPtr<CSSValue> stretch;
    for(int index = 0; index < 4; ++index) {
        if(consumeIdentIncludingWhitespace(input, "normal"))
            continue;
        if(style == nullptr && (style = consumeFontStyle(input)))
            continue;
        if(weight == nullptr && (weight = consumeFontWeight(input)))
            continue;
        if(variant == nullptr && (variant = consumeFontVariantCapsIdent(input)))
            continue;
        if(stretch == nullptr && (stretch = consumeFontStretchIdent(input)))
            continue;
        break;
    }

    auto size = consumeFontSize(input);
    if(size == nullptr) {
        return false;
    }

    RefPtr<CSSValue> lineHeight;
    if(input.consumeSlashIncludingWhitespace()
        && !(lineHeight = consumeLengthOrPercentOrNormal(input, false, true))) {
        return false;
    }

    auto family = consumeFontFamily(input);
    if(family == nullptr || !input.empty())
        return false;
    addProperty(properties, CSSPropertyID::FontStyle, important, std::move(style));
    addProperty(properties, CSSPropertyID::FontWeight, important, std::move(weight));
    addProperty(properties, CSSPropertyID::FontVariantCaps, important, std::move(variant));
    addProperty(properties, CSSPropertyID::FontStretch, important, std::move(stretch));
    addProperty(properties, CSSPropertyID::FontSize, important, std::move(size));
    addProperty(properties, CSSPropertyID::LineHeight, important, std::move(lineHeight));
    addProperty(properties, CSSPropertyID::FontFamily, important, std::move(family));
    return true;
}

bool CSSParser::consumeFontVariant(CSSTokenStream& input, CSSPropertyList& properties, bool important)
{
    if(auto value = consumeNoneOrNormal(input)) {
        if(!input.empty())
            return false;
        addProperty(properties, CSSPropertyID::FontVariantCaps, important, nullptr);
        addProperty(properties, CSSPropertyID::FontVariantEmoji, important, nullptr);
        addProperty(properties, CSSPropertyID::FontVariantPosition, important, nullptr);
        addProperty(properties, CSSPropertyID::FontVariantEastAsian, important, nullptr);
        addProperty(properties, CSSPropertyID::FontVariantNumeric, important, nullptr);
        addProperty(properties, CSSPropertyID::FontVariantLigatures, important, std::move(value));
        return true;
    }

    RefPtr<CSSValue> caps;
    RefPtr<CSSValue> emoji;
    RefPtr<CSSValue> position;

    CSSValueList eastAsian;
    CSSValueList ligatures;
    CSSValueList numeric;
    while(!input.empty()) {
        if(caps == nullptr && (caps = consumeFontVariantCapsIdent(input)))
            continue;
        if(emoji == nullptr && (emoji = consumeFontVariantEmojiIdent(input)))
            continue;
        if(position == nullptr && (position = consumeFontVariantPositionIdent(input)))
            continue;
        if(auto value = consumeFontVariantEastAsianIdent(input)) {
            eastAsian.push_back(std::move(value));
            continue;
        }

        if(auto value = consumeFontVariantLigaturesIdent(input)) {
            ligatures.push_back(std::move(value));
            continue;
        }

        if(auto value = consumeFontVariantNumericIdent(input)) {
            numeric.push_back(std::move(value));
            continue;
        }

        return false;
    }

    addProperty(properties, CSSPropertyID::FontVariantCaps, important, std::move(caps));
    addProperty(properties, CSSPropertyID::FontVariantEmoji, important, std::move(emoji));
    addProperty(properties, CSSPropertyID::FontVariantPosition, important, std::move(position));
    auto addListProperty = [&](CSSPropertyID id, CSSValueList&& values) {
        if(values.empty()) {
            addProperty(properties, id, important, nullptr);
        } else {
            addProperty(properties, id, important, m_heap->createRef<CSSListValue>(std::move(values)));
        }
    };

    addListProperty(CSSPropertyID::FontVariantEastAsian, std::move(eastAsian));
    addListProperty(CSSPropertyID::FontVariantLigatures, std::move(ligatures));
    addListProperty(CSSPropertyID::FontVariantNumeric, std::move(numeric));
    return true;
}

bool CSSParser::consumeMarker(CSSTokenStream& input, CSSPropertyList& properties, bool important)
{
    auto marker = consumeLocalUrlOrNone(input);
    if(marker == nullptr || !input.empty())
        return false;
    addProperty(properties, CSSPropertyID::MarkerStart, important, marker);
    addProperty(properties, CSSPropertyID::MarkerMid, important, marker);
    addProperty(properties, CSSPropertyID::MarkerEnd, important, marker);
    return true;
}

bool CSSParser::consumeBorder(CSSTokenStream& input, CSSPropertyList& properties, CSSPropertyID id, bool important)
{
    RefPtr<CSSValue> width;
    RefPtr<CSSValue> style;
    RefPtr<CSSValue> color;
    while(!input.empty()) {
        if(width == nullptr && (width = consumeLineWidth(input)))
            continue;
        if(style == nullptr && (style = consumeLonghand(input, CSSPropertyID::BorderTopStyle)))
            continue;
        if(color == nullptr && (color = consumeColor(input)))
            continue;
        return false;
    }

    switch(id) {
    case CSSPropertyID::Border:
        addExpandedProperty(properties, CSSPropertyID::BorderWidth, important, std::move(width));
        addExpandedProperty(properties, CSSPropertyID::BorderStyle, important, std::move(style));
        addExpandedProperty(properties, CSSPropertyID::BorderColor, important, std::move(color));
        break;
    case CSSPropertyID::BorderBlock:
        addExpandedProperty(properties, CSSPropertyID::BorderBlockWidth, important, std::move(width));
        addExpandedProperty(properties, CSSPropertyID::BorderBlockStyle, important, std::move(style));
        addExpandedProperty(properties, CSSPropertyID::BorderBlockColor, important, std::move(color));
        break;
    case CSSPropertyID::BorderInline:
        addExpandedProperty(properties, CSSPropertyID::BorderInlineWidth, important, std::move(width));
        addExpandedProperty(properties, CSSPropertyID::BorderInlineStyle, important, std::move(style));
        addExpandedProperty(properties, CSSPropertyID::BorderInlineColor, important, std::move(color));
        break;
    default:
        assert(false);
    }

    return true;
}

static void complete4Sides(RefPtr<CSSValue> sides[4])
{
    if(sides[1] == nullptr) sides[1] = sides[0];
    if(sides[2] == nullptr) sides[2] = sides[0];
    if(sides[3] == nullptr) sides[3] = sides[1];
}

bool CSSParser::consumeBorderRadius(CSSTokenStream& input, CSSPropertyList& properties, bool important)
{
    static constexpr size_t kSideCount = 4;

    RefPtr<CSSValue> horizontal[kSideCount];
    for(size_t i = 0; i < kSideCount && input->type() != CSSToken::Type::Delim; ++i) {
        auto value = consumeLengthOrPercent(input, false, false);
        if(value == nullptr)
            break;
        horizontal[i] = std::move(value);
    }

    if(horizontal[0] == nullptr)
        return false;
    complete4Sides(horizontal);

    RefPtr<CSSValue> vertical[kSideCount];
    if(input.consumeSlashIncludingWhitespace()) {
        for(size_t i = 0; i < kSideCount; ++i) {
            auto value = consumeLengthOrPercent(input, false, false);
            if(value == nullptr)
                break;
            vertical[i] = std::move(value);
        }

        if(vertical[0] == nullptr)
            return false;
        complete4Sides(vertical);
    } else {
        vertical[0] = horizontal[0];
        vertical[1] = horizontal[1];
        vertical[2] = horizontal[2];
        vertical[3] = horizontal[3];
    }

    if(!input.empty())
        return false;
    auto tl = m_heap->createRef<CSSPairValue>(std::move(horizontal[0]), std::move(vertical[0]));
    auto tr = m_heap->createRef<CSSPairValue>(std::move(horizontal[1]), std::move(vertical[1]));
    auto br = m_heap->createRef<CSSPairValue>(std::move(horizontal[2]), std::move(vertical[2]));
    auto bl = m_heap->createRef<CSSPairValue>(std::move(horizontal[3]), std::move(vertical[3]));

    addProperty(properties, CSSPropertyID::BorderTopLeftRadius, important, std::move(tl));
    addProperty(properties, CSSPropertyID::BorderTopRightRadius, important, std::move(tr));
    addProperty(properties, CSSPropertyID::BorderBottomRightRadius, important, std::move(br));
    addProperty(properties, CSSPropertyID::BorderBottomLeftRadius, important, std::move(bl));
    return true;
}

bool CSSParser::consume2Shorthand(CSSTokenStream& input, CSSPropertyList& properties, CSSPropertyID id, bool important)
{
    RefPtr<CSSValue> values[2];
    auto longhand = CSSProperty::shorthand(id);
    assert(longhand.size() == std::size(values));

    for(size_t i = 0; i < longhand.size(); ++i) {
        auto value = consumeLonghand(input, longhand[i]);
        if(value == nullptr)
            break;
        values[i] = std::move(value);
    }

    if(values[0] == nullptr || !input.empty())
        return false;
    if(values[1] == nullptr) {
        values[1] = values[0];
    }

    for(size_t i = 0; i < longhand.size(); ++i)
        addProperty(properties, longhand[i], important, std::move(values[i]));
    return true;
}

bool CSSParser::consume4Shorthand(CSSTokenStream& input, CSSPropertyList& properties, CSSPropertyID id, bool important)
{
    RefPtr<CSSValue> values[4];
    auto longhand = CSSProperty::shorthand(id);
    assert(longhand.size() == std::size(values));

    for(size_t i = 0; i < longhand.size(); ++i) {
        auto value = consumeLonghand(input, longhand[i]);
        if(value == nullptr)
            break;
        values[i] = std::move(value);
    }

    if(values[0] == nullptr || !input.empty())
        return false;
    complete4Sides(values);

    for(size_t i = 0; i < longhand.size(); ++i)
        addProperty(properties, longhand[i], important, std::move(values[i]));
    return true;
}

bool CSSParser::consumeShorthand(CSSTokenStream& input, CSSPropertyList& properties, CSSPropertyID id, bool important)
{
    RefPtr<CSSValue> values[6];
    auto longhand = CSSProperty::shorthand(id);
    assert(longhand.size() <= std::size(values));

    while(!input.empty()) {
        bool consumed = false;
        for(size_t i = 0; i < longhand.size(); ++i) {
            if(values[i] == nullptr && (values[i] = consumeLonghand(input, longhand[i]))) {
                consumed = true;
            }
        }

        if(!consumed) {
            return false;
        }
    }

    for(size_t i = 0; i < longhand.size(); ++i)
        addProperty(properties, longhand[i], important, std::move(values[i]));
    return true;
}

RefPtr<CSSValue> CSSParser::consumeFontFaceSource(CSSTokenStream& input)
{
    CSSValueList values;
    if(input->type() == CSSToken::Type::Function && identMatches("local", input->data())) {
        auto block = input.consumeBlock();
        block.consumeWhitespace();
        auto value = consumeFontFamilyName(block);
        if(value == nullptr || !block.empty())
            return nullptr;
        auto function = m_heap->createRef<CSSUnaryFunctionValue>(CSSFunctionID::Local, std::move(value));
        input.consumeWhitespace();
        values.push_back(std::move(function));
    } else {
        auto url = consumeUrl(input);
        if(url == nullptr)
            return nullptr;
        values.push_back(std::move(url));
        if(input->type() == CSSToken::Type::Function && identMatches("format", input->data())) {
            auto block = input.consumeBlock();
            block.consumeWhitespace();
            auto value = consumeStringOrCustomIdent(block);
            if(value == nullptr || !block.empty())
                return nullptr;
            auto format = m_heap->createRef<CSSUnaryFunctionValue>(CSSFunctionID::Format, std::move(value));
            input.consumeWhitespace();
            values.push_back(std::move(format));
        }
    }

    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeFontFaceSrc(CSSTokenStream& input)
{
    CSSValueList values;
    do {
        auto value = consumeFontFaceSource(input);
        if(value == nullptr)
            return nullptr;
        values.push_back(std::move(value));
    } while(input.consumeCommaIncludingWhitespace());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeFontFaceWeight(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"normal", CSSValueID::Normal},
        {"bold", CSSValueID::Bold}
    };

    if(auto value = consumeIdent(input, table))
        return value;
    auto startWeight = consumeNumber(input, false);
    if(startWeight == nullptr)
        return nullptr;
    auto endWeight = consumeNumber(input, false);
    if(endWeight == nullptr)
        endWeight = startWeight;
    return m_heap->createRef<CSSPairValue>(std::move(startWeight), std::move(endWeight));
}

RefPtr<CSSValue> CSSParser::consumeFontFaceStyle(CSSTokenStream& input)
{
    auto ident = consumeFontStyleIdent(input);
    if(ident == nullptr)
        return nullptr;
    if(ident->value() != CSSValueID::Oblique)
        return ident;
    auto startAngle = consumeAngle(input);
    if(startAngle == nullptr)
        return ident;
    auto endAngle = consumeAngle(input);
    if(endAngle == nullptr)
        endAngle = startAngle;
    CSSValueList values;
    values.push_back(std::move(ident));
    values.push_back(std::move(startAngle));
    values.push_back(std::move(endAngle));
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeFontFaceStretch(CSSTokenStream& input)
{
    if(auto value = consumeFontStretchIdent(input))
        return value;
    auto startPercent = consumePercent(input, false);
    if(startPercent == nullptr)
        return nullptr;
    auto endPercent = consumePercent(input, false);
    if(endPercent == nullptr)
        endPercent = startPercent;
    return m_heap->createRef<CSSPairValue>(std::move(startPercent), std::move(endPercent));
}

RefPtr<CSSValue> CSSParser::consumeFontFaceUnicodeRange(CSSTokenStream& input)
{
    CSSValueList values;
    do {
        if(input->type() != CSSToken::Type::UnicodeRange)
            return nullptr;
        const auto range = input->range();
        if(range.to > 0x10FFFF || range.from > range.to)
            return nullptr;
        values.push_back(m_heap->createRef<CSSUnicodeRangeValue>(range.from, range.to));
        input.consumeIncludingWhitespace();
    } while(input.consumeCommaIncludingWhitespace());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeCounterStyleName(CSSTokenStream& input)
{
    if(auto name = consumeCounterStyleNameIdent(input, m_context))
        return m_heap->createRef<CSSCustomIdentValue>(name.value());
    return nullptr;
}

RefPtr<CSSValue> CSSParser::consumeCounterStyleSystem(CSSTokenStream& input)
{
    static constexpr CSSIdentValueEntry table[] = {
        {"cyclic", CSSValueID::Cyclic},
        {"symbolic", CSSValueID::Symbolic},
        {"alphabetic", CSSValueID::Alphabetic},
        {"numeric", CSSValueID::Numeric},
        {"additive", CSSValueID::Additive},
        {"fixed", CSSValueID::Fixed},
        {"extends", CSSValueID::Extends}
    };

    auto ident = consumeIdent(input, table);
    if(ident == nullptr)
        return nullptr;
    if(ident->value() == CSSValueID::Fixed) {
        auto fixed = consumeInteger(input, true);
        if(fixed == nullptr)
            fixed = m_heap->createRef<CSSIntegerValue>(1);
        return m_heap->createRef<CSSPairValue>(std::move(ident), std::move(fixed));
    }

    if(ident->value() == CSSValueID::Extends) {
        auto extends = consumeCounterStyleName(input);
        if(extends == nullptr)
            return nullptr;
        return m_heap->createRef<CSSPairValue>(std::move(ident), std::move(extends));
    }

    return ident;
}

RefPtr<CSSValue> CSSParser::consumeCounterStyleNegative(CSSTokenStream& input)
{
    auto prepend = consumeCounterStyleSymbol(input);
    if(prepend == nullptr)
        return nullptr;
    if(auto append = consumeCounterStyleSymbol(input))
        return m_heap->createRef<CSSPairValue>(std::move(prepend), std::move(append));
    return prepend;
}

RefPtr<CSSValue> CSSParser::consumeCounterStyleSymbol(CSSTokenStream& input)
{
    if(auto value = consumeStringOrCustomIdent(input))
        return value;
    return consumeImage(input);
}

RefPtr<CSSValue> CSSParser::consumeCounterStyleRangeBound(CSSTokenStream& input)
{
    if(consumeIdentIncludingWhitespace(input, "infinite"))
        return CSSIdentValue::create(CSSValueID::Infinite);
    return consumeInteger(input, true);
}

RefPtr<CSSValue> CSSParser::consumeCounterStyleRange(CSSTokenStream& input)
{
    if(auto value = consumeAuto(input))
        return value;
    CSSValueList values;
    do {
        auto lowerBound = consumeCounterStyleRangeBound(input);
        if(lowerBound == nullptr)
            return nullptr;
        auto upperBound = consumeCounterStyleRangeBound(input);
        if(upperBound == nullptr)
            return nullptr;
        values.push_back(m_heap->createRef<CSSPairValue>(std::move(lowerBound), std::move(upperBound)));
    } while(input.consumeCommaIncludingWhitespace());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeCounterStylePad(CSSTokenStream& input)
{
    RefPtr<CSSValue> integer;
    RefPtr<CSSValue> symbol;
    while(!integer || !symbol) {
        if(integer == nullptr && (integer = consumeInteger(input, false)))
            continue;
        if(symbol == nullptr && (symbol = consumeCounterStyleSymbol(input)))
            continue;
        return nullptr;
    }

    return m_heap->createRef<CSSPairValue>(std::move(integer), std::move(symbol));
}

RefPtr<CSSValue> CSSParser::consumeCounterStyleSymbols(CSSTokenStream& input)
{
    CSSValueList values;
    do {
        auto symbol = consumeCounterStyleSymbol(input);
        if(symbol == nullptr)
            return nullptr;
        values.push_back(std::move(symbol));
    } while(!input.empty());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

RefPtr<CSSValue> CSSParser::consumeCounterStyleAdditiveSymbols(CSSTokenStream& input)
{
    const CSSIntegerValue* lastInteger = nullptr;

    CSSValueList values;
    do {
        auto value = consumeCounterStylePad(input);
        if(value == nullptr)
            return nullptr;
        const auto& pair = to<CSSPairValue>(*value);
        const auto& integer = to<CSSIntegerValue>(*pair.first());
        if(lastInteger && integer.value() >= lastInteger->value())
            return nullptr;
        lastInteger = &integer;

        values.push_back(std::move(value));
    } while(input.consumeCommaIncludingWhitespace());
    return m_heap->createRef<CSSListValue>(std::move(values));
}

const GlobalString& CSSParser::determineNamespace(const GlobalString& prefix) const
{
    if(prefix.isEmpty())
        return m_defaultNamespace;
    if(prefix == starGlo)
        return starGlo;
    if(m_namespaces.contains(prefix))
        return m_namespaces.at(prefix);
    return emptyGlo;
}

} // namespace plutobook
