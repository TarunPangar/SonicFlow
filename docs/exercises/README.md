# Your exercises for Milestone 2

You write three modules. Headers, tests and the build are ready. The `.c` files only hold
stubs that return "not implemented", so their tests fail now. They should be green when you finish.

| # | File you write | Guide | Tests | Roughly |
|---|----------------|-------|-------|---------|
| 1 | `engine/src/core/sf_spsc_ring.c` | [01-spsc-ring.md](01-spsc-ring.md) | `test_spsc_ring` | 40 lines |
| 2 | `engine/src/core/sf_swap.c` | [02-swap.md](02-swap.md) | `test_swap` | 40 lines |
| 3 | `engine/src/dsp/sf_biquad.c` | [03-biquad.md](03-biquad.md) | `test_biquad`, then `test_chain` | 80 lines |

Order: 3 unblocks the DSP chain, so do it first if you want to hear something sooner.
1 and 2 are the real-time core and matter most for your kernel goal.

## Loop

```bash
cmake --preset debug && cmake --build --preset debug
ctest --preset debug -L exercise          # only your tests
ctest --preset debug -L needs-biquad      # the DSP chain, green once your biquad works
ctest --preset debug -R biquad -V         # one test, with output
cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan -L exercise
cmake --preset asan && cmake --build --preset asan && ctest --preset asan -L exercise
```

Engine code builds with `-Wconversion -Wsign-conversion -Wdouble-promotion -Werror`. Every
implicit int/float conversion must be explicit. That is on purpose.

## When you're done with one

Tell me in the thread. I'll ask the mentor agent to review it with you and then run the
strict reviewer agent. Don't change the headers or tests to make a test pass. If you think
a test is wrong, say so: it might be.

Rules for all three: no `malloc`, no locks, no syscalls, no `printf` in push/pop/acquire/process.
The tests check the allocation part.
