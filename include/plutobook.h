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

/**
 * @brief A callback that writes a block of output data.
 *
 * @param closure The user-defined pointer given with the callback.
 * @param data The data to write.
 * @param length The length of the data in bytes.
 * @return `true` on success, or `false` to stop writing and report a failure.
 */
typedef bool (*plutobook_stream_write_func_t)(void* closure, const void* data, unsigned int length);

/**
 * @brief A callback that closes the output once everything has been written.
 *
 * @param closure The user-defined pointer given with the callback.
 * @return `true` on success, or `false` to report a failure.
 */
typedef bool (*plutobook_stream_close_func_t)(void* closure);

/**
 * @brief A surface that pages and documents are rendered onto.
 *
 * Coordinates are in user units: the current transformation matrix maps them to the
 * surface, with the y-axis pointing down.
 */
typedef struct _plutogfx_canvas plutogfx_canvas_t;
typedef plutogfx_canvas_t plutobook_canvas_t;

/**
 * @brief Destroys a canvas. A PDF canvas is finished first if `plutobook_pdf_canvas_finish` has not been called.
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object, or `NULL`.
 */
PLUTOBOOK_API void plutobook_canvas_destroy(plutobook_canvas_t* canvas);

/**
 * @brief Translates the coordinate system.
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object.
 * @param tx The horizontal translation.
 * @param ty The vertical translation.
 */
PLUTOBOOK_API void plutobook_canvas_translate(plutobook_canvas_t* canvas, float tx, float ty);

/**
 * @brief Scales the coordinate system.
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object.
 * @param sx The horizontal scale factor.
 * @param sy The vertical scale factor.
 */
PLUTOBOOK_API void plutobook_canvas_scale(plutobook_canvas_t* canvas, float sx, float sy);

/**
 * @brief Rotates the coordinate system.
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object.
 * @param angle The rotation angle in radians. Positive angles rotate clockwise, since the y-axis points down.
 */
PLUTOBOOK_API void plutobook_canvas_rotate(plutobook_canvas_t* canvas, float angle);

/**
 * @brief Multiplies the current transformation matrix by the given matrix.
 *
 * The matrix maps a point (x, y) to (a * x + c * y + e, b * x + d * y + f).
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object.
 * @param a The horizontal scale.
 * @param b The vertical skew.
 * @param c The horizontal skew.
 * @param d The vertical scale.
 * @param e The horizontal translation.
 * @param f The vertical translation.
 */
PLUTOBOOK_API void plutobook_canvas_transform(plutobook_canvas_t* canvas, float a, float b, float c, float d, float e, float f);

/**
 * @brief Replaces the current transformation matrix with the given matrix.
 *
 * The matrix maps a point (x, y) to (a * x + c * y + e, b * x + d * y + f).
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object.
 * @param a The horizontal scale.
 * @param b The vertical skew.
 * @param c The horizontal skew.
 * @param d The vertical scale.
 * @param e The horizontal translation.
 * @param f The vertical translation.
 */
PLUTOBOOK_API void plutobook_canvas_set_matrix(plutobook_canvas_t* canvas, float a, float b, float c, float d, float e, float f);

/**
 * @brief Resets the current transformation matrix to the identity matrix.
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object.
 */
PLUTOBOOK_API void plutobook_canvas_reset_matrix(plutobook_canvas_t* canvas);

/**
 * @brief Intersects the current clip with a rectangle, given in user units.
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object.
 * @param x The x-coordinate of the top-left corner of the rectangle.
 * @param y The y-coordinate of the top-left corner of the rectangle.
 * @param width The width of the rectangle.
 * @param height The height of the rectangle.
 */
PLUTOBOOK_API void plutobook_canvas_clip_rect(plutobook_canvas_t* canvas, float x, float y, float width, float height);

/**
 * @brief Replaces everything inside the current clip with a color.
 *
 * The existing content is replaced, not blended with the color, and the current
 * transformation matrix is ignored. Components range from 0 to 1.
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object.
 * @param red The red component.
 * @param green The green component.
 * @param blue The blue component.
 * @param alpha The alpha component.
 */
PLUTOBOOK_API void plutobook_canvas_clear_surface(plutobook_canvas_t* canvas, float red, float green, float blue, float alpha);

/**
 * @brief Saves the current transformation matrix and clip.
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object.
 */
PLUTOBOOK_API void plutobook_canvas_save_state(plutobook_canvas_t* canvas);

/**
 * @brief Restores the most recently saved transformation matrix and clip.
 *
 * @param canvas A pointer to a `plutobook_canvas_t` object.
 */
PLUTOBOOK_API void plutobook_canvas_restore_state(plutobook_canvas_t* canvas);

/**
 * @brief Creates a canvas that renders into an in-memory image, cleared to transparent.
 *
 * @param width The width in pixels.
 * @param height The height in pixels.
 * @return A new canvas, or `NULL` if the size is invalid or the library was built without cairo.
 */
PLUTOBOOK_API plutobook_canvas_t* plutobook_image_canvas_create(int width, int height);

/**
 * @brief Gets the pixel data of an image canvas.
 *
 * Pixels are 32-bit premultiplied ARGB in native byte order (B, G, R, A in memory on
 * little-endian machines). There are `height` rows, `stride` bytes apart.
 *
 * @param canvas A pointer to an image canvas, or `NULL`.
 * @return A pointer to the first row, or `NULL` if `canvas` is `NULL`.
 */
PLUTOBOOK_API const unsigned char* plutobook_image_canvas_get_data(const plutobook_canvas_t* canvas);

/**
 * @brief Gets the width of an image canvas in pixels.
 *
 * @param canvas A pointer to an image canvas.
 */
PLUTOBOOK_API int plutobook_image_canvas_get_width(const plutobook_canvas_t* canvas);

/**
 * @brief Gets the height of an image canvas in pixels.
 *
 * @param canvas A pointer to an image canvas.
 */
PLUTOBOOK_API int plutobook_image_canvas_get_height(const plutobook_canvas_t* canvas);

/**
 * @brief Gets the number of bytes between the start of one row and the next.
 *
 * @param canvas A pointer to an image canvas.
 */
PLUTOBOOK_API int plutobook_image_canvas_get_stride(const plutobook_canvas_t* canvas);

/**
 * @brief Defines the image formats for encoding.
 *
 * WebP is only available if the library was built with WebP support.
 */
typedef enum _plutobook_image_format {
    PLUTOBOOK_IMAGE_FORMAT_PNG,
    PLUTOBOOK_IMAGE_FORMAT_JPEG,
    PLUTOBOOK_IMAGE_FORMAT_WEBP
} plutobook_image_format_t;

/**
 * @brief Encodes an image canvas and writes it to a file.
 *
 * @param canvas A pointer to an image canvas.
 * @param filename The path of the file to write.
 * @param format The image format to encode.
 * @param quality The encoding quality: 1 to 100 for JPEG, 0 to 100 for WebP. Ignored for PNG.
 * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
 */
PLUTOBOOK_API bool plutobook_image_canvas_write_to_file(const plutobook_canvas_t* canvas,
    const char* filename, plutobook_image_format_t format, int quality);

/**
 * @brief Encodes an image canvas and writes it through a callback.
 *
 * @param canvas A pointer to an image canvas.
 * @param write_func The function called with each block of encoded data.
 * @param closure A user-defined pointer passed to `write_func`.
 * @param format The image format to encode.
 * @param quality The encoding quality: 1 to 100 for JPEG, 0 to 100 for WebP. Ignored for PNG.
 * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
 */
PLUTOBOOK_API bool plutobook_image_canvas_write_to_stream(const plutobook_canvas_t* canvas,
    plutobook_stream_write_func_t write_func, void* closure,
    plutobook_image_format_t format, int quality);

/**
 * @brief Writes an image canvas to a PNG file. The same as `plutobook_image_canvas_write_to_file` with `PLUTOBOOK_IMAGE_FORMAT_PNG`.
 */
PLUTOBOOK_API bool plutobook_image_canvas_write_to_png(const plutobook_canvas_t* canvas, const char* filename);

/**
 * @brief Writes an image canvas as PNG through a callback. The same as `plutobook_image_canvas_write_to_stream` with `PLUTOBOOK_IMAGE_FORMAT_PNG`.
 */
PLUTOBOOK_API bool plutobook_image_canvas_write_to_png_stream(const plutobook_canvas_t* canvas,
    plutobook_stream_write_func_t write_func, void* closure);

/**
 * @brief Defines the PDF/A conformance profiles.
 */
typedef enum _plutobook_pdf_profile {
    PLUTOBOOK_PDF_PROFILE_NONE,
    PLUTOBOOK_PDF_PROFILE_A_2B,
    PLUTOBOOK_PDF_PROFILE_A_3B
} plutobook_pdf_profile_t;

/**
 * @brief Creates a canvas that writes a PDF document to a file.
 *
 * @param filename The path of the file to write.
 * @param profile The PDF/A conformance profile.
 * @return A new canvas, or `NULL` if the file cannot be opened.
 */
PLUTOBOOK_API plutobook_canvas_t* plutobook_pdf_canvas_create(const char* filename, plutobook_pdf_profile_t profile);

/**
 * @brief Creates a canvas that writes a PDF document through callbacks.
 *
 * @param write_func The function called with each block of PDF data.
 * @param close_func The function called once the document is finished, or `NULL`.
 * @param closure A user-defined pointer passed to both functions.
 * @param profile The PDF/A conformance profile.
 * @return A new canvas, or `NULL` on failure.
 */
PLUTOBOOK_API plutobook_canvas_t* plutobook_pdf_canvas_create_for_stream(plutobook_stream_write_func_t write_func,
    plutobook_stream_close_func_t close_func, void* closure, plutobook_pdf_profile_t profile);

/**
 * @brief Begins a new page, ending the current page first if one is open.
 *
 * @param canvas A pointer to a PDF canvas.
 * @param size The size of the page.
 * @param resolution The number of user units per inch. 96 makes one unit one CSS pixel.
 */
PLUTOBOOK_API void plutobook_pdf_canvas_begin_page(plutobook_canvas_t* canvas, plutobook_page_size_t size, int resolution);

/**
 * @brief Ends the current page.
 *
 * @param canvas A pointer to a PDF canvas.
 */
PLUTOBOOK_API void plutobook_pdf_canvas_end_page(plutobook_canvas_t* canvas);

/**
 * @brief Ends the current page, writes the rest of the document and closes the output.
 *
 * Nothing drawn after this is written. Calling it again only returns the result.
 *
 * @param canvas A pointer to a PDF canvas.
 * @return `true` if the whole document was written and closed, or `false` on failure,
 * with the reason in `plutobook_get_error_message()`.
 */
PLUTOBOOK_API bool plutobook_pdf_canvas_finish(plutobook_canvas_t* canvas);

/**
 * @brief Defines the PDF document metadata fields.
 */
typedef enum _plutobook_pdf_metadata {
    PLUTOBOOK_PDF_METADATA_TITLE,
    PLUTOBOOK_PDF_METADATA_AUTHOR,
    PLUTOBOOK_PDF_METADATA_SUBJECT,
    PLUTOBOOK_PDF_METADATA_KEYWORDS,
    PLUTOBOOK_PDF_METADATA_CREATOR,
    PLUTOBOOK_PDF_METADATA_CREATION_DATE,
    PLUTOBOOK_PDF_METADATA_MODIFICATION_DATE
} plutobook_pdf_metadata_t;

/**
 * @brief Sets a metadata field of the PDF document.
 *
 * Metadata is written when the document is finished, so it can be set at any time before.
 * `PLUTOBOOK_PDF_METADATA_CREATION_DATE` and `PLUTOBOOK_PDF_METADATA_MODIFICATION_DATE` are in
 * ISO-8601 format: YYYY-MM-DD, YYYY-MM-DDThh:mm or YYYY-MM-DDThh:mm:ss. A date with a time can
 * end with "Z" for UTC, or with an offset such as "+01:00". A creation date that is not set
 * is written as the current time.
 *
 * @param canvas A pointer to a PDF canvas.
 * @param meta The metadata field to set.
 * @param value The value of the field, or `NULL` to remove it.
 */
PLUTOBOOK_API void plutobook_pdf_canvas_set_metadata(plutobook_canvas_t* canvas, plutobook_pdf_metadata_t meta, const char* value);

/**
 * @brief Sets the compression level for content streams.
 *
 * @param canvas A pointer to a PDF canvas.
 * @param level From 0 (no compression) to 9 (smallest output), or -1 for zlib's default.
 */
PLUTOBOOK_API void plutobook_pdf_canvas_set_compression_level(plutobook_canvas_t* canvas, int level);

/**
 * @brief Sets the quality for images.
 *
 * @param canvas A pointer to a PDF canvas.
 * @param quality From 0 (smallest output) to 100 (best quality). 100, the default,
 *                keeps images as they are; lower values re-encode opaque images as JPEG when that is smaller.
 */
PLUTOBOOK_API void plutobook_pdf_canvas_set_image_quality(plutobook_canvas_t* canvas, int quality);

/**
 * @brief A callback that releases user data.
 *
 * @param closure The user-defined pointer given with the callback.
 */
typedef void (*plutobook_destroy_func_t)(void* closure);

/**
 * @brief A reference-counted block of resource content with its MIME type and text encoding.
 */
typedef struct _plutobook_resource_data plutobook_resource_data_t;

/**
 * @brief Creates resource data by copying the provided content.
 *
 * @param content The content of the resource.
 * @param content_length The length of the content in bytes.
 * @param mime_type The MIME type of the content, or `NULL`.
 * @param text_encoding The text encoding of the content, or `NULL`.
 * @return A new `plutobook_resource_data_t` object, or `NULL` on failure.
 */
PLUTOBOOK_API plutobook_resource_data_t* plutobook_resource_data_create(const void* content, unsigned int content_length,
    const char* mime_type, const char* text_encoding);

/**
 * @brief Creates resource data that uses the provided content without copying it.
 *
 * `content` must stay valid until `destroy_func` is called with `closure`, which happens
 * when the last reference is destroyed. If creation fails, `destroy_func` is called
 * before this function returns.
 *
 * @param content The content of the resource.
 * @param content_length The length of the content in bytes.
 * @param mime_type The MIME type of the content, or `NULL`.
 * @param text_encoding The text encoding of the content, or `NULL`.
 * @param destroy_func Called with `closure` to release the content, or `NULL`.
 * @param closure A user-defined pointer passed to `destroy_func`.
 * @return A new `plutobook_resource_data_t` object, or `NULL` on failure.
 */
PLUTOBOOK_API plutobook_resource_data_t* plutobook_resource_data_create_without_copy(const void* content, unsigned int content_length,
    const char* mime_type, const char* text_encoding, plutobook_destroy_func_t destroy_func, void* closure);

/**
 * @brief Adds a reference to resource data.
 *
 * @param resource A pointer to a `plutobook_resource_data_t` object, or `NULL`.
 * @return `resource`.
 */
PLUTOBOOK_API plutobook_resource_data_t* plutobook_resource_data_reference(plutobook_resource_data_t* resource);

/**
 * @brief Removes a reference to resource data, and frees it when the last reference is removed.
 *
 * @param resource A pointer to a `plutobook_resource_data_t` object, or `NULL`.
 */
PLUTOBOOK_API void plutobook_resource_data_destroy(plutobook_resource_data_t* resource);

/**
 * @brief Gets the number of references to resource data.
 *
 * @param resource A pointer to a `plutobook_resource_data_t` object.
 * @return The reference count, or 0 if `resource` is `NULL`.
 */
PLUTOBOOK_API unsigned int plutobook_resource_data_get_reference_count(const plutobook_resource_data_t* resource);

/**
 * @brief Gets the content of the resource.
 *
 * @param resource A pointer to a `plutobook_resource_data_t` object.
 * @return The content of the resource.
 */
PLUTOBOOK_API const void* plutobook_resource_data_get_content(const plutobook_resource_data_t* resource);

/**
 * @brief Gets the length of the resource content.
 *
 * @param resource A pointer to a `plutobook_resource_data_t` object.
 * @return The length of the content in bytes.
 */
PLUTOBOOK_API unsigned int plutobook_resource_data_get_content_length(const plutobook_resource_data_t* resource);

/**
 * @brief Gets the MIME type of the resource content.
 *
 * @param resource A pointer to a `plutobook_resource_data_t` object.
 * @return The MIME type, or an empty string if none was given.
 */
PLUTOBOOK_API const char* plutobook_resource_data_get_mime_type(const plutobook_resource_data_t* resource);

/**
 * @brief Gets the text encoding of the resource content.
 *
 * @param resource A pointer to a `plutobook_resource_data_t` object.
 * @return The text encoding, or an empty string if none was given.
 */
PLUTOBOOK_API const char* plutobook_resource_data_get_text_encoding(const plutobook_resource_data_t* resource);

/**
 * @brief Defines a callback type for fetching resource data from a URL.
 *
 * The callback should return a pointer to a `plutobook_resource_data_t` object, which contains the
 * content fetched from the given URL. On failure, it should set the reason with
 * `plutobook_set_error_message()` before returning `NULL`. The failing load adds the URL.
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
 * `PLUTOBOOK_PDF_METADATA_CREATION_DATE` and `PLUTOBOOK_PDF_METADATA_MODIFICATION_DATE` are in
 * ISO-8601 format: YYYY-MM-DD, YYYY-MM-DDThh:mm or YYYY-MM-DDThh:mm:ss. A date with a time can
 * end with "Z" for UTC, or with an offset such as "+01:00". A creation date that is not set
 * is written as the current time.
 * All other fields can be any string.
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
 * @brief Sets the compression level for PDF content streams.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param level From 0 (no compression) to 9 (smallest output), or -1 for zlib's default.
 */
PLUTOBOOK_API void plutobook_set_compression_level(plutobook_t* book, int level);

/**
 * @brief Gets the compression level for PDF content streams.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return The compression level, -1 by default.
 */
PLUTOBOOK_API int plutobook_get_compression_level(const plutobook_t* book);

/**
 * @brief Sets the quality for images in PDF output.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param quality From 0 (smallest output) to 100 (best quality). 100, the default,
 *                keeps images as they are; lower values re-encode opaque images as JPEG when that is smaller.
 */
PLUTOBOOK_API void plutobook_set_image_quality(plutobook_t* book, int quality);

/**
 * @brief Gets the quality for images in PDF output.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @return The image quality, 100 by default.
 */
PLUTOBOOK_API int plutobook_get_image_quality(const plutobook_t* book);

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
 * @param user_style A style sheet applied on top of the document's styles, or `NULL`.
 * @param user_script A script run after the document has loaded, or `NULL`.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_load_url(plutobook_t* book, const char* url, const char* user_style, const char* user_script);

/**
 * @brief Loads the document from the specified data.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param data The data to load the document from.
 * @param length The length of the data in bytes.
 * @param mime_type The MIME type of the data, or `NULL`.
 * @param text_encoding The text encoding of the data, or `NULL` to detect it.
 * @param user_style A style sheet applied on top of the document's styles, or `NULL`.
 * @param user_script A script run after the document has loaded, or `NULL`.
 * @param base_url The URL that relative URLs are resolved against, or `NULL`.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_load_data(plutobook_t* book, const void* data, unsigned int length,
    const char* mime_type, const char* text_encoding, const char* user_style, const char* user_script, const char* base_url);

/**
 * @brief Loads the document from the specified image data.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param data The image data to load the document from.
 * @param length The length of the image data in bytes.
 * @param mime_type The MIME type of the image data, or `NULL`.
 * @param text_encoding The text encoding, used only for SVG images, or `NULL`.
 * @param user_style A style sheet applied on top of the document's styles, or `NULL`.
 * @param user_script A script run after the document has loaded, or `NULL`.
 * @param base_url The URL that relative URLs are resolved against, or `NULL`.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_load_image(plutobook_t* book, const void* data, unsigned int length,
    const char* mime_type, const char* text_encoding, const char* user_style, const char* user_script, const char* base_url);

/**
 * @brief Loads the document from the specified XML data.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param data The XML data to load the document from, encoded in UTF-8.
 * @param length The length of the XML data in bytes, or `-1` if null-terminated.
 * @param user_style A style sheet applied on top of the document's styles, or `NULL`.
 * @param user_script A script run after the document has loaded, or `NULL`.
 * @param base_url The URL that relative URLs are resolved against, or `NULL`.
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
 * @param user_style A style sheet applied on top of the document's styles, or `NULL`.
 * @param user_script A script run after the document has loaded, or `NULL`.
 * @param base_url The URL that relative URLs are resolved against, or `NULL`.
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
 * @brief Writes the entire document to a PDF through a callback.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param write_func The function called with each block of PDF data.
 * @param closure A user-defined pointer passed to `write_func`.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_write_to_pdf_stream(const plutobook_t* book, plutobook_stream_write_func_t write_func, void* closure);

/**
 * @brief Writes a range of pages from the document to a PDF through a callback.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param write_func The function called with each block of PDF data.
 * @param closure A user-defined pointer passed to `write_func`.
 * @param page_start The first page in the range to be written (inclusive).
 * @param page_end The last page in the range to be written (inclusive).
 * @param page_step The increment used to advance through the pages in the range.
 * @return `true` on success, or `false` on failure.
 */
PLUTOBOOK_API bool plutobook_write_to_pdf_stream_range(const plutobook_t* book,
    plutobook_stream_write_func_t write_func, void* closure, unsigned int page_start, unsigned int page_end, int page_step);

/**
 * @brief Renders the whole document, unpaginated, to an image file.
 *
 * If `width` and `height` are both 0 or less, the image is the document's size in CSS
 * pixels. If only one is given, the other keeps the document's aspect ratio. If both
 * are given, the document is stretched to fit.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param filename The path of the image file to write.
 * @param width The image width in pixels, or 0 or less to work it out.
 * @param height The image height in pixels, or 0 or less to work it out.
 * @param format The image format to encode.
 * @param quality The encoding quality: 1 to 100 for JPEG, 0 to 100 for WebP. Ignored for PNG.
 * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
 */
PLUTOBOOK_API bool plutobook_write_to_image(const plutobook_t* book, const char* filename,
    int width, int height, plutobook_image_format_t format, int quality);

/**
 * @brief Renders the whole document to an image written through a callback. See `plutobook_write_to_image`.
 *
 * @param write_func The function called with each block of encoded data.
 * @param closure A user-defined pointer passed to `write_func`.
 */
PLUTOBOOK_API bool plutobook_write_to_image_stream(const plutobook_t* book,
    plutobook_stream_write_func_t write_func, void* closure,
    int width, int height, plutobook_image_format_t format, int quality);

/**
 * @brief Renders the whole document to a PNG file. The same as `plutobook_write_to_image` with `PLUTOBOOK_IMAGE_FORMAT_PNG`.
 */
PLUTOBOOK_API bool plutobook_write_to_png(const plutobook_t* book, const char* filename, int width, int height);

/**
 * @brief Renders the whole document as PNG through a callback. The same as `plutobook_write_to_image_stream` with `PLUTOBOOK_IMAGE_FORMAT_PNG`.
 */
PLUTOBOOK_API bool plutobook_write_to_png_stream(const plutobook_t* book,
    plutobook_stream_write_func_t write_func, void* closure, int width, int height);

/**
 * @brief Sets a custom function the book uses to fetch external resources.
 *
 * Pass `NULL` as `fetch_func` to use the default fetcher, `plutobook_fetch_url`.
 * `closure` must stay valid for as long as the book uses this fetcher.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param fetch_func The function called for each resource URL, or `NULL`.
 * @param closure A user-defined pointer passed to `fetch_func`.
 */
PLUTOBOOK_API void plutobook_set_custom_resource_fetcher(plutobook_t* book,
    plutobook_resource_fetch_func_t fetch_func, void* closure);

/**
 * @brief Gets the custom function the book uses to fetch external resources.
 *
 * @param book A pointer to a `plutobook_t` object.
 * @param closure If not `NULL`, receives the closure set with the function.
 * @return The custom fetch function, or `NULL` if the book uses the default fetcher.
 */
PLUTOBOOK_API plutobook_resource_fetch_func_t plutobook_get_custom_resource_fetcher(const plutobook_t* book, void** closure);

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
 * @brief Adds the fonts in a file to the fonts PlutoBook can use.
 *
 * Every face in the file is added, including each face of a font collection. The added
 * fonts are available to `font-family`, generic families and fallback, alongside the
 * fonts installed on the system. An added face wins over an installed face of the same
 * family and style.
 *
 * @param filename Path to a `.ttf`, `.otf`, `.ttc` or `.otc` file.
 * @return The number of faces added, or 0 on failure.
 */
PLUTOBOOK_API int plutobook_add_font_file(const char* filename);

/**
 * @brief Adds every font file in a directory and its subdirectories.
 *
 * @param dirname Path to the directory.
 * @return The number of faces added.
 */
PLUTOBOOK_API int plutobook_add_font_dir(const char* dirname);

#define PLUTOBOOK_GENERIC_FONT_FAMILY_SANS_SERIF "sans-serif"
#define PLUTOBOOK_GENERIC_FONT_FAMILY_SERIF "serif"
#define PLUTOBOOK_GENERIC_FONT_FAMILY_MONOSPACE "monospace"
#define PLUTOBOOK_GENERIC_FONT_FAMILY_CURSIVE "cursive"
#define PLUTOBOOK_GENERIC_FONT_FAMILY_FANTASY "fantasy"
#define PLUTOBOOK_GENERIC_FONT_FAMILY_EMOJI "emoji"

/**
 * @brief Sets the family that a generic family stands for.
 *
 * @param generic One of the `PLUTOBOOK_GENERIC_FONT_FAMILY_*` names.
 * @param family The family to use, or NULL to restore the default choice.
 * @return false if `generic` is not a generic family.
 */
PLUTOBOOK_API bool plutobook_set_generic_font_family(const char* generic, const char* family);

#ifdef __cplusplus
}
#endif

#endif // PLUTOBOOK_H
