/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "../source/sloop3/experimental/bt/coexist.h"

int main(void)
{
    assert(s3_coexist_usb_allowed(0, 0, 0, 0)); /* radio off/idle */
    assert(s3_coexist_usb_allowed(0, 1, 1, 0)); /* stable stream */
    assert(!s3_coexist_usb_allowed(0, 1, 0, 0)); /* inquiry or negotiation */
    assert(!s3_coexist_usb_allowed(1, 0, 0, 0)); /* queued scan */
    assert(!s3_coexist_usb_allowed(0, 1, 1, 1)); /* detaching stream */
    assert(!s3_coexist_usb_allowed(0, 0, 0, 1)); /* unfinished detach */
    uint32_t last = 0;
    for (uint32_t i = 0; i < 4000; ++i)
        assert(s3_coexist_poll_due(i, &last) == (i != 0 && i % 4 == 0));
    last = UINT32_MAX - 1u;
    assert(!s3_coexist_poll_due(1u, &last)); /* three ticks across wrap */
    assert(s3_coexist_poll_due(2u, &last));  /* four ticks across wrap */
    assert(!s3_coexist_poll_due(2u, &last));
    assert(s3_coexist_poll_due(2000u, &last)); /* no catch-up loop after delay */
    assert(!s3_coexist_poll_due(2000u, &last));
    puts("PASS: USB/BT coexistence gate, 1 ms cadence, tick wrap and delayed poll");
}
