/* SPDX-License-Identifier: MIT */
/* Independent DSP helpers for tests: an oracle that does not share code with the engine. */
#ifndef SONICFLOW_SF_TEST_DSP_H
#define SONICFLOW_SF_TEST_DSP_H

#include <complex.h>
#include <math.h>
#include <stdint.h>

#include "dsp/sf_biquad.h"

#define SF_TEST_PI 3.14159265358979323846

/* |H(e^jw)| in dB, straight from the transfer function. */
static inline double sf_test_mag_db(const sf_biquad_coeffs *c, double f, double fs)
{
    const double w = 2.0 * SF_TEST_PI * f / fs;
    const double complex z1 = cexp(-I * w), z2 = cexp(-2.0 * I * w);
    const double complex num = c->b0 + c->b1 * z1 + c->b2 * z2;
    const double complex den = 1.0 + c->a1 * z1 + c->a2 * z2;
    return 20.0 * log10(cabs(num / den));
}

static inline void sf_test_sine(float *x, uint32_t n, double f, double fs, double amp)
{
    for (uint32_t i = 0; i < n; ++i)
        x[i] = (float)(amp * sin(2.0 * SF_TEST_PI * f * (double)i / fs));
}

static inline double sf_test_rms(const float *x, uint32_t n)
{
    double acc = 0.0;
    for (uint32_t i = 0; i < n; ++i)
        acc += (double)x[i] * (double)x[i];
    return sqrt(acc / (double)n);
}

#endif
