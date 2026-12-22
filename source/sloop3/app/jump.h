/* SPDX-License-Identifier: GPL-3.0-only
 * JUMP (HOME again on BUBBLES): a small run and jump game of Floop's own: a little robot with headphones collects notes.
 * OCT- / OCT+ held walk, a key jumps (held: higher). A picture at a time, no scrolling: the panel takes 77 ms for a whole
 * picture, so only what moves is drawn and it runs smoothly. The rooms, the figures and the code were made for this
 * project; portable (the PC plays the same game, and tests/jump_test.c finds a way through every room). */
#pragma once
#include <stdint.h>
enum { JS_NONE, JS_JUMP, JS_NOTE, JS_STOMP, JS_HURT, JS_GOAL };
void jump_new(void);
uint32_t jump_frame(uint32_t us, int dir, int press, int held);   /* the tiles to draw (120 x 16 px each, two a row): a bit each */
void jump_draw(void);                       /* into the tile (gfx.h) */
int jump_sound(void);                       /* JS_: what is to be heard since asked last */
