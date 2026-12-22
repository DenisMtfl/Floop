/* SPDX-License-Identifier: GPL-3.0-only
 * BUBBLES (app/game.c): many games played by chance and by aim; the grid stays whole, nothing hangs in the air, and the
 * strips it says moved give the same picture as the whole screen drawn again. */
#include <stdio.h>
#include <string.h>
#include "../app/game.c"
ui_palette ui_pal = { 0, 0x1082, 0x2104, 0x4208, 0xFFFF, 0x8410 };
static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; if (fails < 20) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint16_t A[240 * 240], B[240 * 240];
static void draw(uint16_t *px, uint32_t m) { for (int s = 0; s < 15; s++) if ((m >> s) & 1u) { gfx_target(px + s * 16 * 240, 0, s * 16, 240, 16); game_draw(); } }
int main(void)
{
    gb_tables_init();
    uint32_t r = 7; int overs = 0, shots = 0, pops = 0, frames = 0, strips = 0, bestlevel = 0;
    static const uint16_t C[5] = { 0x3C1F, 0x07E8, 0xFFE0, 0xF81F, 0xFC00 };
    for (int g = 0; g < 60; g++) {
        game_new(1234u + (uint32_t)g * 77u, C); draw(A, ALL);
        for (int s = 0; s < 400 && !G.over; s++) {
            r = r * 1664525u + 1013904223u;
            int best = (int)((r >> 8) % 93u) - 46;
            if (g & 1) {                                     /* the aim that bursts most: each tried on a copy */
                static __typeof__(G) keep; keep = G; int bp = -1;
                for (int a = -46; a <= 46; a += 2) { G = keep; G.aim = 0; G.pops = 0; game_turn(a); game_shoot(); for (int i = 0; i < 400; i++) { game_frame(16000, 0); if (!G.fly) break; } int v = G.pops * 10 - G.over * 1000; if (v > bp || bp < 0) { bp = v; best = a; } }
                G = keep;
            }
            G.aim = 0; game_turn(best); game_shoot(); shots++;
            for (int i = 0; i < 90; i++) {
                r = r * 1664525u + 1013904223u; uint32_t m = game_frame(8000u + (r >> 16) % 40000u, i > 60 ? (int)(r >> 9) % 3 - 1 : 0);
                if (G.fly) { frames++; strips += __builtin_popcount(m); }
                if (g < 6 && s < 40) { draw(A, m); draw(B, ALL); int same = !memcmp(A, B, sizeof A); CHECK(same, "game %d shot %d frame %d: the strips %04X leave an old picture", g, s, i, m); if (!same) memcpy(A, B, sizeof A); }
                CHECK(G.x >= R - 1 && G.x <= 241 - R || !G.fly, "the ball at %f", (double)G.x);
                if (!G.fly && !G.npart && i > 62) break;
            }
            CHECK(!G.fly, "a shot never lands"); pops += game_pops(); if (G.level > bestlevel) bestlevel = G.level;
            uint8_t m[ROWS][COLS] = { { 0 } }; for (int c = 0; c < COLS; c++) m[0][c] = G.g[0][c] != 0;
            spread(m, 0); for (int a = 0; a < ROWS; a++) for (int c = 0; c < COLS; c++) { CHECK(!G.g[a][c] || c < cols(a), "a bubble outside"); CHECK(!G.g[a][c] || m[a][c], "game %d shot %d: %d,%d hangs in the air", g, s, a, c); }
        }
        overs += G.over;
    }
    CHECK(overs > 20 && pops > 1000 && bestlevel > 1, "%d games over, %d bubbles, level %d", overs, pops, bestlevel);
    printf("bubbles: %d shots, %d burst, %d games over, level %d reached; a flying frame: %.1f strips of 15\n%d checks, %d failed\n", shots, pops, overs, bestlevel, (double)strips / frames, checks, fails);
    return fails != 0;
}
