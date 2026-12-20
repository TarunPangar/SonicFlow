# SonicFlow: Ubuntu Audio Enhancement Suite

Project-level instructions for Claude Code. Read this before any work in this folder.

## What this is

A production-quality Ubuntu desktop audio enhancement app. It sits between apps and the
output device as a virtual sink and applies DSP: smart volume boost, compression, peak
limiting, 10-band EQ, parametric EQ, bass enhancement, vocal clarity, loudness
equalization, stereo enhancement, custom profiles, per-device settings, live
visualization, premium dark UI.

**Audio quality comes before maximum loudness.** The limiter is always on at the end of
the chain.

## Mandatory stack

| Layer        | Tech                                        |
|--------------|---------------------------------------------|
| Audio engine | C11, native DSP, PipeWire C API             |
| Application  | C++20, Qt 6                                 |
| Frontend     | Qt Quick / QML                              |
| Build        | CMake                                       |

- The C engine must not depend on Qt. It must build and test on its own.
- The engine and the app talk only through a clean, documented C API (opaque handle,
  plain C types, explicit ownership).

## Environment facts (checked 2026-12-20, see docs/milestone-1-architecture-proposal.md)

- Ubuntu 22.04.5, kernel 6.8 (PREEMPT_DYNAMIC, voluntary), Ryzen 7 4800H.
- Sound server: **PipeWire 0.3.48** with pipewire-pulse + WirePlumber (Tarun switched from
  PulseAudio on 2026-12-20). rtkit active.
- Installed: libpipewire-0.3-dev 0.3.48, Qt 6.2.4 (base + declarative), GCC 11.4 / 12.3,
  Clang 14, CMake 3.22, Ninja, valgrind, cppcheck, clang-tidy, clang-format, libsndfile1-dev.
- GCC 11: no `std::format`. Write against PipeWire APIs that exist in both 0.3.48 and 1.x.
- Changing audio config or installing packages still needs Tarun's explicit OK.

## Build

```bash
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
```
Presets: `debug`, `release`, `asan` (ASan + UBSan), `tsan`. Tests for Tarun's exercise
modules carry the CTest label `exercise` (`ctest --preset debug -L exercise`); the chain test
needs the biquad exercise and carries `needs-biquad`.

## Agents (in ~/.claude/agents/, reuse them, never recreate them)

| Agent | Role here | When |
|-------|-----------|------|
| embedded-systems-mentor | Architecture mentor: C/C++ boundary, DSP design, RT rules, memory strategy, risks | Every significant architecture decision |
| embedded-debugging-specialist | Debugging: PipeWire integration, xruns/dropouts, clipping, CPU/latency, device switching, leaks, crashes | Any audio bug |
| engineering-documentation-specialist | Owns docs: architecture, DSP modules, C API, README, build/install, troubleshooting, ADRs | Doc work |
| senior-firmware-pr-reviewer | Strict reviewer: memory safety, races, RT safety, error handling, complexity, standards | Before closing each major milestone and for important engine changes |

Rules:
- Use agents proactively, but not every agent for every small task.
- Run agents in parallel only when the tasks are truly independent.
- The main session owns coordination, integrates feedback, makes final calls, and builds
  and tests the full app.
- These agents are firmware/embedded specialists. If a task needs Linux-audio or DSP
  expertise they don't have (PipeWire graph internals, filter design math, psychoacoustics),
  say so plainly instead of pretending.
- Note: the mentor agent is set up to guide, not write full code. Tarun wants to learn while
  building, so mark which parts he writes himself (see "Hands-on split" in the plan).

## Milestones

1. Environment inspection and architecture
2. C audio engine and unit tests
3. PipeWire integration
4. DSP processing implementation
5. C++ application layer
6. Qt/QML interface
7. Device management and presets
8. Integration testing and optimization
9. Packaging and installation

For every milestone: plan → pick agents → delegate → implement → build and test →
review where needed → fix review findings → update docs → report.

## Engineering standards

- No placeholder implementations. No fake audio controls: every control changes the audio.
- RT audio callback: no allocation, no locks that can block, no syscalls, no logging,
  no I/O. Bounded work only.
- Proper error handling on every call that can fail. Clear ownership of every resource.
- Thread-safe communication between RT thread and others (lock-free SPSC queues,
  atomics, pointer swap with deferred free).
- Clean shutdown and recovery (device loss, server restart, sample rate change).
- No unnecessary dependencies.
- Never change system audio configuration (sound server, default sink, PipeWire/Pulse
  config files) without Tarun's consent.
- Build with `-Wall -Wextra -Werror` (and `-Wconversion` in the engine). Keep ASan/UBSan
  and TSan build presets working.

## Git (from Tarun's global preferences)

- Git flow: `main` + `develop`, work on `feature/*` from `develop`, `release/*` or
  `hotfix/*` into `main`.
- 2-3 commits per piece of work, every commit signed off (`git commit -s`).
- Never push to `main`; changes reach it only through a PR. Don't commit or push unless
  Tarun asks.

## How to work with Tarun

- Basic, simple English. Direct and technical. Explain the *why* and the low-level detail.
- He is an embedded engineer aiming for kernel/BSP roles: RT constraints, lock-free design,
  memory ownership and debugging are the parts he wants to learn deeply.
