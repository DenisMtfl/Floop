/* SPDX-License-Identifier: GPL-3.0-only
 * The Floop logo drawn in at the start (vis.c). The visualiser that gave the file its name was taken out in 3.17.15.
 * Written for this project; portable (the PC draws the same). */
#pragma once
#include <stdint.h>
void vis_splash(uint32_t ms, const char *ver, const uint16_t *col);   /* the Floop startup animation at ms (col retained for callers) */
void vis_splash_draw(void);
#define VIS_SPLASH_MS 2600u
