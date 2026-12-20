/* SPDX-License-Identifier: MIT */
#include "sonicflow/sf_types.h"

const char *sf_status_str(sf_status status)
{
    switch (status) {
    case SF_OK:
        return "ok";
    case SF_ERR_ARG:
        return "invalid argument";
    case SF_ERR_NOMEM:
        return "out of memory";
    case SF_ERR_STATE:
        return "invalid state";
    case SF_ERR_NOT_IMPLEMENTED:
        return "not implemented";
    }
    return "unknown status";
}
