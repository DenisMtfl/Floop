/* SPDX-License-Identifier: GPL-3.0-only
 * The guarantees of docs/ARCHITECTURE.md section 1, checked on the PC: each test fails if the guarantee breaks. */
#include "../engine/engine.h"
#include "../engine/output.h"
#include <stdio.h>
#include "../engine/sample.h"
#include "../engine/slice.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("  FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int16_t fxmem[GB_FX_MEM];
static gb_sound S;
static int32_t out[GB_BLOCK * 2];

static int16_t pmem[GB_PUNCH_MEM];
static gb_bus dbg_bus;
static void reset(void) { snd_init(&S, fxmem, pmem); }
static void va_patch(int t, float cut, float att, float rel)
{
    gb_patch *p = &S.trk[t].patch;
    gb_patch_default(p, ENG_VA); p->poly = 8;
    gb_patch_set(p, SP_E4, (int)(cut * 127.0f)); gb_patch_set(p, SP_E5, 13); gb_patch_set(p, SP_E2, 0);
    gb_patch_set(p, SP_ATK, (int)(att * 127.0f)); gb_patch_set(p, SP_DEC, 64); gb_patch_set(p, SP_SUS, 127); gb_patch_set(p, SP_REL, (int)(rel * 127.0f));
}
/* render n blocks; returns the largest sample-to-sample step of the float master (left), and the peak */
static float last_x;
static void run(int blocks, float *maxstep, float *peak)
{
    float ms = 0, pk = 0;
    for (int b = 0; b < blocks; b++) {
        snd_render(&S, out);
        for (int n = 0; n < GB_BLOCK; n++) {
            float x = snd_last_l[n];
            if (isnan(x)) { CHECK(0, "NaN in the output"); return; }
            float d = fabsf(x - last_x); if (d > ms) ms = d;
            if (fabsf(x) > pk) pk = fabsf(x);
            last_x = x;
        }
    }
    if (maxstep) *maxstep = ms;
    if (peak) *peak = pk;
}

/* G5: only a note's owner ends it; panic and owner_off leave nothing sounding */
static void owner_test(void)
{
    printf("G5 owners\n");
    reset(); va_patch(0, 0.6f, 0.0f, 0.1f);
    gb_owner key = GB_OWNER(OWN_KEY, 0), seq = GB_OWNER(OWN_SEQ, 0), midi = GB_OWNER(OWN_MIDI, 1);
    snd_note_on(&S, key, 0, 48, 1.0f);
    snd_note_off(&S, seq, 0, 48);                       /* the sequencer cannot end the key's note */
    run(2, 0, 0);
    CHECK(snd_voices(&S) == 1 && S.v[0].state == V_ON, "a key's note was ended by the sequencer");
    snd_note_off(&S, key, 0, 48);
    run(200, 0, 0);
    CHECK(snd_voices(&S) == 0, "the note did not end (%d voices)", snd_voices(&S));
    /* 10000 random events from four owners, then each owner lets go of everything */
    srand(1);
    gb_owner own[4] = { key, seq, midi, GB_OWNER(OWN_ARP, 0) };
    for (int i = 0; i < 10000; i++) {
        gb_owner o = own[rand() % 4]; int note = 36 + rand() % 24;
        if (rand() % 3) snd_note_on(&S, o, 0, note, 0.8f); else snd_note_off(&S, o, 0, note);
        if (i % 50 == 0) run(1, 0, 0);
    }
    for (int i = 0; i < 4; i++) snd_owner_off(&S, own[i]);
    run(400, 0, 0);
    CHECK(snd_voices(&S) == 0, "%d notes stuck after every owner let go", snd_voices(&S));
}

/* G2: a note played again on a sounding voice starts from silence, the old one fades: no click */
static void retrig_test(void)
{
    printf("G2 retrigger without a click\n");
    reset(); va_patch(0, 0.35f, 0.0f, 0.3f);              /* a dark, smooth tone */
    float steady, step, pk;
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, 45, 1.0f);
    run(60, 0, 0); run(60, &steady, &pk);
    float worst = 0;
    for (int i = 0; i < 20; i++) {
        snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, 45, 1.0f);  /* the same key again, the old note still sounding */
        run(8, &step, 0); if (step > worst) worst = step;
    }
    printf("  steady step %.4f, worst step at a retrigger %.4f (peak %.3f)\n", steady, worst, pk);
    CHECK(worst < steady * 1.6f + 1e-3f, "a retrigger made a step %.4f against %.4f", worst, steady);
    /* a stolen voice: 9 notes on a poly 8 track */
    reset(); va_patch(0, 0.35f, 0.0f, 0.5f); S.trk[0].patch.poly = 8;
    for (int i = 0; i < 8; i++) snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, 40 + i * 3, 0.7f);
    run(60, 0, 0); run(30, &steady, 0);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, 70, 0.7f);
    run(8, &step, 0);
    printf("  steal: steady %.4f, at the steal %.4f, tails cut %u\n", steady, step, S.tails_cut);
    CHECK(step < steady * 1.6f + 1e-3f, "a steal clicked: %.4f against %.4f", step, steady);
}

/* G3: a gain jump is smoothed */
static void zipper_test(void)
{
    printf("G3 smoothed gains\n");
    reset(); va_patch(0, 0.3f, 0.0f, 0.3f);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, 52, 1.0f);
    float steady, step;
    run(60, 0, 0); run(30, &steady, 0);
    sm_set(&S.trk[0].level, 0.0f);                        /* a mute, at once */
    run(4, &step, 0);
    CHECK(step < steady * 1.3f + 1e-3f, "the mute clicked: %.4f against %.4f", step, steady);
    S.trk[0].mute = 0; sm_set(&S.trk[0].level, 1.0f); sm_set(&S.trk[0].pan, 0.0f);
    run(4, &step, 0);
    CHECK(step < steady * 1.6f + 1e-3f, "unmute and pan clicked: %.4f against %.4f", step, steady);
}

/* G4: a protected track (the kick) is never stolen, however dense the rest */
static void steal_test(void)
{
    printf("G4 the kick survives a dense passage\n");
    reset(); va_patch(1, 0.6f, 0.0f, 1.0f); S.trk[1].patch.poly = 32;
    gb_patch *d = &S.trk[0].patch; gb_patch_default(d, ENG_DRUM); d->poly = 8; d->protect = 1;
    int kicks_cut = 0;
    for (int beat = 0; beat < 16; beat++) {
        snd_note_on(&S, GB_OWNER(OWN_SEQ, 0), 0, 0, 1.0f);         /* the kick */
        int kslot = -1; for (int i = 0; i < GB_NVOICE; i++) if (S.v[i].state != V_FREE && S.v[i].track == 0 && S.v[i].note == 0) kslot = i;
        for (int k = 0; k < 6; k++) { snd_note_on(&S, GB_OWNER(OWN_SEQ, 1), 1, 40 + (beat * 7 + k * 5) % 40, 0.8f); run(2, 0, 0); }
        if (kslot < 0 || S.v[kslot].track != 0 || S.v[kslot].note != 0 || S.v[kslot].state == V_FREE) kicks_cut++;
        run(10, 0, 0);
    }
    printf("  steals %u, kicks cut %d\n", S.steals, kicks_cut);
    CHECK(kicks_cut == 0, "%d kicks cut", kicks_cut);
}

/* G14: the load guard keeps the voices within its budget, fades without a click, spares the protected track */
static void guard_test(void)
{
    printf("G14 the load guard\n");
    reset(); va_patch(1, 0.6f, 0.0f, 0.9f); S.trk[1].patch.poly = 32;
    gb_patch *d = &S.trk[0].patch; gb_patch_default(d, ENG_DRUM); d->poly = 8; d->protect = 1;
    S.voice_cap = 6;
    snd_note_on(&S, GB_OWNER(OWN_SEQ, 0), 0, 0, 1.0f);                /* the kick */
    for (int k = 0; k < 12; k++) { snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, 48 + k, 0.8f); run(1, 0, 0); }
    CHECK(snd_voices(&S) <= 6, "%d voices over a budget of 6", snd_voices(&S));
    float steady, step;
    run(20, &steady, 0);
    int shed = 0; while (snd_voices(&S) > 2 && snd_shed(&S)) shed++;
    run(4, &step, 0);
    printf("  %d voices faded, step %.4f against %.4f\n", shed, step, steady);
    CHECK(step < steady * 1.6f + 1e-3f, "the guard clicked: %.4f against %.4f", step, steady);
    int kick = 0; for (int i = 0; i < GB_NVOICE; i++) if (S.v[i].state != V_FREE && S.v[i].track == 0) kick = 1;
    CHECK(kick, "the guard faded the protected kick before the others");
    S.voice_cap = 0;
}

/* G8: every note is higher than the one below, and in tune */
static void pitch_test(void)
{
    printf("G8 pitch 0..127\n");
    float prev = 0, worst = 0;
    for (int n = 0; n < 128; n++) {
        float f = gb_note_hz((float)n), ref = 440.0f * powf(2.0f, ((float)n - 69.0f) / 12.0f);
        float cents = 1200.0f * log2f(f / ref); if (fabsf(cents) > worst) worst = fabsf(cents);
        CHECK(f > prev, "note %d not above note %d", n, n - 1);
        prev = f;
    }
    printf("  worst error %.4f cents\n", worst);
    CHECK(worst < 0.05f, "pitch error %.3f cents", worst);
    float ws = 0;
    for (int i = 0; i < 1000; i++) { float t = (float)i / 1000.0f, e = fabsf(gb_sin_turn(t) - sinf(t * 6.2831853f)); if (e > ws) ws = e; }
    printf("  sine error %.2e\n", ws);
    CHECK(ws < 1e-5f, "sine error %.2e", ws);
}

/* UNISON: four voices at random phases about as loud as one */
static float rms_of(int uni)
{
    reset(); va_patch(0, 0.5f, 0.0f, 0.3f);
    if (uni > 1) { gb_patch_set(&S.trk[0].patch, SP_VOICE, VM_UNISON); S.trk[0].patch.poly = (uint8_t)uni; }
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, 48, 1.0f);
    run(40, 0, 0);
    double acc = 0; int n = 0;
    for (int b = 0; b < 200; b++) { snd_render(&S, out); for (int i = 0; i < GB_BLOCK; i++) { acc += 0.5 * (snd_last_l[i] * snd_last_l[i] + snd_last_r[i] * snd_last_r[i]); n++; } }
    return sqrtf((float)(acc / n));
}
static void unison_test(void)
{
    printf("UNISON level\n");
    float r1 = rms_of(1), r4 = rms_of(4), db = 20.0f * log10f(r4 / r1);
    printf("  one voice %.4f, four %.4f: %+.1f dB\n", r1, r4, db);
    CHECK(fabsf(db) < 3.0f, "unison is %+.1f dB from one voice", db);
    int n = 0; for (int i = 0; i < GB_NVOICE; i++) n += S.v[i].state == V_ON;
    CHECK(n == 4, "UNISON 4: %d voices", n);
}

static void output_test(void)
{
    printf("G1 output\n");
    reset(); va_patch(0, 0.4f, 0.0f, 0.9f);
    sm_jump(&S.trk[0].level, 0.0003f);                    /* about -75 dBFS */
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, 60, 1.0f);
    double err = 0; int n = 0;
    for (int b = 0; b < 300; b++) {
        snd_render(&S, out);
        for (int i = 0; i < GB_BLOCK; i++) { double e = fabs((double)out[2 * i] - (double)snd_last_l[i] * 8388607.0); if (e > err) err = e; n++; }
    }
    CHECK(err <= 0.5001, "conversion error %.3f LSB", err);
    reset();
    for (int t = 0; t < GB_NTRACK; t++) { va_patch(t, 1.0f, 0.0f, 0.5f); S.trk[t].patch.p[14] = 1.0f; sm_jump(&S.trk[t].level, 1.0f); }
    sm_jump(&S.master, 1.0f);
    for (int t = 0; t < GB_NTRACK; t++) for (int k = 0; k < 4; k++) snd_note_on(&S, GB_OWNER(OWN_KEY, t), t, 30 + k * 7, 1.0f);
    int32_t mx = 0;
    for (int b = 0; b < 200; b++) { snd_render(&S, out); for (int i = 0; i < 2 * GB_BLOCK; i++) { int32_t a = out[i] < 0 ? -out[i] : out[i]; if (a > mx) mx = a; } }
    printf("  loudest mix: peak %d of 8388607\n", mx);
    CHECK(mx <= 8388607, "the output wrapped (%d)", mx);
    /* silence after it all: no NaN, no denormal hiss, comes back to zero */
    snd_all_off(&S); float pk; run(200, 0, 0); run(4000, 0, &pk);
    printf("  after 6 s of silence: peak %.2e\n", pk);
    CHECK(pk < 1e-4f, "the silence is not silent (%.2e)", pk);
}

/* two cores: the voices split in two parts, each into its own bus, then mixed, give the one-core block (to float
 * rounding: the sums are in another order) */
static gb_sound S2;
static int16_t fxmem2[GB_FX_MEM];
static gb_bus B0, B1;
static int32_t split_run(int sends)
{
    snd_init(&S, fxmem, 0); snd_init(&S2, fxmem2, 0);
    gb_sound *ss[2] = { &S, &S2 };
    for (int k = 0; k < 2; k++) {
        gb_sound *x = ss[k];
        for (int t = 0; t < 3; t++) {
            gb_patch *q = &x->trk[t].patch; q->engine = t == 0 ? ENG_DRUM : ENG_VA; q->poly = 8; q->unison = t == 2 ? 3 : 1;
            for (int i = 0; i < GB_NPARAM; i++) q->p[i] = 0.3f + 0.04f * (float)i;   /* (the LFO on too) */
            q->p[SP_ITYPE] = q->p[SP_SLCR] = 0.0f;   /* (the SLICER's and the INSERT's state is the program's: one sound) */
            if (sends) { sm_jump(&x->trk[t].send_rev, 0.3f); sm_jump(&x->trk[t].send_dly, 0.2f); }
        }
    }
    int32_t o1[GB_BLOCK * 2], o2[GB_BLOCK * 2];
    int32_t worst = 0; int moved = 0;
    for (int b = 0; b < 600; b++) {
        if (b % 25 == 0) for (int k = 0; k < 2; k++) {
            gb_owner o = GB_OWNER(OWN_SEQ, 0);
            snd_note_on(ss[k], o, 0, b / 25 % 16, 0.9f);
            snd_note_on(ss[k], o, 1, 36 + b / 25 % 12, 0.8f);
            snd_note_on(ss[k], o, 2, 60 + b / 50 % 7, 0.7f);
            if (b >= 100) { snd_note_off(ss[k], o, 1, 36 + (b / 25 - 4) % 12); snd_note_off(ss[k], o, 2, 60 + (b / 50 - 2) % 7); }
        }
        snd_render(&S, o1);
        snd_render_voices(&S2, &B0, 0, 2); snd_render_voices(&S2, &B1, 1, 2); snd_mix(&S2, &B0, &B1, o2);
        for (int i = 0; i < 2 * GB_BLOCK; i++) { int32_t d = o1[i] - o2[i]; d = d < 0 ? -d : d; if (d > worst) worst = d; if (o1[i]) moved = 1; }
    }
    CHECK(moved, "the test made no sound");
    return worst;
}
static void split_test(void)
{
    printf("two cores: the block in two halves\n");
    int32_t dry = split_run(0), wet = split_run(1);
    printf("  largest difference: %d (dry), %d (with the effects) of 8388607\n", dry, wet);
    CHECK(dry <= 4, "the two-core block differs by %d", dry);   /* (sums in another order: a few LSB of 24 bits, -126 dB) */
    /* with the effects, a sum in another order can round a 16-bit line value the other way, and the feedback
     * carries it on: still far below hearing (-66 dB at most) */
    CHECK(wet <= 4096, "the two-core block with effects differs by %d", wet);
}

/* the LFO: a tremolo at 4 Hz makes the level breathe 4 times a second; at depth 0 the sound is as without it */
static double block_rms(const int32_t *o) { double a = 0; for (int j = 0; j < GB_BLOCK * 2; j++) { double v = o[j] / 8388608.0; a += v * v; } return a; }
static int lfo_render(int rate, int wave, int pit, int amp, double *rms, int nblk)
{
    snd_init(&S, fxmem, 0); sm_jump(&S.master, 1.0f);
    gb_patch *p = &S.trk[1].patch; gb_patch_default(p, ENG_VA); p->poly = 2;
    gb_patch_set(p, SP_E4, 115); gb_patch_set(p, SP_SUS, 127); gb_patch_set(p, SP_ATK, 0); gb_patch_set(p, SP_E2, 0);
    gb_patch_set(p, SP_LRATE, rate); gb_patch_set(p, SP_LWAVE, wave); gb_patch_set(p, SP_LPIT, pit); gb_patch_set(p, SP_LAMP, amp);
    sm_jump(&S.trk[1].level, 1.0f); sm_jump(&S.trk[1].send_rev, 0.0f); sm_jump(&S.trk[1].send_dly, 0.0f);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, 81, 0.8f);   /* (high: a block holds periods whole enough)*/
    int32_t o[GB_BLOCK * 2];
    for (int b = 0; b < nblk; b++) { snd_render(&S, o); rms[b] = block_rms(o); }
    return 0;
}
static void lfo_test(void)
{
    printf("LFO: tremolo, vibrato, off at depth 0\n");
    enum { NB = 44100 / GB_BLOCK };                        /* a second */
    static double a[NB], b[NB];
    int r4 = 0; while (gb_lfo_hz((float)r4) < 4.0f) r4++;               /* RATE for 4 Hz */
    lfo_render(r4, 0, 0, 127, a, NB);
    /* (the level over 8 blocks, ~12 ms: a 64-frame block alone is shorter than the note's period) */
    for (int i = 0; i + 8 <= NB; i++) { double t = 0; for (int j = 0; j < 8; j++) t += a[i + j]; a[i] = t; }
    for (int i = NB - 7; i < NB; i++) a[i] = a[NB - 8];
    /* count the level's dips: local minima well under the mean, after the attack */
    double mean = 0; for (int i = 100; i < NB; i++) mean += a[i]; mean /= (NB - 100);
    int dips = 0, below = 0; for (int i = 100; i < NB; i++) { int lo = a[i] < 0.4 * mean; if (lo && !below) dips++; below = lo; }
    CHECK(dips >= 3 && dips <= 5, "%d dips in a second at 4 Hz (want ~4)", dips);
    lfo_render(r4, 0, 0, 0, b, NB);
    static double bw[NB];
    for (int i = 0; i + 8 <= NB; i++) { double t = 0; for (int j = 0; j < 8; j++) t += b[i + j]; bw[i] = t; }
    double mx = 0, mn = 1e9; for (int i = 100; i + 8 <= NB; i++) { if (bw[i] > mx) mx = bw[i]; if (bw[i] < mn) mn = bw[i]; }
    CHECK(mx < mn * 1.5, "depth 0: the level steady (%.3g .. %.3g)", mn, mx);
    /* vibrato: the same note sounds different with it, and returns (no drift): compare against no LFO */
    static double c[NB];
    lfo_render(r4, 0, 20, 0, c, NB);
    int differ = 0; for (int i = 0; i < NB; i++) if (c[i] != b[i]) differ = 1;
    CHECK(differ, "the vibrato changed nothing");
}


/* MONO, LEGATO, GLIDE and PRIO: one note at a time; legato keeps its voice; the glide slides; let go, back */
static int on_voices(int t, int *note, uint32_t *age)
{
    int n = 0;
    for (int i = 0; i < GB_NVOICE; i++) if (S.v[i].state == V_ON && S.v[i].track == t) { n++; if (note) *note = S.v[i].note; if (age) *age = S.v[i].age; }
    return n;
}
static void mono_test(void)
{
    printf("voices: MONO, LEGATO, GLIDE, PRIO\n");
    gb_owner k = GB_OWNER(OWN_KEY, 0);
    int note; uint32_t a1, a2;
    reset(); va_patch(1, 0.8f, 0.0f, 0.2f); gb_patch_set(&S.trk[1].patch, SP_VOICE, VM_MONO);
    snd_note_on(&S, k, 1, 60, 0.8f); run(2, 0, 0);
    snd_note_on(&S, k, 1, 64, 0.8f); run(2, 0, 0);
    CHECK(on_voices(1, &note, &a1) == 1 && note == 64, "MONO: one voice, the new note (%d voices)", on_voices(1, 0, 0));
    snd_note_off(&S, k, 1, 64); run(1, 0, 0);
    CHECK(on_voices(1, &note, &a2) == 1 && note == 60 && a2 == a1, "MONO: let go, back to the held note, legato (SLOOP)");
    snd_note_off(&S, k, 1, 60); run(1, 0, 0);
    CHECK(on_voices(1, 0, 0) == 0, "MONO: all let go, released");
    reset(); va_patch(1, 0.8f, 0.0f, 0.2f); gb_patch_set(&S.trk[1].patch, SP_VOICE, VM_LEGATO);
    snd_note_on(&S, k, 1, 60, 0.8f); run(4, 0, 0); on_voices(1, 0, &a1);
    snd_note_on(&S, k, 1, 67, 0.8f); run(1, 0, 0);
    CHECK(on_voices(1, &note, &a2) == 1 && note == 67 && a2 == a1, "LEGATO: the same voice moved to the new note");
    float maxstep; run(1, &maxstep, 0);
    CHECK(maxstep < 0.2f, "LEGATO: no jump (%.3f)", maxstep);
    reset(); va_patch(1, 0.8f, 0.0f, 0.2f); gb_patch_set(&S.trk[1].patch, SP_VOICE, VM_LEGATO); gb_patch_set(&S.trk[1].patch, SP_GLIDE, 64);
    snd_note_on(&S, k, 1, 48, 0.8f); run(2, 0, 0);
    snd_note_on(&S, k, 1, 60, 0.8f); run(4, 0, 0);
    float pm = 0; for (int i = 0; i < GB_NVOICE; i++) if (S.v[i].state == V_ON) pm = S.v[i].pitch;
    CHECK(pm > 48.5f && pm < 59.5f, "GLIDE: on its way after 6 ms (%.2f)", pm);
    run(400, 0, 0);
    for (int i = 0; i < GB_NVOICE; i++) if (S.v[i].state == V_ON) pm = S.v[i].pitch;
    CHECK(fabsf(pm - 60.0f) < 0.01f, "GLIDE: there in the end (%.3f)", pm);
    reset(); va_patch(1, 0.8f, 0.0f, 0.2f); gb_patch_set(&S.trk[1].patch, SP_VOICE, VM_MONO); gb_patch_set(&S.trk[1].patch, SP_PRIO, PR_LOW);
    snd_note_on(&S, k, 1, 60, 0.8f); snd_note_on(&S, k, 1, 67, 0.8f); run(1, 0, 0);
    CHECK(on_voices(1, &note, 0) == 1 && note == 60, "PRIO LOW: the lowest sounds (%d)", note);
    snd_note_on(&S, k, 1, 55, 0.8f); run(1, 0, 0);
    CHECK(on_voices(1, &note, 0) == 1 && note == 55, "PRIO LOW: a lower one takes over (%d)", note);
    snd_owner_off(&S, k); run(1, 0, 0);
    CHECK(on_voices(1, 0, 0) == 0 && S.trk[1].mono_n == 0, "MONO: panic leaves nothing held");
}

/* the master bus: at zero, nothing changes (to the bit); each does what it says; the punch-ins come and go */
static void play_some(void)                    /* a bright saw chord on track 1 and a beat on track 3 */
{
    va_patch(1, 1.0f, 0.0f, 0.3f); sm_jump(&S.trk[1].level, 0.6f);
    S.trk[3].patch.engine = ENG_DRUM; sm_jump(&S.trk[3].level, 0.7f);
    gb_owner k = GB_OWNER(OWN_KEY, 0);
    snd_note_on(&S, k, 1, 48, 0.8f); snd_note_on(&S, k, 1, 55, 0.8f); snd_note_on(&S, k, 1, 64, 0.8f);
}
static double hf_energy(int blocks)            /* the sum of squared differences: the highs */
{
    double e = 0; float prev = 0;
    for (int b = 0; b < blocks; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) { float d = snd_last_l[n] - prev; e += d * d; prev = snd_last_l[n]; } }
    return e;
}
static double blk_rms(int blocks)
{
    double e = 0;
    for (int b = 0; b < blocks; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) e += snd_last_l[n] * snd_last_l[n]; }
    return sqrt(e / (blocks * GB_BLOCK));
}
static void master_test(void)
{
    printf("master: DUST, DUCK, the filters, the throws\n");
    static int32_t ref[200][GB_BLOCK * 2];
    reset(); sm_jump(&S.master, 1.0f); play_some();
    for (int b = 0; b < 200; b++) snd_render(&S, ref[b]);
    reset(); sm_jump(&S.master, 1.0f); play_some(); S.dust = 0.0f; S.duck = 0.0f; sm_jump(&S.mfilt, 0.0f);
    int same = 1; for (int b = 0; b < 200; b++) { snd_render(&S, out); if (memcmp(out, ref[b], sizeof out)) same = 0; }
    CHECK(same, "everything at zero: not the same sound");
    reset(); sm_jump(&S.master, 1.0f); play_some(); run(20, 0, 0); double h0 = hf_energy(200);
    reset(); sm_jump(&S.master, 1.0f); play_some(); sm_jump(&S.mfilt, -0.7f); run(20, 0, 0); double h1 = hf_energy(200);
    reset(); sm_jump(&S.master, 1.0f); play_some(); sm_jump(&S.trk[1].filt, -0.7f); run(20, 0, 0); double h2 = hf_energy(200);
    reset(); sm_jump(&S.master, 1.0f); play_some(); sm_jump(&S.mfilt, 0.7f); run(20, 0, 0); double r3 = blk_rms(200);
    reset(); sm_jump(&S.master, 1.0f); play_some(); run(20, 0, 0); double r0 = blk_rms(200);
    printf("  highs: %.3g open, %.3g master LP, %.3g track LP; level %.3g open, %.3g master HP\n", h0, h1, h2, r0, r3);
    CHECK(h1 < h0 * 0.1 && h2 < h0 * 0.1, "the low-pass did not take the highs");
    CHECK(r3 < r0 * 0.5, "the high-pass did not take the body");
    /* the filter swept from end to end: no click */
    reset(); sm_jump(&S.master, 1.0f); play_some(); run(10, 0, 0);
    float worst = 0, ms;
    for (int i = 0; i <= 40; i++) { sm_set(&S.mfilt, -1.0f + 0.05f * (float)i); run(4, &ms, 0); if (ms > worst) worst = ms; }
    CHECK(worst < 0.25f, "the filter swept: a step of %.3f", worst);
    reset(); sm_jump(&S.master, 1.0f); play_some(); S.dust = 1.0f; S.playing = 1; run(20, 0, 0);
    float pk; run(200, &ms, &pk);
    CHECK(pk > 0.01f && pk < 1.0f, "DUST: the sound goes on (peak %.3f)", pk);
    /* DUCK: the synths dip after a kick, and come back */
    reset(); sm_jump(&S.master, 1.0f); va_patch(1, 0.5f, 0.0f, 0.3f); sm_jump(&S.trk[1].level, 0.6f); S.trk[3].patch.engine = ENG_DRUM;
    sm_jump(&S.trk[3].level, 0.0f); S.duck = 1.0f; S.beat = 22050.0f;
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, 57, 0.8f); run(40, 0, 0);
    double before = blk_rms(20);
    snd_note_on(&S, GB_OWNER(OWN_SEQ, 3), 3, 0, 1.0f);
    double during = blk_rms(20); run(200, 0, 0); double after = blk_rms(20);
    printf("  DUCK: %.3g before, %.3g after the kick, %.3g later\n", before, during, after);
    CHECK(during < before * 0.5 && after > before * 0.8, "DUCK did not pump");
    /* the chorus: a send, so the dry centre gains a wide wet image (left and right differ) */
    reset(); sm_jump(&S.master, 1.0f); va_patch(1, 0.6f, 0.0f, 0.3f); sm_jump(&S.trk[1].level, 0.6f); sm_jump(&S.trk[1].send_cho, 1.0f);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, 57, 0.8f); run(60, 0, 0);
    double side = 0; for (int i = 0; i < 100; i++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) side += fabsf(snd_last_l[n] - snd_last_r[n]); }
    CHECK(side > 1.0, "the chorus made no stereo (%.3g)", side);
    /* the echo throw: no send, and still an echo while held */
    reset(); sm_jump(&S.master, 1.0f); va_patch(1, 0.6f, 0.0f, 0.02f); sm_jump(&S.trk[1].level, 0.6f);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, 57, 0.8f); run(20, 0, 0); snd_note_off(&S, GB_OWNER(OWN_KEY, 0), 1, 57); run(100, 0, 0);
    double dry = blk_rms(300);
    reset(); sm_jump(&S.master, 1.0f); va_patch(1, 0.6f, 0.0f, 0.02f); sm_jump(&S.trk[1].level, 0.6f); sm_set(&S.throw_dly, 1.0f);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, 57, 0.8f); run(20, 0, 0); snd_note_off(&S, GB_OWNER(OWN_KEY, 0), 1, 57); run(100, 0, 0);
    double thrown = blk_rms(300);
    CHECK(thrown > dry * 5 + 1e-4, "the echo throw made no echo (%.3g vs %.3g)", thrown, dry);
}
static void punch_test(void)
{
    printf("punch-ins: a loop repeats, all 27 come and go cleanly\n");
    /* LOOP 1/16 stopped: after its capture, the output repeats every 1/16 */
    reset(); sm_jump(&S.master, 1.0f); S.beat = 22050.0f; S.pk_fade = 0;
    va_patch(1, 0.7f, 0.0f, 0.02f); sm_jump(&S.trk[1].level, 0.6f); sm_jump(&S.trk[1].send_rev, 0.0f);
    gb_owner k = GB_OWNER(OWN_KEY, 0);
    static float o[400 * GB_BLOCK];
    int note = 40;
    snd_punch(&S, PK_LOOP16);
    for (int b = 0; b < 400; b++) {
        if (b % 7 == 0) { snd_note_off(&S, k, 1, note); note = 40 + (b * 5) % 24; snd_note_on(&S, k, 1, note, 0.8f); }
        snd_render(&S, out);
        for (int n = 0; n < GB_BLOCK; n++) o[b * GB_BLOCK + n] = snd_last_l[n];
    }
    uint32_t L = S.pk.len;
    double diff = 0, en = 0;
    for (int i = 14000; i < 14000 + 4000; i++) { if ((i % L) < 40 || (i % L) > L - 40) continue; diff += fabs(o[i] - o[i + L]); en += fabs(o[i]); }
    CHECK(L == 5512 && S.pk.stage == 2 && diff < en * 0.01, "LOOP 1/16: the 1/16 again (len %u, %.3g of %.3g)", L, diff, en);
    snd_punch(&S, -1); run(10, 0, 0);
    CHECK(S.pk.fx < 0 && S.pk.lend == 0, "LOOP let go: the delay's memory back");
    /* every effect: held 0.3 s, let go: no NaN, no click, back to rest */
    float worst = 0; int bad = -1, idle = 0;
    static float ref[200 * GB_BLOCK];
    for (int fx = -1; fx < PK_N; fx++) {
        reset(); sm_jump(&S.master, 1.0f); S.beat = 11025.0f;     /* (240 BPM: the echo heard within the window) */ S.grid = 0.0f; play_some(); sm_jump(&S.trk[1].send_rev, 0.3f); sm_jump(&S.trk[1].send_dly, 0.3f);
        snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 3, 0, 1.0f);
        run(60, 0, 0);
        float ms, pk, m = 0; double d = 0;
        snd_punch(&S, fx);
        for (int b = 0; b < 200; b++) {
            S.grid += GB_BLOCK; run(1, &ms, &pk); if (ms > m) m = ms;
            for (int n = 0; n < GB_BLOCK; n++) { if (fx < 0) ref[b * GB_BLOCK + n] = snd_last_l[n]; else d += fabs(snd_last_l[n] - ref[b * GB_BLOCK + n]); }
        }
        if (fx < 0) continue;
        if (d < 1.0) { idle++; printf("  effect %d changed nothing (%.3g)\n", fx, d); }
        snd_punch(&S, -1);
        for (int b = 0; b < 40; b++) { S.grid += GB_BLOCK; run(1, &ms, &pk); if (ms > m) m = ms; }
        if (S.pk.fx >= 0 || S.freeze || S.hist_stop || S.pk.lend) { CHECK(0, "punch-in %d did not come back to rest", fx); }
        if (m > worst) { worst = m; bad = fx; }
    }
    printf("  the largest step: %.3f (effect %d)\n", worst, bad);
    CHECK(!idle, "%d punch-ins changed nothing", idle);
    CHECK(worst < 0.6f, "a punch-in clicked: a step of %.3f (effect %d)", worst, bad);
}

/* every engine: notes low to high, every choice of its first parameters: no NaN, bounded, silent once released;
 * and what a voice costs here against the VA (the FM-1 is ~ the same ratio) */
#include <time.h>
static void engines_test(void)
{
    printf("engines: every one sounds, stays bounded, ends\n");
    for (int e = 0; e < ENG_N; e++) {
        if (e == ENG_DRUM) continue;
        float worst = 0; int bad = 0, stuck = 0;
        for (int trial = 0; trial < 12; trial++) {
            reset(); sm_jump(&S.master, 1.0f);
            gb_patch *p = &S.trk[1].patch; gb_patch_default(p, e);
            uint32_t r = 77u + (uint32_t)trial * 911u;
            for (int i = 0; i < SP_N; i++) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; p->p[i] = (float)(r >> 8) * (1.0f / 16777216.0f); }
            gb_patch_set(p, SP_ATK, 10); gb_patch_set(p, SP_DEC, 64); gb_patch_set(p, SP_SUS, 90); gb_patch_set(p, SP_REL, 40);
            gb_patch_set(p, SP_VOICE, trial % 4); gb_patch_set(p, SP_LSYNC, 0); gb_patch_set(p, SP_ESYNC, 0); gb_patch_set(p, SP_GLIDE, 20);
            sm_jump(&S.trk[1].level, 1.0f); sm_jump(&S.trk[1].send_rev, 0.0f); sm_jump(&S.trk[1].send_dly, 0.0f);
            int note = 24 + trial * 8;
            snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, note, 1.0f);
            for (int b = 0; b < 200; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) { float x = snd_last_l[n]; if (x != x) bad = 1; if (fabsf(x) > worst) worst = fabsf(x); } }
            snd_note_off(&S, GB_OWNER(OWN_KEY, 0), 1, note);
            for (int b = 0; b < 3000; b++) snd_render(&S, out);
            if (snd_voices(&S)) stuck++;
        }
        CHECK(!bad && !stuck, "%s: NaN %d, voices left %d", gb_engines[e]->name, bad, stuck);
        /* the cost: 16 voices, 2000 blocks */
        reset(); gb_patch *p = &S.trk[1].patch; gb_patch_default(p, e); p->poly = 16;
        gb_patch_set(p, SP_SUS, 127);
        for (int k = 0; k < 16; k++) snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, 40 + k * 2, 0.8f);
        clock_t t0 = clock(); for (int b = 0; b < 2000; b++) snd_render_voices(&S, &dbg_bus, 0, 1); double us = (double)(clock() - t0) / CLOCKS_PER_SEC * 1e6 / (2000.0 * 16.0);
        printf("  %-8s peak %.2f, a voice %.2f us a block\n", gb_engines[e]->name, worst, us);
    }
}


/* GRAIN: every set sounds (forwards, backwards, dense and long), bounded; silent while the flash window is off; a
 * third and a fourth track of GRAIN (two pools) stay silent without harm */
#include "../engine/sample.h"
static void grain_test(void)
{
    printf("grain: the sets, reversed, dense; the window off; four tracks\n");
    /* the bank's seek index: the decoder's state every 256 samples, as decoding from the zone's start gives it */
    int seekbad = 0, nz = 0;
    for (int set = 0; set < smp_nsets(); set++) {
        const smp_set *st = smp_set_at(set);
        for (int zi = st->z0; zi < st->z0 + st->nz; zi++, nz++) {
            const smp_zone *z = smp_zone_at(zi); const uint8_t *d = smp_data() + z->off;
            int pr = 0, ix = 0;
            for (uint32_t k = 0; k < z->n; k++) {
                if (!(k & ((1u << SMP_SEEK_SHIFT) - 1u))) { uint32_t e = smp_seek(zi, k >> SMP_SEEK_SHIFT); if ((int16_t)(e & 0xFFFF) != pr || (int)(e >> 16) != ix) seekbad++; }
                uint32_t b = d[k >> 1], c = (k & 1u) ? b >> 4 : b & 15u; int stp = smp_ima_step[ix], vd = stp >> 3;
                vd += (c & 4u ? stp : 0) + (c & 2u ? stp >> 1 : 0) + (c & 1u ? stp >> 2 : 0);
                pr += (c & 8u) ? -vd : vd; pr = pr < -32768 ? -32768 : pr > 32767 ? 32767 : pr;
                ix += smp_ima_idx[c & 7u]; ix = ix < 0 ? 0 : ix > 88 ? 88 : ix;
            }
        }
    }
    CHECK(nz > 40 && !seekbad, "the seek index: %d zones, %d wrong points", nz, seekbad);
    float lo = 1e9f, hi = 0.0f; int nan = 0;
    for (int set = 0; set < 8; set++)
        for (int mode = 0; mode < 3; mode++) {
            reset(); sm_jump(&S.master, 1.0f); sm_jump(&S.trk[1].level, 1.0f);
            gb_patch *p = &S.trk[1].patch; gb_patch_default(p, ENG_GRAIN);
            gb_patch_set(p, SP_E0, set); gb_patch_set(p, SP_SUS, 127);
            if (mode == 1) gb_patch_set(p, SP_E6, 127);                               /* RAND: half backwards, detuned */
            if (mode == 2) { gb_patch_set(p, SP_E2, 127); gb_patch_set(p, SP_E3, 127); gb_patch_set(p, SP_E4, 24); }
            int note = set == 7 ? 38 : 60;
            snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, note, 1.0f);
            double a = 0; float pk = 0;
            for (int b = 0; b < 400; b++) {
                snd_render(&S, out);
                for (int n = 0; n < GB_BLOCK; n++) { float x = snd_last_l[n]; if (x != x) nan = 1; if (b >= 100) a += (double)x * x; if (fabsf(x) > pk) pk = fabsf(x); }
            }
            float r = (float)sqrt(a / (300.0 * GB_BLOCK));
            if (r < lo) lo = r;
            if (pk > hi) hi = pk;
        }
    printf("  rms at least %.4f, peak %.3f\n", lo, hi);
    CHECK(!nan && lo > 0.002f && hi < 4.0f, "grain: NaN %d, the quietest %.4f, the peak %.3f", nan, lo, hi);
    /* the window off: nothing read, silence; back on: it sounds again */
    reset(); gb_patch_default(&S.trk[1].patch, ENG_GRAIN); gb_patch_set(&S.trk[1].patch, SP_SUS, 127);
    sm_jump(&S.trk[1].send_rev, 0.0f); sm_jump(&S.trk[1].send_dly, 0.0f); sm_jump(&S.trk[1].send_cho, 0.0f);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, 60, 1.0f);
    for (int b = 0; b < 100; b++) snd_render(&S, out);
    gb_flash_ok = 0;
    for (int b = 0; b < 20; b++) snd_render(&S, out);
    double off = 0; for (int b = 0; b < 20; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) off += fabs(snd_last_l[n]); }
    gb_flash_ok = 1;
    double on = 0; for (int b = 0; b < 200; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) on += fabs(snd_last_l[n]); }
    CHECK(off < 1e-3 && on > 1.0, "grain: the window off %.4g, back on %.4g", off, on);
    /* four tracks of GRAIN at once */
    reset(); nan = 0;
    for (int t = 0; t < 4; t++) { gb_patch_default(&S.trk[t].patch, ENG_GRAIN); gb_patch_set(&S.trk[t].patch, SP_SUS, 127); snd_note_on(&S, GB_OWNER(OWN_KEY, 0), t, 48 + 5 * t, 1.0f); }
    for (int b = 0; b < 300; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) if (snd_last_l[n] != snd_last_l[n]) nan = 1; }
    CHECK(!nan, "grain: four tracks");
}

/* the kits: every sound of every kit sounds, bounded, and ends; the kits about as loud as each other (SLOOP measured
 * its trims); the closed hat ends the open one; a kit at hand during a save */
static void kits_test(void)
{
    printf("kits: %d, their 16 sounds\n", GB_NKITS);
    float worst = 0.0f, lo = 1e9f, hi = -1e9f; int nan = 0, silent = 0, stuck = 0, klo = 0, khi = 0;
    for (int kit = 0; kit < GB_NKITS; kit++) {
        if (kit >= GB_KIT_USR && kit < GB_KIT_SYN) continue;   /* (the user slots' kits: empty here) */
        double e = 0;                                   /* (the loudness: the sounds' peaks, as SLOOP levels its kits) */
        for (int l = 0; l < 16; l++) {
            reset(); sm_jump(&S.master, 1.0f); sm_jump(&S.trk[3].level, 1.0f);
            sm_jump(&S.trk[3].send_rev, 0.0f); sm_jump(&S.trk[3].send_dly, 0.0f); sm_jump(&S.trk[3].send_cho, 0.0f);
            gb_patch *p = &S.trk[3].patch; gb_patch_default(p, ENG_DRUM); gb_patch_set(p, SP_E0, kit);
            snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 3, l, 1.0f);
            snd_note_off(&S, GB_OWNER(OWN_KEY, 0), 3, l);
            double a = 0; float pk = 0.0f;
            for (int b = 0; b < 4200; b++) {
                snd_render(&S, out);
                for (int n = 0; n < GB_BLOCK; n++) { float x = snd_last_l[n]; if (x != x) nan = 1; if (fabsf(x) > pk) pk = fabsf(x); if (b < 350) a += (double)x * x; }
                if (b > 200 && !snd_voices(&S)) break;
            }
            if (snd_voices(&S)) { stuck++; printf("  kit %d sound %d still sounds after 6 s\n", kit, l); }
            if (a < 1e-6) { silent++; printf("  kit %d sound %d silent\n", kit, l); }
            if (pk > worst) worst = pk;
            e += 20.0 * log10(pk + 1e-9) / 16.0;
        }
        float db = (float)e;
        if (getenv("KITS")) printf("  %-8s %.1f dB\n", gb_dkit_names[kit], db);
        if (db < lo) { lo = db; klo = kit; }
        if (db > hi) { hi = db; khi = kit; }
    }
    printf("  peak %.2f; the kits' loudness %.1f dB (%s) .. %.1f dB (%s)\n", worst, lo, gb_dkit_names[klo], hi, gb_dkit_names[khi]);
    CHECK(!nan && !silent && !stuck && worst < 1.5f, "kits: NaN %d, silent %d, stuck %d, peak %.2f", nan, silent, stuck, worst);
    CHECK(hi - lo < 6.0f, "kits: %.1f dB between the quietest and the loudest", hi - lo);
    /* the choke */
    reset(); gb_patch_default(&S.trk[3].patch, ENG_DRUM);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 3, 5, 1.0f);
    for (int b = 0; b < 10; b++) snd_render(&S, out);
    int before = snd_voices(&S);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 3, 4, 1.0f);
    for (int b = 0; b < 40; b++) snd_render(&S, out);
    int open = 0; for (int i = 0; i < GB_NVOICE; i++) if (S.v[i].state != V_FREE && S.v[i].note == 5) open = 1;
    CHECK(before == 1 && !open, "the closed hat did not end the open one");
    /* a save: the kit at hand plays on */
    reset(); gb_patch_default(&S.trk[3].patch, ENG_DRUM); gb_patch_set(&S.trk[3].patch, SP_E0, 9);
    for (int b = 0; b < 4; b++) snd_render(&S, out);
    gb_flash_ok = 0;
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 3, 2, 1.0f);
    double a = 0; for (int b = 0; b < 100; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) a += fabs(snd_last_l[n]); }
    gb_flash_ok = 1;
    CHECK(a > 1.0, "a synthesised kit fell silent during a save (%.3g)", a);
}

/* the INSERT: every type changes the sound, bounded, and OFF / MIX 0 is the dry track bit for bit; the SLICER: GATE
 * closes the '.' steps on the transport's grid, STUT repeats the live step in them */
static float tfx_play(int ity, int mix, int slcr, int pat, float *step_rms, float *ref)
{
    reset(); sm_jump(&S.master, 1.0f); va_patch(1, 0.6f, 0.0f, 0.3f); sm_jump(&S.trk[1].level, 1.0f);
    sm_jump(&S.trk[1].send_rev, 0.0f); sm_jump(&S.trk[1].send_dly, 0.0f); sm_jump(&S.trk[1].send_cho, 0.0f);
    gb_patch *p = &S.trk[1].patch;
    gb_patch_set(p, SP_SUS, 127); gb_patch_set(p, SP_ITYPE, ity); gb_patch_set(p, SP_IMIX, mix);
    gb_patch_set(p, SP_SLCR, slcr); gb_patch_set(p, SP_SLPAT, pat); gb_patch_set(p, SP_SLRATE, 1);
    S.beat = 22050.0f; S.grid = 0.0f; S.bar = 0;                /* 120 BPM: a 1/16 step = 5512.5 frames */
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, 48, 1.0f);
    float worst = 0.0f, d = 0.0f; double e[16] = { 0 };
    for (int b = 0; b < 1378; b++) {                           /* a bar */
        snd_render(&S, out);
        for (int n = 0; n < GB_BLOCK; n++) {
            float x = snd_last_l[n]; int f = b * GB_BLOCK + n;
            if (x != x || fabsf(x) > worst) worst = x != x ? 99.0f : fabsf(x);
            if (ref) { if (step_rms == 0) ref[f] = x; else d = gb_maxf(d, fabsf(x - ref[f])); }
            e[(int)((float)f / 5512.5f) & 15] += (double)x * x;
        }
        S.grid += GB_BLOCK; if (S.grid >= 4.0f * S.beat) { S.grid -= 4.0f * S.beat; S.bar++; }
    }
    if (step_rms) for (int k = 0; k < 16; k++) step_rms[k] = (float)sqrt(e[k] / 5512.5);
    return ref && step_rms ? d : worst;
}
static float tfx_ref[1378 * GB_BLOCK];
static void tfx_test(void)
{
    printf("insert and slicer\n");
    float st[16];
    tfx_play(0, 127, 0, 1, 0, tfx_ref);                         /* the dry track */
    float off = tfx_play(0, 127, 0, 1, st, tfx_ref), mix0 = tfx_play(1, 0, 0, 1, st, tfx_ref);
    CHECK(off == 0.0f && mix0 == 0.0f, "INSERT OFF / MIX 0 changed the track (%g %g)", off, mix0);
    int idle = 0; float worst = 0.0f;
    for (int ty = 1; ty <= 8; ty++) {
        float dd = tfx_play(ty, 127, 0, 1, st, tfx_ref), pk = tfx_play(ty, 127, 0, 1, 0, 0);
        if (dd < 0.01f) { idle++; printf("  insert %d changed nothing (%g)\n", ty, dd); }
        if (pk > worst) worst = pk;
    }
    CHECK(!idle && worst < 3.0f, "INSERT: %d types idle, peak %.2f", idle, worst);
    /* GATE, pattern 7 (x...x...x...x...) */
    tfx_play(0, 127, 1, 7, st, 0);
    float open = (st[0] + st[4] + st[8] + st[12]) * 0.25f, shut = (st[2] + st[6] + st[10] + st[14]) * 0.25f;
    printf("  GATE: open steps %.3f, closed %.4f\n", open, shut);
    CHECK(open > 0.05f && shut < open * 0.02f, "GATE: open %.3f closed %.4f", open, shut);
    /* STUT, pattern 6 (xxxx....xxxx....): the '.' steps hear the repeat, as loud as the live sound about */
    extern uint32_t tfx_decodes; tfx_decodes = 0;
    tfx_play(0, 127, 2, 6, st, 0);
    float live = (st[1] + st[2] + st[3]) / 3.0f, rep = (st[5] + st[6] + st[7]) / 3.0f;
    printf("  STUT: live %.3f, repeated %.3f; %u decodes in the bar (%u frames)\n", live, rep, tfx_decodes, 1378u * GB_BLOCK);
    CHECK(tfx_decodes < 1378u * GB_BLOCK, "STUT: the repeat decoded %u samples for a bar of %u frames (it must be about half)", tfx_decodes, 1378u * GB_BLOCK);
    CHECK(rep > live * 0.5f && rep < live * 1.5f, "STUT: live %.3f repeated %.3f", live, rep);
}

/* FM6's bank: a packed voice (the classic 128 bytes) read back as the patch it was packed from, and played */
#include "../engine/fm6.h"
static void fm6_bank_test(void)
{
    printf("fm6 bank: a packed voice\n");
    const fm6_patch *f = &fm6_factory[3]; uint8_t m[128]; memset(m, 0, sizeof m);
    for (int k = 0; k < 6; k++) {
        uint8_t *b = m + 17 * (5 - k); const fm6_op *o = &f->op[k];
        for (int j = 0; j < 4; j++) { b[j] = o->r[j]; b[4 + j] = o->l[j]; }
        b[8] = o->bp; b[9] = o->ld; b[10] = o->rd; b[11] = (uint8_t)(o->lc | o->rc << 2); b[12] = (uint8_t)(o->rs | o->det << 3);
        b[13] = (uint8_t)(o->ams | o->kvs << 2); b[14] = o->ol; b[15] = (uint8_t)(o->mode | o->fc << 1); b[16] = o->ff;
    }
    for (int j = 0; j < 4; j++) { m[102 + j] = f->pr[j]; m[106 + j] = f->pl[j]; }
    m[110] = (uint8_t)(f->alg - 1); m[111] = (uint8_t)(f->fb | f->oks << 3); m[112] = f->lfs; m[113] = f->lfd; m[114] = f->lpmd; m[115] = f->lamd;
    m[116] = (uint8_t)(f->lks | f->lfw << 1 | f->lpms << 4); m[117] = f->trnsp;
    fm6_user_set(1, 8 + 4, m);
    fm6_patch g = fm6_user[1]; g.name = f->name;
    CHECK(!memcmp(&g, f, sizeof g) && fm6_user_id[1] == 12, "FM6: the packed voice differs from its patch");
    reset(); gb_patch *p = &S.trk[1].patch; gb_patch_default(p, ENG_FM6); gb_patch_set(p, SP_E7, 12);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, 60, 1.0f);
    double a = 0; for (int b = 0; b < 200; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) a += fabs(snd_last_l[n]); }
    CHECK(a > 1.0, "FM6: the bank voice is silent");
}

/* the user slots (SLOOP's USR1..4): a slot made from the bank's piano and kit zones; SAMPLE, GRAIN and a user kit
 * play it */
static uint8_t uslot[SMP_USR_SIZE];
static double play_rms(int eng, int e0, int t, int note, int blocks)
{
    reset(); sm_jump(&S.master, 1.0f); sm_jump(&S.trk[t].level, 1.0f);
    gb_patch *p = &S.trk[t].patch; gb_patch_default(p, eng); gb_patch_set(p, SP_E0, e0); gb_patch_set(p, SP_SUS, 127);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), t, note, 1.0f);
    double a = 0; for (int b = 0; b < blocks; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) a += (double)snd_last_l[n] * snd_last_l[n]; }
    return sqrt(a / (blocks * (double)GB_BLOCK));
}
/* (3.4.2, issue #25) a drum sound's own level: -6 dB is half as loud, the others not changed; its decay kept; an old
 * byte (decay alone) reads level 0 */
static double drum_rms(int lane, int lev)
{
    reset(); sm_jump(&S.master, 1.0f); sm_jump(&S.trk[0].level, 1.0f);
    gb_patch *p = &S.trk[0].patch; gb_patch_default(p, ENG_DRUM); p->poly = 8; p->ddec[lane] = gb_dpack(-1, lev);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, lane, 0.2f);   /* (soft: under the master's limiter) */
    double a = 0; for (int b = 0; b < 60; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) a += (double)snd_last_l[n] * snd_last_l[n]; }
    return sqrt(a / (60.0 * GB_BLOCK));
}
static void drum_level_test(void)
{
    printf("a drum sound's own level (#25)\n");
    int ok = 1;
    for (int d = -4; d <= 3; d++) for (int l = GB_DLEV_MIN; l <= GB_DLEV_MAX; l++) { int8_t b = gb_dpack(d, l); if (GB_DDEC(b) != d || gb_dlev(b) != l) ok = 0; }
    for (int d = -4; d <= 3; d++) if (gb_dlev((int8_t)d) != 0 || GB_DDEC((int8_t)d) != d) ok = 0;
    CHECK(ok, "the decay and level don't pack and unpack");
    double a = drum_rms(2, 0), b = drum_rms(2, -6), c = drum_rms(0, 0);
    CHECK(a > 1e-4 && fabs(b / a - 0.501) < 0.03, "the snare at -6 dB: %.3f of its level", a > 0 ? b / a : 0.0);
    reset(); sm_jump(&S.master, 1.0f); sm_jump(&S.trk[0].level, 1.0f);
    gb_patch *q = &S.trk[0].patch; gb_patch_default(q, ENG_DRUM); q->poly = 8; q->ddec[0] = gb_dpack(-1, 0); q->ddec[2] = gb_dpack(-1, -12);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, 0, 0.2f);
    double k = 0; for (int i = 0; i < 60; i++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) k += (double)snd_last_l[n] * snd_last_l[n]; }
    k = sqrt(k / (60.0 * GB_BLOCK));
    CHECK(c > 1e-4 && fabs(k / c - 1.0) < 0.01, "the kick changed with the snare's level (%.3f)", c > 0 ? k / c : 0.0);
}
/* 3.3.6: a note's pitch, from the output's autocorrelation (the strongest lag past the first dip) */
static double pitch_of(int eng, int e0, int note)
{
    static float o[72 * GB_BLOCK];   /* (4.0.9, issue #10, davydegravy: 72 blocks: the autocorrelation reads up to 16 + 32 blocks + 1200 samples) */
    reset(); sm_jump(&S.master, 1.0f); sm_jump(&S.trk[1].level, 1.0f);
    gb_patch *p = &S.trk[1].patch; gb_patch_default(p, eng); gb_patch_set(p, SP_E0, e0); gb_patch_set(p, SP_SUS, 127);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, note, 1.0f);
    for (int b = 0; b < 72; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) o[b * GB_BLOCK + n] = snd_last_l[n]; }
    const float *x = o + 16 * GB_BLOCK; int N = 32 * GB_BLOCK, best = 0; double bv = -1e9, r0 = 0;
    for (int i = 0; i < N; i++) r0 += (double)x[i] * x[i];
    static double R[1200]; int dipped = 0, d0 = 0;
    for (int l = 20; l < 1200; l++) { double r = 0; for (int i = 0; i < N; i++) r += (double)x[i] * x[i + l]; R[l] = r; if (!dipped && r < 0.2 * r0) { dipped = 1; d0 = l; } if (dipped && r > bv) bv = r; }
    for (int l = d0 + 1; dipped && l < 1199; l++) if (R[l] > 0.85 * bv && R[l] >= R[l - 1] && R[l] >= R[l + 1]) { best = l; break; }   /* (the first strong peak: no octave below) */
    return best ? 44100.0 / best : 0;
}
static void usr_test(void)
{
    {   /* SAMPLE and GRAIN read a zone's rate alike: the same note, the same pitch (GRAIN was 1.49 x too high) */
        double fs = pitch_of(ENG_SAMPLE, 0, 57), fg = pitch_of(ENG_GRAIN, 0, 57);
        printf("  A3: SAMPLE %.1f Hz, GRAIN %.1f Hz\n", fs, fg);
        CHECK(fs > 0 && fg > 0 && fabs(fg / fs - 1.0) < 0.03 && fabs(fs / 220.0 - 1.0) < 0.03, "GRAIN's pitch is not SAMPLE's (%.1f, %.1f Hz)", fg, fs);
    }
    printf("user slots\n");
    memset(uslot, 0xFF, sizeof uslot);
    const smp_set *pn = smp_set_at(0); int kit = -1;
    for (int i = 0; i < smp_nsets(); i++) if (smp_set_at(i)->kind == SK_KIT) kit = i;
    int zs[2] = { pn->z0, -1 };
    for (int i = 0; i < smp_set_at(kit)->nz; i++) { const smp_zone *z = smp_zone_at(smp_set_at(kit)->z0 + i); if (36 >= z->lo && 36 <= z->hi) zs[1] = smp_set_at(kit)->z0 + i; }
    uint32_t off = 0;
    memcpy(uslot, "FSMP", 4); uslot[4] = 1; uslot[5] = 0; uslot[6] = 2; memcpy(uslot + 8, "MYSET\0\0\0", 8);
    for (int i = 0; i < 2; i++) {
        smp_zone z = *smp_zone_at(zs[i]); uint32_t nb = (z.n + 1u) / 2u;
        if (nb > 30000u) { z.n = 60000u; nb = 30000u; if (z.le >= z.n) z.le = z.ls = z.n - 1u; }
        memcpy(uslot + 512 + off, smp_data() + z.off, nb); z.off = off; off += nb;
        if (i == 0) { z.lo = 48; z.hi = 100; } else { z.lo = 36; z.hi = 36; }
        memcpy(uslot + 32 + 28 * i, &z, 28);
    }
    uslot[16] = (uint8_t)off; uslot[17] = (uint8_t)(off >> 8); uslot[18] = (uint8_t)(off >> 16); uslot[19] = 0;
    smp_user_scan(1, uslot);
    char nm[9];
    CHECK(smp_user_nz(1) == 2 && !strcmp(smp_user_name(1, nm), "MYSET"), "the user slot was not taken (%d)", smp_user_nz(1));
    double a = play_rms(ENG_SAMPLE, smp_nsets() + 1, 1, 60, 200);
    double g = play_rms(ENG_GRAIN, smp_nsets() + 1, 1, 60, 600);
    double k = play_rms(ENG_DRUM, GB_KIT_USR + 1, 3, 0, 200);   /* (the kick key: GM 36) */
    double k0 = play_rms(ENG_DRUM, GB_KIT_USR + 1, 3, 2, 200);  /* (the snare: none in the slot) */
    printf("  SAMPLE %.4f, GRAIN %.4f, kit: kick %.4f, snare %.6f\n", a, g, k, k0);
    CHECK(a > 0.01 && g > 0.005 && k > 0.01 && k0 < 1e-6, "the user slot: SAMPLE %.4f GRAIN %.4f kick %.4f snare %.6f", a, g, k, k0);
    smp_user_scan(1, 0);
}

/* SLICE: BREAK's hits found; each slice sounds and ends at its length; ONE ignores the release, GATE does not; LOOP
 * repeats; a slice backwards is that slice forwards reversed (sample for sample, the decoder states found along it);
 * a user slot slices too */
static float slc_buf[96000];
static int slice_play(int e[8], int note, int hold_blocks, int blocks, float *keep)
{
    reset(); sm_jump(&S.master, 1.0f); sm_jump(&S.trk[1].level, 1.0f);
    gb_patch *p = &S.trk[1].patch; gb_patch_default(p, ENG_SLICE);
    for (int k = 0; k < 8; k++) gb_patch_set(p, SP_E0 + k, e[k]);
    gb_patch_set(p, SP_ATK, 0); gb_patch_set(p, SP_SUS, 127); gb_patch_set(p, SP_REL, 0);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, note, 1.0f);
    int last = -1;
    for (int b = 0; b < blocks; b++) {
        if (b == hold_blocks) snd_note_off(&S, GB_OWNER(OWN_KEY, 0), 1, note);
        snd_render(&S, out);
        for (int n = 0; n < GB_BLOCK; n++) { float x = snd_last_l[n]; if (keep && b * GB_BLOCK + n < 96000) keep[b * GB_BLOCK + n] = x; if (fabsf(x) > 1e-4f) last = b; }
    }
    return last;                                               /* the last block that sounded */
}
/* 3.3.6: a break cut in the editor: a user slot of several zones in order, each encoded from its own start (as the
 * editor writes them; SLOOP 2.8 and the kit play them as pads). SLICE plays zone j as slice j, whatever DIV. */
static int16_t brk_pcm[40000];
static int ima_enc(const int16_t *x, int n, uint8_t *o)             /* (web/src/files.js's ima: from 0, 0) */
{
    int pred = 0, idx = 0;
    for (int i = 0; i < n; i++) {
        int step = smp_ima_step[idx], d = x[i] - pred, code = 0, vd = step >> 3;
        if (d < 0) { code = 8; d = -d; }
        if (d >= step) { code |= 4; d -= step; vd += step; }
        if (d >= step >> 1) { code |= 2; d -= step >> 1; vd += step >> 1; }
        if (d >= step >> 2) { code |= 1; vd += step >> 2; }
        pred += code & 8 ? -vd : vd; pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
        idx += smp_ima_idx[code & 7]; idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
        if (i & 1) o[i >> 1] |= (uint8_t)(code << 4); else o[i >> 1] = (uint8_t)code;
    }
    return (n + 1) / 2;
}
static double corr(const float *a, const int16_t *b, int n)
{
    double sa = 0, sb = 0, sab = 0, saa = 0, sbb = 0;
    for (int i = 0; i < n; i++) { sa += a[i]; sb += b[i]; sab += (double)a[i] * b[i]; saa += (double)a[i] * a[i]; sbb += (double)b[i] * b[i]; }
    double c = sab - sa * sb / n, va = saa - sa * sa / n, vb = sbb - sb * sb / n;
    return va > 0 && vb > 0 ? c / sqrt(va * vb) : 0;
}
static int slice_play(int e[8], int note, int hold_blocks, int blocks, float *keep);
static void break_slots_test(void)
{
    /* the BREAK decoded (its material), cut at 8 points, each slice encoded from 0, 0 into USR1 at 44.1 kHz */
    int bz = smp_break_zone(); const smp_zone *b0 = smp_zone_at(bz); const uint8_t *d = smp_data() + b0->off;
    int n = b0->n < 32000u ? (int)b0->n : 32000, pred = 0, idx = 0;
    for (int i = 0; i < n; i++) {
        uint32_t c = (i & 1) ? d[i >> 1] >> 4 : d[i >> 1] & 15u; int step = smp_ima_step[idx], vd = step >> 3;
        if (c & 4u) vd += step;
        if (c & 2u) vd += step >> 1;
        if (c & 1u) vd += step >> 2;
        pred += (c & 8u) ? -vd : vd; pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
        idx += smp_ima_idx[c & 7u]; idx = idx < 0 ? 0 : idx > 88 ? 88 : idx; brk_pcm[i] = (int16_t)pred;
    }
    static const int cut[] = { 0, 2900, 6100, 9000, 13200, 16000, 19800, 24000, 28000 };
    static const uint8_t GMK[16] = { 36, 35, 38, 39, 42, 46, 44, 37, 40, 43, 48, 49, 51, 70, 63, 56 };
    const int nz = 8;
    memset(uslot, 0xFF, sizeof uslot);
    memcpy(uslot, "FSMP", 4); uslot[4] = 1; uslot[5] = 0; uslot[6] = (uint8_t)nz; memcpy(uslot + 8, "AMEN\0\0\0\0", 8);
    uint32_t off = 0;
    for (int j = 0; j < nz; j++) {
        int m = cut[j + 1] - cut[j];
        smp_zone z; memset(&z, 0, sizeof z);
        z.off = off; z.n = (uint32_t)m; z.ls = z.le = (uint32_t)m - 1u; z.rate = 65536u; z.root16 = (int16_t)(GMK[j] * 16); z.lo = z.hi = GMK[j];   /* (the pads' GM notes, as the editor writes them) */
        off += (uint32_t)ima_enc(brk_pcm + cut[j], m, uslot + 512 + off); if (off & 1u) uslot[512 + off++] = 0;
        memcpy(uslot + 32 + 28 * j, &z, 28);
    }
    uslot[16] = (uint8_t)off; uslot[17] = (uint8_t)(off >> 8); uslot[18] = (uint8_t)(off >> 16); uslot[19] = 0;
    smp_user_scan(0, uslot);
    const slc_tab *t = &slc_tabs[1];
    printf("  a break from the editor: %d slices (brk %d), %u samples\n", t->non, t->brk, t->len);
    CHECK(t->brk == nz && t->non == nz && t->len >= (uint32_t)cut[nz], "a slot of zones: its slices (brk %d, non %d)", t->brk, t->non);
    /* each slice is its zone: heard as the break's part there, ONE to its end; whatever DIV */
    static float o[96000]; int bad = 0, wrong = 0, len_bad = 0;
    for (int dv = 0; dv <= 4; dv += 2) for (int j = 0; j < nz; j++) {
        int e[8] = { 1, dv, 0, 0, 0, 0, 127, 127 }, m = cut[j + 1] - cut[j];
        int last = slice_play(e, 60 + j, 2, 120, o);
        double c = corr(o + 128, brk_pcm + cut[j] + 127, m - 400), c2 = j + 1 < nz ? corr(o + 128, brk_pcm + cut[j + 1] + 127, m - 400) : 0;
        if (c < 0.98) bad++;
        if (c2 > c) wrong++;
        if (abs((last + 1) * GB_BLOCK - m) > 2 * GB_BLOCK) len_bad++;
        if (dv == 0 && j == 3) printf("  slice 3: correlation %.4f with its part, %.4f with the next; ends at block %d (%d samples)\n", c, c2, last, m);
    }
    CHECK(!bad && !wrong, "a break's slices not their parts (%d unlike, %d the wrong one)", bad, wrong);
    CHECK(!len_bad, "a break's slices: %d not their length", len_bad);
    /* START shifts them; backwards is the slice reversed */
    int es[8] = { 1, 4, 2, 0, 0, 0, 127, 127 }, m3 = cut[3] - cut[2]; slice_play(es, 60, 2, 60, o);
    CHECK(corr(o + 128, brk_pcm + cut[2] + 127, m3 - 400) > 0.98, "START 2: the first key not slice 2");
    int er[8] = { 1, 4, 0, 0, 0, 1, 127, 127 }, m5 = cut[6] - cut[5]; slice_play(er, 65, 2, 60, o);
    static int16_t rv[20000]; for (int i = 0; i < m5; i++) rv[i] = brk_pcm[cut[6] - 1 - i];
    double cr = corr(o + 128, rv + 127, m5 - 400);
    printf("  slice 5 backwards: correlation %.4f with its part reversed\n", cr);
    CHECK(cr > 0.95, "REV: a break's slice not reversed (%.3f)", cr);
    /* the same slot as the drum track's kit (USR1): pad k plays slice k */
    int dbad = 0; double dmin = 1;
    for (int j = 0; j < nz; j++) {
        reset(); sm_jump(&S.master, 1.0f); sm_jump(&S.trk[3].level, 1.0f);
        gb_patch *p = &S.trk[3].patch; gb_patch_default(p, ENG_DRUM); gb_patch_set(p, SP_E0, GB_KIT_USR);
        snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 3, j, 1.0f);
        for (int b = 0; b < 120; b++) { if (b == 2) snd_note_off(&S, GB_OWNER(OWN_KEY, 0), 3, j); snd_render(&S, out); for (int q = 0; q < GB_BLOCK; q++) o[b * GB_BLOCK + q] = snd_last_l[q]; }
        int m = cut[j + 1] - cut[j]; double c = -1; int lag = 0;
        for (int l = 0; l < 1500; l++) { double cc = corr(o + l, brk_pcm + cut[j], m - 1600); if (cc > c) { c = cc; lag = l; } }
        if (j == 0) { double e = 0; for (int q = 0; q < 120 * GB_BLOCK; q++) e += fabs(o[q]); printf("  (pad 0: energy %.2f, best lag %d, correlation %.4f)\n", e, lag, c); }
        if (c < dmin) dmin = c;
        if (c < 0.9) dbad++;
    }
    printf("  the drums, USR1 as the kit: pad k is slice k (lowest correlation %.4f)\n", dmin);
    CHECK(!dbad, "the drums' USR kit: %d pads not their slice", dbad);
    /* a single zone: as before (cut by DIV, its hits) */
    uslot[6] = 1; smp_user_scan(0, uslot);
    CHECK(slc_tabs[1].brk == 0 && slc_tabs[1].len == (uint32_t)(cut[1] - cut[0]), "one zone taken as slices (brk %d)", slc_tabs[1].brk);
    smp_user_scan(0, 0);
    CHECK(slc_tabs[1].len == 0 && slc_tabs[1].brk == 0, "USR1 dropped (a break)");
}
static void slice_test(void)
{
    printf("slice\n");
    const slc_tab *br = &slc_tabs[0];
    printf("  BREAK: %u samples, %d hits\n", br->len, br->non);
    CHECK(br->len > 20000 && br->non >= 6 && br->non <= 16, "BREAK: len %u, hits %d (its kicks and snares at least)", br->len, br->non);
    /* DIV 16 at 16 kHz, 120 BPM: a slice is 125 ms = 86 blocks; ONE plays it whole even when released at once */
    int e[8] = { 0, 2, 0, 0, 0, 0, 127, 127 };
    int one = slice_play(e, 60, 2, 200, 0);
    e[4] = 1; int gate = slice_play(e, 60, 10, 200, 0);
    e[4] = 2; int loop = slice_play(e, 60, 180, 220, 0);
    printf("  ONE ends at block %d, GATE (released at 10) %d, LOOP (held 180) %d\n", one, gate, loop);
    CHECK(one >= 80 && one <= 92, "ONE: the slice's length (block %d)", one);
    CHECK(gate >= 9 && gate < 20, "GATE: ends after its release (block %d)", gate);
    CHECK(loop >= 178, "LOOP: repeats while held (block %d)", loop);
    /* every slice of every division sounds */
    int silent = 0;
    for (int dv = 0; dv <= 4; dv++) for (int j = 0; j < 8; j++) { int f[8] = { 0, dv, 0, 0, 0, 0, 127, 127 }; double a = 0;
        slice_play(f, 60 + j, 4, 30, slc_buf); for (int i = 256; i < 30 * GB_BLOCK; i++) a += (double)slc_buf[i] * slc_buf[i]; if (a < 1e-6) silent++; }
    CHECK(!silent, "%d slices silent", silent);
    /* backwards = forwards reversed: slice 5 of 16 (TONE open, no DECAY), the whole slice at the material's rate x 2.756 */
    static float fw[96000], bw[96000];
    int f1[8] = { 0, 2, 0, 0, 0, 0, 127, 127 }, f2[8] = { 0, 2, 0, 0, 0, 1, 127, 127 };
    int lf = slice_play(f1, 65, 2, 120, fw), lb = slice_play(f2, 65, 2, 120, bw);
    float pf = 0, pb = 0; for (int i = 0; i < 120 * GB_BLOCK; i++) { pf = fmaxf(pf, fabsf(fw[i])); pb = fmaxf(pb, fabsf(bw[i])); }
    /* the hit is at the forward slice's start: backwards, its loudest part comes at the end */
    int af = 0, ab = 0; for (int i = 0; i < 120 * GB_BLOCK; i++) { if (fabsf(fw[i]) == pf) af = i; if (fabsf(bw[i]) == pb) ab = i; }
    printf("  forwards: peak %.3f at %d, ends %d; backwards: peak %.3f at %d, ends %d\n", pf, af, lf, pb, ab, lb);
    CHECK(pf > 0.03f && pb > 0.03f && fabsf(pf - pb) < 0.3f * pf && af < ab && abs(lf - lb) <= 3, "REV: not the slice reversed");   /* (3.3.1: the BREAK played with the right kit, slice 5 a hat: 0.05 -> 0.03) */
    /* AUTO: a slice per hit, each starting loud */
    int quiet = 0;
    for (int j = 0; j < br->non; j++) { int f[8] = { 0, 4, 0, 0, 0, 0, 127, 127 }; slice_play(f, 60 + j, 2, 20, slc_buf);
        float pk = 0; for (int i = 0; i < 12 * GB_BLOCK; i++) pk = fmaxf(pk, fabsf(slc_buf[i])); if (pk < 0.03f) quiet++; }
    CHECK(!quiet, "AUTO: %d slices do not start on a hit", quiet);
    /* a user slot: the bank's piano zone, sliced */
    memset(uslot, 0xFF, sizeof uslot);
    smp_zone z = *smp_zone_at(smp_set_at(0)->z0); uint32_t nb = (z.n + 1u) / 2u; if (nb > 60000u) { nb = 60000u; z.n = 120000u; z.ls = z.le = z.n - 1u; }
    memcpy(uslot, "FSMP", 4); uslot[4] = 1; uslot[5] = 0; uslot[6] = 1; memcpy(uslot + 8, "PNO\0\0\0\0\0", 8);
    memcpy(uslot + 512, smp_data() + z.off, nb); z.off = 0; z.lo = 0; z.hi = 127; memcpy(uslot + 32, &z, 28);
    uslot[16] = (uint8_t)nb; uslot[17] = (uint8_t)(nb >> 8); uslot[18] = (uint8_t)(nb >> 16); uslot[19] = 0;
    smp_user_scan(0, uslot);
    CHECK(slc_tabs[1].len == z.n, "USR1 not scanned (%u)", slc_tabs[1].len);
    int us[8] = { 1, 3, 0, 0, 0, 0, 127, 127 }, ur[8] = { 1, 3, 0, 0, 0, 1, 127, 127 }; double ua = 0, ub = 0;
    slice_play(us, 60 + 20, 2, 60, slc_buf); for (int i = 0; i < 60 * GB_BLOCK; i++) ua += fabs(slc_buf[i]);
    slice_play(ur, 60 + 20, 2, 60, slc_buf); for (int i = 0; i < 60 * GB_BLOCK; i++) ub += fabs(slc_buf[i]);
    printf("  USR1: %u samples, %d hits; slice 20 of 32: %.2f, backwards %.2f\n", slc_tabs[1].len, slc_tabs[1].non, ua, ub);
    CHECK(ua > 1 && ub > 1, "USR1's slices silent");
    smp_user_scan(0, 0);
    CHECK(slc_tabs[1].len == 0, "USR1 dropped");
    break_slots_test();
}

/* TEXTURE: each bed about -18 dBFS rms at LEVEL 127 (-30 at 64), none at OFF; WHEN PLAY: silent while stopped */
static void texture_test(void)
{
    printf("texture\n");
    float lo = 0.0f, hi = -99.0f; int bad = 0;
    for (int src = 0; src <= 6; src++) for (int lv = 64; lv <= 127; lv += 63) {
        reset(); sm_jump(&S.master, 1.0f); S.tx[0] = (uint8_t)src; S.tx[1] = (uint8_t)lv; S.tx[5] = 1;
        double a = 0; for (int b = 0; b < 700; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) { float x = snd_last_l[n]; if (x != x) bad = 1; if (b >= 100) a += (double)x * x; } }
        float db = 10.0f * (float)log10(a / (600.0 * GB_BLOCK) + 1e-30);
        if (!src) { if (a > 1e-12) bad = 1; continue; }
        printf("  src %d level %d: %.1f dB\n", src, lv, db);
        if (lv == 127) { if (db < lo || lo == 0.0f) lo = db; if (db > hi) hi = db; }
        if (lv == 127 && (db < -26.0f || db > -12.0f)) bad = 1;
        if (lv == 64 && (db < -38.0f || db > -24.0f)) bad = 1;
    }
    reset(); S.tx[0] = 3; S.tx[1] = 127; S.tx[5] = 0;                  /* WHEN PLAY, stopped */
    double a = 0; for (int b = 0; b < 200; b++) { snd_render(&S, out); for (int n = 0; n < GB_BLOCK; n++) a += fabs(snd_last_l[n]); }
    CHECK(!bad && a < 1e-9, "TEXTURE: levels %.1f .. %.1f dB, stopped %.3g", lo, hi, a);
}

static void prism_test(void)
{
    reset();
    gb_patch p;
    gb_patch_default(&p, ENG_PRISM);
    const gb_engine *e = gb_engines[ENG_PRISM];
    gb_voice v = {0};
    gb_mod m = {0};
    m.shape = 64;
    m.dt = 0.25f;
    float x[GB_BLOCK];
    e->start(&v, &p, 1);
    e->render(&v, &p, &m, x);
    for (int j = 3; j < 7; ++j)
        CHECK(v.s.prism.amp[j] == 0, "PRISM partial above Nyquist");
    m.dt = 440.0f / GB_SR;
    float initial = v.s.prism.bloom;
    for (int i = 0; i < 80; ++i) e->render(&v, &p, &m, x);
    CHECK(v.s.prism.bloom < initial && v.s.prism.amp[3] > 0, "PRISM brightness decay");
    uint32_t phase = v.s.prism.ph[0];
    e->start(&v, &p, 0);
    CHECK(v.s.prism.ph[0] == phase && v.s.prism.bloom == 1, "PRISM legato phase");
    for (int i = 0; i < 8; ++i) gb_patch_set(&p, SP_E0+i, 127);
    int bad = 0;
    for (int i = 0; i < 512; ++i) {
        e->render(&v, &p, &m, x);
        for (int n = 0; n < GB_BLOCK; ++n)
            if (!isfinite(x[n]) || fabsf(x[n]) > 1.6f) bad++;
    }
    CHECK(!bad, "PRISM full controls: %d bad samples", bad);
    gb_patch_default(&p, ENG_PRISM);
    v.vel = 0.2f;
    e->start(&v, &p, 1);
    e->render(&v, &p, &m, x);
    float soft = v.s.prism.amp[3], base = v.s.prism.amp[0];
    v.vel = 0.8f;
    e->start(&v, &p, 1);
    e->render(&v, &p, &m, x);
    CHECK(soft < v.s.prism.amp[3] && base == v.s.prism.amp[0], "PRISM touch response");
    float decay = v.s.prism.decay, g = v.s.prism.glass, d = v.s.prism.det;
    gb_patch_set(&p, SP_E2, 127);
    gb_patch_set(&p, SP_E5, 0);
    gb_patch_set(&p, SP_E7, 127);
    e->render(&v, &p, &m, x);
    CHECK(v.s.prism.glass > g && v.s.prism.glass < 1 &&
          v.s.prism.det < d && v.s.prism.det > 0, "PRISM live tuning slew");
    CHECK(v.s.prism.decay > decay, "PRISM live fade adjustment");
    for (int i = 0; i < 128; ++i) e->render(&v, &p, &m, x);
    CHECK(v.s.prism.glass == 1 && v.s.prism.det == 0, "PRISM settles exactly");
    e->start(&v, &p, 1);
    CHECK(v.s.prism.glass == 1 && v.s.prism.det == 0, "PRISM fresh tuning");
}

/* (3.17.2) the recorded brass (assets/brass-1.fsmp, brass-2.fsmp) in user slots: BRASS plays it, in tune, held as long as
 * the key, slurred without a hole or a click, each player his own recording; without its pack, or during a save, no harm */
static void brass_rec_test(void)
{
    static _Alignas(8) uint8_t pack[2][SMP_USR_SIZE]; static gb_sound s; static int16_t fx[GB_FX_MEM];
    for (int k = 0; k < 2; k++) {
        char n[40]; snprintf(n, sizeof n, "assets/brass-%d.fsmp", k + 1);
        FILE *f = fopen(n, "rb"); CHECK(f != 0, "%s is there", n); if (!f) return;
        size_t got = fread(pack[k], 1, SMP_USR_SIZE, f); fclose(f);
        CHECK(got > 512 && smp_user_head_ok(pack[k]), "%s is well formed", n);
        CHECK(got <= SMP_USR_SIZE, "%s fits a slot", n);
    }
    CHECK(smp_brass(0, 60) < 0, "no pack: no recording");
    smp_user_scan(1, pack[1]);
    CHECK(smp_brass(0, 60) < 0 && smp_brass(1, 60) >= 0, "the second pack alone: not the trumpet");
    smp_user_scan(3, pack[0]);
    static const int nz[5] = { 8, 3, 4, 4, 2 };
    for (int inst = 0; inst < 5; inst++) {
        int last = -2, n = 0;
        for (int note = 0; note < 128; note++) { int z = smp_brass(inst, note); CHECK(z >= 0, "BRASS %d has note %d", inst, note); n += z != last; last = z; }
        CHECK(n == nz[inst], "BRASS %d: %d zones", inst, n);
    }
    gb_flash_ok = 0; CHECK(smp_brass(0, 60) < 0, "a save: none"); gb_flash_ok = 1;
    int32_t o[2 * GB_BLOCK];
    for (int inst = 0; inst < 5; inst++) for (int pl = 0; pl < 3; pl++) for (int note = 36; note <= 88; note += 13) {
        snd_init(&s, fx, 0); gb_patch *q = &s.trk[0].patch; gb_patch_default(q, ENG_BRASS); gb_patch_set(q, SP_E0, inst); gb_patch_set(q, SP_E6, pl); gb_patch_set(q, SP_E5, 0); gb_patch_set(q, SP_E4, 0);
        snd_note_on(&s, 1, 0, note, 0.9f);
        double e[4] = { 0 }; int ok = 1;
        for (int b = 0; b < 2760; b++) { snd_render(&s, o); for (int i = 0; i < GB_BLOCK; i++) { double x = snd_last_l[i]; ok &= isfinite(x) && fabs(x) < 4; e[b / 690] += x * x; } }
        CHECK(ok && s.v[0].s.brass.rec == 1, "BRASS %d note %d players %d: recorded, finite", inst, note, pl + 1);
        for (int i = 1; i < 4; i++) CHECK(e[i] > 0.25 * e[1] && e[i] < 4 * e[1], "BRASS %d note %d players %d held: %.4f, %.4f", inst, note, pl + 1, e[1], e[i]);
        if (pl) CHECK(s.v[0].s.brass.u.r[0].zone != s.v[0].s.brass.u.r[1].zone, "BRASS %d note %d: two players, two recordings", inst, note);
        snd_note_off(&s, 1, 0, note); for (int b = 0; b < 1400; b++) snd_render(&s, o);
        CHECK(snd_voices(&s) == 0, "BRASS %d note %d ends", inst, note);
    }
    /* a slurred line: the pitch it arrives at, the level through each slur, no jump of the wave beyond a held note's own */
    snd_init(&s, fx, 0); gb_patch *q = &s.trk[0].patch; gb_patch_default(q, ENG_BRASS); gb_patch_set(q, SP_E5, 0); gb_patch_set(q, SP_E4, 0); gb_patch_set(q, SP_VOICE, VM_LEGATO);
    static const int line[6] = { 69, 72, 74, 81, 79, 67 };
    double held = 0, least = 1e9, step = 0, hstep = 0, prev = 0;
    for (int k = 0; k < 6; k++) {
        snd_note_on(&s, 1, 0, line[k], 0.8f); if (k) snd_note_off(&s, 1, 0, line[k - 1]);
        double re[25] = { 0 }, im[25] = { 0 };
        for (int b = 0; b < 276; b++) {
            snd_render(&s, o); double x2 = 0;
            for (int i = 0; i < GB_BLOCK; i++) {
                double x = snd_last_l[i], d = fabs(x - prev); prev = x; x2 += x * x;
                if (k && b < 40 && d > step) step = d;
                if (b > 138 && d > hstep) hstep = d;
                if (b >= 138) for (int c = 0; c < 25; c++) { double w = 6.283185307 * 440 * pow(2, (line[k] - 69 + (c - 12) * 0.05) / 12) / GB_SR * ((b - 138) * GB_BLOCK + i); re[c] += x * cos(w); im[c] += x * sin(w); }
            }
            static double av; av = b || k ? av + 0.12 * (x2 - av) : x2;
            if (b > 138) held += av / (6 * 137); if (k && b < 60 && av < least) least = av;
        }
        int best = 0; for (int c = 1; c < 25; c++) if (re[c] * re[c] + im[c] * im[c] > re[best] * re[best] + im[best] * im[best]) best = c;
        CHECK(abs(best - 12) <= 2, "BRASS slur to %d: %+d cents", line[k], (best - 12) * 5);
        CHECK(s.v[0].s.brass.u.r[1].ended, "the note before is gone");
    }
    CHECK(least > 0.10 * held, "BRASS slurs without a hole: %.5f of %.5f", least, held);
    CHECK(step < 1.6 * hstep, "BRASS slurs without a click: %.4f, held %.4f", step, hstep);
    printf("recorded brass: least through a slur %.1f dB, step %.2f of a held note's\n", 10 * log10(least / held), step / hstep);
    smp_user_drop(1); smp_user_drop(3);
}
/* BRASS: finite and level everywhere, darker when soft, nothing folded back above the harmonics that fit */
static void brass_test(void)
{
    const gb_engine *e = gb_engines[ENG_BRASS];
    CHECK(sizeof(((gb_voice *)0)->s.brass) <= sizeof(((gb_voice *)0)->s.raw), "BRASS fits a voice");
    for (int inst = 0; inst < 5; inst++) for (int note = 12; note <= 120; note += 9) for (int pl = 0; pl < 3; pl++) {
        float high[2], x[GB_BLOCK];
        for (int loud = 0; loud < 2; loud++) {
            gb_patch p; gb_patch_default(&p, ENG_BRASS); gb_patch_set(&p, SP_E0, inst); gb_patch_set(&p, SP_E6, pl); gb_patch_set(&p, SP_E1, 100);
            gb_voice v = {0}; v.seed = 77u; v.vel = loud ? 1.0f : 0.15f;
            gb_mod m = {0}; m.pitch = (float)note; m.dt = gb_note_hz(m.pitch) * GB_ISR; m.env0 = m.env1 = 1.0f; m.shape = 64.0f;
            e->start(&v, &p, 1);
            double sq = 0, pk = 0; int ok = 1;
            int nb = pl ? 1200 : 300;                       /* (players beat: over a few beats) */
            for (int b = 0; b < nb; b++) {
                e->render(&v, &p, &m, x);
                for (int i = 0; i < GB_BLOCK; i++) { if (!(x[i] > -4.0f && x[i] < 4.0f)) ok = 0; if (b >= nb / 2) { sq += x[i] * x[i]; pk = fmax(pk, fabs(x[i])); } }
            }
            double rms = sqrt(sq / ((double)(nb / 2) * GB_BLOCK));
            CHECK(ok && rms > 0.08 && rms < 0.45, "BRASS %d note %d players %d: rms %.3f peak %.2f", inst, note, pl + 1, rms, pk);
            float a = 0, all = 1e-9f;
            for (int k = 0; k < 40; k++) { float q = v.s.brass.u.amp[k]; all += q * q; if (k >= 5) a += q * q; if ((float)(k + 1) * m.dt > 0.45f) CHECK(q == 0.0f, "BRASS harmonic %d of note %d above the band", k + 1, note); }
            high[loud] = a / all;
        }
        if (note >= 48 && note <= 75) CHECK(high[1] > high[0] || inst > 2, "BRASS %d note %d: louder is brighter (%.5f, %.5f)", inst, note, high[0], high[1]);
    }
    /* a held note lives (each harmonic moves, none runs away); a slur dips and comes back, on the new pitch */
    gb_patch p; gb_patch_default(&p, ENG_BRASS); gb_patch_set(&p, SP_E1, 100); gb_patch_set(&p, SP_E5, 0);
    gb_voice v = {0}; v.seed = 91u; v.vel = 0.8f; v.pitch_tgt = 69.0f;
    gb_mod m = {0}; m.env0 = m.env1 = 1.0f; m.shape = 64.0f;
    float x[GB_BLOCK], lo[6], hi[6]; double held = 0, dip = 1e9, back = 0;
    for (int k = 0; k < 6; k++) { lo[k] = 1e9f; hi[k] = 0.0f; }
    e->start(&v, &p, 1);
    for (int b = 0; b < 2400; b++) {
        if (b == 2000) v.pitch_tgt = 74.0f;
        m.pitch = v.pitch_tgt; m.dt = gb_note_hz(m.pitch) * GB_ISR;
        e->render(&v, &p, &m, x);
        double e4 = 0; for (int i = 0; i < GB_BLOCK; i++) e4 += x[i] * x[i];
        static double w[8]; w[b & 7] = e4; double sm = 0; for (int i = 0; i < 8; i++) sm += w[i];
        if (b < 2000) for (int k = 0; k < 8; k++) CHECK(abs(v.s.brass.live[k]) < 120, "BRASS walk %d stays inside: %d", k, v.s.brass.live[k]);
        if (b >= 400 && b < 2000) { held += sm / 1600.0; for (int k = 0; k < 6; k++) { lo[k] = fminf(lo[k], v.s.brass.u.amp[k]); hi[k] = fmaxf(hi[k], v.s.brass.u.amp[k]); } }
        if (b >= 2005 && b < 2030) dip = fmin(dip, sm);
        if (b >= 2200) back += sm / 200.0;
    }
    for (int k = 0; k < 6; k++) CHECK(hi[k] > lo[k] * 1.2f && hi[k] < lo[k] * 8.0f, "BRASS harmonic %d of a held note moves: %.4f .. %.4f", k + 1, lo[k], hi[k]);
    CHECK(dip < 0.6 * held && dip > 0.05 * held && back > 0.5 * held && back < 2.0 * held, "BRASS slur: held %.3f, dip %.3f, after %.3f", held, dip, back);
}

static void usb_pcm_test(void)
{
    CHECK(gb_usb_pcm24(NAN) == 0 && gb_usb_pcm24(INFINITY) == 0 &&
          gb_usb_pcm24(-INFINITY) == 0, "invalid USB samples must be silent");
    int mismatches = 0;
    for (int i = -65536; i <= 65536; ++i) {
        float x = i / 32768.0f;
        int32_t expected = (int32_t)(gb_clampf(x, -1.0f, 1.0f) * 8388607.0f);
        mismatches += gb_usb_pcm24(x) != expected;
    }
    CHECK(!mismatches, "USB sample conversion mismatches: %d", mismatches);
    reset(); va_patch(0, 0.7f, 0.0f, 0.1f);
    sm_set(&S.master, 0.0f); S.master.cur = 0.0f;
    sm_set(&S.trk[0].pan, 0.0f); S.trk[0].pan.cur = 0.0f;
    S.usb_full = 1;
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, 60, 0.8f);
    int left = 0, right = 0, dac = 0;
    for (int b = 0; b < 64; ++b) {
        snd_render(&S, out);
        for (int n = 0; n < GB_BLOCK; ++n) {
            left |= S.usb_pcm[2*n]; right |= S.usb_pcm[2*n+1];
            dac |= out[2*n] | out[2*n+1];
        }
    }
    CHECK(left && !right && !dac, "USB FULL stereo order and independence from master");
}

static void route_test(void)
{
    output_state o = {0};
    int32_t pcm[2*OUTPUT_FRAMES], ref[2*OUTPUT_FRAMES];
    for (int i = 0; i < OUTPUT_FRAMES; ++i) {
        ref[2*i] = 2097152;
        ref[2*i+1] = -2097152;
    }
    memcpy(pcm, ref, sizeof pcm);
    output_process(&o, pcm, 1, OUT_AUTO, 0, 0);
    CHECK(!memcmp(pcm, ref, sizeof pcm), "wired signal changed");
    int leak = 0;
    for (int b = 0; b < 24; ++b) {
        memcpy(pcm, ref, sizeof pcm);
        output_process(&o, pcm, 0, OUT_AUTO, b%3 == 0, 0);
        for (int i = 0; i < 2*OUTPUT_FRAMES; ++i) leak |= pcm[i];
    }
    CHECK(!leak && o.jack.speaker, "short radio gaps must stay silent and jack sensing must continue");
    int prev = 0, maxstep = 0, bad = 0;
    for (int b = 0; b < 6; b++) {
        memcpy(pcm, ref, sizeof pcm);
        output_process(&o, pcm, 0, OUT_FLAT, 0, 0);
        if (!b) CHECK(!pcm[0] && !pcm[1], "return must start at zero");
        for (int i = 0; i < OUTPUT_FRAMES; ++i) {
            int step = pcm[2*i] - prev;
            if (step > maxstep) maxstep = step;
            if (step < 0 || pcm[2*i] > ref[2*i] || pcm[2*i] != -pcm[2*i+1]) bad++;
            prev = pcm[2*i];
        }
    }
    printf("Analog return max step %d of %d, end %d\n", maxstep, ref[0], prev);
    CHECK(!bad && maxstep < 2100 && prev == ref[0], "return was not smooth or did not reach full level");
    memcpy(pcm, ref, sizeof pcm);
    output_process(&o, pcm, 0, OUT_FLAT, 0, 0);
    CHECK(!memcmp(pcm, ref, sizeof pcm), "flat mode no longer transparent");
    for (int b = 0; b < 5; ++b) {
        memcpy(pcm, ref, sizeof pcm);
        output_process(&o, pcm, 0, OUT_AUTO, b == 0, 0);
    }
    CHECK(o.wet && o.resume && pcm[0], "speaker should be fading back");
    memcpy(pcm, ref, sizeof pcm);
    output_process(&o, pcm, 0, OUT_AUTO, 1, 0);
    for (int i = 0; i < 2*OUTPUT_FRAMES; ++i) leak |= pcm[i];
    CHECK(!leak && !o.wet && o.wireless, "reconnection should cancel the analog return");
    for (int b = 0; b < 22; ++b) {
        memset(pcm, 0, sizeof pcm);
        output_process(&o, pcm, 1, OUT_AUTO, 1, 0);
    }
    CHECK(!o.jack.speaker, "detect cable while wireless");
    for (int b = 0; b < 9; ++b) {
        memcpy(pcm, ref, sizeof pcm);
        output_process(&o, pcm, 1, OUT_AUTO, 0, 0);
    }
    CHECK(!o.wet && !memcmp(pcm, ref, sizeof pcm), "return to newly plugged headphones");
    output_process(&o, pcm, 1, OUT_SPEAKER, 0, 0);
    memset(pcm, 0, sizeof pcm);
    output_process(&o, pcm, 1, OUT_SPEAKER, 0, 1);
    CHECK(!o.wet && !pcm[2*OUTPUT_FRAMES-1] && !pcm[2*OUTPUT_FRAMES-2], "load should end in silence");
    for (int i = 0; i < SPEAKER_STATE; ++i) bad += o.filter[i] != 0;
    CHECK(!bad, "stale filter history after quiet load");
}

/* Feed the real strip with known peaks, independent of preset tuning. */
static void limiter_bus(void)
{
    reset();
    sm_jump(&S.master, 1.0f);
    sm_jump(&S.trk[0].level, 1.0f);
    memset(&dbg_bus, 0, sizeof dbg_bus);
    dbg_bus.live = 1;
    dbg_bus.pk[0] = 4;
}

static void limiter_test(void)
{
    /* A sustained bass on the left should not modulate a quiet signal
     * on the right. Run long enough to sample different block offsets. */
    const int notes[] = {30, 41, 55, 82};
    for (int j = 0; j < 4; j++) {
        limiter_bus();
        float lo = 1, hi = 0;
        for (int b = 0; b < 400; ++b) {
            for (int n = 0; n < GB_BLOCK; ++n) {
                dbg_bus.l[0][n] = 2.0f * sin(6.283185307179586*notes[j]*(b*GB_BLOCK+n)/GB_SR);
                dbg_bus.r[0][n] = 0.25f;
            }
            snd_mix(&S, &dbg_bus, 0, out);
            if (b < 100) continue;
            for (int n = 0; n < GB_BLOCK; ++n) {
                lo = fminf(lo, snd_last_r[n]);
                hi = fmaxf(hi, snd_last_r[n]);
            }
        }
        CHECK(lo > 0.10f && hi < 0.12f && hi-lo < 0.00005f,
              "gain ripple under %d Hz bass: %.7f .. %.7f", notes[j], lo, hi);
    }

    /* Either channel can lead. Check all possible arrival times. */
    int bad = 0;
    for (int side = 0; side < 2; ++side) for (int at = 0; at < GB_BLOCK; ++at) {
        limiter_bus();
        float *hot = side ? dbg_bus.r[0] : dbg_bus.l[0];
        float *quiet = side ? dbg_bus.l[0] : dbg_bus.r[0];
        hot[at] = 3;
        for (int i = 0; i < GB_BLOCK; ++i) quiet[i] = -0.75f;
        snd_mix(&S, &dbg_bus, 0, out);
        float l = side ? snd_last_r[at] : snd_last_l[at];
        float r = side ? snd_last_l[at] : snd_last_r[at];
        bad += !(l > 0.89f && l < 0.97501f && fabsf(l*0.25f+r) < 1e-6f);
        for (int i = at+1; i < GB_BLOCK; ++i)
            bad += abs(out[2*i+1-side]) > abs(out[2*i-1-side])+1;
    }
    CHECK(!bad, "stereo balance or gain rebound on short hits: %d", bad);
    float gain = S.lim_gain;
    memset(&dbg_bus, 0, sizeof dbg_bus);
    snd_mix(&S, &dbg_bus, 0, out);
    CHECK(S.lim_gain == gain, "gain released during hold");
    dbg_bus.live = 1; dbg_bus.pk[0] = dbg_bus.l[0][0] = 4;
    snd_mix(&S, &dbg_bus, 0, out);
    CHECK(S.lim_gain < gain && snd_last_l[0] <= 0.97501f, "stronger hit during hold");
    run(350, 0, 0);
    CHECK(S.lim_gain > 0.99f, "limiter failed to recover");

    /* A low-cut filter can overshoot even when its input is in range. */
    limiter_bus();
    S.lowcut = 1;
    int peak = 0;
    for (int b = 0; b < 40; ++b) {
        for (int i = 0; i < GB_BLOCK; ++i) dbg_bus.l[0][i] = b < 20 ? 1.15f : -1.15f;
        snd_mix(&S, &dbg_bus, 0, out);
        for (int i = 0; i < GB_BLOCK; ++i) if (abs(out[2*i]) > peak) peak = abs(out[2*i]);
    }
    CHECK(peak > 7400000 && peak < 8180000, "low-cut overshoot: %d", peak);
}

static double speaker_harmonic(int hz, int order, double level)
{
    float state[SPEAKER_STATE] = {0};
    double real = 0, imag = 0;
    int bad = 0;
    int32_t pcm[2*OUTPUT_FRAMES];
    double step = 6.283185307179586 * hz / GB_SR;
    /* Use the hardware buffer size and integrate over whole periods. */
    for (int i = 0; i < 2*GB_SR; i += OUTPUT_FRAMES) {
        for (int n = 0; n < OUTPUT_FRAMES; ++n)
            pcm[2*n] = pcm[2*n+1] = (int32_t)(8388607 * level * sin(step*(i+n)));
        snd_speaker(pcm, OUTPUT_FRAMES, state, 0);
        for (int n = 0; n < OUTPUT_FRAMES; ++n) {
            if (pcm[2*n] != pcm[2*n+1] || abs(pcm[2*n]) > 4194304) ++bad;
            if (i+n < GB_SR || i+n >= 2*GB_SR) continue;
            real += pcm[2*n] * cos(order*step*(i+n));
            imag += pcm[2*n] * sin(order*step*(i+n));
        }
    }
    double harmonic = sqrt(real*real + imag*imag) * 2 / GB_SR / 8388607;
    CHECK(!bad, "speaker stereo and peak bounds");
    return harmonic;
}

static void speaker_test(void)
{
    float state[SPEAKER_STATE] = {0};
    double bass = speaker_harmonic(55, 2, 0.1), lead = speaker_harmonic(440, 2, 0.1);
    double fourth = speaker_harmonic(55, 4, 0.1), sixth = speaker_harmonic(55, 6, 0.1);
    printf("Speaker 55 Hz H2 %.6f H4 %.6f H6 %.6f, 440 Hz H2 %.6f\n", bass, fourth, sixth, lead);
    CHECK(bass > 0.034 && bass < 0.04, "speaker bass harmonic");
    CHECK(fourth < 0.12*bass && sixth < 0.04*bass, "speaker bass buzz");
    CHECK(lead < 0.0006 && speaker_harmonic(1000, 2, 0.1) < 0.00001, "speaker added too much upper octave");
    double soft = speaker_harmonic(55, 2, 0.02), loud = speaker_harmonic(55, 2, 0.4);
    CHECK(soft > 0.009 && soft < 0.011 && loud > 0.059 && loud < 0.067, "speaker dynamics");
    memset(state, 0, sizeof state);
    out[0] = 8388607; out[1] = -8388607;
    snd_speaker(out, 1, state, 0);
    CHECK(out[0] > 3523214 && out[0] < 4194303 && out[1] == -out[0], "speaker soft ceiling");
    output_jack j = {0};
    CHECK(output_speaker(&j, 0, OUT_AUTO), "empty jack at boot");
    int flips = 0;
    for (int i = 0; i < 50; i++) flips += !output_speaker(&j, !(i&1), OUT_AUTO);
    for (int i = 0; i < 17; i++) flips += !output_speaker(&j, 1, OUT_AUTO);
    CHECK(!flips && !output_speaker(&j, 1, OUT_AUTO), "debounce insertion");
    CHECK(output_speaker(&j, 1, OUT_SPEAKER), "speaker override");
    CHECK(!output_speaker(&j, 1, OUT_AUTO), "return to auto");
    for (int i = 0; i < 17; i++) flips += output_speaker(&j, 0, OUT_AUTO);
    CHECK(!flips && output_speaker(&j, 0, OUT_AUTO), "debounce removal");
    CHECK(!output_speaker(&j, 0, OUT_FLAT), "line override");
    output_jack host = {0}, plugged = {0};
    CHECK(!output_speaker(&host, -1, OUT_AUTO) && !output_speaker(&plugged, 1, OUT_AUTO), "host and headphones at boot");
    float filter[SPEAKER_STATE] = {0};
    int32_t buf[512];
    for (int i = 0; i < 512; i++) buf[i] = 1048576;
    snd_speaker(buf, 256, filter, 1);
    CHECK(abs(buf[0]-1048576) < 500 && abs(buf[510]) < 524288, "fade into speaker");
    for (int i = 0; i < 512; i++) buf[i] = 1048576;
    snd_speaker(buf, 256, filter, -1);
    CHECK(abs(buf[0]) < 524288 && abs(buf[510]-1048576) <= 1, "fade back to flat");
}

static void allocation_test(void)
{
    reset(); S.voice_cap = 4;
    for (int t = 0; t < 3; ++t) va_patch(t, 0.6f, 0, 1);
    gb_patch_default(&S.trk[3].patch, ENG_DRUM);
    S.trk[3].patch.protect = 1;
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 0, 60, 1);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 1), 1, 62, 1);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 2), 1, 64, 1);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 3), 3, 5, 1);
    S.v[0].level = 0.001f; S.v[1].level = S.v[2].level = 0.1f;
    S.v[3].level = 0.01f;
    snd_note_on(&S, GB_OWNER(OWN_KEY, 4), 2, 67, 1);
    CHECK(S.v[3].track == 2 && S.v[0].track == 0, "reuse quiet hat before last held note");
    snd_note_on(&S, GB_OWNER(OWN_KEY, 5), 3, 0, 1);
    CHECK(S.v[0].track == 0 && (S.v[1].track == 3 || S.v[2].track == 3), "thin chord before solo");
}

/* (3.16) the curve between decoded samples: what is recorded passes, its images do not */
static void curve_test(void)
{
    static const double F[4] = { 0.1, 0.3, 0.4, 0.4 };
    double worst = 0.0;
    for (int j = 0; j < 4; j++) {
        /* a sine at F of the material's rate, read 4 times as fine; j 3: the straight line of the noisy drums */
        double re = 0, im = 0, ire = 0, iim = 0; int N = 4000;
        for (int i = 0; i < N; i++) {
            int k = i / 4; int16_t h[6];
            for (int q = 0; q < 6; q++) h[q] = (int16_t)lrint(20000.0 * sin(6.283185307179586 * F[j] * (k + q - 2)));
            smp_curve c = j == 3 ? smp_fit_air(h) : smp_fit(h);
            double y = smp_at(&c, (float)(i & 3) * 0.25f) * 32768.0 / 20000.0, a = 6.283185307179586 * F[j] * i / 4.0, b = 6.283185307179586 * (1.0 - F[j]) * i / 4.0;
            if (j < 3 && !(i & 3)) worst = fmax(worst, fabs(y * 20000.0 - h[2]));
            re += y * sin(a); im += y * cos(a); ire += y * sin(b); iim += y * cos(b);
        }
        double g = 20 * log10(2 * sqrt(re * re + im * im) / N), im_ = 20 * log10(2 * sqrt(ire * ire + iim * iim) / N + 1e-9);
        printf("  curve at %.1f of the rate: %+.1f dB, its image %.1f dB\n", F[j], g, im_);
        if (j < 3) CHECK(g > -1.5 && g < 0.7 && im_ < -22.0, "sample curve %.1f: %.2f, image %.2f", F[j], g, im_);
        else CHECK(g > -4.2 && g < -3.0 && im_ > -14.0, "the noisy drums' line: %.2f, image %.2f", g, im_);
    }
    CHECK(worst < 0.01, "the curve moves the recorded samples: %f", worst);
}
/* (3.16) in tune together: a detuned pair lies around its note, and each factory recording sounds its key */
static double tone(const float *x, int n, double hz)
{
    double re = 0, im = 0;
    for (int i = 0; i < n; i++) { double a = 6.283185307179586 * hz * i / GB_SR, w = 0.5 - 0.5 * cos(6.283185307179586 * i / n); re += w * x[i] * cos(a); im += w * x[i] * sin(a); }
    return sqrt(re * re + im * im) / n;
}
static double centre(int eng, int e0, int e1, int v1, int e2, int v2, int e3, int v3, int note, int oct)
{
    enum { NB = 1000, SKIP = 60 }; static float x[NB * GB_BLOCK]; int32_t o[GB_BLOCK * 2];
    reset(); gb_patch *p = &S.trk[1].patch; gb_patch_default(p, eng); gb_patch_set(p, SP_E0, e0);
    if (e1 >= 0) gb_patch_set(p, SP_E0 + e1, v1);
    if (e2 >= 0) gb_patch_set(p, SP_E0 + e2, v2);
    if (e3 >= 0) gb_patch_set(p, SP_E0 + e3, v3);
    sm_jump(&S.trk[1].send_dly, 0.0f); sm_jump(&S.trk[1].send_rev, 0.0f); sm_jump(&S.trk[1].send_cho, 0.0f);
    snd_note_on(&S, GB_OWNER(OWN_KEY, 0), 1, note, 0.8f);
    for (int b = 0; b < NB + SKIP; b++) { snd_render(&S, o); if (b >= SKIP) for (int n = 0; n < GB_BLOCK; n++) x[(b - SKIP) * GB_BLOCK + n] = snd_last_l[n]; }
    double e = 0, c = 0, f = 440.0 * pow(2.0, (note - 69) / 12.0 + oct);
    for (int k = -60; k <= 60; k += 2) { double a = tone(x, NB * GB_BLOCK, f * pow(2.0, k / 1200.0)); e += a * a; c += a * a * k; }
    return e > 0 ? c / e : 99.0;
}
static void tuning_test(void)
{
    double va = centre(ENG_VA, 3, 1, 30, 2, 64, -1, 0, 69, 0), pd = centre(ENG_PD, 0, 4, 30, -1, 0, -1, 0, 69, 0);
    printf("  a pair 30 cents apart lies at %+.1f (ANALOG), %+.1f (PHASE) cents\n", va, pd);
    CHECK(fabs(va) < 2.0, "ANALOG's pair off its note: %.1f cents", va);
    CHECK(fabs(pd) < 2.0, "PHASE's pair off its note: %.1f cents", pd);
    static const int8_t K[4][3] = { { 0, 60, 0 }, { 1, 66, -2 }, { 2, 72, 0 }, { 3, 76, 0 } };   /* set, key, the octave it is heard in */
    for (int i = 0; i < 4; i++) { double c = centre(ENG_SAMPLE, K[i][0], -1, 0, -1, 0, -1, 0, K[i][1], K[i][2]); CHECK(fabs(c) < 5.0, "set %d, key %d: %.1f cents off", K[i][0], K[i][1], c); }
}
/* (3.16) the reverb: its side, its low cut, FREEZE, the longest tail, silence at the end */
void fx_render(gb_sound *s, const float *dl, const float *dr, const float *rl, const float *rr, float *ol, float *or_);
static double rev_run(int kind, int blocks, int from, double *left, double *right)
{
    float z[GB_BLOCK] = { 0 }; double l2 = 0, r2 = 0, pk = 0; uint32_t sd = 7;
    for (int b = 0; b < blocks; b++) {
        float il[GB_BLOCK], ir[GB_BLOCK], ol[GB_BLOCK] = { 0 }, or_[GB_BLOCK] = { 0 };
        for (int n = 0; n < GB_BLOCK; n++) {
            float x = kind == 0 ? (b < 30 ? 0.4f * gb_noise(&sd) : 0.0f) : (float)(0.3 * sin(6.283185307179586 * kind * (b * GB_BLOCK + n) / GB_SR));
            il[n] = x; ir[n] = kind == 0 ? 0.0f : x;
        }
        fx_render(&S, z, z, il, ir, ol, or_);
        for (int n = 0; n < GB_BLOCK; n++) {
            pk = fmax(pk, fmax(fabs(ol[n]), fabs(or_[n])));
            if (b >= from) { l2 += ol[n] * ol[n]; r2 += or_[n] * or_[n]; }
        }
    }
    *left = sqrt(l2 / ((blocks - from) * GB_BLOCK)); *right = sqrt(r2 / ((blocks - from) * GB_BLOCK));
    return pk;
}
static void reverb_test(void)
{
    double l, r;
    reset(); rev_run(0, 34, 0, &l, &r);
    CHECK(l > 1.4 * r, "a sound on the left starts on the left: %.4f / %.4f", l, r);
    double low = 0, mid = 0;                                   /* (several notes: one alone may sit on a resonance) */
    for (int f = 26; f <= 50; f += 4) { reset(); rev_run(f, 1000, 600, &l, &r); low += l * l + r * r; }
    for (int f = 400; f <= 640; f += 40) { reset(); rev_run(f, 1000, 600, &l, &r); mid += l * l + r * r; }
    printf("reverb: 26..50 Hz %.1f dB against 400..640 Hz\n", 10 * log10(low / mid));
    CHECK(low < 0.16 * mid, "reverb low cut: %.3f", low / mid);
    reset(); S.rev_fb = 0.97f; S.rev_damp = 0.0f;
    double pk = rev_run(0, 7000, 6900, &l, &r);
    CHECK(pk < 4.0 && l < 0.05, "the longest reverb grows: peak %.3f, rms %.5f", pk, l);
    reset(); rev_run(0, 200, 199, &l, &r);
    S.freeze = 1;
    float z[GB_BLOCK] = { 0 }; double e0 = 0, e1 = 0;
    for (int b = 0; b < 1400; b++) {
        float ol[GB_BLOCK] = { 0 }, or_[GB_BLOCK] = { 0 };
        fx_render(&S, z, z, z, z, ol, or_);
        for (int n = 0; n < GB_BLOCK; n++) { double e = ol[n] * ol[n] + or_[n] * or_[n]; if (b < 200) e0 += e; else if (b >= 1200) e1 += e; }
    }
    S.freeze = 0;
    printf("  FREEZE: %.1f dB after 2 s\n", 10 * log10(e1 / e0));
    CHECK(S.rev_depth < 0.02f && e1 > e0 * 0.1, "FREEZE does not hold: %.3f", e1 / e0);
    int silent = 1;
    for (int b = 0; b < 14000; b++) {
        float ol[GB_BLOCK] = { 0 }, or_[GB_BLOCK] = { 0 };
        fx_render(&S, z, z, z, z, ol, or_);
        if (b > 13900) for (int n = 0; n < GB_BLOCK; n++) if (ol[n] != 0.0f || or_[n] != 0.0f) silent = 0;
    }
    CHECK(silent, "the reverb never falls silent");
}

int main(void)
{
    smp_bank_load("assets/samples-bt.bin");
    curve_test();
    tuning_test(); reverb_test();
    limiter_test();
    speaker_test(); route_test(); allocation_test(); prism_test(); brass_test(); brass_rec_test(); usb_pcm_test(); owner_test(); retrig_test(); zipper_test(); steal_test(); guard_test(); pitch_test(); unison_test(); output_test(); split_test(); lfo_test(); mono_test(); master_test(); punch_test(); grain_test(); kits_test(); tfx_test(); fm6_bank_test(); usr_test(); slice_test(); texture_test(); engines_test(); drum_level_test();
    printf("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
