# SonicFlow

An audio enhancer for the Ubuntu desktop. SonicFlow adds a virtual sink. Apps play into it,
a DSP node processes the audio (EQ, bass, vocal clarity, stereo, loudness, compression and an
always-on limiter), and the result goes to your speakers, headphones or Bluetooth device.

- Engine: C11, native DSP, PipeWire C API. No Qt dependency.
- App: C++20, Qt 6, Qt Quick / QML. Talks to the engine only through a C API.
- Build: CMake.

Audio quality comes before maximum loudness.

## Status

**Milestone 2 (C audio engine and unit tests) in progress.** Nothing plays through PipeWire
yet; that is Milestone 3.

Done: DSP chain (input trim, 10-band graphic EQ, 8 parametric bands, output gain), gain
smoother, denormal (FTZ/DAZ) guard, RT malloc test guard, `sf-offline` tool.
In progress (exercises): SPSC ring, `sf_swap` mailbox, biquad filter. Until the biquad is
written, the chain outputs silence and `test_chain` fails.

See [docs/architecture.md](docs/architecture.md) for the full status table.

## Requirements

Ubuntu 22.04, CMake 3.22+, Ninja, GCC 11+ or Clang 14+, libm. Milestone 3 will add PipeWire 0.3.48
(`libpipewire-0.3-dev`). `libsndfile1-dev` is needed for `sf-offline` (skipped if missing).

## Build and test

```bash
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
```

Presets: `debug`, `release`, `asan` (ASan + UBSan), `tsan`.
Exercise tests only: `ctest --preset debug -L exercise`. DSP chain (green once the biquad exercise is done): `ctest --preset debug -L needs-biquad`.

## sf-offline

Runs a WAV file through the same `sf_chain_process()` the RT thread will use. No PipeWire needed.

```bash
build/debug/tools/sf-offline/sf-offline [options] in.wav out.wav
```

| Option | Meaning |
|--------|---------|
| `--trim DB` | input trim, -24..12 |
| `--out DB` | output gain, -24..12 |
| `--geq g1,...,g10` | graphic EQ gains in dB, -12..12, 31 Hz..16 kHz |
| `--peq TYPE:FREQ:Q:DB` | parametric band, up to 8. TYPE = `peak`, `lowshelf`, `highshelf`, `lowpass`, `highpass` |
| `--block N` | frames per call (default 1024) |

Example: `sf-offline --geq 3,2,0,0,0,0,0,0,0,0 --peq peak:3000:1.0:-2 in.wav out.wav`

Input: mono or stereo. Output: 32-bit float WAV, so nothing clips on disk. The tool prints the
output peak and warns above 0 dBFS (no limiter until Milestone 4).

## Docs

- [Architecture](docs/architecture.md)
- [Architecture decision records](docs/adr/)
- [Milestone 1 proposal](docs/milestone-1-architecture-proposal.md)
- [Milestone 2 exercises](docs/exercises/README.md)
