# ADR 0001: Use PipeWire 0.3.48 on Ubuntu 22.04 now, design for a later 24.04 move

- Status: Accepted. Approved by Tarun 2026-12-20; switch done the same day.
- Source: proposal sections 2, 3 and 6.

## Context

The engine must sit in the playback path through the PipeWire C API. At inspection time
(2026-12-20) the machine ran:

- PulseAudio 15.99.1 as the active sound server. It owned the sound card. This was a
  blocker for Milestone 3.
- PipeWire 0.3.48 with pipewire-media-session 0.4.1, used only for screen share and camera.
  No pipewire-pulse, no WirePlumber.
- `libpipewire-0.3-dev` not installed (candidate 0.3.48).

PipeWire 0.3.48 is from early 2022. Ubuntu 22.04 standard support ends April 2027.

## Decision

Option A: switch Ubuntu 22.04 to the stock PipeWire 0.3.48 packages with pipewire-pulse and
WirePlumber, and disable PulseAudio. Steps (all reversible):

```bash
sudo apt install pipewire-pulse wireplumber   # replaces pipewire-media-session
systemctl --user --now disable pulseaudio.service pulseaudio.socket
systemctl --user --now enable pipewire pipewire-pulse wireplumber
```

To keep a later move to Ubuntu 24.04 (PipeWire 1.0.x) clean:

- Write only against the stable `pw_filter` / `pw_stream` API that exists in both 0.3.48 and 1.x.
- Do not use 1.x-only features.
- Test on 1.x later, in a 24.04 VM or after an upgrade.

## Consequences

- Milestone 3 is unblocked without an OS upgrade on the main laptop.
- We carry 0.3.48 bugs and missing APIs. Which specific APIs or fixes we will miss is
  **unknown**; it will show up during Milestone 3.
- Every PipeWire call added in Milestone 3 must also exist in 1.x. No automated check yet.
- Revert is the reverse of the steps above.
- Toolchain stays at 22.04 levels: GCC 11 (no `std::format`), Qt 6.2.4, CMake 3.22.
- The 24.04 move date and trigger are **not decided**.

## Alternatives considered

| Option | Why not now |
|--------|-------------|
| B. Upgrade to Ubuntu 24.04 LTS (PipeWire 1.0.x, Qt 6.4, GCC 13, CMake 3.28) | Best long-term target and what users run, but an OS upgrade on the main laptop costs time and carries risk. Kept as the planned next step. |
| C. Newer PipeWire from a PPA on 22.04 | Untrusted source, breaks on upgrades. Rejected. |
| Stay on PulseAudio | Not viable: the engine cannot sit in the playback path while PulseAudio owns the card. |
