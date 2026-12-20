/* SPDX-License-Identifier: MIT */
/* Tests for Tarun's exercise: core/sf_swap.c. Run the threaded test under tsan and asan too. */
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "core/sf_swap.h"
#include "sf_rt_guard.h"
#include "sf_test.h"

static int A, B, C, D, E; /* only their addresses matter */

static void test_basic_handoff(void)
{
    sf_swap sw;
    sf_swap_init(&sw, &A);
    SF_CHECK(sf_swap_acquire(&sw) == &A);
    SF_CHECK(sf_swap_reclaim(&sw) == NULL); /* nothing retired yet */

    SF_CHECK(sf_swap_publish(&sw, &B) == NULL);
    SF_CHECK(sf_swap_acquire(&sw) == &B);
    SF_CHECK(sf_swap_acquire(&sw) == &B); /* stays until the next publish */
    SF_CHECK(sf_swap_reclaim(&sw) == &A); /* A is now safe to free */
    SF_CHECK(sf_swap_reclaim(&sw) == NULL);
}

static void test_unseen_publish_is_returned(void)
{
    sf_swap sw;
    sf_swap_init(&sw, &A);
    SF_CHECK(sf_swap_publish(&sw, &B) == NULL);
    SF_CHECK(sf_swap_publish(&sw, &C) == &B); /* RT never saw B */
    SF_CHECK(sf_swap_acquire(&sw) == &C);
    SF_CHECK(sf_swap_reclaim(&sw) == &A);
}

static void test_rt_waits_while_retired_is_full(void)
{
    sf_swap sw;
    sf_swap_init(&sw, &A);
    sf_swap_publish(&sw, &B);
    SF_CHECK(sf_swap_acquire(&sw) == &B); /* retired = A */
    sf_swap_publish(&sw, &C);
    SF_CHECK(sf_swap_acquire(&sw) == &B); /* retired full: keep B, C stays pending */
    SF_CHECK(sf_swap_reclaim(&sw) == &A);
    SF_CHECK(sf_swap_acquire(&sw) == &C); /* now it switches */
    SF_CHECK(sf_swap_reclaim(&sw) == &B);
}

static void test_null_initial(void)
{
    sf_swap sw;
    sf_swap_init(&sw, NULL);
    SF_CHECK(sf_swap_acquire(&sw) == NULL);
    sf_swap_publish(&sw, &A);
    SF_CHECK(sf_swap_acquire(&sw) == &A);
    SF_CHECK(sf_swap_reclaim(&sw) == NULL); /* a NULL current is never retired */
}

static int drained[5];
static void count_free(void *obj, void *user)
{
    int *base = user;
    (void)base;
    if (obj == &A) drained[0]++;
    if (obj == &B) drained[1]++;
    if (obj == &C) drained[2]++;
    if (obj == &D) drained[3]++;
    if (obj == &E) drained[4]++;
}

static void test_drain_frees_every_slot_once(void)
{
    sf_swap sw;
    sf_swap_init(&sw, &A);
    sf_swap_publish(&sw, &B);
    sf_swap_acquire(&sw); /* current B, retired A */
    sf_swap_publish(&sw, &C); /* pending C */
    sf_swap_drain(&sw, count_free, drained);
    SF_CHECK(drained[0] == 1 && drained[1] == 1 && drained[2] == 1);
    SF_CHECK(drained[3] == 0 && drained[4] == 0);
    SF_CHECK(sf_swap_reclaim(&sw) == NULL);
}

static void test_acquire_does_not_allocate(void)
{
    sf_swap sw;
    sf_swap_init(&sw, &A);
    sf_swap_publish(&sw, &B);
    sf_rt_guard_reset();
    sf_rt_guard_enter();
    (void)sf_swap_acquire(&sw);
    sf_rt_guard_leave();
    SF_CHECK(sf_rt_guard_violations() == 0u);
}

/* --- two threads: control publishes and frees, RT reads --- */

enum { LIVE = 0x5AFE, DEAD = 0xDEAD, STRESS_PUBLISHES = 200000 };

typedef struct state {
    uint32_t magic;
    uint64_t seq;
    double payload[16]; /* RT reads all of it: a half-built object would show here */
} state;

static sf_swap g_sw;
static atomic_bool g_stop;
static atomic_uint_fast64_t g_rt_errors;

static state *make_state(uint64_t seq)
{
    state *s = malloc(sizeof *s);
    if (!s)
        abort();
    s->seq = seq;
    for (int i = 0; i < 16; ++i)
        s->payload[i] = (double)seq;
    s->magic = LIVE;
    return s;
}

static void kill_state(void *obj, void *user)
{
    (void)user;
    state *s = obj;
    s->magic = DEAD; /* if RT still reads this, tsan/asan or the magic check will catch it */
    free(s);
}

static void *rt_thread(void *arg)
{
    (void)arg;
    uint64_t last = 0;
    while (!atomic_load_explicit(&g_stop, memory_order_relaxed)) {
        const state *s = sf_swap_acquire(&g_sw);
        if (!s || s->magic != LIVE || s->seq < last)
            atomic_fetch_add(&g_rt_errors, 1u);
        else {
            for (int i = 0; i < 16; ++i)
                if (s->payload[i] != (double)s->seq)
                    atomic_fetch_add(&g_rt_errors, 1u);
            last = s->seq;
        }
    }
    return NULL;
}

static void test_two_threads_never_touch_freed_state(void)
{
    pthread_t t;
    sf_swap_init(&g_sw, make_state(0));
    atomic_store(&g_stop, false);
    atomic_store(&g_rt_errors, 0u);
    SF_CHECK(pthread_create(&t, NULL, rt_thread, NULL) == 0);

    for (uint64_t seq = 1; seq <= STRESS_PUBLISHES; ++seq) {
        void *unseen = sf_swap_publish(&g_sw, make_state(seq));
        if (unseen)
            kill_state(unseen, NULL);
        void *old = sf_swap_reclaim(&g_sw);
        if (old)
            kill_state(old, NULL);
    }
    atomic_store(&g_stop, true);
    pthread_join(t, NULL);
    sf_swap_drain(&g_sw, kill_state, NULL);
    SF_CHECK(atomic_load(&g_rt_errors) == 0u);
}

int main(void)
{
    SF_RUN(test_basic_handoff);
    SF_RUN(test_unseen_publish_is_returned);
    SF_RUN(test_rt_waits_while_retired_is_full);
    SF_RUN(test_null_initial);
    SF_RUN(test_drain_frees_every_slot_once);
    SF_RUN(test_acquire_does_not_allocate);
    if (sf_test_failures == 0) /* the stub returns NULL, which would leak in the stress test */
        SF_RUN(test_two_threads_never_touch_freed_state);
    return SF_TEST_RESULT();
}
