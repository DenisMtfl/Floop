/* SPDX-License-Identifier: GPL-3.0-only
 * FAT32 root reader and mono IMA encoder. Byte loads also work on the AC79.
 * One sector cached at a time. No drive writes. All walks have a fixed bound. */
#pragma once
#include <stdint.h>
typedef struct {
    uint32_t fat,data,last,spc,cluster,sec,size,remain,rate,frames,done;
    int pred,idx,channels;
    uint8_t block[512];
    unsigned at;
    char name[13];
} disk_file;
static unsigned d16(const uint8_t *b){return b[0]|(unsigned)b[1]<<8;}
static uint32_t d32(const uint8_t *b){return d16(b)|(uint32_t)d16(b+2)<<16;}
static void dput(uint8_t *b,uint32_t v){for(int i=0;i<4;i++) b[i]=(uint8_t)(v>>(i*8));}
static int disk_next(disk_file *f) {
    if(f->sec==f->spc) {
        if(!disk_read(f->fat+f->cluster/128,f->block)) return 0;
        f->cluster=d32(f->block+(f->cluster%128)*4)&0x0fffffffu;
        f->sec=0;
    }
    if(f->cluster<2 || f->cluster>f->last) return 0;
    f->at=0;
    return disk_read(f->data+(f->cluster-2)*f->spc+f->sec++,f->block);
}
static int disk_find(disk_file *f,unsigned pick) {
    uint8_t *b=f->block;
    if(!disk_read(0,b) || d16(b+510)!=0xaa55) return 0;
    uint32_t start=0;
    if(d16(b+11)!=512 || d16(b+17) || !b[13] || !b[16]) {
        start=d32(b+454);
        if(!start || !disk_read(start,b) || d16(b+510)!=0xaa55) return 0;
    }
    uint32_t spc=b[13],r=d16(b+14),nf=b[16],sz=d32(b+36),n=d32(b+32);
    if(d16(b+11)!=512 || !spc || (spc&(spc-1)) || !r || !nf || nf>2 ||
       d16(b+17) || d16(b+22) || !sz || sz>0x200000 || n>UINT32_MAX-start || n<=r+nf*sz) return 0;
    f->spc=spc; f->fat=start+r; f->data=f->fat+nf*sz;
    f->last=1+(n-r-nf*sz)/spc;
    if(f->last>=sz*128 || f->last>=0xffffff0u) return 0;
    f->cluster=d32(b+44); f->sec=0;
    for(int s=0;s<64 && disk_next(f);s++) for(int j=0;j<512;j+=32) {
        const uint8_t *e=b+j;
        if(!e[0]) return 0;
        if(e[0]==229 || (e[11]&30) || (e[8]|32)!='w' || (e[9]|32)!='a' || (e[10]|32)!='v') continue;
        if(pick--) continue;
        f->cluster=d16(e+26)|(uint32_t)d16(e+20)<<16;
        f->sec=0; f->size=d32(e+28);
        for(int u=0;u<13;u++) f->name[u]=0;
        int i=0;
        for(;i<8 && e[i]!=' ';i++) f->name[i]=e[i]>=33 && e[i]<127?(char)e[i]:'-';
        f->name[i++]='.'; f->name[i++]='W'; f->name[i++]='A'; f->name[i++]='V'; f->name[i]=0;
        return 1;
    }
    return 0;
}
static int wave_info(disk_file *f) {
    uint8_t *b=f->block;
    if(f->size<44 || d32(b)!=0x46464952 || d32(b+8)!=0x45564157 || d32(b+4)>f->size-8) return 0;
    f->channels=0;
    for(unsigned a=12;a<=504;) {
        uint32_t id=d32(b+a),n=d32(b+a+4); a+=8;
        if(a>f->size || n>f->size-a || a>d32(b+4)+8 || n>d32(b+4)+8-a) return 0;
        if(id==0x20746d66) {
            if(n<16 || a>496 || d16(b+a)!=1 || d16(b+a+14)!=16) return 0;
            f->channels=d16(b+a+2); f->rate=d32(b+a+4);
            if((f->channels!=1 && f->channels!=2) || d16(b+a+12)!=2*f->channels ||
               f->rate<8000 || f->rate>96000) return 0;
        }
        if(id==0x61746164 && f->channels) {
            f->frames=n/(2*f->channels);
            if(n%(2*f->channels) || f->frames<2 || f->frames>2*(SMP_USR_SIZE-512u)) return 0;
            f->at=a; f->idx=f->pred=0; f->done=0;
            return 1;
        }
        if(n>512-a) return 0;
        a+=n+(n&1);
    }
    return 0;
}
static unsigned disk_code(disk_file *f,int x) {
    int diff=x-f->pred,code=0,step=smp_ima_step[f->idx],delta=step>>3;
    if(diff<0){code=8;diff=-diff;}
    for(int bit=4;bit;bit>>=1,step>>=1) if(diff>=step){diff-=step;delta+=step;code|=bit;}
    x=f->pred+((code&8)?-delta:delta);
    f->pred=x<-32768?-32768:x>32767?32767:x;
    x=f->idx+smp_ima_idx[code&7]; f->idx=x<0?0:x>88?88:x;
    return code;
}
static int disk_chunk(disk_file *f,uint8_t *out,unsigned limit) {
    unsigned used=0;
    while(used<limit && f->done<f->frames) {
        int x=0;
        for(int ch=0;ch<f->channels;ch++){
            if(f->at>=512 && !disk_next(f)) return -1;
            x+=(int16_t)d16(f->block+f->at); f->at+=2;
        }
        unsigned c=disk_code(f,x/f->channels);
        if(f->done++&1) out[used++]|=c<<4; else out[used]=c;
    }
    return (int)(used+(f->done&1));
}
static void disk_header(disk_file *f,uint8_t *h,uint32_t crc) {
    for(unsigned i=0;i<512;i++) h[i]=0;
    dput(h,0x504d5346); h[4]=1; h[6]=1;
    for(int i=0;i<8 && f->name[i]!='.';i++) h[8+i]=f->name[i];
    dput(h+16,(f->frames+1)/2); dput(h+20,crc);
    dput(h+36,f->frames); dput(h+40,f->frames-1); dput(h+44,f->frames-1);
    dput(h+48,(uint32_t)((f->rate*16384u+5512)/11025u)); dput(h+52,60*16);
    h[58]=127;
}
