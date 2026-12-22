/* SPDX-License-Identifier: GPL-3.0-only
 * BUBBLES (game.h). Written for this project. */
#include "game.h"
#include "gfx.h"
#include "ui.h"
#include "../engine/engine.h"

enum { ROWS = 10, LOSE = 8, COLS = 10, R = 12, PITCH = 21, TOP = 24, SX = 120, SY = 222, NPART = 40, NDOT = 6, AIM_MAX = 3413, MISSES = 5 };
#define ALL 0x7FFFu
typedef struct { int16_t x, y, vy; uint8_t col, age; } part;   /* (px x 16; col bit 7: falls) */
static struct {
    uint8_t g[ROWS][COLS];                  /* 0 none, 1..5 a colour */
    uint8_t par, cur, next, miss, level, over, shot, fly, pops, npart, ncol;
    int16_t aim, held;                      /* 1024 x 16 a turn, 0 up; how long OCT is held, ms */
    int16_t dot[NDOT][2];
    float x, y, vx, vy;
    uint32_t score, best, rng, dirty, over_ms;
    part p[NPART];
    uint16_t col[6];
} G;

static uint32_t rnd(uint32_t n) { G.rng ^= G.rng << 13; G.rng ^= G.rng >> 17; G.rng ^= G.rng << 5; return (G.rng >> 8) % n; }
static float sn(int a)                      /* sin, 1024 x 16 a turn */
{
    int i = a >> 4, f = a & 15, s = gb_sine[i & 1023], t = gb_sine[(i + 1) & 1023];
    return (float)(s * 16 + (t - s) * f) * (1.0f / (16.0f * 32767.0f));
}
static int odd(int r) { return (r + G.par) & 1; }
static int cols(int r) { return COLS - odd(r); }
static int cx(int r, int c) { return R + odd(r) * R + c * 2 * R; }
static int cy(int r) { return TOP + R + r * PITCH; }
static void touch(int y, int r)
{
    for (int s = (y - r) / GAME_STRIP; s <= (y + r) / GAME_STRIP; s++) if (s >= 0 && s < 15) G.dirty |= 1u << s;
}
static int near(int r, int c, int i, int *nr, int *nc)          /* the i-th of the six neighbours; 0: outside */
{
    static const int8_t DR[6] = { 0, 0, -1, -1, 1, 1 }, DC[6] = { -1, 1, -1, 0, -1, 0 };
    *nr = r + DR[i]; *nc = c + DC[i] + (DR[i] ? odd(r) : 0);
    return *nr >= 0 && *nr < ROWS && *nc >= 0 && *nc < cols(*nr);
}
static int pick(void)                       /* a colour still there */
{
    int have = 0, n = 0;
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (G.g[r][c]) have |= 1 << G.g[r][c];
    for (int i = 1; i <= 5; i++) n += (have >> i) & 1;
    if (!n) return 1 + (int)rnd(G.ncol);
    int k = (int)rnd((uint32_t)n);
    for (int i = 1; i <= 5; i++) if (((have >> i) & 1) && !k--) return i;
    return 1;
}
static void row_fill(int r) { for (int c = 0; c < COLS; c++) G.g[r][c] = (uint8_t)(c < cols(r) ? 1 + rnd(G.ncol) : 0); }
static void level_up(void)
{
    G.level++; G.miss = 0; G.ncol = G.level < 3 ? 4 : 5;
    int n = 4 + G.level / 2; if (n > 6) n = 6;
    for (int r = 0; r < n; r++) row_fill(r);
    G.cur = (uint8_t)pick(); G.next = (uint8_t)pick(); G.dirty = ALL;
}
void game_new(uint32_t seed, const uint16_t *col)
{
    uint32_t best = G.best; uint8_t *z = (uint8_t *)&G;
    for (uint32_t i = 0; i < sizeof G; i++) z[i] = 0;
    G.best = best; G.rng = seed | 1u;
    for (int i = 0; i < 5; i++) G.col[i + 1] = col[i];
    level_up();
}
void game_turn(int d) { int a = G.aim + d * 68; G.aim = (int16_t)(a < -AIM_MAX ? -AIM_MAX : a > AIM_MAX ? AIM_MAX : a); }   /* (1.5 degrees a click) */
void game_shoot(void) { G.shot = 1; }
int game_pops(void) { int n = G.pops; G.pops = 0; return n; }

static void let_go(int r, int c, int fall)  /* a bubble leaves the grid: bursts or falls */
{
    if (G.npart < NPART) G.p[G.npart++] = (part){ (int16_t)(cx(r, c) * 16), (int16_t)(cy(r) * 16), 0, (uint8_t)(G.g[r][c] | (fall ? 0x80 : 0)), 0 };
    G.g[r][c] = 0; touch(cy(r), R); if (G.pops < 200) G.pops++;
}
/* the bubbles joined to those marked, marked too: of colour k (0: any) */
static void spread(uint8_t m[ROWS][COLS], int k)
{
    for (int more = 1; more;) {
        more = 0;
        for (int r = 0; r < ROWS; r++) for (int c = 0; c < cols(r); c++) {
            if (!m[r][c]) continue;
            for (int i = 0, a, b; i < 6; i++) if (near(r, c, i, &a, &b) && !m[a][b] && G.g[a][b] && (!k || G.g[a][b] == k)) m[a][b] = 1, more = 1;
        }
    }
}
static void land(void)
{
    int br = -1, bc = 0; float bd = 1e9f;
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < cols(r); c++) {
        if (G.g[r][c]) continue;
        int ok = !r; for (int i = 0, a, b; i < 6 && !ok; i++) ok = near(r, c, i, &a, &b) && G.g[a][b];
        float dx = (float)cx(r, c) - G.x, dy = (float)cy(r) - G.y, d = dx * dx + dy * dy;
        if (ok && d < bd) { bd = d; br = r; bc = c; }
    }
    G.fly = 0; touch(SY, 16); for (int i = 0; i < NDOT; i++) touch(G.dot[i][1], 2);   /* (only what changes: a whole picture would stop the game for a moment) */
    if (br < 0) { G.over = 1; G.dirty = ALL; return; }
    touch(cy(br), R);
    uint8_t m[ROWS][COLS] = { { 0 } }; int n = 0, f = 0, left = 0;
    G.g[br][bc] = G.cur; m[br][bc] = 1; spread(m, G.cur);
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) n += m[r][c];
    if (n >= 3) {
        for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (m[r][c]) let_go(r, c, 0), m[r][c] = 0;
        for (int c = 0; c < COLS; c++) m[0][c] = G.g[0][c] != 0;
        spread(m, 0);
        for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (G.g[r][c] && !m[r][c]) let_go(r, c, 1), f++;
        G.score += (uint32_t)(n * 10 + f * 20); touch(8, 8);
    } else if (++G.miss >= MISSES) {        /* a row more from above */
        G.miss = 0;
        for (int r = ROWS - 1; r > 0; r--) for (int c = 0; c < COLS; c++) G.g[r][c] = G.g[r - 1][c];
        G.par ^= 1; row_fill(0); G.dirty = ALL;
    }
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (G.g[r][c]) { left = 1; if (r >= LOSE) G.over = 1; }
    if (!left) { G.score += 500; level_up(); }
    else { G.cur = G.next; G.next = (uint8_t)pick(); }
    if (G.score > G.best) G.best = G.score;
    G.over_ms = 0; if (G.over) G.dirty = ALL;
}
static void aim_dots(void)
{
    float dx = sn(G.aim), dy = -sn(G.aim + 4096), x = SX, y = SY;
    for (int i = 0; i < NDOT; i++) {
        float s = i ? 11.0f : 20.0f; x += dx * s; y += dy * s;
        if (x < R) { x = 2 * R - x; dx = -dx; }
        if (x > 240 - R) { x = 2 * (240 - R) - x; dx = -dx; }
        int a = (int)x, b = (int)y;
        if (a == G.dot[i][0] && b == G.dot[i][1]) continue;
        touch(G.dot[i][1], 2); touch(b, 2); G.dot[i][0] = (int16_t)a; G.dot[i][1] = (int16_t)b;
    }
}
uint32_t game_frame(uint32_t us, int dir)
{
    G.dirty = 0;
    if (us > 60000u) us = 60000u;           /* (another page meanwhile, a save: it goes on where it was) */
    int ms = (int)(us / 1000u); float dt = (float)us * 1e-6f;
    if (G.over) {
        G.over_ms += (uint32_t)ms;
        if (G.shot && G.over_ms > 700u) { uint16_t c[5]; for (int i = 0; i < 5; i++) c[i] = G.col[i + 1]; game_new(G.rng, c); }   /* (not by the key of the last shot) */
        G.shot = 0;
    }
    if (dir && !G.over) {                   /* OCT held: slow at first, to aim, then faster: 40 .. 130 degrees a second */
        G.held = (int16_t)(G.held + ms > 500 ? 500 : G.held + ms);
        float a = (40.0f + 0.18f * (float)G.held) * (16384.0f / 360.0f) * dt;
        int v = G.aim + dir * (int)(a + 0.5f); G.aim = (int16_t)(v < -AIM_MAX ? -AIM_MAX : v > AIM_MAX ? AIM_MAX : v);
    } else G.held = 0;
    if (G.shot && !G.fly && !G.over) { G.fly = 1; G.x = SX; G.y = SY; G.vx = sn(G.aim); G.vy = -sn(G.aim + 4096); touch(SY, R); for (int i = 0; i < NDOT; i++) touch(G.dot[i][1], 2); if (!G.score) touch(127, 16); }   /* (the help goes; the dots: the next one's colour) */
    G.shot = 0;
    if (G.fly) {
        touch((int)G.y, R + 1);
        for (float go = 430.0f * dt; go > 0.0f && G.fly; go -= 4.0f) {
            float s = go < 4.0f ? go : 4.0f; G.x += G.vx * s; G.y += G.vy * s;
            if (G.x < R) { G.x = 2 * R - G.x; G.vx = -G.vx; }
            if (G.x > 240 - R) { G.x = 2 * (240 - R) - G.x; G.vx = -G.vx; }
            int hit = G.y <= (float)cy(0);
            for (int r = 0; r < ROWS && !hit; r++) {
                float dy = (float)cy(r) - G.y; if (dy > 21.0f || dy < -21.0f) continue;
                for (int c = 0; c < cols(r) && !hit; c++) { float dx = (float)cx(r, c) - G.x; hit = G.g[r][c] && dx * dx + dy * dy < 441.0f; }
            }
            if (hit) land();
        }
        touch((int)G.y, R + 1);
    }
    int k = 0;
    for (int i = 0; i < G.npart; i++) {
        part q = G.p[i]; touch(q.y >> 4, R + 4);
        int age = q.age + ms; q.age = (uint8_t)(age > 255 ? 255 : age);
        if (q.col & 0x80) { q.vy = (int16_t)(q.vy + ms * 14); q.y = (int16_t)(q.y + (int)q.vy * ms / 1000); }   /* (px x 16 a second) */
        if (q.col & 0x80 ? q.y >= 252 * 16 : q.age >= 180) continue;
        touch(q.y >> 4, R + 4); G.p[k++] = q;
    }
    G.npart = (uint8_t)k;
    aim_dots();
    return G.dirty;
}

static void bubble(int x, int y, uint16_t c)                    /* a disc of radius 11 by its rows: quicker than gfx_disc's pixels */
{
    static const uint16_t W[11] = { 352, 349, 343, 333, 321, 304, 284, 258, 225, 179, 105 };   /* half widths x 32 */
    if (!gfx_visible(x - 11, y - 11, 22, 22)) return;
    for (int j = -11; j < 11; j++) {
        if (!gfx_visible(x - 11, y + j, 22, 1)) continue;
        int w = W[j < 0 ? -j - 1 : j], f = w >> 5; unsigned a = (unsigned)w & 31u;
        gfx_fill(x - f, y + j, 2 * f, 1, j > 5 ? gfx_mix(c, 0, 8) : c);
        if (a) { gfx_fill_a(x - f - 1, y + j, c, a); gfx_fill_a(x + f, y + j, c, a); }
    }
    gfx_disc(x - 4, y - 4, 3, gfx_mix(c, 0xFFFF, 20));
}
static char *num(char *p, uint32_t v) { char t[10]; int n = 0; do t[n++] = (char)('0' + v % 10u); while ((v /= 10u)); while (n) *p++ = t[--n]; *p = 0; return p; }
void game_draw(void)
{
    char b[24];
    gfx_fill(0, 0, GFX_W, GFX_H, ui_pal.bg);
    if (gfx_visible(0, 0, GFX_W, 20)) {
        num(b, G.score); gfx_text(&font_m, 4, 3, b, ui_pal.txt);
        b[0] = 'L'; b[1] = 'E'; b[2] = 'V'; b[3] = 'E'; b[4] = 'L'; b[5] = ' '; num(b + 6, G.level); gfx_text_c(&font_s, 120, 5, b, ui_pal.dim);
        b[0] = 'B'; b[1] = 'E'; b[2] = 'S'; b[3] = 'T'; b[4] = ' '; num(b + 5, G.best); gfx_text_r(&font_s, 236, 5, b, ui_pal.dim);
    }
    gfx_fill(0, 21, GFX_W, 1, gfx_mix(ui_pal.bg, ui_pal.dim, 12));
    for (int x = 2; x < 240; x += 12) gfx_fill(x, cy(LOSE) - 11, 6, 1, gfx_mix(ui_pal.bg, 0xF800, 20));
    for (int r = 0; r < ROWS; r++) if (gfx_visible(0, cy(r) - 11, GFX_W, 22))
        for (int c = 0; c < cols(r); c++) if (G.g[r][c]) bubble(cx(r, c), cy(r), G.col[G.g[r][c]]);
    if (!G.over) for (int i = 0; i < NDOT; i++) gfx_disc(G.dot[i][0], G.dot[i][1], 2, gfx_mix(ui_pal.bg, G.col[G.fly ? G.next : G.cur], (unsigned)(30 - i * 3)));
    bubble(SX, SY, G.col[G.fly ? G.next : G.cur]);
    if (gfx_visible(0, 208, GFX_W, 32)) {
        if (!G.fly) gfx_disc(24, 224, 7, G.col[G.next]);
        gfx_text(&font_s, 38, 218, "NEXT", ui_pal.dim);
        for (int i = 0; i < MISSES; i++) gfx_disc(180 + i * 12, 224, 3, i < MISSES - G.miss ? ui_pal.txt : gfx_mix(ui_pal.bg, ui_pal.dim, 14));   /* (the misses left before a new row) */
    }
    for (int i = 0; i < G.npart; i++) {
        const part *q = &G.p[i]; uint16_t c = G.col[q->col & 7];
        if (q->col & 0x80) bubble(q->x >> 4, q->y >> 4, c);
        else gfx_disc(q->x >> 4, q->y >> 4, q->age < 50 ? 13 : 13 - (q->age - 50) / 11, q->age < 50 ? gfx_mix(c, 0xFFFF, 16) : c);
    }
    if (G.fly) bubble((int)G.x, (int)G.y, G.col[G.cur]);
    if (G.over && gfx_visible(30, 84, 180, 72)) {
        gfx_rfill(30, 84, 180, 72, 8, ui_pal.txt);
        gfx_text_c(&font_l, 120, 94, "GAME OVER", ui_pal.bg);
        num(b, G.score); gfx_text_c(&font_m, 120, 120, b, ui_pal.bg);
        gfx_text_c(&font_s, 120, 139, "A KEY: AGAIN", ui_pal.bg);
    } else if (!G.score && G.level == 1 && !G.fly && gfx_visible(0, 110, GFX_W, 34)) {
        gfx_text_c(&font_s, 120, 112, "OCT- OCT+ OR KNOB: AIM", ui_pal.txt); gfx_text_c(&font_s, 120, 128, "ANY KEY: SHOOT", ui_pal.txt);
    }
}
