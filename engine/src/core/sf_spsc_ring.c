/* SPDX-License-Identifier: MIT */
/*
 * EXERCISE (Tarun): this file is yours. Replace each body below.
 * Spec: sf_spsc_ring.h. Guide: docs/exercises/01-spsc-ring.md.
 * Check: ctest --preset debug -R spsc, then ctest --preset tsan -R spsc.
 */
#include "core/sf_spsc_ring.h"

sf_status sf_spsc_ring_init(sf_spsc_ring *ring, void *storage, size_t elem_size, size_t capacity)
{
    (void)ring;
    (void)storage;
    (void)elem_size;
    (void)capacity;
    return SF_ERR_NOT_IMPLEMENTED;
}

bool sf_spsc_ring_push(sf_spsc_ring *ring, const void *elem)
{
    (void)ring;
    (void)elem;
    return false;
}

bool sf_spsc_ring_pop(sf_spsc_ring *ring, void *elem_out)
{
    (void)ring;
    (void)elem_out;
    return false;
}

size_t sf_spsc_ring_size(const sf_spsc_ring *ring)
{
    (void)ring;
    return 0u;
}
