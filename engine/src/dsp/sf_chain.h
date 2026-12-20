/* SPDX-License-Identifier: MIT */
/*
 * sf_chain.h - The DSP chain: input trim -> 10-band graphic EQ -> parametric EQ -> output gain.
 *
 * Milestone 2 scope. Bass, vocal, stereo, loudness, compressor, AGC and limiter are added in
 * Milestone 4 in this same structure.
 *
 * Two objects, split on purpose (mentor review C1):
 *
 *   sf_chain_params - immutable snapshot of settings, with filter coefficients already
 *                     designed. Built on the control thread, handed to RT through sf_swap,
 *                     never written after publish. Holds no filter memory.
 *
 *   sf_chain        - runtime state owned by the RT thread: biquad memory, gain ramps,
 *                     scratch buffers. Survives every params swap, so moving a slider does
 *                     not reset filters (no clicks).
 *
 * Section slots are fixed: slot b always belongs to the same band. A band that is off uses
 * identity coefficients. Its memory then just passes samples through, so turning a band on
 * later starts from a consistent state.
 */
#ifndef SONICFLOW_SF_CHAIN_H
#define SONICFLOW_SF_CHAIN_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "dsp/sf_biquad.h"
#include "dsp/sf_smooth.h"
#include "sonicflow/sf_types.h"

enum {
    SF_EQ_GRAPHIC_BANDS = 10,
    SF_EQ_PARAM_BANDS = 8,
    SF_CHAIN_SECTIONS = SF_EQ_GRAPHIC_BANDS + SF_EQ_PARAM_BANDS,
    /* RT processes in fixed chunks so scratch size does not depend on the PipeWire quantum
     * (mentor review H1). */
    SF_CHAIN_CHUNK_FRAMES = 256,
};

#define SF_TRIM_MIN_DB (-24.0)
#define SF_TRIM_MAX_DB (12.0)
#define SF_OUT_MIN_DB (-24.0)
#define SF_OUT_MAX_DB (12.0)
#define SF_GRAPHIC_MAX_DB (12.0) /* graphic band range is +/- this */
#define SF_PARAM_MAX_DB (18.0)   /* parametric band range is +/- this */
#define SF_GRAPHIC_Q (1.41)      /* about one octave bandwidth */
#define SF_GAIN_RAMP_SECONDS (0.010)
#define SF_MIN_SAMPLE_RATE (8000.0)
#define SF_MAX_SAMPLE_RATE (384000.0)

/** Centre frequencies of the graphic EQ bands, in Hz (ISO octave centres). */
extern const double sf_graphic_centers_hz[SF_EQ_GRAPHIC_BANDS];

typedef struct sf_eq_band_cfg {
    bool enabled;
    sf_biquad_spec spec;
} sf_eq_band_cfg;

/** What the user set. Plain values, no derived data. */
typedef struct sf_chain_config {
    float input_trim_db;                        /* [SF_TRIM_MIN_DB, SF_TRIM_MAX_DB] */
    float graphic_gain_db[SF_EQ_GRAPHIC_BANDS]; /* each in [-SF_GRAPHIC_MAX_DB, +SF_GRAPHIC_MAX_DB] */
    sf_eq_band_cfg param[SF_EQ_PARAM_BANDS];    /* gain in [-SF_PARAM_MAX_DB, +SF_PARAM_MAX_DB] */
    float output_gain_db;                       /* [SF_OUT_MIN_DB, SF_OUT_MAX_DB] */
} sf_chain_config;

/** Immutable after build. See file comment. */
typedef struct sf_chain_params {
    double sample_rate;
    float input_trim_lin;
    float output_gain_lin;
    sf_biquad_coeffs sections[SF_CHAIN_SECTIONS]; /* graphic bands first, then parametric */
} sf_chain_params;

/** RT-owned runtime. Allocate on the control thread (about 2 KB + scratch).
 * Internal header (uses <stdatomic.h>): never include from C++. */
typedef struct sf_chain {
    uint32_t channels;
    double sample_rate;
    sf_biquad_state state[SF_MAX_CHANNELS][SF_CHAIN_SECTIONS];
    sf_smooth trim;
    sf_smooth out;
    /* Diagnostics: blocks muted due to rate mismatch. Written by RT, read by any thread
     * with atomic_load_explicit(..., memory_order_relaxed). */
    atomic_uint_least64_t rate_mismatch_blocks;
    float gain_scratch[SF_CHAIN_CHUNK_FRAMES];
} sf_chain;

/** Flat settings: 0 dB everywhere, parametric bands off. */
void sf_chain_config_default(sf_chain_config *cfg);

/**
 * Validate @p cfg and design all coefficients for @p sample_rate. Control thread.
 * Graphic bands at or above 0.45 * sample_rate are set to identity (they cannot be built).
 * @return SF_ERR_ARG on NULL, NaN/Inf or out-of-range values (or the biquad design error).
 *         On error *out is left untouched.
 */
sf_status sf_chain_params_build(const sf_chain_config *cfg, double sample_rate,
                                sf_chain_params *out);

/**
 * Set up the runtime for @p channels at the rate of @p initial, with gains already at the
 * values in @p initial (no fade-in from zero). Control thread, before RT starts.
 */
sf_status sf_chain_init(sf_chain *chain, uint32_t channels, const sf_chain_params *initial);

/** Clear all filter memory. RT-safe. */
void sf_chain_reset(sf_chain *chain);

/**
 * Process @p frames frames in place. @p buf holds chain->channels planar float buffers.
 * RT-safe: no allocation, no locks, bounded work, any frame count.
 *
 * The caller must hold an sf_fpu_guard (FTZ/DAZ) around this call, on the RT thread and in
 * offline tools alike, so results and CPU cost are the same everywhere.
 *
 * If params->sample_rate differs from the chain's rate, the block is muted (zeros) and
 * rate_mismatch_blocks is incremented. Muting, not pass-through: pass-through would skip
 * trim, gain and (from Milestone 4) the limiter, which can mean a sudden loud jump.
 * The control thread must then rebuild params and runtime for the new rate.
 */
void sf_chain_process(sf_chain *chain, const sf_chain_params *params, float *const *buf,
                      uint32_t frames);

#endif /* SONICFLOW_SF_CHAIN_H */
