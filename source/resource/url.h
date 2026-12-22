/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_URL_H
#define PLUTOBOOK_URL_H

#include "ada.h"

namespace plutobook {

class Url {
public:
    explicit Url(bool valid);
    explicit Url(std::string_view input);

    Url complete(std::string_view input) const;

    bool protocolIs(std::string_view protocol) const;
    bool isHierarchical() const { return !m_aggregator.has_opaque_path; }
    bool isValid() const { return m_aggregator.is_valid; }

    const std::string& value() const { return m_aggregator.get_buffer(); }

    std::string_view protocol() const { return m_aggregator.get_protocol(); }
    std::string_view path() const { return m_aggregator.get_pathname(); }
    std::string_view query() const { return m_aggregator.get_search(); }
    std::string_view fragment() const { return m_aggregator.get_hash(); }

    std::string_view withoutFragment() const;

private:
    explicit Url(ada::url_aggregator aggregator);
    ada::url_aggregator m_aggregator;
};

inline Url::Url(bool valid)
{
    m_aggregator.is_valid = valid;
}

inline Url::Url(std::string_view input)
    : Url(ada::parser::parse_url(input))
{
}

inline Url::Url(ada::url_aggregator aggregator)
    : m_aggregator(std::move(aggregator))
{
}

inline Url Url::complete(std::string_view input) const
{
    const ada::url_aggregator* base = nullptr;
    if(m_aggregator.is_valid)
        base = &m_aggregator;
    return Url(ada::parser::parse_url(input, base));
}

inline bool Url::protocolIs(std::string_view protocol) const
{
    auto value = m_aggregator.get_protocol();
    if(!value.empty() && value.back() == ':')
        value.remove_suffix(1);
    return value == protocol;
}

inline std::string_view Url::withoutFragment() const
{
    const auto& components = m_aggregator.get_components();
    if(components.hash_start == ada::url_components::omitted)
        return m_aggregator.get_href();
    return m_aggregator.get_href().substr(0, components.hash_start);
}

inline const Url& invalidUrl()
{
    static const Url invalid(false);
    return invalid;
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
