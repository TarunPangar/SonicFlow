/* SPDX-License-Identifier: MIT */
/*
 * sf_swap.h - Hand an immutable object from the control thread to the RT thread, and get
 *             the old one back so it can be freed off the RT thread. An RCU-like mailbox.
 *
 * Roles:
 *   control thread: builds a new object (allocation is fine here), calls sf_swap_publish,
 *                   and later calls sf_swap_reclaim to collect objects RT has finished with.
 *   RT thread:      calls sf_swap_acquire once at the start of every block and uses the
 *                   returned object for the whole block.
 *
 * Slots:
 *   current  - the object RT uses now. Plain pointer, touched by the RT thread only.
 *   pending  - mailbox: newest object published but not yet taken by RT. Atomic.
 *   retired  - the object RT stopped using, waiting for the control thread to free it.
 *              Atomic. Only RT sets it non-NULL, only control sets it back to NULL.
 *
 * Rules (from the mentor review, C2):
 *   - RT never blocks and never frees.
 *   - RT takes a pending object only when retired is empty. Otherwise it keeps using
 *     current for one more block. So at most 3 objects are alive: current, pending, retired.
 *   - If control publishes twice before RT takes the first one, the first one was never
 *     seen by RT. publish returns it, and control may free it right away.
 *   - Never publish NULL (it looks like "nothing pending"), and never publish an object that
 *     is already current, pending or retired.
 *   - RT only moves forward when retired is empty, so control must call sf_swap_reclaim after
 *     every publish and also periodically (e.g. on a timer), or new objects get stuck.
 *
 * EXERCISE (Tarun): implement sf_swap.c. Read docs/exercises/02-swap.md first.
 * Internal header (uses <stdatomic.h>): never include from C++.
 */
#ifndef SONICFLOW_SF_SWAP_H
#define SONICFLOW_SF_SWAP_H

#include <stdatomic.h>
#include <stddef.h>

typedef struct sf_swap {
    void *current;                    /* RT thread only */
    _Atomic(void *) pending;          /* control writes, RT takes */
    _Atomic(void *) retired;          /* RT fills, control empties */
} sf_swap;

/** Not thread-safe. @p initial becomes current (may be NULL). */
void sf_swap_init(sf_swap *sw, void *initial);

/**
 * Control thread. Put @p next (not NULL) in the mailbox. @p next must be fully built: RT may read it
 * as soon as this returns.
 * @return the object that was waiting in the mailbox and that RT never took (free it), or NULL.
 */
void *sf_swap_publish(sf_swap *sw, void *next);

/**
 * RT thread, once per block. Take a pending object if there is one and retired is empty.
 * @return the object to use for this block (may be NULL only if nothing was ever published
 *         and initial was NULL).
 */
void *sf_swap_acquire(sf_swap *sw);

/** Control thread. @return the object RT has finished with (free it), or NULL. */
void *sf_swap_reclaim(sf_swap *sw);

/**
 * Not thread-safe: only after the RT thread has stopped for good.
 * Calls @p free_fn on every non-NULL object (current, pending, retired) and empties all slots.
 */
void sf_swap_drain(sf_swap *sw, void (*free_fn)(void *obj, void *user), void *user);

#endif /* SONICFLOW_SF_SWAP_H */
