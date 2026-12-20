/* SPDX-License-Identifier: MIT */
#include <math.h>

#include "dsp/sf_smooth.h"
#include "sf_test.h"

static void test_starts_settled(void)
{
    sf_smooth s;
    float out[8];
    sf_smooth_init(&s, 0.25f, 100);
    SF_CHECK(!sf_smooth_is_ramping(&s));
    sf_smooth_fill(&s, out, 8);
    for (int i = 0; i < 8; ++i)
        SF_CHECK(out[i] == 0.25f);
}

static void test_reaches_target_exactly_after_ramp(void)
{
    sf_smooth s;
    float out[150];
    sf_smooth_init(&s, 1.0f, 100);
    sf_smooth_set_target(&s, 0.5f);
    sf_smooth_fill(&s, out, 150);
    SF_CHECK(out[99] == 0.5f);
    SF_CHECK(out[149] == 0.5f);
    SF_CHECK(out[98] > 0.5f);
    for (int i = 1; i < 100; ++i)
        SF_CHECK(out[i] < out[i - 1]); /* strictly monotonic while ramping */
    SF_CHECK(!sf_smooth_is_ramping(&s));
}

static void test_ramp_is_split_safe(void)
{
    /* Filling in pieces must give exactly the same values as one fill. */
    sf_smooth a, b;
    float one[300], parts[300];
    sf_smooth_init(&a, 0.0f, 97);
    sf_smooth_init(&b, 0.0f, 97);
    sf_smooth_set_target(&a, 2.0f);
    sf_smooth_set_target(&b, 2.0f);
    sf_smooth_fill(&a, one, 300);
    sf_smooth_fill(&b, parts, 13);
    sf_smooth_fill(&b, parts + 13, 50);
    sf_smooth_fill(&b, parts + 63, 237);
    for (int i = 0; i < 300; ++i)
        SF_CHECK(one[i] == parts[i]);
}

static void test_retarget_mid_ramp_is_continuous(void)
{
    sf_smooth s;
    float out[200];
    sf_smooth_init(&s, 0.0f, 100);
    sf_smooth_set_target(&s, 1.0f);
    sf_smooth_fill(&s, out, 50); /* now at 0.5 */
    sf_smooth_set_target(&s, 0.0f);
    sf_smooth_fill(&s, out + 50, 150);
    /* No jump bigger than one step of either ramp. */
    for (int i = 1; i < 200; ++i)
        SF_CHECK(fabsf(out[i] - out[i - 1]) <= 0.0101f);
    SF_CHECK(out[149] == 0.0f);
}

static void test_same_target_does_not_restart(void)
{
    sf_smooth s;
    float out[60];
    sf_smooth_init(&s, 0.0f, 100);
    sf_smooth_set_target(&s, 1.0f);
    sf_smooth_fill(&s, out, 60);
    sf_smooth_set_target(&s, 1.0f);
    SF_CHECK(s.remaining == 40u);
}

static void test_zero_ramp_jumps(void)
{
    sf_smooth s;
    float out[2];
    sf_smooth_init(&s, 0.0f, 0);
    sf_smooth_set_target(&s, 3.0f);
    sf_smooth_fill(&s, out, 2);
    SF_CHECK(out[0] == 3.0f && out[1] == 3.0f);
}

int main(void)
{
    SF_RUN(test_starts_settled);
    SF_RUN(test_reaches_target_exactly_after_ramp);
    SF_RUN(test_ramp_is_split_safe);
    SF_RUN(test_retarget_mid_ramp_is_continuous);
    SF_RUN(test_same_target_does_not_restart);
    SF_RUN(test_zero_ramp_jumps);
    return SF_TEST_RESULT();
}
