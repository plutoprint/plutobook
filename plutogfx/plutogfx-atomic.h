#ifndef PLUTOGFX_ATOMIC_H
#define PLUTOGFX_ATOMIC_H

#include <stdbool.h>

#if defined(_WIN32)

#include <windows.h>

typedef LONG plutogfx_ref_count_t;

#define plutogfx_init_reference(ob) ((ob)->ref_count = 1)
#define plutogfx_increment_reference(ob) (void)(ob && InterlockedIncrement(&(ob)->ref_count))
#define plutogfx_destroy_reference(ob) (ob && InterlockedDecrement(&(ob)->ref_count) == 0)
#define plutogfx_get_reference_count(ob) ((ob) ? InterlockedCompareExchange((LONG*)&(ob)->ref_count, 0, 0) : 0)

typedef void* volatile plutogfx_atomic_ptr_t;

static inline void* plutogfx_atomic_ptr_get(plutogfx_atomic_ptr_t* p)
{
    return InterlockedCompareExchangePointer(p, NULL, NULL);
}

static inline bool plutogfx_atomic_ptr_cmpxchg(plutogfx_atomic_ptr_t* p, void* oldv, void* newv)
{
    return InterlockedCompareExchangePointer(p, newv, oldv) == oldv;
}

#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && !defined(__STDC_NO_ATOMICS__)

#include <stdatomic.h>

typedef atomic_int plutogfx_ref_count_t;

#define plutogfx_init_reference(ob) atomic_init(&(ob)->ref_count, 1)
#define plutogfx_increment_reference(ob) (void)(ob && atomic_fetch_add(&(ob)->ref_count, 1))
#define plutogfx_destroy_reference(ob) (ob && atomic_fetch_sub(&(ob)->ref_count, 1) == 1)
#define plutogfx_get_reference_count(ob) ((ob) ? atomic_load(&(ob)->ref_count) : 0)

typedef _Atomic(void*) plutogfx_atomic_ptr_t;

static inline void* plutogfx_atomic_ptr_get(plutogfx_atomic_ptr_t* p)
{
    return atomic_load(p);
}

static inline bool plutogfx_atomic_ptr_cmpxchg(plutogfx_atomic_ptr_t* p, void* oldv, void* newv)
{
    return atomic_compare_exchange_strong(p, &oldv, newv);
}

#else

typedef int plutogfx_ref_count_t;

#define plutogfx_init_reference(ob) ((ob)->ref_count = 1)
#define plutogfx_increment_reference(ob) (void)(ob && ++(ob)->ref_count)
#define plutogfx_destroy_reference(ob) (ob && --(ob)->ref_count == 0)
#define plutogfx_get_reference_count(ob) ((ob) ? (ob)->ref_count : 0)

typedef void* plutogfx_atomic_ptr_t;

static inline void* plutogfx_atomic_ptr_get(plutogfx_atomic_ptr_t* p)
{
    return *p;
}

static inline bool plutogfx_atomic_ptr_cmpxchg(plutogfx_atomic_ptr_t* p, void* oldv, void* newv)
{
    if(*p != oldv)
        return false;
    *p = newv;
    return true;
}

#endif

#define PLUTOGFX_DEFINE_STATIC_GETTER(type, name, create_func, destroy_func) \
static type* name(void) { \
    static plutogfx_atomic_ptr_t instance; \
    type* object = plutogfx_atomic_ptr_get(&instance); \
    if(object == NULL) { \
        object = create_func(); \
        if(!plutogfx_atomic_ptr_cmpxchg(&instance, NULL, object)) { \
            destroy_func(object); \
            object = plutogfx_atomic_ptr_get(&instance); \
        } \
    } \
    return object; \
}

#endif // PLUTOGFX_ATOMIC_H
