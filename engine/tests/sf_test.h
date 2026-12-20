/* SPDX-License-Identifier: MIT */
/* sf_test.h - Tiny test helpers. No dependency, works with CTest (exit code != 0 = fail). */
#ifndef SONICFLOW_SF_TEST_H
#define SONICFLOW_SF_TEST_H

#include <math.h>
#include <stdio.h>

static int sf_test_failures;

#define SF_CHECK(cond)                                                                     \
    do {                                                                                   \
        if (!(cond)) {                                                                     \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);       \
            sf_test_failures++;                                                            \
        }                                                                                  \
    } while (0)

#define SF_CHECK_NEAR(a, b, tol)                                                           \
    do {                                                                                   \
        const double sf_a_ = (double)(a), sf_b_ = (double)(b);                             \
        if (!(fabs(sf_a_ - sf_b_) <= (double)(tol))) {                                     \
            fprintf(stderr, "%s:%d: CHECK_NEAR failed: %s = %.9g, %s = %.9g, tol %.3g\n",  \
                    __FILE__, __LINE__, #a, sf_a_, #b, sf_b_, (double)(tol));              \
            sf_test_failures++;                                                            \
        }                                                                                  \
    } while (0)

#define SF_RUN(fn)                                                                         \
    do {                                                                                   \
        const int sf_before_ = sf_test_failures;                                           \
        fn();                                                                              \
        fprintf(stderr, "%s %s\n", sf_test_failures == sf_before_ ? "[ OK ]" : "[FAIL]",   \
                #fn);                                                                      \
    } while (0)

#define SF_TEST_RESULT() (sf_test_failures == 0 ? 0 : 1)

#endif /* SONICFLOW_SF_TEST_H */
