/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "fontresource.h"
#include "document.h"
#include "stringutils.h"

#include "plutobook.hpp"
#include "plutogfx.h"

#ifdef PLUTOBOOK_HAS_FONTCONFIG
#include <fontconfig/fontconfig.h>
#endif
#include <unicode/uchar.h>

#include <cmath>
#include <optional>

namespace plutobook {

static plutogfx_font_face_t* createFontFace(plutobook_resource_data_t* resource)
{
    auto content = plutobook_resource_data_get_content(resource);
    auto contentLength = plutobook_resource_data_get_content_length(resource);

    auto face = plutogfx_font_face_create_from_data(content, contentLength, 0,
        (plutogfx_destroy_func_t)plutobook_resource_data_destroy, resource);
    if(face == nullptr)
        plutobook_set_error_message("%s", plutogfx_get_error_message());
    return face;
}

RefPtr<FontResource> FontResource::create(Document* document, const Url& url)
{
    auto resource = ResourceLoader::loadUrl(url, document->customResourceFetcher());
    if(!resource.isNull()) {
        if(auto face = createFontFace(resource.release())) {
            return adoptPtr(new (document->heap()) FontResource(face));
        }
    }

    plutobook_set_error_message("Unable to load font '%s': %s", ellipsize(url.value()).data(), plutobook_get_error_message());
    return nullptr;
}

bool FontResource::supportsFormat(std::string_view format)
{
    return equalsIgnoringCase(format, "opentype")
        || equalsIgnoringCase(format, "opentype-variations")
        || equalsIgnoringCase(format, "truetype")
        || equalsIgnoringCase(format, "truetype-variations")
#ifdef PLUTOBOOK_HAS_BROTLI
        || equalsIgnoringCase(format, "woff2")
        || equalsIgnoringCase(format, "woff2-variations")
#endif
        || equalsIgnoringCase(format, "woff")
        || equalsIgnoringCase(format, "woff-variations");
}

FontResource::~FontResource()
{
    plutogfx_font_face_destroy(m_face);
}

FontSelectionAlgorithm::FontSelectionAlgorithm(const FontSelectionRequest& request)
    : m_request(request)
{
}

void FontSelectionAlgorithm::addCandidate(const FontSelectionDescription& description)
{
    assert(description.weight && description.width && description.slope);

    m_weight.minimum = std::min(m_weight.minimum, description.weight.minimum);
    m_weight.maximum = std::max(m_weight.maximum, description.weight.maximum);

    m_width.minimum = std::min(m_width.minimum, description.width.minimum);
    m_width.maximum = std::max(m_width.maximum, description.width.maximum);

    m_slope.minimum = std::min(m_slope.minimum, description.slope.minimum);
    m_slope.maximum = std::max(m_slope.maximum, description.slope.maximum);
}

FontSelectionValue FontSelectionAlgorithm::widthDistance(const FontSelectionRange& width) const
{
    if(m_request.width >= width.minimum && m_request.width <= width.maximum)
        return FontSelectionValue(0);
    if(m_request.width > kNormalFontWidth) {
        if(width.minimum > m_request.width)
            return width.minimum - m_request.width;
        assert(width.maximum < m_request.width);
        auto threshold = std::max(m_request.width, m_width.maximum);
        return threshold - width.maximum;
    }

    if(width.maximum < m_request.width)
        return m_request.width - width.maximum;
    assert(width.minimum > m_request.width);
    auto threshold = std::min(m_request.width, m_width.minimum);
    return width.minimum - threshold;
}

FontSelectionValue FontSelectionAlgorithm::slopeDistance(const FontSelectionRange& slope) const
{
    if(m_request.slope >= slope.minimum && m_request.slope <= slope.maximum)
        return FontSelectionValue(0);
    if(m_request.slope >= kItalicFontSlope) {
        if(slope.minimum > m_request.slope)
            return slope.minimum - m_request.slope;
        assert(m_request.slope > slope.maximum);
        auto threshold = std::max(m_request.slope, m_slope.maximum);
        return threshold - slope.maximum;
    }

    if(m_request.slope >= FontSelectionValue(0)) {
        if(slope.maximum >= FontSelectionValue(0) && slope.maximum < m_request.slope)
            return m_request.slope - slope.maximum;
        if(slope.minimum > m_request.slope)
            return slope.minimum;
        assert(slope.maximum < FontSelectionValue(0));
        auto threshold = std::max(m_request.slope, m_slope.maximum);
        return threshold - slope.maximum;
    }

    if(m_request.slope > -kItalicFontSlope) {
        if(slope.minimum > m_request.slope && slope.minimum <= FontSelectionValue(0))
            return slope.minimum - m_request.slope;
        if(slope.maximum < m_request.slope)
            return -slope.maximum;
        assert(slope.minimum > FontSelectionValue(0));
        auto threshold = std::min(m_request.slope, m_slope.minimum);
        return slope.minimum - threshold;
    }

    if(slope.maximum < m_request.slope)
        return m_request.slope - slope.maximum;
    assert(slope.minimum > m_request.slope);
    auto threshold = std::min(m_request.slope, m_slope.minimum);
    return slope.minimum - threshold;
}

FontSelectionValue FontSelectionAlgorithm::weightDistance(const FontSelectionRange& weight) const
{
    constexpr FontSelectionValue kUpperWeightSearchThreshold = 500.f;
    constexpr FontSelectionValue kLowerWeightSearchThreshold = 400.f;
    if(m_request.weight >= weight.minimum && m_request.weight <= weight.maximum)
        return FontSelectionValue(0);
    if(m_request.weight >= kLowerWeightSearchThreshold && m_request.weight <= kUpperWeightSearchThreshold) {
        if(weight.minimum > m_request.weight && weight.minimum <= kUpperWeightSearchThreshold)
            return weight.minimum - m_request.weight;
        if(weight.maximum < m_request.weight)
            return kUpperWeightSearchThreshold - weight.maximum;
        assert(weight.minimum > kUpperWeightSearchThreshold);
        auto threshold = std::min(m_request.weight, m_weight.minimum);
        return weight.minimum - threshold;
    }

    if(m_request.weight < kLowerWeightSearchThreshold) {
        if(weight.maximum < m_request.weight)
            return m_request.weight - weight.maximum;
        assert(weight.minimum > m_request.weight);
        auto threshold = std::min(m_request.weight, m_weight.minimum);
        return weight.minimum - threshold;
    }

    assert(m_request.weight >= kUpperWeightSearchThreshold);
    if(weight.minimum > m_request.weight)
        return weight.minimum - m_request.weight;
    assert(weight.maximum < m_request.weight);
    auto threshold = std::max(m_request.weight, m_weight.maximum);
    return threshold - weight.maximum;
}

bool FontSelectionAlgorithm::isCandidateBetter(const FontSelectionDescription& currentCandidate, const FontSelectionDescription& previousCandidate) const
{
    auto widthDelta = widthDistance(currentCandidate.width) - widthDistance(previousCandidate.width);
    if(widthDelta < FontSelectionValue(0))
        return true;
    if(widthDelta > FontSelectionValue(0))
        return false;
    auto slopeDelta = slopeDistance(currentCandidate.slope) - slopeDistance(previousCandidate.slope);
    if(slopeDelta < FontSelectionValue(0))
        return true;
    if(slopeDelta > FontSelectionValue(0))
        return false;
    return weightDistance(currentCandidate.weight) < weightDistance(previousCandidate.weight);
}

static std::vector<plutogfx_font_variation_t> buildVariationSettings(const FontDataDescription& description, const FontVariationList& variations)
{
    constexpr FontTag wghtTag("wght");
    constexpr FontTag wdthTag("wdth");
    constexpr FontTag slntTag("slnt");

    std::vector<plutogfx_font_variation_t> variationSettings;
    variationSettings.push_back({wghtTag.value(), description.request.weight});
    variationSettings.push_back({wdthTag.value(), description.request.width});
    variationSettings.push_back({slntTag.value(), description.request.slope});
    for(const auto& variation : variations)
        variationSettings.push_back({variation.first.value(), variation.second});
    for(const auto& variation : description.variations) {
        variationSettings.push_back({variation.first.value(), variation.second});
    }

    return variationSettings;
}

constexpr float kSyntheticBoldStrength = 1.f / 24.f;

RefPtr<SimpleFontData> SimpleFontFace::getFontData(const FontDataDescription& description, bool syntheticBold, bool syntheticOblique)
{
    while(m_resource == nullptr && !m_sources.empty()) {
        const auto& source = m_sources.front();
        if(auto family = std::get_if<GlobalString>(&source)) {
            return fontDataCache()->fontDataForFamily(*family, description);
        }

        const auto& url = std::get<Url>(source);
        m_resource = m_document->fetchFontResource(url);
        m_sources.pop_front();
    }

    if(m_resource == nullptr) {
        return nullptr;
    }

    const auto slant = syntheticOblique ? std::tan(PLUTOGFX_DEG2RAD(description.request.slope)) : 0.f;
    const auto embolden = syntheticBold ? kSyntheticBoldStrength : 0.f;
    const auto variations = buildVariationSettings(description, m_variations);

    auto font = plutogfx_font_create(m_resource->face(), description.size, slant, embolden, variations.data(), variations.size());
    if(font == nullptr)
        return nullptr;
    return SimpleFontData::create(font, m_features);
}

bool SimpleFontFace::contains(uint32_t codepoint) const
{
    if(m_ranges.empty())
        return true;
    for(const auto& [from, to] : m_ranges) {
        if(codepoint >= from && codepoint <= to) {
            return true;
        }
    }

    return false;
}

RefPtr<FontData> SegmentedFontFace::getFontData(const FontDataDescription& description)
{
    auto [entry, inserted] = m_table.try_emplace(description);
    if(inserted) {
        const auto syntheticBold = m_description.weight.maximum < kBoldThreshold && description.request.weight >= kBoldThreshold;
        const auto syntheticOblique = m_description.slope.maximum < kItalicFontSlope && description.request.slope >= kItalicFontSlope;
        entry->second = SegmentedFontData::create(description, syntheticBold, syntheticOblique, m_faces);
    }

    return entry->second;
}

const SimpleFontData* FontData::fontDataForCharacters(const uint16_t* characters, int length, EmojiPolicy emojiPolicy) const
{
    int i = 0;
    uint32_t codepoint;
    U16_NEXT(characters, i, length, codepoint);

    if(auto fontData = fontDataForCharacter(codepoint, emojiPolicy)) {
        while(i < length) {
            U16_NEXT(characters, i, length, codepoint);
            if(!u_hasBinaryProperty(codepoint, UCHAR_DEFAULT_IGNORABLE_CODE_POINT)
                && !fontData->fontDataForCharacter(codepoint, emojiPolicy)) {
                return nullptr;
            }
        }

        return fontData;
    }

    return nullptr;
}

const SimpleFontData* SimpleFontData::fontDataForCharacter(uint32_t codepoint, EmojiPolicy emojiPolicy) const
{
    if((m_hasColor && emojiPolicy == EmojiPolicy::RequireText)
        || (!m_hasColor && emojiPolicy == EmojiPolicy::RequireEmoji)) {
        return nullptr;
    }

    if(plutogfx_font_get_glyph(m_font, codepoint))
        return this;
    return nullptr;
}

SimpleFontData::~SimpleFontData()
{
    plutogfx_font_destroy(m_font);
}

SimpleFontData::SimpleFontData(plutogfx_font_t* font, FontFeatureList features)
    : m_font(font), m_features(std::move(features))
{
    plutogfx_font_metrics_t metrics;
    plutogfx_font_get_metrics(font, &metrics);
    m_ascent = std::round(metrics.ascent);
    m_descent = std::round(metrics.descent);
    m_lineGap = std::round(metrics.line_gap);
    m_xHeight = metrics.x_height;
    m_capHeight = metrics.cap_height;
    if(auto zeroGlyph = plutogfx_font_get_glyph(font, '0'))
        m_zeroWidth = plutogfx_font_get_glyph_advance(font, zeroGlyph);
    if(auto ideogramGlyph = plutogfx_font_get_glyph(font, 0x6C34))
        m_ideogramWidth = plutogfx_font_get_glyph_advance(font, ideogramGlyph);
    m_spaceGlyph = plutogfx_font_get_glyph(font, ' ');
    if(m_spaceGlyph)
        m_spaceWidth = plutogfx_font_get_glyph_advance(font, m_spaceGlyph);
    m_hasColor = plutogfx_font_face_has_color(plutogfx_font_get_face(font));
}

SegmentedFontData::SegmentedFontData(const FontDataDescription& description, bool syntheticBold, bool syntheticOblique, const SimpleFontFaceList& faces)
    : m_description(description)
    , m_syntheticBold(syntheticBold)
    , m_syntheticOblique(syntheticOblique)
{
    for(const auto& face : faces) {
        m_segments.push_back({face});
    }
}

const SimpleFontData* SegmentedFontData::fontDataForCharacter(uint32_t codepoint, EmojiPolicy emojiPolicy) const
{
    for(auto& segment : m_segments) {
        if(!segment.face->contains(codepoint))
            continue;
        if(!segment.loaded) {
            segment.data = segment.face->getFontData(m_description, m_syntheticBold, m_syntheticOblique);
            segment.loaded = true;
        }

        if(segment.data == nullptr)
            continue;
        if(auto fontData = segment.data->fontDataForCharacter(codepoint, emojiPolicy)) {
            return fontData;
        }
    }

    return nullptr;
}

#ifdef PLUTOBOOK_HAS_FONTCONFIG

constexpr int fcWeight(FontSelectionValue weight)
{
    if(weight < FontSelectionValue(150))
        return FC_WEIGHT_THIN;
    if(weight < FontSelectionValue(250))
        return FC_WEIGHT_ULTRALIGHT;
    if(weight < FontSelectionValue(350))
        return FC_WEIGHT_LIGHT;
    if(weight < FontSelectionValue(450))
        return FC_WEIGHT_REGULAR;
    if(weight < FontSelectionValue(550))
        return FC_WEIGHT_MEDIUM;
    if(weight < FontSelectionValue(650))
        return FC_WEIGHT_SEMIBOLD;
    if(weight < FontSelectionValue(750))
        return FC_WEIGHT_BOLD;
    if(weight < FontSelectionValue(850))
        return FC_WEIGHT_EXTRABOLD;
    return FC_WEIGHT_ULTRABLACK;
}

constexpr int fcWidth(FontSelectionValue width)
{
    if(width <= kUltraCondensedFontWidth)
        return FC_WIDTH_ULTRACONDENSED;
    if(width <= kExtraCondensedFontWidth)
        return FC_WIDTH_EXTRACONDENSED;
    if(width <= kCondensedFontWidth)
        return FC_WIDTH_CONDENSED;
    if(width <= kSemiCondensedFontWidth)
        return FC_WIDTH_SEMICONDENSED;
    if(width <= kNormalFontWidth)
        return FC_WIDTH_NORMAL;
    if(width <= kSemiExpandedFontWidth)
        return FC_WIDTH_SEMIEXPANDED;
    if(width <= kExpandedFontWidth)
        return FC_WIDTH_EXPANDED;
    if(width <= kExtraExpandedFontWidth)
        return FC_WIDTH_EXTRAEXPANDED;
    return FC_WIDTH_ULTRAEXPANDED;
}

constexpr int fcSlant(FontSelectionValue slope)
{
    if(slope <= kNormalFontSlope)
        return FC_SLANT_ROMAN;
    if(slope <= kItalicFontSlope)
        return FC_SLANT_ITALIC;
    return FC_SLANT_OBLIQUE;
}

constexpr bool isGenericFamilyName(std::string_view familyName)
{
    return equalsIgnoringCase(familyName, "sans")
        || equalsIgnoringCase(familyName, "sans-serif")
        || equalsIgnoringCase(familyName, "serif")
        || equalsIgnoringCase(familyName, "monospace")
        || equalsIgnoringCase(familyName, "fantasy")
        || equalsIgnoringCase(familyName, "cursive")
        || equalsIgnoringCase(familyName, "emoji");
}

static FcPattern* createFontPattern(const FontDataDescription& description)
{
    auto pattern = FcPatternCreate();

    FcPatternAddDouble(pattern, FC_PIXEL_SIZE, description.size);
    FcPatternAddInteger(pattern, FC_WEIGHT, fcWeight(description.request.weight));
    FcPatternAddInteger(pattern, FC_WIDTH, fcWidth(description.request.width));
    FcPatternAddInteger(pattern, FC_SLANT, fcSlant(description.request.slope));
    FcPatternAddBool(pattern, FC_SCALABLE, FcTrue);
    if(!description.lang.isEmpty()) {
        std::string lang(description.lang.value());
        FcLangSet* langSet = FcLangSetCreate();
        FcLangSetAdd(langSet, (FcChar8*)(lang.data()));
        FcPatternAddLangSet(pattern, FC_LANG, langSet);
        FcLangSetDestroy(langSet);
    }

    return pattern;
}

static std::optional<FontMatch> createFontMatch(FcPattern* pattern)
{
    FcChar8* filename = nullptr;
    if(FcPatternGetString(pattern, FC_FILE, 0, &filename) != FcResultMatch) {
        return std::nullopt;
    }

    int index = 0;
    FcPatternGetInteger(pattern, FC_INDEX, 0, &index);

    FcMatrix matrix;
    FcMatrixInit(&matrix);

    int matchMatrixIndex = 0;
    FcMatrix* matchMatrix = nullptr;
    while(FcPatternGetMatrix(pattern, FC_MATRIX, matchMatrixIndex, &matchMatrix) == FcResultMatch) {
        FcMatrixMultiply(&matrix, &matrix, matchMatrix);
        ++matchMatrixIndex;
    }

    FcBool embolden = FcFalse;
    FcPatternGetBool(pattern, FC_EMBOLDEN, 0, &embolden);

    FontMatch match;
    match.filename = (const char*)(filename);
    match.index = index;
    match.slant = matrix.xy;
    match.embolden = embolden ? kSyntheticBoldStrength : 0.f;

    int matchFeatureIndex = 0;
    char* matchFeatureName = nullptr;
    while(FcPatternGetString(pattern, FC_FONT_FEATURES, matchFeatureIndex, (FcChar8**)(&matchFeatureName)) == FcResultMatch) {
        plutogfx_font_feature_t feature;
        if(plutogfx_font_feature_from_string(matchFeatureName, -1, &feature))
            match.features.emplace_front(feature.tag, feature.value);
        ++matchFeatureIndex;
    }

    int matchVariationIndex = 0;
    char* matchVariationName = nullptr;
    while(FcPatternGetString(pattern, FC_FONT_VARIATIONS, matchVariationIndex, (FcChar8**)(&matchVariationName)) == FcResultMatch) {
        plutogfx_font_variation_t variation;
        if(plutogfx_font_variation_from_string(matchVariationName, -1, &variation))
            match.variations.emplace_front(variation.tag, variation.value);
        ++matchVariationIndex;
    }

    match.features.reverse();
    match.variations.reverse();
    return match;
}

static std::optional<FontMatch> matchFontFamily(const GlobalString& family, const FontDataDescription& description)
{
    auto pattern = createFontPattern(description);

    std::string familyName(family.value());
    FcPatternAddString(pattern, FC_FAMILY, (FcChar8*)(familyName.data()));
    if(equalsIgnoringCase(familyName, "emoji")) {
        FcPatternAddBool(pattern, FC_COLOR, FcTrue);
    }

    FcConfigSubstitute(nullptr, pattern, FcMatchPattern);
    FcDefaultSubstitute(pattern);

    char* configFamilyName = nullptr;
    FcPatternGetString(pattern, FC_FAMILY, 0, (FcChar8**)(&configFamilyName));

    FcResult matchResult;
    auto matchPattern = FcFontMatch(nullptr, pattern, &matchResult);
    if(matchResult == FcResultMatch && !isGenericFamilyName(familyName)) {
        matchResult = FcResultNoMatch;
        FcValue matchValue;
        FcValueBinding matchBinding;
        int matchFamilyIndex = 0;
        while(FcPatternGetWithBinding(matchPattern, FC_FAMILY, matchFamilyIndex, &matchValue, &matchBinding) == FcResultMatch) {
            auto matchFamilyName = (const char*)(matchValue.u.s);
            if(matchBinding == FcValueBindingStrong || equalsIgnoringCase(configFamilyName, matchFamilyName) || equalsIgnoringCase(familyName, matchFamilyName)) {
                matchResult = FcResultMatch;
                break;
            }

            ++matchFamilyIndex;
        }
    }

    std::optional<FontMatch> match;
    if(matchResult == FcResultMatch)
        match = createFontMatch(matchPattern);
    FcPatternDestroy(matchPattern);
    FcPatternDestroy(pattern);
    return match;
}

static std::optional<FontMatch> matchFontCharacters(const uint16_t* characters, int length, EmojiPolicy emojiPolicy, const FontDataDescription& description)
{
    int i = 0;
    uint32_t codepoint;
    U16_NEXT(characters, i, length, codepoint);

    auto charSet = FcCharSetCreate();
    FcCharSetAddChar(charSet, codepoint);
    while(i < length) {
        U16_NEXT(characters, i, length, codepoint);
        if(!u_hasBinaryProperty(codepoint, UCHAR_DEFAULT_IGNORABLE_CODE_POINT)) {
            FcCharSetAddChar(charSet, codepoint);
        }
    }

    auto pattern = createFontPattern(description);
    FcPatternAddCharSet(pattern, FC_CHARSET, charSet);
    if(emojiPolicy == EmojiPolicy::RequireEmoji) {
        FcPatternAddBool(pattern, FC_COLOR, FcTrue);
    }

    FcConfigSubstitute(nullptr, pattern, FcMatchPattern);
    FcDefaultSubstitute(pattern);

    FcResult matchResult;
    auto matchPattern = FcFontMatch(nullptr, pattern, &matchResult);
    if(matchResult == FcResultMatch) {
        matchResult = FcResultNoMatch;
        int matchCharSetIndex = 0;
        FcCharSet* matchCharSet = nullptr;
        while(FcPatternGetCharSet(matchPattern, FC_CHARSET, matchCharSetIndex, &matchCharSet) == FcResultMatch) {
            if(FcCharSetIsSubset(charSet, matchCharSet)) {
                matchResult = FcResultMatch;
                break;
            }

            ++matchCharSetIndex;
        }
    }

    std::optional<FontMatch> match;
    if(matchResult == FcResultMatch)
        match = createFontMatch(matchPattern);
    FcPatternDestroy(matchPattern);
    FcPatternDestroy(pattern);
    FcCharSetDestroy(charSet);
    return match;
}

static bool hasFontFamily(const GlobalString& family)
{
    for(auto nameSet : { FcSetSystem, FcSetApplication }) {
        auto allFonts = FcConfigGetFonts(nullptr, nameSet);
        if(allFonts == nullptr)
            continue;
        for(int fontIndex = 0; fontIndex < allFonts->nfont; ++fontIndex) {
            auto matchPattern = allFonts->fonts[fontIndex];
            int matchFamilyIndex = 0;
            char* matchFamilyName = nullptr;
            while(FcPatternGetString(matchPattern, FC_FAMILY, matchFamilyIndex, (FcChar8**)(&matchFamilyName)) == FcResultMatch) {
                if(equalsIgnoringCase(family, matchFamilyName))
                    return true;
                ++matchFamilyIndex;
            }
        }
    }

    return false;
}

#else

static std::optional<FontMatch> matchFontFamily(const GlobalString& family, const FontDataDescription& description)
{
    return std::nullopt;
}

static std::optional<FontMatch> matchFontCharacters(const uint16_t* characters, int length, EmojiPolicy emojiPolicy, const FontDataDescription& description)
{
    return std::nullopt;
}

static bool hasFontFamily(const GlobalString& family)
{
    return false;
}

#endif // PLUTOBOOK_HAS_FONTCONFIG

RefPtr<SimpleFontData> FontDataCache::fontDataForFamily(const GlobalString& family, const FontDataDescription& description)
{
    std::lock_guard guard(m_mutex);
    auto [entry, inserted] = m_families[family].try_emplace(description);
    if(inserted) {
        if(auto match = matchFontFamily(family, description)) {
            entry->second = createFontData(*match, description);
        }
    }

    return entry->second;
}

RefPtr<SimpleFontData> FontDataCache::fontDataForCharacters(const uint16_t* characters, int length, EmojiPolicy emojiPolicy, const FontDataDescription& description)
{
    std::lock_guard guard(m_mutex);
    if(auto match = matchFontCharacters(characters, length, emojiPolicy, description))
        return createFontData(*match, description);
    return nullptr;
}

bool FontDataCache::isFamilyAvailable(const GlobalString& family)
{
    std::lock_guard guard(m_mutex);
    return hasFontFamily(family);
}

RefPtr<SimpleFontData> FontDataCache::createFontData(const FontMatch& match, const FontDataDescription& description)
{
    auto [fontEntry, fontInserted] = m_fonts.try_emplace(std::make_pair(match, description));
    if(!fontInserted)
        return fontEntry->second;
    auto [faceEntry, faceInserted] = m_faces.try_emplace(std::make_pair(match.filename, match.index));
    if(faceInserted)
        faceEntry->second = plutogfx_font_face_create_from_file(match.filename.data(), match.index);
    if(faceEntry->second == nullptr)
        return nullptr;
    auto variations = buildVariationSettings(description, match.variations);
    auto font = plutogfx_font_create(faceEntry->second, description.size, match.slant, match.embolden, variations.data(), variations.size());
    if(font == nullptr)
        return nullptr;
    fontEntry->second = SimpleFontData::create(font, match.features);
    return fontEntry->second;
}

FontDataCache::~FontDataCache()
{
    for(const auto& [key, face] : m_faces) {
        plutogfx_font_face_destroy(face);
    }
}

FontDataCache* fontDataCache()
{
    static FontDataCache fontCache;
    return &fontCache;
}

RefPtr<Font> Font::create(Document* document, const FontDescription& description)
{
    return adoptPtr(new (document->heap()) Font(document, description));
}

Heap* Font::heap() const
{
    return m_document->heap();
}

const LocaleData* Font::locale() const
{
    if(m_locale == nullptr)
        m_locale = m_document->getLocaleData(m_description.data.lang);
    return m_locale;
}

const SimpleFontData* Font::fontDataForCharacters(const uint16_t* characters, int length, EmojiPolicy emojiPolicy) const
{
    for(const auto& font : m_fonts) {
        if(auto fontData = font->fontDataForCharacters(characters, length, emojiPolicy)) {
            return fontData;
        }
    }

    if(auto fontData = fontDataCache()->fontDataForCharacters(characters, length, emojiPolicy, m_description.data)) {
        m_fonts.push_back(fontData);
        return fontData.get();
    }

    if(emojiPolicy == EmojiPolicy::RequireEmoji)
        return fontDataForCharacters(characters, length, EmojiPolicy::NoPreference);
    return m_primaryFont;
}

Font::Font(Document* document, const FontDescription& description)
    : m_document(document)
    , m_description(description)
    , m_fonts(document->heap())
{
    for(const auto& family : description.families) {
        if(auto font = document->getFontData(family, description.data)) {
            if(m_primaryFont == nullptr)
                m_primaryFont = font->fontDataForCharacter(' ', EmojiPolicy::NoPreference);
            m_fonts.push_back(std::move(font));
        }
    }

    if(m_primaryFont == nullptr) {
        static const GlobalString serif("serif");
        if(auto fontData = fontDataCache()->fontDataForFamily(serif, description.data)) {
            m_primaryFont = fontData.get();
            m_fonts.push_back(std::move(fontData));
        }
    }
}

} // namespace plutobook
