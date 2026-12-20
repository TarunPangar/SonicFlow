/* SPDX-License-Identifier: MIT */
/*
 * EXERCISE (Tarun): this file is yours. Replace each body below.
 * Spec: sf_swap.h. Guide: docs/exercises/02-swap.md.
 * Check: ctest --preset debug -R swap, then ctest --preset tsan -R swap and
 *        ctest --preset asan -R swap (catches use-after-free).
 */
#include "core/sf_swap.h"

void sf_swap_init(sf_swap *sw, void *initial)
{
    (void)sw;
    (void)initial;
}

void *sf_swap_publish(sf_swap *sw, void *next)
{
    (void)sw;
    (void)next;
    return NULL;
}

void *sf_swap_acquire(sf_swap *sw)
{
    (void)sw;
    return NULL;
}

void *sf_swap_reclaim(sf_swap *sw)
{
    (void)sw;
    return NULL;
}

void sf_swap_drain(sf_swap *sw, void (*free_fn)(void *obj, void *user), void *user)
{
    (void)sw;
    (void)free_fn;
    (void)user;
}
