/* SPDX-License-Identifier: MIT */
#include <float.h>
#include <math.h>

#include "core/sf_fpu.h"
#include "sf_test.h"

static void test_flushes_inside_and_restores_after(void)
{
    volatile float tiny = FLT_MIN; /* smallest normal float */
    volatile float half = 0.5f;
    volatile float r;

    r = tiny * half;
    SF_CHECK(fpclassify(r) == FP_SUBNORMAL); /* default mode: subnormal result */

    sf_fpu_guard g;
    sf_fpu_enter(&g);
    r = tiny * half;
    SF_CHECK(r == 0.0f); /* FTZ */
    sf_fpu_leave(&g);

    r = tiny * half;
    SF_CHECK(fpclassify(r) == FP_SUBNORMAL); /* restored */
}

static void test_subnormal_input_reads_as_zero(void)
{
    volatile float sub = FLT_MIN * 0.25f; /* built before the guard: a real subnormal */
    volatile float big = 1.0e30f;
    volatile float r;

    SF_CHECK(fpclassify(sub) == FP_SUBNORMAL);
    sf_fpu_guard g;
    sf_fpu_enter(&g);
    r = sub * big; /* DAZ: input treated as 0, so 0 * 1e30 = 0 */
    sf_fpu_leave(&g);
    SF_CHECK(r == 0.0f);
}

int main(void)
{
    SF_RUN(test_flushes_inside_and_restores_after);
    SF_RUN(test_subnormal_input_reads_as_zero);
    return SF_TEST_RESULT();
}
