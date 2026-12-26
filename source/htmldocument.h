/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_HTMLDOCUMENT_H
#define PLUTOBOOK_HTMLDOCUMENT_H

#include "document.h"

#include <optional>

namespace plutobook {

class HTMLElement : public Element {
public:
    HTMLElement(Document* document, const GlobalString& tagName);

    bool isHTMLElement() const final { return true; }

    void buildFirstLetterPseudoBox(SelectorFilter& selectorFilter, Box* parent);
    void buildPseudoBox(Counters& counters, SelectorFilter& selectorFilter, Box* parent, PseudoType pseudoType);
    void buildElementBox(Counters& counters, SelectorFilter& selectorFilter, Box* box);
    void buildBox(Counters& counters, SelectorFilter& selectorFilter, Box* parent) override;

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const override;

protected:
    template<typename T = int>
    std::optional<T> parseIntegerAttribute(const GlobalString& name) const;
    std::optional<unsigned> parseNonNegativeIntegerAttribute(const GlobalString& name) const;
};

template<>
struct is_a<HTMLElement> {
    static bool check(const Node& value) { return value.isHTMLElement(); }
};

class HTMLBodyElement final : public HTMLElement {
public:
    HTMLBodyElement(Document* document);

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const final;
};

class HTMLFontElement final : public HTMLElement {
public:
    HTMLFontElement(Document* document);

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const final;
};

class Image;

class HTMLImageElement final : public HTMLElement {
public:
    HTMLImageElement(Document* document);

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const final;
    const HeapString& altText() const;
    RefPtr<Image> srcImage() const;

    Box* createBox(const RefPtr<BoxStyle>& style) final;
};

class HTMLHeadingElement final : public HTMLElement {
public:
    HTMLHeadingElement(Document* document, const GlobalString& tagName);

    bool isHTMLHeadingElement() const final { return true; }

    int level() const;
    int index() const { return m_index; }
    std::string title() const;

    void finishParsingDocument() final;

private:
    int m_index{0};
};

template<>
struct is_a<HTMLHeadingElement> {
    static bool check(const Node& value) { return value.isHTMLHeadingElement(); }
};

class HTMLHRElement final : public HTMLElement {
public:
    HTMLHRElement(Document* document);

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const final;
};

class HTMLBRElement final : public HTMLElement {
public:
    HTMLBRElement(Document* document);

    Box* createBox(const RefPtr<BoxStyle>& style) final;
};

class HTMLWBRElement final : public HTMLElement {
public:
    HTMLWBRElement(Document* document);

    Box* createBox(const RefPtr<BoxStyle>& style) final;
};

class HTMLLIElement final : public HTMLElement {
public:
    HTMLLIElement(Document* document);

    std::optional<int> value() const;

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const final;
};

template<>
struct is_a<HTMLLIElement> {
    static bool check(const Node& value) { return value.isOfType(xhtmlNs, liTag); }
};

class HTMLOLElement final : public HTMLElement {
public:
    HTMLOLElement(Document* document);

    int start() const;

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const final;
};

template<>
struct is_a<HTMLOLElement> {
    static bool check(const Node& value) { return value.isOfType(xhtmlNs, olTag); }
};

class HTMLTableElement final : public HTMLElement {
public:
    HTMLTableElement(Document* document);

    void parseAttribute(const GlobalString& name, const HeapString& value) final;

    void collectAdditionalCellAttributeStyle(std::string& output) const;
    void collectAdditionalRowGroupAttributeStyle(std::string& output) const;
    void collectAdditionalColGroupAttributeStyle(std::string& output) const;
    void collectAdditionalAttributeStyle(std::string& output) const final;

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const final;

private:
    enum class Rules : uint16_t {
        Unset,
        None,
        Groups,
        Rows,
        Cols,
        All
    };

    static Rules parseRulesAttribute(std::string_view  value);

    enum class Frame : uint16_t {
        Unset,
        Void,
        Above,
        Below,
        Hsides,
        Lhs,
        Rhs,
        Vsides,
        Box,
        Border
    };

    static Frame parseFrameAttribute(std::string_view  value);

    uint16_t m_padding = 0;
    uint16_t m_border = 0;
    Rules m_rules = Rules::Unset;
    Frame m_frame = Frame::Unset;
};

template<>
struct is_a<HTMLTableElement> {
    static bool check(const Node& value) { return value.isOfType(xhtmlNs, tableTag); }
};

class HTMLTablePartElement : public HTMLElement {
public:
    HTMLTablePartElement(Document* document, const GlobalString& tagName);

    bool isHTMLTablePartElement() const final { return true; }

    HTMLTableElement* findParentTable() const;

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const override;
};

template<>
struct is_a<HTMLTablePartElement> {
    static bool check(const Node& value) { return value.isHTMLTablePartElement(); }
};

class HTMLTableSectionElement final : public HTMLTablePartElement {
public:
    HTMLTableSectionElement(Document* document, const GlobalString& tagName);

    void collectAdditionalAttributeStyle(std::string& output) const final;
};

class HTMLTableRowElement final : public HTMLTablePartElement {
public:
    HTMLTableRowElement(Document* document);
};

class HTMLTableColElement final : public HTMLTablePartElement {
public:
    HTMLTableColElement(Document* document, const GlobalString& tagName);

    unsigned span() const;

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const final;
    void collectAdditionalAttributeStyle(std::string& output) const final;
    Box* createBox(const RefPtr<BoxStyle>& style) final;
};

class HTMLTableCellElement final : public HTMLTablePartElement {
public:
    HTMLTableCellElement(Document* document, const GlobalString& tagName);

    unsigned colSpan() const;
    unsigned rowSpan() const;

    void collectAttributeStyle(std::string& output, const GlobalString& name, const HeapString& value) const final;
    void collectAdditionalAttributeStyle(std::string& output) const final;
    Box* createBox(const RefPtr<BoxStyle>& style) final;
};

class HTMLInputElement final : public HTMLElement {
public:
    HTMLInputElement(Document* document);

    unsigned size() const;

    Box* createBox(const RefPtr<BoxStyle>& style) final;
};

class HTMLTextAreaElement final : public HTMLElement {
public:
    HTMLTextAreaElement(Document* document);

    unsigned rows() const;
    unsigned cols() const;

    Box* createBox(const RefPtr<BoxStyle>& style) final;
};

class HTMLSelectElement final : public HTMLElement {
public:
    HTMLSelectElement(Document* document);

    unsigned size() const;

    Box* createBox(const RefPtr<BoxStyle>& style) final;
};

class HTMLStyleElement final : public HTMLElement {
public:
    HTMLStyleElement(Document* document);

    const HeapString& type() const;
    const HeapString& media() const;

    void finishParsingDocument() final;
};

class HTMLLinkElement final : public HTMLElement {
public:
    HTMLLinkElement(Document* document);

    const HeapString& rel() const;
    const HeapString& type() const;
    const HeapString& media() const;

    void finishParsingDocument() final;
};

class HTMLTitleElement final : public HTMLElement {
public:
    HTMLTitleElement(Document* document);

    void finishParsingDocument() final;
};

class HTMLMetaElement final : public HTMLElement {
public:
    HTMLMetaElement(Document* document);

    const HeapString& name() const;
    const HeapString& content() const;

    void finishParsingDocument() final;
};

class HTMLBaseElement final : public HTMLElement {
public:
    HTMLBaseElement(Document* document);

    void finishParsingDocument() final;
};

class HTMLDocument final : public Document {
public:
    static std::unique_ptr<HTMLDocument> create(Book* book, std::string_view baseUrl);

    bool isHTMLDocument() const final { return true; }
    bool parse(std::string_view content) final;

private:
    HTMLDocument(Book* book, std::string_view baseUrl);
};

template<>
struct is_a<HTMLDocument> {
    static bool check(const Node& value) { return value.isHTMLDocument(); }
};

} // namespace plutobook

#endif // PLUTOBOOK_HTMLDOCUMENT_H
