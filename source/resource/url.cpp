/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "url.h"
#include "stringutils.h"

#include <unicode/bytestream.h>
#include <unicode/idna.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <memory>

namespace plutobook {

// This parser follows the URL Standard (https://url.spec.whatwg.org). Each parse
// function covers the parser state or host algorithm of the same name.

enum PercentEncodeSet : uint8_t {
    ControlSet = 1 << 0,
    FragmentSet = 1 << 1,
    QuerySet = 1 << 2,
    SpecialQuerySet = 1 << 3,
    PathSet = 1 << 4,
    UserInfoSet = 1 << 5,
    FilenameSet = 1 << 6
};

constexpr std::array<uint8_t, 256> createPercentEncodeTable()
{
    std::array<uint8_t, 256> table{};

    for(int cc = 0; cc < 256; ++cc) {
        if(cc < 0x20 || cc > 0x7E) {
            table[cc] = 0xFF;
        }
    }

    auto add = [&table](std::string_view characters, uint8_t sets) {
        for(uint8_t cc : characters) {
            table[cc] |= sets;
        }
    };

    add(" \"<>", FragmentSet | QuerySet | SpecialQuerySet | PathSet | UserInfoSet | FilenameSet);
    add("`", FragmentSet | PathSet | UserInfoSet | FilenameSet);
    add("#", QuerySet | SpecialQuerySet | PathSet | UserInfoSet | FilenameSet);
    add("'", SpecialQuerySet);
    add("?^{}", PathSet | UserInfoSet | FilenameSet);
    add("/:;=@[\\]|", UserInfoSet);
    add("%", FilenameSet);
    return table;
}

constexpr auto kPercentEncodeTable = createPercentEncodeTable();

static void appendPercentEncoded(std::string& output, std::string_view input, PercentEncodeSet set)
{
    constexpr char hexdigits[] = "0123456789ABCDEF";
    size_t begin = 0;
    for(size_t i = 0; i < input.length(); ++i) {
        const uint8_t cc = input[i];
        if(kPercentEncodeTable[cc] & set) {
            output += input.substr(begin, i - begin);
            output += '%';
            output += hexdigits[cc >> 4];
            output += hexdigits[cc & 0xF];
            begin = i + 1;
        }
    }

    output += input.substr(begin);
}

std::string percentDecode(std::string_view input)
{
    std::string output;
    output.reserve(input.length());
    while(!input.empty()) {
        auto cc = input.front();
        if(cc == '%' && input.length() > 2 && isHexDigit(input[1]) && isHexDigit(input[2])) {
            output.push_back(toHexByte(input[1], input[2]));
            input.remove_prefix(3);
        } else {
            output.push_back(cc);
            input.remove_prefix(1);
        }
    }

    return output;
}

static std::string toLowerAscii(std::string_view input)
{
    std::string output(input);
    for(auto& cc : output)
        cc = toLower(cc);
    return output;
}

static bool isAscii(std::string_view input)
{
    for(uint8_t cc : input) {
        if(cc > 0x7F) {
            return false;
        }
    }

    return true;
}

struct SpecialScheme {
    std::string_view name;
    unsigned defaultPort;
};

static const SpecialScheme* findSpecialScheme(std::string_view name)
{
    static constexpr SpecialScheme table[] = {
        {"file", 0},
        {"ftp", 21},
        {"http", 80},
        {"https", 443},
        {"ws", 80},
        {"wss", 443}
    };

    for(const auto& scheme : table) {
        if(scheme.name == name) {
            return &scheme;
        }
    }

    return nullptr;
}

static size_t schemeLength(std::string_view input)
{
    if(input.empty() || !isAlpha(input.front()))
        return 0;
    for(size_t i = 1; i < input.length(); ++i) {
        const auto cc = input[i];
        if(cc == ':')
            return i;
        if(!isAlnum(cc) && cc != '+' && cc != '-' && cc != '.') {
            return 0;
        }
    }

    return 0;
}

static bool isWindowsDriveLetter(std::string_view input)
{
    return input.length() == 2 && isAlpha(input[0]) && (input[1] == ':' || input[1] == '|');
}

static bool startsWithWindowsDriveLetter(std::string_view input)
{
    if(!isWindowsDriveLetter(input.substr(0, 2)))
        return false;
    return input.length() == 2 || input[2] == '/' || input[2] == '\\' || input[2] == '?' || input[2] == '#';
}

bool isWindowsDrivePath(std::string_view input)
{
    return input.length() > 2 && isAlpha(input[0]) && input[1] == ':' && (input[2] == '/' || input[2] == '\\');
}

// Counts the dots in a segment made only of "." and "%2e", and returns 0 for any other segment.
static size_t countDots(std::string_view segment)
{
    size_t count = 0;
    while(!segment.empty()) {
        if(segment.front() == '.') {
            segment.remove_prefix(1);
        } else if(startswith(segment, "%2e", CaseMode::Ignore)) {
            segment.remove_prefix(3);
        } else {
            return 0;
        }

        ++count;
    }

    return count;
}

static bool parseIPv4Number(std::string_view input, uint64_t& number)
{
    if(input.empty()) {
        return false;
    }

    unsigned radix = 10;
    if(startswith(input, "0x", CaseMode::Ignore)) {
        input.remove_prefix(2);
        radix = 16;
    } else if(input.length() > 1 && input.front() == '0') {
        input.remove_prefix(1);
        radix = 8;
    }

    constexpr uint64_t limit = 1ULL << 32;

    number = 0;
    for(auto cc : input) {
        if(!isHexDigit(cc) || toHexDigit(cc) >= radix)
            return false;
        number = number * radix + toHexDigit(cc);
        if(number > limit) {
            number = limit;
        }
    }

    return true;
}

static bool endsInNumber(std::string_view host)
{
    if(!host.empty() && host.back() == '.')
        host.remove_suffix(1);
    const auto last = host.substr(host.rfind('.') + 1);
    if(last.empty())
        return false;
    if(last.find_first_not_of("0123456789") == std::string_view::npos)
        return true;
    uint64_t number = 0;
    return parseIPv4Number(last, number);
}

static void serializeIPv4(uint64_t address, std::string& output)
{
    output += std::to_string(address >> 24);
    output += '.';
    output += std::to_string((address >> 16) & 0xFF);
    output += '.';
    output += std::to_string((address >> 8) & 0xFF);
    output += '.';
    output += std::to_string(address & 0xFF);
}

static bool parseIPv4(std::string_view input, std::string& output)
{
    if(input.back() == '.') {
        input.remove_suffix(1);
    }

    uint64_t address = 0;
    for(int bits = 32; bits > 0; bits -= 8) {
        const auto dot = input.find('.');

        uint64_t number = 0;
        if(!parseIPv4Number(input.substr(0, dot), number)) {
            return false;
        }

        // The last number fills all the bits that are left.
        if(dot == std::string_view::npos) {
            if(number >> bits)
                return false;
            serializeIPv4(address << bits | number, output);
            return true;
        }

        if(number > 255)
            return false;
        address = address << 8 | number;
        input.remove_prefix(dot + 1);
    }

    return false;
}

using IPv6Address = std::array<uint16_t, 8>;

static bool parseEmbeddedIPv4(std::string_view input, uint16_t* pieces)
{
    for(int i = 0; i < 4; ++i) {
        if(i > 0) {
            if(input.empty() || input.front() != '.')
                return false;
            input.remove_prefix(1);
        }

        size_t length = 0;
        unsigned number = 0;
        while(length < input.length() && isDigit(input[length])) {
            if(length > 0 && number == 0)
                return false;
            number = number * 10 + toHexDigit(input[length]);
            if(number > 255)
                return false;
            ++length;
        }

        if(length == 0)
            return false;
        pieces[i / 2] = pieces[i / 2] << 8 | number;
        input.remove_prefix(length);
    }

    return input.empty();
}

static void serializeIPv6(const IPv6Address& address, std::string& output)
{
    // Only the first longest run of two or more zeros is compressed.
    size_t zerosBegin = 0;
    size_t zerosLength = 1;
    for(size_t begin = 0; begin < address.size(); ++begin) {
        size_t end = begin;
        while(end < address.size() && address[end] == 0)
            ++end;
        if(end - begin > zerosLength) {
            zerosBegin = begin;
            zerosLength = end - begin;
        }
    }

    size_t index = 0;
    while(index < address.size()) {
        if(zerosLength > 1 && index == zerosBegin) {
            output += index == 0 ? "::" : ":";
            index += zerosLength;
            continue;
        }

        char buffer[4];
        const auto result = std::to_chars(buffer, buffer + sizeof(buffer), address[index], 16);
        output.append(buffer, result.ptr);
        if(++index < address.size()) {
            output += ':';
        }
    }
}

static bool parseIPv6(std::string_view input, std::string& output)
{
    IPv6Address address{};
    size_t index = 0;

    // A "::" stands for at least one zero piece.
    bool compressed = false;
    size_t compressBegin = 0;

    if(startswith(input, "::", CaseMode::Exact)) {
        input.remove_prefix(2);
        compressed = true;
        compressBegin = ++index;
    } else if(startswith(input, ":", CaseMode::Exact)) {
        return false;
    }

    while(!input.empty()) {
        if(index == address.size())
            return false;
        if(input.front() == ':') {
            if(compressed)
                return false;
            input.remove_prefix(1);
            compressed = true;
            compressBegin = ++index;
            continue;
        }

        size_t length = 0;
        unsigned piece = 0;
        while(length < 4 && length < input.length() && isHexDigit(input[length])) {
            piece = piece * 16 + toHexDigit(input[length]);
            ++length;
        }

        if(length == 0)
            return false;
        if(length < input.length() && input[length] == '.') {
            if(index > 6 || !parseEmbeddedIPv4(input, &address[index]))
                return false;
            index += 2;
            break;
        }

        address[index++] = piece;
        input.remove_prefix(length);
        if(!input.empty()) {
            if(input.front() != ':' || input.length() == 1)
                return false;
            input.remove_prefix(1);
        }
    }

    if(compressed) {
        std::rotate(address.begin() + compressBegin, address.begin() + index, address.end());
    } else if(index < address.size()) {
        return false;
    }

    serializeIPv6(address, output);
    return true;
}

static bool domainToAscii(const std::string& domain, std::string& output)
{
    if(isAscii(domain)) {
        output = toLowerAscii(domain);
        return true;
    }

    UErrorCode status = U_ZERO_ERROR;
    static const std::unique_ptr<icu::IDNA> idna(icu::IDNA::createUTS46Instance(
        UIDNA_CHECK_BIDI | UIDNA_CHECK_CONTEXTJ | UIDNA_NONTRANSITIONAL_TO_ASCII, status));
    if(idna == nullptr) {
        return false;
    }

    // ICU always checks lengths and hyphens, but the standard allows these.
    constexpr uint32_t allowedErrors = UIDNA_ERROR_EMPTY_LABEL
        | UIDNA_ERROR_LABEL_TOO_LONG
        | UIDNA_ERROR_DOMAIN_NAME_TOO_LONG
        | UIDNA_ERROR_LEADING_HYPHEN
        | UIDNA_ERROR_TRAILING_HYPHEN
        | UIDNA_ERROR_HYPHEN_3_4;

    icu::IDNAInfo info;
    icu::StringByteSink<std::string> sink(&output);
    idna->nameToASCII_UTF8(domain, sink, info, status);
    return U_SUCCESS(status) && (info.getErrors() & ~allowedErrors) == 0;
}

static bool isForbiddenHostChar(uint8_t cc)
{
    constexpr std::string_view forbidden("\0\t\n\r #/:<>?@[\\]^|", 17);
    return forbidden.find(cc) != std::string_view::npos;
}

static bool isForbiddenDomainChar(uint8_t cc)
{
    return cc < 0x20 || cc == 0x7F || cc == '%' || isForbiddenHostChar(cc);
}

static bool parseOpaqueHost(std::string_view input, std::string& output)
{
    for(auto cc : input) {
        if(isForbiddenHostChar(cc)) {
            return false;
        }
    }

    appendPercentEncoded(output, input, ControlSet);
    return true;
}

static bool parseDomain(std::string_view input, std::string& output)
{
    std::string domain;
    if(!domainToAscii(percentDecode(input), domain) || domain.empty())
        return false;
    for(auto cc : domain) {
        if(isForbiddenDomainChar(cc)) {
            return false;
        }
    }

    if(endsInNumber(domain))
        return parseIPv4(domain, output);
    output += domain;
    return true;
}

class UrlParser {
public:
    UrlParser(std::string_view input, const Url* base, Url& url);

    bool parse();

private:
    bool parseScheme(size_t length);
    bool parseNoScheme();
    bool parseRelative();
    bool parseRelativeSlash();
    bool parseRelativePath();
    bool parseAuthority();
    bool parseHost(std::string_view host);
    bool parsePort(std::string_view port);
    bool parseFile();
    bool parseFileSlash();
    bool parseFileHost();
    bool parsePathStart();
    bool parsePath();
    bool parseOpaquePath();
    bool parseQuery();
    bool parseFragment();

    bool isFile() const { return m_url.protocolIs("file"); }
    bool isFileBase() const { return m_base && m_base->protocolIs("file"); }
    bool isSpecial() const { return m_specialScheme != nullptr; }

    bool isAt(char cc) const { return !m_input.empty() && m_input.front() == cc; }
    bool isAtSlash() const { return isAt('/') || (isSpecial() && isAt('\\')); }

    std::string_view consumeUntil(std::string_view delimiters);

    void setScheme(std::string_view scheme);
    void setAuthorityEnd();
    void copyAuthorityFromBase();
    void shortenPath();
    void endPath();

    std::string m_buffer;
    std::string_view m_input;
    const Url* m_base;
    Url& m_url;
    std::string& m_value;
    const SpecialScheme* m_specialScheme{nullptr};
};

UrlParser::UrlParser(std::string_view input, const Url* base, Url& url)
    : m_input(input)
    , m_base(base)
    , m_url(url)
    , m_value(url.m_value)
{
    auto isControlOrSpace = [](uint8_t cc) { return cc <= 0x20; };
    while(!m_input.empty() && isControlOrSpace(m_input.front()))
        m_input.remove_prefix(1);
    while(!m_input.empty() && isControlOrSpace(m_input.back())) {
        m_input.remove_suffix(1);
    }

    if(m_input.find_first_of("\t\n\r") != std::string_view::npos) {
        for(auto cc : m_input) {
            if(cc != '\t' && cc != '\n' && cc != '\r') {
                m_buffer += cc;
            }
        }

        m_input = m_buffer;
    }
}

bool UrlParser::parse()
{
    m_url.m_isHierarchical = true;
    if(auto length = schemeLength(m_input))
        return parseScheme(length);
    return parseNoScheme();
}

bool UrlParser::parseScheme(size_t length)
{
    setScheme(toLowerAscii(m_input.substr(0, length)));
    m_input.remove_prefix(length + 1);
    if(isFile())
        return parseFile();
    if(isSpecial()) {
        if(m_base && m_base->scheme() == m_url.scheme() && !startswith(m_input, "//", CaseMode::Exact))
            return parseRelative();
        return parseAuthority();
    }

    if(startswith(m_input, "//", CaseMode::Exact)) {
        m_input.remove_prefix(2);
        return parseAuthority();
    }

    setAuthorityEnd();
    if(isAt('/'))
        return parsePathStart();
    return parseOpaquePath();
}

bool UrlParser::parseNoScheme()
{
    if(m_base == nullptr)
        return false;
    if(!m_base->isHierarchical()) {
        if(!isAt('#'))
            return false;
        m_url = *m_base;
        m_value.resize(m_url.m_queryEnd);
        return parseFragment();
    }

    setScheme(m_base->scheme());
    if(isFile())
        return parseFile();
    return parseRelative();
}

bool UrlParser::parseRelative()
{
    if(isAtSlash()) {
        m_input.remove_prefix(1);
        return parseRelativeSlash();
    }

    copyAuthorityFromBase();
    return parseRelativePath();
}

bool UrlParser::parseRelativeSlash()
{
    if(isAtSlash()) {
        m_input.remove_prefix(1);
        return parseAuthority();
    }

    copyAuthorityFromBase();
    return parsePath();
}

bool UrlParser::parseRelativePath()
{
    m_value += m_base->path();
    if(m_input.empty() || isAt('#')) {
        endPath();
        m_value += m_base->query();
        return parseFragment();
    }

    if(isAt('?'))
        return parseQuery();
    if(isFile() && startsWithWindowsDriveLetter(m_input)) {
        m_value.resize(m_url.m_pathBegin);
    } else {
        shortenPath();
    }

    return parsePath();
}

bool UrlParser::parseAuthority()
{
    if(isSpecial()) {
        while(isAtSlash()) {
            m_input.remove_prefix(1);
        }
    }

    m_value += "//";

    auto host = consumeUntil(isSpecial() ? "/\\?#" : "/?#");
    const auto at = host.rfind('@');
    if(at != std::string_view::npos) {
        const auto credentials = host.substr(0, at);
        host.remove_prefix(at + 1);
        if(host.empty()) {
            return false;
        }

        const auto colon = credentials.find(':');
        const auto begin = m_value.length();
        appendPercentEncoded(m_value, credentials.substr(0, colon), UserInfoSet);
        if(colon != std::string_view::npos && colon + 1 < credentials.length()) {
            m_value += ':';
            appendPercentEncoded(m_value, credentials.substr(colon + 1), UserInfoSet);
        }

        if(m_value.length() > begin) {
            m_value += '@';
        }
    }

    std::string_view port;
    const auto colon = host.find(':', host.rfind(']') + 1);
    if(colon != std::string_view::npos) {
        port = host.substr(colon + 1);
        host = host.substr(0, colon);
        if(host.empty()) {
            return false;
        }
    }

    if(isSpecial() && host.empty())
        return false;
    if(!parseHost(host) || !parsePort(port))
        return false;
    setAuthorityEnd();
    return parsePathStart();
}

bool UrlParser::parseHost(std::string_view host)
{
    if(!host.empty() && host.front() == '[') {
        if(host.back() != ']')
            return false;
        m_value += '[';
        if(!parseIPv6(host.substr(1, host.length() - 2), m_value))
            return false;
        m_value += ']';
        return true;
    }

    if(isSpecial())
        return parseDomain(host, m_value);
    return parseOpaqueHost(host, m_value);
}

bool UrlParser::parsePort(std::string_view port)
{
    if(port.empty()) {
        return true;
    }

    unsigned number = 0;
    for(auto cc : port) {
        if(!isDigit(cc))
            return false;
        number = number * 10 + toHexDigit(cc);
        if(number > 65535) {
            return false;
        }
    }

    if(!isSpecial() || number != m_specialScheme->defaultPort) {
        m_value += ':';
        m_value += std::to_string(number);
    }

    return true;
}

bool UrlParser::parseFile()
{
    if(isAtSlash()) {
        m_input.remove_prefix(1);
        return parseFileSlash();
    }

    if(isFileBase()) {
        copyAuthorityFromBase();
        return parseRelativePath();
    }

    m_value += "//";
    setAuthorityEnd();
    return parsePath();
}

bool UrlParser::parseFileSlash()
{
    if(isAtSlash()) {
        m_input.remove_prefix(1);
        return parseFileHost();
    }

    if(isFileBase()) {
        copyAuthorityFromBase();
        if(!startsWithWindowsDriveLetter(m_input) && startsWithWindowsDriveLetter(m_base->path().substr(1))) {
            m_value += m_base->path().substr(0, 3);
        }
    } else {
        m_value += "//";
        setAuthorityEnd();
    }

    return parsePath();
}

bool UrlParser::parseFileHost()
{
    m_value += "//";
    if(startsWithWindowsDriveLetter(m_input)) {
        setAuthorityEnd();
        return parsePath();
    }

    const auto host = consumeUntil("/\\?#");
    if(!host.empty()) {
        const auto begin = m_value.length();
        if(!parseHost(host))
            return false;
        if(m_value.compare(begin, std::string::npos, "localhost") == 0) {
            m_value.resize(begin);
        }
    }

    setAuthorityEnd();
    return parsePathStart();
}

bool UrlParser::parsePathStart()
{
    if(isAtSlash()) {
        m_input.remove_prefix(1);
        return parsePath();
    }

    if(isSpecial())
        return parsePath();
    return parseQuery();
}

bool UrlParser::parsePath()
{
    while(true) {
        const auto segment = consumeUntil(isSpecial() ? "/\\?#" : "/?#");
        const auto dots = countDots(segment);
        if(dots == 2) {
            shortenPath();
        }

        if(dots == 1 || dots == 2) {
            if(!isAtSlash()) {
                m_value += '/';
            }
        } else if(isFile() && m_value.length() == m_url.m_pathBegin && isWindowsDriveLetter(segment)) {
            m_value += '/';
            m_value += segment.front();
            m_value += ':';
        } else {
            m_value += '/';
            appendPercentEncoded(m_value, segment, PathSet);
        }

        if(!isAtSlash())
            return parseQuery();
        m_input.remove_prefix(1);
    }
}

bool UrlParser::parseOpaquePath()
{
    m_url.m_isHierarchical = false;
    appendPercentEncoded(m_value, consumeUntil("?#"), ControlSet);
    if(!m_input.empty() && m_value.back() == ' ') {
        m_value.pop_back();
        m_value += "%20";
    }

    return parseQuery();
}

bool UrlParser::parseQuery()
{
    endPath();
    if(isAt('?')) {
        m_input.remove_prefix(1);
        m_value += '?';
        appendPercentEncoded(m_value, consumeUntil("#"), isSpecial() ? SpecialQuerySet : QuerySet);
    }

    return parseFragment();
}

bool UrlParser::parseFragment()
{
    m_url.m_queryEnd = m_value.length();
    if(isAt('#')) {
        m_input.remove_prefix(1);
        m_value += '#';
        appendPercentEncoded(m_value, m_input, FragmentSet);
    }

    return true;
}

std::string_view UrlParser::consumeUntil(std::string_view delimiters)
{
    const auto result = m_input.substr(0, m_input.find_first_of(delimiters));
    m_input.remove_prefix(result.length());
    return result;
}

void UrlParser::setScheme(std::string_view scheme)
{
    m_specialScheme = findSpecialScheme(scheme);
    m_value = scheme;
    m_value += ':';
    m_url.m_schemeEnd = scheme.length();
}

void UrlParser::setAuthorityEnd()
{
    m_url.m_authorityEnd = m_value.length();
    m_url.m_pathBegin = m_value.length();
}

void UrlParser::copyAuthorityFromBase()
{
    m_value += m_base->authority();
    setAuthorityEnd();
}

void UrlParser::shortenPath()
{
    const auto path = std::string_view(m_value).substr(m_url.m_pathBegin);
    if(path.empty() || (isFile() && isWindowsDriveLetter(path.substr(1))))
        return;
    m_value.resize(m_url.m_pathBegin + path.rfind('/'));
}

void UrlParser::endPath()
{
    // Without an authority, a path that starts with "//" would read back as one.
    const auto hasAuthority = m_url.m_authorityEnd > m_url.m_schemeEnd + 1;
    if(!hasAuthority && m_value.compare(m_url.m_pathBegin, 2, "//") == 0) {
        m_value.insert(m_url.m_pathBegin, "/.");
        m_url.m_pathBegin += 2;
    }

    m_url.m_pathEnd = m_value.length();
}

Url::Url(std::string_view input)
    : Url(input, nullptr)
{
}

Url::Url(std::string_view input, const Url* base)
    : m_isValid(UrlParser(input, base, *this).parse())
{
}

Url Url::fromFilename(std::string_view filename)
{
    std::string input("file://");
    if(!filename.empty() && filename.front() != '/' && filename.front() != '\\')
        input += '/';
    appendPercentEncoded(input, filename, FilenameSet);
    return Url(input);
}

Url Url::complete(std::string_view input) const
{
    if(protocolIs("file") && isWindowsDrivePath(input))
        return Url("file:///" + std::string(input));
    return Url(input, isValid() ? this : nullptr);
}

} // namespace plutobook
