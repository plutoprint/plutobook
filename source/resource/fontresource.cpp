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

#include <unicode/uchar.h>

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <set>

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

std::unique_ptr<FontResource> FontResource::create(Document* document, const Url& url)
{
    auto resource = ResourceLoader::loadUrl(url, document->customResourceFetcher());
    if(!resource.isNull()) {
        if(auto face = createFontFace(resource.release())) {
            return document->heap()->createUnique<FontResource>(face);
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
#ifdef PLUTOGFX_HAS_BROTLI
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
    while(m_face == nullptr && !m_sources.empty()) {
        const auto& source = m_sources.front();
        if(auto face = std::get_if<plutogfx_font_face_t*>(&source)) {
            m_face = *face;
        } else if(auto resource = m_document->fetchFontResource(std::get<Url>(source))) {
            m_face = resource->face();
        }

        m_sources.pop_front();
    }

    if(m_face == nullptr) {
        return nullptr;
    }

    const auto slant = syntheticOblique ? std::tan(PLUTOGFX_DEG2RAD(description.request.slope)) : 0.f;
    const auto embolden = syntheticBold ? kSyntheticBoldStrength : 0.f;
    const auto variations = buildVariationSettings(description, m_variations);

    auto font = plutogfx_font_create(m_face, description.size, slant, embolden, variations.data(), variations.size());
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

RefPtr<SimpleFontFace> SimpleFontFace::create(Document* document, FontFeatureList features, FontVariationList variations, UnicodeRangeList ranges, FontFaceSourceList sources)
{
    return document->heap()->createRef<SimpleFontFace>(document, std::move(features), std::move(variations), std::move(ranges), std::move(sources));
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

static plutogfx_fontdb_request_t makeFontDBRequest(const FontSelectionRequest& selection)
{
    plutogfx_fontdb_request_t request;
    request.weight = selection.weight;
    request.width = selection.width;
    request.slope = selection.slope;
    return request;
}

RefPtr<SimpleFontData> FontDataCache::fontDataForFamily(const GlobalString& family, const FontDataDescription& description)
{
    std::lock_guard guard(m_mutex);
    auto [entry, inserted] = m_families[family].try_emplace(description.request);
    if(inserted) {
        const auto request = makeFontDBRequest(description.request);
        entry->second = plutogfx_fontdb_match_family(m_fontdb, std::string(family).data(), &request);
    }

    if(entry->second == nullptr)
        return nullptr;
    return createFontData(entry->second, description);
}

static plutogfx_glyph_presentation_t toGlyphPresentation(EmojiPolicy emojiPolicy)
{
    switch(emojiPolicy) {
    case EmojiPolicy::RequireText:
        return PLUTOGFX_GLYPH_PRESENTATION_TEXT;
    case EmojiPolicy::RequireEmoji:
        return PLUTOGFX_GLYPH_PRESENTATION_EMOJI;
    default:
        return PLUTOGFX_GLYPH_PRESENTATION_ANY;
    }
}

static const char* genericFamily(const FontFamilyList& families)
{
    for(const auto& family : families) {
        if(family == PLUTOBOOK_GENERIC_FONT_FAMILY_SERIF) {
            return PLUTOBOOK_GENERIC_FONT_FAMILY_SERIF;
        }

        if(family == PLUTOBOOK_GENERIC_FONT_FAMILY_SANS_SERIF) {
            return PLUTOBOOK_GENERIC_FONT_FAMILY_SANS_SERIF;
        }

        if(family == PLUTOBOOK_GENERIC_FONT_FAMILY_MONOSPACE) {
            return PLUTOBOOK_GENERIC_FONT_FAMILY_MONOSPACE;
        }
    }

    return nullptr;
}

RefPtr<SimpleFontData> FontDataCache::fontDataForCharacters(const uint16_t* characters, int length, EmojiPolicy emojiPolicy, const FontDescription& description)
{
    std::lock_guard guard(m_mutex);

    auto presentation = toGlyphPresentation(emojiPolicy);
    auto generic = genericFamily(description.families);
    auto request = makeFontDBRequest(description.data.request);

    std::string lang(description.data.lang.value());
    if(auto face = plutogfx_fontdb_match_text(m_fontdb, characters, length, generic, lang.data(), presentation, &request))
        return createFontData(face, description.data);
    return nullptr;
}

plutogfx_font_face_t* FontDataCache::matchLocal(const GlobalString& name)
{
    std::lock_guard guard(m_mutex);
    return plutogfx_fontdb_match_local(m_fontdb, std::string(name).data());
}

int FontDataCache::addFile(const char* filename)
{
    std::lock_guard guard(m_mutex);
    auto count = plutogfx_fontdb_add_file(m_fontdb, filename);
    if(count)
        m_families.clear();
    return count;
}

class FontDirScanner {
public:
    explicit FontDirScanner(plutogfx_fontdb_t* fontdb) : m_fontdb(fontdb) {}

    int addDir(const std::filesystem::path& dir);

private:
    int addFile(const std::filesystem::path& path);
    bool markVisited(const std::filesystem::path& dir);

    plutogfx_fontdb_t* m_fontdb;
    std::set<std::filesystem::path> m_visited;
};

static bool isHidden(const std::filesystem::path& path)
{
    return path.filename().native().front() == '.';
}

static bool isFontFile(const std::filesystem::path& path)
{
    auto extension = path.extension().u8string();
    std::string_view ext(reinterpret_cast<const char*>(extension.data()), extension.size());
    return equalsIgnoringCase(ext, ".ttf")
        || equalsIgnoringCase(ext, ".otf")
        || equalsIgnoringCase(ext, ".ttc")
        || equalsIgnoringCase(ext, ".otc");
}

using DirEntryList = std::vector<std::filesystem::directory_entry>;

static DirEntryList listDir(const std::filesystem::path& dir)
{
    DirEntryList entries;
    std::error_code ec;
    auto options = std::filesystem::directory_options::skip_permission_denied;
    std::filesystem::directory_iterator it(dir, options, ec);
    for(; !ec && it != std::filesystem::directory_iterator(); it.increment(ec))
        entries.push_back(*it);
    return entries;
}

int FontDirScanner::addDir(const std::filesystem::path& dir)
{
    if(!markVisited(dir))
        return 0;
    int count = 0;
    for(const auto& entry : listDir(dir)) {
        if(isHidden(entry.path()))
            continue;
        std::error_code ec;
        if(entry.is_directory(ec)) {
            count += addDir(entry.path());
        } else {
            count += addFile(entry.path());
        }
    }

    return count;
}

int FontDirScanner::addFile(const std::filesystem::path& path)
{
    if(!isFontFile(path))
        return 0;
    return plutogfx_fontdb_add_file(m_fontdb, reinterpret_cast<const char*>(path.u8string().data()));
}

bool FontDirScanner::markVisited(const std::filesystem::path& dir)
{
    std::error_code ec;
    auto real = std::filesystem::canonical(dir, ec);
    return ec ? false : m_visited.insert(real).second;
}

int FontDataCache::addDir(const char* dirname)
{
    std::lock_guard guard(m_mutex);
    FontDirScanner scanner(m_fontdb);
    auto count = scanner.addDir(reinterpret_cast<const char8_t*>(dirname));
    if(count)
        m_families.clear();
    return count;
}

bool FontDataCache::setGenericFamily(const char* generic, const char* family)
{
    std::lock_guard guard(m_mutex);
    if(!plutogfx_fontdb_set_generic_family(m_fontdb, generic, family))
        return false;
    m_families.clear();
    return true;
}

RefPtr<SimpleFontData> FontDataCache::createFontData(plutogfx_font_face_t* face, const FontDataDescription& description)
{
    auto [entry, inserted] = m_fonts.try_emplace(std::make_pair(face, description));
    if(!inserted)
        return entry->second;
    auto variations = buildVariationSettings(description, FontVariationList());
    auto font = plutogfx_font_create(face, description.size, 0.f, 0.f, variations.data(), variations.size());
    if(font == nullptr)
        return nullptr;
    entry->second = SimpleFontData::create(font, FontFeatureList());
    return entry->second;
}

FontDataCache::~FontDataCache()
{
    plutogfx_fontdb_destroy(m_fontdb);
}

static std::filesystem::path envPath(const char* name)
{
#ifdef _WIN32
    std::wstring wideName(name, name + std::strlen(name));
    const wchar_t* value = _wgetenv(wideName.data());
#else
    const char* value = std::getenv(name);
#endif
    if(value == nullptr || value[0] == 0)
        return std::filesystem::path();
    return std::filesystem::path(value);
}

using FontDirList = std::vector<std::filesystem::path>;

static void addEnvFontDir(FontDirList& dirs, const char* name, const char* subdir)
{
    auto base = envPath(name);
    if(!base.empty()) {
        dirs.push_back(base / subdir);
    }
}

#ifdef __APPLE__

static bool isFontAssetDir(const std::filesystem::path& path)
{
    return path.filename().native().starts_with("com_apple_MobileAsset_Font");
}

static void addAssetFontDirs(FontDirList& dirs, const std::filesystem::path& root)
{
    for(const auto& entry : listDir(root)) {
        if(isFontAssetDir(entry.path())) {
            dirs.push_back(entry.path());
        }
    }
}

#endif

static FontDirList systemFontDirs()
{
    FontDirList dirs;
#if defined(_WIN32)
    addEnvFontDir(dirs, "WINDIR", "Fonts");
    addEnvFontDir(dirs, "LOCALAPPDATA", "Microsoft/Windows/Fonts");
#elif defined(__APPLE__)
    dirs.push_back("/System/Library/Fonts");
    dirs.push_back("/System/Library/PrivateFrameworks/FontServices.framework/Resources/Reserved");
    addAssetFontDirs(dirs, "/System/Library/AssetsV2");
    addAssetFontDirs(dirs, "/System/Library/Assets");
    dirs.push_back("/Library/Fonts");
    addEnvFontDir(dirs, "HOME", "Library/Fonts");
#else
    dirs.push_back("/usr/share/fonts");
    dirs.push_back("/usr/local/share/fonts");
    addEnvFontDir(dirs, "HOME", ".fonts");
    addEnvFontDir(dirs, "HOME", ".local/share/fonts");
    addEnvFontDir(dirs, "XDG_DATA_HOME", "fonts");
#endif
    return dirs;
}

FontDataCache::FontDataCache()
    : m_fontdb(plutogfx_fontdb_create())
{
    FontDirScanner scanner(m_fontdb);
    for(const auto& dir : systemFontDirs()) {
        scanner.addDir(dir);
    }
}

FontDataCache* fontDataCache()
{
    static FontDataCache fontCache;
    return &fontCache;
}

std::unique_ptr<Font> Font::create(Document* document, const FontDescription& description)
{
    return document->heap()->createUnique<Font>(document, description);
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

    if(auto fontData = fontDataCache()->fontDataForCharacters(characters, length, emojiPolicy, m_description)) {
        m_fonts.push_back(fontData);
        return fontData.get();
    }

    if(emojiPolicy != EmojiPolicy::NoPreference)
        return fontDataForCharacters(characters, length, EmojiPolicy::NoPreference);
    return m_primaryFont;
}

Font::Font(Document* document, const FontDescription& description)
    : m_document(document)
    , m_description(description)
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
