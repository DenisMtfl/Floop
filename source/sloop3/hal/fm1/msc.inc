/* SPDX-License-Identifier: GPL-3.0-only
 * Direct full-speed, 64-byte, SCSI transparent bulk-only storage. LUN zero.
 * The main loop owns the endpoints. uh.run stays clear so the IRQ never
 * interprets file data as MIDI. Only READ CAPACITY, REQUEST SENSE and READ(10). */
#define DISK_CODE __attribute__((section(".xtext.disk"),noinline))
static uint8_t disk_attached, disk_tag;
static DISK_CODE void disk_probe(uint8_t addr, uint8_t mps, unsigned n)
{
    unsigned in=0,out=0,match=0;
    for(unsigned i=0;i+2<=n;) {
        const uint8_t *d=uh_cfg+i;
        if(d[0]<2 || d[0]>n-i) return;
        if(d[1]==4) {
            if(in && out) break;
            in=out=0;
            match=d[0]>=9 && !d[3] && d[5]==8 && d[6]==6 && d[7]==80;
        }
        if(match && d[1]==5 && d[0]>=7 && d[3]==2 && d[4]==64 && !d[5] && !(d[2]&0x70)) {
            if(d[2]&128) in=d[2]&15; else out=d[2]&15;
        }
        i+=d[0];
    }
    if(!in || !out || uh_ctl(addr,0,9,uh_cfg[5],0,0,0,mps)<0) return;
    sie_wr(S_FADDR,addr); sie_wr(S_INDEX,1);
    fm1_usb_ep_txbuf(1,ep1tx); fm1_usb_ep_rxbuf(1,uh_rx);
    sie_wr(S_TXMAXP,255); sie_wr(S_TXCSR1,0x48); sie_wr(S_TXCSR2,0x20);
    sie_wr(S_TXTYPE,32|out); sie_wr(S_TXINTERVAL,0);
    sie_wr(S_RXMAXP,255); sie_wr(S_RXCSR1,0x90); sie_wr(S_RXCSR2,0);
    sie_wr(S_RXTYPE,32|in); sie_wr(S_RXINTERVAL,0);
    fm1_usb_ep_enable(2);
    disk_attached=1;
}
int s3_disk_ready(void) { return disk_attached && uh.want && uh.on; }
static DISK_CODE int disk_wait(int rx)
{
    uint32_t t=host_ms;
    do {
        fm1_wdt_feed();
        uint32_t v=sie_rd(rx?S_RXCSR1:S_TXCSR1);
        if(v & (rx?0x4c:0xa4)) break;
        if(rx ? v&1u : !(v&3u)) return 1;
    } while((uint32_t)(host_ms-t)<400);
    return 0;
}
static DISK_CODE int disk_command(unsigned op,uint32_t block,uint8_t *dst,unsigned len)
{
    sie_wr(S_INDEX,1);
    for(int i=0;i<31;i++) ep1tx[i]=0;
    ep1tx[0]='U'; ep1tx[1]='S'; ep1tx[2]='B'; ep1tx[3]='C';
    ep1tx[4]=++disk_tag; ep1tx[8]=len; ep1tx[9]=len>>8; ep1tx[12]=128;
    ep1tx[14]=op==3?6:10; ep1tx[15]=op;
    if(op==3) ep1tx[19]=18;
    if(op==40) {
        for(int i=0;i<4;i++) ep1tx[17+i]=block>>(24-8*i);
        ep1tx[23]=1;
    }
    fm1_usb_ep_send(1,ep1tx,31); sie_wr(S_TXCSR1,1);
    if(!disk_wait(0)) return 0;
    for(;;) {
        sie_wr(S_RXCSR1,32);
        if(!disk_wait(1)) return 0;
        unsigned n=sie_rd(S_RXCOUNT1)|(sie_rd(S_RXCOUNT2)<<8);
        if(n==13 && uh_rx[0]=='U' && uh_rx[1]=='S' && uh_rx[2]=='B' && uh_rx[3]=='S' &&
           uh_rx[4]==disk_tag && !(uh_rx[5]|uh_rx[6]|uh_rx[7])) {
            sie_wr(S_RXCSR1,0);
            if(uh_rx[12]==1) return -1;
            return !(len|uh_rx[8]|uh_rx[9]|uh_rx[10]|uh_rx[11]|uh_rx[12]);
        }
        if(!n && len && len!=65535) { len=65535; continue; }
        if(len==65535) return 0;
        if(n>64 || !n || n>len) return 0;
        for(unsigned i=0;i<n;i++) *dst++=uh_rx[i];
        len-=n;
    }
}
DISK_CODE int s3_disk_read(uint32_t block,uint8_t *dst,void (*yield)(void))
{
    if(!s3_disk_ready()) return 0;
    host_yield_audio=yield;
    int ok=1;
    if(!block) {
        for(int i=0;i<4;i++) {
            ok=disk_command(37,0,dst,8);
            if(ok>=0) break;
            if(disk_command(3,0,dst,18)!=1) break;
            uh_wait(60);
        }
        if(dst[4] || dst[5] || dst[6]!=2 || dst[7]) ok=0;
    }
    if(ok==1) ok=disk_command(40,block,dst,512);
    host_yield_audio=0;
    if(ok!=1) disk_attached=0;
    return ok==1;
}
