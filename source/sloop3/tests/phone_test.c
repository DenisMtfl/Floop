/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../../fm1-base/wifi/wifi_ip.c"
#define WA_IP 0xc0a80401u
static struct {
    struct wifi_ip ip;
    struct {
        uint32_t remote,port,seq,ack,at,start,tail,seen,end;
        int phase;
        unsigned left,started;
        uint8_t pending[512],mac[6],method[10];
    } tcp;
} wa;
#define tcp_session wa.tcp
static uint8_t response[1024],stored[512];
static unsigned used,tx,count,now;
static int state=2;
static uint32_t own_ms(void){return now;}
static void own_rand(uint8_t *m,uint8_t n){memset(m,23,n);}
static uint8_t *own_frame(void){return response;}
static void wa_send(unsigned n){assert(n<=sizeof response);tx=n;count++;}
static int phone_state(void){return state;}
static int phone_data(const uint8_t *p,unsigned n,int begin){
    assert(begin==(used==0));
    if(state<0) return -1;
    if(!used && n>3){state=0;n=3;}
    assert(n+used<=sizeof stored);memcpy(stored+used,p,n);used+=n;return n;
}
#include "../fw/phone.h"
static void send_segment(uint32_t seq,uint32_t ack,int flags,const char *s,int corrupt) {
    uint8_t mac[6]={2,1,1,2,2,3},ip[560]={0},*p=ip+20;
    unsigned n=strlen(s);
    assert(n<512);
    ip[0]=69;ip[9]=6;SET32(ip+12,WA_IP+1);SET32(ip+16,WA_IP);SET16(ip+2,40+n);
    SET16(ip+10,ip_chksum(ip,20)); SET16(p,12345);SET16(p+2,80);
    SET32(p+4,seq);SET32(p+8,ack);
    p[12]=80;p[13]=flags;memcpy(p+20,s,n);
    SET16(p+16,tcp_sum(ip,p,20+n)^corrupt);
    phone_rx(mac,ip,40+n);
}
static void open_session(void){
    send_segment(90,0,2,"",0);
    assert(wa.tcp.phase==SYNACK && tx==76 && response[65]==18);
    send_segment(91,wa.tcp.seq+1,16,"",0);assert(wa.tcp.phase==HEADER);
}
int main(void){
    uint8_t mac[6]={2,3,4,5,6,7};
    wifi_ip_ap_init(&wa.ip,mac,WA_IP,own_rand);wa.ip.protect=1;
    open_session();
    send_segment(91,wa.tcp.seq,16,"GET / HTTP/1.1\r\n\r\n",0);
    assert(wa.tcp.phase==PAGE && !memcmp(response+72,page_http,sizeof page_http-1));
    assert(!tcp_sum(response+32,response+52,tx-52) && response[1]==0x42);
    unsigned prev=count;now=400;phone_tick();assert(count==prev+1);
    send_segment(wa.tcp.ack,wa.tcp.end,16,"",0);assert(!wa.tcp.phase);
    open_session();
    send_segment(91,wa.tcp.seq,16,"POST /wav HTTP/1.1\r\n",0);
    unsigned at=wa.tcp.ack;
    send_segment(at,wa.tcp.seq,16,"\r\nabcdef",1);
    send_segment(at+1,wa.tcp.seq,16,"\r\nabcdef",0);
    assert(!used);
    send_segment(at,wa.tcp.seq,16,"\r\nabcdef",0);
    assert(used==3 && wa.tcp.phase==DRAIN && !BE16(response+66));
    state=2;phone_tick();assert(used==6 && !memcmp(stored,"abcdef",6));
    send_segment(at,wa.tcp.seq,16,"\r\nabcdef",0);assert(used==6);
    state=0;send_segment(wa.tcp.ack,wa.tcp.seq,16,"g",0);
    state=1;phone_tick();assert(wa.tcp.phase==GOOD && used==7);
    open_session();used=0;state=-1;
    send_segment(91,wa.tcp.seq,16,"POST /wav HTTP/1.1\r\n\r\nabc",0);
    assert(wa.tcp.phase==BAD && !used);
    puts("Phone HTTP: checksums, ordering, retransmission, busy flash, completion and local arming OK");
}
