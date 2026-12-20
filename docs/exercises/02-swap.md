# Exercise 2: RCU-like state swap

**Spec:** `engine/src/core/sf_swap.h`. **Kernel parallel:** RCU.
`sf_swap_publish` ≈ `rcu_assign_pointer`, "retired slot" ≈ `call_rcu` queue,
RT taking a new object at the start of the next block ≈ a grace period ending.

## What it is for

The user moves an EQ slider. The control thread designs new coefficients into a fresh
`sf_chain_params` (malloc is fine there) and publishes it. RT switches at the next block
boundary. The old object must be freed, but not by RT (free can take a lock inside glibc),
and not while RT may still read it.

## Think about these before you write code

1. `publish` uses one atomic operation on `pending`. Which one, and why does it make "publish
   twice before RT takes it" safe without any extra flag?
2. `acquire` must take `pending` only when `retired` is empty. Why? What goes wrong if RT
   overwrites a non-empty `retired`? (Count how many objects can leak or be freed twice.)
3. Memory ordering:
   - The control thread fills every field of the new object, then publishes. RT must see the
     fully built object. Which ordering on the publish side, and which on RT's load of
     `pending`?
   - RT stores the old pointer into `retired`. Control takes it and frees it. What ordering
     makes sure RT's last reads of the old object happen before control's `free`?
4. Why can `current` be a plain pointer, not atomic?
5. `drain` runs after RT has stopped. Why is "after RT stopped" enough here, and what in
   Milestone 3 will guarantee it (hint: mentor review M4, `pw_loop_invoke`)?

## Done when

- `ctest --preset debug -R swap`, `--preset tsan` and `--preset asan` all pass. The stress
  test frees 200k objects while RT reads; asan catches any use-after-free, tsan any race.
- You can explain the full lifetime of one object from `malloc` to `free`, naming the thread
  and the memory ordering at each step.
