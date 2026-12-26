/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "document.h"
#include "htmldocument.h"
#include "svgdocument.h"
#include "cssparser.h"
#include "counters.h"
#include "textbox.h"
#include "svgtextbox.h"
#include "pagebox.h"
#include "boxview.h"
#include "boxlayer.h"
#include "textresource.h"
#include "imageresource.h"
#include "fontresource.h"
#include "localedata.h"
#include "stringutils.h"
#include "plutobook.hpp"

#include <cmath>
#include <iostream>

namespace plutobook {

Node::Node(Document* document)
    : m_document(document)
{
}

Node::~Node()
{
    if(m_parentNode)
        m_parentNode->removeChild(this);
    delete m_box;
}

void Node::reparent(ContainerNode* newParent)
{
    if(m_parentNode)
        m_parentNode->removeChild(this);
    newParent->appendChild(this);
}

void Node::remove()
{
    if(m_parentNode) {
        m_parentNode->removeChild(this);
    }
}

Box* Node::nextSiblingBox() const
{
    auto node = nextSibling();
    while(node) {
        if(auto box = node->box())
            return box;
        node = node->nextSibling();
    }

    return nullptr;
}

Box* Node::previousSiblingBox() const
{
    auto node = previousSibling();
    while(node) {
        if(auto box = node->box())
            return box;
        node = node->previousSibling();
    }

    return nullptr;
}

std::string Node::textContent() const
{
    std::string content;

    const Node* node = this;
    while(node) {
        if(auto text = to<TextNode>(node))
            content += text->data();
        if(node->tagName() == brTag)
            content += ' ';
        if(auto child = node->firstChild()) {
            node = child;
            continue;
        }

        while(node != this && !node->nextSibling())
            node = node->parentNode();
        if(node == this)
            break;
        node = node->nextSibling();
    }

    return content;
}

BoxStyle* Node::style() const
{
    if(m_box)
        return m_box->style();
    return nullptr;
}

TextNode::TextNode(Document* document, const HeapString& data)
    : Node(document)
    , m_data(data)
{
}

void TextNode::appendData(std::string_view data)
{
    m_data = heap()->concatenateString(m_data, data);
}

bool TextNode::shouldCreateBox(const Box* parent) const
{
    if(parentNode()->isSVGElement() && !parent->isSVGTextBox()
        && !parent->isSVGInlineBox()) {
        return false;
    }

    if(m_data.empty())
        return false;
    for(auto cc : m_data) {
        if(!isSpace(cc)) {
            return true;
        }
    }

    if(parent->isFlexibleBox() || parent->isTableBox()
        || parent->isTableSectionBox() || parent->isTableRowBox()
        || parent->isTableColumnBox()) {
        return false;
    }

    if(parent->style()->preserveNewline())
        return true;
    auto prevBox = previousSiblingBox();
    if(prevBox == nullptr)
        prevBox = parent->lastChild();
    for(; prevBox; prevBox = prevBox->prevSibling()) {
        if(!prevBox->isFloatingOrPositioned() && !prevBox->isListMarker()) {
            return prevBox->isInline() && !prevBox->isLineBreakBox();
        }
    }

    return parent->isInlineBox();
}

Node* TextNode::cloneNode(bool deep)
{
    return new (heap()) TextNode(document(), data());
}

Box* TextNode::createBox(const RefPtr<BoxStyle>& style)
{
    if(parentNode()->isSVGElement())
        return new (heap()) SVGInlineTextBox(this, style);
    auto box = new (heap()) TextBox(this, style);
    box->setText(m_data);
    return box;
}

void TextNode::buildBox(Counters& counters, SelectorFilter& selectorFilter, Box* parent)
{
    if(shouldCreateBox(parent)) {
        if(auto box = createBox(parent->style())) {
            parent->addChild(box);
        }
    }
}

ContainerNode::ContainerNode(Document* document)
    : Node(document)
{
}

ContainerNode::~ContainerNode()
{
    auto child = m_firstChild;
    while(child) {
        Node* nextChild = child->nextSibling();
        child->setParentNode(nullptr);
        child->setPreviousSibling(nullptr);
        child->setNextSibling(nullptr);
        delete child;
        child = nextChild;
    }
}

void ContainerNode::appendChild(Node* newChild)
{
    assert(newChild->parentNode() == nullptr);
    assert(newChild->previousSibling() == nullptr);
    assert(newChild->nextSibling() == nullptr);
    newChild->setParentNode(this);
    if(m_lastChild == nullptr) {
        assert(m_firstChild == nullptr);
        m_firstChild = m_lastChild = newChild;
        return;
    }

    newChild->setPreviousSibling(m_lastChild);
    m_lastChild->setNextSibling(newChild);
    m_lastChild = newChild;
}

void ContainerNode::insertChild(Node* newChild, Node* nextChild)
{
    if(nextChild == nullptr) {
        appendChild(newChild);
        return;
    }

    assert(nextChild->parentNode() == this);
    assert(newChild->parentNode() == nullptr);
    assert(newChild->previousSibling() == nullptr);
    assert(newChild->nextSibling() == nullptr);

    auto previousChild = nextChild->previousSibling();
    nextChild->setPreviousSibling(newChild);
    assert(m_lastChild != previousChild);
    if(previousChild == nullptr) {
        assert(m_firstChild == nextChild);
        m_firstChild = newChild;
    } else {
        assert(m_firstChild != nextChild);
        previousChild->setNextSibling(newChild);
    }

    newChild->setParentNode(this);
    newChild->setPreviousSibling(previousChild);
    newChild->setNextSibling(nextChild);
}

void ContainerNode::removeChild(Node* child)
{
    assert(child->parentNode() == this);
    auto nextChild = child->nextSibling();
    auto previousChild = child->previousSibling();
    if(nextChild)
        nextChild->setPreviousSibling(previousChild);
    if(previousChild) {
        previousChild->setNextSibling(nextChild);
    }

    if(m_firstChild == child)
        m_firstChild = nextChild;
    if(m_lastChild == child) {
        m_lastChild = previousChild;
    }

    child->setParentNode(nullptr);
    child->setPreviousSibling(nullptr);
    child->setNextSibling(nullptr);
}

void ContainerNode::reparentChildren(ContainerNode* newParent)
{
    while(auto child = firstChild()) {
        child->reparent(newParent);
    }
}

void ContainerNode::cloneChildren(ContainerNode* newParent)
{
    auto child = m_firstChild;
    while(child) {
        newParent->appendChild(child->cloneNode(true));
        child = child->nextSibling();
    }
}

std::string ContainerNode::textFromChildren() const
{
    std::string content;
    auto child = m_firstChild;
    while(child) {
        if(auto node = to<TextNode>(child))
            content += node->data();
        child = child->nextSibling();
    }

    return content;
}

void ContainerNode::buildChildrenBox(Counters& counters, SelectorFilter& selectorFilter, Box* parent)
{
    auto child = m_firstChild;
    while(child) {
        child->buildBox(counters, selectorFilter, parent);
        child = child->nextSibling();
    }
}

void ContainerNode::finishParsingDocument()
{
    auto child = m_firstChild;
    while(child) {
        child->finishParsingDocument();
        child = child->nextSibling();
    }
}

Element::Element(Document* document, const GlobalString& namespaceURI, const GlobalString& tagName)
    : ContainerNode(document)
    , m_namespaceURI(namespaceURI)
    , m_tagName(tagName)
    , m_classNames(document->heap())
    , m_attributes(document->heap())
{
}

const HeapString& Element::lang() const
{
    return getAttribute(langAttr);
}

const Attribute* Element::findAttribute(const GlobalString& name) const
{
    for(const auto& attribute : m_attributes) {
        if(name == attribute.name()) {
            return &attribute;
        }
    }

    return nullptr;
}

const Attribute* Element::findAttributePossiblyIgnoringCase(const GlobalString& name) const
{
    if(m_isCaseSensitive)
        return findAttribute(name);
    for(const auto& attribute : m_attributes) {
        if(equalsIgnoringCase(name, attribute.name())) {
            return &attribute;
        }
    }

    return nullptr;
}

bool Element::hasAttribute(const GlobalString& name) const
{
    for(const auto& attribute : m_attributes) {
        if(name == attribute.name()) {
            return true;
        }
    }

    return false;
}

const HeapString& Element::getAttribute(const GlobalString& name) const
{
    for(const auto& attribute : m_attributes) {
        if(name == attribute.name()) {
            return attribute.value();
        }
    }

    return emptyGlo;
}

const HeapString& Element::resolveAttr(const CSSAttrValue& attr) const
{
    auto attribute = findAttributePossiblyIgnoringCase(attr.name());
    if(attribute == nullptr)
        return attr.fallback();
    return attribute->value();
}

Url Element::getUrlAttribute(const GlobalString& name) const
{
    if(auto attribute = findAttribute(name))
        return document()->completeUrl(attribute->value());
    return Url();
}

void Element::parseAttribute(const GlobalString& name, const HeapString& value)
{
    if(name == idAttr) {
        if(!m_id.empty())
            document()->removeElementById(m_id, this);
        if(!value.empty()) {
            document()->addElementById(value, this);
        }

        m_id = value;
    } else if(name == classAttr) {
        m_classNames.clear();

        size_t begin = 0;
        while(true) {
            while(begin < value.size() && isSpace(value[begin]))
                ++begin;
            if(begin >= value.size())
                break;
            size_t end = begin + 1;
            while(end < value.size() && !isSpace(value[end]))
                ++end;
            m_classNames.push_front(value.substring(begin, end - begin));
            begin = end + 1;
        }
    }
}

void Element::setAttributes(const AttributeList& attributes)
{
    assert(m_attributes.empty());
    for(const auto& attribute : attributes) {
        setAttribute(attribute);
    }
}

void Element::setAttribute(const Attribute& attribute)
{
    setAttribute(attribute.name(), attribute.value());
}

void Element::setAttribute(const GlobalString& name, const HeapString& value)
{
    parseAttribute(name, value);
    for(auto& attribute : m_attributes) {
        if(name == attribute.name()) {
            attribute.setValue(value);
            return;
        }
    }

    m_attributes.emplace_front(name, value);
}

void Element::removeAttribute(const GlobalString& name)
{
    parseAttribute(name, emptyGlo);
    m_attributes.remove_if([&name](const auto& attribute) {
        return name == attribute.name();
    });
}

void Element::addAttributeStyle(std::string& output, std::string_view name, std::string_view value)
{
    if(value.empty())
        return;
    for(auto cc : value) {
        if(cc == ':' || cc == ';') {
            return;
        }
    }

    output += name;
    output += ':';
    output += value;
    output += ';';
}

void Element::addAttributeStyle(std::string& output, const char* name, const char* value)
{
    output += name;
    output += ':';
    output += value;
    output += ';';
}

CSSPropertyList Element::inlineStyle()
{
    const auto& value = getAttribute(styleAttr);
    if(value.empty())
        return CSSPropertyList();
    CSSParserContext context(CSSStyleOrigin::Inline, document()->baseUrl());
    context.setAllowUnitlessLengths(isSVGElement());
    CSSParser parser(context, document()->heap());
    return parser.parseStyle(value);
}

CSSPropertyList Element::presentationAttributeStyle()
{
    std::string output;
    for(const auto& attribute : attributes())
        collectAttributeStyle(output, attribute.name(), attribute.value());
    collectAdditionalAttributeStyle(output);

    if(output.empty())
        return CSSPropertyList();
    CSSParserContext context(CSSStyleOrigin::PresentationAttribute, document()->baseUrl());
    context.setAllowUnitlessLengths(isSVGElement());
    CSSParser parser(context, document()->heap());
    return parser.parseStyle(output);
}

Element* Element::parentElement() const
{
    return to<Element>(parentNode());
}

Element* Element::firstChildElement() const
{
    for(auto child = firstChild(); child; child = child->nextSibling()) {
        if(auto element = to<Element>(child)) {
            return element;
        }
    }

    return nullptr;
}

Element* Element::lastChildElement() const
{
    for(auto child = lastChild(); child; child = child->previousSibling()) {
        if(auto element = to<Element>(child)) {
            return element;
        }
    }

    return nullptr;
}

Element* Element::previousSiblingElement() const
{
    for(auto sibling = previousSibling(); sibling; sibling = sibling->previousSibling()) {
        if(auto element = to<Element>(sibling)) {
            return element;
        }
    }

    return nullptr;
}

Element* Element::nextSiblingElement() const
{
    for(auto sibling = nextSibling(); sibling; sibling = sibling->nextSibling()) {
        if(auto element = to<Element>(sibling)) {
            return element;
        }
    }

    return nullptr;
}

Node* Element::cloneNode(bool deep)
{
    auto newElement = document()->createElement(m_namespaceURI, m_tagName);
    newElement->setIsCaseSensitive(m_isCaseSensitive);
    newElement->setAttributes(m_attributes);
    if(deep) { cloneChildren(newElement); }
    return newElement;
}

Box* Element::createBox(const RefPtr<BoxStyle>& style)
{
    return Box::create(this, style);
}

static std::string buildBookmarkTitle(const Counters& counters, const Element* element, const CSSValue* label)
{
    if(label == nullptr)
        return element->textContent();
    std::string title;
    for(const auto& value : to<CSSListValue>(*label)) {
        if(auto string = to<CSSStringValue>(value)) {
            title += string->value();
        } else if(auto attr = to<CSSAttrValue>(value)) {
            title += element->resolveAttr(*attr);
        } else if(auto counter = to<CSSCounterValue>(value)) {
            title += counters.counterText(counter->identifier(), counter->listStyle(), counter->separator());
        } else {
            assert(value->id() == CSSValueID::Text);
            title += element->textContent();
        }
    }

    return title;
}

void Element::buildBookmark(const Counters& counters, const BoxStyle* style)
{
    const auto level = style->bookmarkLevel();
    if(level == 0)
        return;
    auto title = buildBookmarkTitle(counters, this, style->get(CSSPropertyID::BookmarkLabel));
    document()->addBookmark(this, heap()->createString(collapseSpaces(title)), level, style->isBookmarkOpen());
}

void Element::buildElementChildrenBox(Counters& counters, SelectorFilter& selectorFilter, Box* box)
{
    if(m_hasElementChildren)
        selectorFilter.push(this);
    buildChildrenBox(counters, selectorFilter, box);
    if(m_hasElementChildren) {
        selectorFilter.pop();
    }
}

void Element::buildBox(Counters& counters, SelectorFilter& selectorFilter, Box* parent)
{
    auto style = document()->styleForElement(this, selectorFilter, parent->style());
    if(style == nullptr)
        return;
    auto box = createBox(style);
    if(box == nullptr)
        return;
    parent->addChild(box);
    buildBookmark(counters, box->style());
    buildElementChildrenBox(counters, selectorFilter, box);
}

void Element::finishParsingDocument()
{
    if(m_tagName == aTag && (m_namespaceURI == xhtmlNs || m_namespaceURI == svgNs)) {
        const auto& baseUrl = document()->baseUrl();
        auto completeUrl = getUrlAttribute(hrefAttr);
        auto fragmentName = completeUrl.fragment();
        if(!fragmentName.empty() && equalsIgnoringFragment(completeUrl, baseUrl)) {
            auto element = document()->getElementById(fragmentName.substr(1));
            if(element) {
                element->setIsLinkDestination(true);
                setIsLinkSource(true);
            }
        } else {
            setIsLinkSource(completeUrl.isValid());
        }
    }

    for(auto child = firstChild(); child; child = child->nextSibling()) {
        if(child->isElementNode()) {
            m_hasElementChildren = true;
            break;
        }
    }

    ContainerNode::finishParsingDocument();
}

static Url resolveBaseUrl(std::string_view input)
{
    stripLeadingSpaces(input);
    if(!startswith(input, "data:", CaseMode::Ignore)) {
        auto baseUrl = ResourceLoader::completeUrl(input);
        if(baseUrl.isValid() && baseUrl.isHierarchical()) {
            return baseUrl;
        }
    }

    return aboutBlankUrl();
}

Document::Document(Book* book, std::string_view baseUrl)
    : ContainerNode(this)
    , m_book(book)
    , m_baseUrl(resolveBaseUrl(baseUrl))
    , m_pages(book->heap())
    , m_idCache(book->heap())
    , m_localeCache(book->heap())
    , m_resourceCache(book->heap())
    , m_fontCache(book->heap())
    , m_runningStyles(book->heap())
    , m_bookmarks(book->heap())
    , m_styleSheet(this)
{
}

Document::~Document() = default;

bool Document::isRootDocument() const
{
    return this == m_book->document();
}

ResourceFetcher* Document::customResourceFetcher() const
{
    return m_book->customResourceFetcher();
}

Heap* Document::heap() const
{
    return m_book->heap();
}

bool Document::shouldSetTitle() const
{
    return m_book->title().isNull() && isRootDocument();
}

void Document::setTitle(std::string_view title)
{
    m_book->setTitle(collapseSpaces(title));
}

void Document::setMetadata(std::string_view name, std::string_view content)
{
    stripLeadingAndTrailingSpaces(content);

    if(equalsIgnoringCase(name, "author")) {
        if(m_book->author().isNull())
            m_book->setAuthor(content);
    } else if(equalsIgnoringCase(name, "description")) {
        if(m_book->subject().isNull())
            m_book->setSubject(content);
    } else if(equalsIgnoringCase(name, "keywords")) {
        if(m_book->keywords().isNull())
            m_book->setKeywords(content);
    } else if(equalsIgnoringCase(name, "generator")) {
        if(m_book->creator().isNull())
            m_book->setCreator(content);
    } else if(equalsIgnoringCase(name, "dcterms.created")) {
        if(m_book->creationDate().isNull())
            m_book->setCreationDate(content);
    } else if(equalsIgnoringCase(name, "dcterms.modified")) {
        if(m_book->modificationDate().isNull()) {
            m_book->setModificationDate(content);
        }
    }
}

Url Document::completeUrl(std::string_view input) const
{
    stripLeadingAndTrailingSpaces(input);
    if(input.empty()) {
        return Url();
    }

    auto completeUrl = m_baseUrl.complete(input);
    if(!completeUrl.isValid())
        std::cerr << "WARNING: Unable to complete URL: '" << ellipsize(input) << '\'' << std::endl;
    return completeUrl;
}

BoxView* Document::box() const
{
    return static_cast<BoxView*>(Node::box());
}

float Document::width() const
{
    return box()->layer()->overflowRight();
}

float Document::height() const
{
    return box()->layer()->overflowBottom();
}

float Document::viewportWidth() const
{
    return m_book->viewportWidth();
}

float Document::viewportHeight() const
{
    return m_book->viewportHeight();
}

bool Document::setContainerSize(float width, float height)
{
    if(width == m_containerWidth && height == m_containerHeight)
        return false;
    m_containerWidth = width;
    m_containerHeight = height;
    return true;
}

TextNode* Document::createTextNode(std::string_view value)
{
    return new (m_book->heap()) TextNode(this, m_book->heap()->createString(value));
}

Element* Document::createElement(const GlobalString& namespaceURI, const GlobalString& tagName)
{
    if(namespaceURI == xhtmlNs) {
        if(tagName == bodyTag)
            return new (m_book->heap()) HTMLBodyElement(this);
        if(tagName == fontTag)
            return new (m_book->heap()) HTMLFontElement(this);
        if(tagName == imgTag)
            return new (m_book->heap()) HTMLImageElement(this);
        if(tagName == hrTag)
            return new (m_book->heap()) HTMLHRElement(this);
        if(tagName == brTag)
            return new (m_book->heap()) HTMLBRElement(this);
        if(tagName == wbrTag)
            return new (m_book->heap()) HTMLWBRElement(this);
        if(tagName == liTag)
            return new (m_book->heap()) HTMLLIElement(this);
        if(tagName == olTag)
            return new (m_book->heap()) HTMLOLElement(this);
        if(tagName == tableTag)
            return new (m_book->heap()) HTMLTableElement(this);
        if(tagName == theadTag || tagName == tbodyTag || tagName == tfootTag)
            return new (m_book->heap()) HTMLTableSectionElement(this, tagName);
        if(tagName == trTag)
            return new (m_book->heap()) HTMLTableRowElement(this);
        if(tagName == colTag || tagName == colgroupTag)
            return new (m_book->heap()) HTMLTableColElement(this, tagName);
        if(tagName == tdTag || tagName == thTag)
            return new (m_book->heap()) HTMLTableCellElement(this, tagName);
        if(tagName == inputTag)
            return new (m_book->heap()) HTMLInputElement(this);
        if(tagName == textareaTag)
            return new (m_book->heap()) HTMLTextAreaElement(this);
        if(tagName == selectTag)
            return new (m_book->heap()) HTMLSelectElement(this);
        if(tagName == styleTag)
            return new (m_book->heap()) HTMLStyleElement(this);
        if(tagName == linkTag)
            return new (m_book->heap()) HTMLLinkElement(this);
        if(tagName == titleTag)
            return new (m_book->heap()) HTMLTitleElement(this);
        if(tagName == metaTag)
            return new (m_book->heap()) HTMLMetaElement(this);
        if(tagName == baseTag)
            return new (m_book->heap()) HTMLBaseElement(this);
        return new (m_book->heap()) HTMLElement(this, tagName);
    }

    if(namespaceURI == svgNs) {
        if(tagName == svgTag)
            return new (m_book->heap()) SVGSVGElement(this);
        if(tagName == useTag)
            return new (m_book->heap()) SVGUseElement(this);
        if(tagName == imageTag)
            return new (m_book->heap()) SVGImageElement(this);
        if(tagName == symbolTag)
            return new (m_book->heap()) SVGSymbolElement(this);
        if(tagName == aTag)
            return new (m_book->heap()) SVGAElement(this);
        if(tagName == gTag)
            return new (m_book->heap()) SVGGElement(this);
        if(tagName == defsTag)
            return new (m_book->heap()) SVGDefsElement(this);
        if(tagName == lineTag)
            return new (m_book->heap()) SVGLineElement(this);
        if(tagName == rectTag)
            return new (m_book->heap()) SVGRectElement(this);
        if(tagName == circleTag)
            return new (m_book->heap()) SVGCircleElement(this);
        if(tagName == ellipseTag)
            return new (m_book->heap()) SVGEllipseElement(this);
        if(tagName == polylineTag || tagName == polygonTag)
            return new (m_book->heap()) SVGPolyElement(this, tagName);
        if(tagName == pathTag)
            return new (m_book->heap()) SVGPathElement(this);
        if(tagName == tspanTag)
            return new (m_book->heap()) SVGTSpanElement(this);
        if(tagName == textPathTag)
            return new (m_book->heap()) SVGTextPathElement(this);
        if(tagName == textTag)
            return new (m_book->heap()) SVGTextElement(this);
        if(tagName == markerTag)
            return new (m_book->heap()) SVGMarkerElement(this);
        if(tagName == clipPathTag)
            return new (m_book->heap()) SVGClipPathElement(this);
        if(tagName == maskTag)
            return new (m_book->heap()) SVGMaskElement(this);
        if(tagName == patternTag)
            return new (m_book->heap()) SVGPatternElement(this);
        if(tagName == stopTag)
            return new (m_book->heap()) SVGStopElement(this);
        if(tagName == linearGradientTag)
            return new (m_book->heap()) SVGLinearGradientElement(this);
        if(tagName == radialGradientTag)
            return new (m_book->heap()) SVGRadialGradientElement(this);
        if(tagName == styleTag)
            return new (m_book->heap()) SVGStyleElement(this);
        if(tagName == titleTag)
            return new (m_book->heap()) SVGTitleElement(this);
        return new (m_book->heap()) SVGElement(this, tagName);
    }

    return new (m_book->heap()) Element(this, namespaceURI, tagName);
}

Element* Document::bodyElement() const
{
    auto element = to<HTMLElement>(m_rootElement);
    if(element && element->tagName() == htmlTag) {
        auto child = element->firstChild();
        while(child) {
            auto element = to<HTMLElement>(child);
            if(element && element->tagName() == bodyTag)
                return element;
            child = child->nextSibling();
        }
    }

    return nullptr;
}

BoxStyle* Document::rootStyle() const
{
    if(m_rootElement) {
        if(auto rootStyle = m_rootElement->style()) {
            return rootStyle;
        }
    }

    return style();
}

BoxStyle* Document::bodyStyle() const
{
    if(auto element = bodyElement())
        return element->style();
    return nullptr;
}

Element* Document::getElementById(std::string_view id) const
{
    auto it = m_idCache.find(id);
    if(it == m_idCache.end())
        return nullptr;
    return it->second;
}

void Document::addElementById(const HeapString& id, Element* element)
{
    assert(element && !id.empty());
    m_idCache.emplace(id, element);
}

void Document::removeElementById(const HeapString& id, Element* element)
{
    assert(element && !id.empty());
    auto range = m_idCache.equal_range(id);
    for(auto it = range.first; it != range.second; ++it) {
        if(it->second == element) {
            m_idCache.erase(it);
            break;
        }
    }
}

void Document::addRunningStyle(const GlobalString& name, RefPtr<BoxStyle> style)
{
    assert(style->position() == Position::Running);
    style->setPosition(Position::Static);
    m_runningStyles.emplace(name, std::move(style));
}

RefPtr<BoxStyle> Document::getRunningStyle(const GlobalString& name) const
{
    auto it = m_runningStyles.find(name);
    if(it == m_runningStyles.end())
        return nullptr;
    return it->second;
}

void Document::addBookmark(const Element* element, const HeapString& title, int level, bool open)
{
    const int order = m_bookmarks.size();
    m_bookmarks.emplace(element, Bookmark{title, level, open, order});
}

const Bookmark* Document::getBookmark(const Element* element) const
{
    auto it = m_bookmarks.find(element);
    if(it == m_bookmarks.end())
        return nullptr;
    return &it->second;
}

void Document::addAuthorStyleSheet(std::string_view content, const Url& baseUrl)
{
    m_styleSheet.parseStyle(content, CSSStyleOrigin::Author, baseUrl);
}

void Document::addUserStyleSheet(std::string_view content)
{
    m_styleSheet.parseStyle(content, CSSStyleOrigin::User, m_baseUrl);
}

void Document::runJavaScript(std::string_view script)
{
}

bool Document::supportsMediaFeature(const CSSMediaFeature& feature) const
{
    const auto viewportWidth = std::lround(m_book->viewportWidth());
    const auto viewportHeight = std::lround(m_book->viewportHeight());
    if(feature.id() == CSSPropertyID::Orientation) {
        const auto& orientation = to<CSSIdentValue>(*feature.value());
        if(orientation.value() == CSSValueID::Portrait)
            return viewportWidth < viewportHeight;
        assert(orientation.value() == CSSValueID::Landscape);
        return viewportWidth > viewportHeight;
    }

    const auto value = std::lround(CSSLengthResolver(this).resolveLength(*feature.value()));
    if(feature.id() == CSSPropertyID::Width)
        return viewportWidth == value;
    if(feature.id() == CSSPropertyID::MinWidth)
        return viewportWidth >= value;
    if(feature.id() == CSSPropertyID::MaxWidth) {
        return viewportWidth <= value;
    }

    if(feature.id() == CSSPropertyID::Height)
        return viewportHeight == value;
    if(feature.id() == CSSPropertyID::MinHeight)
        return viewportHeight >= value;
    assert(feature.id() == CSSPropertyID::MaxHeight);
    return viewportHeight <= value;
}

bool Document::supportsMediaFeatures(const CSSMediaFeatureList& features) const
{
    for(const auto& feature : features) {
        if(!supportsMediaFeature(feature)) {
            return false;
        }
    }

    return true;
}

bool Document::supportsMediaQuery(const CSSMediaQuery& query) const
{
    if(query.type() == CSSMediaQuery::Type::Unknown)
        return query.restrictor() == CSSMediaQuery::Restrictor::Not;
    if(query.type() == CSSMediaQuery::Type::Print && m_book->mediaType() != MediaType::Print)
        return query.restrictor() == CSSMediaQuery::Restrictor::Not;
    if(query.type() == CSSMediaQuery::Type::Screen && m_book->mediaType() != MediaType::Screen) {
        return query.restrictor() == CSSMediaQuery::Restrictor::Not;
    }

    if(supportsMediaFeatures(query.features()))
        return query.restrictor() != CSSMediaQuery::Restrictor::Not;
    return query.restrictor() == CSSMediaQuery::Restrictor::Not;
}

bool Document::supportsMediaQueries(const CSSMediaQueryList& queries) const
{
    if(queries.empty())
        return true;
    for(const auto& query : queries) {
        if(supportsMediaQuery(query)) {
            return true;
        }
    }

    return false;
}

static CaseMode caseMode(const Document* document)
{
    if(document->isXMLDocument())
        return CaseMode::Exact;
    return CaseMode::Ignore;
}

bool Document::supportsMedia(std::string_view type, std::string_view media) const
{
    if(!type.empty() && !equals(type, "text/css", caseMode(this))) {
        return false;
    }

    stripLeadingAndTrailingSpaces(media);

    if(!media.empty() && !equalsIgnoringCase(media, "all")) {
        if(equalsIgnoringCase(media, "print"))
            return supportsMediaQuery(CSSMediaQuery::onlyPrint());
        if(equalsIgnoringCase(media, "screen"))
            return supportsMediaQuery(CSSMediaQuery::onlyScreen());
        CSSParserContext context(CSSStyleOrigin::Author, m_baseUrl);
        context.setCaseInsensitiveNames(isHTMLDocument());
        CSSParser parser(context, m_book->heap());
        return supportsMediaQueries(parser.parseMediaQueries(media));
    }

    return true;
}

RefPtr<BoxStyle> Document::styleForElement(Element* element, const SelectorFilter& selectorFilter, const BoxStyle* parentStyle) const
{
    return m_styleSheet.styleForElement(element, selectorFilter, parentStyle);
}

RefPtr<BoxStyle> Document::pseudoStyleForElement(Element* element, PseudoType pseudoType, const SelectorFilter& selectorFilter, const BoxStyle* parentStyle) const
{
    return m_styleSheet.pseudoStyleForElement(element, pseudoType, selectorFilter, parentStyle);
}

RefPtr<BoxStyle> Document::styleForPage(uint32_t pageIndex) const
{
    return m_styleSheet.styleForPage(pageIndex);
}

RefPtr<BoxStyle> Document::styleForPageMargin(uint32_t pageIndex, PageMarginType marginType, const BoxStyle* pageStyle) const
{
    return m_styleSheet.styleForPageMargin(pageIndex, marginType, pageStyle);
}

std::string Document::getCounterText(int value, const GlobalString& listType)
{
    return m_styleSheet.getCounterText(value, listType);
}

std::string Document::getMarkerText(int value, const GlobalString& listType)
{
    return m_styleSheet.getMarkerText(value, listType);
}

const LocaleData* Document::getLocaleData(const GlobalString& lang)
{
    auto& locale = m_localeCache[lang];
    if(locale == nullptr)
        locale = LocaleData::create(lang);
    return locale.get();
}

RefPtr<FontData> Document::getFontData(const GlobalString& family, const FontDataDescription& description)
{
    return m_styleSheet.getFontData(family, description);
}

RefPtr<Font> Document::createFont(const FontDescription& description)
{
    auto& font = m_fontCache[description];
    if(font == nullptr)
        font = Font::create(this, description);
    return font;
}

RefPtr<TextResource> Document::fetchTextResource(const Url& url)
{
    return fetchResource<TextResource>(url);
}

RefPtr<ImageResource> Document::fetchImageResource(const Url& url)
{
    return fetchResource<ImageResource>(url);
}

RefPtr<FontResource> Document::fetchFontResource(const Url& url)
{
    return fetchResource<FontResource>(url);
}

Node* Document::cloneNode(bool deep)
{
    return nullptr;
}

Box* Document::createBox(const RefPtr<BoxStyle>& style)
{
    return new (m_book->heap()) BoxView(this, style);
}

void Document::finishParsingDocument()
{
    m_styleSheet.addUserAgentRules();
    assert(m_rootElement == nullptr);
    auto child = firstChild();
    while(child) {
        if(m_rootElement == nullptr)
            m_rootElement = to<Element>(child);
        child->finishParsingDocument();
        child = child->nextSibling();
    }
}

void Document::serialize(std::ostream& o) const
{
    o << "<?container width=\'" << m_containerWidth << "\'"
      << " height=\'" << m_containerHeight << "\'?>\n";
    box()->serialize(o, 0);
}

void Document::buildBox(Counters& counters, SelectorFilter& selectorFilter, Box* parent)
{
    auto rootStyle = BoxStyle::create(this, nullptr, PseudoType::None, Display::Block);
    rootStyle->setPosition(Position::Absolute);
    rootStyle->setFontDescription(FontDescription());
    rootStyle->setIsStackingContext(true);

    auto rootBox = createBox(rootStyle);
    counters.push();
    buildChildrenBox(counters, selectorFilter, rootBox);
    counters.pop();
    rootBox->build();
}

void Document::build()
{
    Counters counters(this, 0);
    SelectorFilter selectorFilter(nullptr);
    buildBox(counters, selectorFilter, nullptr);
}

void Document::layout(FragmentBuilder* fragmentainer)
{
    box()->layout(fragmentainer);
}

void Document::paginate()
{
    PageLayout(this).layout();
}

void Document::render(GraphicsContext& context, const Rect& rect)
{
    box()->paintLayer(context, rect);
}

void Document::renderPage(GraphicsContext& context, uint32_t pageIndex)
{
    if(pageIndex < m_pages.size()) {
        const auto& page = m_pages[pageIndex];
        box()->setCurrentPage(page.get());
        page->paintLayer(context, page->pageRect());
        box()->setCurrentPage(nullptr);
    }
}

PageSize Document::pageSizeAt(uint32_t pageIndex) const
{
    if(pageIndex < m_pages.size())
        return m_pages[pageIndex]->pageSize();
    return PageSize();
}

uint32_t Document::pageCount() const
{
    return m_pages.size();
}

Rect Document::pageContentRectAt(uint32_t pageIndex) const
{
    return Rect(0, pageIndex * m_containerHeight, m_containerWidth, m_containerHeight);
}

static std::string_view resourceKey(const Url& url)
{
    if(url.isHierarchical())
        return url.withoutFragment();
    return url.value();
}

template<typename ResourceType>
RefPtr<ResourceType> Document::fetchResource(const Url& url)
{
    if(!url.isValid())
        return nullptr;
    const auto key = resourceKey(url);
    auto it = m_resourceCache.find(key);
    if(it != m_resourceCache.end())
        return to<ResourceType>(it->second);
    auto resource = ResourceType::create(this, url);
    m_resourceCache.emplace(m_book->heap()->createString(key), resource);
    if(resource == nullptr)
        std::cerr << "WARNING: " << plutobook_get_error_message() << std::endl;
    return resource;
}

} // namespace plutobook
