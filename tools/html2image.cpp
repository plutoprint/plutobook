/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "commandline.h"
#include "inputoutput.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>

using namespace plutobook;

struct ImageOptions {
    std::optional<uint32_t> width;
    std::optional<uint32_t> height;
    std::optional<ImageFormat> format;
    int quality = 100;
};

static std::optional<ImageFormat> formatFromFilename(const std::string& filename)
{
    const auto extension = std::filesystem::path(filename).extension().string();
    if(equalsIgnoreCase(extension, ".png"))
        return ImageFormat::Png;
    if(equalsIgnoreCase(extension, ".jpg") || equalsIgnoreCase(extension, ".jpeg"))
        return ImageFormat::Jpeg;
    if(equalsIgnoreCase(extension, ".webp"))
        return ImageFormat::Webp;
    return std::nullopt;
}

static bool writeOutput(const Book& book, const std::string& output, const ImageOptions& options)
{
    const int width = options.width.value_or(0);
    const int height = options.height.value_or(0);
    if(output == kStandardStream) {
        StandardOutput stream;
        return book.writeToImage(stream, width, height, options.format.value_or(ImageFormat::Png), options.quality) && stream.flush();
    }

    const auto format = options.format ? options.format : formatFromFilename(output);
    if(!format) {
        plutobook_set_error_message("Unable to tell the image format of '%s', use .png, .jpg, .webp or --format", output.data());
        return false;
    }

    return book.writeToImage(output, width, height, *format, options.quality);
}

int main(int argc, char* argv[])
{
    std::string input;
    std::string output;

    uint32_t viewportWidth = 1280;
    uint32_t viewportHeight = 720;

    ImageOptions options;

    MediaType media = MediaType::Screen;
    std::string userStyle;

    const Choices<ImageFormat> formats = {
        {"png", ImageFormat::Png},
        {"jpeg", ImageFormat::Jpeg},
        {"webp", ImageFormat::Webp}
    };

    const Choices<MediaType> mediaTypes = {
        {"print", MediaType::Print},
        {"screen", MediaType::Screen}
    };

    CommandLine commandLine("html2image", "Convert HTML to a PNG, JPEG or WebP image");

    commandLine.addArgument("input", input, "HTML file or URL, or - for standard input");
    commandLine.addArgument("output", output, "Image file, or - for standard output");

    commandLine.addOption("--viewport-width", viewportWidth, "Viewport width in pixels (default 1280)");
    commandLine.addOption("--viewport-height", viewportHeight, "Viewport height in pixels (default 720)");

    commandLine.addOption("--width", options.width, "Image width in pixels");
    commandLine.addOption("--height", options.height, "Image height in pixels");

    commandLine.addOption("--format", options.format, formats, "Image format, if not clear from the output name");
    commandLine.addOption("--quality", options.quality, "JPEG and WebP quality, 1 to 100 (default 100)");

    commandLine.addOption("--media", media, mediaTypes, "CSS media type");
    commandLine.addOption("--user-style", userStyle, "Extra CSS to apply");

    commandLine.parse(argc, argv);

    const PageSize viewport(viewportWidth * units::px, viewportHeight * units::px);
    Book book(viewport, PageMargins::None, media);
    if(loadInput(book, input, userStyle) && writeOutput(book, output, options)) {
        return EXIT_SUCCESS;
    }

    std::fprintf(stderr, "html2image: error: %s\n", plutobook_get_error_message());
    return EXIT_FAILURE;
}
