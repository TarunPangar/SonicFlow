# SonicFlow – Milestone 1: Environment and Architecture Proposal

Status: **Approved by Tarun on 2026-12-20.** Since then Tarun switched the sound server to PipeWire
0.3.48 (pipewire-pulse + WirePlumber) and installed the dev packages. Sections 2, 3 and 6 describe
the state *before* that switch. See section 9 for the mentor review changes.
Date: 2026-12-20

## 1. Agent inspection

| Agent | What it really is | Fit for SonicFlow | Gap |
|-------|-------------------|-------------------|-----|
| embedded-systems-mentor | Senior embedded/Linux mentor. Teaches, reviews, gives hints. Rule: "do not write complete project code for me". | Good for RT design, memory ownership, C/C++ boundary, lock-free design, perf/ftrace. | No DSP or PipeWire depth stated. Will not write code by design. |
| embedded-debugging-specialist | Hypothesis-driven debugger, GDB/core dumps, kernel debugging. Teaches, doesn't guess. | Good for crashes, leaks, races, xrun root-causing with perf/ftrace. | No audio-specific tools (pw-top, pw-profiler, spectrum checks) listed. I'll give it those. |
| engineering-documentation-specialist | Firmware architect + tech writer. Never invents details. Mermaid, ADR-style reasoning. | Good fit for all docs, as-is. | None important. |
| senior-firmware-pr-reviewer | Strict reviewer, read-only tools (Read/Grep/Glob/Bash read-only). Critical→Low format with file:line. | Very good fit for RT safety, races, UB, error paths. | Firmware-flavoured checklist (ISR/registers). For us, "ISR" = PipeWire process callback. No C++/Qt object-lifetime items. |

Honest limit: none of the four is a DSP or Linux-audio specialist. Filter math, loudness
(EBU R128 / ITU-R BS.1770), limiter design and the PipeWire graph model will come from me
(main session) plus primary sources (PipeWire docs/source, RBJ Audio EQ Cookbook, BS.1770).
I'll say so when that is the case.

## 2. Environment findings (read-only commands)

| Item | Finding | Impact |
|------|---------|--------|
| OS / kernel | Ubuntu 22.04.5 LTS, 6.8.0-149, `PREEMPT_DYNAMIC` (voluntary) | Fine for desktop audio at 5–20 ms latency. |
| CPU | Ryzen 7 4800H, 16 threads, SSE/AVX2 | Plenty of DSP headroom. Use FTZ/DAZ for denormals. |
| **Active sound server** | **PulseAudio 15.99.1** (`pactl info` → Server Name: pulseaudio) | **Blocker.** A PipeWire C API engine cannot sit in the playback path while PulseAudio owns the sound card. |
| PipeWire | 0.3.48 daemon running, with **pipewire-media-session** 0.4.1. No pipewire-pulse, no WirePlumber. Graph: 48 kHz, quantum 1024 (min 16, max 2048). | Only used for screen-share/camera today. 0.3.48 is from early 2022; usable but old. |
| Output device | 1 sink: Ryzen HD Audio analog stereo, laptop speakers port. Bluetooth modules loaded in Pulse. | Must handle speakers ↔ headphones ↔ Bluetooth switching. |
| RT scheduling | rtkit 0.13 active. `ulimit -r` = 0, not in `audio` group. | Fine: PipeWire gets RT via rtkit. Our DSP runs in PipeWire's data thread, so we inherit that. |
| Compilers | GCC 11.4 (default), GCC 12.3, Clang 14 | C11 OK. C++20 mostly OK; no `std::format` (GCC 13+). Avoid it. |
| Build | CMake 3.22.1, Make 4.3, pkg-config 0.29.2. No Ninja. | CMake is enough. Ninja optional. |
| PipeWire dev | `libpipewire-0.3-dev` **not installed** (candidate 0.3.48) | Needs install. |
| Qt 6 | **Not installed.** Candidate 6.2.4 (`qt6-base-dev`, `qt6-declarative-dev`) | Qt 6.2 LTS works, has `qt_add_qml_module`. Some newer QML controls missing. |
| Debug tools | gdb 12.1, perf, libasan. No valgrind, cppcheck, clang-tidy, clang-format. | ASan/UBSan/TSan are enough to start. Others optional. |
| Existing config | No `~/.config/pipewire`, `~/.config/wireplumber`, `/etc/pipewire`. No EasyEffects. | Clean system, nothing to conflict with. |

## 3. Decision needed: the audio server path

| Option | What it means | Pros | Cons |
|--------|---------------|------|------|
| **A. Switch 22.04 to PipeWire 0.3.48** (pipewire-pulse + WirePlumber, disable PulseAudio) | Stock Ubuntu packages, fully reversible | Fast, no OS change, matches what you have | Old PipeWire (2022). Some APIs/bug fixes missing. 22.04 standard support ends April 2027. |
| **B. Upgrade to Ubuntu 24.04 LTS** | PipeWire 1.0.x is default, Qt 6.4, GCC 13, CMake 3.28 | Modern, default setup, what users actually run, long support | OS upgrade on your main laptop, time + risk |
| C. Newer PipeWire from a PPA on 22.04 | Third-party packages | Newer PipeWire without OS upgrade | Untrusted source, breaks on upgrades. Not recommended. |

**Recommendation: A now, design so B is a clean move later.** Write against the stable
`pw_filter`/`pw_stream` API that exists in both 0.3.48 and 1.x. Don't use 1.x-only features.
Every step of A is listed and reversible:

```bash
# Only after your OK. Revert = reverse these.
sudo apt install pipewire-pulse wireplumber   # replaces pipewire-media-session
systemctl --user --now disable pulseaudio.service pulseaudio.socket
systemctl --user --now enable pipewire pipewire-pulse wireplumber
```

## 4. Proposed architecture

```mermaid
flowchart LR
  Apps[Apps: Firefox, Spotify...] -->|play to default sink| VS["SonicFlow virtual sink<br/>(null-audio-sink)"]
  VS -->|monitor ports| DSP["SonicFlow DSP node<br/>pw_filter, F32 planar"]
  DSP --> HW["Real device<br/>speakers / headphones / BT"]
  subgraph Engine["libsonicflow (C11, no Qt)"]
    DSP
    Ctl[Control thread:<br/>registry, links, device follow]
  end
  subgraph App["sonicflow app (C++20 / Qt 6)"]
    Bridge[EngineBridge QObject] --> QML[QML UI]
  end
  Bridge <-->|C API| Engine
```

### 4.1 Graph model
- Create a virtual sink `SonicFlow` via the `adapter` factory with `support.null-audio-sink`.
  Apps play into it. We only make it the default sink if the user turns that on.
- A `pw_filter` DSP node takes the sink monitor (stereo, F32 planar, 48 kHz) and outputs
  to the chosen hardware sink. We create and own these links through the registry.
- "Follow default device": watch the `default` metadata. On device change, relink on the
  control thread, apply that device's profile, crossfade gain to avoid clicks.
- Bypass = processing off inside the node (unity, sample-exact), not unlinking.

### 4.2 Threads and RT rules
| Thread | Owner | Allowed |
|--------|-------|---------|
| PipeWire data loop (RT, rtkit) | `process()` callback | Only DSP on preallocated memory. No malloc/free, locks, syscalls, logging. |
| Engine control thread (`pw_thread_loop`) | registry, links, param objects | Allocation, coefficient design, PipeWire calls |
| Qt GUI thread | app + QML | Everything else |

Parameter path (GUI → RT): GUI calls `sf_engine_set_param()` → control thread builds a new
immutable `sf_dsp_state` (coefficients precomputed) → publishes with an atomic pointer swap
→ RT thread picks it up at block start and ramps gains to avoid zipper noise → old state is
freed later by the control thread (epoch / "retired" list, never freed in RT).

Meter path (RT → GUI): RT writes peak/RMS/LUFS and FFT input samples into a lock-free SPSC
ring. GUI reads it at 60 Hz via `QTimer`. FFT runs on the GUI side, not in RT.

### 4.3 DSP chain (float32, per block, stereo)
1. Input trim
2. 10-band graphic EQ + parametric EQ (RBJ biquads, TDF-II, coefficient smoothing)
3. Bass enhancement (low shelf + controlled harmonic generation for small speakers)
4. Vocal clarity (Mid/Side: presence boost on Mid, 1–4 kHz)
5. Stereo enhancement (M/S width, mono-safe below ~150 Hz)
6. Loudness equalization (volume-dependent EQ, ISO 226 contours)
7. Compressor (feed-forward, soft knee, RMS/peak detector)
8. Smart volume (slow AGC toward a target LUFS, BS.1770 K-weighting)
9. True-peak limiter (lookahead ~1.5–5 ms, oversampled peak detect, ceiling default −1 dBTP)
10. Output (denormals: FTZ/DAZ via MXCSR set on the RT thread)

Latency from the limiter lookahead is reported to PipeWire (`node.latency`/port latency).

### 4.4 C API sketch (engine ↔ app)
```c
typedef struct sf_engine sf_engine;              /* opaque */
typedef enum { SF_OK = 0, SF_ERR_NOMEM, SF_ERR_PW, SF_ERR_ARG, ... } sf_status;

sf_status sf_engine_create(const sf_config *cfg, sf_engine **out);
void      sf_engine_destroy(sf_engine *e);        /* NULL-safe */
sf_status sf_engine_start(sf_engine *e);
sf_status sf_engine_stop(sf_engine *e);
sf_status sf_engine_set_param(sf_engine *e, sf_param_id id, float value); /* any non-RT thread */
sf_status sf_engine_set_eq_band(sf_engine *e, unsigned band, const sf_biquad_spec *spec);
size_t    sf_engine_read_meters(sf_engine *e, sf_meter_frame *dst, size_t max);
sf_status sf_engine_set_event_cb(sf_engine *e, sf_event_cb cb, void *user); /* called on control thread */
```
Rules: caller owns `sf_config`; engine owns everything it creates; callbacks never run on the
RT thread; the Qt side re-posts callbacks to the GUI thread with `QMetaObject::invokeMethod`.

### 4.5 Source layout
```
volume enhancer/
  CMakeLists.txt  CMakePresets.json      # debug, release, asan, tsan
  engine/  include/sonicflow/*.h  src/dsp/  src/pw/  src/core/  tests/
  app/     src/ (C++20)  qml/
  tools/   sf-offline (process WAV/raw through the DSP chain, for tests)
  docs/    architecture.md  dsp/  api.md  adr/  troubleshooting.md
  packaging/  (Milestone 9: .deb + systemd user unit / autostart)
```

### 4.6 Testing strategy
- DSP unit tests run offline, no PipeWire needed: impulse/frequency response vs. design,
  null tests (bypass = bit-exact), limiter never exceeds ceiling on synthetic worst cases,
  THD+N on sine sweeps, denormal/NaN/Inf input tests, parameter change with no clicks.
- Small in-house C test runner via CTest (no new dependency). Add cmocka only if needed.
- RT safety: a test build that hooks `malloc` and fails if called inside `process()`.
- Sanitizers: ASan+UBSan and TSan presets in CI-style local runs.
- Integration: `pw-top` for xruns/CPU, `pw-cat` loopback capture for end-to-end checks.

## 5. How each agent contributes, per milestone

| Milestone | Mentor | Debugging | Docs | Reviewer |
|-----------|--------|-----------|------|----------|
| 1 Architecture | Review this proposal (RT model, C/C++ boundary) | – | Turn into `docs/architecture.md` + first ADRs | – |
| 2 C engine + tests | Lock-free queue + state swap design review | – | API doc | Review engine core |
| 3 PipeWire | Thread model review | Link/relink, xruns | Build/install doc | Review PW layer |
| 4 DSP | Fixed vs float, memory layout | Clipping, distortion, denormals | DSP module docs | Review each DSP block |
| 5 C++ app | C/C++ boundary, ownership | Crashes, lifetime bugs | – | Review bridge |
| 6 QML UI | – | – | User guide | Light review |
| 7 Devices/presets | – | Device switching | Troubleshooting | Review |
| 8 Integration/perf | perf/ftrace guidance | Latency, CPU, leaks | Perf report | Final review |
| 9 Packaging | – | – | Install doc, README | Review |

## 6. Technical risks

| Risk | Likelihood | Impact | Mitigation |
|------|-----------|--------|------------|
| PulseAudio is the active server | Certain | Blocks M3 | Decision in §3 before M3. M2 DSP work doesn't need it. |
| Old PipeWire 0.3.48 bugs/API gaps | Medium | Medium | Stick to stable API, test on 1.x later (24.04 VM or upgrade) |
| Loud output harms ears/speakers | Medium | High | Limiter always on, −1 dBTP ceiling, boost capped, safe defaults, gain ramps |
| Clicks/pops on param or device change | High | Medium | Smoothed params, crossfade on relink |
| xruns from RT violations | Medium | High | RT rules, malloc-hook test, reviewer focus, pw-top |
| Feedback loop if we link our own output into our sink | Low | High | Never auto-link to `SonicFlow` sink; check node ids before linking |
| Bluetooth sinks: high, variable latency, rate changes | Medium | Medium | Handle `param_changed` for format; re-init DSP state on rate change |
| Qt 6.2 QML limits for "premium" UI | Medium | Low | Custom QML components, Canvas/ShaderEffect for visualizer |
| Sample-rate changes (44.1k/48k) | Medium | Medium | Coefficients recomputed on control thread per rate |
| Ubuntu 22.04 standard support ends April 2027 | Certain | Low now | Design for 24.04 move (option B) |
| Agents lack DSP/Linux-audio expertise | Certain | Medium | Main session uses primary sources and says so |

## 7. Hands-on split (for learning)

Your goal is kernel/BSP. These parts teach the same skills (RT constraints, lock-free
design, ownership, low-level debugging), so you may want to write them yourself with
mentor review:

| Part | Why it's worth writing yourself | Suggested owner |
|------|----------------------------------|-----------------|
| Lock-free SPSC ring buffer (C11 atomics, memory ordering) | Same pattern as kernel `kfifo`, ISR↔task queues | **You** |
| Atomic state swap + deferred free (RCU-like) | Direct parallel to kernel RCU | **You** |
| Biquad filter + RBJ coefficient design | Fixed/float numerics, cache-friendly layout | **You** (I give tests first) |
| PipeWire node lifecycle, `process()` callback | Like a driver: probe/remove, callbacks, RT context | **Pair**: I scaffold, you write `process()` |
| Compressor / limiter | Harder DSP, more audio than embedded | Me, you review |
| Loudness (BS.1770), stereo/bass/vocal blocks | Audio-specific | Me, you review |
| C++ bridge, Qt/QML UI, packaging | Not core to your goal | Me |

Workflow for "You" parts: I write the header, the unit tests and a short design note.
You write the `.c`. Mentor reviews, then senior reviewer does a strict pass.

## 8. Phased plan

| # | Milestone | Main output | Needs from you |
|---|-----------|-------------|----------------|
| 0 | Setup | `git init` with main/develop (git flow), CMake skeleton, presets | OK to install dev packages (list below) |
| 1 | Architecture | This doc → mentor review → ADRs | Approve this doc |
| 2 | C engine + tests | ring buffer, state swap, biquad, chain skeleton, `sf-offline`, tests | Write the "You" parts |
| 3 | PipeWire | virtual sink, filter node, linking, device follow | Decide §3, OK the server switch |
| 4 | DSP | all 9 blocks with tests | Review |
| 5 | C++ app | `EngineBridge`, settings, profiles model | – |
| 6 | QML UI | dark UI, EQ, meters, spectrum | Look and feel feedback |
| 7 | Devices/presets | per-device profiles, JSON presets in `~/.config/sonicflow` | – |
| 8 | Integration/perf | latency/CPU numbers, leak/race-free under sanitizers | – |
| 9 | Packaging | `.deb`, autostart, uninstall that restores defaults | – |

Packages to install at step 0 (only after your OK):
```bash
sudo apt install libpipewire-0.3-dev qt6-base-dev qt6-declarative-dev \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-window qml6-module-qtqml-workerscript ninja-build
# optional: valgrind cppcheck clang-tidy clang-format libsndfile1-dev
```

## 9. Mentor review (embedded-systems-mentor, 2026-12-20) and what changed

| # | Finding | Decision |
|---|---------|----------|
| C1 | Immutable snapshot must not hold filter memory (z1/z2, envelopes, ramps) | Adopted: `sf_chain_params` (immutable, swapped) vs `sf_chain` (RT-owned runtime) |
| C2 | Use mailbox exchange + retire slot instead of an epoch scheme | Adopted as `sf_swap`: pending mailbox + one retired slot. RT never blocks; if the slot is full it keeps the current state one more block |
| C3 | `PW_FILTER_FLAG_RT_PROCESS` or `process()` runs on the main loop | Milestone 3, verify with `chrt -p` / `pw-top` |
| C4 | Save/restore MXCSR around every `process()` | Adopted: `sf_fpu_enter/leave` |
| H1 | Quantum is not fixed | Adopted: chain works in fixed 256-frame inner chunks |
| H2 | Sample-rate change | Milestone 3: detect in RT, pass-through + flag, control thread rebuilds |
| H3 | Page faults in RT | Milestone 3: memset + `mlock()` runtime memory on control thread |
| H4 | Meter rings: drop-on-full + overrun counter, size for 500 ms GUI stall | Milestone 3/5 |
| H5 | Callback re-entrancy, no engine calls from event callback | Milestone 3 API rules |
| M1 | No `_Atomic` in public headers, `extern "C"`, `struct_size`, NaN rejection | Adopted (atomics only in internal headers) |
| M2 | Preset switch needs an atomic param-set apply | Milestone 7 API |
| M3 | Bypass needs crossfade, keep limiter delay | Milestone 4 |
| M4 | Shutdown order with `pw_loop_invoke` barrier | Milestone 3 |

Mentor's stated limits: DSP math and PipeWire graph internals are outside its expertise.
