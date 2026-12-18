#ifndef PLUTOGFX_IMAGE_H
#define PLUTOGFX_IMAGE_H

#include "plutogfx.h"
#include "plutogfx-atomic.h"
#include "plutogfx-stream.h"

typedef enum {
    PLUTOGFX_COLORSPACE_UNKNOWN,
    PLUTOGFX_COLORSPACE_GRAY,
    PLUTOGFX_COLORSPACE_RGB
} plutogfx_colorspace_t;

struct _plutogfx_image {
    plutogfx_ref_count_t ref_count;
    int width;
    int height;
    int stride;
    uint8_t* pixels;
    uint8_t* jpeg_data;
    uint32_t jpeg_length;
    plutogfx_colorspace_t jpeg_colorspace;
};

plutogfx_image_t* plutogfx_image_create(int width, int height);

bool plutogfx_image_write_to_png_stream(const plutogfx_image_t* image, plutogfx_output_stream_t* output);
bool plutogfx_image_write_to_jpeg_stream(const plutogfx_image_t* image, plutogfx_output_stream_t* output, int quality);
bool plutogfx_image_write_to_webp_stream(const plutogfx_image_t* image, plutogfx_output_stream_t* output, int quality);

#define PLUTOGFX_UNPACK_PIXEL(pixel, r, g, b, a) \
    do { \
        const uint32_t pixel__ = (pixel); \
        (a) = (pixel__ >> 24) & 0xFF; \
        (r) = (pixel__ >> 16) & 0xFF; \
        (g) = (pixel__ >> 8)  & 0xFF; \
        (b) = (pixel__ >> 0)  & 0xFF; \
    } while(0)

#define PLUTOGFX_INIT_UNPACK_PIXEL(pixel, r, g, b, a) \
    uint32_t r, g, b, a; \
    PLUTOGFX_UNPACK_PIXEL(pixel, r, g, b, a)

#define PLUTOGFX_PACK_PIXEL(r, g, b, a) \
    (((uint32_t)(a) << 24) | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))

#define PLUTOGFX_PREMULTIPLY_PIXEL(r, g, b, a) \
    do { \
        (r) = ((r) * (a) + 128 + (((r) * (a) + 128) >> 8)) >> 8; \
        (g) = ((g) * (a) + 128 + (((g) * (a) + 128) >> 8)) >> 8; \
        (b) = ((b) * (a) + 128 + (((b) * (a) + 128) >> 8)) >> 8; \
    } while(0)

#define PLUTOGFX_UNPREMULTIPLY_PIXEL(r, g, b, a) \
    do { \
        if((a)) { \
            (r) = (r) >= (a) ? 255 : (255 * (r) + (a) / 2) / (a); \
            (g) = (g) >= (a) ? 255 : (255 * (g) + (a) / 2) / (a); \
            (b) = (b) >= (a) ? 255 : (255 * (b) + (a) / 2) / (a); \
        } else { \
            (r) = (g) = (b) = 0; \
        } \
    } while(0)

#endif // PLUTOGFX_IMAGE_H
