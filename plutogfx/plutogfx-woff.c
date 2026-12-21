#include "plutogfx-woff.h"

#ifdef PLUTOGFX_HAS_BROTLI
#include <brotli/decode.h>
#include "plutogfx-array.h"
#endif
#include <zlib.h>

#include <stdlib.h>
#include <string.h>

#define WOFF_MAX_SFNT_SIZE 0x4000000u

#define WOFF_TAG(a, b, c, d) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))

#define TAG_TTCF WOFF_TAG('t', 't', 'c', 'f')
#define TAG_WOFF WOFF_TAG('w', 'O', 'F', 'F')

#define ROUND4(value) (((value) + 3) & ~3u)

#define WRITE_U16(p, v) \
    do { \
        *(p)++ = (uint8_t)((v) >> 8); \
        *(p)++ = (uint8_t)(v); \
    } while(0)

#define WRITE_U32(p, v) \
    do { \
        *(p)++ = (uint8_t)((v) >> 24); \
        *(p)++ = (uint8_t)((v) >> 16); \
        *(p)++ = (uint8_t)((v) >> 8); \
        *(p)++ = (uint8_t)(v); \
    } while(0)

typedef struct {
    const uint8_t* data;
    uint32_t length;
    uint32_t offset;
} woff_stream_t;

static bool stream_skip(woff_stream_t* stream, uint32_t count)
{
    if(count > stream->length - stream->offset)
        return false;
    stream->offset += count;
    return true;
}

static bool read_u16(woff_stream_t* stream, uint16_t* value)
{
    if(2 > stream->length - stream->offset)
        return false;
    const uint8_t* p = stream->data + stream->offset;
    *value = (uint16_t)((p[0] << 8) | p[1]);
    stream->offset += 2;
    return true;
}

static bool read_u32(woff_stream_t* stream, uint32_t* value)
{
    if(4 > stream->length - stream->offset)
        return false;
    const uint8_t* p = stream->data + stream->offset;
    *value = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
    stream->offset += 4;
    return true;
}

static void write_sfnt_header(uint8_t* p, uint32_t flavor, uint16_t num_tables)
{
    int entry_selector = 0;
    while((2 << entry_selector) <= num_tables)
        entry_selector++;
    const int search_range = (1 << entry_selector) * 16;
    const int range_shift = num_tables * 16 - search_range;
    WRITE_U32(p, flavor);
    WRITE_U16(p, num_tables);
    WRITE_U16(p, search_range);
    WRITE_U16(p, entry_selector);
    WRITE_U16(p, range_shift);
}

typedef struct {
    uint32_t tag;
    uint32_t offset;
    uint32_t comp_length;
    uint32_t orig_length;
    uint32_t checksum;
    uint32_t orig_offset;
} woff_table_t;

static int compare_offsets(const void* a, const void* b)
{
    uint32_t offset1 = (*(const woff_table_t* const*)a)->offset;
    uint32_t offset2 = (*(const woff_table_t* const*)b)->offset;
    return (offset1 > offset2) - (offset1 < offset2);
}

static uint8_t* decode_woff(const uint8_t* data, uint32_t length, uint32_t* sfnt_length)
{
    woff_stream_t stream = {data, length, 0};

    uint32_t signature, flavor, woff_length, total_sfnt_size;
    uint32_t meta_offset, meta_length, meta_orig_length, priv_offset, priv_length;
    uint16_t num_tables;
    if(!read_u32(&stream, &signature)
        || !read_u32(&stream, &flavor)
        || !read_u32(&stream, &woff_length)
        || !read_u16(&stream, &num_tables)
        || !stream_skip(&stream, 2)
        || !read_u32(&stream, &total_sfnt_size)
        || !stream_skip(&stream, 4)
        || !read_u32(&stream, &meta_offset)
        || !read_u32(&stream, &meta_length)
        || !read_u32(&stream, &meta_orig_length)
        || !read_u32(&stream, &priv_offset)
        || !read_u32(&stream, &priv_length)) {
        plutogfx_set_error_message("woff error: invalid header");
        return NULL;
    }

    if(signature != TAG_WOFF
        || flavor == TAG_WOFF
        || flavor == TAG_TTCF
        || woff_length != length
        || num_tables == 0
        || num_tables > 0xFFF
        || 44 + num_tables * 20u >= woff_length
        || 12 + num_tables * 16u >= total_sfnt_size
        || (total_sfnt_size & 3) != 0
        || (meta_offset == 0 && (meta_length != 0 || meta_orig_length != 0))
        || (meta_length != 0 && meta_orig_length == 0)
        || (priv_offset == 0 && priv_length != 0)) {
        plutogfx_set_error_message("woff error: invalid header");
        return NULL;
    }

    uint8_t* sfnt = NULL;
    woff_table_t* tables = malloc(num_tables * sizeof(woff_table_t));
    woff_table_t** indices = malloc(num_tables * sizeof(woff_table_t*));

    uint32_t old_tag = 0;
    for(int i = 0; i < num_tables; i++) {
        woff_table_t* table = tables + i;
        if(!read_u32(&stream, &table->tag)
            || !read_u32(&stream, &table->offset)
            || !read_u32(&stream, &table->comp_length)
            || !read_u32(&stream, &table->orig_length)
            || !read_u32(&stream, &table->checksum)
            || table->tag <= old_tag) {
            goto invalid;
        }

        old_tag = table->tag;
        indices[i] = table;
    }

    qsort(indices, num_tables, sizeof(woff_table_t*), compare_offsets);

    uint32_t woff_offset = 44 + num_tables * 20u;
    uint32_t sfnt_offset = 12 + num_tables * 16u;
    for(int i = 0; i < num_tables; i++) {
        woff_table_t* table = indices[i];
        if(table->offset != woff_offset
            || table->comp_length > woff_length
            || table->offset > woff_length - table->comp_length
            || table->orig_length > total_sfnt_size
            || sfnt_offset > total_sfnt_size - table->orig_length
            || table->comp_length > table->orig_length) {
            goto invalid;
        }

        table->orig_offset = sfnt_offset;
        woff_offset += ROUND4(table->comp_length);
        sfnt_offset += ROUND4(table->orig_length);
    }

    if(meta_offset) {
        if(meta_offset != woff_offset || meta_length > woff_length - meta_offset)
            goto invalid;
        woff_offset += meta_length;
    }

    if(priv_offset) {
        woff_offset = ROUND4(woff_offset);
        if(priv_offset != woff_offset || priv_length > woff_length - priv_offset)
            goto invalid;
        woff_offset += priv_length;
    }

    if(sfnt_offset > WOFF_MAX_SFNT_SIZE
        || (sfnt_offset >> 6) > woff_offset
        || sfnt_offset != total_sfnt_size
        || woff_offset != woff_length) {
        goto invalid;
    }

    sfnt = malloc(total_sfnt_size);
    write_sfnt_header(sfnt, flavor, num_tables);

    uint8_t* p = sfnt + 12;
    for(int i = 0; i < num_tables; i++) {
        const woff_table_t* table = tables + i;
        WRITE_U32(p, table->tag);
        WRITE_U32(p, table->checksum);
        WRITE_U32(p, table->orig_offset);
        WRITE_U32(p, table->orig_length);
        if(table->comp_length == table->orig_length) {
            memcpy(sfnt + table->orig_offset, data + table->offset, table->orig_length);
        } else {
            uLongf output_length = table->orig_length;
            if(uncompress(sfnt + table->orig_offset, &output_length, data + table->offset, table->comp_length) != Z_OK
                || output_length != table->orig_length) {
                goto invalid;
            }
        }

        uint32_t end_offset = table->orig_offset + table->orig_length;
        while(end_offset & 3) {
            sfnt[end_offset++] = 0;
        }
    }

    *sfnt_length = total_sfnt_size;
    goto cleanup;
invalid:
    plutogfx_set_error_message("woff error: invalid font data");
    free(sfnt);
    sfnt = NULL;
cleanup:
    free(tables);
    free(indices);
    return sfnt;
}

#ifdef PLUTOGFX_HAS_BROTLI

#define WOFF2_MAX_UNCOMPRESSED_SIZE (1 << 26)
#define WOFF2_MAX_SFNT_SIZE (30 * 1024 * 1024)

#define TAG_GLYF WOFF_TAG('g', 'l', 'y', 'f')
#define TAG_HEAD WOFF_TAG('h', 'e', 'a', 'd')
#define TAG_HHEA WOFF_TAG('h', 'h', 'e', 'a')
#define TAG_HMTX WOFF_TAG('h', 'm', 't', 'x')
#define TAG_LOCA WOFF_TAG('l', 'o', 'c', 'a')
#define TAG_MAXP WOFF_TAG('m', 'a', 'x', 'p')
#define TAG_WOF2 WOFF_TAG('w', 'O', 'F', '2')

#define N_CONTOUR_STREAM 0
#define N_POINTS_STREAM 1
#define FLAG_STREAM 2
#define GLYPH_STREAM 3
#define COMPOSITE_STREAM 4
#define BBOX_STREAM 5
#define INSTRUCTION_STREAM 6
#define NUM_SUBSTREAMS 7

#define HAVE_OVERLAP_SIMPLE_BITMAP 0x1

#define FLAG_ARG_1_AND_2_ARE_WORDS (1 << 0)
#define FLAG_WE_HAVE_A_SCALE (1 << 3)
#define FLAG_MORE_COMPONENTS (1 << 5)
#define FLAG_WE_HAVE_AN_X_AND_Y_SCALE (1 << 6)
#define FLAG_WE_HAVE_A_TWO_BY_TWO (1 << 7)
#define FLAG_WE_HAVE_INSTRUCTIONS (1 << 8)

#define GLYF_ON_CURVE (1 << 0)
#define GLYF_X_SHORT (1 << 1)
#define GLYF_Y_SHORT (1 << 2)
#define GLYF_REPEAT (1 << 3)
#define GLYF_THIS_X_IS_SAME (1 << 4)
#define GLYF_THIS_Y_IS_SAME (1 << 5)
#define GLYF_OVERLAP_SIMPLE (1 << 6)

static const uint32_t known_tags[63] = {
    WOFF_TAG('c', 'm', 'a', 'p'), WOFF_TAG('h', 'e', 'a', 'd'), WOFF_TAG('h', 'h', 'e', 'a'),
    WOFF_TAG('h', 'm', 't', 'x'), WOFF_TAG('m', 'a', 'x', 'p'), WOFF_TAG('n', 'a', 'm', 'e'),
    WOFF_TAG('O', 'S', '/', '2'), WOFF_TAG('p', 'o', 's', 't'), WOFF_TAG('c', 'v', 't', ' '),
    WOFF_TAG('f', 'p', 'g', 'm'), WOFF_TAG('g', 'l', 'y', 'f'), WOFF_TAG('l', 'o', 'c', 'a'),
    WOFF_TAG('p', 'r', 'e', 'p'), WOFF_TAG('C', 'F', 'F', ' '), WOFF_TAG('V', 'O', 'R', 'G'),
    WOFF_TAG('E', 'B', 'D', 'T'), WOFF_TAG('E', 'B', 'L', 'C'), WOFF_TAG('g', 'a', 's', 'p'),
    WOFF_TAG('h', 'd', 'm', 'x'), WOFF_TAG('k', 'e', 'r', 'n'), WOFF_TAG('L', 'T', 'S', 'H'),
    WOFF_TAG('P', 'C', 'L', 'T'), WOFF_TAG('V', 'D', 'M', 'X'), WOFF_TAG('v', 'h', 'e', 'a'),
    WOFF_TAG('v', 'm', 't', 'x'), WOFF_TAG('B', 'A', 'S', 'E'), WOFF_TAG('G', 'D', 'E', 'F'),
    WOFF_TAG('G', 'P', 'O', 'S'), WOFF_TAG('G', 'S', 'U', 'B'), WOFF_TAG('E', 'B', 'S', 'C'),
    WOFF_TAG('J', 'S', 'T', 'F'), WOFF_TAG('M', 'A', 'T', 'H'), WOFF_TAG('C', 'B', 'D', 'T'),
    WOFF_TAG('C', 'B', 'L', 'C'), WOFF_TAG('C', 'O', 'L', 'R'), WOFF_TAG('C', 'P', 'A', 'L'),
    WOFF_TAG('S', 'V', 'G', ' '), WOFF_TAG('s', 'b', 'i', 'x'), WOFF_TAG('a', 'c', 'n', 't'),
    WOFF_TAG('a', 'v', 'a', 'r'), WOFF_TAG('b', 'd', 'a', 't'), WOFF_TAG('b', 'l', 'o', 'c'),
    WOFF_TAG('b', 's', 'l', 'n'), WOFF_TAG('c', 'v', 'a', 'r'), WOFF_TAG('f', 'd', 's', 'c'),
    WOFF_TAG('f', 'e', 'a', 't'), WOFF_TAG('f', 'm', 't', 'x'), WOFF_TAG('f', 'v', 'a', 'r'),
    WOFF_TAG('g', 'v', 'a', 'r'), WOFF_TAG('h', 's', 't', 'y'), WOFF_TAG('j', 'u', 's', 't'),
    WOFF_TAG('l', 'c', 'a', 'r'), WOFF_TAG('m', 'o', 'r', 't'), WOFF_TAG('m', 'o', 'r', 'x'),
    WOFF_TAG('o', 'p', 'b', 'd'), WOFF_TAG('p', 'r', 'o', 'p'), WOFF_TAG('t', 'r', 'a', 'k'),
    WOFF_TAG('Z', 'a', 'p', 'f'), WOFF_TAG('S', 'i', 'l', 'f'), WOFF_TAG('G', 'l', 'a', 't'),
    WOFF_TAG('G', 'l', 'o', 'c'), WOFF_TAG('F', 'e', 'a', 't'), WOFF_TAG('S', 'i', 'l', 'l')
};

typedef struct {
    uint32_t tag;
    bool transformed;
    uint32_t orig_length;
    uint32_t transform_length;
    uint32_t src_offset;
    uint32_t dst_offset;
    uint32_t dst_length;
} woff2_table_t;

typedef struct {
    uint32_t start;
    uint32_t offset;
    uint32_t size;
} woff2_substream_t;

typedef struct {
    int x;
    int y;
    bool on_curve;
} woff2_point_t;

PLUTOGFX_ARRAY_TYPEDEF(woff2_point_t, woff2_point_array_t);

typedef struct {
    woff2_table_t* glyf_table;
    woff2_table_t* loca_table;
    uint16_t num_glyphs;
    uint16_t num_hmetrics;
    int16_t* x_mins;
} woff2_info_t;

static bool stream_seek(woff_stream_t* stream, uint32_t offset)
{
    if(offset > stream->length)
        return false;
    stream->offset = offset;
    return true;
}

static bool stream_read(woff_stream_t* stream, uint8_t* dst, uint32_t count)
{
    if(count > stream->length - stream->offset)
        return false;
    memcpy(dst, stream->data + stream->offset, count);
    stream->offset += count;
    return true;
}

static bool read_u8(woff_stream_t* stream, uint8_t* value)
{
    if(stream->offset >= stream->length)
        return false;
    *value = stream->data[stream->offset++];
    return true;
}

static bool read_255_u16(woff_stream_t* stream, uint16_t* value)
{
    static const uint8_t one_more_byte_code1 = 255;
    static const uint8_t one_more_byte_code2 = 254;
    static const uint8_t word_code = 253;
    static const uint16_t lowest_u_code = 253;

    uint8_t code;
    if(!read_u8(stream, &code))
        return false;
    if(code == word_code)
        return read_u16(stream, value);
    if(code == one_more_byte_code1 || code == one_more_byte_code2) {
        uint8_t byte;
        if(!read_u8(stream, &byte))
            return false;
        if(code == one_more_byte_code1) {
            *value = byte + lowest_u_code;
        } else {
            *value = byte + lowest_u_code * 2;
        }

        return true;
    }

    *value = code;
    return true;
}

static bool read_base128(woff_stream_t* stream, uint32_t* value)
{
    uint32_t result = 0;
    for(int i = 0; i < 5; i++) {
        uint8_t code;
        if(!read_u8(stream, &code))
            return false;
        if(i == 0 && code == 0x80)
            return false;
        if(result & 0xFE000000)
            return false;
        result = (result << 7) | (code & 0x7F);
        if((code & 0x80) == 0) {
            *value = result;
            return true;
        }
    }

    return false;
}

static uint32_t compute_checksum(const uint8_t* data, uint32_t length)
{
    uint32_t checksum = 0;
    uint32_t aligned_length = length & ~3u;
    uint32_t i = 0;
    for(; i < aligned_length; i += 4)
        checksum += ((uint32_t)data[i] << 24) | ((uint32_t)data[i + 1] << 16) | ((uint32_t)data[i + 2] << 8) | (uint32_t)data[i + 3];
    for(int shift = 24; i < length; i++, shift -= 8)
        checksum += (uint32_t)data[i] << shift;
    return checksum;
}

static uint8_t* sfnt_reserve(plutogfx_byte_array_t* sfnt, uint32_t length)
{
    if(length > WOFF2_MAX_SFNT_SIZE - (uint32_t)sfnt->size)
        return NULL;
    plutogfx_array_ensure(sfnt, (int)length);
    return sfnt->data + sfnt->size;
}

static bool sfnt_write(plutogfx_byte_array_t* sfnt, const uint8_t* data, uint32_t length)
{
    uint8_t* dst = sfnt_reserve(sfnt, length);
    if(dst == NULL)
        return false;
    memcpy(dst, data, length);
    sfnt->size += length;
    return true;
}

static bool sfnt_pad4(plutogfx_byte_array_t* sfnt)
{
    static const uint8_t zeroes[3] = {0, 0, 0};
    return sfnt_write(sfnt, zeroes, ROUND4((uint32_t)sfnt->size) - (uint32_t)sfnt->size);
}

static woff2_table_t* find_table(woff2_table_t** tables, int num_tables, uint32_t tag)
{
    for(int i = 0; i < num_tables; i++) {
        if(tables[i]->tag == tag) {
            return tables[i];
        }
    }

    return NULL;
}

static int compare_tables(const void* a, const void* b)
{
    uint32_t tag1 = (*(const woff2_table_t* const*)a)->tag;
    uint32_t tag2 = (*(const woff2_table_t* const*)b)->tag;
    return (tag1 > tag2) - (tag1 < tag2);
}

static int with_sign(uint8_t flag, int base_value)
{
    return (flag & 1) ? base_value : -base_value;
}

static bool safe_int_addition(int a, int b, int* result)
{
    if((a > 0 && b > INT32_MAX - a) || (a < 0 && b < INT32_MIN - a))
        return false;
    *result = a + b;
    return true;
}

static bool decode_triplets(const uint8_t* flags_in, const uint8_t* in, uint32_t in_size,
    uint32_t n_points, woff2_point_t* result, uint32_t* in_bytes_used)
{
    if(n_points > in_size)
        return false;
    int x = 0;
    int y = 0;
    uint32_t triplet_index = 0;
    for(uint32_t i = 0; i < n_points; i++) {
        uint8_t flag = flags_in[i];
        bool on_curve = !(flag >> 7);
        flag &= 0x7F;

        uint32_t data_bytes;
        if(flag < 84) {
            data_bytes = 1;
        } else if(flag < 120) {
            data_bytes = 2;
        } else if(flag < 124) {
            data_bytes = 3;
        } else {
            data_bytes = 4;
        }

        if(data_bytes > in_size - triplet_index)
            return false;
        int dx, dy;
        if(flag < 10) {
            dx = 0;
            dy = with_sign(flag, ((flag & 14) << 7) + in[triplet_index]);
        } else if(flag < 20) {
            dx = with_sign(flag, (((flag - 10) & 14) << 7) + in[triplet_index]);
            dy = 0;
        } else if(flag < 84) {
            int b0 = flag - 20;
            int b1 = in[triplet_index];
            dx = with_sign(flag, 1 + (b0 & 0x30) + (b1 >> 4));
            dy = with_sign(flag >> 1, 1 + ((b0 & 0x0C) << 2) + (b1 & 0x0F));
        } else if(flag < 120) {
            int b0 = flag - 84;
            dx = with_sign(flag, 1 + ((b0 / 12) << 8) + in[triplet_index]);
            dy = with_sign(flag >> 1, 1 + (((b0 % 12) >> 2) << 8) + in[triplet_index + 1]);
        } else if(flag < 124) {
            int b2 = in[triplet_index + 1];
            dx = with_sign(flag, (in[triplet_index] << 4) + (b2 >> 4));
            dy = with_sign(flag >> 1, ((b2 & 0x0F) << 8) + in[triplet_index + 2]);
        } else {
            dx = with_sign(flag, (in[triplet_index] << 8) + in[triplet_index + 1]);
            dy = with_sign(flag >> 1, (in[triplet_index + 2] << 8) + in[triplet_index + 3]);
        }

        triplet_index += data_bytes;
        if(!safe_int_addition(x, dx, &x) || !safe_int_addition(y, dy, &y))
            return false;
        result[i].x = x;
        result[i].y = y;
        result[i].on_curve = on_curve;
    }

    *in_bytes_used = triplet_index;
    return true;
}

static bool store_points(uint32_t n_points, const woff2_point_t* points, uint16_t n_contours, uint16_t instruction_length,
    bool have_overlap, uint8_t* dst, uint32_t dst_size, uint32_t* glyph_size)
{
    uint32_t flag_offset = 10 + 2 * n_contours + 2 + instruction_length;
    uint8_t last_flag = 0xFF;
    uint8_t repeat_count = 0;
    int last_x = 0;
    int last_y = 0;
    uint32_t x_bytes = 0;
    uint32_t y_bytes = 0;
    for(uint32_t i = 0; i < n_points; i++) {
        const woff2_point_t* point = &points[i];
        uint8_t flag = point->on_curve ? GLYF_ON_CURVE : 0;
        int dx = point->x - last_x;
        int dy = point->y - last_y;
        if(i == 0 && have_overlap)
            flag |= GLYF_OVERLAP_SIMPLE;
        if(dx == 0) {
            flag |= GLYF_THIS_X_IS_SAME;
        } else if(dx > -256 && dx < 256) {
            flag |= GLYF_X_SHORT | (dx > 0 ? GLYF_THIS_X_IS_SAME : 0);
            x_bytes += 1;
        } else {
            x_bytes += 2;
        }

        if(dy == 0) {
            flag |= GLYF_THIS_Y_IS_SAME;
        } else if(dy > -256 && dy < 256) {
            flag |= GLYF_Y_SHORT | (dy > 0 ? GLYF_THIS_Y_IS_SAME : 0);
            y_bytes += 1;
        } else {
            y_bytes += 2;
        }

        if(flag == last_flag && repeat_count != 255) {
            dst[flag_offset - 1] |= GLYF_REPEAT;
            repeat_count++;
        } else {
            if(repeat_count != 0) {
                if(flag_offset >= dst_size)
                    return false;
                dst[flag_offset++] = repeat_count;
            }

            if(flag_offset >= dst_size)
                return false;
            dst[flag_offset++] = flag;
            repeat_count = 0;
        }

        last_x = point->x;
        last_y = point->y;
        last_flag = flag;
    }

    if(repeat_count != 0) {
        if(flag_offset >= dst_size)
            return false;
        dst[flag_offset++] = repeat_count;
    }

    if(x_bytes + y_bytes > dst_size - flag_offset)
        return false;
    uint32_t x_offset = flag_offset;
    uint32_t y_offset = flag_offset + x_bytes;
    last_x = 0;
    last_y = 0;
    for(uint32_t i = 0; i < n_points; i++) {
        int dx = points[i].x - last_x;
        int dy = points[i].y - last_y;
        if(dx > -256 && dx < 256) {
            if(dx != 0) {
                dst[x_offset++] = (uint8_t)(dx < 0 ? -dx : dx);
            }
        } else {
            uint8_t* p = dst + x_offset;
            WRITE_U16(p, dx);
            x_offset += 2;
        }

        if(dy > -256 && dy < 256) {
            if(dy != 0) {
                dst[y_offset++] = (uint8_t)(dy < 0 ? -dy : dy);
            }
        } else {
            uint8_t* p = dst + y_offset;
            WRITE_U16(p, dy);
            y_offset += 2;
        }

        last_x += dx;
        last_y += dy;
    }

    *glyph_size = y_offset;
    return true;
}

static void compute_bbox(uint32_t n_points, const woff2_point_t* points, uint8_t* dst, uint16_t* x_min_out)
{
    int x_min = 0;
    int y_min = 0;
    int x_max = 0;
    int y_max = 0;
    if(n_points > 0) {
        x_min = x_max = points[0].x;
        y_min = y_max = points[0].y;
    }

    for(uint32_t i = 1; i < n_points; i++) {
        x_min = PLUTOGFX_MIN(points[i].x, x_min);
        y_min = PLUTOGFX_MIN(points[i].y, y_min);
        x_max = PLUTOGFX_MAX(points[i].x, x_max);
        y_max = PLUTOGFX_MAX(points[i].y, y_max);
    }

    uint8_t* p = dst + 2;
    WRITE_U16(p, x_min);
    WRITE_U16(p, y_min);
    WRITE_U16(p, x_max);
    WRITE_U16(p, y_max);
    *x_min_out = (uint16_t)x_min;
}

static bool composite_glyph_size(woff_stream_t* stream, uint32_t offset, uint32_t* size, bool* have_instructions)
{
    if(!stream_seek(stream, offset))
        return false;
    uint16_t flags = FLAG_MORE_COMPONENTS;
    bool we_have_instructions = false;
    while(flags & FLAG_MORE_COMPONENTS) {
        if(!read_u16(stream, &flags))
            return false;
        we_have_instructions |= (flags & FLAG_WE_HAVE_INSTRUCTIONS) != 0;
        uint32_t arg_size = 2;
        if(flags & FLAG_ARG_1_AND_2_ARE_WORDS) {
            arg_size += 4;
        } else {
            arg_size += 2;
        }

        if(flags & FLAG_WE_HAVE_A_SCALE) {
            arg_size += 2;
        } else if(flags & FLAG_WE_HAVE_AN_X_AND_Y_SCALE) {
            arg_size += 4;
        } else if(flags & FLAG_WE_HAVE_A_TWO_BY_TWO) {
            arg_size += 8;
        }

        if(!stream_skip(stream, arg_size)) {
            return false;
        }
    }

    *size = stream->offset - offset;
    *have_instructions = we_have_instructions;
    return true;
}

static bool reconstruct_glyf(woff_stream_t* stream, woff2_info_t* info, plutogfx_byte_array_t* sfnt,
    uint32_t* glyf_checksum, uint32_t* loca_checksum)
{
    const uint32_t start = stream->offset;
    const uint32_t transform_length = info->glyf_table->transform_length;

    uint16_t option_flags, num_glyphs, index_format;
    if(!stream_skip(stream, 2)
        || !read_u16(stream, &option_flags)
        || !read_u16(stream, &num_glyphs)
        || !read_u16(stream, &index_format)) {
        return false;
    }

    const uint32_t offset_size = index_format ? 4 : 2;
    if(info->loca_table->orig_length != offset_size * (num_glyphs + 1u))
        return false;
    uint32_t offset = 2 + 2 + 2 + 2 + NUM_SUBSTREAMS * 4;
    if(offset > transform_length)
        return false;
    woff2_substream_t substreams[NUM_SUBSTREAMS];
    for(int i = 0; i < NUM_SUBSTREAMS; i++) {
        uint32_t size;
        if(!read_u32(stream, &size) || size > transform_length - offset)
            return false;
        substreams[i].start = start + offset;
        substreams[i].offset = start + offset;
        substreams[i].size = size;
        offset += size;
    }

    uint32_t overlap_bitmap_offset = 0;
    if(option_flags & HAVE_OVERLAP_SIMPLE_BITMAP) {
        uint32_t overlap_bitmap_length = (num_glyphs + 7u) >> 3;
        if(overlap_bitmap_length > transform_length - offset)
            return false;
        overlap_bitmap_offset = start + offset;
    }

    const uint32_t bbox_bitmap_offset = substreams[BBOX_STREAM].offset;
    substreams[BBOX_STREAM].offset += ((num_glyphs + 31u) >> 5) << 2;

    bool success = false;
    uint32_t points_size = 0;
    uint32_t* loca_values = malloc((num_glyphs + 1u) * sizeof(uint32_t));
    plutogfx_uint16_array_t n_points;
    woff2_point_array_t points;
    plutogfx_array_init(&n_points);
    plutogfx_array_init(&points);

    info->num_glyphs = num_glyphs;
    info->x_mins = malloc((num_glyphs + 1u) * sizeof(int16_t));
    info->glyf_table->dst_offset = sfnt->size;
    for(uint32_t i = 0; i < num_glyphs; i++) {
        loca_values[i] = sfnt->size - info->glyf_table->dst_offset;

        uint8_t bbox_bitmap;
        if(!stream_seek(stream, bbox_bitmap_offset + (i >> 3)) || !read_u8(stream, &bbox_bitmap))
            goto cleanup;
        const bool have_bbox = bbox_bitmap & (0x80 >> (i & 7));

        uint16_t n_contours;
        if(!stream_seek(stream, substreams[N_CONTOUR_STREAM].offset) || !read_u16(stream, &n_contours))
            goto cleanup;
        substreams[N_CONTOUR_STREAM].offset += 2;

        uint8_t* glyph = NULL;
        uint32_t glyph_size = 0;
        uint16_t x_min = 0;
        if(n_contours == 0xFFFF) {
            if(!have_bbox)
                goto cleanup;
            uint32_t composite_size;
            bool have_instructions;
            if(!composite_glyph_size(stream, substreams[COMPOSITE_STREAM].offset, &composite_size, &have_instructions))
                goto cleanup;
            uint16_t instruction_length = 0;
            if(have_instructions) {
                if(!stream_seek(stream, substreams[GLYPH_STREAM].offset) || !read_255_u16(stream, &instruction_length))
                    goto cleanup;
                substreams[GLYPH_STREAM].offset = stream->offset;
            }

            glyph = sfnt_reserve(sfnt, 12 + composite_size + instruction_length);
            if(glyph == NULL)
                goto cleanup;
            uint8_t* p = glyph;
            WRITE_U16(p, n_contours);
            if(!stream_seek(stream, substreams[BBOX_STREAM].offset) || !stream_read(stream, glyph + 2, 8))
                goto cleanup;
            substreams[BBOX_STREAM].offset += 8;
            x_min = (uint16_t)((glyph[2] << 8) | glyph[3]);

            if(!stream_seek(stream, substreams[COMPOSITE_STREAM].offset) || !stream_read(stream, glyph + 10, composite_size))
                goto cleanup;
            substreams[COMPOSITE_STREAM].offset += composite_size;
            glyph_size = 10 + composite_size;
            if(have_instructions) {
                p = glyph + glyph_size;
                WRITE_U16(p, instruction_length);
                glyph_size += 2;
                if(!stream_seek(stream, substreams[INSTRUCTION_STREAM].offset) || !stream_read(stream, glyph + glyph_size, instruction_length))
                    goto cleanup;
                substreams[INSTRUCTION_STREAM].offset += instruction_length;
                glyph_size += instruction_length;
            }
        } else if(n_contours > 0) {
            bool have_overlap = false;
            if(overlap_bitmap_offset) {
                uint8_t overlap_bitmap;
                if(!stream_seek(stream, overlap_bitmap_offset + (i >> 3)) || !read_u8(stream, &overlap_bitmap))
                    goto cleanup;
                have_overlap = overlap_bitmap & (0x80 >> (i & 7));
            }

            plutogfx_array_resize(&n_points, n_contours, 0);
            if(!stream_seek(stream, substreams[N_POINTS_STREAM].offset))
                goto cleanup;
            uint32_t total_n_points = 0;
            for(int j = 0; j < n_contours; j++) {
                if(!read_255_u16(stream, &n_points.data[j]))
                    goto cleanup;
                total_n_points += n_points.data[j];
            }

            substreams[N_POINTS_STREAM].offset = stream->offset;
            if(total_n_points > substreams[FLAG_STREAM].size - points_size)
                goto cleanup;
            points_size += total_n_points;

            const uint32_t triplet_used = substreams[GLYPH_STREAM].offset - substreams[GLYPH_STREAM].start;
            if(triplet_used > substreams[GLYPH_STREAM].size)
                goto cleanup;
            plutogfx_array_resize(&points, (int)total_n_points, (woff2_point_t){0});
            uint32_t triplet_bytes_used;
            if(!decode_triplets(stream->data + substreams[FLAG_STREAM].offset, stream->data + substreams[GLYPH_STREAM].offset,
                substreams[GLYPH_STREAM].size - triplet_used, total_n_points, points.data, &triplet_bytes_used)) {
                goto cleanup;
            }

            substreams[FLAG_STREAM].offset += total_n_points;
            substreams[GLYPH_STREAM].offset += triplet_bytes_used;

            uint16_t instruction_length;
            if(!stream_seek(stream, substreams[GLYPH_STREAM].offset) || !read_255_u16(stream, &instruction_length))
                goto cleanup;
            substreams[GLYPH_STREAM].offset = stream->offset;
            if(total_n_points >= (1 << 27))
                goto cleanup;
            const uint32_t size_needed = 12 + 2 * n_contours + 5 * total_n_points + instruction_length;
            glyph = sfnt_reserve(sfnt, size_needed);
            if(glyph == NULL)
                goto cleanup;
            uint8_t* p = glyph;
            WRITE_U16(p, n_contours);
            if(have_bbox) {
                if(!stream_seek(stream, substreams[BBOX_STREAM].offset) || !stream_read(stream, glyph + 2, 8))
                    goto cleanup;
                substreams[BBOX_STREAM].offset += 8;
                x_min = (uint16_t)((glyph[2] << 8) | glyph[3]);
            } else {
                compute_bbox(total_n_points, points.data, glyph, &x_min);
            }

            p = glyph + 10;
            int end_point = -1;
            for(int j = 0; j < n_contours; j++) {
                end_point += n_points.data[j];
                if(end_point >= 65536)
                    goto cleanup;
                WRITE_U16(p, end_point);
            }

            WRITE_U16(p, instruction_length);
            glyph_size = 10 + 2 * n_contours + 2;
            if(!stream_seek(stream, substreams[INSTRUCTION_STREAM].offset) || !stream_read(stream, glyph + glyph_size, instruction_length))
                goto cleanup;
            substreams[INSTRUCTION_STREAM].offset += instruction_length;
            if(!store_points(total_n_points, points.data, n_contours, instruction_length, have_overlap, glyph, size_needed, &glyph_size)) {
                goto cleanup;
            }
        } else if(have_bbox) {
            goto cleanup;
        }

        if(glyph_size > 0) {
            *glyf_checksum += compute_checksum(glyph, glyph_size);
            sfnt->size += glyph_size;
            if(!sfnt_pad4(sfnt)) {
                goto cleanup;
            }
        }

        info->x_mins[i] = (int16_t)x_min;
    }

    info->glyf_table->dst_length = sfnt->size - info->glyf_table->dst_offset;
    loca_values[num_glyphs] = info->glyf_table->dst_length;

    const uint32_t loca_length = offset_size * (num_glyphs + 1u);
    uint8_t* loca = sfnt_reserve(sfnt, loca_length);
    if(loca == NULL)
        goto cleanup;
    uint8_t* p = loca;
    for(uint32_t i = 0; i <= num_glyphs; i++) {
        const uint32_t value = loca_values[i];
        if(index_format) {
            WRITE_U32(p, value);
        } else {
            if(value > 0x1FFFE)
                goto cleanup;
            WRITE_U16(p, value >> 1);
        }
    }

    *loca_checksum = compute_checksum(loca, loca_length);
    info->loca_table->dst_offset = sfnt->size;
    info->loca_table->dst_length = loca_length;
    sfnt->size += loca_length;
    success = true;
cleanup:
    free(loca_values);
    plutogfx_array_destroy(&n_points);
    plutogfx_array_destroy(&points);
    return success;
}

static bool get_x_mins(woff_stream_t* stream, woff2_table_t** tables, int num_tables, woff2_info_t* info)
{
    const woff2_table_t* maxp_table = find_table(tables, num_tables, TAG_MAXP);
    const woff2_table_t* head_table = find_table(tables, num_tables, TAG_HEAD);
    if(maxp_table == NULL || head_table == NULL || info->loca_table == NULL)
        return false;
    uint16_t num_glyphs;
    if(!stream_seek(stream, maxp_table->src_offset)
        || !stream_skip(stream, 4)
        || !read_u16(stream, &num_glyphs)) {
        return false;
    }

    uint16_t index_format;
    if(!stream_seek(stream, head_table->src_offset)
        || !stream_skip(stream, 50)
        || !read_u16(stream, &index_format)) {
        return false;
    }

    info->num_glyphs = num_glyphs;
    info->x_mins = malloc((num_glyphs + 1u) * sizeof(int16_t));

    uint32_t loca_offset = info->loca_table->src_offset;
    for(uint32_t i = 0; i < num_glyphs; i++) {
        if(!stream_seek(stream, loca_offset))
            return false;
        uint32_t glyf_offset;
        if(index_format) {
            if(!read_u32(stream, &glyf_offset))
                return false;
            loca_offset += 4;
        } else {
            uint16_t glyf_offset_short;
            if(!read_u16(stream, &glyf_offset_short))
                return false;
            glyf_offset = (uint32_t)glyf_offset_short << 1;
            loca_offset += 2;
        }

        uint16_t x_min;
        if(glyf_offset > UINT32_MAX - info->glyf_table->src_offset
            || !stream_seek(stream, info->glyf_table->src_offset + glyf_offset)
            || !stream_skip(stream, 2)
            || !read_u16(stream, &x_min)) {
            return false;
        }

        info->x_mins[i] = (int16_t)x_min;
    }

    return true;
}

static bool reconstruct_hmtx(woff_stream_t* stream, const woff2_info_t* info, plutogfx_byte_array_t* sfnt, uint32_t* checksum)
{
    uint8_t hmtx_flags;
    if(!read_u8(stream, &hmtx_flags))
        return false;
    const bool has_proportional_lsbs = (hmtx_flags & 1) == 0;
    const bool has_monospace_lsbs = (hmtx_flags & 2) == 0;
    if((hmtx_flags & 0xFC) != 0 || (has_proportional_lsbs && has_monospace_lsbs))
        return false;
    const uint16_t num_glyphs = info->num_glyphs;
    const uint16_t num_hmetrics = info->num_hmetrics;
    if(num_hmetrics > num_glyphs || num_hmetrics < 1)
        return false;
    const uint32_t hmtx_length = 2 * num_hmetrics + 2 * num_glyphs;
    uint8_t* hmtx = sfnt_reserve(sfnt, hmtx_length);
    if(hmtx == NULL)
        return false;
    for(int i = 0; i < num_hmetrics; i++) {
        uint16_t advance_width;
        if(!read_u16(stream, &advance_width))
            return false;
        uint8_t* p = hmtx + 4 * i;
        WRITE_U16(p, advance_width);
    }

    for(int i = 0; i < num_glyphs; i++) {
        uint16_t lsb = (uint16_t)info->x_mins[i];
        if((i < num_hmetrics && has_proportional_lsbs) || (i >= num_hmetrics && has_monospace_lsbs)) {
            if(!read_u16(stream, &lsb)) {
                return false;
            }
        }

        uint8_t* p = hmtx + (i < num_hmetrics ? 4 * i + 2 : 2 * num_hmetrics + 2 * i);
        WRITE_U16(p, lsb);
    }

    *checksum = compute_checksum(hmtx, hmtx_length);
    sfnt->size += hmtx_length;
    return true;
}

static bool reconstruct_font(uint8_t* data, uint32_t length, woff2_table_t** tables, int num_tables,
    uint32_t header_checksum, plutogfx_byte_array_t* sfnt)
{
    woff2_info_t info = {0};
    info.glyf_table = find_table(tables, num_tables, TAG_GLYF);
    info.loca_table = find_table(tables, num_tables, TAG_LOCA);
    if((info.glyf_table == NULL) != (info.loca_table == NULL))
        return false;
    if(info.glyf_table && info.glyf_table->transformed != info.loca_table->transformed) {
        return false;
    }

    bool success = false;
    bool is_glyf_transformed = false;
    uint32_t font_checksum = header_checksum;
    uint32_t loca_checksum = 0;
    woff_stream_t stream = {data, length, 0};
    for(int i = 0; i < num_tables; i++) {
        woff2_table_t* table = tables[i];
        if(!stream_seek(&stream, table->src_offset) || table->transform_length > length - table->src_offset)
            goto cleanup;
        if(table->tag == TAG_HHEA) {
            if(!stream_skip(&stream, 34) || !read_u16(&stream, &info.num_hmetrics)) {
                goto cleanup;
            }
        }

        uint32_t checksum = 0;
        if(!table->transformed) {
            uint8_t* table_data = data + table->src_offset;
            if(table->tag == TAG_HEAD) {
                if(table->transform_length < 12)
                    goto cleanup;
                memset(table_data + 8, 0, 4);
            }

            table->dst_offset = sfnt->size;
            table->dst_length = table->transform_length;
            checksum = compute_checksum(table_data, table->transform_length);
            if(!sfnt_write(sfnt, table_data, table->transform_length)) {
                goto cleanup;
            }
        } else if(table->tag == TAG_GLYF) {
            is_glyf_transformed = true;
            if(!stream_seek(&stream, table->src_offset)
                || !reconstruct_glyf(&stream, &info, sfnt, &checksum, &loca_checksum)) {
                goto cleanup;
            }
        } else if(table->tag == TAG_LOCA) {
            checksum = loca_checksum;
        } else if(table->tag == TAG_HMTX) {
            if(!is_glyf_transformed && !get_x_mins(&stream, tables, num_tables, &info))
                goto cleanup;
            table->dst_offset = sfnt->size;
            if(!stream_seek(&stream, table->src_offset)
                || !reconstruct_hmtx(&stream, &info, sfnt, &checksum)) {
                goto cleanup;
            }

            table->dst_length = sfnt->size - table->dst_offset;
        } else {
            goto cleanup;
        }

        font_checksum += checksum;

        uint8_t* entry = sfnt->data + 12 + 16 * i;
        uint8_t* p = entry;
        WRITE_U32(p, table->tag);
        WRITE_U32(p, checksum);
        WRITE_U32(p, table->dst_offset);
        WRITE_U32(p, table->dst_length);
        font_checksum += compute_checksum(entry, 16);
        if(!sfnt_pad4(sfnt))
            goto cleanup;
        if(table->dst_length > sfnt->size - table->dst_offset) {
            goto cleanup;
        }
    }

    const woff2_table_t* head_table = find_table(tables, num_tables, TAG_HEAD);
    if(head_table == NULL || head_table->dst_length < 12)
        goto cleanup;
    uint8_t* p = sfnt->data + head_table->dst_offset + 8;
    WRITE_U32(p, 0xB1B0AFBA - font_checksum);
    success = true;
cleanup:
    free(info.x_mins);
    return success;
}

static uint8_t* decode_woff2(const uint8_t* data, uint32_t length, int index, uint32_t* sfnt_length)
{
    woff_stream_t stream = {data, length, 0};

    uint32_t signature, flavor, woff2_length, total_sfnt_size, total_compressed_size;
    uint32_t meta_offset, meta_length, meta_orig_length, priv_offset, priv_length;
    uint16_t num_tables;
    if(!read_u32(&stream, &signature)
        || !read_u32(&stream, &flavor)
        || !read_u32(&stream, &woff2_length)
        || !read_u16(&stream, &num_tables)
        || !stream_skip(&stream, 2)
        || !read_u32(&stream, &total_sfnt_size)
        || !read_u32(&stream, &total_compressed_size)
        || !stream_skip(&stream, 4)
        || !read_u32(&stream, &meta_offset)
        || !read_u32(&stream, &meta_length)
        || !read_u32(&stream, &meta_orig_length)
        || !read_u32(&stream, &priv_offset)
        || !read_u32(&stream, &priv_length)) {
        plutogfx_set_error_message("woff2 error: invalid header");
        return NULL;
    }

    if(signature != TAG_WOF2
        || flavor == TAG_WOF2
        || woff2_length != length
        || num_tables == 0
        || num_tables > 0xFFF
        || 48 + num_tables * 20u >= woff2_length
        || (meta_offset == 0 && (meta_length != 0 || meta_orig_length != 0))
        || (meta_length != 0 && meta_orig_length == 0)
        || meta_offset >= woff2_length
        || woff2_length - meta_offset < meta_length
        || (priv_offset == 0 && priv_length != 0)
        || priv_offset >= woff2_length
        || woff2_length - priv_offset < priv_length) {
        plutogfx_set_error_message("woff2 error: invalid header");
        return NULL;
    }

    uint8_t* sfnt_data = NULL;
    uint8_t* uncompressed_data = NULL;
    woff2_table_t** font_tables = NULL;
    woff2_table_t* tables = malloc(num_tables * sizeof(woff2_table_t));
    woff2_table_t** indices = malloc(num_tables * sizeof(woff2_table_t*));

    plutogfx_byte_array_t sfnt;
    plutogfx_array_init(&sfnt);

    uint32_t src_offset = 0;
    for(int i = 0; i < num_tables; i++) {
        woff2_table_t* table = tables + i;
        uint8_t flag_byte;
        if(!read_u8(&stream, &flag_byte))
            goto invalid;
        if((flag_byte & 0x3F) == 0x3F) {
            if(!read_u32(&stream, &table->tag)) {
                goto invalid;
            }
        } else {
            table->tag = known_tags[flag_byte & 0x3F];
        }

        const uint8_t xform_version = (flag_byte >> 6) & 0x03;
        if(table->tag == TAG_GLYF || table->tag == TAG_LOCA) {
            table->transformed = xform_version == 0;
        } else {
            table->transformed = xform_version != 0;
        }

        if(!read_base128(&stream, &table->orig_length))
            goto invalid;
        table->transform_length = table->orig_length;
        if(table->transformed) {
            if(!read_base128(&stream, &table->transform_length))
                goto invalid;
            if(table->tag == TAG_LOCA && table->transform_length) {
                goto invalid;
            }
        }

        if(src_offset + table->transform_length < src_offset)
            goto invalid;
        table->src_offset = src_offset;
        table->dst_offset = 0;
        table->dst_length = 0;
        src_offset += table->transform_length;
        indices[i] = table;
    }

    const uint32_t uncompressed_size = src_offset;

    uint16_t num_fonts = 1;
    uint32_t font_flavor = flavor;
    uint16_t num_font_tables = num_tables;
    if(flavor == TAG_TTCF) {
        uint32_t header_version;
        if(!read_u32(&stream, &header_version)
            || (header_version != 0x00010000 && header_version != 0x00020000)
            || !read_255_u16(&stream, &num_fonts)
            || num_fonts == 0) {
            goto invalid;
        }

        for(int i = 0; i < num_fonts; i++) {
            uint16_t font_num_tables;
            uint32_t font_flavor_value;
            if(!read_255_u16(&stream, &font_num_tables) || !read_u32(&stream, &font_flavor_value))
                goto invalid;
            woff2_table_t** entries = NULL;
            if(i == index) {
                if(font_num_tables == 0 || font_num_tables > 0xFFF)
                    goto invalid;
                font_tables = malloc(font_num_tables * sizeof(woff2_table_t*));
                font_flavor = font_flavor_value;
                num_font_tables = font_num_tables;
                entries = font_tables;
            }

            uint32_t glyf_index = 0;
            uint32_t loca_index = 0;
            for(int j = 0; j < font_num_tables; j++) {
                uint16_t table_index;
                if(!read_255_u16(&stream, &table_index) || table_index >= num_tables)
                    goto invalid;
                if(entries)
                    entries[j] = indices[table_index];
                if(indices[table_index]->tag == TAG_LOCA)
                    loca_index = table_index;
                if(indices[table_index]->tag == TAG_GLYF) {
                    glyf_index = table_index;
                }
            }

            if((glyf_index > 0 || loca_index > 0) && (glyf_index > loca_index || loca_index - glyf_index != 1)) {
                goto invalid;
            }
        }
    }

    if(index < 0 || index >= num_fonts) {
        plutogfx_set_error_message("woff2 error: invalid face index %d (font has %d faces)", index, num_fonts);
        goto cleanup;
    }

    const uint32_t compressed_offset = stream.offset;
    if(total_compressed_size > woff2_length - compressed_offset)
        goto invalid;
    uint32_t file_offset = ROUND4(compressed_offset + total_compressed_size);
    if(file_offset > woff2_length)
        goto invalid;
    if(meta_offset) {
        if(file_offset != meta_offset)
            goto invalid;
        file_offset = ROUND4(meta_offset + meta_length);
    }

    if(priv_offset) {
        if(file_offset != priv_offset)
            goto invalid;
        file_offset = ROUND4(priv_offset + priv_length);
    }

    if(file_offset != ROUND4(woff2_length))
        goto invalid;
    if(font_tables == NULL)
        font_tables = indices;
    qsort(font_tables, num_font_tables, sizeof(woff2_table_t*), compare_tables);
    for(int i = 1; i < num_font_tables; i++) {
        if(font_tables[i]->tag == font_tables[i - 1]->tag) {
            goto invalid;
        }
    }

    if(uncompressed_size < 1)
        goto invalid;
    if(uncompressed_size > WOFF2_MAX_UNCOMPRESSED_SIZE) {
        plutogfx_set_error_message("woff2 error: font too large");
        goto cleanup;
    }

    uncompressed_data = malloc(uncompressed_size);
    size_t decoded_size = uncompressed_size;
    if(BrotliDecoderDecompress(total_compressed_size, data + compressed_offset, &decoded_size, uncompressed_data) != BROTLI_DECODER_RESULT_SUCCESS
        || decoded_size != uncompressed_size) {
        plutogfx_set_error_message("woff2 error: brotli decompression failed");
        goto cleanup;
    }

    uint32_t reserved_size = PLUTOGFX_MIN(total_sfnt_size, WOFF2_MAX_SFNT_SIZE);
    if(reserved_size / 64 > woff2_length)
        reserved_size = woff2_length * 64;
    plutogfx_array_reserve(&sfnt, (int)PLUTOGFX_MAX(reserved_size, 12 + 16u * num_font_tables));
    plutogfx_array_resize(&sfnt, 12 + 16 * num_font_tables, 0);

    write_sfnt_header(sfnt.data, font_flavor, num_font_tables);
    if(!reconstruct_font(uncompressed_data, uncompressed_size, font_tables, num_font_tables, compute_checksum(sfnt.data, 12), &sfnt))
        goto invalid;
    sfnt_data = sfnt.data;
    *sfnt_length = sfnt.size;
    plutogfx_array_init(&sfnt);
    goto cleanup;
invalid:
    plutogfx_set_error_message("woff2 error: invalid font data");
cleanup:
    if(font_tables != indices)
        free(font_tables);
    free(tables);
    free(indices);
    free(uncompressed_data);
    plutogfx_array_destroy(&sfnt);
    return sfnt_data;
}

#endif // PLUTOGFX_HAS_BROTLI

uint8_t* plutogfx_woff_decode(const uint8_t* data, uint32_t length, int index, uint32_t* sfnt_length)
{
    if(length >= 4 && memcmp(data, "wOF2", 4) == 0) {
#ifdef PLUTOGFX_HAS_BROTLI
        return decode_woff2(data, length, index, sfnt_length);
#else
        plutogfx_set_error_message("woff2 error: built without brotli");
        return NULL;
#endif
    }

    if(index != 0) {
        plutogfx_set_error_message("woff error: invalid face index %d (font has 1 face)", index);
        return NULL;
    }

    return decode_woff(data, length, sfnt_length);
}
