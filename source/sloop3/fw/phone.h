/* SPDX-License-Identifier: GPL-3.0-only
 * One local HTTP connection, one receive window, no outbound connections.
 * Leave retransmission of missing or out-of-order request data to the phone.
 * A POST is only accepted after a physical action on the FM-1. */
#pragma once
#define T tcp_session
#define BE16 wip_read_u16_be
#define BE32 wip_read_u32_be
#define SET16 wip_write_u16_be
#define SET32 wip_write_u32_be
enum { CLOSED, SYNACK, HEADER, BODY, DRAIN, PAGE, GOOD, BAD };
static const char page_http[]=
"HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n"
"<meta name=viewport content='width=device-width,initial-scale=1'><style>body{background:#17191c;color:white;font:18px system-ui;margin:9%}button{background:#ff8748;padding:14px;border:0;border-radius:12px}</style>"
"<h1>Floop</h1>Choose USR with K2. Turn K3 right to arm.<p>16-bit WAV, up to 162816 frames.<p><input type=file id=f accept=.wav><p><button id=b>Send sample</button><p id=m>"
"<script>b.onclick=async()=>{let x=f.files[0];if(!x||x.size>1048576)return m.innerText='Check file';b.disabled=true;m.innerText='Sending...';try{m.innerText=await(await fetch('/wav',{method:'POST',body:new Blob([x,new Uint8Array(Math.max(0,512-x.size))])})).text()}catch{m.innerText='Check FM-1'}b.disabled=false}</script>";
_Static_assert(sizeof page_http<940,"web page must fit one response");
static const char ok_http[]="HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nSample loaded.";
static const char err_http[]="HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\nCheck WAV and arm K3 again.";
static uint16_t tcp_sum(const uint8_t *ip,const uint8_t *p,unsigned n) {
    unsigned v=6+n+BE16(ip+12)+BE16(ip+14)+BE16(ip+16)+BE16(ip+18);
    while(n>=2){v+=BE16(p);p+=2;n-=2;}
    if(n) v+=*p<<8;
    while(v>>16) v=(v&65535)+(v>>16);
    return (uint16_t)~v;
}
static void phone_tx(void) {
    uint8_t *frame=own_frame();
    unsigned off=build_80211_data_hdr(&wa.ip,T.mac,0x0800u,frame);
    uint8_t *ip=frame+off,*p=ip+20;
    unsigned n=T.phase==SYNACK?24:20;
    memset(ip,0,20+n);
    p[13]=16; p[12]=(uint8_t)(n*4);
    if(T.phase==SYNACK) { p[13]|=2; p[20]=2; p[21]=4; SET16(p+22,512); }
    if(T.phase>=PAGE) {
        const char *s=T.phase==PAGE?page_http:T.phase==GOOD?ok_http:err_http;
        unsigned l=(unsigned)strlen(s);
        memcpy(p+20,s,l); n+=l; p[13]|=9;
    }
    ip[0]=69; SET16(ip+2,20+n); ip[8]=64; ip[9]=6;
    SET32(ip+12,WA_IP); SET32(ip+16,T.remote); SET16(ip+10,ip_chksum(ip,20));
    SET16(p,80); SET16(p+2,T.port); SET32(p+4,T.seq); SET32(p+8,T.ack);
    SET16(p+14,T.left || T.phase==DRAIN ? 0:512);
    SET16(p+16,tcp_sum(ip,p,n));
    T.at=own_ms(); T.end=T.seq+n-20+1;
    wa_send(off+20+n);
}
static void phone_feed(const uint8_t *b,unsigned n) {
    int r=phone_data(b,n,!T.started);
    T.started=1;
    if(r<0) { T.phase=BAD; T.left=0; return; }
    T.left=n-(unsigned)r;
    if(T.left) memmove(T.pending,b+r,T.left);
    if(!phone_state()) T.phase=DRAIN;
}
static void phone_tick(void) {
    if(!T.phase) return;
    if(own_ms()-T.start>30000) { T.phase=CLOSED; return; }
    if(T.phase==DRAIN && phone_state()) {
        int state=phone_state();
        T.phase=state==1?GOOD:state<0?BAD:BODY;
        if(T.phase==BODY && T.left) phone_feed(T.pending,T.left);
        phone_tx();
    } else if((T.phase>=PAGE || T.phase==SYNACK) && own_ms()-T.at>=350) phone_tx();
}
static void phone_rx(const uint8_t *mac,const uint8_t *ip,unsigned len) {
    if(len<40 || ip[0]!=69 || BE16(ip+2)>len || BE16(ip+2)<40 ||
       (BE16(ip+6)&0x3fff) || BE32(ip+16)!=WA_IP || ip_chksum(ip,20)) return;
    const uint8_t *p=ip+20;
    unsigned n=BE16(ip+2)-20, h=(p[12]>>4)*4;
    if(h<20 || h>n || BE16(p+2)!=80 || tcp_sum(ip,p,n)) return;
    uint32_t seq=BE32(p+4),remote=BE32(ip+12);
    if((p[13]&0x17)==2) {
        if(T.phase==BODY || T.phase==DRAIN) return;
        memset(&T,0,sizeof T); memcpy(T.mac,mac,6);
        T.phase=SYNACK; T.remote=remote; T.port=BE16(p);
        own_rand((uint8_t *)&T.seq,4); T.ack=seq+1; T.start=own_ms();
        phone_tx(); return;
    }
    if(!T.phase || T.remote!=remote || T.port!=BE16(p) || memcmp(T.mac,mac,6)) return;
    if(p[13]&4) { T.phase=CLOSED; return; }
    if(!(p[13]&16)) return;
    if(T.phase>=PAGE) {
        if(BE32(p+8)==T.end) { T.seq=T.end; T.phase=CLOSED; if(p[13]&1){T.ack++;phone_tx();} }
        return;
    }
    if(T.phase==SYNACK) {
        if(BE32(p+8)!=T.seq+1) return;
        T.seq++; T.phase=HEADER;
    }
    if(BE32(p+8)!=T.seq) return;
    n-=h; p+=h;
    if(!n && !(ip[33]&1)) return;
    if(T.phase==DRAIN) return;
    if(seq!=T.ack || n>512) { phone_tx();return; }
    T.ack+=n; T.start=own_ms();
    while(n && T.phase==HEADER) {
        if(T.seen<10) T.method[T.seen]=*p;
        if(++T.seen>4096) { T.phase=BAD;break; }
        T.tail=T.tail<<8|*p++; n--;
        if(T.tail==0x0d0a0d0a) {
            T.phase=!memcmp(T.method,"GET / ",6)?PAGE:!memcmp(T.method,"POST /wav ",10)?BODY:BAD;
        }
    }
    if(n && T.phase==BODY) phone_feed(p,n);
    if(ip[33]&1) { T.ack++; if(T.phase==BODY || T.phase==HEADER) T.phase=BAD; }
    phone_tx();
}
#undef T
