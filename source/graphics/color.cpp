/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "color.h"
#include "plutogfx.h"

namespace plutobook {

const Color Color::Transparent(0x00000000);
const Color Color::Black(0xFF000000);
const Color Color::White(0xFFFFFFFF);

Color Color::lightened() const
{
    if(*this == Color::Black) {
        return Color(0xFF545454);
    }

    auto redF = red() / 255.f;
    auto greenF = green() / 255.f;
    auto blueF = blue() / 255.f;
    auto alphaF = alpha() / 255.f;

    auto value = std::max(redF, std::max(greenF, blueF));
    if(value == 0.0f)
        return Color(0x54, 0x54, 0x54, alpha());
    auto multiplier = std::min(1.0f, value + 0.33f) / value;
    return Color(redF * multiplier, greenF * multiplier, blueF * multiplier, alphaF);
}

Color Color::darkened() const
{
    if(*this == Color::White) {
        return Color(0xFFABABAB);
    }

    auto redF = red() / 255.f;
    auto greenF = green() / 255.f;
    auto blueF = blue() / 255.f;
    auto alphaF = alpha() / 255.f;

    auto value = std::max(redF, std::max(greenF, blueF));
    if(value == 0.0f)
        return Color(0, 0, 0, alpha());
    auto multiplier = std::max(0.0f, (value - 0.33f) / value);
    return Color(redF * multiplier, greenF * multiplier, blueF * multiplier, alphaF);
}

std::optional<Color> Color::fromName(std::string_view name)
{
    plutogfx_color_t color;
    if(plutogfx_color_from_name(&color, name.data(), name.length()))
        return Color(color);
    return std::nullopt;
}

} // namespace plutobook
