/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

enum { OUT_AUTO, OUT_SPEAKER, OUT_FLAT };
typedef struct { uint8_t ready, speaker, changes; } output_jack;

/* Sample once per 256-frame DMA half at 44.1 kHz. A plug can bounce.
 * Accept the first reading at boot, then require ~104 ms of agreement.
 * Hosts have no jack and pass -1 for full-range playback. */
static inline int output_speaker(output_jack *j, int headphones, int mode)
{
    int raw = headphones == 0;
    if (!j->ready || raw == j->speaker || ++j->changes >= 18) {
        j->ready = 1;
        j->speaker = (uint8_t)raw;
        j->changes = 0;
    }
    return mode == OUT_AUTO ? j->speaker : mode == OUT_SPEAKER;
}

/* Only the analog output owns this state. USB and A2DP tap the mix upstream. */
enum { OUTPUT_FRAMES = 256, SPEAKER_STATE = 11 };
typedef struct {
    float filter[SPEAKER_STATE];
    output_jack jack;
    uint8_t wet, wireless, resume;
} output_state;

void snd_speaker(int32_t *pcm, int frames, float state[SPEAKER_STATE], int transition);
void output_process(output_state *o, int32_t *pcm, int phones, int mode, int wireless, int quiet);
