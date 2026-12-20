/* SPDX-License-Identifier: MIT */
/*
 * EXERCISE (Tarun): this file is yours. Replace each body below.
 * Spec: sf_biquad.h. Guide: docs/exercises/03-biquad.md.
 * Check: ctest --preset debug -R biquad. Then test_chain should pass too.
 */
#include "dsp/sf_biquad.h"

#include <string.h>

sf_status sf_biquad_design(const sf_biquad_spec *spec, double sample_rate, sf_biquad_coeffs *out)
{
    (void)spec;
    (void)sample_rate;
    (void)out;
    return SF_ERR_NOT_IMPLEMENTED;
}

void sf_biquad_reset(sf_biquad_state *st)
{
    (void)st;
}

void sf_biquad_process(const sf_biquad_coeffs *c, sf_biquad_state *st, const float *in,
                       float *out, uint32_t n)
{
    (void)c;
    (void)st;
    /* Not implemented: output silence so nobody mistakes this for a working filter. */
    (void)in;
    memset(out, 0, (size_t)n * sizeof *out);
}
