/* SPDX-License-Identifier: MIT */
/* Self-test: the guard must really catch an allocation, or every other RT test is worthless. */
#include <stdlib.h>

#include "sf_rt_guard.h"
#include "sf_test.h"

static void test_detects_malloc_inside_guard(void)
{
    sf_rt_guard_reset();
    sf_rt_guard_enter();
    void *volatile p = malloc(16);
    sf_rt_guard_leave();
    SF_CHECK(sf_rt_guard_violations() == 1u);
    free(p);
}

static void test_ignores_malloc_outside_guard(void)
{
    sf_rt_guard_reset();
    void *volatile p = malloc(16);
    free(p);
    SF_CHECK(sf_rt_guard_violations() == 0u);
}

int main(void)
{
    SF_RUN(test_detects_malloc_inside_guard);
    SF_RUN(test_ignores_malloc_outside_guard);
    return SF_TEST_RESULT();
}
