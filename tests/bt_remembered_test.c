/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../source/sloop3/experimental/bt/port.h"
#define BTA_MEMS S3_BT_REMEMBERED
#include "../source/fm1-base/bt/br/bt_audio.h"
#define ble_eq(a,b,n) (!memcmp((a),(b),(n)))
#define ble_cpy(a,b,n) memcpy((a),(b),(n))
static void str_cpy(char *d, const char *s, uint32_t n)
{
    if(n){while(--n && *s)*d++=*s++;*d=0;}
}
#include "../source/fm1-base/bt/br/bta_mem.c"

int main(void)
{
    static const uint8_t a[6]={1},b[6]={2},c[6]={3};
    uint8_t key[16]; memset(key,0x45,sizeof key);
    assert(BTA_MEMS==2);
    assert(bta_rows()==0);
    bta_remember(a,"FIRST");
    bta.mem[0].bonded=1;
    memcpy(bta.mem[0].lk,key,16);
    bta_remember(b,"SECOND");
    assert(bta.nmem==2 && bta_mem_of(a)->bonded);
    assert(!memcmp(bta.mem[0].addr,b,6));
    bta_remember(a,"FIRST");
    assert(!memcmp(bta.mem[0].addr,a,6) && !memcmp(bta.mem[0].lk,key,16));
    bta_remember(c,"THIRD");
    assert(bta.nmem==2 && !bta_mem_of(b));
    assert(!memcmp(bta.mem[0].addr,c,6) && bta_mem_of(a)->bonded);
    assert(!memcmp(bta_mem_of(a)->lk,key,16));
    assert(bta_rows()==2 && bta_row(0)==0 && bta_row(1)==1);
    assert(bta_next());bta_settle(1);
    assert(!memcmp(bta.mem[0].addr,a,6));
    bta_forget(0);
    assert(bta.nmem==1 && !bta_mem_of(a) && bta_mem_of(c));
    puts("PASS: two remembered headsets, most recent first, oldest evicted, retained link key");
    return 0;
}
