/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_HPP
#define PLUTOBOOK_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "plutobook.h"

namespace plutobook {

/**
 * This constant defines an index that is guaranteed to be greater than any valid page count.
 * It is typically used as a sentinel value to represent an unbounded upper limit or the
 * maximum possible value, indicating that no specific upper bound is set.
 */
constexpr uint32_t kMaxPageCount = PLUTOBOOK_MAX_PAGE_COUNT;

/**
 * This constant defines an index that is guaranteed to be less than any valid page count.
 * It is typically used as a sentinel value to represent an unbounded lower limit or the
 * minimum possible value, indicating that no specific lower bound is set.
 */
constexpr uint32_t kMinPageCount = PLUTOBOOK_MIN_PAGE_COUNT;

/**
 * @brief The PageSize class represents the dimensions of a page in points (1/72 inch).
 */
class PageSize {
public:
    /**
     * @brief Constructs a PageSize object with width and height set to 0.
     */
    constexpr PageSize() = default;

    /**
     * @brief Constructs a PageSize object from a `plutobook_page_size_t` object.
     *
     * @param size A `plutobook_page_size_t` object.
     */
    constexpr PageSize(plutobook_page_size_t size) : PageSize(size.width, size.height) {}

    /**
     * @brief Constructs a PageSize object with the same width and height.
     *
     * @param size The value to set for both width and height in points.
     */
    constexpr explicit PageSize(float size) : PageSize(size, size) {}

    /**
     * @brief Constructs a PageSize object with the specified width and height.
     *
     * @param width The width of the page in points.
     * @param height The height of the page in points.
     */
    constexpr PageSize(float width, float height) : m_width(width), m_height(height) {}

    /**
     * @brief Sets the width of the page.
     *
     * @param width The width of the page in points.
     */
    constexpr void setWidth(float width) { m_width = width; }

    /**
     * @brief Sets the height of the page.
     *
     * @param height The height of the page in points.
     */
    constexpr void setHeight(float height) { m_height = height; }

    /**
     * @brief Gets the width of the page.
     *
     * @return The width of the page in points.
     */
    constexpr float width() const { return m_width; }

    /**
     * @brief Gets the height of the page.
     *
     * @return The height of the page in points.
     */
    constexpr float height() const { return m_height; }

    /**
     * @brief Returns the page size in landscape orientation.
     *
     * @return A `PageSize` object in landscape orientation.
     */
    constexpr PageSize landscape() const;

    /**
     * @brief Returns the page size in portrait orientation.
     *
     * @return A `PageSize` object in portrait orientation.
     */
    constexpr PageSize portrait() const;

    /**
     * @brief Converts the `PageSize` object to a `plutobook_page_size_t` object.
     *
     * @return A `plutobook_page_size_t` object with the same width and height values.
     */
    constexpr operator plutobook_page_size_t() const { return PLUTOBOOK_MAKE_PAGE_SIZE(m_width, m_height); }

    static const PageSize A3;     ///< Represents the A3 page size (297 x 420 mm).
    static const PageSize A4;     ///< Represents the A4 page size (210 x 297 mm).
    static const PageSize A5;     ///< Represents the A5 page size (148 x 210 mm).
    static const PageSize B4;     ///< Represents the B4 page size (250 x 353 mm).
    static const PageSize B5;     ///< Represents the B5 page size (176 x 250 mm).
    static const PageSize Letter; ///< Represents the Letter page size (8.5 x 11 inches).
    static const PageSize Legal;  ///< Represents the Legal page size (8.5 x 14 inches).
    static const PageSize Ledger; ///< Represents the Ledger page size (11 x 17 inches).

private:
    float m_width{0};
    float m_height{0};
};

constexpr PageSize PageSize::landscape() const
{
    if(m_width < m_height)
        return PageSize(m_height, m_width);
    return PageSize(m_width, m_height);
}

constexpr PageSize PageSize::portrait() const
{
    if(m_width > m_height)
        return PageSize(m_height, m_width);
    return PageSize(m_width, m_height);
}

inline const PageSize PageSize::A3 = PLUTOBOOK_PAGE_SIZE_A3;
inline const PageSize PageSize::A4 = PLUTOBOOK_PAGE_SIZE_A4;
inline const PageSize PageSize::A5 = PLUTOBOOK_PAGE_SIZE_A5;
inline const PageSize PageSize::B4 = PLUTOBOOK_PAGE_SIZE_B4;
inline const PageSize PageSize::B5 = PLUTOBOOK_PAGE_SIZE_B5;
inline const PageSize PageSize::Letter = PLUTOBOOK_PAGE_SIZE_LETTER;
inline const PageSize PageSize::Legal = PLUTOBOOK_PAGE_SIZE_LEGAL;
inline const PageSize PageSize::Ledger = PLUTOBOOK_PAGE_SIZE_LEDGER;

/**
 * @brief The PageMargins class represents the margins of a page in points (1/72 inch).
 */
class PageMargins {
public:
    /**
     * @brief Constructs a PageMargins object with all margins set to 0.
     */
    constexpr PageMargins() = default;

    /**
     * @brief Constructs a PageMargins object from a `plutobook_page_margins_t` object.
     *
     * @param margins A `plutobook_page_margins_t` object.
     */
    constexpr PageMargins(plutobook_page_margins_t margins)
        : PageMargins(margins.top, margins.right, margins.bottom, margins.left)
    {}

    /**
     * @brief Constructs a PageMargins object with the same margin on all sides.
     *
     * @param margin The margin value to apply to all four sides in points.
     */
    constexpr explicit PageMargins(float margin)
        : PageMargins(margin, margin, margin, margin)
    {}

    /**
     * @brief Constructs a PageMargins object with vertical and horizontal margins.
     *
     * @param vertical The margin for the top and bottom sides, in points.
     * @param horizontal The margin for the left and right sides, in points.
     */
    constexpr PageMargins(float vertical, float horizontal)
        : PageMargins(vertical, horizontal, vertical, horizontal)
    {}

    /**
     * @brief Constructs a PageMargins object with separate top and bottom margins and a shared horizontal margin.
     *
     * @param top The margin for the top side, in points.
     * @param horizontal The margin for the left and right sides, in points.
     * @param bottom The margin for the bottom side, in points.
     */
    constexpr PageMargins(float top, float horizontal, float bottom)
        : PageMargins(top, horizontal, bottom, horizontal)
    {}

    /**
     * @brief Constructs a PageMargins object with specific margins for each side.
     *
     * @param top The margin for the top side, in points.
     * @param right The margin for the right side, in points.
     * @param bottom The margin for the bottom side, in points.
     * @param left The margin for the left side, in points.
     */
    constexpr PageMargins(float top, float right, float bottom, float left)
        : m_top(top), m_right(right), m_bottom(bottom), m_left(left)
    {}

    /**
     * @brief Sets the top margin.
     *
     * @param top The margin value for the top side, in points.
     */
    constexpr void setTop(float top) { m_top = top; }

    /**
     * @brief Sets the right margin.
     *
     * @param right The margin value for the right side, in points.
     */
    constexpr void setRight(float right) { m_right = right; }

    /**
     * @brief Sets the bottom margin.
     *
     * @param bottom The margin value for the bottom side, in points.
     */
    constexpr void setBottom(float bottom) { m_bottom = bottom; }

    /**
     * @brief Sets the left margin.
     *
     * @param left The margin value for the left side, in points.
     */
    constexpr void setLeft(float left) { m_left = left; }

    /**
     * @brief Gets the top margin.
     *
     * @return The margin value for the top side, in points.
     */
    constexpr float top() const { return m_top; }

    /**
     * @brief Gets the right margin.
     *
     * @return The margin value for the right side, in points.
     */
    constexpr float right() const { return m_right; }

    /**
     * @brief Gets the bottom margin.
     *
     * @return The margin value for the bottom side, in points.
     */
    constexpr float bottom() const { return m_bottom; }

    /**
     * @brief Gets the left margin.
     *
     * @return The margin value for the left side, in points.
     */
    constexpr float left() const { return m_left; }

    /**
     * @brief Converts the `PageMargins` object to a `plutobook_page_margins_t` object.
     *
     * @return A `plutobook_page_margins_t` object with the same margin values.
     */
    constexpr operator plutobook_page_margins_t() const {
        return PLUTOBOOK_MAKE_PAGE_MARGINS(m_top, m_right, m_bottom, m_left);
    }

    /**
     * @brief Represents page margins with zero dimensions on all sides.
     *
     * - Top: 0 points
     * - Right: 0 points
     * - Bottom: 0 points
     * - Left: 0 points
     */
    static const PageMargins None;

    /**
     * @brief Represents normal page margins (72 points or 1 inch on all sides).
     *
     * - Top: 72 points (1 inch)
     * - Right: 72 points (1 inch)
     * - Bottom: 72 points (1 inch)
     * - Left: 72 points (1 inch)
     */
    static const PageMargins Normal;

    /**
     * @brief Represents narrow page margins (36 points or 0.5 inches on all sides).
     *
     * - Top: 36 points (0.5 inches)
     * - Right: 36 points (0.5 inches)
     * - Bottom: 36 points (0.5 inches)
     * - Left: 36 points (0.5 inches)
     */
    static const PageMargins Narrow;

    /**
     * @brief Represents moderate page margins.
     *
     * - Top: 72 points (1 inch)
     * - Right: 54 points (0.75 inches)
     * - Bottom: 72 points (1 inch)
     * - Left: 54 points (0.75 inches)
     */
    static const PageMargins Moderate;

    /**
     * @brief Represents wide page margins.
     *
     * - Top: 72 points (1 inch)
     * - Right: 144 points (2 inches)
     * - Bottom: 72 points (1 inch)
     * - Left: 144 points (2 inches)
     */
    static const PageMargins Wide;

private:
    float m_top{0};
    float m_right{0};
    float m_bottom{0};
    float m_left{0};
};

inline const PageMargins PageMargins::None = PLUTOBOOK_PAGE_MARGINS_NONE;
inline const PageMargins PageMargins::Normal = PLUTOBOOK_PAGE_MARGINS_NORMAL;
inline const PageMargins PageMargins::Narrow = PLUTOBOOK_PAGE_MARGINS_NARROW;
inline const PageMargins PageMargins::Moderate = PLUTOBOOK_PAGE_MARGINS_MODERATE;
inline const PageMargins PageMargins::Wide = PLUTOBOOK_PAGE_MARGINS_WIDE;

/**
 * Defines conversion factors for various units to points (pt) and vice versa.
 * These conversion factors allow easy conversion between different units and points.
 *
 * Example Usage:
 *   - To convert 12 inches to points: 12 * units::in
 *   - To convert 12 points to inches: 12 / units::in
 */
namespace units {

constexpr float pt = PLUTOBOOK_UNITS_PT;
constexpr float pc = PLUTOBOOK_UNITS_PC;
constexpr float in = PLUTOBOOK_UNITS_IN;
constexpr float cm = PLUTOBOOK_UNITS_CM;
constexpr float mm = PLUTOBOOK_UNITS_MM;
constexpr float px = PLUTOBOOK_UNITS_PX;

} // units

/**
 * @brief A reference-counted piece of fetched resource content, with its MIME type and text encoding.
 */
class PLUTOBOOK_API ResourceData {
public:
    /**
     * @brief Constructs a null `ResourceData`.
     */
    ResourceData() = default;

    /**
     * @brief Takes over a reference to `resource` without adding one.
     *
     * @param resource A pointer to a `plutobook_resource_data_t` object, or `nullptr`.
     */
    explicit ResourceData(plutobook_resource_data_t* resource) : m_resource(resource) {}

    /**
     * @brief Constructs resource data by copying the provided content.
     *
     * @param content The content of the resource.
     * @param contentLength The length of the content in bytes.
     * @param mimeType The MIME type of the content.
     * @param textEncoding The text encoding of the content.
     */
    ResourceData(const char* content, size_t contentLength, const std::string& mimeType, const std::string& textEncoding);

    /**
     * @brief Constructs resource data that uses the provided content without copying it.
     *
     * `content` must stay valid until `destroyFunc` is called with `closure`, which happens
     * when the last reference is destroyed. If construction fails, `destroyFunc` is called
     * at once and the object is null.
     *
     * @param content The content of the resource.
     * @param contentLength The length of the content in bytes.
     * @param mimeType The MIME type of the content.
     * @param textEncoding The text encoding of the content.
     * @param destroyFunc Called with `closure` to release the content, or `nullptr`.
     * @param closure A user-defined pointer passed to `destroyFunc`.
     */
    ResourceData(const char* content, size_t contentLength, const std::string& mimeType, const std::string& textEncoding,
        plutobook_destroy_func_t destroyFunc, void* closure);

    /**
     * @brief Shares the resource of another `ResourceData`, adding a reference.
     */
    ResourceData(const ResourceData& resource);

    /**
     * @brief Takes the resource of another `ResourceData`, leaving it null.
     */
    ResourceData(ResourceData&& resource) noexcept : m_resource(resource.release()) {}

    /**
     * @brief Removes this object's reference to the resource.
     */
    ~ResourceData();

    /**
     * @brief Shares the resource of another `ResourceData`, adding a reference.
     */
    ResourceData& operator=(const ResourceData& resource);

    /**
     * @brief Takes the resource of another `ResourceData`, leaving it null.
     */
    ResourceData& operator=(ResourceData&& resource) noexcept;

    /**
     * @brief Exchanges the resources of two `ResourceData` objects without changing reference counts.
     */
    void swap(ResourceData& resource) noexcept;

    /**
     * @brief Gets the content of the resource.
     */
    const char* content() const;

    /**
     * @brief Gets the length of the content in bytes.
     */
    size_t contentLength() const;

    /**
     * @brief Gets the MIME type of the content, or an empty string if none was given.
     */
    std::string_view mimeType() const;

    /**
     * @brief Gets the text encoding of the content, or an empty string if none was given.
     */
    std::string_view textEncoding() const;

    /**
     * @brief Gives up this object's reference to the caller, leaving the object null.
     *
     * @return The `plutobook_resource_data_t` object, which the caller must destroy.
     */
    plutobook_resource_data_t* release() noexcept;

    /**
     * @brief Gets the underlying resource without adding a reference.
     */
    plutobook_resource_data_t* get() const { return m_resource; }

    /**
     * @brief Checks whether this object holds no resource.
     */
    bool isNull() const { return m_resource == nullptr; }

private:
    plutobook_resource_data_t* m_resource{nullptr};
};

/**
 * @brief The ResourceFetcher class is an abstract base class for fetching resources from a URL.
 */
class PLUTOBOOK_API ResourceFetcher {
public:
    /**
     * @brief Destructor
     */
    virtual ~ResourceFetcher() = default;

    /**
     * @brief Fetches a resource from the specified URL.
     *
     * On failure, set the reason with `plutobook_set_error_message()` before returning a null
     * `ResourceData`. The failing load adds the URL.
     *
     * @param url The URL of the resource to fetch.
     * @return A `ResourceData` object containing the fetched resource, or a null `ResourceData` if an error occurs.
     */
    virtual ResourceData fetchUrl(const std::string& url) = 0;
};

/**
 * @brief The DefaultResourceFetcher class provides a default implementation of ResourceFetcher.
 */
class PLUTOBOOK_API DefaultResourceFetcher final : public ResourceFetcher {
public:
    /**
     * @brief Destroys the DefaultResourceFetcher instance.
     */
    ~DefaultResourceFetcher() final;

    /**
     * @brief Sets the path to a file containing trusted CA certificates.
     *
     * If not set, no custom CA file is used.
     *
     * @param path Path to the CA certificate bundle file.
     */
    void setCAInfo(std::string path) { m_caInfo = std::move(path); }

    /**
     * @brief Sets the path to a directory containing trusted CA certificates.
     *
     * If not set, no custom CA path is used.
     *
     * @param path Path to the directory with CA certificates.
     */
    void setCAPath(std::string path) { m_caPath = std::move(path); }

    /**
     * @brief Enables or disables SSL peer certificate verification.
     *
     * If not set, verification is enabled by default.
     *
     * @param verify Set to true to verify the peer, false to disable verification.
     */
    void setVerifyPeer(bool verify) { m_verifyPeer = verify; }

    /**
     * @brief Enables or disables SSL host name verification.
     *
     * If not set, verification is enabled by default.
     *
     * @param verify Set to true to verify the host, false to disable verification.
     */
    void setVerifyHost(bool verify) { m_verifyHost = verify; }

    /**
     * @brief Enables or disables automatic following of HTTP redirects.
     *
     * If not set, following redirects is enabled by default.
     *
     * @param follow Set to true to follow redirects, false to disable.
     */
    void setFollowRedirects(bool follow) { m_followRedirects = follow; }

    /**
     * @brief Sets the maximum number of redirects to follow.
     *
     * If not set, the default maximum is 30.
     *
     * @param amount The maximum number of redirects.
     */
    void setMaxRedirects(int amount) { m_maxRedirects = amount; }

    /**
     * @brief Sets the maximum time allowed for a request.
     *
     * If not set, the default timeout is 30 seconds.
     *
     * @param timeout Timeout duration in seconds.
     */
    void setTimeout(int timeout) { m_timeout = timeout; }

    /**
     * @brief Fetches the resource at the specified URL.
     *
     * @param url The resource URL to fetch.
     * @return The fetched resource data.
     */
    ResourceData fetchUrl(const std::string& url) final;

private:
    DefaultResourceFetcher();
    DefaultResourceFetcher(const DefaultResourceFetcher&) = delete;
    DefaultResourceFetcher& operator=(const DefaultResourceFetcher&) = delete;

    std::string m_caInfo;
    std::string m_caPath;

    bool m_verifyPeer = true;
    bool m_verifyHost = true;

    bool m_followRedirects = true;
    int m_maxRedirects = 30;
    int m_timeout = 30;

    friend DefaultResourceFetcher* defaultResourceFetcher();
};

/**
 * @brief Returns a singleton instance of DefaultResourceFetcher.
 * @return A pointer to the singleton DefaultResourceFetcher instance.
 */
PLUTOBOOK_API DefaultResourceFetcher* defaultResourceFetcher();

/**
 * @brief The OutputStream is an abstract base class for writing data to an output stream.
 */
class PLUTOBOOK_API OutputStream {
public:
    /**
     * @brief Destructor
     */
    virtual ~OutputStream() = default;

    /**
     * @brief Writes data to the output stream.
     * @param data A pointer to the buffer containing the data to be written.
     * @param length The length of the data to be written, in bytes.
     * @return true if the data was written successfully, false otherwise.
     */
    virtual bool write(const char* data, size_t length) = 0;
};

/**
 * @brief The Canvas class is the base for surfaces that pages and documents are rendered onto.
 *
 * Coordinates are in user units: the current transformation matrix maps them to the
 * surface, with the y-axis pointing down.
 */
class PLUTOBOOK_API Canvas {
public:
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    /**
     * @brief Destroys the underlying canvas.
     */
    virtual ~Canvas();

    /**
     * @brief Translates the coordinate system.
     * @param tx The horizontal translation.
     * @param ty The vertical translation.
     */
    void translate(float tx, float ty);

    /**
     * @brief Scales the coordinate system.
     * @param sx The horizontal scale factor.
     * @param sy The vertical scale factor.
     */
    void scale(float sx, float sy);

    /**
     * @brief Rotates the coordinate system.
     * @param angle The rotation angle in radians. Positive angles rotate clockwise, since the y-axis points down.
     */
    void rotate(float angle);

    /**
     * @brief Multiplies the current transformation matrix by the given matrix.
     *
     * The matrix maps a point (x, y) to (a * x + c * y + e, b * x + d * y + f).
     *
     * @param a The horizontal scale.
     * @param b The vertical skew.
     * @param c The horizontal skew.
     * @param d The vertical scale.
     * @param e The horizontal translation.
     * @param f The vertical translation.
     */
    void transform(float a, float b, float c, float d, float e, float f);

    /**
     * @brief Replaces the current transformation matrix with the given matrix.
     *
     * The matrix maps a point (x, y) to (a * x + c * y + e, b * x + d * y + f).
     *
     * @param a The horizontal scale.
     * @param b The vertical skew.
     * @param c The horizontal skew.
     * @param d The vertical scale.
     * @param e The horizontal translation.
     * @param f The vertical translation.
     */
    void setMatrix(float a, float b, float c, float d, float e, float f);

    /**
     * @brief Resets the current transformation matrix to the identity matrix.
     */
    void resetMatrix();

    /**
     * @brief Intersects the current clip with a rectangle, given in user units.
     * @param x The x-coordinate of the top-left corner of the rectangle.
     * @param y The y-coordinate of the top-left corner of the rectangle.
     * @param width The width of the rectangle.
     * @param height The height of the rectangle.
     */
    void clipRect(float x, float y, float width, float height);

    /**
     * @brief Replaces everything inside the current clip with a color.
     *
     * The existing content is replaced, not blended with the color, and the current
     * transformation matrix is ignored. Components range from 0 to 1.
     *
     * @param red The red component.
     * @param green The green component.
     * @param blue The blue component.
     * @param alpha The alpha component.
     */
    void clearSurface(float red, float green, float blue, float alpha);

    /**
     * @brief Saves the current transformation matrix and clip.
     */
    void saveState();

    /**
     * @brief Restores the most recently saved transformation matrix and clip.
     */
    void restoreState();

    /**
     * @brief Gets the underlying canvas.
     * @return A pointer to the underlying `plutobook_canvas_t` object, or `nullptr` if creation failed.
     */
    plutobook_canvas_t* get() const { return m_canvas; }

    /**
     * @brief Checks whether the canvas failed to be created.
     * @return `true` if there is no underlying canvas, otherwise `false`.
     */
    bool isNull() const { return m_canvas == nullptr; }

protected:
    explicit Canvas(plutobook_canvas_t* canvas) : m_canvas(canvas) {}
    plutobook_canvas_t* m_canvas;
};

/**
 * @brief Defines the image formats for encoding.
 *
 * WebP is only available if the library was built with WebP support.
 */
enum class ImageFormat {
    Png = PLUTOBOOK_IMAGE_FORMAT_PNG,
    Jpeg = PLUTOBOOK_IMAGE_FORMAT_JPEG,
    Webp = PLUTOBOOK_IMAGE_FORMAT_WEBP
};

/**
 * @brief The ImageCanvas class is a canvas that renders into an in-memory image.
 */
class PLUTOBOOK_API ImageCanvas final : public Canvas {
public:
    /**
     * @brief Creates an image canvas, cleared to transparent.
     *
     * If the canvas cannot be created, for example because the size is invalid or the
     * library was built without cairo, `isNull()` returns `true`.
     *
     * @param width The width in pixels.
     * @param height The height in pixels.
     */
    ImageCanvas(int width, int height);

    /**
     * @brief Gets the pixel data.
     *
     * Pixels are 32-bit premultiplied ARGB in native byte order (B, G, R, A in memory on
     * little-endian machines). There are `height()` rows, `stride()` bytes apart.
     *
     * @return A pointer to the first row, or `nullptr` if the canvas is null.
     */
    const uint8_t* data() const;

    /**
     * @brief Gets the width in pixels.
     */
    int width() const;

    /**
     * @brief Gets the height in pixels.
     */
    int height() const;

    /**
     * @brief Gets the number of bytes between the start of one row and the next.
     */
    int stride() const;

    /**
     * @brief Encodes the image and writes it to a file.
     *
     * @param filename The path of the file to write.
     * @param format The image format to encode.
     * @param quality The encoding quality: 1 to 100 for JPEG, 0 to 100 for WebP. Ignored for PNG.
     * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
     */
    bool writeToFile(const std::string& filename, ImageFormat format, int quality = 100) const;

    /**
     * @brief Encodes the image and writes it to an output stream.
     *
     * @param output The stream to write to.
     * @param format The image format to encode.
     * @param quality The encoding quality: 1 to 100 for JPEG, 0 to 100 for WebP. Ignored for PNG.
     * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
     */
    bool writeToStream(OutputStream& output, ImageFormat format, int quality = 100) const;

    /**
     * @brief Encodes the image and writes it through a callback.
     *
     * @param write_func The function called with each block of encoded data.
     * @param closure A user-defined pointer passed to `write_func`.
     * @param format The image format to encode.
     * @param quality The encoding quality: 1 to 100 for JPEG, 0 to 100 for WebP. Ignored for PNG.
     * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
     */
    bool writeToStream(plutobook_stream_write_func_t write_func, void* closure, ImageFormat format, int quality = 100) const;

    /**
     * @brief Writes the image to a PNG file. The same as `writeToFile(filename, ImageFormat::Png)`.
     */
    bool writeToPng(const std::string& filename) const { return writeToFile(filename, ImageFormat::Png); }

    /**
     * @brief Writes the image as PNG to an output stream. The same as `writeToStream(output, ImageFormat::Png)`.
     */
    bool writeToPng(OutputStream& output) const { return writeToStream(output, ImageFormat::Png); }

    /**
     * @brief Writes the image as PNG through a callback. The same as `writeToStream(write_func, closure, ImageFormat::Png)`.
     */
    bool writeToPng(plutobook_stream_write_func_t write_func, void* closure) const { return writeToStream(write_func, closure, ImageFormat::Png); }
};

/**
 * @brief An immutable, heap-owned, null-terminated string used for PDF metadata.
 *
 * A `PDFString` is either null (unset) or holds its own copy of the character
 * data. The null state lets callers distinguish "no value provided" from an
 * explicitly empty value when setting document metadata.
 */
class PLUTOBOOK_API PDFString {
public:
    /**
     * @brief Constructs a null string.
     */
    PDFString() = default;

    /**
     * @brief Constructs a null string.
     */
    PDFString(std::nullptr_t);

    /**
     * @brief Constructs from a null-terminated C string.
     * @param data Pointer to a null-terminated string, or `nullptr` to construct a null string.
     */
    PDFString(const char* data);

    /**
     * @brief Constructs by copying the first `length` bytes of a character buffer.
     * @param data Pointer to the character data to copy.
     * @param length Number of bytes to copy.
     */
    PDFString(const char* data, size_t length);

    /**
     * @brief Constructs from a `std::string`.
     * @param value The string to copy.
     */
    PDFString(const std::string& value);

    /**
     * @brief Constructs from a `std::string_view`.
     * @param value The string view to copy.
     */
    PDFString(std::string_view value);

    /**
     * @brief Copy constructor
     * @param value The string to copy.
     */
    PDFString(const PDFString& value);

    /**
     * @brief Move constructor
     */
    PDFString(PDFString&&) = default;

    /**
     * @brief Copy assignment
     * @param value String to copy.
     * @return Reference to this string.
     */
    PDFString& operator=(const PDFString& value);

    /**
     * @brief Move assignment
     * @return Reference to this string.
     */
    PDFString& operator=(PDFString&&) = default;

    /**
     * @brief Returns the null-terminated character data.
     * @return Pointer to the character data, or `nullptr` if the string is null.
     */
    const char* data() const { return m_data.get(); }

    /**
     * @brief Returns the length in bytes, excluding the null terminator.
     * @return The number of bytes, or 0 if the string is null or empty.
     */
    size_t size() const { return length(m_data.get()); }

    /**
     * @brief Converts to a `std::string_view` over the contents.
     */
    operator std::string_view() const;

    /**
     * @brief Replaces the stored string.
     * @param value The new string to store. Defaults to null.
     */
    void reset(PDFString value = PDFString()) { swap(value); }

    /**
     * @brief Swaps contents with another string.
     * @param value String to swap with.
     */
    void swap(PDFString& value) { m_data.swap(value.m_data); }

    /**
     * @brief Checks whether the string is null or has zero length.
     * @return true if null or empty, false otherwise.
     */
    bool isEmpty() const { return m_data == nullptr || m_data[0] == '\0'; }

    /**
     * @brief Checks whether the string is null (unset).
     * @return true if null, false otherwise.
     */
    bool isNull() const { return m_data == nullptr; }

private:
    static size_t length(const char* data);
    std::unique_ptr<char[]> m_data;
};

inline PDFString::operator std::string_view() const
{
    return m_data == nullptr ? std::string_view() : std::string_view(data());
}

/**
 * @brief Defines the PDF/A conformance profiles.
 */
enum class PdfProfile {
    None = PLUTOBOOK_PDF_PROFILE_NONE,
    A2B = PLUTOBOOK_PDF_PROFILE_A_2B,
    A3B = PLUTOBOOK_PDF_PROFILE_A_3B
};

/**
 * @brief The PDFCanvas class is a canvas that writes a PDF document.
 *
 * If the output cannot be opened, `isNull()` returns `true`. The destructor finishes
 * the document if `finish()` has not been called.
 */
class PLUTOBOOK_API PDFCanvas final : public Canvas {
public:
    /**
     * @brief Creates a PDF canvas that writes to a file.
     */
    PDFCanvas(const std::string& filename, PdfProfile profile = PdfProfile::None);

    /**
     * @brief Creates a PDF canvas that writes to an output stream, which must outlive the canvas.
     */
    PDFCanvas(OutputStream& output, PdfProfile profile = PdfProfile::None);

    /**
     * @brief Creates a PDF canvas that writes through callbacks.
     *
     * @param write_func The function called with each block of PDF data.
     * @param close_func The function called once the document is finished, or `nullptr`.
     * @param closure A user-defined pointer passed to both functions.
     */
    PDFCanvas(plutobook_stream_write_func_t write_func,
        plutobook_stream_close_func_t close_func, void* closure, PdfProfile profile = PdfProfile::None);

    /**
     * @brief Begins a new page, ending the current page first if one is open.
     *
     * @param pageSize The size of the page.
     * @param resolution The number of user units per inch. The default, 96, makes one unit one CSS pixel.
     */
    void beginPage(const PageSize& pageSize, int resolution = 96);

    /**
     * @brief Ends the current page.
     */
    void endPage();

    /**
     * @brief Ends the current page, writes the rest of the document and closes the output.
     *
     * Nothing drawn after this is written. Calling it again only returns the result.
     *
     * @return `true` if the whole document was written and closed, or `false` on failure,
     * with the reason in `plutobook_get_error_message()`.
     */
    bool finish();

    /**
     * @brief Sets the document title, or removes it if `title` is null.
     *
     * Metadata is written when the document is finished, so it can be set at any time before.
     */
    void setTitle(const PDFString& title);

    /**
     * @brief Sets the document author, or removes it if `author` is null.
     */
    void setAuthor(const PDFString& author);

    /**
     * @brief Sets the document subject, or removes it if `subject` is null.
     */
    void setSubject(const PDFString& subject);

    /**
     * @brief Sets the document keywords, or removes them if `keywords` is null.
     */
    void setKeywords(const PDFString& keywords);

    /**
     * @brief Sets the application that created the document, or removes it if `creator` is null.
     */
    void setCreator(const PDFString& creator);

    /**
     * @brief Sets the creation date, or uses the current time if `creationDate` is null.
     *
     * The date is in ISO-8601 format: YYYY-MM-DD, YYYY-MM-DDThh:mm or YYYY-MM-DDThh:mm:ss.
     * A date with a time can end with "Z" for UTC, or with an offset such as "+01:00".
     */
    void setCreationDate(const PDFString& creationDate);

    /**
     * @brief Sets the modification date, or uses the current time if `modificationDate` is null.
     *
     * The date is in ISO-8601 format: YYYY-MM-DD, YYYY-MM-DDThh:mm or YYYY-MM-DDThh:mm:ss.
     * A date with a time can end with "Z" for UTC, or with an offset such as "+01:00".
     */
    void setModificationDate(const PDFString& modificationDate);

    /**
     * @brief Sets the compression level for content streams.
     *
     * @param level From 0 (no compression) to 9 (smallest output), or -1 for zlib's default.
     */
    void setCompressionLevel(int level);

    /**
     * @brief Sets the quality for images.
     *
     * @param quality From 0 (smallest output) to 100 (best quality). 100, the default,
     *                keeps images as they are; lower values re-encode opaque images as JPEG when that is smaller.
     */
    void setImageQuality(int quality);
};

class Heap;
class Document;

/**
 * @brief Defines the different media types used for CSS @media queries.
 */
enum class MediaType {
    Print = PLUTOBOOK_MEDIA_TYPE_PRINT,
    Screen = PLUTOBOOK_MEDIA_TYPE_SCREEN
};

/**
 * @brief The Book class loads a document, lays it out into pages, and renders it to a canvas or a file.
 */
class PLUTOBOOK_API Book {
public:
    /**
     * @brief Constructs an empty book.
     *
     * @param size The initial page size.
     * @param margins The initial page margins.
     * @param media The media type used for media queries.
     */
    Book(const PageSize& size, const PageMargins& margins = PageMargins::Normal, MediaType media = MediaType::Print);

    Book(const Book&) = delete;
    Book& operator=(const Book&) = delete;

    /**
     * @brief Destroys the book and its document.
     */
    ~Book();

    /**
     * @brief Sets the document title, or unsets it if `title` is null.
     *
     * A field that is set overrides the document's own value: if the title is null, the
     * document's `<title>` is used. The author, subject and keywords work the same way with
     * the document's `<meta>` tags. Metadata is only written to PDF output, and
     * `clearContent()` clears it.
     */
    void setTitle(PDFString title) { m_title = std::move(title); }

    /**
     * @brief Gets the document title, or a null string if it is not set.
     */
    const PDFString& title() const { return m_title; }

    /**
     * @brief Sets the document author, or unsets it if `author` is null.
     */
    void setAuthor(PDFString author) { m_author = std::move(author); }

    /**
     * @brief Gets the document author, or a null string if it is not set.
     */
    const PDFString& author() const { return m_author; }

    /**
     * @brief Sets the document subject, or unsets it if `subject` is null.
     */
    void setSubject(PDFString subject) { m_subject = std::move(subject); }

    /**
     * @brief Gets the document subject, or a null string if it is not set.
     */
    const PDFString& subject() const { return m_subject; }

    /**
     * @brief Sets the document keywords, or unsets them if `keywords` is null.
     */
    void setKeywords(PDFString keywords) { m_keywords = std::move(keywords); }

    /**
     * @brief Gets the document keywords, or a null string if they are not set.
     */
    const PDFString& keywords() const { return m_keywords; }

    /**
     * @brief Sets the application that created the document, or unsets it if `creator` is null.
     */
    void setCreator(PDFString creator) { m_creator = std::move(creator); }

    /**
     * @brief Gets the application that created the document, or a null string if it is not set.
     */
    const PDFString& creator() const { return m_creator; }

    /**
     * @brief Sets the creation date, or uses the current time if `creationDate` is null.
     *
     * The date is in ISO-8601 format: YYYY-MM-DD, YYYY-MM-DDThh:mm or YYYY-MM-DDThh:mm:ss.
     * A date with a time can end with "Z" for UTC, or with an offset such as "+01:00".
     */
    void setCreationDate(PDFString creationDate) { m_creationDate = std::move(creationDate); }

    /**
     * @brief Gets the creation date, or a null string if it is not set.
     */
    const PDFString& creationDate() const { return m_creationDate; }

    /**
     * @brief Sets the modification date, or uses the current time if `modificationDate` is null.
     *
     * The date is in ISO-8601 format: YYYY-MM-DD, YYYY-MM-DDThh:mm or YYYY-MM-DDThh:mm:ss.
     * A date with a time can end with "Z" for UTC, or with an offset such as "+01:00".
     */
    void setModificationDate(PDFString modificationDate) { m_modificationDate = std::move(modificationDate); }

    /**
     * @brief Gets the modification date, or a null string if it is not set.
     */
    const PDFString& modificationDate() const { return m_modificationDate; }

    /**
     * @brief Sets the compression level for PDF content streams.
     *
     * @param level From 0 (no compression) to 9 (smallest output), or -1 for zlib's default.
     */
    void setCompressionLevel(int level) { m_compressionLevel = level; }

    /**
     * @brief Gets the compression level for PDF content streams, -1 by default.
     */
    int compressionLevel() const { return m_compressionLevel; }

    /**
     * @brief Sets the quality for images in PDF output.
     *
     * @param quality From 0 (smallest output) to 100 (best quality). 100, the default,
     *                keeps images as they are; lower values re-encode opaque images as JPEG when that is smaller.
     */
    void setImageQuality(int quality) { m_imageQuality = quality; }

    /**
     * @brief Gets the quality for images in PDF output, 100 by default.
     */
    int imageQuality() const { return m_imageQuality; }

    /**
     * @brief Gets the width of the viewport, the page width minus its margins, in CSS pixels.
     */
    float viewportWidth() const;

    /**
     * @brief Gets the height of the viewport, the page height minus its margins, in CSS pixels.
     */
    float viewportHeight() const;

    /**
     * @brief Gets the width of the laid-out document in CSS pixels.
     */
    float documentWidth() const;

    /**
     * @brief Gets the height of the laid-out document in CSS pixels.
     */
    float documentHeight() const;

    /**
     * @brief Gets the initial page size given to the constructor.
     */
    const PageSize& pageSize() const { return m_pageSize; }

    /**
     * @brief Gets the initial page margins given to the constructor.
     */
    const PageMargins& pageMargins() const { return m_pageMargins; }

    /**
     * @brief Gets the media type used for media queries.
     */
    MediaType mediaType() const { return m_mediaType; }

    /**
     * @brief Gets the number of pages, laying out the document first if needed.
     */
    uint32_t pageCount() const;

    /**
     * @brief Gets the size of a page, which CSS `@page` rules can change from the initial size.
     *
     * @param pageIndex The 0-based index of the page.
     * @return The size of the page, or the initial page size if no document is loaded.
     */
    PageSize pageSizeAt(uint32_t pageIndex) const;

    /**
     * @brief Loads a document from a URL, using the custom resource fetcher if one is set.
     *
     * @param url The URL to load.
     * @param userStyle A style sheet applied on top of the document's styles.
     * @param userScript A script run after the document has loaded.
     * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
     */
    bool loadUrl(std::string_view url, std::string_view userStyle = {}, std::string_view userScript = {});

    /**
     * @brief Loads a document from data, choosing the format from its MIME type.
     *
     * An XML MIME type loads as XML, a supported image MIME type loads as an image, and
     * anything else loads as HTML.
     *
     * @param data The data to load.
     * @param length The length of the data in bytes.
     * @param mimeType The MIME type of the data.
     * @param textEncoding The text encoding of the data, or empty to detect it.
     * @param userStyle A style sheet applied on top of the document's styles.
     * @param userScript A script run after the document has loaded.
     * @param baseUrl The URL that relative URLs are resolved against.
     * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
     */
    bool loadData(const char* data, size_t length, std::string_view mimeType = {}, std::string_view textEncoding = {},
        std::string_view userStyle = {}, std::string_view userScript = {}, std::string_view baseUrl = {});

    /**
     * @brief Loads an image as a document containing just that image.
     *
     * @param data The encoded image data.
     * @param length The length of the data in bytes.
     * @param mimeType The MIME type of the image.
     * @param textEncoding The text encoding, used only for SVG images.
     * @param userStyle A style sheet applied on top of the document's styles.
     * @param userScript A script run after the document has loaded.
     * @param baseUrl The URL that relative URLs inside the image are resolved against.
     * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
     */
    bool loadImage(const char* data, size_t length, std::string_view mimeType = {}, std::string_view textEncoding = {},
        std::string_view userStyle = {}, std::string_view userScript = {}, std::string_view baseUrl = {});

    /**
     * @brief Loads an XML document from UTF-8 text.
     *
     * @param content The XML content.
     * @param userStyle A style sheet applied on top of the document's styles.
     * @param userScript A script run after the document has loaded.
     * @param baseUrl The URL that relative URLs are resolved against.
     * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
     */
    bool loadXml(std::string_view content, std::string_view userStyle = {},
        std::string_view userScript = {}, std::string_view baseUrl = {});

    /**
     * @brief Loads an HTML document from UTF-8 text.
     *
     * @param content The HTML content.
     * @param userStyle A style sheet applied on top of the document's styles.
     * @param userScript A script run after the document has loaded.
     * @param baseUrl The URL that relative URLs are resolved against.
     * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
     */
    bool loadHtml(std::string_view content, std::string_view userStyle = {},
        std::string_view userScript = {}, std::string_view baseUrl = {});

    /**
     * @brief Removes the document and clears all metadata.
     */
    void clearContent();

    /**
     * @brief Renders one page onto a canvas, at the canvas's current transformation.
     *
     * @param canvas The canvas to render onto.
     * @param pageIndex The 0-based index of the page.
     */
    void renderPage(Canvas& canvas, uint32_t pageIndex) const;

    /**
     * @brief Renders one page onto a C canvas. See `renderPage(Canvas&, uint32_t)`.
     */
    void renderPage(plutobook_canvas_t* canvas, uint32_t pageIndex) const;

    /**
     * @brief Renders the whole document, unpaginated, onto a canvas.
     *
     * @param canvas The canvas to render onto.
     */
    void renderDocument(Canvas& canvas) const;

    /**
     * @brief Renders part of the unpaginated document onto a canvas.
     *
     * @param canvas The canvas to render onto.
     * @param x The x-coordinate of the area to render, in CSS pixels.
     * @param y The y-coordinate of the area to render, in CSS pixels.
     * @param width The width of the area to render, in CSS pixels.
     * @param height The height of the area to render, in CSS pixels.
     */
    void renderDocument(Canvas& canvas, float x, float y, float width, float height) const;

    /**
     * @brief Renders the whole document onto a C canvas. See `renderDocument(Canvas&)`.
     */
    void renderDocument(plutobook_canvas_t* canvas) const;

    /**
     * @brief Renders part of the document onto a C canvas. See `renderDocument(Canvas&, float, float, float, float)`.
     */
    void renderDocument(plutobook_canvas_t* canvas, float x, float y, float width, float height) const;

    /**
     * @brief Writes pages to a PDF file.
     *
     * Page numbers start at 1 and are clamped to the range 1 to `pageCount()`. A negative
     * `pageStep` writes the pages in reverse, and a `pageStep` of 0 fails.
     *
     * @param filename The path of the PDF file to write.
     * @param pageStart The first page number to write.
     * @param pageEnd The last page number to write.
     * @param pageStep The step between page numbers.
     * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
     */
    bool writeToPdf(const std::string& filename, uint32_t pageStart = kMinPageCount,
        uint32_t pageEnd = kMaxPageCount, int pageStep = 1) const;

    /**
     * @brief Writes pages as PDF to an output stream. See `writeToPdf(const std::string&, ...)`.
     */
    bool writeToPdf(OutputStream& output, uint32_t pageStart = kMinPageCount,
        uint32_t pageEnd = kMaxPageCount, int pageStep = 1) const;

    /**
     * @brief Writes pages as PDF through a callback. See `writeToPdf(const std::string&, ...)`.
     *
     * @param write_func The function called with each block of PDF data.
     * @param closure A user-defined pointer passed to `write_func`.
     */
    bool writeToPdf(plutobook_stream_write_func_t write_func, void* closure,
        uint32_t pageStart = kMinPageCount, uint32_t pageEnd = kMaxPageCount, int pageStep = 1) const;

    /**
     * @brief Renders the whole document, unpaginated, to an image file.
     *
     * If `width` and `height` are both 0 or less, the image is the document's size in CSS
     * pixels. If only one is given, the other keeps the document's aspect ratio. If both
     * are given, the document is stretched to fit.
     *
     * @param filename The path of the image file to write.
     * @param width The image width in pixels, or 0 or less to work it out.
     * @param height The image height in pixels, or 0 or less to work it out.
     * @param format The image format to encode.
     * @param quality The encoding quality: 1 to 100 for JPEG, 0 to 100 for WebP. Ignored for PNG.
     * @return `true` on success, or `false` on failure, with the reason in `plutobook_get_error_message()`.
     */
    bool writeToImage(const std::string& filename, int width = -1, int height = -1,
        ImageFormat format = ImageFormat::Png, int quality = 100) const;

    /**
     * @brief Renders the document to an image written to an output stream. See `writeToImage(const std::string&, ...)`.
     */
    bool writeToImage(OutputStream& output, int width = -1, int height = -1,
        ImageFormat format = ImageFormat::Png, int quality = 100) const;

    /**
     * @brief Renders the document to an image written through a callback. See `writeToImage(const std::string&, ...)`.
     *
     * @param write_func The function called with each block of encoded data.
     * @param closure A user-defined pointer passed to `write_func`.
     */
    bool writeToImage(plutobook_stream_write_func_t write_func, void* closure,
        int width = -1, int height = -1, ImageFormat format = ImageFormat::Png, int quality = 100) const;

    /**
     * @brief Renders the document to a PNG file. The same as `writeToImage(filename, width, height, ImageFormat::Png)`.
     */
    bool writeToPng(const std::string& filename, int width = -1, int height = -1) const;

    /**
     * @brief Renders the document as PNG to an output stream. The same as `writeToImage(output, width, height, ImageFormat::Png)`.
     */
    bool writeToPng(OutputStream& output, int width = -1, int height = -1) const;

    /**
     * @brief Renders the document as PNG through a callback. The same as `writeToImage(write_func, closure, width, height, ImageFormat::Png)`.
     */
    bool writeToPng(plutobook_stream_write_func_t write_func, void* closure, int width = -1, int height = -1) const;

    /**
     * @brief Sets a custom fetcher for external resources, or `nullptr` to use the default fetcher.
     *
     * The book does not take ownership: `fetcher` must stay valid while the book loads anything.
     */
    void setCustomResourceFetcher(ResourceFetcher* fetcher) { m_customResourceFetcher = fetcher; }

    /**
     * @brief Gets the custom resource fetcher, or `nullptr` if the default fetcher is used.
     */
    ResourceFetcher* customResourceFetcher() const { return m_customResourceFetcher; }

    /**
     * @internal
     */
    Heap* heap() const { return m_heap.get(); }

    /**
     * @internal
     */
    Document* document() const { return m_document.get(); }

private:
    template<typename DocumentType>
    bool loadDocument(std::string_view content, std::string_view userStyle,
        std::string_view userScript, std::string_view baseUrl);

    Document* buildIfNeeded() const;
    Document* layoutIfNeeded() const;
    Document* paginateIfNeeded() const;

    PageSize m_pageSize;
    PageMargins m_pageMargins;
    MediaType m_mediaType;

    mutable bool m_needsBuild{true};
    mutable bool m_needsLayout{true};
    mutable bool m_needsPagination{true};

    PDFString m_title;
    PDFString m_author;
    PDFString m_subject;
    PDFString m_keywords;
    PDFString m_creator;
    PDFString m_creationDate;
    PDFString m_modificationDate;

    int m_compressionLevel{-1};
    int m_imageQuality{100};

    ResourceFetcher* m_customResourceFetcher{nullptr};

    std::unique_ptr<Heap> m_heap;
    std::unique_ptr<Document> m_document;
};

inline bool Book::writeToPng(const std::string& filename, int width, int height) const
{
    return writeToImage(filename, width, height, ImageFormat::Png);
}

inline bool Book::writeToPng(OutputStream& output, int width, int height) const
{
    return writeToImage(output, width, height, ImageFormat::Png);
}

inline bool Book::writeToPng(plutobook_stream_write_func_t write_func, void* closure, int width, int height) const
{
    return writeToImage(write_func, closure, width, height, ImageFormat::Png);
}

} // namespace plutobook

#endif // PLUTOBOOK_HPP
