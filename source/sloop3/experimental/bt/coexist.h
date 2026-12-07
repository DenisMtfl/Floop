/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

/* Bus role transitions/enumeration share the main loop with radio setup.
 * A stable stream (busy but streaming) may coexist; detach wins over it. */
static inline int s3_coexist_usb_allowed(int pending, int busy, int streaming, int stopping)
{
    return !pending && !stopping && (!busy || streaming);
}

/* TIMER5 is 4 kHz; service an existing link at most once per millisecond.
 * Unsigned subtraction deliberately handles tick wraparound. */
static inline int s3_tick_due(uint32_t now, uint32_t *last, uint32_t interval)
{
    if ((uint32_t)(now - *last) < interval) return 0;
    *last = now;
    return 1;
}

static inline int s3_coexist_poll_due(uint32_t now, uint32_t *last)
{
    return s3_tick_due(now, last, 4u);
}
