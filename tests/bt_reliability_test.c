/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../source/sloop3/experimental/bt/retry.h"
#include "../source/fm1-base/bt/br/bt_avdtp.c"
int main(void)
{
    uint8_t cap[]={0xff,0xff,2,53}, conf[4];
    assert(bv_sbc_source_choose(cap,conf));
    assert(conf[0]==0x21 && conf[1]==0x15 && conf[2]==2 && conf[3]==46);
    cap[0]=0x22; /* stereo only: 44.1 kHz */
    assert(bv_sbc_source_choose(cap,conf) && conf[0]==0x22);
    cap[0]=0x12; /* 48 kHz only */
    assert(!bv_sbc_source_choose(cap,conf));
    cap[0]=0x21;cap[1]=0x16; /* SNR only */
    assert(!bv_sbc_source_choose(cap,conf));
    cap[1]=0x15;cap[2]=47; /* minimum above the packet budget */
    assert(!bv_sbc_source_choose(cap,conf));
    cap[2]=2;cap[3]=24;
    assert(bv_sbc_source_choose(cap,conf) && conf[3]==24);
    s3_bt_retry r={0};
    uint32_t now=UINT32_MAX-1999u;
    s3_retry_begin(&r,now);
    assert(!s3_retry_due(&r,now+3999u,1));
    assert(!s3_retry_due(&r,now+4000u,0));
    for(unsigned i=1;i<=S3_BT_RETRY_MAX;i++){
        now+=4000u;
        assert(s3_retry_due(&r,now,1) && r.attempts==i);
        assert(!s3_retry_due(&r,now+3999u,1));
    }
    assert(!s3_retry_due(&r,now+4000u,1) && !r.active);
    s3_retry_begin(&r,now);s3_retry_cancel(&r);
    assert(!s3_retry_due(&r,now+10000u,1));
    puts("PASS: source SBC modes/rate/bitpool, bounded reconnect, idle gate, wraparound and cancellation");
    return 0;
}
