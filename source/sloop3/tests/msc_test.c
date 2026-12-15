/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
static volatile uint32_t host_ms;
static void (*host_yield_audio)(void);
static struct {unsigned want,on;} uh={1,1};
static uint8_t uh_cfg[]={9,2,32,0,1,1,0,128,50, 9,4,0,0,2,8,6,80,0, 7,5,129,2,64,0,0, 7,5,2,2,64,0,0};
static uint8_t uh_rx[68],ep1tx[64];
enum {S_FADDR,S_INDEX,S_TXMAXP,S_TXCSR1,S_TXCSR2,S_TXTYPE,S_TXINTERVAL,
      S_RXMAXP,S_RXCSR1,S_RXCSR2,S_RXTYPE,S_RXINTERVAL,S_RXCOUNT1,S_RXCOUNT2};
static unsigned count,left,op,bad,services,packets;
static int uh_ctl(int a,int b,int c,int d,int e,int f,void *g,int h){return a==1 && !b && c==9 && d==1 && !e && !f && !g && h==64?0:-1;}
static void fm1_usb_ep_txbuf(unsigned i,uint8_t*p){assert(i==1 && p==ep1tx);}
static void fm1_usb_ep_rxbuf(unsigned i,uint8_t*p){assert(i==1 && p==uh_rx);}
static void fm1_usb_ep_enable(int mask){assert(mask==2);}
static void uh_wait(uint32_t t){host_ms+=t;}
static void service(void){services++;}
static void fm1_wdt_feed(void){host_ms++;if(host_yield_audio)host_yield_audio();}
static void fm1_usb_ep_send(int ep,uint8_t *p,int n){
    assert(ep==1 && n==31 && !memcmp(p,"USBC",4) && p[12]==128);
    op=p[15];left=p[8]+256*p[9];
    assert((op==37 && left==8) || (op==40 && left==512 && p[23]==1));
    packets=0;
}
static void sie_wr(int r,unsigned v){
    if(r!=S_RXCSR1 || v!=32)return;
    memset(uh_rx,0,sizeof uh_rx);
    if(left){
        count=left>64?64:left;
        if(op==37) uh_rx[6]=2;
        else memset(uh_rx,++packets,count);
        left-=count;
    }else{
        count=13;memcpy(uh_rx,"USBS",4);uh_rx[4]=ep1tx[4]+(bad==1);
        if(bad==2)uh_rx[12]=1;
    }
}
static unsigned sie_rd(int r){return r==S_RXCSR1?bad==3?0:1:r==S_RXCOUNT1?count:0;}
#include "../hal/fm1/msc.inc"
int main(void){
    uint8_t dst[512]={0};
    uh_cfg[14]=1;disk_probe(1,64,sizeof uh_cfg);assert(!s3_disk_ready());
    uh_cfg[14]=8;disk_probe(1,64,sizeof uh_cfg-1);assert(!s3_disk_ready());
    disk_probe(1,64,sizeof uh_cfg);assert(s3_disk_ready());
    assert(s3_disk_read(0,dst,service) && services>=12 && dst[0]==1 && dst[511]==8);
    assert(s3_disk_read(0x12345678,dst,service) && ep1tx[17]==0x12 && ep1tx[20]==0x78);
    for(bad=1;bad<=3;bad++){
        disk_probe(1,64,sizeof uh_cfg);
        assert(!s3_disk_read(5,dst,service) && !s3_disk_ready() && !host_yield_audio);
    }
    puts("MSC: descriptors, READ CAPACITY, READ(10), CSW, timeout and audio servicing OK");
}
