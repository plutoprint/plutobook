/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_INPUTOUTPUT_H
#define PLUTOBOOK_INPUTOUTPUT_H

#include "plutobook.hpp"

#include <string>

constexpr auto kStandardStream = "-";

bool loadInput(plutobook::Book& book, const std::string& input, const std::string& userStyle);

class StandardOutput final : public plutobook::OutputStream {
public:
    StandardOutput();

    bool write(const char* data, size_t length) final;
    bool flush();
};

#endif // PLUTOBOOK_INPUTOUTPUT_H
