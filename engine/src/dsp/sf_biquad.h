/* SPDX-License-Identifier: MIT */
/*
 * sf_biquad.h - Second-order IIR filter (biquad): design + processing.
 *
 * Design follows the RBJ "Audio EQ Cookbook" (Robert Bristow-Johnson).
 * Processing uses Transposed Direct Form II:
 *
 *     y[n]  = b0*x[n] + s1
 *     s1'   = b1*x[n] - a1*y[n] + s2
 *     s2'   = b2*x[n] - a2*y[n]
 *
 * Transfer function (coefficients already divided by a0):
 *
 *     H(z) = (b0 + b1 z^-1 + b2 z^-2) / (1 + a1 z^-1 + a2 z^-2)
 *
 * Coefficients and state are double. Samples in and out are float. Reason: a 30 Hz bass
 * filter at 48 kHz has poles very close to the unit circle; float coefficients and state
 * then add audible noise and can drift. The CPU cost of double here is tiny.
 *
 * EXERCISE (Tarun): implement sf_biquad.c. Read docs/exercises/03-biquad.md first.
 */
#ifndef SONICFLOW_SF_BIQUAD_H
#define SONICFLOW_SF_BIQUAD_H

#include <stdint.h>

#include "sonicflow/sf_types.h"

typedef enum sf_biquad_type {
    SF_BQ_PEAKING = 0, /* bell: gain_db at freq_hz, width set by q */
    SF_BQ_LOWSHELF,    /* gain_db below freq_hz */
    SF_BQ_HIGHSHELF,   /* gain_db above freq_hz */
    SF_BQ_LOWPASS,     /* gain_db not used in the math, but still validated */
    SF_BQ_HIGHPASS,    /* gain_db not used in the math, but still validated */
} sf_biquad_type;

typedef struct sf_biquad_spec {
    sf_biquad_type type;
    double freq_hz; /* centre / corner frequency */
    double q;       /* quality factor, > 0. For shelves: the RBJ "Q" form */
    double gain_db; /* peaking and shelves only */
} sf_biquad_spec;

typedef struct sf_biquad_coeffs {
    double b0, b1, b2, a1, a2; /* normalized: a0 == 1 */
} sf_biquad_coeffs;

typedef struct sf_biquad_state {
    double s1, s2;
} sf_biquad_state;

/**
 * Compute coefficients. Control thread (uses sin/cos/pow; RT-safe but not needed there).
 * @return SF_ERR_ARG if spec/out is NULL, type is unknown, sample_rate <= 0 or not finite,
 *         freq_hz not in (0, sample_rate/2), q <= 0 or not finite, or gain_db not finite or
 *         outside [-36, +36] (checked for every type). On error *out is left untouched. Otherwise SF_OK.
 */
sf_status sf_biquad_design(const sf_biquad_spec *spec, double sample_rate, sf_biquad_coeffs *out);

/** Clear filter memory (s1 = s2 = 0). RT-safe. */
void sf_biquad_reset(sf_biquad_state *st);

/**
 * Filter @p n samples. RT-safe: no allocation, no branches on data. @p in == @p out is allowed
 * (in-place). Other overlaps are not.
 */
void sf_biquad_process(const sf_biquad_coeffs *c, sf_biquad_state *st, const float *in,
                       float *out, uint32_t n);

#endif /* SONICFLOW_SF_BIQUAD_H */
