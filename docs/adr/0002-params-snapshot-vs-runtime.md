# ADR 0002: Split immutable params snapshot from RT-owned runtime state

- Status: Accepted (mentor review C1, 2026-12-20). Implemented in `engine/src/dsp/sf_chain.{h,c}`.

## Context

The approved proposal (section 4.2) had the control thread build one immutable
`sf_dsp_state` with precomputed coefficients, publish it with an atomic pointer swap, and
free the old one later.

The mentor found a problem: a swapped object must not hold filter memory (biquad `z1/z2`,
envelopes, ramps). Otherwise each swap either starts with empty filter memory (a click on every
slider move) or RT must copy state from the old object at swap time.

## Decision

Two objects with different owners (`sf_chain.h`):

| Object | Holds | Owner / lifetime |
|--------|-------|------------------|
| `sf_chain_params` | sample rate, linear trim and output gain, 18 sets of biquad coefficients (10 graphic then 8 parametric) | Built on the control thread by `sf_chain_params_build()`. Never written after publish. Handed to RT through `sf_swap` (ADR 0003). |
| `sf_chain` | biquad state per channel per section, trim and output `sf_smooth` ramps, gain scratch, `rate_mismatch_blocks` | Allocated on the control thread, used only by RT. Survives every params swap. |

Section slots are fixed: slot `b` always belongs to the same band. A band that is off uses
identity coefficients, so its memory passes samples through and stays consistent if the band
is turned on later.

## Consequences

- A params swap does not reset filters. Gains move through a 10 ms linear ramp, set from the
  new snapshot at the start of each `sf_chain_process()` call.
- Both objects carry `sample_rate`. On mismatch, RT mutes the block (never louder) and counts it; the
  control thread must rebuild both (mentor H2, Milestone 3).
- Coefficients switch at the block boundary with no interpolation. Whether large EQ moves are
  audible is **not yet measured**.
- `sf_chain` is about 2 KB plus scratch and must be allocated off the RT thread. Locking it in
  memory (`mlock`, mentor H3) is Milestone 3 work.
- Milestone 4 blocks must follow the same split.

## Alternatives considered

| Alternative | Why not |
|-------------|---------|
| One snapshot holding coefficients and filter memory (original proposal) | Click on every swap, or RT copies state on swap. |
| One mutable object shared by control and RT under a lock | RT must not take a lock that can block. |
| Reset filter memory on every swap | Audible click on every parameter change. |
