#include "plutogfx-stream.h"
#include "plutogfx-array.h"

#include <zlib.h>

#include <stdio.h>
#include <stdarg.h>
#include <errno.h>
#include <assert.h>
#include <math.h>
#include <float.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

static FILE* plutogfx_fopen(const char* filename, plutogfx_file_mode_t mode)
{
#ifdef _WIN32
    wchar_t wfilename[1024];
    MultiByteToWideChar(CP_UTF8, 0, filename, -1, wfilename, sizeof(wfilename) / sizeof(wchar_t));

    return _wfopen(wfilename, mode == PLUTOGFX_FILE_MODE_READ ? L"rb" : L"wb");
#else
    return fopen(filename, mode == PLUTOGFX_FILE_MODE_READ ? "rb" : "wb");
#endif
}

void* plutogfx_stream_fopen(const char* filename, plutogfx_file_mode_t mode)
{
    void* stream = plutogfx_fopen(filename, mode);
    if(stream == NULL)
        plutogfx_set_error_message("failed to open file: %s", strerror(errno));
    return stream;
}

bool plutogfx_stream_fwrite(void* stream, const void* data, uint32_t length)
{
    return length == fwrite(data, 1, length, stream);
}

bool plutogfx_stream_fclose(void* stream)
{
    return fclose(stream) == 0;
}

bool plutogfx_read_file(const char* filename, void** data, uint32_t* length)
{
    void* stream = plutogfx_stream_fopen(filename, PLUTOGFX_FILE_MODE_READ);
    if(stream == NULL) {
        return false;
    }

    void* content = NULL;
    long size = 0;
    bool success = false;

#ifndef _WIN32
    struct stat st;
    if(fstat(fileno(stream), &st) != 0)
        goto cleanup;
    if(S_ISDIR(st.st_mode)) {
        errno = EISDIR;
        goto cleanup;
    }
#endif

    if(fseek(stream, 0, SEEK_END) != 0)
        goto cleanup;
    size = ftell(stream);
    if(size == -1L)
        goto cleanup;
    if(fseek(stream, 0, SEEK_SET) != 0) {
        goto cleanup;
    }

    content = malloc(size);
    if(fread(content, 1, size, stream) == size) {
        *data = content;
        *length = size;
        content = NULL;
        success = true;
    }

cleanup:
    if(!success)
        plutogfx_set_error_message("failed to read file: %s", strerror(errno));
    fclose(stream);
    free(content);
    return success;
}

void plutogfx_output_stream_init(plutogfx_output_stream_t* stream,
    plutogfx_stream_write_func_t write_func, plutogfx_stream_close_func_t close_func, void* closure)
{
    stream->write_func = write_func;
    stream->close_func = close_func;
    stream->closure = closure;
    stream->position = 0;
    stream->write_failed = false;
    stream->close_failed = false;
    stream->closed = false;
}

void plutogfx_output_stream_destroy(plutogfx_output_stream_t* stream)
{
    if(stream == NULL)
        return;
    if(!stream->closed && stream->close_func)
        stream->close_func(stream->closure);
    free(stream);
}

bool plutogfx_output_stream_close(plutogfx_output_stream_t* stream)
{
    if(!stream->closed) {
        if(stream->close_func && !stream->close_func(stream->closure))
            stream->close_failed = true;
        stream->closed = true;
    }

    if(stream->write_failed) {
        plutogfx_set_error_message("failed to write to output stream");
        return false;
    }

    if(stream->close_failed) {
        plutogfx_set_error_message("failed to close output stream");
        return false;
    }

    return true;
}

void plutogfx_output_stream_write(plutogfx_output_stream_t* stream, const void* data, uint32_t length)
{
    if(length && !stream->closed && !stream->write_failed && stream->write_func
        && !stream->write_func(stream->closure, data, length)) {
        stream->write_failed = true;
    }

    stream->position += length;
}

uint32_t plutogfx_output_stream_write_compressed(plutogfx_output_stream_t* stream,
    const void* data, uint32_t length, int level)
{
    assert(level >= -1 && level <= 9);
    if(level == 0) {
        plutogfx_output_stream_write(stream, data, length);
        return length;
    }

    z_stream zs;
    zs.zalloc = Z_NULL;
    zs.zfree = Z_NULL;
    zs.opaque = Z_NULL;

    if(deflateInit(&zs, level) != Z_OK) {
        assert(false);
    }

    zs.next_in = (Bytef*)data;
    zs.avail_in = (uInt)length;

    Bytef buffer[4096];
    uint32_t total = 0;
    int ret;

    do {
        zs.next_out = buffer;
        zs.avail_out = sizeof(buffer);

        ret = deflate(&zs, Z_FINISH);
        if(ret != Z_OK && ret != Z_STREAM_END) {
            assert(false);
        }

        int written = sizeof(buffer) - zs.avail_out;
        plutogfx_output_stream_write(stream, buffer, written);
        total += written;
    } while(ret == Z_OK);

    deflateEnd(&zs);
    return total;
}

void plutogfx_output_stream_write_string(plutogfx_output_stream_t* stream, const char* value)
{
    plutogfx_output_stream_write(stream, value, strlen(value));
}

static double power_of_ten(int exponent)
{
    static const double powers[] = {
        1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7,
        1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15
    };

    if(exponent >= 0 && exponent < 16)
        return powers[exponent];
    if(exponent < 0 && exponent > -16)
        return 1.0 / powers[-exponent];
    return pow(10, exponent);
}

#define MAX_FLOAT_DECIMAL_LENGTH (2 + 9 - FLT_MIN_10_EXP)

static int format_float(char* buffer, float value)
{
    static const double log10_2 = 0.3010299956639812;

    int length = 0;
    if(isinf(value))
        value = value > 0 ? FLT_MAX : -FLT_MAX;
    if(!isnormal(value)) {
        buffer[length++] = '0';
        return length;
    }

    if(value < 0) {
        buffer[length++] = '-';
        value = -value;
    }

    int binary_exponent;
    frexp(value, &binary_exponent);
    int decimal_exponent = floor(log10_2 * binary_exponent);
    if(value < power_of_ten(decimal_exponent)) {
        decimal_exponent--;
    }

    const int fixed_point_digits = decimal_exponent + 4;
    const int significant_digits = PLUTOGFX_CLAMP(fixed_point_digits, 6, 8);
    int decimal_shift = decimal_exponent - significant_digits + 1;
    long digits = lround(value * power_of_ten(-decimal_shift));

    while(digits % 10 == 0) {
        digits /= 10;
        ++decimal_shift;
    }

    char reversed[9];
    int count = 0;
    do {
        reversed[count++] = '0' + digits % 10;
        digits /= 10;
    } while(digits != 0);

    if(decimal_shift >= 0) {
        while(count > 0)
            buffer[length++] = reversed[--count];
        for(int i = 0; i < decimal_shift; ++i) {
            buffer[length++] = '0';
        }
    } else {
        int places_before_decimal = count + decimal_shift;
        if(places_before_decimal > 0) {
            while(places_before_decimal-- > 0)
                buffer[length++] = reversed[--count];
            buffer[length++] = '.';
        } else {
            buffer[length++] = '.';
            int places_after_decimal = -places_before_decimal;
            while(places_after_decimal-- > 0) {
                buffer[length++] = '0';
            }
        }

        while(count > 0) {
            buffer[length++] = reversed[--count];
        }
    }

    return length;
}

void plutogfx_output_stream_write_float(plutogfx_output_stream_t* stream, float value)
{
    char buffer[MAX_FLOAT_DECIMAL_LENGTH];
    plutogfx_output_stream_write(stream, buffer, format_float(buffer, value));
}

static char* escape_byte(char* buf, char cc)
{
    if(cc == '(' || cc == ')' || cc == '\\') {
        *buf++ = '\\';
        *buf++ = cc;
    } else if(cc == '\r') {
        *buf++ = '\\';
        *buf++ = 'r';
    } else {
        *buf++ = cc;
    }

    return buf;
}

static char* escape_u16(char* buf, uint16_t value)
{
    buf = escape_byte(buf, (char)(value >> 8));
    return escape_byte(buf, (char)(value & 0xFF));
}

static const char hex_digits[] = "0123456789ABCDEF";

void plutogfx_output_stream_write_pdf_u16_hex(plutogfx_output_stream_t* stream, uint16_t value)
{
    const char buffer[4] = {
        hex_digits[value >> 12],
        hex_digits[(value >> 8) & 15],
        hex_digits[(value >> 4) & 15],
        hex_digits[value & 15]
    };

    plutogfx_output_stream_write(stream, buffer, sizeof(buffer));
}

void plutogfx_output_stream_write_pdf_u16_escaped(plutogfx_output_stream_t* stream, uint16_t value)
{
    char buffer[4];
    char* buf = escape_u16(buffer, value);
    plutogfx_output_stream_write(stream, buffer, buf - buffer);
}

#define BUFFER_SIZE 512

static char* flush_buffer(plutogfx_output_stream_t* stream, char* buffer, char* buf)
{
    plutogfx_output_stream_write(stream, buffer, buf - buffer);
    return buffer;
}

static char* ensure_buffer(plutogfx_output_stream_t* stream, char* buffer, char* buf, int length)
{
    if(buf + length > buffer + BUFFER_SIZE)
        return flush_buffer(stream, buffer, buf);
    return buf;
}

void plutogfx_output_stream_write_pdf_text(plutogfx_output_stream_t* stream, const char* value)
{
    char buffer[BUFFER_SIZE];
    char* buf = buffer;

    bool ascii = true;
    for(const char* p = value; *p; ++p) {
        if((uint8_t)(*p) & 0x80) {
            ascii = false;
            break;
        }
    }

    if(ascii) {
        plutogfx_output_stream_write_pdf_string(stream, value);
        return;
    }

    *buf++ = '(';
    *buf++ = (char)(0xFE);
    *buf++ = (char)(0xFF);

    plutogfx_text_iterator_t it;
    plutogfx_text_iterator_init(&it, value, -1, PLUTOGFX_TEXT_ENCODING_UTF8);
    while(plutogfx_text_iterator_has_next(&it)) {
        plutogfx_codepoint_t cc = plutogfx_text_iterator_next(&it);

        uint16_t utf16[2];
        int length = plutogfx_codepoint_to_utf16(cc, utf16);
        for(int i = 0; i < length; i++) {
            buf = ensure_buffer(stream, buffer, buf, 4 + 1);
            buf = escape_u16(buf, utf16[i]);
        }
    }

    *buf++ = ')';
    plutogfx_output_stream_write(stream, buffer, buf - buffer);
}

void plutogfx_output_stream_write_pdf_string(plutogfx_output_stream_t* stream, const char* value)
{
    char buffer[BUFFER_SIZE];
    char* buf = buffer;

    *buf++ = '(';
    for(const char* p = value; *p; ++p) {
        buf = ensure_buffer(stream, buffer, buf, 2 + 1);
        buf = escape_byte(buf, *p);
    }

    *buf++ = ')';
    plutogfx_output_stream_write(stream, buffer, buf - buffer);
}

void plutogfx_output_stream_write_pdf_uri(plutogfx_output_stream_t* stream, const char* value)
{
    char buffer[BUFFER_SIZE];
    char* buf = buffer;

    *buf++ = '(';
    for(const char* p = value; *p; ++p) {
        const uint8_t cc = *p;
        buf = ensure_buffer(stream, buffer, buf, 3 + 1);
        if(cc <= 32 || cc > 126) {
            *buf++ = '%';
            *buf++ = hex_digits[cc >> 4];
            *buf++ = hex_digits[cc & 15];
        } else {
            buf = escape_byte(buf, *p);
        }
    }

    *buf++ = ')';
    plutogfx_output_stream_write(stream, buffer, buf - buffer);
}

#define MAX_INTEGER_LENGTH 32
#define LENGTH_MODIFIER_LONG 0x100
#define LENGTH_MODIFIER_LONG_LONG 0x200

void plutogfx_output_stream_vprintf(plutogfx_output_stream_t* stream, const char* format, va_list args)
{
    char buffer[BUFFER_SIZE];
    char format_buffer[32];

    char* buf = buffer;
    const char* fmt = format;
    while(*fmt) {
        if(*fmt != '%') {
            if(fmt[0] == '(' && fmt[1] == '%' && fmt[2] == 's' && fmt[3] == ')') {
                buf = flush_buffer(stream, buffer, buf);
                plutogfx_output_stream_write_pdf_text(stream, va_arg(args, const char*));
                fmt += 4;
            } else {
                buf = ensure_buffer(stream, buffer, buf, 1);
                *buf++ = *fmt++;
            }

            continue;
        }

        const char* format_start = fmt++;
        while(*fmt >= '0' && *fmt <= '9') {
            ++fmt;
        }

        int modifier = 0;
        if(*fmt == 'l') {
            modifier = LENGTH_MODIFIER_LONG;
            ++fmt;
            if(*fmt == 'l') {
                modifier = LENGTH_MODIFIER_LONG_LONG;
                ++fmt;
            }
        }

        int format_length = fmt - format_start + 1;
        assert(format_length < sizeof(format_buffer));
        memcpy(format_buffer, format_start, format_length);
        format_buffer[format_length] = '\0';

        int specifier = *fmt | modifier;
        ++fmt;

        switch(specifier) {
        case '%':
            assert(format_length == 2);
            buf = ensure_buffer(stream, buffer, buf, 1);
            *buf++ = specifier;
            break;
        case 'c':
            assert(format_length == 2);
            buf = ensure_buffer(stream, buffer, buf, 1);
            *buf++ = va_arg(args, int);
            break;
        case 'd':
        case 'u':
        case 'o':
        case 'x':
        case 'X':
            buf = ensure_buffer(stream, buffer, buf, MAX_INTEGER_LENGTH);
            buf += snprintf(buf, MAX_INTEGER_LENGTH, format_buffer, va_arg(args, int));
            break;
        case 'd' | LENGTH_MODIFIER_LONG:
        case 'u' | LENGTH_MODIFIER_LONG:
        case 'o' | LENGTH_MODIFIER_LONG:
        case 'x' | LENGTH_MODIFIER_LONG:
        case 'X' | LENGTH_MODIFIER_LONG:
            buf = ensure_buffer(stream, buffer, buf, MAX_INTEGER_LENGTH);
            buf += snprintf(buf, MAX_INTEGER_LENGTH, format_buffer, va_arg(args, long int));
            break;
        case 'd' | LENGTH_MODIFIER_LONG_LONG:
        case 'u' | LENGTH_MODIFIER_LONG_LONG:
        case 'o' | LENGTH_MODIFIER_LONG_LONG:
        case 'x' | LENGTH_MODIFIER_LONG_LONG:
        case 'X' | LENGTH_MODIFIER_LONG_LONG:
            buf = ensure_buffer(stream, buffer, buf, MAX_INTEGER_LENGTH);
            buf += snprintf(buf, MAX_INTEGER_LENGTH, format_buffer, va_arg(args, long long int));
            break;
        case 's':
            assert(format_length == 2);
            buf = flush_buffer(stream, buffer, buf);
            plutogfx_output_stream_write_string(stream, va_arg(args, const char*));
            break;
        case 'f':
        case 'g':
            assert(format_length == 2);
            buf = ensure_buffer(stream, buffer, buf, MAX_FLOAT_DECIMAL_LENGTH);
            buf += format_float(buf, va_arg(args, double));
            break;
        default:
            assert(false);
        }
    }

    plutogfx_output_stream_write(stream, buffer, buf - buffer);
}

void plutogfx_output_stream_printf(plutogfx_output_stream_t* stream, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    plutogfx_output_stream_vprintf(stream, format, args);
    va_end(args);
}

plutogfx_output_stream_t* plutogfx_output_stream_create(plutogfx_stream_write_func_t write_func,
    plutogfx_stream_close_func_t close_func, void* closure)
{
    plutogfx_output_stream_t* stream = malloc(sizeof(plutogfx_output_stream_t));
    plutogfx_output_stream_init(stream, write_func, close_func, closure);
    return stream;
}

plutogfx_output_stream_t* plutogfx_output_stream_create_for_file(const char* filename)
{
    void* stream = plutogfx_stream_fopen(filename, PLUTOGFX_FILE_MODE_WRITE);
    if(stream == NULL)
        return NULL;
    return plutogfx_output_stream_create(plutogfx_stream_fwrite, plutogfx_stream_fclose, stream);
}

typedef struct {
    plutogfx_output_stream_t base;
    plutogfx_byte_array_t content;
} plutogfx_memory_stream_t;

static bool memory_stream_write(void* closure, const void* data, uint32_t length)
{
    plutogfx_memory_stream_t* stream = closure;
    plutogfx_array_append(&stream->content, data, length);
    return true;
}

static bool memory_stream_close(void* closure)
{
    plutogfx_memory_stream_t* stream = closure;
    plutogfx_array_destroy(&stream->content);
    return true;
}

plutogfx_output_stream_t* plutogfx_memory_stream_create(void)
{
    plutogfx_memory_stream_t* stream = malloc(sizeof(plutogfx_memory_stream_t));
    plutogfx_output_stream_init(&stream->base, memory_stream_write, memory_stream_close, stream);
    plutogfx_array_init(&stream->content);
    return &stream->base;
}

int plutogfx_memory_stream_get_content(const plutogfx_output_stream_t* stream, uint8_t** data)
{
    plutogfx_memory_stream_t* memory_stream = (plutogfx_memory_stream_t*)(stream);
    if(data)
        *data = memory_stream->content.data;
    return memory_stream->content.size;
}

void plutogfx_memory_stream_reset(plutogfx_output_stream_t* stream)
{
    plutogfx_memory_stream_t* memory_stream = (plutogfx_memory_stream_t*)(stream);
    plutogfx_array_clear(&memory_stream->content);
    stream->position = 0;
}
