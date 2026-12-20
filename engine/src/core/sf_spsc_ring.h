/* SPDX-License-Identifier: MIT */
/*
 * sf_spsc_ring.h - Lock-free single-producer / single-consumer ring of fixed-size elements.
 *
 * Used for RT -> GUI meter data (RT is the producer) and anywhere one thread must hand data
 * to exactly one other thread without locks. Same idea as the kernel's kfifo.
 *
 * Contract:
 *   - Exactly one producer thread calls push. Exactly one consumer thread calls pop.
 *   - push and pop are wait-free: no locks, no allocation, no syscalls. Bounded work.
 *   - When full, push fails and the element is dropped. It never overwrites.
 *   - Storage is owned by the caller and must outlive the ring.
 *   - capacity must be a power of two >= 2. All capacity slots are usable.
 *   - The struct is over-aligned (64 bytes). Put it in static storage, inside a struct you
 *     allocate with aligned_alloc(64, ...), or on the stack. Plain malloc only guarantees
 *     16-byte alignment: that is UB and loses the false-sharing protection.
 *
 * EXERCISE (Tarun): implement sf_spsc_ring.c. Read docs/exercises/01-spsc-ring.md first.
 * Internal header: it uses <stdatomic.h>, so it must never be included from C++.
 */
#ifndef SONICFLOW_SF_SPSC_RING_H
#define SONICFLOW_SF_SPSC_RING_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>

#include "sonicflow/sf_types.h"

#define SF_CACHE_LINE 64

typedef struct sf_spsc_ring {
    /* Read-only after init. */
    unsigned char *buf;
    size_t elem_size;
    size_t capacity; /* power of two */
    size_t mask;     /* capacity - 1 */

    /*
     * Free-running indices: they only ever increase and wrap at SIZE_MAX + 1.
     * slot = index & mask. used = head - tail (unsigned math handles the wrap).
     * Each one sits on its own cache line so producer and consumer don't false-share.
     */
    _Alignas(SF_CACHE_LINE) atomic_size_t head; /* next slot to write. Written by producer only. */
    _Alignas(SF_CACHE_LINE) atomic_size_t tail; /* next slot to read. Written by consumer only. */
} sf_spsc_ring;

/**
 * Prepare @p ring to use @p storage (at least elem_size * capacity bytes).
 * Not thread-safe: call before any push/pop.
 * @return SF_ERR_ARG if ring or storage is NULL, elem_size is 0, capacity is not a power
 *         of two >= 2, or elem_size * capacity overflows size_t. Otherwise SF_OK.
 */
sf_status sf_spsc_ring_init(sf_spsc_ring *ring, void *storage, size_t elem_size, size_t capacity);

/** Producer only. Copy one element in. @return false if the ring is full. */
bool sf_spsc_ring_push(sf_spsc_ring *ring, const void *elem);

/** Consumer only. Copy the oldest element out. @return false if the ring is empty. */
bool sf_spsc_ring_pop(sf_spsc_ring *ring, void *elem_out);

/** Number of elements in the ring. A snapshot: may be stale by the time you read it. */
size_t sf_spsc_ring_size(const sf_spsc_ring *ring);

#endif /* SONICFLOW_SF_SPSC_RING_H */
