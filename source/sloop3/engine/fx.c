/* SPDX-License-Identifier: GPL-3.0-only
 * The send effects: a stereo tempo delay and an eight-line feedback-delay-network reverb. Lines in 16 bits
 * (RAM is the scarce resource); a tail that has fallen to its last bits is rounded towards zero, so a loop can
 * never hold a tiny pattern for ever (OpenPocket's lesson). Written for this project. */
#include "engine.h"

static const uint16_t REV_N[8] = { 557, 641, 727, 797, 887, 977, 1051, 1151 };   /* mutually prime, ~13..26 ms */
_Static_assert(GB_REV_LOW == 557 + 641 + 727 + 797 && GB_REV_SAMPLES == GB_REV_LOW + 887 + 977 + 1051 + 1151, "the reverb's lines");

GB_INLINE int16_t to16(float x)
{
    float y = gb_clampf(x, -1.0f, 1.0f) * 32767.0f;
    int32_t i = (int32_t)y;                                  /* towards zero: tails die out (see above) */
    return (int16_t)i;
}
GB_INLINE float from16(int16_t v) { return (float)v * (1.0f / 32767.0f); }

GB_SMALL void fx_init(gb_sound *s, int16_t *mem, int16_t *rev_low)
{
    s->dly = mem; s->dly_len = GB_DLY_FRAMES; s->dly_pos = 0;
    memset(s->dly, 0, sizeof(int16_t) * GB_DLY_FRAMES * 2);
    sm_init(&s->dly_time, GB_SR * 0.375f, 120.0f);           /* a dotted eighth at 120 BPM */
    s->dly_fb = 0.45f; s->dly_damp = 0.3f; s->dly_mix = 1.0f;
    /* the lines: the first four in the block below (low RAM on the FM-1), the last four after the delay */
    int16_t *hi = mem + GB_DLY_FRAMES * 2, *lo = rev_low ? rev_low : hi + (GB_REV_SAMPLES - GB_REV_LOW);
    for (int i = 0; i < 8; i++) {
        if (i < 4) { s->rev_line[i] = lo; lo += REV_N[i]; } else { s->rev_line[i] = hi; hi += REV_N[i]; }
        s->rev_n[i] = REV_N[i]; s->rev_pos[i] = 0; s->rev_lp[i] = 0.0f;
        memset(s->rev_line[i], 0, sizeof(int16_t) * REV_N[i]);
    }
    s->rev_fb = 0.82f; s->rev_damp = 0.35f;
    s->rev_ph = 0.0f; s->rev_depth = 1.0f; s->rev_hp[0] = s->rev_hp[1] = 0.0f;
}

/* The delay. Its length is a power of two, so the read index wraps with a mask (no test per sample); the time is
 * kept at GB_BLOCK + 2 frames or more, so nothing this block writes is read in this block. */
_Static_assert((GB_DLY_FRAMES & (GB_DLY_FRAMES - 1)) == 0, "the delay's length must be a power of two");
#define DLY_MIN ((float)(GB_BLOCK + 2))
GB_HOT __attribute__((noinline)) static void delay_block(gb_sound *s, const float *dl, const float *dr, float *ol, float *or_)
{
    /* the time glides (no click when it changes, G3); clamped at the block's two ends, so not per sample */
    const float tmax = (float)(GB_DLY_FRAMES - 2);
    float st = sm_step(&s->dly_time);
    float t0 = gb_clampf(s->dly_time.cur, DLY_MIN, tmax), t1 = gb_clampf(s->dly_time.cur + st * GB_BLOCK, DLY_MIN, tmax);
    float tm = t0, dt = (t1 - t0) * (1.0f / GB_BLOCK);
    if (s->pk.lend == 2) { sm_end(&s->dly_time, st); return; }   /* its memory lent to a punch-in */
    int lend = s->pk.lend == 1;                                  /* lent from the next block: this one fades out */
    float fb = gb_clampf(s->dly_fb, 0.0f, 0.95f), dmp1 = 1.0f - gb_clampf(s->dly_damp, 0.0f, 0.95f);
    fb = gb_maxf(fb, 0.7f * s->throw_dly.cur);                    /* the echo throw: 70 % at least */
    if (s->pk.fx == PK_ECHO) fb = gb_maxf(fb, 0.55f * s->pk.mix);
    int16_t *d = s->dly;
    const uint32_t mask = GB_DLY_FRAMES - 1;
    uint32_t pos = s->dly_pos;
    /* in three passes, each with few live values (16 registers): nothing this block writes is read in it */
    float yl[GB_BLOCK], yr[GB_BLOCK];
    GB_UNROLL2
    for (int n = 0; n < GB_BLOCK; n++) {                        /* 1. the taps, interpolated */
        tm += dt;
        uint32_t di = (uint32_t)tm; float fr = tm - (float)di;
        uint32_t r0 = (pos + (uint32_t)n - di) & mask, r1 = (r0 - 1u) & mask;
        float a = from16(d[2 * r0]), b = from16(d[2 * r0 + 1]);
        yl[n] = a + (from16(d[2 * r1]) - a) * fr;
        yr[n] = b + (from16(d[2 * r1 + 1]) - b) * fr;
    }
    if (lend) {
        for (int n = 0; n < GB_BLOCK; n++) { float g = 1.0f - (float)(n + 1) * (1.0f / GB_BLOCK); ol[n] += yl[n] * g; or_[n] += yr[n] * g; }
        sm_end(&s->dly_time, st); s->pk.lend = 2;
        return;
    }
    float lp0 = s->dly_lp[0], lp1 = s->dly_lp[1], mx = gb_clampf(s->dly_mix, 0.0f, 1.5f);
    GB_UNROLL4
    for (int n = 0; n < GB_BLOCK; n++) {                        /* 2. the echo out (its level: MIX); the feedback softened */
        ol[n] += yl[n] * mx; or_[n] += yr[n] * mx;
        lp0 += (yl[n] + GB_BIAS - lp0) * dmp1; lp1 += (yr[n] + GB_BIAS - lp1) * dmp1;
        yl[n] = lp0; yr[n] = lp1;
    }
    GB_UNROLL2
    for (int n = 0; n < GB_BLOCK; n++) {                        /* 3. in, crossed: left's echo feeds the right */
        d[2 * pos] = to16(dl[n] + yr[n] * fb);
        d[2 * pos + 1] = to16(dr[n] + yl[n] * fb);
        pos = (pos + 1u) & mask;
    }
    sm_end(&s->dly_time, st);
    s->dly_lp[0] = lp0; s->dly_lp[1] = lp1; s->dly_pos = pos;
}

/* The reverb: eight lines, a Householder matrix (energy-preserving), damping in each line. Every line is longer
 * than a block, so the block is done line by line: read the 64 outputs of each line (each in its own short loop,
 * its filter in a register), mix, then write the 64 inputs back to the same places. The same numbers as sample by
 * sample, without eight indexes to test and eight filters to keep in memory at every sample.
 * (3.16) No line is longer than before; what is new is read from the same memory:
 *   - four lines sway by up to REV_SWAY samples, each in its own quarter of a slow turn: the tail's resonances move
 *     instead of ringing at fixed pitches (1.4 cents at most: no vibrato);
 *   - each line is heard at a second point, inside it: twice the reflections, none of them in the feedback;
 *   - the two inputs keep their side (three quarters to their own lines), and lose their lowest octave;
 *   - a line's 16 bits are rounded with the error carried on, so a quiet tail fades instead of crackling out. */
#define REV_SWAY 16.0f
#define REV_HZ 0.7f
#define REV_TAP 0.6f                                        /* the second point's level, and what keeps the loudness */
#define REV_OUT 0.4288f                                     /* 0.5 / sqrt(1 + REV_TAP^2) */
static const uint16_t REV_T[8] = { 211, 389, 467, 293, 353, 599, 673, 431 };   /* the second points: samples from the line's end */
static float rev_y[8][GB_BLOCK] GB_LOWRAM;                  /* (written before read, each block) */
GB_HOT __attribute__((noinline)) static void rev_read(const int16_t *line, uint32_t pos, uint32_t len, float *lpp, float k, float *y)
{
    float lp = *lpp;
    int n = 0;
    while (n < GB_BLOCK) {                                     /* one or two runs: the wrap is between them */
        int run = (int)(len - pos) < GB_BLOCK - n ? (int)(len - pos) : GB_BLOCK - n;
        const int16_t *src = line + pos;
        GB_UNROLL4
        for (int j = 0; j < run; j++) { lp += (from16(src[j]) - lp) * k; y[n + j] = lp; }
        n += run; pos += (uint32_t)run; if (pos >= len) pos = 0;
    }
    *lpp = gb_flush(lp);                                       /* (no bias here: the lines' filters are heard, and what is
                                                                  heard reaches the master's filter: a trace of it kept that one busy) */
}
/* the same, read d0 .. d1 samples nearer than the line's end (0 .. REV_SWAY: far from what this block writes) */
GB_HOT __attribute__((noinline)) static void rev_sway(const int16_t *line, uint32_t pos, uint32_t len, float *lpp, float k, float *y, float d0, float d1)
{
    float lp = *lpp, d = d0, dd = (d1 - d0) * (1.0f / GB_BLOCK);
    for (int n = 0; n < GB_BLOCK; n++) {
        d += dd;
        uint32_t i = (uint32_t)d, a = pos + (uint32_t)n + i; if (a >= len) a -= len;
        uint32_t b = a + 1u; if (b >= len) b = 0;
        float x = from16(line[a]), f = d - (float)i;
        x += (from16(line[b]) - x) * f;
        lp += (x - lp) * k; y[n] = lp;
    }
    *lpp = gb_flush(lp);
}
GB_HOT __attribute__((noinline)) static void rev_tap(const int16_t *line, uint32_t pos, uint32_t len, float g, float *o)
{
    int n = 0;
    g *= 1.0f / 32767.0f;
    if (pos >= len) pos -= len;
    while (n < GB_BLOCK) {
        int run = (int)(len - pos) < GB_BLOCK - n ? (int)(len - pos) : GB_BLOCK - n;
        const int16_t *src = line + pos;
        GB_UNROLL4
        for (int j = 0; j < run; j++) o[n + j] += (float)src[j] * g;
        n += run; pos += (uint32_t)run; if (pos >= len) pos = 0;
    }
}
GB_HOT __attribute__((noinline)) static uint32_t rev_write(int16_t *line, uint32_t pos, uint32_t len, const float *y, const float *sum, const float *in, float g)
{
    int n = 0;
    float pk = 0.0f, err = 0.0f;
    for (int j = 0; j < GB_BLOCK; j += 4) pk = gb_maxf(pk, gb_maxf(gb_absf(y[j]), gb_absf(in[j])));
    int fine = pk > 3.0f / 32767.0f && pk < 0.03f;           /* (loud: not heard. The last bits go towards zero, as ever: to16) */
    while (n < GB_BLOCK) {
        int run = (int)(len - pos) < GB_BLOCK - n ? (int)(len - pos) : GB_BLOCK - n;
        int16_t *dst = line + pos;
        if (fine) {
            GB_UNROLL2
            for (int j = 0; j < run; j++) {
                float x = gb_clampf((y[n + j] - sum[n + j]) * g + in[n + j], -0.9999f, 0.9999f) * 32767.0f + err;
                int32_t i = (int32_t)(x + (x < 0.0f ? -0.5f : 0.5f));
                err = x - (float)i; dst[j] = (int16_t)i;
            }
        } else {
            GB_UNROLL4
            for (int j = 0; j < run; j++) dst[j] = to16((y[n + j] - sum[n + j]) * g + in[n + j]);
        }
        n += run; pos += (uint32_t)run; if (pos >= len) pos = 0;
    }
    return pos;
}
GB_HOT __attribute__((noinline)) static void reverb_block(gb_sound *s, const float *rl, const float *rr, float *ol, float *or_)
{
    float g = gb_clampf(s->rev_fb, 0.0f, 0.97f), k = 1.0f - gb_clampf(s->rev_damp, 0.0f, 0.95f);
    if (s->freeze) { g = 0.995f; k = 0.85f; }                   /* FREEZE: held (a little damping: it never rings) */
    float sum[GB_BLOCK], inp[GB_BLOCK], inm[GB_BLOCK];
    /* the sway; FREEZE brings it to rest on whole samples (an interpolated line would lose its highs) */
    float ph0 = s->rev_ph, ph1 = ph0 + REV_HZ * GB_BLOCK * GB_ISR, w0 = s->rev_depth;
    float w1 = s->freeze ? gb_maxf(w0 - 0.01f, 0.0f) : gb_minf(w0 + 0.01f, 1.0f);
    for (int i = 0; i < 8; i++) {
        if (i & 2) {                                            /* lines 2, 3, 6, 7: two for each side */
            float q = 0.25f * (float)((i & 1) + ((i & 4) >> 1));
            float d0 = 0.5f * REV_SWAY * w0 * (1.0f + gb_sin_turn(ph0 + q)), d1 = 0.5f * REV_SWAY * w1 * (1.0f + gb_sin_turn(ph1 + q));
            rev_sway(s->rev_line[i], s->rev_pos[i], s->rev_n[i], &s->rev_lp[i], k, rev_y[i], d0, d1);
        } else rev_read(s->rev_line[i], s->rev_pos[i], s->rev_n[i], &s->rev_lp[i], k, rev_y[i]);
    }
    s->rev_ph = ph1 >= 1.0f ? ph1 - 1.0f : ph1; s->rev_depth = w1;
    for (int i = 0; i < 8; i++)                                /* (before the lines are written) */
        rev_tap(s->rev_line[i], s->rev_pos[i] + REV_T[i], s->rev_n[i], (i & 4 ? -REV_OUT : REV_OUT) * REV_TAP, i & 1 ? or_ : ol);
    /* Keep the short accumulation loops. The two input buffers first
     * hold even/odd sums, consumed before writing the new line inputs. */
    GB_UNROLL4
    for (int n = 0; n < GB_BLOCK; n++) inp[n] = rev_y[0][n] + rev_y[2][n] + rev_y[4][n] + rev_y[6][n];
    GB_UNROLL4
    for (int n = 0; n < GB_BLOCK; n++) inm[n] = rev_y[1][n] + rev_y[3][n] + rev_y[5][n] + rev_y[7][n];
    float h0 = s->rev_hp[0], h1 = s->rev_hp[1];
    GB_UNROLL2
    for (int n = 0; n < GB_BLOCK; n++) {
        float even = inp[n], odd = inm[n], l = rl[n], r = rr[n];
        sum[n] = (even + odd) * 0.25f;                      /* 2/N */
        h0 += (l - h0) * 0.0156f; h1 += (r - h1) * 0.0156f; l -= h0; r -= h1;   /* (~110 Hz) */
        inp[n] = l * 0.525f + r * 0.175f; inm[n] = l * -0.175f - r * 0.525f;
        ol[n] += even * REV_OUT; or_[n] += odd * REV_OUT;
    }
    s->rev_hp[0] = gb_flush(h0); s->rev_hp[1] = gb_flush(h1);
    for (int i = 0; i < 8; i++)
        s->rev_pos[i] = rev_write(s->rev_line[i], s->rev_pos[i], s->rev_n[i], rev_y[i], sum, i & 1 ? inm : inp, g);
}

GB_HOT void fx_render(gb_sound *s, const float *dl, const float *dr, const float *rl, const float *rr, float *ol, float *or_)
{
    delay_block(s, dl, dr, ol, or_);
    reverb_block(s, rl, rr, ol, or_);
}
