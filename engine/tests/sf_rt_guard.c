/* SPDX-License-Identifier: MIT */
#include "sf_rt_guard.h"

#include <stdatomic.h>
#include <stddef.h>

void *__real_malloc(size_t size);
void __real_free(void *ptr);
void *__real_calloc(size_t n, size_t size);
void *__real_realloc(void *ptr, size_t size);

void *__wrap_malloc(size_t size);
void __wrap_free(void *ptr);
void *__wrap_calloc(size_t n, size_t size);
void *__wrap_realloc(void *ptr, size_t size);

static _Thread_local int in_rt;
static atomic_uint violations;

static void check(void)
{
    if (in_rt)
        atomic_fetch_add_explicit(&violations, 1u, memory_order_relaxed);
}

void *__wrap_malloc(size_t size)
{
    check();
    return __real_malloc(size);
}

void __wrap_free(void *ptr)
{
    check();
    __real_free(ptr);
}

void *__wrap_calloc(size_t n, size_t size)
{
    check();
    return __real_calloc(n, size);
}

void *__wrap_realloc(void *ptr, size_t size)
{
    check();
    return __real_realloc(ptr, size);
}

void sf_rt_guard_enter(void)
{
    in_rt = 1;
}

void sf_rt_guard_leave(void)
{
    in_rt = 0;
}

unsigned sf_rt_guard_violations(void)
{
    return atomic_load_explicit(&violations, memory_order_relaxed);
}

void sf_rt_guard_reset(void)
{
    atomic_store_explicit(&violations, 0u, memory_order_relaxed);
}
