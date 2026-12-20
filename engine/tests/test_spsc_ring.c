/* SPDX-License-Identifier: MIT */
/* Tests for Tarun's exercise: core/sf_spsc_ring.c. Run the threaded test under tsan too. */
#include <pthread.h>
#include <stdint.h>
#include <string.h>

#include "core/sf_spsc_ring.h"
#include "sf_rt_guard.h"
#include "sf_test.h"

static void test_init_rejects_bad_args(void)
{
    sf_spsc_ring r;
    uint32_t store[8];
    SF_CHECK(sf_spsc_ring_init(NULL, store, 4, 8) == SF_ERR_ARG);
    SF_CHECK(sf_spsc_ring_init(&r, NULL, 4, 8) == SF_ERR_ARG);
    SF_CHECK(sf_spsc_ring_init(&r, store, 0, 8) == SF_ERR_ARG);
    SF_CHECK(sf_spsc_ring_init(&r, store, 4, 0) == SF_ERR_ARG);
    SF_CHECK(sf_spsc_ring_init(&r, store, 4, 1) == SF_ERR_ARG);
    SF_CHECK(sf_spsc_ring_init(&r, store, 4, 6) == SF_ERR_ARG);
    SF_CHECK(sf_spsc_ring_init(&r, store, SIZE_MAX / 2, 4) == SF_ERR_ARG); /* overflow */
    SF_CHECK(sf_spsc_ring_init(&r, store, 4, 8) == SF_OK);
    SF_CHECK(sf_spsc_ring_size(&r) == 0u);
}

static void test_fifo_order_and_full_empty(void)
{
    sf_spsc_ring r;
    uint32_t store[4], v;
    SF_CHECK(sf_spsc_ring_init(&r, store, sizeof(uint32_t), 4) == SF_OK);
    SF_CHECK(!sf_spsc_ring_pop(&r, &v)); /* empty */
    for (uint32_t i = 0; i < 4; ++i)
        SF_CHECK(sf_spsc_ring_push(&r, &i)); /* all 4 slots usable */
    v = 99;
    SF_CHECK(!sf_spsc_ring_push(&r, &v)); /* full: dropped, not overwritten */
    SF_CHECK(sf_spsc_ring_size(&r) == 4u);
    for (uint32_t i = 0; i < 4; ++i) {
        SF_CHECK(sf_spsc_ring_pop(&r, &v));
        SF_CHECK(v == i);
    }
    SF_CHECK(!sf_spsc_ring_pop(&r, &v));
    SF_CHECK(sf_spsc_ring_size(&r) == 0u);
}

static void test_multibyte_elements_and_wrap(void)
{
    typedef struct {
        double a;
        uint16_t b[5];
    } elem;
    sf_spsc_ring r;
    elem store[8], in, out;
    SF_CHECK(sf_spsc_ring_init(&r, store, sizeof(elem), 8) == SF_OK);
    for (int round = 0; round < 100; ++round) { /* wraps the slots many times */
        for (int k = 0; k < 5; ++k) {
            memset(&in, 0, sizeof in);
            in.a = round * 10 + k;
            in.b[4] = (uint16_t)(round + k);
            SF_CHECK(sf_spsc_ring_push(&r, &in));
        }
        for (int k = 0; k < 5; ++k) {
            SF_CHECK(sf_spsc_ring_pop(&r, &out));
            SF_CHECK(out.a == round * 10 + k);
            SF_CHECK(out.b[4] == (uint16_t)(round + k));
        }
    }
}

static void test_index_wraps_past_size_max(void)
{
    /* Free-running indices must survive SIZE_MAX -> 0. Start them just below the edge. */
    sf_spsc_ring r;
    uint32_t store[4], v;
    SF_CHECK(sf_spsc_ring_init(&r, store, sizeof(uint32_t), 4) == SF_OK);
    atomic_store(&r.head, SIZE_MAX - 1u);
    atomic_store(&r.tail, SIZE_MAX - 1u);
    for (uint32_t i = 0; i < 4; ++i)
        SF_CHECK(sf_spsc_ring_push(&r, &i));
    SF_CHECK(!sf_spsc_ring_push(&r, &v));
    SF_CHECK(sf_spsc_ring_size(&r) == 4u);
    for (uint32_t i = 0; i < 4; ++i) {
        SF_CHECK(sf_spsc_ring_pop(&r, &v));
        SF_CHECK(v == i);
    }
    SF_CHECK(sf_spsc_ring_size(&r) == 0u);
}

static void test_push_pop_do_not_allocate(void)
{
    sf_spsc_ring r;
    uint32_t store[4], v = 1;
    SF_CHECK(sf_spsc_ring_init(&r, store, sizeof(uint32_t), 4) == SF_OK);
    sf_rt_guard_reset();
    sf_rt_guard_enter();
    (void)sf_spsc_ring_push(&r, &v);
    (void)sf_spsc_ring_pop(&r, &v);
    sf_rt_guard_leave();
    SF_CHECK(sf_rt_guard_violations() == 0u);
}

/* --- two threads: the real use case --- */

enum { STRESS_ITEMS = 2000000, STRESS_CAP = 64 };
static sf_spsc_ring g_ring;
static uint64_t g_store[STRESS_CAP];

static void *producer(void *arg)
{
    (void)arg;
    for (uint64_t i = 1; i <= STRESS_ITEMS;) {
        if (sf_spsc_ring_push(&g_ring, &i))
            ++i;
    }
    return NULL;
}

static void test_two_threads_keep_order(void)
{
    pthread_t t;
    uint64_t expect = 1, v, bad = 0;

    SF_CHECK(sf_spsc_ring_init(&g_ring, g_store, sizeof(uint64_t), STRESS_CAP) == SF_OK);
    SF_CHECK(pthread_create(&t, NULL, producer, NULL) == 0);
    while (expect <= STRESS_ITEMS) {
        if (sf_spsc_ring_pop(&g_ring, &v)) {
            if (v != expect)
                ++bad;
            ++expect;
        }
    }
    pthread_join(t, NULL);
    SF_CHECK(bad == 0u);
    SF_CHECK(!sf_spsc_ring_pop(&g_ring, &v));
}

int main(void)
{
    SF_RUN(test_init_rejects_bad_args);
    SF_RUN(test_fifo_order_and_full_empty);
    SF_RUN(test_multibyte_elements_and_wrap);
    SF_RUN(test_index_wraps_past_size_max);
    SF_RUN(test_push_pop_do_not_allocate);
    if (sf_test_failures == 0) /* the threaded test spins forever on a stub ring */
        SF_RUN(test_two_threads_keep_order);
    return SF_TEST_RESULT();
}
