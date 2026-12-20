/* SPDX-License-Identifier: MIT */
/*
 * sf_smooth.h - Linear parameter ramp, to change gains without zipper noise or clicks.
 *
 * A gain that jumps from 1.0 to 0.5 between two samples is a step in the waveform: you
 * hear a click. We ramp linearly over a fixed number of frames instead.
 *
 * Thread: owned by the RT thread. No allocation, no locks. All functions are RT-safe.
 */
#ifndef SONICFLOW_SF_SMOOTH_H
#define SONICFLOW_SF_SMOOTH_H

#include <stdbool.h>
#include <stdint.h>

typedef struct sf_smooth {
    float current;        /**< Value of the last frame produced. */
    float target;         /**< Value the ramp ends at. */
    float step;           /**< Added per frame while ramping. */
    uint32_t remaining;   /**< Frames left in the current ramp. 0 = settled. */
    uint32_t ramp_frames; /**< Ramp length for every new target. 0 = jump at once. */
} sf_smooth;

/** Start settled at @p value. */
void sf_smooth_init(sf_smooth *s, float value, uint32_t ramp_frames);

/**
 * Ramp from the current value to @p target over ramp_frames frames.
 * Setting the same target again does nothing (no restart). Setting a new target while a
 * ramp runs starts a new ramp from the current value, so the output stays continuous.
 */
void sf_smooth_set_target(sf_smooth *s, float target);

/** Write the next @p n per-frame values to @p out. Ends exactly on target. */
void sf_smooth_fill(sf_smooth *s, float *out, uint32_t n);

static inline bool sf_smooth_is_ramping(const sf_smooth *s)
{
    return s->remaining != 0u;
}

#endif /* SONICFLOW_SF_SMOOTH_H */
