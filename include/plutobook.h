/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_H
#define PLUTOBOOK_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(PLUTOBOOK_BUILD_STATIC) && (defined(_WIN32) || defined(__CYGWIN__))
#define PLUTOBOOK_EXPORT __declspec(dllexport)
#define PLUTOBOOK_IMPORT __declspec(dllimport)
#elif defined(__GNUC__) && (__GNUC__ >= 4)
#define PLUTOBOOK_EXPORT __attribute__((__visibility__("default")))
#define PLUTOBOOK_IMPORT
#else
#define PLUTOBOOK_EXPORT
#define PLUTOBOOK_IMPORT
#endif

#ifdef PLUTOBOOK_BUILD
#define PLUTOBOOK_API PLUTOBOOK_EXPORT
#else
#define PLUTOBOOK_API PLUTOBOOK_IMPORT
#endif

#if defined(__GNUC__) && (__GNUC__ > 2)
#define PLUTOBOOK_PRINTF_FORMAT(fmt_index, va_index) __attribute__((format(printf, fmt_index, va_index)))
#else
#define PLUTOBOOK_PRINTF_FORMAT(fmt_index, va_index)
#endif

#define PLUTOBOOK_XSTRINGIZE(x) #x
#define PLUTOBOOK_STRINGIZE(x) PLUTOBOOK_XSTRINGIZE(x)

#define PLUTOBOOK_VERSION_MAJOR 0
#define PLUTOBOOK_VERSION_MINOR 21
#define PLUTOBOOK_VERSION_MICRO 0

#define PLUTOBOOK_VERSION_ENCODE(major, minor, micro) (((major) * 10000) + ((minor) * 100) + ((micro) * 1))
#define PLUTOBOOK_VERSION PLUTOBOOK_VERSION_ENCODE(PLUTOBOOK_VERSION_MAJOR, PLUTOBOOK_VERSION_MINOR, PLUTOBOOK_VERSION_MICRO)

#define PLUTOBOOK_VERSION_XSTRINGIZE(major, minor, micro) #major"."#minor"."#micro
#define PLUTOBOOK_VERSION_STRINGIZE(major, minor, micro) PLUTOBOOK_VERSION_XSTRINGIZE(major, minor, micro)
#define PLUTOBOOK_VERSION_STRING PLUTOBOOK_VERSION_STRINGIZE(PLUTOBOOK_VERSION_MAJOR, PLUTOBOOK_VERSION_MINOR, PLUTOBOOK_VERSION_MICRO)

/**
 * @brief Returns the version of the plutobook library encoded in a single integer.
 *
 * This function retrieves the version of the plutobook library and encodes it into a single integer.
 * The version number is represented in a format suitable for comparison.
 *
 * @return The version of the plutobook library encoded in a single integer.
 */
PLUTOBOOK_API int plutobook_version(void);

/**
 * @brief Returns the version of the plutobook library as a human-readable string in the format "X.Y.Z".
 *
 * This function retrieves the version of the plutobook library and returns it as a human-readable string
 * in the format "X.Y.Z", where X represents the major version, Y represents the minor version, and Z represents
 * the patch version.
 *
 * @return A pointer to a string containing the version of the plutobook library in the format "X.Y.Z".
 */
PLUTOBOOK_API const char* plutobook_version_string(void);

/**
 * @brief Returns a string containing the build metadata of the plutobook library.
 * @return A pointer to a string containing the build metadata of the plutobook library.
 */
PLUTOBOOK_API const char* plutobook_build_info(void);

/**
 * This macro defines an index that is guaranteed to exceed the valid page count.
 * It is typically utilized as a sentinel value to represent an unbounded or maximum value, indicating
 * that there is no limit or that the maximum possible value is intended.
 */
#define PLUTOBOOK_MAX_PAGE_COUNT 0xFFFFFFFFU

/**
 * This macro defines an index that is guaranteed to be below the valid page count.
 * It is typically utilized as a sentinel value to represent an unbounded or minimum value, indicating
 * that there is no lower limit or that the minimum possible value is intended.
 */
#define PLUTOBOOK_MIN_PAGE_COUNT 0x00000000U

/**
 * Defines conversion factors for various units to points (pt) and vice versa.
 * These conversion factors allow easy conversion between different units and points.
 *
 * Example Usage:
 *   - To convert 12 inches to points: 12 * PLUTOBOOK_UNITS_IN
 *   - To convert 12 points to inches: 12 / PLUTOBOOK_UNITS_IN
 */
#define PLUTOBOOK_UNITS_PT 1.f
#define PLUTOBOOK_UNITS_PC 12.f
#define PLUTOBOOK_UNITS_IN 72.f
#define PLUTOBOOK_UNITS_CM (72.f / 2.54f)
#define PLUTOBOOK_UNITS_MM (72.f / 25.4f)
#define PLUTOBOOK_UNITS_PX (72.f / 96.0f)

#ifdef __cplusplus
#define PLUTOBOOK_MAKE_STRUCT(type, ...) type{__VA_ARGS__}
#else
#define PLUTOBOOK_MAKE_STRUCT(type, ...) (type){__VA_ARGS__}
#endif

/**
 * @brief Defines the dimensions of a page in points (1/72 inch).
 */
typedef struct _plutobook_page_size {
    float width;  /**< Page width in points */
    float height; /**< Page height in points */
} plutobook_page_size_t;

#define PLUTOBOOK_MAKE_PAGE_SIZE(width, height) PLUTOBOOK_MAKE_STRUCT(plutobook_page_size_t, width, height)

/**
 * @brief Predefined macros for common paper sizes.
 */
#define PLUTOBOOK_PAGE_SIZE_NAMED(name) PLUTOBOOK_MAKE_PAGE_SIZE(PLUTOBOOK_PAGE_WIDTH_##name, PLUTOBOOK_PAGE_HEIGHT_##name)

#define PLUTOBOOK_PAGE_WIDTH_NONE 0.f
#define PLUTOBOOK_PAGE_HEIGHT_NONE 0.f
#define PLUTOBOOK_PAGE_SIZE_NONE PLUTOBOOK_PAGE_SIZE_NAMED(NONE)

#define PLUTOBOOK_PAGE_WIDTH_A3 (297 * PLUTOBOOK_UNITS_MM)
#define PLUTOBOOK_PAGE_HEIGHT_A3 (420 * PLUTOBOOK_UNITS_MM)
#define PLUTOBOOK_PAGE_SIZE_A3 PLUTOBOOK_PAGE_SIZE_NAMED(A3)

#define PLUTOBOOK_PAGE_WIDTH_A4 (210 * PLUTOBOOK_UNITS_MM)
#define PLUTOBOOK_PAGE_HEIGHT_A4 (297 * PLUTOBOOK_UNITS_MM)
#define PLUTOBOOK_PAGE_SIZE_A4 PLUTOBOOK_PAGE_SIZE_NAMED(A4)

#define PLUTOBOOK_PAGE_WIDTH_A5 (148 * PLUTOBOOK_UNITS_MM)
#define PLUTOBOOK_PAGE_HEIGHT_A5 (210 * PLUTOBOOK_UNITS_MM)
#define PLUTOBOOK_PAGE_SIZE_A5 PLUTOBOOK_PAGE_SIZE_NAMED(A5)

#define PLUTOBOOK_PAGE_WIDTH_B4 (250 * PLUTOBOOK_UNITS_MM)
#define PLUTOBOOK_PAGE_HEIGHT_B4 (353 * PLUTOBOOK_UNITS_MM)
#define PLUTOBOOK_PAGE_SIZE_B4 PLUTOBOOK_PAGE_SIZE_NAMED(B4)

#define PLUTOBOOK_PAGE_WIDTH_B5 (176 * PLUTOBOOK_UNITS_MM)
#define PLUTOBOOK_PAGE_HEIGHT_B5 (250 * PLUTOBOOK_UNITS_MM)
#define PLUTOBOOK_PAGE_SIZE_B5 PLUTOBOOK_PAGE_SIZE_NAMED(B5)

#define PLUTOBOOK_PAGE_WIDTH_LETTER (8.5f * PLUTOBOOK_UNITS_IN)
#define PLUTOBOOK_PAGE_HEIGHT_LETTER (11 * PLUTOBOOK_UNITS_IN)
#define PLUTOBOOK_PAGE_SIZE_LETTER PLUTOBOOK_PAGE_SIZE_NAMED(LETTER)

#define PLUTOBOOK_PAGE_WIDTH_LEGAL (8.5f * PLUTOBOOK_UNITS_IN)
#define PLUTOBOOK_PAGE_HEIGHT_LEGAL (14 * PLUTOBOOK_UNITS_IN)
#define PLUTOBOOK_PAGE_SIZE_LEGAL PLUTOBOOK_PAGE_SIZE_NAMED(LEGAL)

#define PLUTOBOOK_PAGE_WIDTH_LEDGER (11 * PLUTOBOOK_UNITS_IN)
#define PLUTOBOOK_PAGE_HEIGHT_LEDGER (17 * PLUTOBOOK_UNITS_IN)
#define PLUTOBOOK_PAGE_SIZE_LEDGER PLUTOBOOK_PAGE_SIZE_NAMED(LEDGER)

/**
 * @brief Defines the margins of a page in points (1/72 inch).
 */
typedef struct _plutobook_page_margins {
    float top;    /**< Top margin in points */
    float right;  /**< Right margin in points */
    float bottom; /**< Bottom margin in points */
    float left;   /**< Left margin in points */
} plutobook_page_margins_t;

#define PLUTOBOOK_MAKE_PAGE_MARGINS(top, right, bottom, left) PLUTOBOOK_MAKE_STRUCT(plutobook_page_margins_t, top, right, bottom, left)

/**
 * @brief Predefined macros for common margin settings.
 */
#define PLUTOBOOK_PAGE_MARGINS_NONE PLUTOBOOK_MAKE_PAGE_MARGINS(0, 0, 0, 0)
#define PLUTOBOOK_PAGE_MARGINS_NORMAL PLUTOBOOK_MAKE_PAGE_MARGINS(72, 72, 72, 72)
#define PLUTOBOOK_PAGE_MARGINS_NARROW PLUTOBOOK_MAKE_PAGE_MARGINS(36, 36, 36, 36)
#define PLUTOBOOK_PAGE_MARGINS_MODERATE PLUTOBOOK_MAKE_PAGE_MARGINS(72, 54, 72, 54)
#define PLUTOBOOK_PAGE_MARGINS_WIDE PLUTOBOOK_MAKE_PAGE_MARGINS(72, 144, 72, 144)

typedef bool (*plutobook_stream_write_func_t)(void* closure, const unsigned char* data, unsigned int length);
typedef bool (*plutobook_stream_close_func_t)(void* closure);

typedef struct _plutogfx_canvas plutogfx_canvas_t;
typedef plutogfx_canvas_t plutobook_canvas_t;

PLUTOBOOK_API void plutobook_canvas_destroy(plutobook_canvas_t* canvas);
PLUTOBOOK_API void plutobook_canvas_translate(plutobook_canvas_t* canvas, float tx, float ty);
PLUTOBOOK_API void plutobook_canvas_scale(plutobook_canvas_t* canvas, float sx, float sy);
PLUTOBOOK_API void plutobook_canvas_rotate(plutobook_canvas_t* canvas, float angle);
PLUTOBOOK_API void plutobook_canvas_transform(plutobook_canvas_t* canvas, float a, float b, float c, float d, float e, float f);
PLUTOBOOK_API void plutobook_canvas_set_matrix(plutobook_canvas_t* canvas, float a, float b, float c, float d, float e, float f);
PLUTOBOOK_API void plutobook_canvas_reset_matrix(plutobook_canvas_t* canvas);
PLUTOBOOK_API void plutobook_canvas_clip_rect(plutobook_canvas_t* canvas, float x, float y, float width, float height);
PLUTOBOOK_API void plutobook_canvas_clear_surface(plutobook_canvas_t* canvas, float red, float green, float blue, float alpha);
PLUTOBOOK_API void plutobook_canvas_save_state(plutobook_canvas_t* canvas);
PLUTOBOOK_API void plutobook_canvas_restore_state(plutobook_canvas_t* canvas);

PLUTOBOOK_API plutobook_canvas_t* plutobook_image_canvas_create(int width, int height);
PLUTOBOOK_API const unsigned char* plutobook_image_canvas_get_data(const plutobook_canvas_t* canvas);
PLUTOBOOK_API int plutobook_image_canvas_get_width(const plutobook_canvas_t* canvas);
PLUTOBOOK_API int plutobook_image_canvas_get_height(const plutobook_canvas_t* canvas);
PLUTOBOOK_API int plutobook_image_canvas_get_stride(const plutobook_canvas_t* canvas);

typedef enum _plutobook_image_format {
    PLUTOBOOK_IMAGE_FORMAT_PNG,
    PLUTOBOOK_IMAGE_FORMAT_JPEG,
    PLUTOBOOK_IMAGE_FORMAT_WEBP
} plutobook_image_format_t;

bool plutobook_image_canvas_write_to_file(const plutobook_canvas_t* canvas,
    const char* filename, plutobook_image_format_t format, int quality);

bool plutobook_image_canvas_write_to_stream(const plutobook_canvas_t* canvas,
    plutobook_stream_write_func_t write_func, void* closure,
    plutobook_image_format_t format, int quality);

typedef enum _plutobook_pdf_profile {
    PLUTOBOOK_PDF_PROFILE_NONE,
    PLUTOBOOK_PDF_PROFILE_A_2B,
    PLUTOBOOK_PDF_PROFILE_A_3B
} plutobook_pdf_profile_t;

PLUTOBOOK_API plutobook_canvas_t* plutobook_pdf_canvas_create(const char* filename, plutobook_pdf_profile_t profile);
PLUTOBOOK_API plutobook_canvas_t* plutobook_pdf_canvas_create_for_stream(plutobook_stream_write_func_t write_func,
    plutobook_stream_close_func_t close_func, void* closure, plutobook_pdf_profile_t profile);

PLUTOBOOK_API void plutobook_pdf_canvas_begin_page(plutobook_canvas_t* canvas, plutobook_page_size_t size, int resolution);
PLUTOBOOK_API void plutobook_pdf_canvas_end_page(plutobook_canvas_t* canvas);
PLUTOBOOK_API void plutobook_pdf_canvas_finish(plutobook_canvas_t* canvas);

typedef enum _plutobook_pdf_metadata {
    PLUTOBOOK_PDF_METADATA_TITLE,
    PLUTOBOOK_PDF_METADATA_AUTHOR,
    PLUTOBOOK_PDF_METADATA_SUBJECT,
    PLUTOBOOK_PDF_METADATA_KEYWORDS,
    PLUTOBOOK_PDF_METADATA_CREATOR,
    PLUTOBOOK_PDF_METADATA_CREATION_DATE,
    PLUTOBOOK_PDF_METADATA_MODIFICATION_DATE
} plutobook_pdf_metadata_t;

PLUTOBOOK_API void plutobook_pdf_canvas_set_metadata(plutobook_canvas_t* canvas, plutobook_pdf_metadata_t meta, const char* value);
PLUTOBOOK_API void plutobook_pdf_canvas_set_compression_level(plutobook_canvas_t* canvas, int level);
PLUTOBOOK_API void plutobook_pdf_canvas_set_image_quality(plutobook_canvas_t* canvas, int quality);

/**
 * @brief A callback function type for resource data destruction.
 *
 * @param data A pointer to the resource data to be destroyed.
 */
typedef void (*plutobook_resource_destroy_func_t)(void* data);

/**
 * @brief A structure representing the resource data.
 */
typedef struct _plutobook_resource_data plutobook_resource_data_t;

/**
 * @brief Creates a new `plutobook_resource_data_t` object by copying the provided content.
 *
 * @param content The content of the resource.
 * @param content_length The length of the content in bytes.
 * @param mime_type The MIME type of the content.
 * @param text_encoding The text encoding used for the content.
 * @return A pointer to a newly created `plutobook_resource_data_t` object, or `NULL` on failure.
 */
PLUTOBOOK_API plutobook_resource_data_t* plutobook_resource_data_create(const char* content, unsigned int content_length,
    const char* mime_type, const char* text_encoding);

/**
 * @brief Creates a new `plutobook_resource_data_t` object using the provided content "as is", and uses the
 * `destroy_callback` to free the resource when it's no longer needed.
 *
 * @param content The content of the resource.
 * @param content_length The length of the content in bytes.
 * @param mime_type The MIME type of the content.
 * @param text_encoding The text encoding used for the content.
 * @param destroy_callback A callback function that will be called to free the resource when it's no longer needed.
 * @param closure A user-defined pointer that will be passed to the `destroy_callback` when called.
 * @return A pointer to a newly created `plutobook_resource_data_t` object, or `NULL` on failure.
 */
PLUTOBOOK_API plutobook_resource_data_t* plutobook_resource_data_create_without_copy(const char* content, unsigned int content_length,
    const char* mime_type, const char* text_encoding, plutobook_resource_destroy_func_t destroy_func, void* closure);

/**
 * @brief Increases the reference count of a resource data object.
 *
 * This function returns a reference to the given `plutobook_resource_data_t` object, incrementing its reference count.
 * This is useful for managing the lifetime of resource data objects in a reference-counted system.
 *
 * @param resource A pointer to the `plutobook_resource_data_t` object to reference.
 * @return A pointer to the referenced `plutobook_resource_data_t` object.
 */
PLUTOBOOK_API plutobook_resource_data_t* plutobook_resource_data_reference(plutobook_resource_data_t* resource);

/**
 * @brief Destroys a resource data object and frees its associated memory.
 *
 * This function decreases the reference count of the `plutobook_resource_data_t` object, and if the reference count
 * drops to zero, the resource is destroyed and its memory is freed.
 *
 * @param resource A pointer to the `plutobook_resource_data_t` object to destroy.
 */
PLUTOBOOK_API void plutobook_resource_data_destroy(plutobook_resource_data_t* resource);

/**
 * @brief Gets the current reference count of a resource data object.
 *
 * This function returns the number of references to the `plutobook_resource_data_t` object, helping manage the
 * object's lifetime and determine if it can be safely destroyed.
 *
 * @param resource A pointer to the `plutobook_resource_data_t` object.
 * @return The current reference count of the `plutobook_resource_data_t` object.
 */
PLUTOBOOK_API unsigned int plutobook_resource_data_get_reference_count(const plutobook_resource_data_t* resource);

/**
 * @brief Retrieves the content of the resource.
 * @param resource A pointer to a `plutobook_resource_data_t` object.
 * @return The content of the resource.
 */
PLUTOBOOK_API const char* plutobook_resource_data_get_content(const plutobook_resource_data_t* resource);

/**
 * @brief Retrieves the length of the resource content.
 * @param resource A pointer to a `plutobook_resource_data_t` object.
 * @return The length of the resource content in bytes.
 */
PLUTOBOOK_API unsigned int plutobook_resource_data_get_content_length(const plutobook_resource_data_t* resource);

/**
 * @brief Retrieves the MIME type of the resource content.
 * @param resource A pointer to a `plutobook_resource_data_t` object.
 * @return The MIME type of the resource content.
 */
PLUTOBOOK_API const char* plutobook_resource_data_get_mime_type(const plutobook_resource_data_t* resource);

/**
 * @brief Retrieves the text encoding used for the resource content.
 * @param resource A pointer to a `plutobook_resource_data_t` object.
 * @return The text encoding used for the resource content.
 */
PLUTOBOOK_API const char* plutobook_resource_data_get_text_encoding(const plutobook_resource_data_t* resource);

/**
 * @brief Defines a callback type for fetching resource data from a URL.
 *
 * The callback should return a pointer to a `plutobook_resource_data_t` object, which contains the
 * content fetched from the given URL.
 *
 * @param closure A user-defined pointer that will be passed to the callback (can be used for custom state or data).
 * @param url The URL of the resource to fetch.
 * @return A pointer to a `plutobook_resource_data_t` object containing the fetched resource, or `NULL` if an error occurs.
 */
typedef plutobook_resource_data_t* (*plutobook_resource_fetch_func_t)(void* closure, const char* url);

/**
 * @brief Fetches resource data from a given URL using the default resource fetcher.
 *
 * This function uses a predefined mechanism to fetch resource data from the specified URL and return
 * it as a `plutobook_resource_data_t` object.
 *
 * @param url The URL of the resource to fetch.
 * @return A pointer to a `plutobook_resource_data_t` object containing the fetched content, or `NULL`
 * if the fetch operation fails.
 */
PLUTOBOOK_API plutobook_resource_data_t* plutobook_fetch_url(const char* url);

/**
 * @brief Sets the path to a file containing trusted CA certificates.
 *
 * If not set, no custom CA file is used.
 *
 * @param path Path to the CA certificate bundle file.
 */
PLUTOBOOK_API void plutobook_set_ssl_cainfo(const char* path);

/**
 * @brief Sets the path to a directory containing trusted CA certificates.
 *
 * If not set, no custom CA path is used.
 *
 * @param path Path to the directory with CA certificates.
 */
PLUTOBOOK_API void plutobook_set_ssl_capath(const char* path);

/**
 * @brief Enables or disables SSL peer certificate verification.
 *
 * If not set, verification is enabled by default.
 *
 * @param verify Set to true to verify the peer, false to disable verification.
 */
PLUTOBOOK_API void plutobook_set_ssl_verify_peer(bool verify);

/**
 * @brief Enables or disables SSL host name verification.
 *
 * If not set, verification is enabled by default.
 *
 * @param verify Set to true to verify the host, false to disable verification.
 */
PLUTOBOOK_API void plutobook_set_ssl_verify_host(bool verify);

/**
 * @brief Enables or disables automatic following of HTTP redirects.
 *
 * If not set, following redirects is enabled by default.
 *
 * @param follow Set to true to follow redirects, false to disable.
 */
PLUTOBOOK_API void plutobook_set_http_follow_redirects(bool follow);

/**
 * @brief Sets the maximum number of redirects to follow.
 *
 * If not set, the default maximum is 30.
 *
 * @param amount The maximum number of redirects.
 */
PLUTOBOOK_API void plutobook_set_http_max_redirects(int amount);

/**
 * @brief Sets the maximum time allowed for an HTTP request.
 *
 * If not set, the default timeout is 30 seconds.
 *
 * @param timeout Timeout duration in seconds.
 */
PLUTOBOOK_API void plutobook_set_http_timeout(int timeout);

/**
 * @brief Defines the different media types used for CSS @media queries.
 */
typedef enum _plutobook_media_type {
    PLUTOBOOK_MEDIA_TYPE_PRINT,
    PLUTOBOOK_MEDIA_TYPE_SCREEN
} plutobook_media_type_t;

/**
 * @brief Represents a plutobook document.
 */
typedef struct _plutobook plutobook_t;

/**
 * @brief Creates a new `plutobook_t` object with the specified page size, margins, and media type.
 *
 * @param size The initial page size.
 * @param margins The initial page margins.
 * @param media The media type used for media queries.
 * @return A pointer to the newly created `plutobook_t` object, or `NULL` on failure.
 */
PLUTOBOOK_API plutobook_t* plutobook_create(plutobook_page_size_t size, plutobook_page_margins_t margins, plutobook_media_type_t media);

/**
 * @brief Destroys a `plutobook_t` object and frees all associated resources.
 *
 * @param book A pointer to the `plutobook_t` object to destroy.
 */
PLUTOBOOK_API void plutobook_destroy(plutobook_t* book);

/**
 * @brief Clears the content of the document.
 *
 * @param book A pointer to a `plutobook_t` object.
 */
PLUTOBOOK_API void plutobook_clear_content(plutobook_t* book);

/**
 * @brief Sets the metadata of the PDF document.
 *
 * The `PDF_METADATA_CREATION_DATE` and `PDF_METADATA_MODIFICATION_DATE` values must be in ISO-8601 format: YYYY-MM-DDThh:mm:ss.
 * An optional timezone of the form "[+/-]hh:mm" or "Z" for UTC time can be appended. All other metadata values can be any string.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param metadata The metadata field to set.
 * @param value The value of the metadata field, or `NULL` to unset it.
 */
PLUTOBOOK_API void plutobook_set_metadata(plutobook_t* book, plutobook_pdf_metadata_t metadata, const char* value);

/**
 * @brief Gets the value of the metadata field.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param metadata The metadata field to get.
 * @return The value of the metadata field, or `NULL` if it is not set.
 */
PLUTOBOOK_API const char* plutobook_get_metadata(const plutobook_t* book, plutobook_pdf_metadata_t metadata);

/**
 * @brief Returns the width of the viewport.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return The width of the viewport in pixels.
 */
PLUTOBOOK_API float plutobook_get_viewport_width(const plutobook_t* book);

/**
 * @brief Returns the height of the viewport.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return The height of the viewport in pixels.
 */
PLUTOBOOK_API float plutobook_get_viewport_height(const plutobook_t* book);

/**
 * @brief Returns the width of the document.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return The width of the document in pixels.
 */
PLUTOBOOK_API float plutobook_get_document_width(const plutobook_t* book);

/**
 * @brief Returns the height of the document.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return The height of the document in pixels.
 */
PLUTOBOOK_API float plutobook_get_document_height(const plutobook_t* book);

/**
 * @brief Returns the initial page size.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return The initial page size.
 */
PLUTOBOOK_API plutobook_page_size_t plutobook_get_page_size(const plutobook_t* book);

/**
 * @brief Returns the initial page margins.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return The initial page margins.
 */
PLUTOBOOK_API plutobook_page_margins_t plutobook_get_page_margins(const plutobook_t* book);

/**
 * @brief Returns the media type used for media queries.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return The media type used for media queries.
 */
PLUTOBOOK_API plutobook_media_type_t plutobook_get_media_type(const plutobook_t* book);

/**
 * @brief Returns the number of pages in the document.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return The number of pages in the document.
 */
PLUTOBOOK_API unsigned int plutobook_get_page_count(const plutobook_t* book);

/**
 * @brief Returns the page size at the specified index.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param index The index of the page.
 * @return The size of the page at the specified index.
 */
PLUTOBOOK_API plutobook_page_size_t plutobook_get_page_size_at(const plutobook_t* book, unsigned int index);

/**
 * @brief Loads the document from the specified URL.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param url The URL to load the document from.
 * @param user_style An optional user-defined style to apply.
 * @param user_script An optional user-defined script to run after the document has loaded.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_load_url(plutobook_t* book, const char* url, const char* user_style, const char* user_script);

/**
 * @brief Loads the document from the specified data.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param data The data to load the document from.
 * @param length The length of the data in bytes.
 * @param mime_type The MIME type of the data.
 * @param text_encoding The text encoding of the data.
 * @param user_style An optional user-defined style to apply.
 * @param user_script An optional user-defined script to run after the document has loaded.
 * @param base_url The base URL for resolving relative URLs.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_load_data(plutobook_t* book, const char* data, unsigned int length,
    const char* mime_type, const char* text_encoding, const char* user_style, const char* user_script, const char* base_url);

/**
 * @brief Loads the document from the specified image data.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param data The image data to load the document from.
 * @param length The length of the image data in bytes.
 * @param mime_type The MIME type of the image data.
 * @param text_encoding The text encoding of the image data.
 * @param user_style An optional user-defined style to apply.
 * @param user_script An optional user-defined script to run after the document has loaded.
 * @param base_url The base URL for resolving relative URLs.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_load_image(plutobook_t* book, const char* data, unsigned int length,
    const char* mime_type, const char* text_encoding, const char* user_style, const char* user_script, const char* base_url);

/**
 * @brief Loads the document from the specified XML data.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param data The XML data to load the document from, encoded in UTF-8.
 * @param length The length of the XML data in bytes, or `-1` if null-terminated.
 * @param user_style An optional user-defined style to apply.
 * @param user_script An optional user-defined script to run after the document has loaded.
 * @param base_url The base URL for resolving relative URLs.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_load_xml(plutobook_t* book, const char* data, int length,
    const char* user_style, const char* user_script, const char* base_url);

/**
 * @brief Loads the document from the specified HTML data.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param data The HTML data to load the document from, encoded in UTF-8.
 * @param length The length of the HTML data in bytes, or `-1` if null-terminated.
 * @param user_style An optional user-defined style to apply.
 * @param user_script An optional user-defined script to run after the document has loaded.
 * @param base_url The base URL for resolving relative URLs.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_load_html(plutobook_t* book, const char* data, int length,
    const char* user_style, const char* user_script, const char* base_url);

/**
 * @brief Renders the specified page to the given canvas.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param canvas The canvas to render the page on.
 * @param page_index The index of the page to render.
 */
PLUTOBOOK_API void plutobook_render_page(const plutobook_t* book, plutobook_canvas_t* canvas, unsigned int page_index);

/**
 * @brief Renders the entire document to the given canvas.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param canvas The canvas to render the entire document on.
 */
PLUTOBOOK_API void plutobook_render_document(const plutobook_t* book, plutobook_canvas_t* canvas);

/**
 * @brief Renders a specific rectangular portion of the document to the given canvas.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param canvas The canvas to render the document portion on.
 * @param x The x-coordinate of the top-left corner of the rectangle.
 * @param y The y-coordinate of the top-left corner of the rectangle.
 * @param width The width of the rectangle to render.
 * @param height The height of the rectangle to render.
 */
PLUTOBOOK_API void plutobook_render_document_rect(const plutobook_t* book, plutobook_canvas_t* canvas,
    float x, float y, float width, float height);

/**
 * @brief Writes the entire document to a PDF file.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param filename The file path where the PDF document will be written.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_write_to_pdf(const plutobook_t* book, const char* filename);

/**
 * @brief Writes a range of pages from the document to a PDF file.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param filename The file path where the PDF document will be written.
 * @param page_start The first page in the range to be written (inclusive).
 * @param page_end The last page in the range to be written (inclusive).
 * @param page_step The increment used to advance through the pages in the range.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_write_to_pdf_range(const plutobook_t* book, const char* filename,
    unsigned int page_start, unsigned int page_end, int page_step);

/**
 * @brief Writes the entire document to a PDF stream using a callback function.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param callback A callback function used for writing the PDF stream.
 * @param closure A user-defined pointer passed to the callback function for additional data.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_write_to_pdf_stream(const plutobook_t* book, plutobook_stream_write_func_t callback, void* closure);

/**
 * @brief Writes a specified range of pages from the document to a PDF stream using a callback function.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param callback A callback function used for writing the PDF stream.
 * @param closure A user-defined pointer passed to the callback function for additional data.
 * @param page_start The first page in the range to be written (inclusive).
 * @param page_end The last page in the range to be written (inclusive).
 * @param page_step The increment used to advance through the pages in the range.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_write_to_pdf_stream_range(const plutobook_t* book,
    plutobook_stream_write_func_t callback, void* closure, unsigned int page_start, unsigned int page_end, int page_step);

PLUTOBOOK_API bool plutobook_write_to_image(const plutobook_t* book, const char* filename,
    int width, int height, plutobook_image_format_t format, int quality);
PLUTOBOOK_API bool plutobook_write_to_image_stream(const plutobook_t* book,
    plutobook_stream_write_func_t write_func, void* closure,
    int width, int height, plutobook_image_format_t format, int quality);

/**
 * @brief Sets a custom resource fetcher callback for the document.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param callback A function pointer to the custom resource fetch callback.
 * @param closure A pointer to user-defined data to pass to the callback function.
 */
PLUTOBOOK_API void plutobook_set_custom_resource_fetcher(plutobook_t* book,
    plutobook_resource_fetch_func_t fetch_func, void* closure);

/**
 * @brief Gets the custom resource fetcher callback set for the document.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return A function pointer to the custom resource fetch callback, or `NULL` if no callback is set.
 */
PLUTOBOOK_API plutobook_resource_fetch_func_t plutobook_get_custom_resource_fetch_func(const plutobook_t* book);

/**
 * @brief Gets the user-defined closure data passed to the custom resource fetcher callback.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return A pointer to the closure data, or `NULL` if no closure is set.
 */
PLUTOBOOK_API void* plutobook_get_custom_resource_fetch_closure(const plutobook_t* book);

/**
 * @brief Sets the error message for the current thread.
 *
 * It replaces any previously set error message for the current thread.
 *
 * @param format A `printf`-style format string specifying the error message.
 * @param ... Arguments corresponding to the format string.
 */
PLUTOBOOK_API void plutobook_set_error_message(const char* format, ...) PLUTOBOOK_PRINTF_FORMAT(1, 2);

/**
 * @brief Retrieves the last error message that occurred on the current thread.
 *
 * This function returns a message describing the most recent error that occurred
 * in the current thread as set by `plutobook_set_error_message()`. If multiple errors
 * occur before this function is called, only the most recent message is returned.
 *
 * @note This function does not indicate whether an error has occurred.
 * You must check the return values of PlutoBook API functions to determine if an
 * operation failed. Do not rely solely on `plutobook_get_error_message()` to detect errors.
 *
 * @note PlutoBook does not clear the error message on successful API calls. It is your
 * responsibility to check return values and determine when to clear or ignore the message.
 *
 * @note Error messages are stored in thread-local storage. An error message set in one thread
 * will not interfere with messages or behavior in another thread.
 *
 * @return A pointer to the current error message string.
 */
PLUTOBOOK_API const char* plutobook_get_error_message(void);

/**
 * @brief Clears any previously set error message for the current thread.
 */
PLUTOBOOK_API void plutobook_clear_error_message(void);

/**
 * @brief Sets the `FONTCONFIG_PATH` environment variable for the current process.
 *
 * This function specifies the directory that Fontconfig should use to locate
 * its configuration files.
 *
 * @param path A null-terminated string specifying the directory containing Fontconfig
 * configuration files.
 *
 * @note This function must be called before creating any `plutobook_t` instance
 * to ensure that Fontconfig uses the specified configuration path.
 */
PLUTOBOOK_API void plutobook_set_fontconfig_path(const char* path);

#ifdef __cplusplus
}
#endif

#endif // PLUTOBOOK_H
