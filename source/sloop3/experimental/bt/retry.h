/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#define S3_BT_RETRY_GAP 4000u
#define S3_BT_RETRY_MAX 5u
typedef struct {
    uint32_t since;
    uint8_t active, attempts;
} s3_bt_retry;
static inline void s3_retry_cancel(s3_bt_retry *r)
{
    r->active = r->attempts = 0;
}
static inline void s3_retry_begin(s3_bt_retry *r, uint32_t now)
{
    r->active = 1; r->attempts = 0; r->since = now;
}
/* Called only after a failed attempt or loss, never while a page is active. */
static inline int s3_retry_due(s3_bt_retry *r, uint32_t now, int idle)
{
    if (!r->active || !idle || (uint32_t)(now-r->since) < S3_BT_RETRY_GAP)
        return 0;
    if (r->attempts >= S3_BT_RETRY_MAX) { s3_retry_cancel(r); return 0; }
    r->attempts++; r->since = now;
    return 1;
}
