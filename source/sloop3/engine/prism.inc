/* SPDX-License-Identifier: GPL-3.0-only
 * PRISM: seven phase-continuous partials per voice. Included by engines.c
 * so the hardware, desktop twin and RemoteFM1 share one registration. */
static const gb_pd prism_params[8] = {
    {0,127,42}, {0,127,32}, {0,127,18}, {0,127,0},
    {0,127,48}, {0,127,32}, {0,127,83}, {0,127,52}
};

static void prism_start(gb_voice *v, const gb_patch *p, int fresh)
{
    (void)p;
    if (fresh) for (int j = 0; j < 7; ++j) {
        v->s.prism.ph[j] = 0;
        v->s.prism.amp[j] = 0;
    }
    v->s.prism.bloom = 1.0f;
}

static void prism_spread(gb_voice *v, uint32_t r)
{
    for (int j = 0; j < 7; ++j) v->s.prism.ph[j] += r * (uint32_t)(j+1);
}

static int prism_render(gb_voice *v, const gb_patch *p, const gb_mod *m, float *out)
{
    const float unit = 1.0f / 127.0f;
    float odd = gb_ev(p,1)*unit, glass = gb_ev(p,2)*unit;
    float twin = gb_ev(p,4)*unit, det = gb_ev(p,5)*unit;
    float hit = v->s.prism.bloom * gb_ev(p,6)*unit;
    float air = gb_clampf((gb_ev(p,0)+m->cut+m->shape-64.0f)*unit + hit, 0, 1);
    /* Exponential brightness falloff, independent of the amplitude ADSR. */
    float fade = gb_ev(p,7)*unit;
    v->s.prism.bloom = gb_flush(v->s.prism.bloom *
        gb_exp2f(-(GB_BLOCK * GB_ISR) / (0.012f + 1.35f*fade*fade*fade)));
    /* The fundamental stays in tune. GLASS stretches upper modes only. */
    float ratio[7] = {1, 0.5f, 1 + det*0.009f, 2+glass*0.71f, 3+glass*1.07f,
                      4+glass*1.43f, 5+glass*2.83f};
    float amp[7] = {0.39f - twin*0.125f, gb_ev(p,3)*unit*0.25f, twin*0.18f,
                    air*(0.24f-0.18f*odd), air*(0.08f+0.14f*odd),
                    air*air*(0.12f-0.09f*odd), air*air*(0.055f+0.07f*odd)};
    for (int j = 0; j < 7; ++j) {
        float hz = m->dt * ratio[j];
        /* Roll off from 0.40 to 0.48 cycles/sample. Never wrap an
         * out-of-band partial back as an audible low frequency. */
        float target = amp[j] * gb_clampf((0.48f-hz)*12.5f, 0, 1);
        float a = v->s.prism.amp[j], step = (target-a)*(1.0f/GB_BLOCK);
        v->s.prism.amp[j] = target;
        uint32_t phase = v->s.prism.ph[j];
        uint32_t inc = (uint32_t)(gb_minf(hz,0.48f)*4294967296.0f);
        if (j && a == 0 && target == 0) { v->s.prism.ph[j] += inc*GB_BLOCK; continue; }
        for (int n = 0; n < GB_BLOCK; ++n) {
            a += step;
            float sample = a * gb_sin_u32(phase);
            out[n] = j ? out[n]+sample : sample;
            phase += inc;
        }
        v->s.prism.ph[j] = phase;
    }
    return 1;
}

static const gb_engine gb_eng_prism = {
    "PRISM", prism_params, 8, 0, prism_start, prism_render, 0, prism_spread, 0
};
