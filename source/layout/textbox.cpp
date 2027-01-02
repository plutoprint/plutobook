/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "textbox.h"
#include "linebox.h"
#include "globalstring.h"

namespace plutobook {

TextBox::TextBox(Node* node, const RefPtr<BoxStyle>& style)
    : Box(node, style)
{
    setIsInline(true);
}

void TextBox::appendText(std::string_view text)
{
    m_text = heap()->concatenateString(m_text, text);
}

TextBox::~TextBox()
{
    clearLines();
}

void TextBox::addLine(std::unique_ptr<TextLineBox> line)
{
    auto newLine = line.release();
    if(m_lastLine)
        m_lastLine->setNextLine(newLine);
    else
        m_firstLine = newLine;
    m_lastLine = newLine;
}

void TextBox::clearLines()
{
    auto line = m_firstLine;
    while(line) {
        auto nextLine = line->nextLine();
        delete line;
        line = nextLine;
    }

    m_firstLine = nullptr;
    m_lastLine = nullptr;
}

LineBreakBox::LineBreakBox(Node* node, const RefPtr<BoxStyle>& style)
    : TextBox(node, style)
{
    setText(newLineGlo);
}

WordBreakBox::WordBreakBox(Node* node, const RefPtr<BoxStyle>& style)
    : TextBox(node, style)
{
}

} // namespace plutobook
