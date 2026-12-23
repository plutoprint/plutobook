#include "plutogfx-image.h"

#include <turbojpeg.h>
#include <png.h>

#ifdef PLUTOGFX_HAS_WEBP
#include <webp/decode.h>
#include <webp/encode.h>
#endif

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#ifdef PLUTOGFX_BIG_ENDIAN
#define PLUTOGFX_TJPF_ARGB32 TJPF_ARGB
#define PLUTOGFX_PNG_FORMAT_ARGB32 PNG_FORMAT_ARGB
#define PLUTOGFX_WEBP_DECODE_ARGB32 WebPDecodeARGBInto
#else
#define PLUTOGFX_TJPF_ARGB32 TJPF_BGRA
#define PLUTOGFX_PNG_FORMAT_ARGB32 PNG_FORMAT_BGRA
#define PLUTOGFX_WEBP_DECODE_ARGB32 WebPDecodeBGRAInto
#endif

#define PLUTOGFX_MAX_IMAGE_SIZE 65535

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_NO_STDIO
#define STBI_NO_PNG
#define STBI_NO_JPEG
#define STBI_MAX_DIMENSIONS PLUTOGFX_MAX_IMAGE_SIZE
#include "stb_image.h"

static plutogfx_image_t* plutogfx_image_uninitialized(int width, int height)
{
    if(width <= 0 || height <= 0 || width > PLUTOGFX_MAX_IMAGE_SIZE || height > PLUTOGFX_MAX_IMAGE_SIZE) {
        plutogfx_set_error_message("invalid image size %dx%d", width, height);
        return NULL;
    }

    const int stride = width * 4;
    if(height > INT_MAX / stride) {
        plutogfx_set_error_message("image too large %dx%d", width, height);
        return NULL;
    }

    plutogfx_image_t* image = malloc(sizeof(plutogfx_image_t) + stride * height);
    if(image == NULL) {
        plutogfx_set_error_message("image allocation failed %dx%d", width, height);
        return NULL;
    }

    plutogfx_init_reference(image);
    image->width = width;
    image->height = height;
    image->stride = stride;
    image->pixels = (uint8_t*)(image + 1);
    image->jpeg_data = NULL;
    image->jpeg_length = 0;
    image->jpeg_colorspace = PLUTOGFX_COLORSPACE_UNKNOWN;
    return image;
}

plutogfx_image_t* plutogfx_image_create(int width, int height)
{
    plutogfx_image_t* image = plutogfx_image_uninitialized(width, height);
    if(image)
        memset(image->pixels, 0, image->stride * image->height);
    return image;
}

static void premultiply_argb(uint8_t* pixels, int width, int height, int stride)
{
    for(int y = 0; y < height; y++) {
        uint32_t* row = (uint32_t*)(pixels + y * stride);
        for(int x = 0; x < width; x++) {
            PLUTOGFX_INIT_UNPACK_PIXEL(row[x], r, g, b, a);
            if(a < 255) {
                PLUTOGFX_PREMULTIPLY_PIXEL(r, g, b, a);
                row[x] = PLUTOGFX_PACK_PIXEL(r, g, b, a);
            }
        }
    }
}

plutogfx_image_t* plutogfx_image_load_from_png(const void* data, uint32_t length)
{
    png_image png;
    memset(&png, 0, sizeof(png));

    png.version = PNG_IMAGE_VERSION;
    if(!png_image_begin_read_from_memory(&png, data, length)) {
        plutogfx_set_error_message("png error: %s", png.message);
        return NULL;
    }

    plutogfx_image_t* image = plutogfx_image_uninitialized(png.width, png.height);
    if(image == NULL) {
        png_image_free(&png);
        return NULL;
    }

    png.format = PLUTOGFX_PNG_FORMAT_ARGB32;
    if(!png_image_finish_read(&png, NULL, image->pixels, image->stride, NULL)) {
        plutogfx_set_error_message("png error: %s", png.message);
        plutogfx_image_destroy(image);
        return NULL;
    }

    premultiply_argb(image->pixels, image->width, image->height, image->stride);
    return image;
}

static plutogfx_colorspace_t resolve_colorspace(int colorspace)
{
    switch(colorspace) {
    case TJCS_GRAY:
        return PLUTOGFX_COLORSPACE_GRAY;
    case TJCS_YCbCr:
        return PLUTOGFX_COLORSPACE_RGB;
    default:
        return PLUTOGFX_COLORSPACE_UNKNOWN;
    }
}

static void convert_cmyk_to_argb(uint8_t* pixels, int width, int height, int stride)
{
    for(int y = 0; y < height; y++) {
        uint32_t* row = (uint32_t*)(pixels + y * stride);
        for(int x = 0; x < width; x++) {
            const uint8_t* cmyk = (const uint8_t*)(row + x);
            uint32_t r = cmyk[0];
            uint32_t g = cmyk[1];
            uint32_t b = cmyk[2];
            uint32_t k = cmyk[3];
            PLUTOGFX_PREMULTIPLY_PIXEL(r, g, b, k);
            row[x] = PLUTOGFX_PACK_PIXEL(r, g, b, 255);
        }
    }
}

plutogfx_image_t* plutogfx_image_load_from_jpeg(const void* data, uint32_t length)
{
    tjhandle tj = tjInitDecompress();
    if(tj == NULL) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        return NULL;
    }

    int width, height, subsamp, colorspace;
    if(tjDecompressHeader3(tj, data, length, &width, &height, &subsamp, &colorspace) == -1) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        tjDestroy(tj);
        return NULL;
    }

    plutogfx_image_t* image = plutogfx_image_uninitialized(width, height);
    if(image == NULL) {
        tjDestroy(tj);
        return NULL;
    }

    const bool cmyk = colorspace == TJCS_CMYK || colorspace == TJCS_YCCK;
    if(tjDecompress2(tj, data, length, image->pixels, width, image->stride, height,
        cmyk ? TJPF_CMYK : PLUTOGFX_TJPF_ARGB32, 0) == -1) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        plutogfx_image_destroy(image);
        tjDestroy(tj);
        return NULL;
    }

    if(cmyk)
        convert_cmyk_to_argb(image->pixels, width, height, image->stride);
    image->jpeg_data = malloc(length);
    memcpy(image->jpeg_data, data, length);
    image->jpeg_length = length;
    image->jpeg_colorspace = resolve_colorspace(colorspace);
    tjDestroy(tj);
    return image;
}

plutogfx_image_t* plutogfx_image_load_from_webp(const void* data, uint32_t length)
{
#ifndef PLUTOGFX_HAS_WEBP
    plutogfx_set_error_message("webp error: built without webp");
    return NULL;
#else
    int width, height;
    if(!WebPGetInfo(data, length, &width, &height)) {
        plutogfx_set_error_message("webp error: invalid header");
        return NULL;
    }

    plutogfx_image_t* image = plutogfx_image_uninitialized(width, height);
    if(image == NULL)
        return NULL;
    if(!PLUTOGFX_WEBP_DECODE_ARGB32(data, length, image->pixels, image->stride * height, image->stride)) {
        plutogfx_set_error_message("webp error: decode failed");
        plutogfx_image_destroy(image);
        return NULL;
    }

    premultiply_argb(image->pixels, width, height, image->stride);
    return image;
#endif
}

static bool has_png_signature(const uint8_t* data, uint32_t length)
{
    static const uint8_t signature[] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    return length >= sizeof(signature) && memcmp(data, signature, sizeof(signature)) == 0;
}

static bool has_jpeg_signature(const uint8_t* data, uint32_t length)
{
    static const uint8_t signature[] = {0xFF, 0xD8, 0xFF};
    return length >= sizeof(signature) && memcmp(data, signature, sizeof(signature)) == 0;
}

static bool has_webp_signature(const uint8_t* data, uint32_t length)
{
    return length >= 12 && memcmp(data, "RIFF", 4) == 0 && memcmp(data + 8, "WEBP", 4) == 0;
}

plutogfx_image_t* plutogfx_image_load_from_data(const void* data, uint32_t length)
{
    if(has_png_signature(data, length))
        return plutogfx_image_load_from_png(data, length);
    if(has_jpeg_signature(data, length))
        return plutogfx_image_load_from_jpeg(data, length);
    if(has_webp_signature(data, length))
        return plutogfx_image_load_from_webp(data, length);
    if(length > INT_MAX) {
        plutogfx_set_error_message("image error: data too large");
        return NULL;
    }

    int width, height, channels;
    stbi_uc* pixels = stbi_load_from_memory(data, length, &width, &height, &channels, STBI_rgb_alpha);
    if(pixels == NULL) {
        plutogfx_set_error_message("image error: %s", stbi_failure_reason());
        return NULL;
    }

    plutogfx_image_t* image = plutogfx_image_uninitialized(width, height);
    if(image == NULL) {
        stbi_image_free(pixels);
        return NULL;
    }

    for(int y = 0; y < height; y++) {
        const uint8_t* src = pixels + y * width * 4;
        uint32_t* dst = (uint32_t*)(image->pixels + y * image->stride);
        for(int x = 0; x < width; x++) {
            uint32_t r = src[x * 4 + 0];
            uint32_t g = src[x * 4 + 1];
            uint32_t b = src[x * 4 + 2];
            uint32_t a = src[x * 4 + 3];
            PLUTOGFX_PREMULTIPLY_PIXEL(r, g, b, a);
            dst[x] = PLUTOGFX_PACK_PIXEL(r, g, b, a);
        }
    }

    stbi_image_free(pixels);
    return image;
}

plutogfx_image_t* plutogfx_image_reference(plutogfx_image_t* image)
{
    plutogfx_increment_reference(image);
    return image;
}

int plutogfx_image_get_reference_count(const plutogfx_image_t* image)
{
    return plutogfx_get_reference_count(image);
}

void plutogfx_image_destroy(plutogfx_image_t* image)
{
    if(plutogfx_destroy_reference(image)) {
        free(image->jpeg_data);
        free(image);
    }
}

const uint8_t* plutogfx_image_get_pixels(const plutogfx_image_t* image)
{
    return image->pixels;
}

int plutogfx_image_get_width(const plutogfx_image_t* image)
{
    return image->width;
}

int plutogfx_image_get_height(const plutogfx_image_t* image)
{
    return image->height;
}

int plutogfx_image_get_stride(const plutogfx_image_t* image)
{
    return image->stride;
}

static void png_write_data(png_structp png, png_bytep data, size_t length)
{
    plutogfx_output_stream_t* output = png_get_io_ptr(png);
    plutogfx_output_stream_write(output, data, length);
}

static void png_flush_data(png_structp png)
{
}

static void png_write_error(png_structp png, png_const_charp message)
{
    plutogfx_set_error_message("png error: %s", message);
    png_longjmp(png, 1);
}

bool plutogfx_image_write_to_png_stream(const plutogfx_image_t* image, plutogfx_output_stream_t* output)
{
    uint8_t* row = malloc(image->width * 4);
    if(row == NULL) {
        plutogfx_set_error_message("png error: out of memory");
        return false;
    }

    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, png_write_error, NULL);
    png_infop info = png_create_info_struct(png);
    if(setjmp(png_jmpbuf(png))) {
        png_destroy_write_struct(&png, &info);
        free(row);
        return false;
    }

    png_set_write_fn(png, output, png_write_data, png_flush_data);
    png_set_IHDR(png, info, image->width, image->height, 8, PNG_COLOR_TYPE_RGB_ALPHA,
        PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);

    for(int y = 0; y < image->height; y++) {
        const uint32_t* src = (const uint32_t*)(image->pixels + y * image->stride);
        for(int x = 0; x < image->width; x++) {
            PLUTOGFX_INIT_UNPACK_PIXEL(src[x], r, g, b, a);
            PLUTOGFX_UNPREMULTIPLY_PIXEL(r, g, b, a);
            row[x * 4 + 0] = r;
            row[x * 4 + 1] = g;
            row[x * 4 + 2] = b;
            row[x * 4 + 3] = a;
        }

        png_write_row(png, row);
    }

    png_write_end(png, info);
    png_destroy_write_struct(&png, &info);
    free(row);
    return true;
}

bool plutogfx_image_write_to_jpeg_stream(const plutogfx_image_t* image, plutogfx_output_stream_t* output, int quality)
{
    if(image->jpeg_data && quality >= 100) {
        plutogfx_output_stream_write(output, image->jpeg_data, image->jpeg_length);
        return true;
    }

    tjhandle tj = tjInitCompress();
    if(tj == NULL) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        return false;
    }

    const int subsamp = image->jpeg_colorspace == PLUTOGFX_COLORSPACE_GRAY ? TJSAMP_GRAY : TJSAMP_420;

    unsigned char* jpeg_data = NULL;
    unsigned long jpeg_size = 0;
    if(tjCompress2(tj, image->pixels, image->width, image->stride, image->height, PLUTOGFX_TJPF_ARGB32,
        &jpeg_data, &jpeg_size, subsamp, PLUTOGFX_CLAMP(quality, 1, 100), 0) == -1) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        tjFree(jpeg_data);
        tjDestroy(tj);
        return false;
    }

    plutogfx_output_stream_write(output, jpeg_data, jpeg_size);
    tjFree(jpeg_data);
    tjDestroy(tj);
    return true;
}

bool plutogfx_image_write_to_webp_stream(const plutogfx_image_t* image, plutogfx_output_stream_t* output, int quality)
{
#ifndef PLUTOGFX_HAS_WEBP
    plutogfx_set_error_message("webp error: built without webp");
    return false;
#else
    if(image->width > WEBP_MAX_DIMENSION || image->height > WEBP_MAX_DIMENSION) {
        plutogfx_set_error_message("webp error: image too large %dx%d", image->width, image->height);
        return false;
    }

    uint8_t* webp_pixels = malloc(image->stride * image->height);
    if(webp_pixels == NULL) {
        plutogfx_set_error_message("webp error: out of memory");
        return false;
    }

    for(int y = 0; y < image->height; y++) {
        const uint32_t* src = (const uint32_t*)(image->pixels + y * image->stride);
        uint8_t* dst = webp_pixels + y * image->stride;
        for(int x = 0; x < image->width; x++) {
            PLUTOGFX_INIT_UNPACK_PIXEL(src[x], r, g, b, a);
            PLUTOGFX_UNPREMULTIPLY_PIXEL(r, g, b, a);
            dst[x * 4 + 0] = r;
            dst[x * 4 + 1] = g;
            dst[x * 4 + 2] = b;
            dst[x * 4 + 3] = a;
        }
    }

    uint8_t* webp_data = NULL;
    size_t webp_size = WebPEncodeRGBA(webp_pixels, image->width, image->height, image->stride,
        PLUTOGFX_CLAMP(quality, 0, 100), &webp_data);
    free(webp_pixels);
    if(webp_size == 0) {
        plutogfx_set_error_message("webp error: encode failed");
        return false;
    }

    plutogfx_output_stream_write(output, webp_data, webp_size);
    WebPFree(webp_data);
    return true;
#endif
}

static bool encode_image(const plutogfx_image_t* image, plutogfx_output_stream_t* output,
    plutogfx_image_format_t format, int quality)
{
    switch(format) {
    case PLUTOGFX_IMAGE_FORMAT_PNG:
        return plutogfx_image_write_to_png_stream(image, output);
    case PLUTOGFX_IMAGE_FORMAT_JPEG:
        return plutogfx_image_write_to_jpeg_stream(image, output, quality);
    case PLUTOGFX_IMAGE_FORMAT_WEBP:
        return plutogfx_image_write_to_webp_stream(image, output, quality);
    }

    plutogfx_set_error_message("invalid image format %d", format);
    return false;
}

bool plutogfx_image_write_to_file(const plutogfx_image_t* image,
    const char* filename, plutogfx_image_format_t format, int quality)
{
    plutogfx_output_stream_t* output = plutogfx_output_stream_create_for_file(filename);
    if(output == NULL) {
        return false;
    }

    bool success = encode_image(image, output, format, quality) && plutogfx_output_stream_close(output);
    plutogfx_output_stream_destroy(output);
    return success;
}

bool plutogfx_image_write_to_stream(const plutogfx_image_t* image,
    plutogfx_stream_write_func_t write_func, void* closure,
    plutogfx_image_format_t format, int quality)
{
    plutogfx_output_stream_t* output = plutogfx_output_stream_create(write_func, NULL, closure);
    if(output == NULL) {
        return false;
    }

    bool success = encode_image(image, output, format, quality) && plutogfx_output_stream_close(output);
    plutogfx_output_stream_destroy(output);
    return success;
}
