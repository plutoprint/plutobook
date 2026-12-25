#ifndef PLUTOGFX_PARSER_UTILS_H
#define PLUTOGFX_PARSER_UTILS_H

#include <stdbool.h>
#include <float.h>
#include <math.h>

#define PLUTOGFX_IS_NUM(c) ((c) >= '0' && (c) <= '9')
#define PLUTOGFX_IS_ALPHA(c) (((c) >= 'a' && (c) <= 'z') || ((c) >= 'A' && (c) <= 'Z'))
#define PLUTOGFX_IS_ALNUM(c) (PLUTOGFX_IS_ALPHA(c) || PLUTOGFX_IS_NUM(c))
#define PLUTOGFX_IS_HEX_ALPHA(c) (((c) >= 'a' && (c) <= 'f') || ((c) >= 'A' && (c) <= 'F'))
#define PLUTOGFX_IS_HEX_DIGIT(c) (PLUTOGFX_IS_HEX_ALPHA(c) || PLUTOGFX_IS_NUM(c))
#define PLUTOGFX_IS_WS(c) ((c) == ' ' || (c) == '\t' || (c) == '\n' || (c) == '\r')

static inline char plutogfx_to_lower(char c)
{
    if(c >= 'A' && c <= 'Z')
        return c + ('a' - 'A');
    return c;
}

static inline bool plutogfx_parse_number(const char** begin, const char* end, float* number)
{
    const char* it = *begin;
    float integer = 0;
    float fraction = 0;
    float exponent = 0;
    int sign = 1;
    int expsign = 1;

    if(it < end && *it == '+') {
        ++it;
    } else if(it < end && *it == '-') {
        ++it;
        sign = -1;
    }

    if(it >= end || (*it != '.' && !PLUTOGFX_IS_NUM(*it)))
        return false;
    if(PLUTOGFX_IS_NUM(*it)) {
        do {
            integer = 10.f * integer + (*it++ - '0');
        } while(it < end && PLUTOGFX_IS_NUM(*it));
    }

    if(it < end && *it == '.') {
        ++it;
        if(it >= end || !PLUTOGFX_IS_NUM(*it))
            return false;
        float scale = 1.f;
        do {
            scale *= 0.1f;
            fraction += scale * (*it++ - '0');
        } while(it < end && PLUTOGFX_IS_NUM(*it));
    }

    if(it < end && (*it == 'e' || *it == 'E')) {
        ++it;
        if(it < end && *it == '+') {
            ++it;
        } else if(it < end && *it == '-') {
            ++it;
            expsign = -1;
        }

        if(it >= end || !PLUTOGFX_IS_NUM(*it))
            return false;
        do {
            exponent = 10 * exponent + (*it++ - '0');
        } while(it < end && PLUTOGFX_IS_NUM(*it));
    }

    *begin = it;
    *number = sign * (integer + fraction);
    if(exponent)
        *number *= powf(10.f, expsign * exponent);
    return *number >= -FLT_MAX && *number <= FLT_MAX;
}

static inline bool plutogfx_skip_delim(const char** begin, const char* end, const char delim)
{
    const char* it = *begin;
    if(it < end && *it == delim) {
        *begin = it + 1;
        return true;
    }

    return false;
}

static inline bool plutogfx_skip_string(const char** begin, const char* end, const char* data)
{
    const char* it = *begin;
    while(it < end && *data && *it == *data) {
        ++data;
        ++it;
    }

    if(*data == '\0') {
        *begin = it;
        return true;
    }

    return false;
}

static inline bool plutogfx_skip_ws(const char** begin, const char* end)
{
    const char* it = *begin;
    while(it < end && PLUTOGFX_IS_WS(*it))
        ++it;
    *begin = it;
    return it < end;
}

static inline bool plutogfx_skip_ws_and_delim(const char** begin, const char* end, char delim)
{
    const char* it = *begin;
    if(plutogfx_skip_ws(&it, end)) {
        if(!plutogfx_skip_delim(&it, end, delim))
            return false;
        plutogfx_skip_ws(&it, end);
    } else {
        return false;
    }

    *begin = it;
    return it < end;
}

static inline bool plutogfx_skip_ws_and_comma(const char** begin, const char* end)
{
    return plutogfx_skip_ws_and_delim(begin, end, ',');
}

static inline bool plutogfx_skip_ws_or_delim(const char** begin, const char* end,
    char delim, bool* has_delim)
{
    const char* it = *begin;
    if(has_delim)
        *has_delim = false;
    if(plutogfx_skip_ws(&it, end)) {
        if(plutogfx_skip_delim(&it, end, delim)) {
            if(has_delim)
                *has_delim = true;
            plutogfx_skip_ws(&it, end);
        }
    }

    if(it == *begin)
        return false;
    *begin = it;
    return it < end;
}

static inline bool plutogfx_skip_ws_or_comma(const char** begin, const char* end, bool* has_comma)
{
    return plutogfx_skip_ws_or_delim(begin, end, ',', has_comma);
}

#endif // PLUTOGFX_PARSER_UTILS_H
