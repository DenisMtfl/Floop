/* SPDX-License-Identifier: GPL-3.0-only
 * BUBBLES (HOME + 15): a small bubble shooter. OCT- / OCT+ or a knob turns the aim, a key shoots; three or more of a
 * colour burst, what hangs on nothing falls. The state is a few hundred bytes of its own; a frame is worked out once
 * from the time gone by, then only the strips of the screen where something moved are drawn: the panel takes 77 ms for
 * a whole picture, 3 to 15 for those. The bursts are heard as notes of the song's key (main.c); nothing is recorded.
 * Written for this project; portable (the PC plays the same game). */
#pragma once
#include <stdint.h>
#define GAME_STRIP 16                       /* px a strip */
void game_new(uint32_t seed, const uint16_t *col5);
void game_turn(int d);                      /* clicks of a knob */
void game_shoot(void);
uint32_t game_frame(uint32_t us, int dir);  /* the time gone by, OCT- / OCT+ held (-1, 0, 1); the strips to draw, a bit each */
void game_draw(void);                       /* into the tile (gfx.h) */
int game_pops(void);                        /* bubbles burst since asked last */
