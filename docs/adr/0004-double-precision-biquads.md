# ADR 0004: Double-precision biquad coefficients and state, float sample I/O

- Status: Accepted. Spec in `engine/src/dsp/sf_biquad.h`; Tarun is writing `sf_biquad.c`
  (exercise 3). The stub outputs silence.

## Context

All EQ in SonicFlow is built from biquads: RBJ "Audio EQ Cookbook" designs, processed in
Transposed Direct Form II. PipeWire gives the DSP node F32 planar samples.

The header states the problem: a low-frequency filter, for example 30 Hz bass at 48 kHz, has
poles very close to the unit circle. With float coefficients and float state, such a filter
adds audible noise and can drift. The graphic EQ already starts at 31.25 Hz, and the
parametric bands accept low shelves and pass filters at low frequencies.

## Decision

- `sf_biquad_coeffs` (`b0, b1, b2, a1, a2`, normalized so `a0 == 1`) are `double`.
- `sf_biquad_state` (`s1, s2`) is `double`.
- `sf_biquad_process()` reads and writes `float` samples. In-place is allowed.
- `sf_biquad_design()` takes `double` frequency, Q, gain and sample rate, and rejects bad input
  (non-finite values, `freq_hz` outside `(0, fs/2)`, `q <= 0`, gain outside ±36 dB).

## Consequences

- Each sample is converted float to double and back once per section. With 18 sections, that
  is 18 round trips per sample per channel.
- The header calls the CPU cost "tiny". This is **not measured yet**; numbers are planned for
  Milestone 8.
- Filter memory per chain: 2 channels × 18 sections × 2 doubles = 576 bytes.
- The engine builds with `-Wdouble-promotion -Wconversion -Werror`, so every float/double
  conversion must be written out explicitly.
- Double state can also become subnormal. The `sf_fpu` guard sets FTZ/DAZ in MXCSR, which
  covers SSE double math as well as float.
- Tests in `test_biquad` check responses against design, stability of all designs, impulse
  response, time-domain sine gain, and in-place vs block-split equivalence.

## Alternatives considered

| Alternative | Why not |
|-------------|---------|
| Float coefficients and state | The low-frequency noise and drift problem above. |
| Double for everything, including samples | PipeWire delivers F32; converting whole buffers adds copies for no stated benefit. |
| Other filter structures (state-variable, lattice, error feedback) | **Not evaluated** in the sources. |
| Fixed point | Not evaluated. "Fixed vs float" is listed as a Milestone 4 mentor topic. |
