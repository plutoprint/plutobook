/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_TEXTBOX_H
#define PLUTOBOOK_TEXTBOX_H

#include "box.h"

namespace plutobook {

class TextLineBox;

class TextBox : public Box {
public:
    TextBox(Node* node, const RefPtr<BoxStyle>& style);
    ~TextBox() override;

    bool isTextBox() const final { return true; }

    const HeapString& text() const { return m_text; }
    void setText(const HeapString& text) { m_text = text; }
    void appendText(std::string_view text);

    TextLineBox* firstLine() const { return m_firstLine; }
    TextLineBox* lastLine() const { return m_lastLine; }

    void addLine(std::unique_ptr<TextLineBox> line);
    void clearLines();

    const char* name() const override { return "TextBox"; }

private:
    HeapString m_text;
    TextLineBox* m_firstLine{nullptr};
    TextLineBox* m_lastLine{nullptr};
};

template<>
struct is_a<TextBox> {
    static bool check(const Box& box) { return box.isTextBox(); }
};

class LineBreakBox final : public TextBox {
public:
    LineBreakBox(Node* node, const RefPtr<BoxStyle>& style);

    bool isLineBreakBox() const final { return true; }

    const char* name() const final { return "LineBreakBox"; }
};

template<>
struct is_a<LineBreakBox> {
    static bool check(const Box& box) { return box.isLineBreakBox(); }
};

class WordBreakBox final : public TextBox {
public:
    WordBreakBox(Node* node, const RefPtr<BoxStyle>& style);

    bool isWordBreakBox() const final { return true; }

    const char* name() const final { return "WordBreakBox"; }
};

template<>
struct is_a<WordBreakBox> {
    static bool check(const Box& box) { return box.isWordBreakBox(); }
};

} // namespace plutobook

#endif // PLUTOBOOK_TEXTBOX_H
