/* SPDX-License-Identifier: GPL-3.0-only
 * JUMP (jump.h). Written for this project. */
#include "jump.h"
#include "gfx.h"
#include "ui.h"

enum { RW = 15, RH = 14, Y0 = 16, NROOM = 8, NEN = 4, HW = 10, HH = 15 };
#define ALL 0x3FFFFFFFu
/* # ground, = a brick, b a box with a note (from below), o a note, ^ spikes, e an enemy, F the flag */
static const char ROOM[NROOM][RH][RW + 1] = {
    { "...............", "...............", "...............", "...............", "...............", "...............", "...............", ".........ooo...",
      "....b..........", ".........===...", "...............", "............e..", "###############", "###############" },
    { "...............", "...............", "...............", "...............", "...............", ".......o.......", "......===......", "...............",
      "...o......b....", "..===..........", "...............", "........e......", "#####..########", "#####..########" },
    { "...............", "...............", "...............", "...............", "...........oo..", "...............", "..........====.", ".......o.......",
      "......===......", "...............", "..==...........", "....e....^^....", "###############", "###############" },
    { "...............", "...............", "...............", "...............", "...............", "...............", "....o....o.....", "...............",
      "...............", "...==...==.....", "...............", "............e..", "###.........###", "###.........###" },
    { "...............", "...............", "...............", ".....ooo.......", "...............", ".....====......", "...............", "..==......b....",
      "...............", "....===........", "...............", ".........e...e.", "#######.#######", "#######.#######" },
    { "...............", "...............", "...............", "...............", "...............", ".......ooo.....", "...............", ".......===.....",
      "...............", "....==.........", "...............", "..^.....^^^....", "###############", "###############" },
    { "...............", "...............", "...............", "..........o....", "...............", ".........===...", "...............", "......==.......",
      ".o.............", "...==..........", "...............", "............e..", "##.......######", "##.......######" },
    { "...............", "...............", "...............", "...............", "...............", "....ooo........", "...............", "....===........",
      ".........b.....", ".===........F..", "............=..", "......e....==..", "##########.####", "##########.####" },
};
static const char *const HERO[13 + 3 * 3] = {
    "...vvvvvv...", "..vccccccv..", ".vccccccccv.", "vvcwwccwwcvv", "vvcwkccwkcvv", "vvccccccccvv", "..cckkkkcc..", "...cccccc...",
    "....dddd....", "..dddddddd..", ".dddddddddd.", ".d.dddddd.d.", "...dddddd...",
    "...dd..dd...", "...dd..dd...", "..ooo..ooo..",   "..ddd.dd....", "..dd...dd...", ".ooo...ooo..",   "..dd....dd..", ".oo......oo.", "............",
};
static const char *const FOE[10] = { "...rrrrrr...", "..rrrrrrrr..", ".rwwrrrrwwr.", ".rwkrrrrkwr.", "rrrrrrrrrrrr", "rrrkkkkkkrrr", "rrrrrrrrrrrr", ".rrrrrrrrrr.", "..kk....kk..", "...kk..kk..." };

typedef struct { float x, v; int16_t y, flat; uint8_t on; } foe;   /* x: the middle; y: the feet; flat: ms left, stomped */
static struct {
    char m[RH][RW];
    float x, y, vx, vy;                     /* the middle, the feet; px, px a second */
    foe e[NEN];
    uint32_t dirty, score, over_ms;
    int16_t coyote, want, safe, walk, bump;
    uint8_t room, world, lives, notes, over, left, ground, snd, bx, by;
} J;

static void touch(int x, int y, int w, int h)
{
    for (int r = y / 16; r <= (y + h - 1) / 16; r++) if (r >= 0 && r < 15) {
        if (x < 120 && x + w > 0) J.dirty |= 1u << (2 * r);
        if (x + w > 120 && x < 240) J.dirty |= 2u << (2 * r);
    }
}
static void sound(int s) { if (s > J.snd) J.snd = (uint8_t)s; }
int jump_sound(void) { int s = J.snd; J.snd = 0; return s; }
static char at(int x, int y)                /* what is at a point of the screen */
{
    if (x < 0) return '#';
    int c = x / 16, r = (y - Y0) / 16;
    return y < Y0 || c >= RW || r >= RH ? '.' : J.m[r][c];
}
static int solid(char c) { return c == '#' || c == '=' || c == 'b' || c == 'u'; }
static int hits(float x, float y)           /* the hero's box there, in something solid */
{
    int l = (int)(x - HW / 2 + 16.0f) - 16, r = l + HW - 1, b = (int)y - 1, t = b - HH + 1;
    for (int yy = t; ; yy = yy + 15 < b ? yy + 15 : b) { if (solid(at(l, yy)) || solid(at(r, yy))) return 1; if (yy == b) return 0; }
}
static void room_in(int n)
{
    int k = 0;
    J.room = (uint8_t)n; J.x = 14; J.y = Y0 + 12 * 16; J.vx = J.vy = 0; J.left = 0; J.safe = 900; J.dirty = ALL; J.bump = 0;
    for (int i = 0; i < NEN; i++) J.e[i].on = 0;
    for (int r = 0; r < RH; r++) for (int c = 0; c < RW; c++) {
        char q = ROOM[n][r][c];
        if (q == 'e' && k < NEN) { J.e[k++] = (foe){ (float)(c * 16 + 8), -(26.0f + 7.0f * (float)(J.world > 6 ? 6 : J.world)), (int16_t)(Y0 + (r + 1) * 16), 0, 1 }; }
        J.m[r][c] = q == 'e' ? '.' : q;
    }
}
void jump_new(void)
{
    uint8_t *z = (uint8_t *)&J; for (uint32_t i = 0; i < sizeof J; i++) z[i] = 0;
    J.world = 1; J.lives = 3; room_in(0);
}
static void hurt(void)
{
    sound(JS_HURT); J.dirty = ALL;
    if (--J.lives == 0) { J.over = 1; J.over_ms = 0; } else room_in(J.room);
}
static void note(int n) { J.notes++; J.score += (uint32_t)n; sound(JS_NOTE); touch(0, 0, 240, 16); if (J.notes >= 50) { J.notes = 0; if (J.lives < 9) J.lives++; sound(JS_GOAL); } }
#define DT 0.004f
static void step(int dir, int held)         /* 4 ms */
{
    float to = (float)dir * 105.0f, a = (J.ground ? 900.0f : 600.0f) * DT;
    J.vx = J.vx < to ? (J.vx + a > to ? to : J.vx + a) : (J.vx - a < to ? to : J.vx - a);
    if (J.coyote > 0) J.coyote -= 4;
    if (J.want > 0) J.want -= 4;
    if (J.safe > 0) J.safe -= 4;
    if (J.want > 0 && J.coyote > 0) { J.vy = -335.0f; J.want = J.coyote = 0; J.ground = 0; sound(JS_JUMP); }
    if (!held && J.vy < -130.0f) J.vy = -130.0f;             /* (let go early: a small jump) */
    J.vy += 920.0f * DT; if (J.vy > 330.0f) J.vy = 330.0f;
    float x = J.x + J.vx * DT;
    if (hits(x, J.y)) J.vx = 0; else J.x = x;
    float y = J.y + J.vy * DT; int was = J.ground; J.ground = 0;
    if (hits(J.x, y)) {
        if (J.vy > 0) { J.ground = 1; J.y = (float)((int)(y - 1.0f) / 16 * 16); if (hits(J.x, J.y)) J.y -= 16.0f; }   /* (on the edge of the row) */
        else {                              /* a box struck from below */
            int ty = (int)y - HH - 1, tx = (int)J.x;
            for (int i = -1; i <= 1; i++) { int px = tx + i * (HW / 2 - 1), c = px / 16, r = (ty - Y0) / 16; if (px >= 0 && at(px, ty) == 'b') { J.m[r][c] = 'u'; J.bx = (uint8_t)c; J.by = (uint8_t)r; J.bump = 350; touch(c * 16, Y0 + r * 16 - 20, 16, 36); note(50); break; } }
        }
        J.vy = 0;
    } else J.y = y;
    if (J.ground) J.coyote = 80; else if (was && J.vy > 0) J.vy = 0;
    /* the notes, the spikes, the flag */
    for (int i = 0; i < 4; i++) {
        int px = (int)J.x + (i & 1 ? 4 : -4), py = (int)J.y - (i & 2 ? 12 : 3); if (px < 0 || py < Y0) continue;
        char q = at(px, py); int c = px / 16, r = (py - Y0) / 16;
        if (q == 'o') { J.m[r][c] = '.'; touch(c * 16, Y0 + r * 16, 16, 16); note(20); }
        if (q == '^' && (py - Y0) % 16 > 7) { hurt(); return; }
        if (q == 'F') { J.score += 500; sound(JS_GOAL); if (J.world < 99) J.world++; room_in(0); return; }
    }
    for (int i = 0; i < NEN; i++) {
        foe *e = &J.e[i]; if (!e->on) continue;
        if (e->flat) { if ((e->flat -= 4) <= 0) { e->on = 0; touch((int)e->x - 8, e->y - 12, 16, 12); } continue; }
        float nx = e->x + e->v * DT; int f = (int)(nx + (e->v > 0 ? 6.0f : -6.0f));
        if (nx < 8 || nx > 232 || solid(at(f, e->y - 4)) || !solid(at(f, e->y + 2)) || at(f, e->y - 4) == '^') e->v = -e->v; else e->x = nx;
        float dx = J.x - e->x, dy = (float)e->y - J.y;
        if (dx > -10 && dx < 10 && dy > -HH && dy < 11) {
            if (J.vy > 20.0f && dy > 2.0f) { e->flat = 260; J.vy = held ? -300.0f : -190.0f; J.score += 100; sound(JS_STOMP); touch(0, 0, 240, 16); touch((int)e->x - 8, e->y - 12, 16, 12); }
            else if (J.safe <= 0) { hurt(); return; }
        }
    }
    if (J.y > 240 + HH) { hurt(); return; }
    if (J.x > 236) { J.score += 50; room_in(J.room + 1 < NROOM ? J.room + 1 : 0); }
}
static void touch_moving(void)
{
    if (!J.over) touch((int)J.x - 7, (int)J.y - 17, 14, 18);
    for (int i = 0; i < NEN; i++) if (J.e[i].on && !J.e[i].flat) touch((int)J.e[i].x - 8, J.e[i].y - 11, 16, 11);
}
uint32_t jump_frame(uint32_t us, int dir, int press, int held)
{
    static uint32_t rest;
    J.dirty = 0;
    if (us > 60000u) us = 60000u;
    if (J.over) {
        J.over_ms += us / 1000u;
        if (press && J.over_ms > 700u) { jump_new(); return ALL; }
        return 0;
    }
    if (press) J.want = 110;
    if (dir) J.left = dir < 0;
    touch_moving();
    int wasb = J.bump; J.bump = (int16_t)(J.bump > (int)(us / 1000u) ? J.bump - (int)(us / 1000u) : 0);
    if (wasb) touch(J.bx * 16, Y0 + J.by * 16 - 20, 16, 20);
    J.walk = (int16_t)((J.walk + (int)(us / 1000u)) & 0x3FFF);
    for (rest += us; rest >= 4000u && !J.over; rest -= 4000u) step(dir, held);
    touch_moving();
    return J.dirty;
}

static void sprite(const char *const *rows, int n, int x, int y, int flip, const uint16_t *pal)
{
    for (int r = 0; r < n; r++) {
        if (!gfx_visible(x, y + r, 12, 1)) continue;
        for (int c = 0; c < 12;) {
            char q = rows[r][flip ? 11 - c : c]; int k = c + 1; while (k < 12 && rows[r][flip ? 11 - k : k] == q) k++;
            if (q != '.') gfx_fill(x + c, y + r, k - c, 1, pal[q == 'v' ? 0 : q == 'c' ? 1 : q == 'w' ? 2 : q == 'k' ? 3 : q == 'd' ? 4 : q == 'o' ? 5 : 6]);
            c = k;
        }
    }
}
static void note_at(int x, int y) { const uint16_t c = RGB(255, 214, 60); gfx_disc(x + 6, y + 11, 3, c); gfx_fill(x + 8, y + 2, 2, 9, c); gfx_fill(x + 9, y + 2, 4, 3, c); }
static char *num(char *p, uint32_t v) { char t[10]; int n = 0; do t[n++] = (char)('0' + v % 10u); while ((v /= 10u)); while (n) *p++ = t[--n]; *p = 0; return p; }
void jump_draw(void)
{
    static const uint16_t EARTH[4] = { RGB(60, 190, 110), RGB(80, 150, 255), RGB(235, 130, 60), RGB(190, 110, 235) };
    static const uint16_t PAL[7] = { RGB(155, 124, 255), RGB(57, 237, 214), RGB(255, 255, 255), RGB(16, 18, 30), RGB(50, 110, 230), RGB(255, 140, 50), RGB(255, 80, 90) };
    const uint16_t sky = RGB(18, 22, 50), g = EARTH[(J.room / 2 + J.world - 1) & 3], brick = RGB(150, 90, 70), soil = gfx_mix(0, g, 12);
    char b[24], *p;
    gfx_fill(0, 0, GFX_W, 16, 0);
    if (gfx_visible(0, 0, GFX_W, 16)) {
        num(b, J.score); gfx_text(&font_s, 4, 3, b, 0xFFFF);
        p = num(b, J.world); *p++ = '-'; num(p, J.room + 1u); gfx_text_c(&font_s, 120, 3, b, PAL[1]);
        gfx_disc(176, 10, 3, RGB(255, 214, 60)); gfx_fill(178, 2, 2, 8, RGB(255, 214, 60)); num(b, J.notes); gfx_text(&font_s, 184, 3, b, 0xFFFF);
        for (int i = 0; i < J.lives && i < 3; i++) gfx_disc(232 - i * 9, 8, 3, PAL[6]);
        if (J.lives > 3) { num(b, J.lives); gfx_text_r(&font_s, 209, 3, b, PAL[6]); }
    }
    gfx_fill(0, 16, GFX_W, 224, sky);
    for (int i = 0; i < 9; i++) { int sx = (i * 61 + J.room * 37) % 236, sy = 24 + (i * 43 + J.room * 29) % 90; gfx_fill(sx, sy, 2, 2, gfx_mix(sky, 0xFFFF, 10)); }
    for (int r = 0; r < RH; r++) {
        int y = Y0 + r * 16; if (!gfx_visible(0, y, GFX_W, 16)) continue;
        for (int c = 0; c < RW; c++) {
            int x = c * 16; char q = J.m[r][c]; if (q == '.' || !gfx_visible(x, y, 16, 16)) continue;
            if (q == '#') { int top = !r || J.m[r - 1][c] != '#'; gfx_fill(x, y, 16, 16, soil); gfx_fill(x + 3 + (c * 5) % 8, y + 8, 3, 2, gfx_mix(soil, 0, 12)); if (top) { gfx_fill(x, y, 16, 4, g); gfx_fill(x + 2, y + 4, 3, 2, g); gfx_fill(x + 9, y + 4, 4, 2, g); } }
            if (q == '=') { gfx_fill(x, y, 16, 16, brick); gfx_fill(x, y, 16, 2, gfx_mix(brick, 0xFFFF, 10)); gfx_fill(x, y + 8, 16, 1, sky); gfx_fill(x + 7, y + 2, 1, 6, sky); gfx_fill(x + 3, y + 9, 1, 7, sky); gfx_fill(x + 12, y + 9, 1, 7, sky); }
            if (q == 'b' || q == 'u') { uint16_t k = q == 'b' ? RGB(255, 190, 50) : RGB(110, 100, 90); gfx_rfill(x, y, 16, 16, 3, k); gfx_disc(x + 7, y + 10, 2, PAL[3]); gfx_fill(x + 8, y + 3, 2, 7, PAL[3]); }
            if (q == 'o') note_at(x, y);
            if (q == '^') for (int i = 0; i < 2; i++) for (int j = 0; j < 8; j++) gfx_fill(x + i * 8 + 4 - (j + 1) / 2, y + 8 + j, (j + 1) / 2 * 2 ? (j + 1) / 2 * 2 : 1, 1, RGB(210, 215, 230));
            if (q == 'F') { gfx_fill(x + 7, y - 16, 2, 32, 0xFFFF); }
        }
    }
    for (int r = 1; r < RH; r++) for (int c = 0; c < RW; c++) if (J.m[r][c] == 'F') { int x = c * 16, y = Y0 + r * 16 - 16; gfx_fill(x + 7, y, 2, 32, 0xFFFF); gfx_fill(x + 9, y + 1, 14, 9, PAL[1]); }
    if (J.bump) note_at(J.bx * 16, Y0 + J.by * 16 - 17);
    for (int i = 0; i < NEN; i++) {
        const foe *e = &J.e[i]; if (!e->on) continue;
        if (e->flat) { gfx_fill((int)e->x - 7, e->y - 4, 14, 4, PAL[6]); continue; }
        const char *f[9]; for (int k = 0; k < 9; k++) f[k] = FOE[k]; f[8] = FOE[8 + (((int)e->x >> 2) & 1)];
        sprite(f, 9, (int)e->x - 6, e->y - 9, e->v < 0, PAL);
    }
    if (!J.over && !(J.safe > 0 && ((J.walk >> 6) & 1))) {
        const char *h[16]; int legs = !J.ground ? 2 : (J.vx > 8.0f || J.vx < -8.0f) && ((J.walk / 90) & 1);
        for (int k = 0; k < 16; k++) h[k] = k < 13 ? HERO[k] : HERO[k + legs * 3];
        sprite(h, 16, (int)J.x - 6, (int)J.y - 16, J.left, PAL);
    }
    if (J.over && gfx_visible(30, 84, 180, 72)) {
        gfx_rfill(30, 84, 180, 72, 8, 0xFFFF);
        gfx_text_c(&font_l, 120, 94, "GAME OVER", PAL[3]);
        num(b, J.score); gfx_text_c(&font_m, 120, 120, b, PAL[3]);
        gfx_text_c(&font_s, 120, 139, "A KEY: AGAIN", PAL[3]);
    } else if (!J.room && J.world == 1 && gfx_visible(0, 40, GFX_W, 40)) {
        gfx_text_c(&font_s, 120, 44, "OCT- OCT+ : WALK", 0xFFFF); gfx_text_c(&font_s, 120, 60, "ANY KEY: JUMP", 0xFFFF);
    }
}
