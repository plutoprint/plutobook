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

using namespace plutobook;

enum class Orientation {
    Portrait,
    Landscape
};

struct PageRange {
    uint32_t start = kMinPageCount;
    uint32_t end = kMaxPageCount;
    int step = 1;
};

static bool writeOutput(const Book& book, const std::string& output, const PageRange& pages)
{
    if(output != kStandardStream)
        return book.writeToPdf(output, pages.start, pages.end, pages.step);
    StandardOutput stream;
    return book.writeToPdf(stream, pages.start, pages.end, pages.step) && stream.flush();
}

int main(int argc, char* argv[])
{
    std::string input;
    std::string output;

    PageSize size = PageSize::A4;
    std::optional<Length> width;
    std::optional<Length> height;
    std::optional<Orientation> orientation;

    Length margin = {72};
    std::optional<Length> marginTop;
    std::optional<Length> marginRight;
    std::optional<Length> marginBottom;
    std::optional<Length> marginLeft;

    MediaType media = MediaType::Print;
    std::string userStyle;
    PageRange pages;

    int imageQuality = 100;
    int compressionLevel = -1;

    std::optional<std::string> title;
    std::optional<std::string> subject;
    std::optional<std::string> author;
    std::optional<std::string> keywords;
    std::optional<std::string> creator;

    const Choices<PageSize> sizes = {
        {"a3", PageSize::A3},
        {"a4", PageSize::A4},
        {"a5", PageSize::A5},
        {"b4", PageSize::B4},
        {"b5", PageSize::B5},
        {"letter", PageSize::Letter},
        {"legal", PageSize::Legal},
        {"ledger", PageSize::Ledger}
    };

    const Choices<Orientation> orientations = {
        {"portrait", Orientation::Portrait},
        {"landscape", Orientation::Landscape}
    };

    const Choices<MediaType> mediaTypes = {
        {"print", MediaType::Print},
        {"screen", MediaType::Screen}
    };

    CommandLine commandLine("html2pdf", "Convert HTML to PDF");

    commandLine.addArgument("input", input, "HTML file or URL, or - for standard input");
    commandLine.addArgument("output", output, "PDF file, or - for standard output");

    commandLine.addOption("--size", size, sizes, "Page size");
    commandLine.addOption("--width", width, "Page width, such as 210mm");
    commandLine.addOption("--height", height, "Page height, such as 297mm");
    commandLine.addOption("--orientation", orientation, orientations, "Page orientation");

    commandLine.addOption("--margin", margin, "Margin on all sides (default 72pt)");
    commandLine.addOption("--margin-top", marginTop, "Top margin");
    commandLine.addOption("--margin-right", marginRight, "Right margin");
    commandLine.addOption("--margin-bottom", marginBottom, "Bottom margin");
    commandLine.addOption("--margin-left", marginLeft, "Left margin");

    commandLine.addOption("--media", media, mediaTypes, "CSS media type");
    commandLine.addOption("--user-style", userStyle, "Extra CSS to apply");

    commandLine.addOption("--page-start", pages.start, "First page to write");
    commandLine.addOption("--page-end", pages.end, "Last page to write");
    commandLine.addOption("--page-step", pages.step, "Page step, negative to count down");

    commandLine.addOption("--image-quality", imageQuality, "Image quality, 0 to 100 (default 100)");
    commandLine.addOption("--compression-level", compressionLevel, "Compression level, 0 to 9");

    commandLine.addOption("--title", title, "Document title");
    commandLine.addOption("--subject", subject, "Document subject");
    commandLine.addOption("--author", author, "Document author");
    commandLine.addOption("--keywords", keywords, "Document keywords");
    commandLine.addOption("--creator", creator, "Document creator");

    commandLine.parse(argc, argv);

    if(width)
        size.setWidth(width->points);
    if(height) {
        size.setHeight(height->points);
    }

    if(orientation == Orientation::Portrait) {
        size = size.portrait();
    } else if(orientation == Orientation::Landscape) {
        size = size.landscape();
    }

    const PageMargins margins(
        marginTop.value_or(margin).points,
        marginRight.value_or(margin).points,
        marginBottom.value_or(margin).points,
        marginLeft.value_or(margin).points
    );

    Book book(size, margins, media);
    book.setImageQuality(imageQuality);
    book.setCompressionLevel(compressionLevel);
    if(loadInput(book, input, userStyle)) {
        if(title) book.setTitle(*title);
        if(subject) book.setSubject(*subject);
        if(author) book.setAuthor(*author);
        if(keywords) book.setKeywords(*keywords);
        if(creator) book.setCreator(*creator);

        if(writeOutput(book, output, pages)) {
            return EXIT_SUCCESS;
        }
    }

    std::fprintf(stderr, "html2pdf: error: %s\n", plutobook_get_error_message());
    return EXIT_FAILURE;
}
