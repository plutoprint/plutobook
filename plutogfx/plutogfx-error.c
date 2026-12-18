#include <stdarg.h>
#include <stdio.h>

#if defined(_MSC_VER)
#define PLUTOGFX_THREAD_LOCAL __declspec(thread)
#else
#define PLUTOGFX_THREAD_LOCAL __thread
#endif

static PLUTOGFX_THREAD_LOCAL char plutogfx_error_buffer[256];

void plutogfx_set_error_message(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(plutogfx_error_buffer, sizeof(plutogfx_error_buffer), format, args);
    va_end(args);
}

const char* plutogfx_get_error_message(void)
{
    return plutogfx_error_buffer;
}

void plutogfx_clear_error_message(void)
{
    plutogfx_error_buffer[0] = '\0';
}
