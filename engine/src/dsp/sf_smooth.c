/* SPDX-License-Identifier: MIT */
#include "dsp/sf_smooth.h"

void sf_smooth_init(sf_smooth *s, float value, uint32_t ramp_frames)
{
    s->current = value;
    s->target = value;
    s->step = 0.0f;
    s->remaining = 0u;
    s->ramp_frames = ramp_frames;
}

void sf_smooth_set_target(sf_smooth *s, float target)
{
    if (target == s->target)
        return;

    s->target = target;
    if (s->ramp_frames == 0u) {
        s->current = target;
        s->step = 0.0f;
        s->remaining = 0u;
        return;
    }
    s->step = (target - s->current) / (float)s->ramp_frames;
    s->remaining = s->ramp_frames;
}

void sf_smooth_fill(sf_smooth *s, float *out, uint32_t n)
{
    uint32_t i = 0;

    while (i < n && s->remaining != 0u) {
        s->current += s->step;
        if (--s->remaining == 0u)
            s->current = s->target; /* kill accumulated rounding error */
        out[i++] = s->current;
    }
    for (; i < n; ++i)
        out[i] = s->current;
}
