/* SPDX-License-Identifier: GPL-3.0-only
 * Experimental SLOOP 3.4.4 A2DP source adapter.
 * Not qualified for installation on real hardware.
 */
#include <stdint.h>
#include "port.h"
#include "../../core/gb.h"
#include "../../hal/fm1/flash.h"
#include "../../hal/fm1/irq.h"
#include "../../hal/fm1/cpu1.h"
#define FM1_IRQ_DEFS 0
#define FELUCCA_BT_AUDIO 1
#define FELUCCA_FLASH 1
#define FELUCCA_BT_AFH 1
#define FELUCCA_BLE 0
#define FELUCCA_CDC 0
#define FELUCCA_BT_DIAG 0
#define FELUCCA_DUAL 0
#define BTI_RING 12u
#define HALF_FRAMES 256u
#define str_len strlen
#define IN_POOL
#define BP_MQ_ATTR
#define SY_TPS_Q8 (24000000u * 256u / 44100u)
#define RING_PUBLISH() __asm__ volatile("csync" ::: "memory")
#include "ble_util.h"
#include "ble_vm.h"
static uint32_t fm1_ms;
static int flash_ok;
static int st_read(uint32_t o,uint8_t *d,uint32_t n) { return flash_read(o,d,n); }
static void str_cpy(char *d,const char*s,uint32_t n) { if(n){while(--n && *s)*d++=*s++; *d=0;} }
static void con_putc(char c){(void)c;}
static void con_puts(const char*s){(void)s;}
static void con_hex(uint32_t v,uint32_t n){(void)v;(void)n;}
static void con_dec(uint32_t v){(void)v;}
#include "bt_audio.h"
static int port_trims(struct ble_rf_trims *t);
#define BTI_RADIO_TRIMS port_trims
#include "bt_inq.c"
static int port_trims(struct ble_rf_trims *t)
{
    /* Same board constants and measured-at-start calibration as fm1-base. */
    static const struct ble_rf_trims defaults={{0x0B,0x0B},{1,7,4,7,11,1,7},{0},{0}};
    *t=defaults;
    fm1_rf_cal_on=1;
    return 1;
}
void s3_bt_init(void)
{
    fm1_time_init();
    irq_off();
    memset(bti_ring,0,sizeof bti_ring);
    bti_attach();
    irq_on();
}
static uint32_t retry_at;
static uint8_t retries;
void s3_bt_scan(void){
    fm1_ms=irq_ticks()/4;
    retries=0;bta_start(BTA_MAN);
    /* The upstream radio bring-up can interfere with core 1.
       Pause its polled worker during the first calibration. */
    int restart=!bti_st.rf_up && cpu1_running();
    if(restart)cpu1_stop();
    bta_scan(1);
    if(restart)(void)cpu1_start();
}
void s3_bt_stop(void){retries=0;bta_stop();}
const char *s3_bt_status(void){
    switch(bta_state()){
    case BTA_S_OFF:return "OFF";
    case BTA_S_SCANNING:return "SCANNING";
    case BTA_S_FOUND:return "FOUND";
    case BTA_S_NONE:return "NO DEVICE";
    case BTA_S_PAGING:return "CONNECTING";
    case BTA_S_LINKED:return "LINKED";
    case BTA_S_SETUP:return "PAIRING";
    case BTA_S_STREAMING:return "STREAMING";
    case BTA_S_REFUSED:return "REFUSED";
    case BTA_S_FAILED:return "FAILED";
    default:return "READY";
    }
}
uint32_t s3_bt_devices(void){return bta.n;}
const char *s3_bt_name(uint32_t i){return i<bta.n?bta_dev_name(i):"";}
void s3_bt_pick(uint32_t i){if(i<bta.n){fm1_ms=irq_ticks()/4;retries=0;bta_pick(i);}}
void s3_bt_poll(void)
{
    fm1_ms=irq_ticks()/4;
    if(bta.mode==BTA_OFF)return;
    bti_poll();
    if(bta_rejoin()){retries=1;retry_at=fm1_ms;}
    if(bta_state()==BTA_S_STREAMING) retries=0;
    if(retries && bta_state()==BTA_S_FAILED && fm1_ms-retry_at>=4000u){
        if(retries>=5 || !bta.nmem) retries=0;
        else {++retries;retry_at=fm1_ms;(void)bta_page(bta.mem[0].addr);}
    }
}
int s3_bt_feed(const int32_t *pcm,uint32_t n)
{
    if(bta.mode==BTA_OFF)return 0;
    int32_t q[64];
    int on=0;
    while(n){
        uint32_t k=n>32?32:n;
        for(uint32_t i=0;i<2*k;i++)q[i]=pcm[i]>>8;
        on=bt_audio_feed(q,k);
        if(!on)break;
        pcm+=2*k;n-=k;
    }
    return on;
}
