/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_TYPECAST_H
#define PLUTOBOOK_TYPECAST_H

#include <cassert>

namespace plutobook {

template<typename T>
struct is_a {
    template<typename U>
    static bool check(const U& value);
};

template<typename T, typename U>
inline bool is(U& value) {
    return is_a<T>::check(value);
}

template<typename T, typename U>
inline bool is(const U& value) {
    return is_a<T>::check(value);
}

template<typename T, typename U>
inline bool is(U* value) {
    return value && is_a<T>::check(*value);
}

template<typename T, typename U>
inline bool is(const U* value) {
    return value && is_a<T>::check(*value);
}

template<typename T, typename U>
inline T& to(U& value) {
    assert(is<T>(value));
    return static_cast<T&>(value);
}

template<typename T, typename U>
inline const T& to(const U& value) {
    assert(is<T>(value));
    return static_cast<const T&>(value);
}

template<typename T, typename U>
inline T* to(U* value) {
    if(!is<T>(value))
        return nullptr;
    return static_cast<T*>(value);
}

template<typename T, typename U>
inline const T* to(const U* value) {
    if(!is<T>(value))
        return nullptr;
    return static_cast<const T*>(value);
}

} // namespace plutobook

#endif // PLUTOBOOK_TYPECAST_H
