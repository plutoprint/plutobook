#ifndef PLUTOGFX_ARRAY_H
#define PLUTOGFX_ARRAY_H

#include <stdlib.h>
#include <string.h>

#define PLUTOGFX_ARRAY_TYPEDEF(type, name) \
    typedef struct { \
        type* data; \
        int size; \
        int capacity; \
    } name \

PLUTOGFX_ARRAY_TYPEDEF(int, plutogfx_int_array_t);
PLUTOGFX_ARRAY_TYPEDEF(float, plutogfx_float_array_t);
PLUTOGFX_ARRAY_TYPEDEF(unsigned char, plutogfx_uint8_array_t);
PLUTOGFX_ARRAY_TYPEDEF(unsigned short, plutogfx_uint16_array_t);
PLUTOGFX_ARRAY_TYPEDEF(unsigned int, plutogfx_uint32_array_t);

typedef plutogfx_uint8_array_t plutogfx_byte_array_t;

#define plutogfx_array_init(array) \
    do { \
        (array)->data = NULL; \
        (array)->size = 0; \
        (array)->capacity = 0; \
    } while(0)

#define plutogfx_array_reserve(array, min_capacity) \
    do { \
        int min_capacity__ = (min_capacity); \
        if(min_capacity__ > (array)->capacity) { \
            int capacity__ = (array)->capacity * 2; \
            if(capacity__ < min_capacity__) capacity__ = min_capacity__; \
            if(capacity__ < 8) capacity__ = 8; \
            (array)->data = realloc((array)->data, capacity__ * sizeof((array)->data[0])); \
            (array)->capacity = capacity__; \
        } \
    } while(0)

#define plutogfx_array_ensure(array, additional) \
    plutogfx_array_reserve(array, (array)->size + (additional))

#define plutogfx_array_resize(array, new_size, default_value) \
    do { \
        int new_size__ = (new_size); \
        if(new_size__ > (array)->size) { \
            plutogfx_array_reserve(array, new_size__); \
            (array)->data[(array)->size] = (default_value); \
            for(int index__ = (array)->size + 1; index__ < new_size__; index__++) { \
                (array)->data[index__] = (array)->data[(array)->size]; \
            } \
        } \
        (array)->size = new_size__; \
    } while (0)

#define plutogfx_array_append(array, src, count) \
    do { \
        int count__ = (count); \
        if(count__ > 0) { \
            plutogfx_array_ensure(array, count__); \
            memcpy((array)->data + (array)->size, src, count__ * sizeof((array)->data[0])); \
            (array)->size += count__; \
        } \
    } while(0)

#define plutogfx_array_push(array, value) \
    do { \
        plutogfx_array_ensure(array, 1); \
        (array)->data[(array)->size] = (value); \
        (array)->size += 1; \
    } while(0)

#define plutogfx_array_front(array) ((array)->data[0])
#define plutogfx_array_back(array) ((array)->data[(array)->size - 1])

#define plutogfx_array_begin(array) ((array)->data)
#define plutogfx_array_end(array) ((array)->data + (array)->size)

#define plutogfx_array_clear(array) ((array)->size = 0)

#define plutogfx_array_destroy(array) \
    do { \
        free((array)->data); \
        plutogfx_array_init(array); \
    } while(0)

#endif // PLUTOGFX_ARRAY_H
