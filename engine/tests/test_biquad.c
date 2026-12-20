/* SPDX-License-Identifier: MIT */
/* Tests for Tarun's exercise: dsp/sf_biquad.c. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "dsp/sf_biquad.h"
#include "sf_rt_guard.h"
#include "sf_test.h"
#include "sf_test_dsp.h"

#define FS 48000.0

static sf_biquad_coeffs design(sf_biquad_type t, double f, double q, double g)
{
    const sf_biquad_spec spec = {t, f, q, g};
    sf_biquad_coeffs c;
    memset(&c, 0, sizeof c);
    SF_CHECK(sf_biquad_design(&spec, FS, &c) == SF_OK);
    return c;
}

static void test_design_rejects_bad_args(void)
{
    sf_biquad_coeffs c = {1, 2, 3, 4, 5};
    const sf_biquad_coeffs before = c;
    const sf_biquad_spec ok = {SF_BQ_PEAKING, 1000, 1, 3};
    sf_biquad_spec s;

    SF_CHECK(sf_biquad_design(NULL, FS, &c) == SF_ERR_ARG);
    SF_CHECK(sf_biquad_design(&ok, FS, NULL) == SF_ERR_ARG);
    SF_CHECK(sf_biquad_design(&ok, 0.0, &c) == SF_ERR_ARG);
    SF_CHECK(sf_biquad_design(&ok, NAN, &c) == SF_ERR_ARG);
    s = ok; s.freq_hz = 0.0;        SF_CHECK(sf_biquad_design(&s, FS, &c) == SF_ERR_ARG);
    s = ok; s.freq_hz = FS / 2.0;   SF_CHECK(sf_biquad_design(&s, FS, &c) == SF_ERR_ARG);
    s = ok; s.freq_hz = INFINITY;   SF_CHECK(sf_biquad_design(&s, FS, &c) == SF_ERR_ARG);
    s = ok; s.q = 0.0;              SF_CHECK(sf_biquad_design(&s, FS, &c) == SF_ERR_ARG);
    s = ok; s.q = NAN;              SF_CHECK(sf_biquad_design(&s, FS, &c) == SF_ERR_ARG);
    s = ok; s.gain_db = 37.0;       SF_CHECK(sf_biquad_design(&s, FS, &c) == SF_ERR_ARG);
    s = ok; s.gain_db = NAN;        SF_CHECK(sf_biquad_design(&s, FS, &c) == SF_ERR_ARG);
    s = ok; s.type = (sf_biquad_type)99; SF_CHECK(sf_biquad_design(&s, FS, &c) == SF_ERR_ARG);
    SF_CHECK(memcmp(&c, &before, sizeof c) == 0); /* untouched on error */
}

static void test_peaking_response(void)
{
    const sf_biquad_coeffs c = design(SF_BQ_PEAKING, 1000, 1.0, 6.0);
    SF_CHECK_NEAR(sf_test_mag_db(&c, 1000, FS), 6.0, 0.01);
    SF_CHECK_NEAR(sf_test_mag_db(&c, 20, FS), 0.0, 0.05);
    SF_CHECK_NEAR(sf_test_mag_db(&c, 20000, FS), 0.0, 0.1);
    const sf_biquad_coeffs cut = design(SF_BQ_PEAKING, 3000, 2.0, -9.0);
    SF_CHECK_NEAR(sf_test_mag_db(&cut, 3000, FS), -9.0, 0.01);
}

static void test_peaking_zero_gain_is_identity(void)
{
    const sf_biquad_coeffs c = design(SF_BQ_PEAKING, 1000, 1.0, 0.0);
    for (double f = 20; f < 20000; f *= 1.5)
        SF_CHECK_NEAR(sf_test_mag_db(&c, f, FS), 0.0, 1e-9);
}

static void test_shelves(void)
{
    const sf_biquad_coeffs lo = design(SF_BQ_LOWSHELF, 200, 0.707, 8.0);
    SF_CHECK_NEAR(sf_test_mag_db(&lo, 1.0, FS), 8.0, 0.01);
    SF_CHECK_NEAR(sf_test_mag_db(&lo, 15000, FS), 0.0, 0.05);
    const sf_biquad_coeffs hi = design(SF_BQ_HIGHSHELF, 5000, 0.707, -6.0);
    SF_CHECK_NEAR(sf_test_mag_db(&hi, 23999, FS), -6.0, 0.01);
    SF_CHECK_NEAR(sf_test_mag_db(&hi, 50, FS), 0.0, 0.05);
}

static void test_pass_filters(void)
{
    const double butterworth_q = 1.0 / sqrt(2.0);
    const sf_biquad_coeffs lp = design(SF_BQ_LOWPASS, 2000, butterworth_q, 0);
    SF_CHECK_NEAR(sf_test_mag_db(&lp, 1.0, FS), 0.0, 1e-4);
    SF_CHECK_NEAR(sf_test_mag_db(&lp, 2000, FS), -3.0103, 0.01);
    SF_CHECK(sf_test_mag_db(&lp, 20000, FS) < -30.0);

    const sf_biquad_coeffs hp = design(SF_BQ_HIGHPASS, 100, butterworth_q, 0);
    SF_CHECK_NEAR(hp.b0 + hp.b1 + hp.b2, 0.0, 1e-12); /* exact zero at DC */
    SF_CHECK_NEAR(sf_test_mag_db(&hp, 100, FS), -3.0103, 0.01);
    SF_CHECK_NEAR(sf_test_mag_db(&hp, 10000, FS), 0.0, 0.01);
}

static void test_all_designs_are_stable(void)
{
    /* Poles inside the unit circle: |a2| < 1 and |a1| < 1 + a2. */
    const sf_biquad_type types[] = {SF_BQ_PEAKING, SF_BQ_LOWSHELF, SF_BQ_HIGHSHELF,
                                    SF_BQ_LOWPASS, SF_BQ_HIGHPASS};
    for (size_t t = 0; t < 5; ++t)
        for (double f = 20; f < 23000; f *= 1.37)
            for (double q = 0.1; q < 20; q *= 2.3) {
                const sf_biquad_spec spec = {types[t], f, q, 12.0};
                sf_biquad_coeffs c;
                if (sf_biquad_design(&spec, FS, &c) != SF_OK) {
                    SF_CHECK(!"design failed");
                    continue;
                }
                SF_CHECK(fabs(c.a2) < 1.0);
                SF_CHECK(fabs(c.a1) < 1.0 + c.a2);
            }
}

static void test_reset_and_impulse(void)
{
    const sf_biquad_coeffs c = design(SF_BQ_PEAKING, 1000, 1.0, 6.0);
    sf_biquad_state st = {123.0, -4.0};
    float x[3] = {1.0f, 0.0f, 0.0f}, y[3];

    sf_biquad_reset(&st);
    SF_CHECK(st.s1 == 0.0 && st.s2 == 0.0);
    sf_biquad_process(&c, &st, x, y, 3);
    /* h[0] = b0, h[1] = b1 - a1*b0, h[2] = b2 - a1*h[1] - a2*b0 */
    const double h1 = c.b1 - c.a1 * c.b0;
    const double h2 = c.b2 - c.a1 * h1 - c.a2 * c.b0;
    SF_CHECK_NEAR(y[0], c.b0, 1e-6);
    SF_CHECK_NEAR(y[1], h1, 1e-6);
    SF_CHECK_NEAR(y[2], h2, 1e-6);
}

static void test_sine_gain_in_time_domain(void)
{
    enum { N = 48000 };
    float *x = malloc(N * sizeof *x), *y = malloc(N * sizeof *y);
    const sf_biquad_coeffs c = design(SF_BQ_PEAKING, 1000, 1.0, 6.0);
    sf_biquad_state st;

    sf_biquad_reset(&st);
    sf_test_sine(x, N, 1000, FS, 0.25);
    sf_biquad_process(&c, &st, x, y, N);
    /* Skip the first half (transient), compare steady state. */
    const double ratio = sf_test_rms(y + N / 2, N / 2) / sf_test_rms(x + N / 2, N / 2);
    SF_CHECK_NEAR(ratio, pow(10.0, 6.0 / 20.0), 0.005);
    free(x);
    free(y);
}

static void test_in_place_matches_out_of_place_and_blocks(void)
{
    enum { N = 1000 };
    float x[N], a[N], b[N];
    const sf_biquad_coeffs c = design(SF_BQ_LOWSHELF, 80, 0.707, 9.0);
    sf_biquad_state s1, s2;

    sf_test_sine(x, N, 60, FS, 0.5);
    memcpy(b, x, sizeof x);
    sf_biquad_reset(&s1);
    sf_biquad_reset(&s2);
    sf_biquad_process(&c, &s1, x, a, N);          /* one block, out of place */
    sf_biquad_process(&c, &s2, b, b, 333);        /* three blocks, in place */
    sf_biquad_process(&c, &s2, b + 333, b + 333, 1);
    sf_biquad_process(&c, &s2, b + 334, b + 334, N - 334);
    SF_CHECK(memcmp(a, b, sizeof a) == 0);        /* bit-exact */
}

static void test_process_does_not_allocate(void)
{
    float x[64] = {1.0f};
    const sf_biquad_coeffs c = design(SF_BQ_PEAKING, 1000, 1.0, 3.0);
    sf_biquad_state st;
    sf_biquad_reset(&st);
    sf_rt_guard_reset();
    sf_rt_guard_enter();
    sf_biquad_process(&c, &st, x, x, 64);
    sf_rt_guard_leave();
    SF_CHECK(sf_rt_guard_violations() == 0u);
}

int main(void)
{
    SF_RUN(test_design_rejects_bad_args);
    SF_RUN(test_peaking_response);
    SF_RUN(test_peaking_zero_gain_is_identity);
    SF_RUN(test_shelves);
    SF_RUN(test_pass_filters);
    SF_RUN(test_all_designs_are_stable);
    SF_RUN(test_reset_and_impulse);
    SF_RUN(test_sine_gain_in_time_domain);
    SF_RUN(test_in_place_matches_out_of_place_and_blocks);
    SF_RUN(test_process_does_not_allocate);
    return SF_TEST_RESULT();
}
