/* SPDX-License-Identifier: MIT */
/*
 * sf_rt_guard.h - Prove RT code does not allocate.
 *
 * Test binaries link with -Wl,--wrap=malloc (and free/calloc/realloc). Every call goes
 * through our wrapper first. Between sf_rt_guard_enter() and sf_rt_guard_leave() on the
 * same thread, each call counts as a violation.
 *
 * Limits: only catches malloc/free/calloc/realloc called from objects in the static link
 * (our code). It does not see posix_memalign/aligned_alloc, allocations inside shared
 * libraries, locks or syscalls. Use it as a tripwire, not as proof of RT safety.
 */
#ifndef SONICFLOW_SF_RT_GUARD_H
#define SONICFLOW_SF_RT_GUARD_H

void sf_rt_guard_enter(void);
void sf_rt_guard_leave(void);
unsigned sf_rt_guard_violations(void);
void sf_rt_guard_reset(void);

#endif
