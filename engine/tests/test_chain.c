/* SPDX-License-Identifier: MIT */
/* DSP chain tests. Most of them need Tarun's biquad, so they fail until that exercise is done. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "dsp/sf_chain.h"
#include "sf_rt_guard.h"
#include "sf_test.h"
#include "sf_test_dsp.h"

#define FS 48000.0
enum { N = 48000 };

static float *L, *R, *refL;

static void make_chain(const sf_chain_config *cfg, sf_chain_params *p, sf_chain *c)
{
    SF_CHECK(sf_chain_params_build(cfg, FS, p) == SF_OK);
    SF_CHECK(sf_chain_init(c, 2, p) == SF_OK);
}

static void test_build_rejects_bad_config(void)
{
    sf_chain_config cfg;
    sf_chain_params p;
    memset(&p, 0xAB, sizeof p);
    const sf_chain_params before = p;

    sf_chain_config_default(&cfg);
    SF_CHECK(sf_chain_params_build(NULL, FS, &p) == SF_ERR_ARG);
    SF_CHECK(sf_chain_params_build(&cfg, 1000.0, &p) == SF_ERR_ARG);
    cfg.input_trim_db = 13.0f;
    SF_CHECK(sf_chain_params_build(&cfg, FS, &p) == SF_ERR_ARG);
    sf_chain_config_default(&cfg);
    cfg.output_gain_db = NAN;
    SF_CHECK(sf_chain_params_build(&cfg, FS, &p) == SF_ERR_ARG);
    sf_chain_config_default(&cfg);
    cfg.graphic_gain_db[3] = 12.5f;
    SF_CHECK(sf_chain_params_build(&cfg, FS, &p) == SF_ERR_ARG);
    sf_chain_config_default(&cfg);
    cfg.param[2].enabled = true;
    cfg.param[2].spec.gain_db = 19.0;
    SF_CHECK(sf_chain_params_build(&cfg, FS, &p) == SF_ERR_ARG);
    SF_CHECK(memcmp(&p, &before, sizeof p) == 0); /* untouched on error */
}

static void test_init_rejects_bad_args(void)
{
    sf_chain_config cfg;
    sf_chain_params p;
    sf_chain *c = malloc(sizeof *c);
    sf_chain_config_default(&cfg);
    SF_CHECK(sf_chain_params_build(&cfg, FS, &p) == SF_OK);
    SF_CHECK(sf_chain_init(c, 0, &p) == SF_ERR_ARG);
    SF_CHECK(sf_chain_init(c, 3, &p) == SF_ERR_ARG);
    SF_CHECK(sf_chain_init(NULL, 2, &p) == SF_ERR_ARG);
    SF_CHECK(sf_chain_init(c, 2, NULL) == SF_ERR_ARG);
    free(c);
}

static void test_flat_config_is_transparent(void)
{
    sf_chain_config cfg;
    sf_chain_params p;
    sf_chain *c = malloc(sizeof *c);
    float *bufs[2] = {L, R};

    sf_chain_config_default(&cfg);
    make_chain(&cfg, &p, c);
    sf_test_sine(L, N, 440, FS, 0.5);
    sf_test_sine(R, N, 3000, FS, 0.5);
    memcpy(refL, L, N * sizeof *L);
    sf_chain_process(c, &p, bufs, N);
    for (uint32_t i = 0; i < N; ++i)
        SF_CHECK_NEAR(L[i], refL[i], 1e-6);
    free(c);
}

static void test_graphic_band_boosts_its_centre(void)
{
    sf_chain_config cfg;
    sf_chain_params p;
    sf_chain *c = malloc(sizeof *c);
    float *bufs[2] = {L, R};

    sf_chain_config_default(&cfg);
    cfg.graphic_gain_db[5] = 6.0f; /* 1 kHz */
    make_chain(&cfg, &p, c);
    sf_test_sine(L, N, 1000, FS, 0.25);
    sf_test_sine(R, N, 1000, FS, 0.25);
    memcpy(refL, L, N * sizeof *L);
    sf_chain_process(c, &p, bufs, N);
    const double ratio = sf_test_rms(L + N / 2, N / 2) / sf_test_rms(refL + N / 2, N / 2);
    SF_CHECK_NEAR(20.0 * log10(ratio), 6.0, 0.05);
    free(c);
}

static void test_trim_ramps_without_jump(void)
{
    sf_chain_config cfg;
    sf_chain_params p0, p1;
    sf_chain *c = malloc(sizeof *c);
    float *bufs[2] = {L, R};

    sf_chain_config_default(&cfg);
    make_chain(&cfg, &p0, c);
    cfg.input_trim_db = -6.0f;
    SF_CHECK(sf_chain_params_build(&cfg, FS, &p1) == SF_OK);

    for (uint32_t i = 0; i < N; ++i)
        L[i] = R[i] = 1.0f; /* DC makes the gain curve visible */
    sf_chain_process(c, &p1, bufs, N);

    const float target = (float)pow(10.0, -6.0 / 20.0);
    const uint32_t ramp = (uint32_t)(FS * SF_GAIN_RAMP_SECONDS);
    const float max_step = (1.0f - target) / (float)ramp * 1.01f; /* one ramp step */
    for (uint32_t i = 1; i < ramp; ++i)
        SF_CHECK(fabsf(L[i] - L[i - 1]) <= max_step); /* small steps, no click */
    SF_CHECK_NEAR(L[ramp + 10], target, 1e-6);
    SF_CHECK_NEAR(L[N - 1], target, 1e-6);
    free(c);
}

static void test_block_size_does_not_change_output(void)
{
    sf_chain_config cfg;
    sf_chain_params p;
    sf_chain *a = malloc(sizeof *a), *b = malloc(sizeof *b);
    float *ba[2] = {L, R};

    sf_chain_config_default(&cfg);
    cfg.input_trim_db = -3.0f;
    cfg.graphic_gain_db[0] = 4.0f;
    cfg.graphic_gain_db[9] = -5.0f;
    cfg.param[0].enabled = true;
    cfg.param[0].spec = (sf_biquad_spec){SF_BQ_LOWSHELF, 120, 0.7, 5};
    make_chain(&cfg, &p, a);
    SF_CHECK(sf_chain_init(b, 2, &p) == SF_OK);

    sf_test_sine(L, N, 97, FS, 0.4);
    sf_test_sine(R, N, 5011, FS, 0.4);
    memcpy(refL, L, N * sizeof *L);
    sf_chain_process(a, &p, ba, N); /* one big call */

    float *rr = malloc(N * sizeof *rr);
    sf_test_sine(rr, N, 5011, FS, 0.4);
    const uint32_t sizes[] = {1, 7, 256, 1024, 333, 2048};
    for (uint32_t done = 0, k = 0; done < N; ++k) {
        uint32_t n = sizes[k % 6];
        if (n > N - done)
            n = N - done;
        float *bb[2] = {refL + done, rr + done};
        sf_chain_process(b, &p, bb, n);
        done += n;
    }
    SF_CHECK(memcmp(L, refL, N * sizeof *L) == 0);
    SF_CHECK(memcmp(R, rr, N * sizeof *R) == 0);
    free(rr);
    free(a);
    free(b);
}

static void test_rate_mismatch_passes_through(void)
{
    sf_chain_config cfg;
    sf_chain_params p48, p44;
    sf_chain *c = malloc(sizeof *c);
    float *bufs[2] = {L, R};

    sf_chain_config_default(&cfg);
    cfg.input_trim_db = -12.0f;
    make_chain(&cfg, &p48, c);
    SF_CHECK(sf_chain_params_build(&cfg, 44100.0, &p44) == SF_OK);
    sf_test_sine(L, 512, 440, FS, 0.5);
    memcpy(refL, L, 512 * sizeof *L);
    sf_chain_process(c, &p44, bufs, 512);
    SF_CHECK(memcmp(L, refL, 512 * sizeof *L) == 0);
    SF_CHECK(c->rate_mismatch_blocks == 1u);
    free(c);
}

static void test_process_does_not_allocate(void)
{
    sf_chain_config cfg;
    sf_chain_params p;
    sf_chain *c = malloc(sizeof *c);
    float *bufs[2] = {L, R};

    sf_chain_config_default(&cfg);
    cfg.graphic_gain_db[2] = 3.0f;
    make_chain(&cfg, &p, c);
    sf_rt_guard_reset();
    sf_rt_guard_enter();
    sf_chain_process(c, &p, bufs, 4096);
    sf_rt_guard_leave();
    SF_CHECK(sf_rt_guard_violations() == 0u);
    free(c);
}

int main(void)
{
    L = calloc(N, sizeof *L);
    R = calloc(N, sizeof *R);
    refL = calloc(N, sizeof *refL);
    if (!L || !R || !refL)
        return 2;

    SF_RUN(test_build_rejects_bad_config);
    SF_RUN(test_init_rejects_bad_args);
    SF_RUN(test_flat_config_is_transparent);
    SF_RUN(test_graphic_band_boosts_its_centre);
    SF_RUN(test_trim_ramps_without_jump);
    SF_RUN(test_block_size_does_not_change_output);
    SF_RUN(test_rate_mismatch_passes_through);
    SF_RUN(test_process_does_not_allocate);

    free(L);
    free(R);
    free(refL);
    return SF_TEST_RESULT();
}
