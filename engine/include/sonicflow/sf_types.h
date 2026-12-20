/* SPDX-License-Identifier: MIT */
/*
 * sf_types.h - Basic types shared by the SonicFlow engine and its users.
 *
 * Public header: plain C, no atomics, safe to include from C++20.
 */
#ifndef SONICFLOW_SF_TYPES_H
#define SONICFLOW_SF_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

/** Return code of every engine call that can fail. */
typedef enum sf_status {
    SF_OK = 0,
    SF_ERR_ARG = -1,             /**< Invalid argument (NULL, out of range, NaN/Inf). */
    SF_ERR_NOMEM = -2,           /**< Allocation failed. */
    SF_ERR_STATE = -3,           /**< Call not valid in the current state. */
    SF_ERR_NOT_IMPLEMENTED = -4, /**< Function body not written yet. */
} sf_status;

enum {
    SF_MAX_CHANNELS = 2, /**< Stereo only for now. */
};

/** Short, static, human-readable name of a status code. Never returns NULL. */
const char *sf_status_str(sf_status status);

#ifdef __cplusplus
}
#endif

#endif /* SONICFLOW_SF_TYPES_H */
