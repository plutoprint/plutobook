/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_URL_H
#define PLUTOBOOK_URL_H

#include <ostream>
#include <string>
#include <string_view>

namespace plutobook {

class Url {
public:
    Url() = default;
    explicit Url(std::string_view input);

    static Url fromFilename(std::string_view filename);

    Url complete(std::string_view input) const;

    bool protocolIs(std::string_view protocol) const { return scheme() == protocol; }
    bool isHierarchical() const { return m_isHierarchical; }
    bool isValid() const { return m_isValid; }

    const std::string& value() const { return m_value; }

    std::string_view fragment() const;
    std::string_view withoutFragment() const { return slice(0, m_queryEnd); }

private:
    Url(std::string_view input, const Url* base);

    std::string_view slice(size_t begin, size_t end) const { return std::string_view(m_value).substr(begin, end - begin); }
    std::string_view scheme() const { return slice(0, m_schemeEnd); }
    std::string_view authority() const { return slice(m_schemeEnd + 1, m_authorityEnd); }
    std::string_view path() const { return slice(m_pathBegin, m_pathEnd); }
    std::string_view query() const { return slice(m_pathEnd, m_queryEnd); }

    std::string m_value;
    size_t m_schemeEnd{0};
    size_t m_authorityEnd{0};
    size_t m_pathBegin{0};
    size_t m_pathEnd{0};
    size_t m_queryEnd{0};
    bool m_isHierarchical{false};
    bool m_isValid{false};

    friend class UrlParser;
};

inline std::string_view Url::fragment() const
{
    if(m_queryEnd + 1 < m_value.length())
        return slice(m_queryEnd, m_value.length());
    return std::string_view();
}

bool isWindowsDrivePath(std::string_view input);

std::string percentDecode(std::string_view input);

inline const Url& aboutBlankUrl()
{
    static const Url url("about:blank");
    return url;
}

inline bool equalsIgnoringFragment(const Url& a, const Url& b)
{
    return a.withoutFragment() == b.withoutFragment();
}

inline std::ostream& operator<<(std::ostream& o, const Url& in) { return o << in.value(); }

inline bool operator==(const Url& a, const Url& b) { return a.value() == b.value(); }
inline bool operator==(const Url& a, std::string_view b) { return a.value() == b; }
inline bool operator==(std::string_view a, const Url& b) { return a == b.value(); }

inline bool operator<(const Url& a, const Url& b) { return a.value() < b.value(); }
inline bool operator<(const Url& a, std::string_view b) { return a.value() < b; }
inline bool operator<(std::string_view a, const Url& b) { return a < b.value(); }

} // namespace plutobook

#endif // PLUTOBOOK_URL_H
