/*
 * Unit tests for the generated EDID
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "hw/display/edid.h"

/* Refresh rate (Hz) of the preferred mode: the first detailed timing. */
static double preferred_refresh(const uint8_t *edid)
{
    const uint8_t *dtd = edid + 54;
    uint32_t clock = (dtd[0] | dtd[1] << 8) * 10000;
    uint32_t htotal = (dtd[2] | (dtd[4] & 0xf0) << 4) +
                      (dtd[3] | (dtd[4] & 0x0f) << 8);
    uint32_t vtotal = (dtd[5] | (dtd[7] & 0xf0) << 4) +
                      (dtd[6] | (dtd[7] & 0x0f) << 8);

    g_assert_cmpuint(clock, >, 0);
    return (double)clock / (htotal * vtotal);
}

/*
 * A display front end that does not name a refresh rate gets a 60 Hz monitor:
 * that is what such front ends show the picture on.
 */
static void test_default_refresh(void)
{
    uint8_t edid[1024] = {};
    qemu_edid_info info = {};

    qemu_edid_generate(edid, sizeof(edid), &info);
    g_assert_cmpfloat_with_epsilon(preferred_refresh(edid), 60.0, 0.5);
}

static void test_requested_refresh(void)
{
    uint8_t edid[1024] = {};
    qemu_edid_info info = { .refresh_rate = 120000 };

    qemu_edid_generate(edid, sizeof(edid), &info);
    g_assert_cmpfloat_with_epsilon(preferred_refresh(edid), 120.0, 0.5);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/edid/default-refresh", test_default_refresh);
    g_test_add_func("/edid/requested-refresh", test_requested_refresh);
    return g_test_run();
}
