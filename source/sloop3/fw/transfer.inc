/* SPDX-License-Identifier: GPL-3.0-only
 * USB and phone share a sector writer. Admission is local. The header is
 * committed last, after store_raw_begin has verified every data page. */
static int disk_read(uint32_t lba,uint8_t *dst) { return s3_disk_read(lba,dst,usb_coexist_yield); }
#include "disk.h"
#define DF ((disk_file *)(void *)(sbuf+4096))
_Static_assert(sizeof(disk_file)<=704,"WAV decoder scratch");
static uint32_t disk_crc, disk_pos;
static unsigned web_n, web_have;

static void disk_fail(void) {
    disk_busy=ap_arm=0; web_result=-1;
    say_bad("IMPORT STOPPED");
}
static int disk_flush(unsigned n) {
    unsigned skip=disk_pos?0:512;
    if(!n || disk_pos>SMP_USR_SIZE-4096u || n>4096-skip) return 0;
    disk_crc=crc32_ieee(disk_crc,sbuf+skip,n);
    if(ed_job(SLOT_AT[disk_slot]+disk_pos,skip,sbuf+skip,n,1)) return 0;
    if(!disk_pos) { smp_user_drop(disk_slot); snd_kill(&S); }
    disk_pos+=4096; return 1;
}
static void disk_write(int ok) {
    disk_file *f=DF;
    flash_xip_forget(SLOT_AT[disk_slot],SMP_USR_SIZE);
    if(!ok) { disk_fail(); return; }
    if(disk_busy==2) {
        smp_user_scan(disk_slot,(const uint8_t *)(uintptr_t)(FLASH_WIN+SLOT_AT[disk_slot]-0x4000u));
        grain_forget(); disk_busy=ap_arm=0;
        web_result=smp_user_nz(disk_slot)?1:-1;
        say_imp(web_result==1?"SAMPLE LOADED":"BAD SAMPLE"); return;
    }
    if(f->done==f->frames && f->frames) {
        disk_header(f,sbuf,disk_crc);
        if(!smp_user_head_ok(sbuf) || ed_job(SLOT_AT[disk_slot],0,sbuf,480,0)) disk_fail();
        else disk_busy=2;
    } else if(!ap_on) {
        unsigned skip=disk_pos?0:512;
        int n=disk_chunk(f,sbuf+skip,4096-skip);
        if(n<=0 || !disk_flush((unsigned)n)) disk_fail();
    }
}
static void disk_turn(int kn,int d) {
    if(Q.playing || saving || sbuf_held() || !flash_ok || !s3_bt_usb_ready()) { say_bad("STOP PLAY / WAIT"); return; }
    if(kn!=3 || d<0) disk_armed=0;
    if(kn==2) { int k=(int)disk_slot+d; disk_slot=k<0?0:k>=SMP_NUSR?SMP_NUSR-1:k; return; }
    if(kn==3 && d<0) return;
    if(!s3_disk_ready()) { say_bad("CONNECT FAT32 STICK"); return; }
    sbuf_used();
    int next=(int)disk_pick;
    if(kn==1 && disk_name[0]) next+=d>0?1:-1;
    if(next<0) next=0;
    if(!disk_find(DF,(unsigned)next)) { say_bad("NO MORE WAV FILES"); return; }
    if(kn==1 || !disk_name[0] || memcmp(disk_name,DF->name,13)) {
        disk_pick=(unsigned)next; memcpy(disk_name,DF->name,13); disk_armed=0;
        if(kn==1) return;
    }
    if(!disk_next(DF) || !wave_info(DF)) { say_bad("CHECK WAV SIZE / PCM16"); return; }
    if(!disk_armed) { disk_armed=time_ticks()|1u; say_imp(smp_user_nz(disk_slot)?"AGAIN TO REPLACE":"AGAIN TO LOAD"); return; }
    if((uint32_t)(time_ticks()-(disk_armed&~1u))<400000u*lsb) return;
    disk_armed=0; disk_busy=1; disk_pos=disk_crc=0; disk_write(1);
}
/* TCP supplies bytes in order, and pauses until a sector write finishes. */
int phone_data(const uint8_t *data,unsigned n,int begin) {
    disk_file *f=DF;
    if(!ap_on || !ap_arm || Q.playing || saving || !flash_ok || smp_user_nz(disk_slot)) return -1;
    ap_time=irq_ticks();
    if(begin) {
        if(disk_busy) return -1;
        disk_busy=1; web_result=0; web_have=disk_pos=disk_crc=0; web_n=512;
        memset(f,0,sizeof *f); memcpy(f->name,"PHONE",6);
    }
    if(disk_busy!=1) return -1;
    unsigned i=0;
    for(;i<n;i++) {
        if(!f->frames) {
            f->block[web_have++]=data[i];
            if(web_have<512) continue;
            f->size=0x100000u;
            if(!wave_info(f)) { disk_fail(); return -1; }
            web_have=512-f->at;
            memmove(f->block,f->block+f->at,web_have);
        } else f->block[web_have++]=data[i];
        unsigned bytes=2*f->channels;
        while(web_have>=bytes && f->done<f->frames) {
            int v=(int16_t)d16(f->block);
            if(bytes==4) v=(v+(int16_t)d16(f->block+2))/2;
            unsigned code=disk_code(f,v);
            if(f->done++&1) sbuf[web_n++]|=code<<4; else sbuf[web_n]=code;
            web_have-=bytes;
            memmove(f->block,f->block+bytes,web_have);
        }
        if(f->done==f->frames || web_n==4096) {
            if(f->done&1) web_n++;
            if(!disk_flush(web_n-(disk_pos?0:512))) { disk_fail(); return -1; }
            web_n=0;
            return (int)i+1;
        }
    }
    return (int)i;
}
int phone_state(void) { return saving?0:web_result?web_result:ap_arm?2:-1; }

static void ghost_release(void) {
    if(ghost_note>=0) play_off(GB_OWNER(OWN_PREVIEW,1),ghost_track,ghost_note);
    ghost_note=-1;
    if(air_on && air_fx) sm_set(&S.mfilt,air_base);
}
static void radio_close(void) {
    if(ap_on) {
        if(disk_busy) disk_fail();
        ap_stop(); ap_on=ap_arm=0;
        memset(ap_key,0,sizeof ap_key);
        memset(sbuf+4800,0,sizeof sbuf-4800);
    }
    if(air_on) {ghost_release(); air_db=ghost_zero=air_on=0; s3_air(0);}
}
static void air_turn(int kn,int d) {
    if(saving || (disk_busy && !(ap_on && kn==0 && d<0))) { say_bad("WAIT FOR IMPORT"); return; }
    if(kn==0 && d<0) { radio_close();return; }
    if(ap_on) {
        ap_time=irq_ticks();
        if(kn==1) {
            int k=(int)disk_slot+d; disk_slot=k<0?0:k>=SMP_NUSR?SMP_NUSR-1:k;
            ap_arm=web_result=0;
        }
        if(kn==2) {
            if(d>0 && smp_user_nz(disk_slot)) { say_bad("CHOOSE EMPTY USR");return; }
            web_result=0; ap_arm=d>0;
        }
        return;
    }
    if(kn==2) {
        ghost_release(); air_fx=d>0; air_base=S.mfilt.tgt; return;
    }
    if(kn==1) {
        int ch=air_ch+d; air_ch=ch<1?1:ch>13?13:ch;
        if(!air_on) return;
    }
    if(kn==3 && d<0) {radio_close(); return;}
    if(sbuf_held() || !flash_ok || !s3_bt_usb_ready() || (!air_on && Q.playing)) {
        say_bad("STOP PLAY / WAIT");return;
    }
    radio_close(); sbuf_used();
    if(kn==0) {
        if(Q.playing) { say_bad("STOP PLAYBACK");return; }
        ap_time=irq_ticks(); web_result=0;
        ap_on=ap_start(sbuf+4800,ap_key);
        if(!ap_on) say_bad("NO RADIO");
    } else {
        air_base=S.mfilt.tgt;
        air_on=s3_air(air_ch);
        if(!air_on) say_bad("NO RADIO");
    }
}
#if !defined(HOST) || defined(FLOOP_TWIN)
static void ghost_poll(void) {
    static uint32_t last;
    if(!air_on) return;
    if(sticky!=PG_WIFI || vis_on) {radio_close(); return;}
    if(saving || sbuf_held() || ed_rd.ok || !s3_bt_usb_ready()) { ghost_release(); return; }
    int db=s3_signal(sbuf);
    uint32_t now=time_ticks();
    if(db<0) {
        air_db=air_db?(air_db*7+db)/8:db;
        if(!ghost_zero) ghost_zero=air_db;
        last=now;
    }
    if(!air_db || (uint32_t)(now-last)>600000u*lsb) {
        air_db=ghost_zero=0; ghost_release(); return;
    }
    int change=ghost_zero-air_db;
    if(air_fx) { sm_set(&S.mfilt,-0.8f*clamp01((change+2)*0.07f)); return; }
    if(is_drum(trk)) { ghost_release(); return; }
    int note=60+change;
    note=note<48?48:note>84?84:note;
    if(ghost_track!=trk || ghost_note<0 || note>ghost_note+1 || note<ghost_note-1) {
        ghost_release(); ghost_track=trk; ghost_note=note;
        play_on(GB_OWNER(OWN_PREVIEW,1),trk,note,0.42f);
    }
}
#endif
