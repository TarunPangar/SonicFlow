# SonicFlow Architecture

Updated 2026-12-20 (Milestone 2). Sources: the approved [Milestone 1 proposal](milestone-1-architecture-proposal.md),
the [ADRs](adr/), and the headers in `engine/` (they are the specs).

Legend: **[M2 done]** = code and tests exist. **[M2 spec]** = header and tests exist, Tarun is
writing the `.c` (stub returns `SF_ERR_NOT_IMPLEMENTED` or silence). **[Planned Mx]** = design only.

## 1. Overview

SonicFlow is an Ubuntu desktop audio enhancer. It adds a virtual sink. Apps play into it, a
DSP node processes the audio, and the result goes to the real output device. The engine is a
C11 library with no Qt dependency. A C++20 / Qt 6 app with a QML UI drives it through a plain
C API.

Audio quality comes before loudness. The limiter is always on at the end of the chain (Milestone 4).

## 2. Requirements

| Area | Requirement |
|------|-------------|
| Platform | Ubuntu 22.04, PipeWire 0.3.48. Must move cleanly to 24.04 / PipeWire 1.x ([ADR 0001](adr/0001-pipewire-on-ubuntu-2204.md)). |
| RT safety | `process()` path: no allocation, no blocking locks, no syscalls, no logging, no I/O. Bounded work. |
| Threads | Lock-free SPSC rings, atomics, pointer swap with deferred free between RT and other threads. |
| Boundary | Engine is C11, no Qt. App talks to it only through a C API: opaque handle, plain C types, clear ownership. No `_Atomic` in public headers (mentor M1). |
| Quality | No clicks on parameter change. Denormals must not spike CPU. |
| Build | `-Wall -Wextra -Werror`, plus `-Wconversion` and more in the engine. ASan/UBSan and TSan presets kept working. |
| Recovery | Clean shutdown, device loss, server restart, sample-rate change. **[Planned M3/M7]** |

## 3. Architecture

### 3.1 PipeWire graph [Planned M3]

```mermaid
flowchart LR
  Apps["Apps (Firefox, Spotify, ...)"] -->|play to sink| VS["SonicFlow virtual sink<br/>adapter + support.null-audio-sink"]
  VS -->|monitor ports, F32 planar| DSP["SonicFlow DSP node<br/>pw_filter"]
  DSP --> HW["Hardware sink<br/>speakers / headphones / BT"]
  Meta[("default metadata")] -.->|device change| Ctl["Engine control thread<br/>registry, links"]
  Ctl -.->|create / relink| DSP
```

- SonicFlow becomes the default sink only if the user turns that on.
- The engine creates and owns the links. It never links its own output into its own sink
  (feedback-loop risk).
- "Follow default device": watch `default` metadata, relink on the control thread, apply that
  device's profile, crossfade gain.
- Bypass is unity processing inside the node, not unlinking.
- Open items for M3: `PW_FILTER_FLAG_RT_PROCESS` so `process()` really runs on the data thread
  (mentor C3, check with `chrt -p` / `pw-top`); latency reporting for the limiter lookahead.

### 3.2 Threads, parameter path and meter path

| Thread | Runs | Allowed |
|--------|------|---------|
| PipeWire data loop (RT via rtkit) | `process()` | DSP on preallocated memory only |
| Engine control thread (`pw_thread_loop`) | registry, links, params build, reclaim | Allocation, coefficient design, PipeWire calls |
| Qt GUI thread | app, QML, FFT for the visualizer | Everything else |

```mermaid
sequenceDiagram
  participant GUI as Qt GUI thread
  participant CTL as Control thread
  participant RT as RT data thread
  GUI->>CTL: sf_engine_set_param() [Planned M3/M5]
  CTL->>CTL: sf_chain_params_build() (malloc, design coeffs) [M2 done]
  CTL->>RT: sf_swap_publish(new params) [M2 spec]
  Note over RT: block start
  RT->>RT: sf_fpu_enter() [M2 done]
  RT->>RT: sf_swap_acquire() -> params for this block
  RT->>RT: sf_chain_process(chain, params, buf, frames) [M2 done]
  RT->>RT: push peak/RMS/LUFS + FFT samples to SPSC ring [Planned M3/M5]
  RT->>RT: sf_fpu_leave()
  CTL->>CTL: sf_swap_reclaim() -> free old params
  GUI->>RT: pop meter ring at 60 Hz (QTimer) [Planned M5]
```

- Parameter path: immutable `sf_chain_params` snapshot, swapped through `sf_swap`
  ([ADR 0002](adr/0002-params-snapshot-vs-runtime.md), [ADR 0003](adr/0003-mailbox-swap-for-rt-handoff.md)).
- Meter path: RT is the producer of an `sf_spsc_ring`. Drop on full plus an overrun counter,
  sized for a 500 ms GUI stall (mentor H4, **[Planned M3/M5]**). FFT runs on the GUI side.
- Event callbacks run on the control thread, never RT; Qt re-posts them to the GUI thread.
  No engine calls from inside a callback (mentor H5). **[Planned M3]**

### 3.3 DSP chain

```mermaid
flowchart LR
  In --> Trim["Input trim<br/>[M2 done]"] --> GEQ["10-band graphic EQ<br/>[M2 done]"] --> PEQ["8 parametric bands<br/>[M2 done]"]
  PEQ --> M4["Bass, vocal, stereo, loudness,<br/>compressor, AGC<br/>[Planned M4]"] --> Lim["True-peak limiter<br/>[Planned M4]"] --> Out["Output gain<br/>[M2 done]"]
```

Milestone 2 code order: trim, graphic EQ, parametric EQ, output gain. Where the Milestone 4
blocks sit relative to output gain is **not decided**.

## 4. Design decisions

| Decision | Why | Record |
|----------|-----|--------|
| PipeWire 0.3.48 on 22.04, design for 24.04 | Fast, reversible | [ADR 0001](adr/0001-pipewire-on-ubuntu-2204.md) |
| Immutable params vs RT-owned runtime | Swaps keep filter memory | [ADR 0002](adr/0002-params-snapshot-vs-runtime.md) |
| Mailbox + one retired slot | RT never blocks or frees | [ADR 0003](adr/0003-mailbox-swap-for-rt-handoff.md) |
| Double biquad coefficients and state | Low-frequency poles near unit circle | [ADR 0004](adr/0004-double-precision-biquads.md) |
| Save/restore MXCSR (FTZ/DAZ) per block | Data thread may run other client code | mentor C4, `sf_fpu.h` |
| Fixed 256-frame inner chunks | PipeWire quantum is not fixed; scratch size stays constant | mentor H1, `sf_chain.h` |
| Shared gain ramp for all channels | Stereo image stays stable while the ramp moves | `sf_chain.c` |

## 5. Implementation status

| Module | File | Status |
|--------|------|--------|
| Status codes | `include/sonicflow/sf_types.h`, `src/core/sf_status.c` | [M2 done] |
| FPU guard (x86 MXCSR, AArch64 FPCR.FZ) | `src/core/sf_fpu.h` | [M2 done] |
| Linear gain smoother | `src/dsp/sf_smooth.{h,c}` | [M2 done] |
| DSP chain (trim, 10 graphic, 8 parametric, output) | `src/dsp/sf_chain.{h,c}` | [M2 done], output depends on biquad |
| RT malloc guard (`--wrap=malloc/free/calloc/realloc`) | `tests/sf_rt_guard.{h,c}` | [M2 done] |
| `sf-offline` WAV tool | `tools/sf-offline/main.c` | [M2 done] |
| SPSC ring | `src/core/sf_spsc_ring.{h,c}` | [M2 spec] |
| `sf_swap` mailbox | `src/core/sf_swap.{h,c}` | [M2 spec] |
| Biquad (RBJ design, TDF-II) | `src/dsp/sf_biquad.{h,c}` | [M2 spec] |
| PipeWire layer, public `sf_engine_*` API | `src/pw/`, public headers | [Planned M3] |
| Remaining DSP blocks, bypass crossfade | | [Planned M4] |
| C++ bridge, QML UI | `app/` | [Planned M5, M6] |
| Per-device profiles, JSON presets, atomic preset apply | | [Planned M7] |
| Perf/latency numbers | | [Planned M8] |
| `.deb`, autostart | `packaging/` | [Planned M9] |

`sf_chain` does not use `sf_swap` yet; the caller passes `params` to each call. Wiring is M3.

## 6. Interfaces (internal, Milestone 2)

Public header today: `sf_types.h` only (`sf_status`, `sf_status_str()`, `SF_MAX_CHANNELS = 2`).
The engine API sketch (`sf_engine_create/start/stop/set_param/read_meters/...`) in proposal
section 4.4 is **[Planned M3]**.

| Function | Thread | Notes |
|----------|--------|-------|
| `sf_chain_config_default()` | any (not specified) | 0 dB everywhere, parametric bands off |
| `sf_chain_params_build(cfg, rate, out)` | control | Validates, designs all 18 sections |
| `sf_chain_init(chain, channels, initial)` | control, before RT | Gains start at the target (no fade-in) |
| `sf_chain_process(chain, params, buf, frames)` | RT | In place, planar float, any frame count |
| `sf_chain_reset(chain)` | RT-safe | Clears filter memory |
| `sf_swap_publish / reclaim` | control | See ADR 0003 |
| `sf_swap_acquire` | RT, once per block | See ADR 0003 |
| `sf_spsc_ring_push` / `_pop` | one producer / one consumer | Wait-free, drop when full |

Limits (`sf_chain.h`): trim and output -24..+12 dB, graphic ±12 dB at Q 1.41 (ISO octave
centres 31.25 Hz..16 kHz), parametric ±18 dB, gain ramp 10 ms, rate 8 kHz..384 kHz.

## 7. Error handling

- Every call that can fail returns `sf_status`. `sf_status_str()` never returns NULL.
- `sf_chain_params_build()` returns `SF_ERR_ARG` for NULL, NaN/Inf or out-of-range values.
  On error `*out` is untouched, so the last good snapshot stays live.
- Graphic bands at or above `0.45 * sample_rate` become identity instead of failing.
- Sample-rate mismatch between params and chain: `sf_chain_process()` mutes the block
  (zeros, so it can never jump louder) and atomically increments `rate_mismatch_blocks`. The control thread must rebuild both
  (mentor H2; detection and rebuild flow are **[Planned M3]**).
- `sf_chain_process()` returns early on NULL arguments or zero frames.
- If `sf_swap`'s retired slot is full, RT keeps the current params for one more block.
- Device loss, server restart, page faults (`mlock`, mentor H3) and shutdown order
  (`pw_loop_invoke` barrier, mentor M4): **[Planned M3]**.

## 8. Testing

Build and run: `cmake --preset debug && cmake --build --preset debug && ctest --preset debug`.
Presets: `debug`, `release`, `asan`, `tsan`. Exercise tests: `ctest --preset debug -L exercise`.

| Test | Label | Covers |
|------|-------|--------|
| `test_status` | core | every status has a name |
| `test_rt_guard` | core | guard counts malloc only inside enter/leave |
| `test_denormal` | core | FTZ/DAZ on inside guard, restored after |
| `test_smooth` | core | settle, exact end, split-safe, retarget, zero ramp |
| `test_chain` | needs-biquad | bad config, flat = transparent, band boost, trim ramp, ramps split across block sizes, rate mismatch mutes, params swap keeps filter state, mono, band above Nyquist limit, reset, zero frames/NULL, no allocation |
| `test_spsc_ring` | exercise | FIFO, wrap past `SIZE_MAX`, two-thread order, no allocation |
| `test_swap` | exercise | handoff, unseen publish, retired-full wait, drain, 200k-object stress |
| `test_biquad` | exercise | arg checks, responses, stability, in-place vs blocks, no allocation |

Planned: THD+N sweeps, limiter ceiling, bypass null test, `pw-top` / `pw-cat` checks (M3, M8).

## 9. Limitations

- Until Tarun's `sf_biquad.c` lands, `sf_biquad_process()` writes zeros. All 18 sections run
  on every block, so `sf_chain_process()` and `sf-offline` output silence, and `test_chain`
  fails. Any EQ setting that needs a design call fails with "not implemented".
- No limiter yet. `sf-offline` writes 32-bit float WAV and warns when the peak is above 0 dBFS.
- Stereo only (`SF_MAX_CHANNELS = 2`).
- Filter coefficients change at the block boundary with no coefficient smoothing; only trim
  and output gain are ramped. Whether large EQ moves click is **not yet measured**.
- FPU guard supports x86/x86-64 and AArch64 only (`#error` elsewhere).
