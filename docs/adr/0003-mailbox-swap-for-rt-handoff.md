# ADR 0003: Mailbox swap with one retired slot for control-to-RT handoff

- Status: Accepted (mentor review C2, 2026-12-20). Spec in `engine/src/core/sf_swap.h`;
  Tarun is writing `sf_swap.c` (exercise 2). The stub does nothing yet.

## Context

The control thread builds a new `sf_chain_params` (ADR 0002) and must hand it to the RT
thread. The old one must be freed, but:

- not by RT, because `free` can take a lock inside glibc;
- not while RT may still read it.

The proposal (section 4.2) planned an "epoch / retired list" scheme for this.

## Decision

`sf_swap`, an RCU-like mailbox with three slots:

| Slot | Type | Written by |
|------|------|-----------|
| `current` | plain pointer | RT only |
| `pending` | `_Atomic(void *)` | control publishes, RT takes |
| `retired` | `_Atomic(void *)` | RT fills, control empties |

Rules from the header:

- `sf_swap_acquire()` runs once at the start of every RT block. RT takes `pending` only when
  `retired` is empty. Otherwise it keeps `current` for one more block.
- RT never blocks and never frees.
- `sf_swap_publish()` returns an object that was in the mailbox but never taken by RT. Control
  may free it at once.
- `sf_swap_reclaim()` returns the object RT has finished with, for control to free.
- `sf_swap_drain()` frees every slot, only after RT has stopped for good.

Atomic operations and memory orderings are left to the exercise (`docs/exercises/02-swap.md`).

## Consequences

- At most three objects are alive: current, pending, retired. Memory is bounded.
- A new snapshot can be delayed by one or more blocks if control has not reclaimed yet. How
  often control calls `reclaim` is **not decided** (Milestone 3).
- Fast slider moves collapse: only the newest pending snapshot reaches RT.
- `drain` depends on "RT has stopped". Milestone 3 must guarantee this with a
  `pw_loop_invoke` barrier in the shutdown order (mentor M4).
- `sf_chain` does not call `sf_swap` yet; wiring is Milestone 3.
- Tests: `test_swap`, including a 200k-object two-thread stress run under ASan and TSan.

## Alternatives considered

| Alternative | Why not |
|-------------|---------|
| Epoch scheme / retired list (original proposal) | Replaced on mentor advice (C2). The review record gives the decision, not a full comparison. Our reading: more state to get right, and a list that grows needs a bound. |
| Mutex around the params pointer | RT could block. |
| RT frees the old object | `free` is not RT-safe. |
