/* SPDX-License-Identifier: MIT */
#include "dsp/sf_chain.h"

#include <math.h>
#include <string.h>

const double sf_graphic_centers_hz[SF_EQ_GRAPHIC_BANDS] = {
    31.25, 62.5, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0,
};

static const sf_biquad_coeffs k_identity = {1.0, 0.0, 0.0, 0.0, 0.0};

static bool in_range(double v, double lo, double hi)
{
    return isfinite(v) && v >= lo && v <= hi;
}

static float db_to_lin(double db)
{
    return (float)pow(10.0, db / 20.0);
}

void sf_chain_config_default(sf_chain_config *cfg)
{
    memset(cfg, 0, sizeof *cfg);
    for (unsigned b = 0; b < SF_EQ_PARAM_BANDS; ++b) {
        cfg->param[b].enabled = false;
        cfg->param[b].spec.type = SF_BQ_PEAKING;
        cfg->param[b].spec.freq_hz = 1000.0;
        cfg->param[b].spec.q = 1.0;
        cfg->param[b].spec.gain_db = 0.0;
    }
}

sf_status sf_chain_params_build(const sf_chain_config *cfg, double sample_rate,
                                sf_chain_params *out)
{
    sf_chain_params p;
    sf_status st;

    if (!cfg || !out || !in_range(sample_rate, SF_MIN_SAMPLE_RATE, SF_MAX_SAMPLE_RATE))
        return SF_ERR_ARG;
    if (!in_range(cfg->input_trim_db, SF_TRIM_MIN_DB, SF_TRIM_MAX_DB) ||
        !in_range(cfg->output_gain_db, SF_OUT_MIN_DB, SF_OUT_MAX_DB))
        return SF_ERR_ARG;

    memset(&p, 0, sizeof p);
    p.sample_rate = sample_rate;
    p.input_trim_lin = db_to_lin(cfg->input_trim_db);
    p.output_gain_lin = db_to_lin(cfg->output_gain_db);

    for (unsigned b = 0; b < SF_EQ_GRAPHIC_BANDS; ++b) {
        const double g = cfg->graphic_gain_db[b];
        const double fc = sf_graphic_centers_hz[b];

        if (!in_range(g, -SF_GRAPHIC_MAX_DB, SF_GRAPHIC_MAX_DB))
            return SF_ERR_ARG;
        if (g == 0.0 || fc >= 0.45 * sample_rate) {
            p.sections[b] = k_identity;
            continue;
        }
        const sf_biquad_spec spec = {SF_BQ_PEAKING, fc, SF_GRAPHIC_Q, g};
        st = sf_biquad_design(&spec, sample_rate, &p.sections[b]);
        if (st != SF_OK)
            return st;
    }

    for (unsigned b = 0; b < SF_EQ_PARAM_BANDS; ++b) {
        const sf_eq_band_cfg *band = &cfg->param[b];
        sf_biquad_coeffs *dst = &p.sections[SF_EQ_GRAPHIC_BANDS + b];

        if (!band->enabled) {
            *dst = k_identity;
            continue;
        }
        if (!in_range(band->spec.gain_db, -SF_PARAM_MAX_DB, SF_PARAM_MAX_DB))
            return SF_ERR_ARG;
        st = sf_biquad_design(&band->spec, sample_rate, dst);
        if (st != SF_OK)
            return st;
    }

    *out = p;
    return SF_OK;
}

sf_status sf_chain_init(sf_chain *chain, uint32_t channels, const sf_chain_params *initial)
{
    if (!chain || !initial || channels == 0u || channels > SF_MAX_CHANNELS)
        return SF_ERR_ARG;
    if (!in_range(initial->sample_rate, SF_MIN_SAMPLE_RATE, SF_MAX_SAMPLE_RATE))
        return SF_ERR_ARG;

    memset(chain, 0, sizeof *chain);
    atomic_init(&chain->rate_mismatch_blocks, 0u);
    chain->channels = channels;
    chain->sample_rate = initial->sample_rate;

    const uint32_t ramp = (uint32_t)lround(initial->sample_rate * SF_GAIN_RAMP_SECONDS);
    sf_smooth_init(&chain->trim, initial->input_trim_lin, ramp);
    sf_smooth_init(&chain->out, initial->output_gain_lin, ramp);
    return SF_OK;
}

void sf_chain_reset(sf_chain *chain)
{
    for (uint32_t ch = 0; ch < SF_MAX_CHANNELS; ++ch)
        for (unsigned s = 0; s < SF_CHAIN_SECTIONS; ++s)
            sf_biquad_reset(&chain->state[ch][s]);
}

static void apply_gain(float *x, const float *gain, uint32_t n)
{
    for (uint32_t i = 0; i < n; ++i)
        x[i] *= gain[i];
}

void sf_chain_process(sf_chain *chain, const sf_chain_params *params, float *const *buf,
                      uint32_t frames)
{
    if (!chain || !params || !buf || frames == 0u)
        return;

    /* Exact compare is intended: both values come from the same validated source. */
    if (params->sample_rate != chain->sample_rate) {
        for (uint32_t ch = 0; ch < chain->channels; ++ch)
            memset(buf[ch], 0, (size_t)frames * sizeof(float));
        atomic_fetch_add_explicit(&chain->rate_mismatch_blocks, 1u, memory_order_relaxed);
        return;
    }

    sf_smooth_set_target(&chain->trim, params->input_trim_lin);
    sf_smooth_set_target(&chain->out, params->output_gain_lin);

    for (uint32_t done = 0; done < frames;) {
        uint32_t n = frames - done;
        if (n > SF_CHAIN_CHUNK_FRAMES)
            n = SF_CHAIN_CHUNK_FRAMES;

        /* One ramp shared by all channels keeps the stereo image stable while it moves. */
        sf_smooth_fill(&chain->trim, chain->gain_scratch, n);
        for (uint32_t ch = 0; ch < chain->channels; ++ch) {
            float *x = buf[ch] + done;

            apply_gain(x, chain->gain_scratch, n);
            for (unsigned s = 0; s < SF_CHAIN_SECTIONS; ++s)
                sf_biquad_process(&params->sections[s], &chain->state[ch][s], x, x, n);
        }

        sf_smooth_fill(&chain->out, chain->gain_scratch, n);
        for (uint32_t ch = 0; ch < chain->channels; ++ch)
            apply_gain(buf[ch] + done, chain->gain_scratch, n);

        done += n;
    }
}
