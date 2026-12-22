/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#define S3_BT_REMEMBERED 2u /* Two most recently selected headsets per powered session. */
/* (3.17.13) Bluetooth headphones left out of the firmware (FLOOP_BT 1: back in): on the FM-1 it stopped while playing. The
 * radio's start stays, for the Wi-Fi (port.c floop_rf_start). */
#ifndef FLOOP_BT
#define FLOOP_BT 0
#endif
#if defined(HOST)
static inline void s3_bt_init(void){}
#else
void s3_bt_init(void);
#endif
#if defined(HOST) || !FLOOP_BT
static inline void s3_bt_scan(void){}
static inline uint32_t s3_bt_dump(uint8_t *o){(void)o;return 1;}
static inline void s3_bt_stop(void){}
static inline int s3_bt_idle(void){return 1;}
static inline int s3_bt_usb_ready(void){return 1;}
static inline uint32_t s3_bt_devices(void){return 0;}
static inline const char *s3_bt_name(uint32_t i){(void)i;return "";}
static inline const char *s3_bt_status(void){return "NO BLUETOOTH";}
static inline void s3_bt_pick(uint32_t i){(void)i;}
static inline void s3_bt_poll(int allow_reconnect){(void)allow_reconnect;}
static inline int s3_bt_feed(const int32_t *p,uint32_t n){(void)p;(void)n;return 0;}
#else
uint32_t s3_bt_dump(uint8_t *o);
void s3_bt_scan(void);
void s3_bt_stop(void);
int s3_bt_idle(void);
int s3_bt_usb_ready(void);
uint32_t s3_bt_devices(void);
const char *s3_bt_name(uint32_t i);
const char *s3_bt_status(void);
void s3_bt_pick(uint32_t i);
void s3_bt_poll(int allow_reconnect);
int s3_bt_feed(const int32_t *p,uint32_t n);
#endif
