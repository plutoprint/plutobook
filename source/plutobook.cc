/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "plutobook.hpp"
#include "plutogfx.h"
#include "fontresource.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

int plutobook_version(void)
{
    return PLUTOBOOK_VERSION;
}

const char* plutobook_version_string(void)
{
    return PLUTOBOOK_VERSION_STRING;
}

#ifndef PLUTOBOOK_BUILD_DATE
#define PLUTOBOOK_BUILD_DATE __DATE__ ", " __TIME__
#endif

#if defined(__clang__)
#define PLUTOBOOK_COMPILER "Clang " __clang_version__
#elif defined(__GNUC__)
#define PLUTOBOOK_COMPILER "GCC " __VERSION__
#elif defined(_MSC_VER)
#define PLUTOBOOK_COMPILER "MSVC " PLUTOBOOK_STRINGIZE(_MSC_VER)
#else
#define PLUTOBOOK_COMPILER "Unknown"
#endif

#if defined(_WIN32)
#define PLUTOBOOK_SYSTEM "Windows"
#elif defined(__APPLE__) && defined(__MACH__)
#define PLUTOBOOK_SYSTEM "Darwin"
#elif defined(__linux__)
#define PLUTOBOOK_SYSTEM "Linux"
#elif defined(__unix__)
#define PLUTOBOOK_SYSTEM "Unix"
#else
#define PLUTOBOOK_SYSTEM "Unknown"
#endif

#if defined(__x86_64__) || defined(_M_X64)
#define PLUTOBOOK_MACHINE "x86_64"
#elif defined(__i386__) || defined(_M_IX86)
#define PLUTOBOOK_MACHINE "x86"
#elif defined(__aarch64__) || defined(_M_ARM64)
#define PLUTOBOOK_MACHINE "arm64"
#elif defined(__arm__) || defined(_M_ARM)
#define PLUTOBOOK_MACHINE "arm"
#else
#define PLUTOBOOK_MACHINE "unknown"
#endif

#ifdef PLUTOGFX_HAS_BROTLI
#define PLUTOBOOK_FEAT_BROTLI "+brotli"
#else
#define PLUTOBOOK_FEAT_BROTLI "-brotli"
#endif

#ifdef PLUTOGFX_HAS_CAIRO
#define PLUTOBOOK_FEAT_CAIRO "+cairo"
#else
#define PLUTOBOOK_FEAT_CAIRO "-cairo"
#endif

#ifdef PLUTOBOOK_HAS_CURL
#define PLUTOBOOK_FEAT_CURL "+curl"
#else
#define PLUTOBOOK_FEAT_CURL "-curl"
#endif

#ifdef PLUTOGFX_HAS_WEBP
#define PLUTOBOOK_FEAT_WEBP "+webp"
#else
#define PLUTOBOOK_FEAT_WEBP "-webp"
#endif

#define PLUTOBOOK_FEATURES PLUTOBOOK_FEAT_BROTLI " " PLUTOBOOK_FEAT_CAIRO " " PLUTOBOOK_FEAT_CURL " " PLUTOBOOK_FEAT_WEBP

const char* plutobook_build_info(void)
{
    return "PlutoBook   " PLUTOBOOK_VERSION_STRING "\n"
           "----------------------------------------\n"
           "Built     : " PLUTOBOOK_BUILD_DATE     "\n"
           "Compiler  : " PLUTOBOOK_COMPILER       "\n"
           "System    : " PLUTOBOOK_SYSTEM         "\n"
           "Machine   : " PLUTOBOOK_MACHINE        "\n"
           "Features  : " PLUTOBOOK_FEATURES       "\n";
}

void plutobook_canvas_destroy(plutobook_canvas_t* canvas)
{
    if(canvas == nullptr)
        return;
    plutogfx_canvas_destroy(canvas);
}

void plutobook_canvas_translate(plutobook_canvas_t* canvas, float tx, float ty)
{
    if(canvas == nullptr)
        return;
    plutogfx_canvas_translate(canvas, tx, ty);
}

void plutobook_canvas_scale(plutobook_canvas_t* canvas, float sx, float sy)
{
    if(canvas == nullptr)
        return;
    plutogfx_canvas_scale(canvas, sx, sy);
}

void plutobook_canvas_rotate(plutobook_canvas_t* canvas, float angle)
{
    if(canvas == nullptr)
        return;
    plutogfx_canvas_rotate(canvas, angle);
}

void plutobook_canvas_transform(plutobook_canvas_t* canvas, float a, float b, float c, float d, float e, float f)
{
    if(canvas == nullptr)
        return;
    plutogfx_matrix_t matrix;
    plutogfx_matrix_init(&matrix, a, b, c, d, e, f);
    plutogfx_canvas_transform(canvas, &matrix);
}

void plutobook_canvas_set_matrix(plutobook_canvas_t* canvas, float a, float b, float c, float d, float e, float f)
{
    if(canvas == nullptr)
        return;
    plutogfx_matrix_t matrix;
    plutogfx_matrix_init(&matrix, a, b, c, d, e, f);
    plutogfx_canvas_set_matrix(canvas, &matrix);
}

void plutobook_canvas_reset_matrix(plutobook_canvas_t* canvas)
{
    if(canvas == nullptr)
        return;
    plutogfx_canvas_reset_matrix(canvas);
}

void plutobook_canvas_clip_rect(plutobook_canvas_t* canvas, float x, float y, float width, float height)
{
    if(canvas == nullptr)
        return;
    plutogfx_rect_t rect;
    plutogfx_rect_init(&rect, x, y, width, height);
    plutogfx_canvas_clip_rect(canvas, &rect);
}

void plutobook_canvas_clear_surface(plutobook_canvas_t* canvas, float red, float green, float blue, float alpha)
{
    if(canvas == nullptr)
        return;
    plutogfx_canvas_save(canvas);
    plutogfx_canvas_reset_matrix(canvas);

    plutogfx_rect_t extents;
    plutogfx_canvas_get_clip_extents(canvas, &extents);
    plutogfx_canvas_push_layer(canvas, &extents);

    plutogfx_paint_t paint = {};
    paint.color = plutogfx_color_from_rgbaf(red, green, blue, alpha);
    paint.opacity = 1.f;
    paint.blend_mode = PLUTOGFX_BLEND_MODE_NORMAL;
    plutogfx_canvas_draw_rect(canvas, &extents, nullptr, &paint);

    plutogfx_composite_t composite = {};
    composite.opacity = 1.f;
    composite.blend_mode = PLUTOGFX_BLEND_MODE_NORMAL;
    composite.mask = nullptr;
    composite.op = PLUTOGFX_COMPOSITE_OPERATOR_SRC;
    plutogfx_canvas_pop_layer(canvas, &composite);

    plutogfx_canvas_restore(canvas);
}

void plutobook_canvas_save_state(plutobook_canvas_t* canvas)
{
    if(canvas == nullptr)
        return;
    plutogfx_canvas_save(canvas);
}

void plutobook_canvas_restore_state(plutobook_canvas_t* canvas)
{
    if(canvas == nullptr)
        return;
    plutogfx_canvas_restore(canvas);
}

plutobook_canvas_t* plutobook_image_canvas_create(int width, int height)
{
    auto canvas = plutogfx_image_canvas_create(width, height);
    if(canvas == nullptr)
        plutobook_set_error_message("%s", plutogfx_get_error_message());
    return canvas;
}

const unsigned char* plutobook_image_canvas_get_data(const plutobook_canvas_t* canvas)
{
    if(canvas == nullptr)
        return nullptr;
    return plutogfx_image_canvas_get_pixels(canvas);
}

int plutobook_image_canvas_get_width(const plutobook_canvas_t* canvas)
{
    if(canvas == nullptr)
        return 0;
    return plutogfx_image_canvas_get_width(canvas);
}

int plutobook_image_canvas_get_height(const plutobook_canvas_t* canvas)
{
    if(canvas == nullptr)
        return 0;
    return plutogfx_image_canvas_get_height(canvas);
}

int plutobook_image_canvas_get_stride(const plutobook_canvas_t* canvas)
{
    if(canvas == nullptr)
        return 0;
    return plutogfx_image_canvas_get_stride(canvas);
}

bool plutobook_image_canvas_write_to_file(const plutobook_canvas_t* canvas,
    const char* filename, plutobook_image_format_t format, int quality)
{
    if(canvas == nullptr) {
        plutobook_set_error_message("invalid canvas: canvas is null");
        return false;
    }

    if(plutogfx_image_canvas_write_to_file(canvas, filename, (plutogfx_image_format_t)(format), quality))
        return true;
    plutobook_set_error_message("Unable to write image '%s': %s", filename, plutogfx_get_error_message());
    return false;
}

bool plutobook_image_canvas_write_to_stream(const plutobook_canvas_t* canvas,
    plutobook_stream_write_func_t write_func, void* closure,
    plutobook_image_format_t format, int quality)
{
    if(canvas == nullptr) {
        plutobook_set_error_message("invalid canvas: canvas is null");
        return false;
    }

    if(plutogfx_image_canvas_write_to_stream(canvas, write_func, closure, (plutogfx_image_format_t)(format), quality))
        return true;
    plutobook_set_error_message("%s", plutogfx_get_error_message());
    return false;
}

bool plutobook_image_canvas_write_to_png(const plutobook_canvas_t* canvas, const char* filename)
{
    return plutobook_image_canvas_write_to_file(canvas, filename, PLUTOBOOK_IMAGE_FORMAT_PNG, 100);
}

bool plutobook_image_canvas_write_to_png_stream(const plutobook_canvas_t* canvas,
    plutobook_stream_write_func_t write_func, void* closure)
{
    return plutobook_image_canvas_write_to_stream(canvas, write_func, closure, PLUTOBOOK_IMAGE_FORMAT_PNG, 100);
}

#define PLUTOBOOK_PRODUCER_STRING "PlutoBook " PLUTOBOOK_VERSION_STRING " (https://github.com/plutoprint)"

plutobook_canvas_t* plutobook_pdf_canvas_create(const char* filename, plutobook_pdf_profile_t profile)
{
    auto canvas = plutogfx_pdf_canvas_create(filename, (plutogfx_pdf_profile_t)(profile));
    if(canvas == nullptr) {
        plutobook_set_error_message("Unable to create PDF '%s': %s", filename, plutogfx_get_error_message());
        return nullptr;
    }

    plutogfx_pdf_canvas_set_producer(canvas, PLUTOBOOK_PRODUCER_STRING);
    return canvas;
}

plutobook_canvas_t* plutobook_pdf_canvas_create_for_stream(plutobook_stream_write_func_t write_func,
    plutobook_stream_close_func_t close_func, void* closure, plutobook_pdf_profile_t profile)
{
    auto canvas = plutogfx_pdf_canvas_create_for_stream(write_func, close_func, closure, (plutogfx_pdf_profile_t)(profile));
    if(canvas == nullptr) {
        plutobook_set_error_message("%s", plutogfx_get_error_message());
        return nullptr;
    }

    plutogfx_pdf_canvas_set_producer(canvas, PLUTOBOOK_PRODUCER_STRING);
    return canvas;
}

void plutobook_pdf_canvas_begin_page(plutobook_canvas_t* canvas, plutobook_page_size_t size, int resolution)
{
    if(canvas == nullptr)
        return;
    plutogfx_pdf_canvas_begin_page(canvas, size.width, size.height, resolution);
}

void plutobook_pdf_canvas_end_page(plutobook_canvas_t* canvas)
{
    if(canvas == nullptr)
        return;
    plutogfx_pdf_canvas_end_page(canvas);
}

bool plutobook_pdf_canvas_finish(plutobook_canvas_t* canvas)
{
    if(canvas == nullptr) {
        plutobook_set_error_message("invalid canvas: canvas is null");
        return false;
    }

    if(plutogfx_pdf_canvas_finish(canvas))
        return true;
    plutobook_set_error_message("%s", plutogfx_get_error_message());
    return false;
}

void plutobook_pdf_canvas_set_metadata(plutobook_canvas_t* canvas, plutobook_pdf_metadata_t meta, const char* value)
{
    if(canvas == nullptr)
        return;
    switch(meta) {
    case PLUTOBOOK_PDF_METADATA_TITLE:
        plutogfx_pdf_canvas_set_title(canvas, value);
        break;
    case PLUTOBOOK_PDF_METADATA_AUTHOR:
        plutogfx_pdf_canvas_set_author(canvas, value);
        break;
    case PLUTOBOOK_PDF_METADATA_SUBJECT:
        plutogfx_pdf_canvas_set_subject(canvas, value);
        break;
    case PLUTOBOOK_PDF_METADATA_KEYWORDS:
        plutogfx_pdf_canvas_set_keywords(canvas, value);
        break;
    case PLUTOBOOK_PDF_METADATA_CREATOR:
        plutogfx_pdf_canvas_set_creator(canvas, value);
        break;
    case PLUTOBOOK_PDF_METADATA_CREATION_DATE:
        plutogfx_pdf_canvas_set_creation_date(canvas, value);
        break;
    case PLUTOBOOK_PDF_METADATA_MODIFICATION_DATE:
        plutogfx_pdf_canvas_set_modification_date(canvas, value);
        break;
    }
}

void plutobook_pdf_canvas_set_compression_level(plutobook_canvas_t* canvas, int level)
{
    if(canvas == nullptr)
        return;
    plutogfx_pdf_canvas_set_compression_level(canvas, level);
}

void plutobook_pdf_canvas_set_image_quality(plutobook_canvas_t* canvas, int quality)
{
    if(canvas == nullptr)
        return;
    plutogfx_pdf_canvas_set_image_quality(canvas, quality);
}

struct _plutobook_resource_data {
    std::atomic_uint32_t ref_count;
    unsigned int content_length;
    const void* content;
    const char* mime_type;
    const char* text_encoding;
    plutobook_destroy_func_t destroy_func;
    void* closure;
};

static plutobook_resource_data_t* plutobook_resource_data_create_internal(const void* content, unsigned int content_length,
    const char* mime_type, const char* text_encoding, plutobook_destroy_func_t destroy_func, void* closure, bool copy_content)
{
    if(mime_type == nullptr)
        mime_type = "";
    if(text_encoding == nullptr)
        text_encoding = "";
    auto header_size = sizeof(plutobook_resource_data_t);
    auto mime_type_size = std::strlen(mime_type) + 1;
    auto text_encoding_size = std::strlen(text_encoding) + 1;
    auto total_size = header_size + mime_type_size + text_encoding_size;
    if(copy_content) {
        total_size += content_length;
    }

    auto memory = std::malloc(total_size);
    if(memory == nullptr) {
        plutobook_set_error_message("resource data allocation failed");
        if(destroy_func)
            destroy_func(closure);
        return nullptr;
    }

    auto output = static_cast<char*>(memory) + header_size;

    auto mime_type_data = output;
    std::memcpy(mime_type_data, mime_type, mime_type_size);
    output += mime_type_size;

    auto text_encoding_data = output;
    std::memcpy(text_encoding_data, text_encoding, text_encoding_size);
    output += text_encoding_size;

    if(copy_content && content_length) {
        content = std::memcpy(output, content, content_length);
    }

    return new (memory) plutobook_resource_data_t{
        1u, content_length, content,
        mime_type_data, text_encoding_data,
        destroy_func, closure
    };
}

plutobook_resource_data_t* plutobook_resource_data_create(const void* content, unsigned int content_length,
    const char* mime_type, const char* text_encoding)
{
    return plutobook_resource_data_create_internal(content, content_length, mime_type, text_encoding, nullptr, nullptr, true);
}

plutobook_resource_data_t* plutobook_resource_data_create_without_copy(const void* content, unsigned int content_length,
    const char* mime_type, const char* text_encoding, plutobook_destroy_func_t destroy_func, void* closure)
{
    return plutobook_resource_data_create_internal(content, content_length, mime_type, text_encoding, destroy_func, closure, false);
}

plutobook_resource_data_t* plutobook_resource_data_reference(plutobook_resource_data_t* resource)
{
    if(resource == nullptr)
        return nullptr;
    ++resource->ref_count;
    return resource;
}

void plutobook_resource_data_destroy(plutobook_resource_data_t* resource)
{
    if(resource == nullptr)
        return;
    if(--resource->ref_count == 0) {
        if(resource->destroy_func)
            resource->destroy_func(resource->closure);
        std::free(resource);
    }
}

unsigned int plutobook_resource_data_get_reference_count(const plutobook_resource_data_t* resource)
{
    if(resource == nullptr)
        return 0;
    return resource->ref_count;
}

const void* plutobook_resource_data_get_content(const plutobook_resource_data_t* resource)
{
    if(resource == nullptr)
        return nullptr;
    return resource->content;
}

unsigned int plutobook_resource_data_get_content_length(const plutobook_resource_data_t* resource)
{
    if(resource == nullptr)
        return 0;
    return resource->content_length;
}

const char* plutobook_resource_data_get_mime_type(const plutobook_resource_data_t* resource)
{
    if(resource == nullptr)
        return "";
    return resource->mime_type;
}

const char* plutobook_resource_data_get_text_encoding(const plutobook_resource_data_t* resource)
{
    if(resource == nullptr)
        return "";
    return resource->text_encoding;
}

plutobook_resource_data_t* plutobook_fetch_url(const char* url)
{
    auto resource = plutobook::defaultResourceFetcher()->fetchUrl(url).release();
    if(resource == nullptr)
        plutobook_set_error_message("Unable to fetch URL '%s': %s", url, plutobook_get_error_message());
    return resource;
}

void plutobook_set_ssl_cainfo(const char* path)
{
    plutobook::defaultResourceFetcher()->setCAInfo(path);
}

void plutobook_set_ssl_capath(const char* path)
{
    plutobook::defaultResourceFetcher()->setCAPath(path);
}

void plutobook_set_ssl_verify_peer(bool verify)
{
    plutobook::defaultResourceFetcher()->setVerifyPeer(verify);
}

void plutobook_set_ssl_verify_host(bool verify)
{
    plutobook::defaultResourceFetcher()->setVerifyHost(verify);
}

void plutobook_set_http_follow_redirects(bool follow)
{
    plutobook::defaultResourceFetcher()->setFollowRedirects(follow);
}

void plutobook_set_http_max_redirects(int amount)
{
    plutobook::defaultResourceFetcher()->setMaxRedirects(amount);
}

void plutobook_set_http_timeout(int timeout)
{
    plutobook::defaultResourceFetcher()->setTimeout(timeout);
}

struct _plutobook final : public plutobook::Book, public plutobook::ResourceFetcher {
    _plutobook(plutobook_page_size_t size, plutobook_page_margins_t margins, plutobook_media_type_t media);
    plutobook::ResourceData fetchUrl(const std::string& url) final;
    plutobook_resource_fetch_func_t custom_resource_fetch_func{nullptr};
    void* custom_resource_fetch_closure{nullptr};
};

_plutobook::_plutobook(plutobook_page_size_t size, plutobook_page_margins_t margins, plutobook_media_type_t media)
    : Book(size, margins, (plutobook::MediaType)(media))
{
}

plutobook::ResourceData _plutobook::fetchUrl(const std::string& url)
{
    if(custom_resource_fetch_func == nullptr)
        return plutobook::defaultResourceFetcher()->fetchUrl(url);
    return plutobook::ResourceData(custom_resource_fetch_func(custom_resource_fetch_closure, url.data()));
}

plutobook_t* plutobook_create(plutobook_page_size_t size, plutobook_page_margins_t margins, plutobook_media_type_t media)
{
    return new _plutobook(size, margins, media);
}

void plutobook_destroy(plutobook_t* book)
{
    delete book;
}

void plutobook_clear_content(plutobook_t* book)
{
    book->clearContent();
}

void plutobook_set_metadata(plutobook_t* book, plutobook_pdf_metadata_t metadata, const char* value)
{
    switch(metadata) {
    case PLUTOBOOK_PDF_METADATA_TITLE:
        book->setTitle(value);
        break;
    case PLUTOBOOK_PDF_METADATA_AUTHOR:
        book->setAuthor(value);
        break;
    case PLUTOBOOK_PDF_METADATA_SUBJECT:
        book->setSubject(value);
        break;
    case PLUTOBOOK_PDF_METADATA_KEYWORDS:
        book->setKeywords(value);
        break;
    case PLUTOBOOK_PDF_METADATA_CREATOR:
        book->setCreator(value);
        break;
    case PLUTOBOOK_PDF_METADATA_CREATION_DATE:
        book->setCreationDate(value);
        break;
    case PLUTOBOOK_PDF_METADATA_MODIFICATION_DATE:
        book->setModificationDate(value);
        break;
    }
}

const char* plutobook_get_metadata(const plutobook_t* book, plutobook_pdf_metadata_t metadata)
{
    switch(metadata) {
    case PLUTOBOOK_PDF_METADATA_TITLE:
        return book->title().data();
    case PLUTOBOOK_PDF_METADATA_AUTHOR:
        return book->author().data();
    case PLUTOBOOK_PDF_METADATA_SUBJECT:
        return book->subject().data();
    case PLUTOBOOK_PDF_METADATA_KEYWORDS:
        return book->keywords().data();
    case PLUTOBOOK_PDF_METADATA_CREATOR:
        return book->creator().data();
    case PLUTOBOOK_PDF_METADATA_CREATION_DATE:
        return book->creationDate().data();
    case PLUTOBOOK_PDF_METADATA_MODIFICATION_DATE:
        return book->modificationDate().data();
    }

    return nullptr;
}

void plutobook_set_compression_level(plutobook_t* book, int level)
{
    book->setCompressionLevel(level);
}

int plutobook_get_compression_level(const plutobook_t* book)
{
    return book->compressionLevel();
}

void plutobook_set_image_quality(plutobook_t* book, int quality)
{
    book->setImageQuality(quality);
}

int plutobook_get_image_quality(const plutobook_t* book)
{
    return book->imageQuality();
}

float plutobook_get_viewport_width(const plutobook_t* book)
{
    return book->viewportWidth();
}

float plutobook_get_viewport_height(const plutobook_t* book)
{
    return book->viewportHeight();
}

float plutobook_get_document_width(const plutobook_t* book)
{
    return book->documentWidth();
}

float plutobook_get_document_height(const plutobook_t* book)
{
    return book->documentHeight();
}

plutobook_page_size_t plutobook_get_page_size(const plutobook_t* book)
{
    return book->pageSize();
}

plutobook_page_margins_t plutobook_get_page_margins(const plutobook_t* book)
{
    return book->pageMargins();
}

plutobook_media_type_t plutobook_get_media_type(const plutobook_t* book)
{
    return (plutobook_media_type_t)(book->mediaType());
}

unsigned int plutobook_get_page_count(const plutobook_t* book)
{
    return book->pageCount();
}

plutobook_page_size_t plutobook_get_page_size_at(const plutobook_t* book, unsigned int index)
{
    return book->pageSizeAt(index);
}

static std::string_view plutobook_optional_string(const char* value)
{
    return value ? std::string_view(value) : std::string_view();
}

bool plutobook_load_url(plutobook_t* book, const char* url, const char* user_style, const char* user_script)
{
    return book->loadUrl(url, plutobook_optional_string(user_style), plutobook_optional_string(user_script));
}

bool plutobook_load_data(plutobook_t* book, const void* data, unsigned int size, const char* mime_type, const char* text_encoding, const char* user_style, const char* user_script, const char* base_url)
{
    return book->loadData(static_cast<const char*>(data), size, plutobook_optional_string(mime_type), plutobook_optional_string(text_encoding),
        plutobook_optional_string(user_style), plutobook_optional_string(user_script), plutobook_optional_string(base_url));
}

bool plutobook_load_image(plutobook_t* book, const void* data, unsigned int size, const char* mime_type, const char* text_encoding, const char* user_style, const char* user_script, const char* base_url)
{
    return book->loadImage(static_cast<const char*>(data), size, plutobook_optional_string(mime_type), plutobook_optional_string(text_encoding),
        plutobook_optional_string(user_style), plutobook_optional_string(user_script), plutobook_optional_string(base_url));
}

bool plutobook_load_xml(plutobook_t* book, const char* data, int length, const char* user_style, const char* user_script, const char* base_url)
{
    if(length == -1)
        length = std::strlen(data);
    std::string_view content(data, length);
    return book->loadXml(content, plutobook_optional_string(user_style), plutobook_optional_string(user_script), plutobook_optional_string(base_url));
}

bool plutobook_load_html(plutobook_t* book, const char* data, int length, const char* user_style, const char* user_script, const char* base_url)
{
    if(length == -1)
        length = std::strlen(data);
    std::string_view content(data, length);
    return book->loadHtml(content, plutobook_optional_string(user_style), plutobook_optional_string(user_script), plutobook_optional_string(base_url));
}

void plutobook_render_page(const plutobook_t* book, plutobook_canvas_t* canvas, unsigned int page_index)
{
    book->renderPage(canvas, page_index);
}

void plutobook_render_document(const plutobook_t* book, plutobook_canvas_t* canvas)
{
    book->renderDocument(canvas);
}

void plutobook_render_document_rect(const plutobook_t* book, plutobook_canvas_t* canvas, float x, float y, float width, float height)
{
    book->renderDocument(canvas, x, y, width, height);
}

bool plutobook_write_to_pdf(const plutobook_t* book, const char* filename)
{
    return plutobook_write_to_pdf_range(book, filename, PLUTOBOOK_MIN_PAGE_COUNT, PLUTOBOOK_MAX_PAGE_COUNT, 1);
}

bool plutobook_write_to_pdf_range(const plutobook_t* book, const char* filename, unsigned int page_start, unsigned int page_end, int page_step)
{
    return book->writeToPdf(filename, page_start, page_end, page_step);
}

bool plutobook_write_to_pdf_stream(const plutobook_t* book, plutobook_stream_write_func_t write_func, void* closure)
{
    return plutobook_write_to_pdf_stream_range(book, write_func, closure, PLUTOBOOK_MIN_PAGE_COUNT, PLUTOBOOK_MAX_PAGE_COUNT, 1);
}

bool plutobook_write_to_pdf_stream_range(const plutobook_t* book, plutobook_stream_write_func_t write_func, void* closure, unsigned int page_start, unsigned int page_end, int page_step)
{
    return book->writeToPdf(write_func, closure, page_start, page_end, page_step);
}

bool plutobook_write_to_image(const plutobook_t* book, const char* filename,
    int width, int height, plutobook_image_format_t format, int quality)
{
    return book->writeToImage(filename, width, height, (plutobook::ImageFormat)(format), quality);
}

bool plutobook_write_to_image_stream(const plutobook_t* book,
    plutobook_stream_write_func_t write_func, void* closure,
    int width, int height, plutobook_image_format_t format, int quality)
{
    return book->writeToImage(write_func, closure, width, height, (plutobook::ImageFormat)(format), quality);
}

bool plutobook_write_to_png(const plutobook_t* book, const char* filename, int width, int height)
{
    return plutobook_write_to_image(book, filename, width, height, PLUTOBOOK_IMAGE_FORMAT_PNG, 100);
}

bool plutobook_write_to_png_stream(const plutobook_t* book, plutobook_stream_write_func_t write_func, void* closure, int width, int height)
{
    return plutobook_write_to_image_stream(book, write_func, closure, width, height, PLUTOBOOK_IMAGE_FORMAT_PNG, 100);
}

void plutobook_set_custom_resource_fetcher(plutobook_t* book, plutobook_resource_fetch_func_t fetch_func, void* closure)
{
    book->setCustomResourceFetcher(book);
    book->custom_resource_fetch_func = fetch_func;
    book->custom_resource_fetch_closure = closure;
}

plutobook_resource_fetch_func_t plutobook_get_custom_resource_fetcher(const plutobook_t* book, void** closure)
{
    if(closure)
        *closure = book->custom_resource_fetch_closure;
    return book->custom_resource_fetch_func;
}

struct plutobook_error_info {
    std::unique_ptr<char[]> data;
    size_t size = 0;
};

struct plutobook_error_buffer {
    plutobook_error_info info[2];
    size_t current = 0;
};

static plutobook_error_buffer* plutobook_get_error_buffer(void)
{
    thread_local plutobook_error_buffer error_buffer;
    return &error_buffer;
}

void plutobook_set_error_message(const char* format, ...)
{
    auto error = plutobook_get_error_buffer();
    auto next = error->current ? 0 : 1;
    auto info = &error->info[next];
    error->current = next;

    va_list args;
    va_start(args, format);
    auto length = std::vsnprintf(info->data.get(), info->size, format, args);
    va_end(args);

    if(length >= 0 && info->size <= (size_t)(length)) {
        const auto size = (size_t)(length) + 1;
        info->data = std::make_unique<char[]>(size);
        info->size = size;

        va_start(args, format);
        std::vsnprintf(info->data.get(), info->size, format, args);
        va_end(args);
    }
}

const char* plutobook_get_error_message(void)
{
    auto error = plutobook_get_error_buffer();
    if(error->info[error->current].data)
        return error->info[error->current].data.get();
    return "";
}

void plutobook_clear_error_message(void)
{
    auto error = plutobook_get_error_buffer();
    if(error->info[error->current].data) {
        error->info[error->current].data[0] = '\0';
    }
}

int plutobook_add_font_file(const char* filename)
{
    int num_added = plutobook::fontDataCache()->addFile(filename);
    if(num_added == 0)
        plutobook_set_error_message("Unable to add font file '%s'", filename);
    return num_added;
}

int plutobook_add_font_dir(const char* dirname)
{
    return plutobook::fontDataCache()->addDir(dirname);
}

bool plutobook_set_generic_font_family(const char* generic, const char* family)
{
    if(plutobook::fontDataCache()->setGenericFamily(generic, family))
        return true;
    plutobook_set_error_message("Unknown generic font family '%s'", generic ? generic : "");
    return false;
}
