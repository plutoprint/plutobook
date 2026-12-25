/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "inputoutput.h"

#include <cerrno>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

using namespace plutobook;

static void setBinaryMode(FILE* file)
{
#ifdef _WIN32
    _setmode(_fileno(file), _O_BINARY);
#endif
}

bool loadInput(Book& book, const std::string& input, const std::string& userStyle)
{
    if(input != kStandardStream) {
        return book.loadUrl(input, userStyle);
    }

    setBinaryMode(stdin);

    std::string content;
    char buffer[4096];
    while(const auto length = std::fread(buffer, 1, sizeof(buffer), stdin))
        content.append(buffer, length);
    if(std::ferror(stdin)) {
        plutobook_set_error_message("Unable to read standard input: %s", std::strerror(errno));
        return false;
    }

    return book.loadHtml(content, userStyle, {}, ".");
}

StandardOutput::StandardOutput()
{
    setBinaryMode(stdout);
}

bool StandardOutput::write(const char* data, size_t length)
{
    if(std::fwrite(data, 1, length, stdout) == length)
        return true;
    plutobook_set_error_message("Unable to write standard output: %s", std::strerror(errno));
    return false;
}

bool StandardOutput::flush()
{
    if(std::fflush(stdout) == 0)
        return true;
    plutobook_set_error_message("Unable to write standard output: %s", std::strerror(errno));
    return false;
}
