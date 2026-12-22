/* SPDX-License-Identifier: GPL-3.0-only
 * JUMP (app/jump.c): a way through every room is found by trying (enemies and all), by the game's own steps; the tiles it
 * says changed give the same picture as the whole screen drawn again; a million wild steps leave nothing broken. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../app/jump.c"
ui_palette ui_pal = { 0, 0x1082, 0x2104, 0x4208, 0xFFFF, 0x8410 };
static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; if (fails < 20) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint16_t A[240 * 240], B[240 * 240], T[120 * 16];
static void draw(uint16_t *px, uint32_t m)
{
    for (int i = 0; i < 30; i++) if ((m >> i) & 1u) { int x = (i & 1) * 120, y = i / 2 * 16; gfx_target(T, x, y, 120, 16); jump_draw(); for (int r = 0; r < 16; r++) memcpy(px + (y + r) * 240 + x, T + r * 120, 240); }
}
typedef __typeof__(J) st;
static int way(int room)                    /* breadth first over (x, y, vx, vy) in cells, 48 ms a move: its length in moves, 0 none */
{
    enum { MAXN = 400000 }; static st *q; static uint8_t *seen; if (!q) { q = malloc(sizeof(st) * MAXN); seen = malloc(1 << 24); }
    static int d[MAXN]; int h = 0, n = 0; memset(seen, 0, 1 << 24);
    jump_new(); room_in(room); q[0] = J; d[n++] = 0;
    while (h < n) {
        st s = q[h]; int dd = d[h]; h++;
        for (int a = 0; a < 6; a++) {
            J = s; int dir = a % 3 == 0 ? 1 : a % 3 == 1 ? 0 : -1, held = a > 2; if (held && s.ground) J.want = 60;
            for (int i = 0; i < 12 && J.room == room && J.lives == 3 && J.world == 1; i++) step(dir, held);
            if (J.lives < 3) continue;
            if (J.room != room || J.world != 1) return dd + 1;
            uint32_t k = ((uint32_t)(J.x / 4) & 63) | ((uint32_t)((J.y + 40) / 4) & 127) << 6 | ((uint32_t)((J.vy + 340) / 60) & 15) << 13 | (uint32_t)((J.vx + 105) / 42) << 17 | (uint32_t)(dd / 12 & 7) << 20 | (uint32_t)J.ground << 23;
            if (seen[k] || n >= MAXN) continue;
            seen[k] = 1; q[n] = J; d[n++] = dd + 1;
        }
    }
    return 0;
}
int main(void)
{
    printf("jump: moves of 48 ms through the rooms:");
    for (int r = 0; r < NROOM; r++) { int n = way(r); printf(" %d", n); fflush(stdout); CHECK(n > 0, "no way through room %d", r + 1); }
    printf("\n");
    uint32_t r = 5, over = 0; long tiles = 0, frames = 0; int dir = 1, held = 0;
    jump_new(); draw(A, ALL);
    for (int i = 0; i < 60000; i++) {
        r = r * 1664525u + 1013904223u; int press = 0;
        if ((r >> 8) % 23 == 0) dir = (int)((r >> 16) % 4) - 1 > 0 ? 1 : (int)((r >> 16) % 4) - 1;
        if ((r >> 12) % 14 == 0) press = held = 1; else if ((r >> 12) % 9 == 0) held = 0;
        if (i % 700 == 0) { jump_new(); J.world = 1 + i / 700 % 9; room_in(i / 700 % NROOM); draw(A, ALL); }
        uint32_t m = jump_frame(8000u + (r >> 16) % 30000u, dir, press, held); over += J.over && m == ALL;
        frames++; if (m != ALL) tiles += __builtin_popcount(m);
        if (i % 700 < 260) { draw(A, m); draw(B, ALL); int same = !memcmp(A, B, sizeof A); CHECK(same, "frame %d room %d: the tiles %08X leave an old picture", i, J.room + 1, m); if (!same) memcpy(A, B, sizeof A); }
        CHECK(J.x > 0 && J.x <= 240 && J.room < NROOM && J.lives <= 9, "x %f room %d lives %d", (double)J.x, J.room, J.lives);
        CHECK(J.over || !hits(J.x, J.y), "frame %d room %d: in a wall at %f %f", i, J.room + 1, (double)J.x, (double)J.y);
        jump_sound();
    }
    CHECK(over > 5, "%u games over", over);
    printf("jump: a frame: %.1f tiles of 30, %u games over\n%d checks, %d failed\n", (double)tiles / frames, over, checks, fails);
    return fails != 0;
}
