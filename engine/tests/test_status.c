/* SPDX-License-Identifier: MIT */
#include <string.h>

#include "sf_test.h"
#include "sonicflow/sf_types.h"

static void test_every_status_has_a_name(void)
{
    const sf_status all[] = {SF_OK, SF_ERR_ARG, SF_ERR_NOMEM, SF_ERR_STATE,
                             SF_ERR_NOT_IMPLEMENTED};
    for (size_t i = 0; i < sizeof all / sizeof all[0]; ++i) {
        const char *s = sf_status_str(all[i]);
        SF_CHECK(s != NULL);
        SF_CHECK(strcmp(s, "unknown status") != 0);
    }
    SF_CHECK(strcmp(sf_status_str((sf_status)42), "unknown status") == 0);
}

int main(void)
{
    SF_RUN(test_every_status_has_a_name);
    return SF_TEST_RESULT();
}
