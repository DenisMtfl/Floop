/* SPDX-License-Identifier: GPL-3.0-only
 * BRASS: trumpet, muted trumpet, trombone, French horn and tuba, from what real ones do. Included by engines.c.
 * brass_data.inc holds the measured levels of up to 40 harmonics of 21 recorded notes, each played soft to loud
 * (tools/mkbrass.py; CC0 recordings, VSCO-2 CE: no recording is in the firmware). A voice reads them at its own
 * harmonics' frequencies, so the bell's resonances stay where they are as the note moves, and between soft and loud
 * by how hard it is blown just now: the envelope, in dB, moves along the same axis as the player's breath. The highs
 * so come after the lows and leave before them, which is what makes brass brass.
 *   INST  BRIT how hard it is blown   BRTH air   BITE the tongue   SCOP the pitch below at the start
 *   VIB a late vibrato   PLAY 1..3 players   SPRD how far apart they are
 * What keeps it from being an organ (measured on the recordings: a held note's harmonics each move by 1 to 4 dB on
 * their own): eight slow random walks over the harmonics, a colour, a scoop and a loudness of its own for each note,
 * and between slurred notes the valve: the pitch bends over, the tone dips and opens again.
 * (3.17.2) With the recorded brass in the user slots (tools/mkbrasspack.py, sample.c: smp_brass) it plays that instead,
 * under the same knobs: brass_rec, below. Without it, the synthesis.
 * The harmonics are summed by Clenshaw's recurrence: one sine a sample, two products a harmonic, nothing above
 * 0.45 of the rate. */
#include "brass_data.inc"
#include "sample.h"
#define BR_SUB 16
#define BR_LIVE 0.110f                                       /* the walks' depth at the first harmonic, more a harmonic, at most (1/4 dB) */
#define BR_LIVEK 0.036f
#define BR_LIVEMAX 0.56f
#define BR_ALL 0.0080f                                      /* and of the whole tone (octaves) */
static const gb_pd brass_params[8] = {
    {0,BR_NINST-1,0}, {0,127,72}, {0,127,24}, {0,127,56}, {0,127,30}, {0,127,24}, {0,2,0}, {0,127,48}
};
GB_INLINE float br_rnd(uint32_t *s) { uint32_t r = *s; r ^= r << 13; r ^= r >> 17; r ^= r << 5; *s = r; return (float)(int32_t)r * (1.0f / 2147483648.0f); }

/* e to the -t / tau (r = 1 / tau), and 2^x: once in the code, not at each place */
GB_SMALL __attribute__((noinline)) static float br_x(float x) { return gb_exp2f(x); }
GB_SMALL __attribute__((noinline)) static float br_fall(float t, float tau) { return br_x(-1.4427f * t / tau); }
GB_INLINE float br_log2(float x)                    /* (within 0.01: the envelope as a level) */
{
    union { float f; uint32_t u; } w = { x };
    int e = (int)(w.u >> 23) - 127; w.u = (w.u & 0x7FFFFFu) | 0x3F800000u;
    return (float)e + (w.f - 1.0f) * (1.0f + 0.344f * (2.0f - w.f));
}

/* ---- the recordings. Each player reads a recording of his own (the next lower or higher one, at the same pitch), so a
 * section is three players and not one three times. A slur goes from one recording to the next: the new note's, its
 * tongue passed over, comes in as the old one goes out (the second reader). How hard it is blown tilts the tone around
 * 1.6 kHz; the vibrato is the lips': pitch, level and brightness together. */
GB_SMALL static int brass_zone(const gb_voice *v, const gb_patch *p, int j)
{
    int inst = gb_ev(p, 0), z = smp_brass(inst, (int)(v->pitch_tgt + 0.5f));
    if (!j || z < 0) return z;
    int a = smp_brass(inst, 0), n = smp_brass(inst, 127) - a + 1, w = n < 3 ? n : 3, at = gb_clampi(z - a - 1, 0, n - w);   /* (the three around it) */
    return a + at + (z - a - at + j) % w;
}
GB_SMALL __attribute__((noinline)) static int brass_rec(gb_voice *v, const gb_patch *p, const gb_mod *m, float *out)
{
    const float unit = 1.0f / 127.0f, bt = GB_BLOCK * GB_ISR;
    int np = gb_ev(p, 6) + 1;
    uint32_t *rng = &v->s.brass.rng;
    smp_rd *r = v->s.brass.u.r;
    float buf[GB_BLOCK], t = v->s.brass.t, spread = gb_ev(p, 7) * unit, old = v->s.brass.last;
    for (int i = 0; i < GB_BLOCK; i++) out[i] = 0.0f;
    if (!gb_flash_ok) return 1;                                /* (a save) */
    if (np == 1 && old >= 0.0f && gb_absf(v->pitch_tgt - old) > 0.5f) {      /* the slur */
        if (v->s.brass.slur <= 0.0f || r[1].ended) r[1] = r[0];
        v->s.brass.bp = old; v->s.brass.slur = 1.0f;
        smp_begin(&r[0], brass_zone(v, p, 0), 1100u);
        v->s.brass.t = t = gb_minf(t, 0.20f);
    }
    v->s.brass.last = v->pitch_tgt;
    v->s.brass.vib += (5.2f + 0.5f * v->s.brass.drift[1]) * bt;
    if (v->s.brass.vib >= 1.0f) v->s.brass.vib -= 1.0f;
    float vd = gb_ev(p, 5) * unit * gb_clampf((t - 0.28f) * 2.5f, 0.0f, 1.0f), vs = gb_sin_turn(v->s.brass.vib);
    float cents = 26.0f * vd * vs - 55.0f * gb_ev(p, 4) * unit * br_fall(t, 0.030f);
    /* the tone above 1.6 kHz: 0 dB at BRIT 100 and a firm touch */
    float hi = br_x(gb_clampf(((float)gb_ev(p, 1) + m->cut + m->shape - 164.0f) * (3.0f / 64.0f) + 2.4f * (v->vel - 0.8f) + 0.45f * vd * vs
                              + 1.2f * (gb_ev(p, 3) - 50) * unit * br_fall(t, 0.060f) + (v->eg == EG_REL ? 3.0f * (m->env1 - 1.0f) : 0.0f), -5.0f, 1.3f));
    float h0 = t > 0.0f ? v->s.brass.hi : hi, dh = (hi - h0) * (1.0f / GB_BLOCK), lp = v->s.brass.lp;
    v->s.brass.hi = hi;
    int alive = 0;
    for (int j = 0; j < (np == 1 ? 2 : np); j++) {
        float a0 = np == 1 ? 1.0f : np == 2 ? 0.70f : 0.60f, a1, at = m->pitch, sl = v->s.brass.slur;
        if (np > 1 && t < 0.016f * (float)j * (0.3f + spread)) { alive = 1; continue; }   /* (he comes in a little later) */
        if (r[j].ended || r[j].zone == 0xFFFF) continue;
        a1 = a0;
        if (np == 1) {                                          /* (24 ms from one note to the next, as loud all the way) */
            float s1 = gb_maxf(sl - 0.06f, 0.0f);
            a0 = gb_sin_turn(0.25f * (j ? sl : 1.0f - sl)); a1 = gb_sin_turn(0.25f * (j ? s1 : 1.0f - s1));
            if (j) { at += v->s.brass.bp - v->pitch_tgt; v->s.brass.slur = s1; if (sl <= 0.0f) { r[1].ended = 1; continue; } }
        }
        if (np > 1 || !j) v->s.brass.drift[j] = gb_flush(v->s.brass.drift[j] * 0.988f + br_rnd(rng) * 0.060f);
        float c = cents + 4.0f * v->s.brass.drift[j] + (j && np > 1 ? (j == 1 ? 12.0f : -10.0f) * spread : 0.0f);
        int n = smp_read(&r[j], smp_ratio(r[j].zone, at + c * 0.01f), 1, buf);
        a0 *= 1.0f + 0.10f * vd * vs; a1 *= 1.0f + 0.10f * vd * vs; a1 = (a1 - a0) * (1.0f / GB_BLOCK);
        for (int i = 0; i < n; i++) { out[i] += buf[i] * a0; a0 += a1; }
        alive |= !r[j].ended;
    }
    for (int i = 0; i < GB_BLOCK; i++) {
        float x = out[i] + GB_BIAS; lp += (x - lp) * 0.204f;
        out[i] = (lp + (x - lp) * h0) * 1.6f; h0 += dh;
    }
    v->s.brass.lp = lp; v->s.brass.t = gb_minf(t + bt, 60.0f);
    return alive;
}
GB_SMALL static void brass_start(gb_voice *v, const gb_patch *p, int fresh)
{
    if (fresh) v->s.brass.rec = smp_brass(gb_ev(p, 0), v->note) >= 0;
    if (v->s.brass.rec) {
        v->s.brass.rng = v->seed | 1u; v->s.brass.t = 0.0f; v->s.brass.slur = 0.0f; v->s.brass.last = v->pitch_tgt;
        if (fresh) v->s.brass.lp = 0.0f;
        for (int j = 0; j < 3; j++) {
            v->s.brass.drift[j] = br_rnd(&v->s.brass.rng);
            smp_begin(&v->s.brass.u.r[j], j <= gb_ev(p, 6) ? brass_zone(v, p, j) : -1, *(&v->s.brass.rng) >> 25);   /* (no two starts the same) */
        }
        return;
    }
    if (fresh) {
        v->s.brass.rng = v->seed | 1u;
        for (int j = 0; j < 3; j++) { v->s.brass.ph[j] = 0; v->s.brass.drift[j] = br_rnd(&v->s.brass.rng); }
        for (int k = 0; k < 12; k++) v->s.brass.live[k] = (int8_t)(br_rnd(&v->s.brass.rng) * (k < 8 ? 40.0f : 100.0f));
        for (int k = 0; k < BR_NH; k++) v->s.brass.u.amp[k] = 0.0f;
        v->s.brass.lp = v->s.brass.bp = 0.0f; v->s.brass.vib = 0.0f;
    }
    v->s.brass.t = 0.0f; v->s.brass.last = -1.0f; v->s.brass.slur = 0.0f;
}
static void brass_spread(gb_voice *v, uint32_t r) { if (v->s.brass.rec) return; for (int j = 0; j < 3; j++) v->s.brass.ph[j] += r * (uint32_t)(j + 1); }

/* the level (1/4 dB below the strongest) of a recorded note at x, in its harmonics */
GB_SMALL __attribute__((noinline)) static float br_at(const uint8_t *h, float x)
{
    if (x <= 1.0f) return (float)h[0];
    int i = (int)x;
    if (i >= BR_NH) return (float)h[BR_NH - 1] + (x - (float)BR_NH) * 6.0f;
    return (float)h[i - 1] + ((float)h[i] - (float)h[i - 1]) * (x - (float)i);
}
GB_SMALL static void brass_levels(float *a, int n, int inst, float note, float dyn, const int8_t *live)
{
    const br_inst *I = &br_insts[inst];
    int z = 0;
    while (z + 2 < I->nz && note >= (float)I->root[z + 1]) z++;
    float mz = gb_clampf((note - (float)I->root[z]) / (float)(I->root[z + 1] - I->root[z]), 0.0f, 1.0f);
    float d = gb_clampf(dyn, 0.0f, 1.25f) * (float)(I->nd - 1);
    int di = d >= (float)(I->nd - 1) ? I->nd - 2 : (int)d;
    float md = d - (float)di, soft = dyn < 0.0f ? -dyn : 0.0f;
    float r0 = br_x((note - (float)I->root[z]) * (1.0f / 12.0f)), r1 = br_x(gb_minf(note - (float)I->root[z + 1], 7.0f) * (1.0f / 12.0f));   /* (past its highest note the tone moves with it) */
    const uint8_t (*t)[BR_NH] = &br_level[I->first + z * I->nd + di];
    float sum = 1e-9f, least = 1e9f;
    for (int k = 0; k < n; k++) {
        float x0 = (float)(k + 1) * r0, x1 = (float)(k + 1) * r1;
        float s = br_at(t[0], x0) * (1.0f - mz) + br_at(t[I->nd], x1) * mz;
        float l = br_at(t[1], x0) * (1.0f - mz) + br_at(t[I->nd + 1], x1) * mz;
        float q = s + (l - s) * md + soft * (float)k * 10.0f;          /* (softer than the softest: darker still) */
        q += gb_minf(BR_LIVE + BR_LIVEK * (float)k, BR_LIVEMAX) * (float)(live[k & 7] + live[(3 * k + (k >> 3) + 1) & 7]) + 0.035f * (float)live[8 + (k & 3)];
        a[k] = q; least = gb_minf(least, q);
    }
    for (int k = 0; k < n; k++) {
        float q = a[k] - least;
        a[k] = q > 250.0f ? 0.0f : br_x(q * (-0.25f / 6.0206f));
        sum += a[k] * a[k];
    }
    float g = 0.30f * br_x((float)live[7] * BR_ALL) / gb_sqrtf(sum);
    for (int k = 0; k < n; k++) a[k] *= g;
}
static int brass_render(gb_voice *v, const gb_patch *p, const gb_mod *m, float *out)
{
    if (v->s.brass.rec) return brass_rec(v, p, m, out);
    const float unit = 1.0f / 127.0f, bt = GB_BLOCK * GB_ISR;
    int inst = gb_ev(p, 0), np = gb_ev(p, 6) + 1;
    uint32_t *rng = &v->s.brass.rng;
    int8_t *live = v->s.brass.live;
    for (int k = 0; k < 8; k++) {                              /* (within a twentieth of a second; the rounding is random too) */
        br_rnd(rng); uint32_t r = *rng;
        live[k] = (int8_t)(live[k] + (int)(r >> 29) * 2 - 7 - ((live[k] + (int)(r >> 3 & 31u)) >> 5));
    }
    /* a slur (LEGATO: the note changed under the same breath) */
    if (v->s.brass.last >= 0.0f && gb_absf(v->pitch_tgt - v->s.brass.last) > 0.5f) {
        v->s.brass.slur = gb_clampf(v->pitch_tgt - v->s.brass.last, -4.0f, 4.0f);
        v->s.brass.t = gb_minf(v->s.brass.t, 0.16f);         /* (the vibrato waits again) */
        for (int k = 8; k < 12; k++) live[k] = (int8_t)(br_rnd(rng) * 100.0f);
    }
    v->s.brass.last = v->pitch_tgt;
    float sl = v->s.brass.slur, dip0 = gb_minf(gb_absf(sl) * 0.6f, 1.0f); v->s.brass.slur = sl = gb_flush(sl * 0.93f); float dip = gb_minf(gb_absf(sl) * 0.6f, 1.0f);
    float t = v->s.brass.t, bite = gb_ev(p, 3) * unit, spread = gb_ev(p, 7) * unit;
    /* the vibrato comes in after a third of a second, as a player's does */
    float late = gb_clampf((t - 0.30f) * 2.2f, 0.0f, 1.0f), vd = gb_ev(p, 5) * unit * late;
    v->s.brass.vib += 5.3f * bt * (1.0f + 0.06f * v->s.brass.drift[0]);
    if (v->s.brass.vib >= 1.0f) v->s.brass.vib -= 1.0f;
    float vs = gb_sin_turn(v->s.brass.vib);
    /* how hard it is blown: BRIT and the touch, along the envelope (24 dB from soft to loud), the tongue's push */
    float e = gb_maxf(0.5f * (m->env0 + m->env1), 0.002f), lv = br_log2(e) * (6.0206f / 24.0f);
    float on = br_fall(t, 0.034f), push = br_fall(t, 0.090f);
    float dyn = ((float)gb_ev(p, 1) + m->cut + m->shape - 64.0f) * unit * (0.55f + 0.75f * v->vel) + lv
              - (0.60f - 0.35f * bite) * on + 0.30f * bite * (push - on) + 0.07f * vd * vs + 0.09f * v->s.brass.drift[1] + 0.0006f * (float)live[10] - 0.22f * dip
              - 0.16f * br_fall(t, 0.22f);          /* (the tone opens for a third of a second) */
    /* the harmonics that fit, then their levels, slewed in the block */
    float scoop = -(gb_ev(p, 4) * unit) * 130.0f * br_fall(t, 0.032f), cents = 22.0f * vd * vs - 22.0f * sl;
    int n = (int)(0.45f / gb_maxf(m->dt, 1e-5f)); n = n < 1 ? 1 : n > BR_NH ? BR_NH : n;
    float tgt[BR_NH], step[BR_NH], *a = v->s.brass.u.amp;
    brass_levels(tgt, n, inst, gb_clampf(m->pitch, 12.0f, 110.0f), dyn, live);
    for (int k = n; k < BR_NH; k++) tgt[k] = 0.0f;
    int top = 0;
    for (int k = 0; k < BR_NH; k++) {
        if (t == 0.0f && a[0] == 0.0f && k) a[k] = tgt[k];
        step[k] = (tgt[k] - a[k]) * (BR_SUB / (float)GB_BLOCK);
        if (a[k] > 3e-4f || tgt[k] > 3e-4f) top = k + 1;
    }
    if (t == 0.0f && a[0] == 0.0f) { a[0] = tgt[0]; step[0] = 0.0f; }
    /* the players (of two, one leads: as loud, they would cancel out for moments): their pitch never quite still, the others in a little after the first */
    uint32_t inc[3]; float pg[3];
    /* the note speaks: the column of air takes a tenth of a second to fill, less with a hard tongue */
    float sp = 0.80f * (1.0f - 0.75f * bite), g0 = (1.0f - sp * br_fall(t, 0.050f)) * (1.0f - 0.45f * dip0), g1 = (1.0f - sp * br_fall(t + bt, 0.050f)) * (1.0f - 0.45f * dip);
    float dg = (g1 - g0) * (1.0f / GB_BLOCK);
    for (int j = 0; j < np; j++) {
        v->s.brass.drift[j] = gb_flush(v->s.brass.drift[j] * 0.985f + br_rnd(rng) * 0.075f);
        float c = cents + scoop * (1.0f + 0.006f * (float)live[8 + j]) + 5.0f * v->s.brass.drift[j] + (j ? (j == 1 ? 13.0f : -11.0f) * spread : 0.0f);
        inc[j] = (uint32_t)(gb_minf(m->dt * br_x(c * (1.0f / 1200.0f)), 0.45f) * 4294967296.0f);
        pg[j] = np == 1 ? 1.0f : (np == 2 ? (j ? 0.50f : 0.92f) : 0.62f) * (j ? gb_clampf((t - 0.018f * (float)j * (0.3f + spread)) * 60.0f, 0.0f, 1.0f) : 1.0f);
    }
    /* the air: a noise around the bell's band, a puff at the start, under the note after it */
    float air = gb_ev(p, 2) * unit; air *= air * (0.30f + 1.30f * br_fall(t, 0.028f));
    float fc = gb_minf(6.2832f * br_insts[inst].air * GB_ISR, 0.6f), lp = v->s.brass.lp, bp = v->s.brass.bp;
    for (int o = 0; o < GB_BLOCK; o += BR_SUB) {
        float mix[BR_SUB];
        for (int i = 0; i < BR_SUB; i++) mix[i] = 0.0f;
        for (int k = 0; k < top; k++) a[k] += step[k];
        for (int j = 0; j < np; j++) {
            float c[BR_SUB], s[BR_SUB], b1[BR_SUB], b2[BR_SUB];
            uint32_t ph = v->s.brass.ph[j];
            /* from the half angle: 2 cos x = 2 - 4 sin^2(x/2) keeps its precision where all harmonics meet */
            for (int i = 0; i < BR_SUB; i++) {
                float h = gb_sin_u32(ph >> 1), q = gb_sin_u32((ph >> 1) + 0x40000000u);
                c[i] = 2.0f - 4.0f * h * h; s[i] = 2.0f * h * q; b1[i] = b2[i] = 0.0f; ph += inc[j];
            }
            v->s.brass.ph[j] = ph;
            for (int k = top - 1; k >= 0; k--) {
                float ak = a[k];
                for (int i = 0; i < BR_SUB; i++) { float b = ak + c[i] * b1[i] - b2[i]; b2[i] = b1[i]; b1[i] = b; }
            }
            for (int i = 0; i < BR_SUB; i++) mix[i] += b1[i] * s[i] * pg[j];
        }
        for (int i = 0; i < BR_SUB; i++) {
            bp += fc * (br_rnd(rng) - lp - 1.1f * bp); lp += fc * bp;
            out[o + i] = (mix[i] + air * bp * (0.5f + 2.0f * gb_absf(mix[i]))) * g0; g0 += dg;   /* (the lips let it through in time with the note) */
        }
    }
    for (int k = 0; k < BR_NH; k++) a[k] = k < top ? tgt[k] : 0.0f;
    v->s.brass.lp = gb_flush(lp); v->s.brass.bp = gb_flush(bp);
    v->s.brass.t = gb_minf(t + bt, 60.0f);
    return 1;
}
static const gb_engine gb_eng_brass = {
    "BRASS", brass_params, 6, 2, brass_start, brass_render, 0, brass_spread, 0
};
