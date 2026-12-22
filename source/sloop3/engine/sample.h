/* SPDX-License-Identifier: GPL-3.0-only
 * The sample bank (tools/mksamples.py): sets of zones of IMA ADPCM, read in place from the flash window (the PC tests:
 * from RAM). A zone: where its data starts, its length, its loop, its rate, the note it was recorded at, the keys it
 * covers. The SAMPLE and GRAIN engines and the sampled drum kit read it; while the flash window is off (a save), they
 * stay silent (gb_flash_ok). Written for this project. */
#pragma once
#include <stdint.h>
typedef struct { uint32_t off, n, ls, le, rate; int16_t root16, pred; uint8_t idx, lo, hi, looped; } smp_zone;   /* 28 bytes */
typedef struct { char name[8]; uint16_t z0, nz; uint8_t kind, rsv[3]; } smp_set;                              /* 16 bytes */
typedef struct { uint32_t magic; uint16_t ver, nsets, nzones, rsv; uint32_t data_off, data_len, crc, nseek, rsv2; } smp_head;   /* 32 */
/* after the sets and the zones: each zone's first seek point (u32), then the seek points: the decoder's state every 512
 * samples of a zone from its start (predictor in bits 0..15, step index above) */
#define SMP_MAGIC 0x42533353u               /* "S3SB" */
enum { SK_PIANO, SK_ONESHOT, SK_SUS, SK_KIT, SK_SLICE };   /* SK_SLICE: SLICE's BREAK, after the others: not a set of SAMPLE / GRAIN */
extern const uint8_t *gb_bank;              /* the bank's image (0: none) */
extern volatile uint8_t gb_flash_ok;        /* 0 while the flash window is off: nothing may read the bank */
int smp_bank_ok(void);                      /* the bank is there and well formed (checked once: smp_bank_set) */
void smp_bank_set(const uint8_t *img);      /* (main loop, the window on) */
int smp_nsets(void);                        /* SAMPLE's and GRAIN's sets (BREAK is not one) */
int smp_break_zone(void);                   /* SLICE's BREAK: its zone, -1 if the bank has none */
const smp_set *smp_set_at(int k);
const smp_zone *smp_zone_at(int k);
const uint8_t *smp_data(void);
#define SMP_SEEK_SHIFT 10                    /* the seek index: every 1024 samples (format 4, 3.1.6; 512 in format 3, 256 in 2) */
uint32_t smp_seek(int zone, uint32_t k);    /* the decoder's state at sample 512 k of a zone */
/* the user slots: SLOOP's USR1..USR4 ("FSMP", in its flash at 0xA0000, 0xB4000, 0xC8000, 0xE7000, 80 KB each: a
 * header of up to 16 zones as ours, the data at +512), read in place through the window (fw/main.c opens it in
 * clear above 0x93000). A zone's id: the bank's index, or SMP_USR | slot << 5 | zone */
#define SMP_USR 0x8000u
#define SMP_NUSR 4
#define SMP_USR_SIZE 0x14000u
void smp_user_scan(int k, const uint8_t *slot);
void smp_user_drop(int k);
int smp_user_head_ok(const uint8_t *head);        /* a slot's header (its first 512 bytes) well formed: its zones, 0 if not */                         /* slot k out (the editor writes it): its zones are empty */    /* (window on) slot k's header there: usable, or not (0) */
int smp_user_nz(int k);
const char *smp_user_name(int k, char *b9);
const smp_zone *smp_zone_of(uint32_t zi);
float smp_root(uint32_t zi);                        /* the note it sounds at its own rate, semitones */
const uint8_t *smp_zone_data(uint32_t zi);          /* its data (+ z->off) */
int smp_find(int set, int note);                    /* set: the bank's, then USR1..4; note's zone (-1: none) */
int smp_brass(int inst, int note);                  /* (3.17.2) the recorded brass, -1 without it */
void smp_begin(smp_rd *r, int zi, uint32_t skip);
float smp_ratio(uint32_t zi, float pitch);
int smp_read(smp_rd *r, float st, int loop, float *out);
extern const int16_t smp_ima_step[89];
extern const int8_t smp_ima_idx[8];
/* (3.16) Between two decoded samples: a cubic through six points (h[2] at f = 0, h[3] at f = 1), fitted by least
 * squares to pass 0 .. 0.4 of the material's rate and to stop its images from 0.6 up. The factory bank is recorded at
 * 11 and 12 kHz: a straight line lost 4.8 dB at 4.8 kHz and left the images above 6 kHz. Exact on the samples, so
 * material played at its own rate is unchanged. The coefficients once per decoded sample, then three products. */
typedef struct { float c0, c1, c2, c3; } smp_curve;
static inline __attribute__((always_inline)) void smp_push(int16_t h[6], int x)
{ h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = h[4]; h[4] = h[5]; h[5] = (int16_t)x; }
static inline __attribute__((always_inline)) smp_curve smp_fit(const int16_t x[6])
{
    float h[6]; smp_curve c;
    for (int i = 0; i < 6; i++) h[i] = (float)x[i] * (1.0f / 32768.0f);
    c.c0 = h[2];
    c.c1 = 0.121905f*h[0] + 0.388925f*h[5] - 0.754689f*h[1] - 0.696553f*h[4] - 0.246262f*h[2] + 1.187400f*h[3];
    c.c2 = 0.145115f*h[0] - 0.655945f*h[5] + 0.812825f*h[1] + 0.638417f*h[4] - 1.320076f*h[2] + 0.378938f*h[3];
    c.c3 = - 0.267020f*(h[0] - h[5]) - 0.058136f*(h[1] - h[4]) + 0.566338f*(h[2] - h[3]);
    return c;
}
/* Snares, hats, cymbals and breaks: at 12 kHz nothing is recorded above 6, and the images of a straight line are the
 * noise the ear takes for their air. They keep that line, its highs lifted a little (+1.2 dB at 0.4 of the rate):
 * more, and the hats of the recorded kits stand out from the other kits'. */
static inline __attribute__((always_inline)) smp_curve smp_fit_air(const int16_t x[6])
{
    const float g = 1.0f / 32768.0f; smp_curve c;
    float a = (float)x[2] * (1.08f * g) - (float)(x[1] + x[3]) * (0.04f * g), b = (float)x[3] * (1.08f * g) - (float)(x[2] + x[4]) * (0.04f * g);
    c.c0 = a; c.c1 = b - a; c.c2 = c.c3 = 0.0f;
    return c;
}
/* either, once in the code (sample.c) */
smp_curve smp_curve_of(const int16_t x[6], int air);
static inline __attribute__((always_inline)) float smp_at(const smp_curve *c, float f) { return c->c0 + f * (c->c1 + f * (c->c2 + f * c->c3)); }
#ifndef __PI32V2__
int smp_bank_load(const char *path);        /* (the PC: the bank from a file, assets/samples.bin) */
#endif
