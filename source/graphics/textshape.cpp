/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "textshape.h"
#include "boxstyle.h"
#include "fontresource.h"
#include "graphicscontext.h"
#include "geometry.h"
#include "localedata.h"
#include "textbreakiterator.h"
#include "writingmode.h"

#include <algorithm>

#include <unicode/uchar.h>
#include <unicode/uscript.h>
#include <hb-cplusplus.hh>
#include <cairo-ft.h>

namespace plutobook {

TextShapeRunGlyphDataList::TextShapeRunGlyphDataList(Heap* heap, size_t size)
    : m_data(new (heap) TextShapeRunGlyphData[size])
    , m_size(size)
{
}

std::unique_ptr<TextShapeRun> TextShapeRun::create(Heap* heap, const SimpleFontData* fontData, uint32_t offset, uint32_t length, float width, TextShapeRunGlyphDataList glyphs)
{
    return std::unique_ptr<TextShapeRun>(new (heap) TextShapeRun(fontData, offset, length, width, std::move(glyphs)));
}

TextShapeRun::TextShapeRun(const SimpleFontData* fontData, uint32_t offset, uint32_t length, float width, TextShapeRunGlyphDataList glyphs)
    : m_fontData(fontData)
    , m_offset(offset)
    , m_length(length)
    , m_width(width)
    , m_glyphs(std::move(glyphs))
{
}

float TextShapeRun::positionForOffset(uint32_t offset, Direction direction) const
{
    assert(offset <= m_length);
    uint32_t glyphIndex = 0;
    float position = 0;
    const auto numGlyphs = m_glyphs.size();
    if(direction == Direction::Rtl) {
        while(glyphIndex < numGlyphs && m_glyphs[glyphIndex].characterIndex > offset) {
            position += m_glyphs[glyphIndex++].advance;
        }

        if(glyphIndex == numGlyphs || m_glyphs[glyphIndex].characterIndex < offset)
            return position;
        auto characterIndex = m_glyphs[glyphIndex].characterIndex;
        while(glyphIndex < numGlyphs - 1 && characterIndex == m_glyphs[glyphIndex + 1].characterIndex) {
            position += m_glyphs[glyphIndex++].advance;
        }

        position += m_glyphs[glyphIndex].advance;
    } else {
        while(glyphIndex < numGlyphs && m_glyphs[glyphIndex].characterIndex < offset) {
            position += m_glyphs[glyphIndex].advance;
            ++glyphIndex;
        }
    }

    return position;
}

float TextShapeRun::positionForVisualOffset(uint32_t offset, Direction direction) const
{
    assert(offset < m_length);
    if(direction == Direction::Rtl)
        offset = m_length - offset - 1;
    return positionForOffset(offset, direction);
}

uint32_t TextShapeRun::offsetForPosition(float position, Direction direction) const
{
    assert(position >= 0.f && position <= m_width);
    if(position <= 0.f)
        return direction == Direction::Ltr ? 0 : m_length;
    uint32_t glyphIndex = 0;
    float currentPosition = 0.f;
    const auto numGlyphs = m_glyphs.size();
    while(glyphIndex < numGlyphs) {
        currentPosition += m_glyphs[glyphIndex].advance;

        auto characterIndex = m_glyphs[glyphIndex].characterIndex;
        while(glyphIndex < numGlyphs - 1 && characterIndex == m_glyphs[glyphIndex + 1].characterIndex) {
            currentPosition += m_glyphs[++glyphIndex].advance;
        }

        if((direction == Direction::Ltr && position < currentPosition)
            || (direction == Direction::Rtl && position <= currentPosition)) {
            return characterIndex;
        }

        ++glyphIndex;
    }

    return direction == Direction::Rtl ? 0 : m_length;
}

TextShapeRunGlyphDataRange TextShapeRun::findGlyphDataRange(uint32_t startOffset, uint32_t endOffset, Direction direction) const
{
    if(startOffset <= m_offset && m_offset + m_length <= endOffset)
        return TextShapeRunGlyphDataRange(0, m_glyphs.size());
    if(endOffset <= m_offset || m_offset + m_length <= startOffset) {
        return TextShapeRunGlyphDataRange(0, 0);
    }

    auto begin = m_glyphs.begin();
    auto end = m_glyphs.end();
    if(direction == Direction::Ltr) {
        auto first = std::partition_point(begin, end, [&](const auto& glyph) { return glyph.characterIndex + m_offset < startOffset; });
        auto last = std::partition_point(first, end, [&](const auto& glyph) { return glyph.characterIndex + m_offset < endOffset; });
        return TextShapeRunGlyphDataRange(first - begin, last - begin);
    }

    auto first = std::partition_point(begin, end, [&](const auto& glyph) { return glyph.characterIndex + m_offset >= endOffset; });
    auto last = std::partition_point(first, end, [&](const auto& glyph) { return glyph.characterIndex + m_offset >= startOffset; });
    return TextShapeRunGlyphDataRange(first - begin, last - begin);
}

static EmojiPolicy resolveEmojiPolicy(FontVariantEmoji variantEmoji, const uint16_t* characters, int length)
{
    int i = 0;
    uint32_t baseCharacter;
    U16_NEXT(characters, i, length, baseCharacter);

    if(i < length) {
        uint32_t nextCharacter;
        U16_NEXT(characters, i, length, nextCharacter);
        if(nextCharacter == kVariationSelector15Character)
            return EmojiPolicy::RequireText;
        if(nextCharacter == kVariationSelector16Character) {
            return EmojiPolicy::RequireEmoji;
        }
    }

    switch(variantEmoji) {
    case FontVariantEmoji::Normal:
        if(baseCharacter > 0xFF && u_hasBinaryProperty(baseCharacter, UCHAR_EMOJI_PRESENTATION))
            return EmojiPolicy::RequireEmoji;
        break;
    case FontVariantEmoji::Text:
        return EmojiPolicy::RequireText;
    case FontVariantEmoji::Emoji:
        if(u_hasBinaryProperty(baseCharacter, UCHAR_EMOJI))
            return EmojiPolicy::RequireEmoji;
        break;
    case FontVariantEmoji::Unicode:
        if(u_hasBinaryProperty(baseCharacter, UCHAR_EMOJI)) {
            if(u_hasBinaryProperty(baseCharacter, UCHAR_EMOJI_PRESENTATION))
                return EmojiPolicy::RequireEmoji;
            return EmojiPolicy::RequireText;
        }
    }

    return EmojiPolicy::NoPreference;
}

static const SimpleFontData* resolveFontData(const Font* font, const uint16_t* characters, int length, FontVariantEmoji variantEmoji)
{
    return font->fontDataForCharacters(characters, length, resolveEmojiPolicy(variantEmoji, characters, length));
}

static UScriptCode resolveScriptCode(UChar32 cc)
{
    UErrorCode errorCode = U_ZERO_ERROR;
    auto scriptCode = uscript_getScript(cc, &errorCode);
    assert(U_SUCCESS(errorCode));
    return scriptCode;
}

constexpr uint32_t kMaxGlyphs = 1 << 16;
constexpr uint32_t kMaxCharacters = kMaxGlyphs;

#define HB_TO_FLT(v) (static_cast<float>(v) / (1 << 16))

static hb_feature_t toHbFeature(const FontFeature& feature)
{
    hb_feature_t hbFeature;
    hbFeature.tag = feature.first.value();
    hbFeature.value = feature.second;
    hbFeature.start = 0;
    hbFeature.end = static_cast<unsigned>(-1);
    return hbFeature;
}

RefPtr<TextShape> TextShape::createForText(const UString& text, Direction direction, bool disableSpacing, const BoxStyle* style)
{
    assert(!text.isEmpty());
    const auto* font = style->font();
    const auto* locale = font->locale();
    auto fontVariantEmoji = style->fontVariantEmoji();
    auto letterSpacing = disableSpacing ? 0 : style->letterSpacing();
    auto wordSpacing = disableSpacing ? 0 : style->wordSpacing();
    auto heap = style->heap();

    thread_local std::unique_ptr<plutogfx_text_shaper_t, decltype(&plutogfx_text_shaper_destroy)>
        shaper(plutogfx_text_shaper_create(), plutogfx_text_shaper_destroy);

    std::vector<plutogfx_font_feature_t> features;
    for(const auto& feature : style->fontFeatures())
        features.push_back({feature.first.value(), feature.second});
    const auto numStyleFeatures = features.size();

    plutogfx_text_shape_options_t options;
    options.direction = direction == Direction::Ltr ? PLUTOGFX_TEXT_DIRECTION_LTR : PLUTOGFX_TEXT_DIRECTION_RTL;
    options.language = locale->lang();

    auto textBuffer = reinterpret_cast<const uint16_t*>(text.getBuffer());
    auto textLength = static_cast<uint32_t>(text.length());

    CharacterBreakIterator clusterIterator(text, locale);
    auto clusterEnd = clusterIterator.nextBreakOpportunity(0, textLength);
    auto nextFontData = resolveFontData(font, textBuffer, clusterEnd, fontVariantEmoji);
    auto nextScriptCode = resolveScriptCode(text.char32At(0));

    float totalWidth = 0.f;
    uint32_t runOffset = 0;
    TextShapeRunList textRuns(heap);
    while(runOffset < textLength) {
        auto fontData = nextFontData;
        auto scriptCode = nextScriptCode;
        if(fontData == nullptr)
            break;
        auto itemLength = clusterEnd - runOffset;
        while(clusterEnd < textLength) {
            const auto clusterStart = clusterEnd;
            const auto clusterCharacter = text.char32At(clusterStart);
            clusterEnd = clusterIterator.nextBreakOpportunity(clusterStart, textLength);

            const auto clusterLength = clusterEnd - clusterStart;
            if(!treatAsZeroWidthSpace(clusterCharacter)) {
                nextFontData = resolveFontData(font, textBuffer + clusterStart, clusterLength, fontVariantEmoji);
                nextScriptCode = resolveScriptCode(clusterCharacter);
                if(fontData != nextFontData)
                    break;
                if(nextScriptCode != USCRIPT_INHERITED && nextScriptCode != USCRIPT_COMMON) {
                    if(scriptCode == USCRIPT_INHERITED || scriptCode == USCRIPT_COMMON) {
                        scriptCode = nextScriptCode;
                    } else if(scriptCode != nextScriptCode && !uscript_hasScript(clusterCharacter, scriptCode)) {
                        break;
                    }
                }
            }

            itemLength += clusterLength;
        }

        assert(itemLength > 0);
        features.resize(numStyleFeatures);
        for(const auto& feature : fontData->features()) {
            features.push_back({feature.first.value(), feature.second});
        }

        options.script = uscript_getShortName(scriptCode);
        options.features = features.data();
        options.num_features = features.size();

        while(itemLength > 0) {
            auto runLength = std::min(itemLength, kMaxCharacters);
            if(runLength < itemLength) {
                auto runEnd = runLength + runOffset;
                U16_SET_CP_START(textBuffer, runOffset, runEnd);
                runLength = runEnd - runOffset;
            }

            int numGlyphs = 0;
            auto shapeGlyphs = plutogfx_shape_text(shaper.get(), &options, fontData->font(),
                textBuffer, textLength, runOffset, runLength, &numGlyphs);

            float runWidth = 0.f;
            TextShapeRunGlyphDataList glyphs(heap, numGlyphs);
            for(int index = 0; index < numGlyphs; ++index) {
                const auto& shapeGlyph = shapeGlyphs[index];

                auto& glyphData = glyphs[index];
                glyphData.glyphIndex = shapeGlyph.index;
                glyphData.characterIndex = shapeGlyph.cluster - runOffset;
                glyphData.xOffset = shapeGlyph.x_offset;
                glyphData.yOffset = shapeGlyph.y_offset;
                glyphData.advance = shapeGlyph.advance;

                if((letterSpacing || wordSpacing) && (index + 1 == numGlyphs || shapeGlyphs[index + 1].cluster != shapeGlyph.cluster)) {
                    auto clusterCharacter = text.charAt(shapeGlyph.cluster);
                    if(letterSpacing && !treatAsZeroWidthSpace(clusterCharacter))
                        glyphData.advance += letterSpacing;
                    if(wordSpacing && treatAsSpace(clusterCharacter)) {
                        glyphData.advance += wordSpacing;
                    }
                }

                runWidth += glyphData.advance;
            }

            auto run = TextShapeRun::create(heap, fontData, runOffset, runLength, runWidth, std::move(glyphs));
            totalWidth += runWidth;
            runOffset += runLength;
            itemLength -= runLength;
            textRuns.push_back(std::move(run));
        }
    }

    if(direction == Direction::Rtl)
        std::reverse(textRuns.begin(), textRuns.end());
    return adoptPtr(new (heap) TextShape(text, direction, totalWidth, std::move(textRuns)));
}

RefPtr<TextShape> TextShape::createForTabs(const UString& text, Direction direction, const BoxStyle* style)
{
    auto font = style->font();
    auto heap = style->heap();

    float totalWidth = 0.f;
    uint32_t startIndex = 0;
    uint32_t totalLength = text.length();

    TextShapeRunList runs(heap);
    if(auto fontData = font->primaryFont()) {
        auto tabWidth = style->tabWidth(fontData->spaceWidth());
        auto spaceGlyph = fontData->spaceGlyph();
        while(totalLength > 0) {
            auto numGlyphs = std::min(totalLength, kMaxGlyphs);
            TextShapeRunGlyphDataList glyphs(heap, numGlyphs);
            for(int index = 0; index < numGlyphs; ++index) {
                assert(text[index + startIndex] == kTabulationCharacter);
                auto& glyphData = glyphs[index];
                glyphData.glyphIndex = spaceGlyph;
                glyphData.characterIndex = direction == Direction::Ltr ? index : numGlyphs - index - 1;
                glyphData.xOffset = 0.f;
                glyphData.yOffset = 0.f;
                glyphData.advance = tabWidth;
            }

            auto run = TextShapeRun::create(heap, fontData, startIndex, numGlyphs, numGlyphs * tabWidth, std::move(glyphs));
            totalWidth += run->width();
            startIndex += numGlyphs;
            totalLength -= numGlyphs;
            runs.push_back(std::move(run));
        }
    }

    if(direction == Direction::Rtl)
        std::reverse(runs.begin(), runs.end());
    return adoptPtr(new (heap) TextShape(text, direction, totalWidth, std::move(runs)));
}

uint32_t TextShape::offsetForPosition(float position) const
{
    uint32_t currentOffset = m_direction == Direction::Ltr ? 0 : m_text.length();
    if(position <= 0.f)
        return currentOffset;
    float currentPosition = 0;
    for(const auto& run : m_runs) {
        if(m_direction == Direction::Rtl)
            currentOffset -= run->length();
        auto runPosition = position - currentPosition;
        if(runPosition >= 0.f && runPosition <= run->width())
            return currentOffset + run->offsetForPosition(runPosition, m_direction);
        if(m_direction == Direction::Ltr)
            currentOffset += run->length();
        currentPosition += run->width();
    }

    return currentOffset;
}

float TextShape::positionForOffset(uint32_t offset) const
{
    auto currentOffset = offset;
    if(m_direction == Direction::Rtl && offset < m_text.length()) {
        currentOffset = m_text.length() - offset - 1;
    }

    float position = 0;
    float currentPosition = 0;
    for(const auto& run : m_runs) {
        if(currentOffset < run->length()) {
            position = currentPosition + run->positionForVisualOffset(currentOffset, m_direction);
            break;
        }

        currentOffset -= run->length();
        currentPosition += run->width();
    }

    if(!position && offset == m_text.length())
        return m_direction == Direction::Rtl ? 0.f : m_width;
    return position;
}

TextShape::~TextShape() = default;

TextShape::TextShape(const UString& text, Direction direction, float width, TextShapeRunList runs)
    : m_text(text)
    , m_direction(direction)
    , m_width(width)
    , m_runs(std::move(runs))
{
}

UString TextShapeView::text() const
{
    if(m_startOffset == m_endOffset)
        return UString();
    return m_shape->text().tempSubStringBetween(m_startOffset, m_endOffset);
}

uint32_t TextShapeView::expansionOpportunityCount() const
{
    uint32_t count = 0;
    const auto& text = m_shape->text();
    for(auto index = m_startOffset; index < m_endOffset; ++index) {
        if(treatAsSpace(text.charAt(index))) {
            ++count;
        }
    }

    return count;
}

void TextShapeView::maxAscentAndDescent(float& maxAscent, float& maxDescent) const
{
    if(m_startOffset == m_endOffset)
        return;
    auto direction = m_shape->direction();
    for(const auto& run : m_shape->runs()) {
        auto [first, last] = run->findGlyphDataRange(m_startOffset, m_endOffset, direction);
        if(first < last) {
            maxAscent = std::max(maxAscent, run->fontData()->ascent());
            maxDescent = std::max(maxDescent, run->fontData()->descent());
        }
    }
}

float TextShapeView::width(float expansion) const
{
    if(m_startOffset == m_endOffset)
        return 0.f;
    float width = 0.f;
    if(m_startOffset == 0 && m_endOffset == m_shape->length()) {
        width += m_shape->width();
    } else {
        auto direction = m_shape->direction();
        for(const auto& run : m_shape->runs()) {
            const auto& glyphs = run->glyphs();
            auto [first, last] = run->findGlyphDataRange(m_startOffset, m_endOffset, direction);
            for(auto glyphIndex = first; glyphIndex < last; ++glyphIndex) {
                width += glyphs[glyphIndex].advance;
            }
        }
    }

    if(expansion)
        width += expansion * expansionOpportunityCount();
    return width;
}

float TextShapeView::draw(GraphicsContext& context, const Point& origin, float expansion,
    const plutogfx_stroke_data_t* stroke, const plutogfx_paint_t* paint) const
{
    if(m_startOffset == m_endOffset)
        return 0.f;
    auto direction = m_shape->direction();
    auto offset = origin;

    const auto& text = m_shape->text();

    std::vector<plutogfx_glyph_t> glyphs;
    for(const auto& run : m_shape->runs()) {
        auto [first, last] = run->findGlyphDataRange(m_startOffset, m_endOffset, direction);
        if(first == last)
            continue;
        glyphs.reserve(last - first);

        const auto& runGlyphs = run->glyphs();
        auto textEnd = run->offset() + run->length();
        if(direction == Direction::Ltr && last < runGlyphs.size())
            textEnd = runGlyphs[last].characterIndex + run->offset();
        if(direction == Direction::Rtl && first > 0) {
            textEnd = runGlyphs[first - 1].characterIndex + run->offset();
        }

        for(auto glyphIndex = first; glyphIndex < last; ++glyphIndex) {
            const auto& glyph = runGlyphs[glyphIndex];
            auto characterIndex = glyph.characterIndex + run->offset();
            glyphs.push_back({glyph.glyphIndex, characterIndex, offset.x + glyph.xOffset, offset.y + glyph.yOffset});

            offset.x += glyph.advance;
            if(expansion && treatAsSpace(text.charAt(characterIndex))) {
                if(glyphIndex + 1 == runGlyphs.size() || runGlyphs[glyphIndex + 1].characterIndex != glyph.characterIndex) {
                    offset.x += expansion;
                }
            }
        }

        plutogfx_glyph_run_t glyphRun;
        glyphRun.font = run->fontData()->font();
        glyphRun.text = reinterpret_cast<const uint16_t*>(text.getBuffer());
        glyphRun.text_length = textEnd;
        glyphRun.glyphs = glyphs.data();
        glyphRun.num_glyphs = glyphs.size();
        plutogfx_canvas_draw_glyphs(context.canvas(), &glyphRun, stroke, paint);
    }

    return offset.x - origin.x;
}

float TextShapeView::fill(GraphicsContext& context, const Point& origin, float expansion, const Paint& paint) const
{
    return draw(context, origin, expansion, nullptr, paint.get());
}

float TextShapeView::stroke(GraphicsContext& context, const Point& origin, float expansion, const StrokeData& strokeData, const Paint& paint) const
{
    return draw(context, origin, expansion, strokeData.get(), paint.get());
}

void TextShapeView::serialize(std::ostream& o) const
{
    if(m_startOffset == m_endOffset)
        return;
    const auto& text = m_shape->text();
    auto offset = m_startOffset;
    while(offset < m_endOffset) {
        uint32_t ch;
        U16_NEXT(text, offset, m_endOffset, ch);
        if(ch == '&') {
            o << "&amp;";
        } else if(ch == '<') {
            o << "&lt;";
        } else if(ch == '>') {
            o << "&gt;";
        } else if(ch == '"') {
            o << "&quot;";
        } else if(ch == '\'') {
            o << "&apos;";
        } else if(ch >= 32 && ch < 127) {
            o << static_cast<char>(ch);
        } else {
            auto f = o.flags();
            o << "&#x" << std::hex << std::uppercase << ch << ';';
            o.flags(f);
        }
    }
}

} // namespace plutobook
