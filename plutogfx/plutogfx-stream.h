#ifndef PLUTOGFX_STREAM_H
#define PLUTOGFX_STREAM_H

#include "plutogfx.h"

#include <stdarg.h>

typedef struct {
    plutogfx_stream_write_func_t write_func;
    plutogfx_stream_close_func_t close_func;
    void* closure;
    uint32_t position;
    bool write_failed;
    bool close_failed;
    bool closed;
} plutogfx_output_stream_t;

void plutogfx_output_stream_init(plutogfx_output_stream_t* stream,
    plutogfx_stream_write_func_t write_func, plutogfx_stream_close_func_t close_func, void* closure);

void plutogfx_output_stream_destroy(plutogfx_output_stream_t* stream);
bool plutogfx_output_stream_close(plutogfx_output_stream_t* stream);

void plutogfx_output_stream_write(plutogfx_output_stream_t* stream, const void* data, uint32_t length);
uint32_t plutogfx_output_stream_write_compressed(plutogfx_output_stream_t* stream,
    const void* data, uint32_t length, int level);

void plutogfx_output_stream_write_string(plutogfx_output_stream_t* stream, const char* value);
void plutogfx_output_stream_write_float(plutogfx_output_stream_t* stream, float value);

void plutogfx_output_stream_write_pdf_u16_hex(plutogfx_output_stream_t* stream, uint16_t value);
void plutogfx_output_stream_write_pdf_u16_escaped(plutogfx_output_stream_t* stream, uint16_t value);

void plutogfx_output_stream_write_pdf_text(plutogfx_output_stream_t* stream, const char* value);
void plutogfx_output_stream_write_pdf_string(plutogfx_output_stream_t* stream, const char* value);
void plutogfx_output_stream_write_pdf_uri(plutogfx_output_stream_t* stream, const char* value);

void plutogfx_output_stream_vprintf(plutogfx_output_stream_t* stream,
    const char* format, va_list args) PLUTOGFX_PRINTF_FORMAT(2, 0);

void plutogfx_output_stream_printf(plutogfx_output_stream_t* stream,
    const char* format, ...) PLUTOGFX_PRINTF_FORMAT(2, 3);

plutogfx_output_stream_t* plutogfx_output_stream_create(plutogfx_stream_write_func_t write_func,
    plutogfx_stream_close_func_t close_func, void* closure);

plutogfx_output_stream_t* plutogfx_output_stream_create_for_file(const char* filename);

plutogfx_output_stream_t* plutogfx_memory_stream_create(void);
int plutogfx_memory_stream_get_content(const plutogfx_output_stream_t* stream, uint8_t** data);
void plutogfx_memory_stream_reset(plutogfx_output_stream_t* stream);

#endif // PLUTOGFX_STREAM_H
