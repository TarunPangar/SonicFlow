# Exercise 1: lock-free SPSC ring

**Spec:** `engine/src/core/sf_spsc_ring.h`. **Kernel parallel:** `kfifo` (`lib/kfifo.c`),
and every ISR → task queue you have written on a dsPIC or under FreeRTOS.

## What it is for

The RT audio thread produces meter frames (peak, RMS) every block. The GUI thread reads
them at 60 Hz. RT can never wait for the GUI, so a mutex is not an option: if the GUI thread
holds the lock and gets preempted, RT misses its deadline and you hear a dropout.

## Think about these before you write code

1. `head` and `tail` never wrap at `capacity`. They run free and wrap at `SIZE_MAX + 1`.
   - Why is `head - tail` still the right count after `head` wraps past zero and `tail` hasn't?
   - Why does this let you use all `capacity` slots, while the "head == tail means empty" style
     with wrapped indices wastes one?
   - Why does this need `capacity` to be a power of two? (Hint: what is `SIZE_MAX + 1` mod 6?)
2. Each side reads its own index and the other side's index.
   - Which loads can be `memory_order_relaxed`, and which must be `acquire`?
   - Which store must be `release`, and what bug appears if it is relaxed? Describe the exact
     interleaving where the consumer reads a slot before the producer's `memcpy` is visible.
   - x86 is TSO: a relaxed version will probably pass on your laptop. Would it on an ARM
     Cortex-A (TDA4, BeagleBone)? Why?
3. `head` and `tail` are on separate cache lines (`_Alignas(64)`). What happens to
   performance if you remove that, and what is the name for it?
4. `init` must reject `elem_size * capacity` overflow. Write the check without overflowing.

## Done when

- `ctest --preset debug -R spsc` passes.
- `ctest --preset tsan -R spsc` passes with no ThreadSanitizer report.
- You can answer question 2 out loud. That is a common interview question for kernel roles.

Stretch (optional): each side keeps a cached copy of the other side's index and only reloads
the atomic when the cache says full/empty. Measure push+pop throughput before and after.
