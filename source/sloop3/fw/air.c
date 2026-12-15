/* SPDX-License-Identifier: GPL-3.0-only OR MPL-2.0
 * Copyright (C) 2026 Henri David */
/* Floop adaptation of fm1-base/device/wifi_own_ap.c. One phone, one
 * locally armed transfer. The DMA buffers share the project's boot RAM. */
#include "../core/gb.h"
#include "fm1_wifi.h"
#include "fm1_wifi_wlc.h"
#define FM1B_WIFI_AP 1
#define WIFI_AP_CLIENTS 1u
#include "wifi_crypto.c"
#include "wifi_sta.c"
#include "wifi_ip.c"
#include "wifi_ap.c"
#include "wifi_ap_dhcp.c"
extern int floop_rf_start(void);
extern void floop_rand(uint8_t *,uint8_t);
extern uint32_t irq_ticks(void);
extern int phone_data(const uint8_t *,unsigned,int);
extern int phone_state(void);
#define own_rand floop_rand
#define WA_PLAIN 8u                                     /* the WCID of the frames sent in the clear: never keyed */
#define WA_GRP (WIFI_AP_CLIENTS + 1u)                   /* the WCID of a group frame sent once (WT_GRP): the group key's */
#define WA_BEACON_MS 102u
#define WA_M1_DELAY_MS 20u                              /* association answered -> M1 (the client needs a moment) */
#define WA_HS_RETRY_MS 1000u
#define WA_HS_TRIES 4u
#define WA_IP 0xC0A80401u                               /* 192.168.4.1 */
#define WA_CH_DEFAULT 6u                                /* (CHANNEL AUTO before its first choice) */
#define WA_SCAN_MS 120u                                 /* CHANNEL AUTO: each of the 13 channels listened to this long at a start */
#define WA_RESTART_MS 1200u                             /* a channel changed: the access point restarts once it rests this long */
#define WA_STRAY_MS 1000u
enum { WA_OFF, WA_PMK, WA_RADIO, WA_SCAN, WA_UP, WA_FAIL };   /* WA_SCAN: CHANNEL AUTO, the channels heard first */
_Static_assert(WIFI_AP_CLIENTS < WA_PLAIN, "the clients' WCIDs 1..4 below WA_PLAIN");
_Static_assert(WA_GRP < WA_PLAIN, "the group WCID between the clients' and WA_PLAIN");
struct wa_mem {
    uint8_t keyed[WIFI_AP_CLIENTS];                     /* the client's keys are in the MAC */
    uint8_t tries[WIFI_AP_CLIENTS];                     /* handshake sends */
    uint32_t t_due[WIFI_AP_CLIENTS];                    /* ms of the next handshake send (0: none due) */
    struct wifi_ap ap;                                  /* the network: the association table, the group key */
    struct wifi_ap hs[WIFI_AP_CLIENTS];                 /* each client's handshake: ANonce, PTK, replay counter */
    struct wifi_ap_dhcp dhcp;
    struct { uint32_t beacon, assoc, m2, m4, bad, data, dhcp, stray, tx, tx_err, relay, relay_big; } n;
};
struct session {
    struct wa_mem m[1];
    struct wifi_ip ip;
    struct wc_pmk_job job;
    uint32_t tx[260],rx[404];
    uint32_t t_stray,t_beacon,ts,clock;
    uint8_t st,ch,ssid_len,ssid[8],pmk[32],mac[6];
    struct {
        uint32_t remote,port,seq,ack,at,start,tail,seen,end;
        int phase;
        unsigned left,started;
        uint8_t pending[512];
        uint8_t mac[6],method[10];
    } tcp;
};
_Static_assert(sizeof(struct session)<=12032-4800,"radio workspace");
static struct session *radio;
#define wa (*radio)
#define wifi_txb wa.tx
static uint32_t own_ms(void) {return irq_ticks()/4;}
static uint8_t *own_frame(void) { return (uint8_t *)wifi_txb+FM1_WIFI_TX_HDR; }
static void own_mac(uint8_t *m){memcpy(m,wa.mac,6);}
static uint32_t wa_udp_srv(struct wifi_ip *, const uint8_t *, const uint8_t *, uint32_t, uint8_t *);
static void wl_start_ap(uint8_t *m,uint32_t ip) {
    wifi_ip_ap_init(&wa.ip,m,ip,own_rand);
    wa.ip.protect=1;
    wa.ip.udp_srv=wa_udp_srv;
}
static void wa_tx(uint32_t len, uint32_t wcid, uint32_t ack)   /* wifi_txb's frame out at that WCID */
{
    fm1_wifi_tx_prepare(wifi_txb,len,wcid,ack);                         /* (the tuning's rate: client data at (f)'s, the rest at 1 Mb/s) */
    if (fm1_wifi_tx(wifi_txb) == 0)
        wa.m->n.tx++;
    else
        wa.m->n.tx_err++;
}
static int wa_slot_of(const uint8_t mac[6])             /* the client's table slot, or -1 */
{
    const struct wifi_ap_client *cl = wifi_ap_find_client(&wa.m->ap, mac);
    return cl ? (int)(cl - wa.m->ap.clients) : -1;
}

/* a frame wifi_txb holds (the IP layer's, the handshake's, Link's), out at the right WCID */
static void wa_send(uint32_t len)
{
    uint8_t *f = own_frame();
    uint32_t i;
    int s;
    if (!(f[0] == 0x08u && (f[1] & 0x40u))) {           /* not protected data: beacons, management, EAPOL */
        wa_tx(len, WA_PLAIN, (f[4] & 1u) ? 0u : 1u);
        return;
    }
    if (f[4] & 1u) {                                    /* group-addressed */
        if (0) {                       /* (g): once, the group key's WCID; its sender (addr3) drops its own */
            wa_tx(len, WA_GRP, 0u);
            return;
        }
        for (i = 0; i < WIFI_AP_CLIENTS; i++) {         /* a copy to each keyed client, but the one it came from */
            if (!wa.m->keyed[i] || !memcmp(wa.m->ap.clients[i].mac, f + 16, 6))
                continue;
            memcpy(f + 4, wa.m->ap.clients[i].mac, 6);
            wa_tx(len, i + 1u, 1u);
        }
        return;
    }
    s = wa_slot_of(f + 4);
    if (s >= 0 && wa.m->keyed[s])
        wa_tx(len, (uint32_t)s + 1u, 1u);
}

/* ---- the MAC's key tables, per client */
static void wa_key_clear(uint32_t w)
{
    fm1_wifi_mac_wr(FM1_WIFI_WCID_ATTR(w), 0);
    fm1_wifi_mac_wr(FM1_WIFI_IVEIV(w), 0);
    fm1_wifi_mac_wr(FM1_WIFI_IVEIV(w) + 4u, 0);
    fm1_wifi_key_wr(FM1_WIFI_PKEY(w), 0);
    fm1_wifi_mac_wr(FM1_WIFI_WCID_ADDR(w), 0);
    fm1_wifi_mac_wr(FM1_WIFI_WCID_ADDR(w) + 4u, 0);
}
static void wa_key_install(uint32_t w, const uint8_t mac[6], const uint8_t tk[16])
{
    fm1_wifi_addr_wr(FM1_WIFI_WCID_ADDR(w), mac, 0);
    fm1_wifi_key_wr(FM1_WIFI_PKEY(w), tk);
    fm1_wifi_mac_wr(FM1_WIFI_WCID_ATTR(w), FM1_WIFI_CIPHER_CCMP << 1 | 1u);   /* CCMP, the pairwise table */
    fm1_wifi_mac_wr(FM1_WIFI_IVEIV(w), 0x20000001u);    /* IV: PN 1, ExtIV, key id 0; EIV 0 */
    fm1_wifi_mac_wr(FM1_WIFI_IVEIV(w) + 4u, 0);
}
static void wa_group_install(void)                      /* the group key in the shared table, BSS 0 */
{
    uint32_t id = wa.m->ap.gtk_id & 3u;
    fm1_wifi_key_wr(FM1_WIFI_SKEY(id), wa.m->ap.gtk);
    fm1_wifi_mac_wr(FM1_WIFI_SKEY_MODE, FM1_WIFI_CIPHER_CCMP << (id * 4u));
    /* (g)'s WCID: its attribute the shared table (CCMP, no pairwise bit), its IV the group key's id (Optimist's
     * wifi/wifi_apd.c experiment, wa.mc) */
    fm1_wifi_mac_wr(FM1_WIFI_WCID_ATTR(WA_GRP), FM1_WIFI_CIPHER_CCMP << 1);
    fm1_wifi_mac_wr(FM1_WIFI_IVEIV(WA_GRP), id << 30 | 0x20000001u);
    fm1_wifi_mac_wr(FM1_WIFI_IVEIV(WA_GRP) + 4u, 0);
}
static void wa_client_drop(uint32_t i)                  /* its keys out of the MAC, its handshake over */
{
    wa.m->keyed[i] = 0;
    wa.m->t_due[i] = 0;
    wa.m->tries[i] = 0;
    wa_key_clear(i + 1u);
}
static void wa_deauth(const uint8_t mac[6], uint16_t reason)
{
    wa_tx(wifi_ap_build_deauth(&wa.m->ap, mac, reason, own_frame()), WA_PLAIN, 1u);
}

/* ---- DHCP: the datagram the IP layer hands over (port 67); the reply to the client's own address */
static uint32_t wa_udp_srv(struct wifi_ip *wip, const uint8_t *src_mac, const uint8_t *msg, uint32_t n, uint8_t *tx_buf)
{
    uint8_t rep[WIFI_AP_DHCP_MSG_MAX];
    uint32_t rl, yi;
    (void)src_mac;
    rl = wifi_ap_dhcp_reply(&wa.m->dhcp, msg, n, rep);
    if (!rl)
        return 0;
    wa.m->n.dhcp++;
    yi = (uint32_t)rep[16] << 24 | (uint32_t)rep[17] << 16 | (uint32_t)rep[18] << 8 | rep[19];
    if (yi)
        wifi_ip_arp_learn(wip, yi, rep + 28);           /* (chaddr: where unicast to that address goes) */
    return wifi_ip_reply_udp(wip, rep + 28, 0xFFFFFFFFu, WIFI_IP_DHCP_PORT_SERVER, WIFI_IP_DHCP_PORT_CLIENT, rep, rl, tx_buf);
}

/* ---- the handshake, one record per client */
static void wa_start_hs(uint32_t i, const uint8_t mac[6])   /* the association was answered: M1 soon */
{
    if (wa.m->keyed[i])
        wa_client_drop(i);
    wa.m->hs[i] = wa.m->ap;                                   /* (the shared record: the key, the group key, the name) */
    wifi_ap_start_client(&wa.m->hs[i], mac);
    wa.m->tries[i] = 0;
    wa.m->t_due[i] = own_ms() + WA_M1_DELAY_MS;
    if (!wa.m->t_due[i])
        wa.m->t_due[i] = 1u;
}
static void wa_send_eapol(uint32_t i, const uint8_t *eapol, uint32_t n)
{
    wa_send(wifi_ap_encap_eapol(&wa.m->ap, wa.m->ap.clients[i].mac, eapol, n, own_frame()));
}
static void wa_hs_step(uint32_t i, uint32_t now)        /* M1 / M3 due: sent, or the client given up */
{
    uint8_t eb[WIFI_AP_FRAME_MAX];
    struct wifi_ap *h = &wa.m->hs[i];
    if (!wa.m->t_due[i] || (int32_t)(now - wa.m->t_due[i]) < 0)
        return;
    if (wa.m->keyed[i] || wa.m->ap.clients[i].state != WIFI_AP_CL_ASSOC) {
        wa.m->t_due[i] = 0;
        return;
    }
    if (++wa.m->tries[i] > WA_HS_TRIES) {                  /* the 4-way timed out: reason 15 */
        wa_deauth(wa.m->ap.clients[i].mac, 15u);
        memset(&wa.m->ap.clients[i], 0, sizeof wa.m->ap.clients[i]);
        wa_client_drop(i);
        return;
    }
    wa_send_eapol(i, eb, (h->state == WIFI_AP_STATE_WAIT_M4 || h->state == WIFI_AP_STATE_PTK) ? wifi_ap_build_m3(h, eb)
                                                                                               : wifi_ap_build_m1(h, eb));
    wa.m->t_due[i] = now + WA_HS_RETRY_MS;
}
static void wa_on_eapol(uint32_t i, const uint8_t *pkt, uint32_t n)
{
    uint8_t eb[WIFI_AP_FRAME_MAX];
    struct wifi_ap *h = &wa.m->hs[i];
    if (h->state == WIFI_AP_STATE_WAIT_M2) {
        if (wifi_ap_rx_m2(h, pkt, n) != 0) {
            wa.m->n.bad++;
            return;
        }
        wa.m->n.m2++;
        wa_send_eapol(i, eb, wifi_ap_build_m3(h, eb));
        wa.m->tries[i] = 1;
        wa.m->t_due[i] = own_ms() + WA_HS_RETRY_MS;
    } else if (h->state == WIFI_AP_STATE_WAIT_M4) {
        if (wifi_ap_rx_m4(h, pkt, n) != 0) {
            wa.m->n.bad++;
            return;
        }
        wa.m->n.m4++;
        wa_key_install(i + 1u, wa.m->ap.clients[i].mac, h->ptk.tk);
        wa.m->keyed[i] = 1;
        wa.m->t_due[i] = 0;
    }
}

static void wa_rx_mgmt(const uint8_t *f, uint32_t len, int64_t now)
{
    uint8_t *txf = own_frame(), sub = f[0] & 0xFCu;
    uint32_t tx_len = 0;
    int s, r;
    if (sub == 0x80u || sub == 0x50u)                   /* beacons, probe answers: the neighbours' */
        return;
    s = wa_slot_of(f + 10);
    if (s >= 0 && wa.m->keyed[s] && (sub == 0xB0u || sub == 0x00u))
        wa_client_drop((uint32_t)s);                    /* it starts over: the keys it held are gone */
    r = wifi_ap_rx_mgmt(&wa.m->ap, f, len, (uint64_t)now, txf, &tx_len);
    if (sub == 0xA0u || sub == 0xC0u) {                 /* it left */
        if (s >= 0)
            wa_client_drop((uint32_t)s);
        return;
    }
    if (r != 1)
        return;
    wa_send(tx_len);
    if (sub == 0x00u && txf[0] == 0x10u && txf[26] == 0 && txf[27] == 0) {   /* association accepted */
        s = wa_slot_of(f + 10);
        if (s >= 0) {
            wa.m->n.assoc++;
            wa_start_hs((uint32_t)s, f + 10);
        }
    }
}
/* one 802.11 frame the radio heard (the receive header stripped) */
#define tcp_session wa.tcp
#include "phone.h"
static void wa_rx(const uint8_t *f, uint32_t len, int8_t rssi, int64_t now)
{
    uint8_t *txf = own_frame();
    uint32_t tx_len = 0, hl, el;
    const uint8_t *e;
    int s;
    (void)rssi;
    if (len < 24u)
        return;
    if ((f[0] & 0x0Cu) == 0u) {
        wa_rx_mgmt(f, len, now);
        return;
    }
    if ((f[0] & 0x0Cu) != 0x08u || (f[1] & 0x03u) != 0x01u || memcmp(f + 4, wa.m->ap.mac, 6) != 0)
        return;                                         /* (data frames to us from a station only) */
    wa.m->n.data++;
    hl = (f[0] & 0x80u) ? 26u : 24u;
    s = wa_slot_of(f + 10);
        /* (a client's signal, while measured) */
    e = wifi_ap_unwrap_eapol(&wa.m->ap, f, len, &el);
    if (e) {
        if (s >= 0)
            wa_on_eapol((uint32_t)s, e, el);
        return;
    }
    if (s < 0) {                                        /* a station we do not know (associated before a restart): told */
        if (own_ms() - wa.t_stray >= WA_STRAY_MS && !(f[10] & 1u)) {
            wa.t_stray = own_ms();
            wa.m->n.stray++;
            wa_deauth(f + 10, 7u);
        }
        return;
    }
    if (!wa.m->keyed[s] || len < hl + 8u)
        return;                                         /* (only a client whose keys are in) */
    if (!(f[1]&64)) return;
    if (f[hl+6]==8 && f[hl+7]==0 && len>=hl+28 && f[hl+17]==6) {
        phone_rx(f+10,f+hl+8,len-hl-8);
        return;
    }
    if (!wifi_ip_early_filter(&wa.ip, f, len))
        return;
    
    if (f[hl + 6u] == 0x08u && f[hl + 7u] == 0x00u && len >= hl + 8u + 20u) {   /* IPv4: where its source is */
        const uint8_t *ip = f + hl + 8u;
        wifi_ip_arp_learn(&wa.ip, (uint32_t)ip[12] << 24 | (uint32_t)ip[13] << 16 | (uint32_t)ip[14] << 8 | ip[15], f + 10);
    }
    if (wifi_ip_rx_frame(&wa.ip, f, len, now, txf, &tx_len) == 1 && tx_len)
        wa_send(tx_len);
}
/* ---- start and stop */
static void wa_bring_up(void)
{
    static const uint8_t SRV[4] = {192, 168, 4, 1};
    uint8_t mac[6];
    uint32_t i;
    own_mac(mac);
    wifi_sta_set_mac_regs(mac, mac, wa.ch);             /* our address, the BSSID the same, the channel, every frame in */
    wifi_sta_clear_hw_keys();
    for (i = 1; i <= WIFI_AP_CLIENTS; i++)
        wa_key_clear(i);
    wa_key_clear(WA_PLAIN);
    wifi_ap_init(&wa.m->ap, mac, wa.pmk, own_rand);
    wifi_ap_set_net(&wa.m->ap, wa.ssid, wa.ssid_len, wa.ch);
    wa_group_install();
    wifi_ap_dhcp_init(&wa.m->dhcp, SRV);
    for (i = 0; i < WIFI_AP_CLIENTS; i++)
        wa.m->keyed[i] = wa.m->tries[i] = 0, wa.m->t_due[i] = 0;
    wl_start_ap(mac, WA_IP);
    wa.t_beacon = own_ms();
    wa.st = WA_UP;
}
int s3_air(int ch) {
    if(!ch) {
        if(fm1_wifi_is_up()) fm1_wifi_wr(FM1_WL_EN,fm1_wifi_rd(FM1_WL_EN)&~FM1_WL_EN_WIFI);
        return 0;
    }
    if(!floop_rf_start()) return 0;
    if(!fm1_wifi_is_up()) fm1_wifi_up(fm1_wlc_hi,fm1_wlc_c,FM1_WLC_N);
    fm1_wifi_set_channel(ch);
    fm1_wifi_mac_wr(FM1_WIFI_RX_FILTER,FM1_WIFI_RX_FILTER_ALL);
    return fm1_wifi_is_up();
}
int s3_signal(void *buf) {
    int n=fm1_wifi_rx(buf,1600);
    if(n<40) return 0;
    const uint8_t *p=(uint8_t *)buf+4;
    int db=fm1_wifi_rx_rssi(p);
    return db<0 && db>=-105 ? db:0;
}
int ap_start(void *buf,char *pw) {
    if(!s3_air(6)) return 0;
    radio=buf; memset(radio,0,sizeof *radio);
    own_rand(wa.mac,6); wa.mac[0]=(wa.mac[0]&252)|2;
    own_rand((uint8_t *)pw,12);
    for(int i=0;i<12;i++)pw[i]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[(unsigned char)pw[i]&31];
    pw[12]=0;
    memcpy(wa.ssid,"FLOOP",5); wa.ssid_len=5; wa.ch=6;
    wc_pmk_begin(&wa.job,pw,wa.ssid,wa.ssid_len);
    wa.st=WA_PMK; wa.clock=own_ms();
    return 1;
}
void ap_stop(void) {
    if(!radio) return;
    if(wa.st==WA_UP) {
        wa_key_clear(1); wa_key_clear(WA_GRP);
        wifi_sta_clear_hw_keys();
    }
    memset(radio,0,sizeof *radio); radio=0;
    s3_air(0);
}
int ap_state(void){return !radio?0:wa.st!=WA_UP?1:wa.m->keyed[0]?3:2;}
void ap_poll(void) {
    if(wa.st==WA_PMK) {
        if(wc_pmk_step(&wa.job,16,wa.pmk)) wa_bring_up();
        return;
    }
    uint32_t now=own_ms();
    wa.ts+=now-wa.clock; wa.clock=now;
    if(now-wa.t_beacon>=102) {
        wa.t_beacon=now;
        wa_tx(wifi_ap_build_beacon(&wa.m->ap,(uint64_t)wa.ts*1000u,own_frame()),WA_PLAIN,0);
    }
    wa_hs_step(0,now);
    int n=fm1_wifi_rx(wa.rx,1600);
    if(n>=40) {
        uint8_t *fr=(uint8_t *)wa.rx+4;
        unsigned len=fm1_wifi_rx_mpdu_len(fr);
        if(len+16<=(unsigned)n) wa_rx(fr+16,len,0,(int64_t)wa.ts*1000);
    }
    if(wa.m->keyed[0]) phone_tick();
}
