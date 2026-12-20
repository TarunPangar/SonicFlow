/* SPDX-License-Identifier: MIT */
/*
 * sf_fpu.h - Flush denormals to zero for the duration of an RT block.
 *
 * Why: IIR filter state decays toward zero. Once values drop below FLT_MIN they become
 * subnormal, and x86 handles subnormal math in microcode: 10-100x slower. A silent input
 * can then spike CPU and cause xruns.
 *
 * The data thread may run other client code, so we save the control register on entry
 * and restore it on exit (mentor review C4). Never leave it changed.
 *
 * Note: GCC does not model the dependency between MXCSR and float code (no FENV_ACCESS).
 * This is safe while the guarded work is an out-of-line call (sf_chain_process). Do not put
 * inline float math between enter and leave: the compiler may move it across them.
 *
 * Usage, on the RT thread only:
 *     sf_fpu_guard g;
 *     sf_fpu_enter(&g);
 *     ... DSP ...
 *     sf_fpu_leave(&g);
 */
#ifndef SONICFLOW_SF_FPU_H
#define SONICFLOW_SF_FPU_H

#include <stdint.h>

#if defined(__x86_64__) || defined(__i386__)
#include <xmmintrin.h>

/* MXCSR bit 15 = FTZ (flush results to zero), bit 6 = DAZ (treat subnormal inputs as zero). */
#define SF_MXCSR_FTZ 0x8000u
#define SF_MXCSR_DAZ 0x0040u

typedef struct sf_fpu_guard {
    unsigned int saved;
} sf_fpu_guard;

static inline void sf_fpu_enter(sf_fpu_guard *g)
{
    g->saved = _mm_getcsr();
    _mm_setcsr(g->saved | SF_MXCSR_FTZ | SF_MXCSR_DAZ);
}

static inline void sf_fpu_leave(const sf_fpu_guard *g)
{
    _mm_setcsr(g->saved);
}

#elif defined(__aarch64__)

/* FPCR bit 24 = FZ. AArch64 has no separate DAZ: FZ flushes both inputs and outputs. */
#define SF_FPCR_FZ (UINT64_C(1) << 24)

typedef struct sf_fpu_guard {
    uint64_t saved;
} sf_fpu_guard;

static inline void sf_fpu_enter(sf_fpu_guard *g)
{
    uint64_t fpcr;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    g->saved = fpcr;
    fpcr |= SF_FPCR_FZ;
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr));
}

static inline void sf_fpu_leave(const sf_fpu_guard *g)
{
    __asm__ volatile("msr fpcr, %0" : : "r"(g->saved));
}

#else
#error "sf_fpu.h: add denormal control for this architecture"
#endif

#endif /* SONICFLOW_SF_FPU_H */
