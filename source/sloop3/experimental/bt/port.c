/* SPDX-License-Identifier: GPL-3.0-only
 * Experimental SLOOP 3.4.4 A2DP source adapter.
 * Not qualified for installation on real hardware.
 */
#include <stdint.h>
#include "port.h"
#include "retry.h"
#include "coexist.h"
#include "../../core/gb.h"
#include "../../hal/fm1/flash.h"
#include "../../hal/fm1/irq.h"
#include "../../hal/fm1/board.h"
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
#define BTA_MEMS S3_BT_REMEMBERED
/* Conservative initial headset volume; actual acoustic level varies by sink. */
#define BA_VOLUME 32u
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
#define BTI_RADIO_HOLD(on) irq_tick_hold(on)
#define FM1_RF_TABLES_RAM __attribute__((section(".xtext"),noinline))
#include "bt_inq.c"
FM1_RF_TABLES_RAM static int port_trims(struct ble_rf_trims *t)
{
    /* Same board constants and measured-at-start calibration as fm1-base. */
    static const struct ble_rf_trims defaults={{0x0B,0x0B},{1,7,4,7,11,1,7},{0},{0}};
    *t=defaults;
    /* (3.17.8) the radio's tables in RAM while it starts: the link's queue, which nothing uses before the radio is up */
    _Static_assert(sizeof bp_mq.d>=sizeof *fm1_rft,"the queue holds the tables");
    fm1_rft=(struct fm1_rf_tables *)(void *)bp_mq.d;
    fm1_rft_load(); fm1_rft_load_vga();
    fm1_rf_cal_on=1;
    return 1;
}
void s3_bt_init(void)
{
    fm1_time_init();
#if FLOOP_BT
    irq_off();
    memset(bti_ring,0,sizeof bti_ring);
    bti_attach();
    irq_on();
#endif
}
#if FLOOP_BT
static s3_bt_retry retry;
static uint8_t was_streaming, scan_pending;
static void update_ms(void)
{
    /* irq_ticks wraps at 32 bits; accumulate elapsed ticks, not the quotient. */
    static uint32_t last, remainder;
    uint32_t now=irq_ticks(), delta=now-last;
    last=now;
    fm1_ms+=delta/4u;
    remainder+=delta%4u;
    fm1_ms+=remainder/4u; remainder%=4u;
}
static void scan_start(void)
{
    scan_pending=0;
    int restart=!bti_st.rf_up && cpu1_running();
    if(restart)cpu1_stop();
    bta_scan(1);
    /* (3.17.12) the supplies settle after the calibration before both cores render again (one start in eleven restarted here) */
    if(restart){time_wait_us(50000u);(void)cpu1_start();}
}
void s3_bt_scan(void){
    update_ms();
    if(scan_pending || bta_state()==BTA_S_SCANNING)return;
    s3_retry_cancel(&retry); was_streaming=0;
    if(bp.stopping && bti_busy()){scan_pending=1;return;}
    bta_start(BTA_MAN);
    /* Finish the disconnect handshake before beginning a fresh inquiry. */
    if(bti_busy()){scan_pending=1;return;}
    scan_start();
}
FM1_RF_TABLES_RAM void s3_bt_stop(void){
    update_ms();s3_retry_cancel(&retry);was_streaming=scan_pending=0;
    ba.rejoin=0;
    if(bta.mode!=BTA_OFF)bta_stop();
}
int s3_bt_idle(void) { return bta.mode==BTA_OFF && !bti_busy() && !scan_pending; }
/* R4: active audio can coexist with USB. Defer bus reset/enumeration while
 * the radio is in inquiry, paging, negotiation or detach. */
int s3_bt_usb_ready(void)
{
    /* bp.stopping is retained after a completed detach until the next page. */
    int busy = bti_busy();
    return s3_coexist_usb_allowed(scan_pending, busy, bta_state()==BTA_S_STREAMING, busy && bp.stopping);
}
const char *s3_bt_status(void){
    if(scan_pending)return "WAIT SCAN";
    switch(bta_state()){
    case BTA_S_OFF:return "OFF";
    case BTA_S_SCANNING:return "SCANNING";
    case BTA_S_FOUND:return "FOUND";
    case BTA_S_NONE:return "NO DEVICE";
    case BTA_S_PAGING:return "CONNECTING";
    case BTA_S_LINKED:return "LINKED";
    case BTA_S_SETUP:return "PAIRING";
    case BTA_S_STREAMING:return "STREAMING";
    case BTA_S_REFUSED:return bta_gave_up()?"TIMEOUT":"REFUSED";
    case BTA_S_FAILED:return retry.active?"RETRY WAIT":"FAILED";
    default:return "READY";
    }
}
uint32_t s3_bt_devices(void){return bta_rows();}
const char *s3_bt_name(uint32_t i){
    int r=bta_row(i);
    return r>=0?bta.mem[r].name:r>-1-(int)BTA_DEVS?bta_dev_name((uint32_t)(-1-r)):"";
}
FM1_RF_TABLES_RAM void s3_bt_pick(uint32_t i){
    update_ms();
    if(i>=bta_rows() || scan_pending || (bp.stopping && bti_busy()))return;
    uint32_t state=bta_state();
    if(state>=BTA_S_PAGING && state<=BTA_S_STREAMING)return;
    s3_retry_cancel(&retry);was_streaming=0;
    if(bta.mode==BTA_OFF)bta_start(BTA_MAN);
    bta_pick_row(i);
}
void s3_bt_poll(int allow_reconnect)
{
    update_ms();
    /* Continue polling during the 300 ms LMP detach after OFF. */
    if(bta.mode==BTA_OFF || scan_pending){
        if(bti_busy())bti_poll();
        if(scan_pending && !bti_busy() && allow_reconnect){
            if(bta.mode==BTA_OFF)bta_start(BTA_MAN);
            scan_start();
        }
        return;
    }
    bti_poll();
    uint32_t state=bta_state();
    if(state==BTA_S_STREAMING){
        was_streaming=1;s3_retry_cancel(&retry);return;
    }
    if(ba.rejoin && !bti_busy()){
        if(allow_reconnect && bta_rejoin()){
            s3_retry_begin(&retry,fm1_ms);
            retry.attempts=1;
        }
        return;
    }
    if(was_streaming && state==BTA_S_FAILED && !bti_busy()){
        was_streaming=0;s3_retry_begin(&retry,fm1_ms);
    }
    if(state==BTA_S_FAILED && bta.nmem &&
       s3_retry_due(&retry,fm1_ms,allow_reconnect && !bti_busy())){
        (void)bta_page(bta.mem[0].addr);
    }
}
int s3_bt_feed(const int32_t *pcm,uint32_t n)
{
    if(bta.mode==BTA_OFF){(void)bt_audio_feed(0,0);return 0;}
    int32_t q[64];
    int on=0;
    while(n){
        uint32_t k=n>32?32:n;
        for(uint32_t i=0;i<2*k;i++)q[i]=(pcm[i]+128)>>8;
        on=bt_audio_feed(q,k);
        if(!on)break;
        pcm+=2*k;n-=k;
    }
    return on;
}
#endif

/* Share the calibrated RF startup with A2DP. Never restart it under a stream. */
int floop_rf_start(void) {
    int restart=!bti_st.rf_up && cpu1_running();
    if(restart) cpu1_stop();
    int ok=bti_radio_up();
    if(restart && cpu1_start()!=0) return 0;
    return ok;
}
void floop_rand(uint8_t *p,uint8_t n) {
    while(n) {
        uint32_t r=fm1_ble_rng32();
        for(unsigned j=0;j<4 && n;j++,r>>=8,n--) *p++=(uint8_t)r;
    }
}

#if FLOOP_BT
/* (3.17.7) a look from outside (fw/main.c ED_COMPANION): the radio's counters, then the start-up's last access, which a
 * restart keeps */
FM1_RF_TABLES_RAM uint32_t s3_bt_dump(uint8_t *o)
{
    memcpy(o,&bti_st,sizeof bti_st); o+=sizeof bti_st;
    memcpy(o,&fm1_ble_rf_stat,sizeof fm1_ble_rf_stat); o+=sizeof fm1_ble_rf_stat;
    memcpy(o,(const void *)&fm1_ble_bc,sizeof fm1_ble_bc); o+=sizeof fm1_ble_bc;
    o[0]=bti.nseen; o[1]=(uint8_t)bta.n; o[2]=bti.mode;
    return sizeof bti_st+sizeof fm1_ble_rf_stat+sizeof fm1_ble_bc+3u;
}
#endif
